#include "core/crash.h"
#include "net/net.h"

#include <enet/enet.h>
#include <windows.h>
#include <ws2tcpip.h>  // before iphlpapi.h: enables netioapi.h (GetBestRoute2)
#include <iphlpapi.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <mutex>
#include <random>

namespace it::net {
namespace {

// ---- logging -----------------------------------------------------------------------------

void StderrLog(int level, const char* msg) {
  static const char* kLevel[] = {"INF", "WRN", "ERR"};
  std::fprintf(stderr, "[net %s] %s\n", kLevel[level < 0 || level > 2 ? 0 : level], msg);
}
std::atomic<LogFn> g_log{&StderrLog};

void Log(int level, const char* fmt, ...) {
  char buf[512];
  va_list ap;
  va_start(ap, fmt);
  std::vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  g_log.load()(level, buf);
}

// ---- commands and status (shared) --------------------------------------------------------

struct Command {
  enum Kind { kHost, kJoin, kDisconnect, kRejoin } kind;
  std::string host;
  uint16_t port = 0;
};

std::mutex g_mutex;  // guards everything below
std::deque<Command> g_commands;
Status g_status;
proto::State g_local;
bool g_has_local = false;
Config g_cfg;
struct OutMsg {
  std::vector<uint8_t> bytes;
  bool reliable;
};
std::deque<OutMsg> g_out;                    // combat messages to send
std::deque<GameMsg> g_in;                    // combat messages received (with arrival time)
std::deque<GameMsg> g_side;                  // player messages received (proto::Queue::Side)
std::deque<GameMsg> g_companion;             // Elizabeth messages received (proto::Queue::Companion)
std::deque<GameMsg> g_world;                 // protocol 11: turrets (proto::Queue::World)
constexpr size_t kMaxQueued = 4096;
std::atomic<uint32_t> g_auto_ms{60000};      // the joiner tries again by itself this long (0 = never)
std::atomic<bool> g_test_drop{false};        // TestDropLink

HANDLE g_thread = nullptr;
std::atomic<bool> g_stop{false};

void SetPhase(Phase p, const std::string& detail) {
  {
    std::lock_guard lock(g_mutex);
    g_status.phase = p;
    g_status.detail = detail;
  }
  Log(p == Phase::Error ? 2 : 0, "%s: %s", PhaseName(p), detail.c_str());
}

// ---- network-thread state (only the network thread touches these) ------------------------

ENetHost* t_host = nullptr;
ENetPeer* t_peer = nullptr;  // the one remote player
bool t_hosting = false;
bool t_peer_ok = false;  // their Hello was valid
bool t_rejected = false;  // we or they rejected: keep the Error phase after the disconnect
std::string t_reject_reason;  // shown by a host that keeps listening after a rejection
uint16_t t_port = 0;
ULONGLONG t_next_send = 0, t_last_remote = 0;
uint32_t t_seq = 0;
// Protocol 9: a link that can be picked up again (proto::Link).
uint32_t t_link_id = 0;      // host: the id of this hosting run (never 0 while hosting)
bool t_had_joiner = false;   // host: a player passed the handshake in this hosting run
uint32_t t_link_seen = 0;    // joiner: the id of the host run we were last connected to
uint32_t t_peer_link = 0;    // the Link our peer sent on this connection (0 = none yet)
bool t_live = false;         // this connection reached Connected
ULONGLONG t_down_since = 0;  // a live session dropped then, and the same player is expected back
std::string t_join_host;     // joiner: where the last Join went (Rejoin and the retries go there)
uint16_t t_join_port = 0;
int t_retry = 0;             // joiner: tries since the link dropped
ULONGLONG t_next_retry = 0;  // joiner: when the next try starts (0 = none planned)
// Host: a second connection while a player is connected. It may be that player coming back
// before the old connection has timed out here (its side noticed the dead line first): it is
// kept until its Link says who it is (see OnReceive), at most kChallengerMs.
ENetPeer* t_challenger = nullptr;
ULONGLONG t_challenger_since = 0;
constexpr ULONGLONG kRetryGapMs = 1500;    // joiner: pause between two tries
constexpr ULONGLONG kChallengerMs = 5000;

// Internet play goes over Tailscale, whose tunnel MTU is 1280 bytes (~1252 of UDP payload).
// ENet's default of 1392 could send datagrams that do not fit, so stay well below it.
constexpr enet_uint32 kMtu = 1200;

std::string AddrString(const ENetAddress& a) {
  char ip[64] = "?";
  enet_address_get_host_ip(&a, ip, sizeof(ip));
  char buf[96];
  std::snprintf(buf, sizeof(buf), "%s:%u", ip, a.port);
  return buf;
}

void SendTo(ENetPeer* peer, const std::vector<uint8_t>& bytes, uint8_t channel, bool reliable) {
  if (!peer) return;
  ENetPacket* p = enet_packet_create(bytes.data(), bytes.size(),
                                     reliable ? ENET_PACKET_FLAG_RELIABLE : 0);
  if (p && enet_peer_send(peer, channel, p) < 0) enet_packet_destroy(p);
}

void Send(const std::vector<uint8_t>& bytes, uint8_t channel, bool reliable) {
  SendTo(t_peer, bytes, channel, reliable);
}

// What a deliberate goodbye carries (the `data` of ENet's disconnect): the sender left on
// purpose (Disconnect, Host or Join pressed, a tool ending) and is not coming back to this
// session. A link that just dies carries nothing: that player is expected back.
constexpr uint32_t kByeLeft = 1;

void CloseHost(uint32_t bye = 0) {
  if (t_peer) enet_peer_disconnect_now(t_peer, bye);
  if (t_host) {
    enet_host_flush(t_host);
    enet_host_destroy(t_host);
  }
  t_host = nullptr;
  t_peer = nullptr;
  t_challenger = nullptr;
  t_peer_ok = false;
  t_hosting = false;
  t_live = false;
  t_peer_link = 0;
  std::lock_guard lock(g_mutex);
  g_out.clear();
  g_in.clear();
  g_side.clear();
  g_companion.clear();
  g_world.clear();
  g_status.peer.clear();
  g_status.peer_mod_version.clear();
  g_status.has_remote = false;
  g_status.ping_ms = 0;
}

// Nothing to pick up any more: the next session is a new one.
void ForgetLink() {
  t_down_since = 0;
  t_retry = 0;
  t_next_retry = 0;
  t_link_seen = 0;
}

uint32_t NewLinkId() {
  std::random_device rd;
  uint32_t id = rd() ^ (static_cast<uint32_t>(GetTickCount64()) * 2654435761u);
  return id ? id : 1;
}

// The link fields of the status, from the thread's own state (cheap; every loop pass).
void PublishLink() {
  const ULONGLONG now = GetTickCount64();
  const uint32_t window = g_auto_ms.load();
  std::lock_guard lock(g_mutex);
  const ULONGLONG down = t_down_since ? std::max<ULONGLONG>(now - t_down_since, 1) : 0;
  g_status.down_ms = static_cast<uint32_t>(std::min<ULONGLONG>(down, 0xFFFFFFFFull));
  const bool trying = t_down_since && !t_hosting && (t_next_retry != 0 || t_host != nullptr);
  g_status.reconnecting = trying;
  g_status.retry = t_retry;
  g_status.retry_left_ms = trying && down < window ? static_cast<uint32_t>(window - down) : 0;
}

void DoHost(uint16_t port, const std::string& bind_ip) {
  core::crash::last = "net.DoHost";
  CloseHost(kByeLeft);
  ForgetLink();
  t_rejected = false;
  t_reject_reason.clear();
  {
    std::lock_guard lock(g_mutex);
    g_status.hosting = true;
    g_status.resumed = false;
  }
  ENetAddress addr{};
  addr.host = ENET_HOST_ANY;
  if (!bind_ip.empty() && enet_address_set_host_ip(&addr, bind_ip.c_str()) != 0) {
    SetPhase(Phase::Error, "bad bind address: " + bind_ip);
    return;
  }
  addr.port = port;
  // 2 peer slots: one player, plus one spare so a third party can be told "session full".
  t_host = enet_host_create(&addr, 2, proto::kChannels, 0, 0);
  if (t_host) t_host->mtu = kMtu;  // must be set before any peer connects
  if (!t_host) {
    SetPhase(Phase::Error, "cannot listen on UDP port " + std::to_string(port) + " (in use?)");
    return;
  }
  t_hosting = true;
  t_port = port;
  t_link_id = NewLinkId();
  t_had_joiner = false;
  SetPhase(Phase::Hosting, "waiting for a player on UDP port " + std::to_string(port));
}

// Starts one connection attempt to the last Join target. `again`: a try after a dropped link
// (the wording only). False with `why` if it could not even start.
bool StartConnect(bool again, std::string& why) {
  CloseHost();
  const std::string& host = t_join_host;
  char n[24] = "";
  if (again) std::snprintf(n, sizeof(n), " (try %d)", t_retry);
  // A host name (e.g. Tailscale MagicDNS) can take seconds to resolve and blocks this thread:
  // show it, so the overlay disables Host/Join meanwhile instead of looking stuck.
  SetPhase(Phase::Connecting, (again ? "link lost: looking up " : "looking up ") + host + "..." + n);
  ENetAddress addr{};
  if (enet_address_set_host(&addr, host.c_str()) != 0) {
    why = "bad address: " + host;
    return false;
  }
  addr.port = t_join_port;
  t_host = enet_host_create(nullptr, 1, proto::kChannels, 0, 0);
  if (t_host) t_host->mtu = kMtu;
  if (!t_host) {
    why = "cannot create a UDP socket";
    return false;
  }
  t_peer = enet_host_connect(t_host, &addr, proto::kChannels, 0);
  if (!t_peer) {
    why = "connect failed";
    CloseHost();
    return false;
  }
  // ENet only checks timeouts when a resend is due (0.5, 1.5, 3.5, 7.5, 15.5 s), so a 5 s
  // maximum gives up at ~7.5 s. OnConnect() relaxes it to 8 s for the live session.
  enet_peer_timeout(t_peer, 32, 3000, 5000);
  SetPhase(Phase::Connecting, (again ? "link lost: connecting again to " : "connecting to ") + AddrString(addr) + n);
  return true;
}

void DoJoin(const std::string& host, uint16_t port, bool rejoin = false) {
  core::crash::last = "net.DoJoin";
  CloseHost(rejoin ? 0 : kByeLeft);
  t_rejected = false;
  t_reject_reason.clear();
  // The same host as before: a dropped session there can still be picked up (the link id we
  // remember decides, see proto::Link). Another host: nothing to pick up.
  if (host != t_join_host || port != t_join_port) ForgetLink();
  t_join_host = host;
  t_join_port = port;
  t_retry = 0;
  t_next_retry = 0;
  {
    std::lock_guard lock(g_mutex);
    g_status.hosting = false;
    g_status.last_host = host;
    g_status.last_port = port;
  }
  std::string why;
  if (!StartConnect(false, why)) SetPhase(Phase::Error, why);
}

// Joiner: the link is down and the same host is expected back. Plan the next try, or stop
// trying by itself once the AutoReconnect time is used up (Rejoin still works after that).
void PlanRetry(const std::string& what) {
  const ULONGLONG now = GetTickCount64();
  const uint32_t window = g_auto_ms.load();
  if (window && now - t_down_since < window) {
    t_next_retry = now + kRetryGapMs;
    SetPhase(Phase::Connecting, what + ": trying again in a moment");
    return;
  }
  t_next_retry = 0;
  SetPhase(Phase::Error, window ? what + ": the host did not answer for " + std::to_string(window / 1000) +
                                      " s. Press Rejoin to try again"
                                : what + ". Press Rejoin to connect again");
}

void DoRetry() {
  core::crash::last = "net.DoRetry";
  t_next_retry = 0;
  ++t_retry;
  std::string why;
  if (!StartConnect(true, why)) PlanRetry("link lost (" + why + ")");
}

void Reject(const std::string& reason) {
  Log(1, "Rejecting peer: %s", reason.c_str());
  Send(proto::Encode(proto::Reject{reason}), proto::kChanReliable, true);
  enet_peer_disconnect_later(t_peer, 0);  // after the Reject is delivered
  t_rejected = true;
  t_reject_reason = reason;
  SetPhase(Phase::Error, "rejected peer: " + reason);
}

void RefuseFull(ENetPeer* peer) {
  Log(1, "Extra connection from %s refused (session full)", AddrString(peer->address).c_str());
  SendTo(peer, proto::Encode(proto::Reject{"session full: the host already has a player"}),
         proto::kChanReliable, true);
  enet_peer_disconnect_later(peer, 0);
}

// `peer` is our one player from now on: say who we are (Link first, then Hello).
void Adopt(ENetPeer* peer) {
  t_peer = peer;
  t_peer_ok = false;
  t_live = false;
  t_peer_link = 0;
  enet_peer_timeout(peer, 32, 3000, 8000);  // drop a silent peer after ~8 s
  {
    std::lock_guard lock(g_mutex);
    g_status.peer = AddrString(peer->address);
    g_status.sent = g_status.received = 0;
  }
  // Link goes first on the same ordered channel: it is known when Hello makes the session.
  Send(proto::Encode(proto::Link{t_hosting ? t_link_id : t_link_seen}), proto::kChanReliable, true);
  proto::Hello h;
  h.mod_version = g_cfg.mod_version;
  h.exe_hash = g_cfg.exe_hash;
  Send(proto::Encode(h), proto::kChanReliable, true);
  SetPhase(Phase::Handshake, "checking versions with " + AddrString(peer->address));
}

void OnConnect(ENetPeer* peer) {
  core::crash::last = "net.OnConnect";
  if (t_hosting && t_peer && t_peer != peer) {
    if (t_challenger) return RefuseFull(peer);
    // Maybe our own player, back on a new connection: its Link decides (OnReceive).
    t_challenger = peer;
    t_challenger_since = GetTickCount64();
    enet_peer_timeout(peer, 32, 3000, 8000);
    Log(0, "A second connection from %s while a player is connected: waiting for it to say who it is",
        AddrString(peer->address).c_str());
    return;
  }
  Adopt(peer);
}

// What both ways of losing our player share (a disconnect event, or its own new connection
// replacing a dead one).
void PeerGone() {
  t_peer = nullptr;
  t_peer_ok = false;
  t_peer_link = 0;
  std::lock_guard lock(g_mutex);
  g_status.has_remote = false;
  g_status.peer.clear();
  g_status.ping_ms = 0;
  g_out.clear();
  g_in.clear();
  g_side.clear();
  g_companion.clear();
  g_world.clear();
}

// Host: the second connection has shown the id of this hosting run, so it is the player we
// have, on a new connection. The old one (dead on its side already) is dropped without waiting
// for its timeout.
void ReplacePeer() {
  ENetPeer* fresh = t_challenger;
  t_challenger = nullptr;
  Log(0, "Our player is back on a new connection (%s): the old one is dropped", AddrString(fresh->address).c_str());
  if (t_peer) enet_peer_reset(t_peer);  // no event follows a reset
  if (t_live && !t_down_since) t_down_since = GetTickCount64();
  PeerGone();
  Adopt(fresh);
}

void OnReceive(ENetPeer* peer, const uint8_t* data, size_t size) {
  if (peer == t_challenger && t_challenger) {
    // The first thing a second connection sends decides: the id of this hosting run (our
    // player on a new connection) or anything else (somebody else: the session is full).
    proto::Link l;
    if (proto::PeekType(data, size) == proto::Type::Link && proto::Decode(data, size, l) && l.link != 0 &&
        l.link == t_link_id && t_had_joiner) {
      ReplacePeer();
      t_peer_link = l.link;
    } else {
      t_challenger = nullptr;
      RefuseFull(peer);
    }
    return;
  }
  if (peer != t_peer) return;
  const auto type = proto::PeekType(data, size);
  if (!type) return;  // not ours: ignore silently
  switch (*type) {
    case proto::Type::Link: {
      proto::Link l;
      if (proto::Decode(data, size, l) && !t_peer_ok) t_peer_link = l.link;  // only before Hello
      return;
    }
    case proto::Type::Hello: {
      proto::Hello h;
      if (!proto::Decode(data, size, h)) return Reject("malformed hello");
      if (h.version != proto::kVersion)
        return Reject("protocol version " + std::to_string(h.version) + " vs ours " +
                      std::to_string(proto::kVersion) + ": update the mod on both PCs");
      if (_stricmp(h.exe_hash.c_str(), g_cfg.exe_hash.c_str()) != 0)
        return Reject("different game exe (" + h.exe_hash.substr(0, 8) + "... vs ours " +
                      g_cfg.exe_hash.substr(0, 8) + "...): both PCs need the same game build");
      if (h.mod_version != g_cfg.mod_version)
        Log(1, "Peer runs mod %s, we run %s (protocol matches, continuing)",
            h.mod_version.c_str(), g_cfg.mod_version.c_str());
      if (t_peer_ok) return;  // a second Hello on a live session changes nothing
      t_peer_ok = true;
      // The session continues the one before it when the two Links name the same host run:
      // the host has had a player in this run and that player shows the run's id.
      const bool resumed = t_peer_link != 0 &&
                           (t_hosting ? (t_had_joiner && t_peer_link == t_link_id) : t_peer_link == t_link_seen);
      if (t_hosting) t_had_joiner = true;
      else t_link_seen = t_peer_link;
      t_live = true;
      t_down_since = 0;
      t_retry = 0;
      t_next_retry = 0;
      {
        std::lock_guard lock(g_mutex);
        g_status.peer_mod_version = h.mod_version;
        g_status.hosting = t_hosting;
        g_status.resumed = resumed;
        ++g_status.session;
      }
      SetPhase(Phase::Connected, std::string(resumed ? "connected again to " : "connected to ") +
                                     AddrString(peer->address) + (resumed ? " (the session continues)" : ""));
      return;
    }
    case proto::Type::Reject: {
      proto::Reject r;
      const std::string why = proto::Decode(data, size, r) ? r.reason : "(no reason)";
      t_rejected = true;
      t_reject_reason = "they rejected us: " + why;
      SetPhase(Phase::Error, "the other player rejected us: " + why);
      return;
    }
    case proto::Type::State: {
      if (!t_peer_ok) return;
      proto::State s;
      if (!proto::Decode(data, size, s)) return;
      t_last_remote = GetTickCount64();
      const uint32_t recv_ms = NowMs();
      std::lock_guard lock(g_mutex);
      g_status.remote = std::move(s);
      g_status.remote_recv_ms = recv_ms;
      g_status.has_remote = true;
      ++g_status.received;
      return;
    }
    default: {  // everything else: queued for its reader on the game side
      const proto::Queue which = proto::QueueOf(*type);
      if (which == proto::Queue::None || !t_peer_ok) return;
      std::lock_guard lock(g_mutex);
      auto& q = which == proto::Queue::Side        ? g_side
                : which == proto::Queue::Companion ? g_companion
                : which == proto::Queue::World     ? g_world
                                                   : g_in;
      if (q.size() >= kMaxQueued) {
        q.pop_front();
        ++g_status.game_dropped;
      }
      q.push_back(GameMsg{std::vector<uint8_t>(data, data + size), NowMs()});
      ++g_status.game_received;
      return;
    }
  }
}

// `bye`: what the other side's goodbye carried (kByeLeft), 0 for a link that died.
void OnDisconnect(ENetPeer* peer, uint32_t bye = 0) {
  core::crash::last = "net.OnDisconnect";
  if (peer == t_challenger) {
    t_challenger = nullptr;
    return;
  }
  if (peer != t_peer) return;  // an extra connection we refused
  const bool was_live = t_live;
  const bool left = bye == kByeLeft;
  t_live = false;
  PeerGone();
  if (t_hosting) {
    // Keep listening: the other player may reconnect (an open socket is never "Error").
    // A rejection stays visible in the detail text. A player that was in a live session is
    // expected back: what the game side knows about the fight is kept for it (game/resume.h).
    const std::string port = std::to_string(t_port);
    if (t_rejected)
      SetPhase(Phase::Hosting, "waiting on UDP port " + port +
                                   " (last player rejected: " + t_reject_reason + ")");
    else if (was_live && !left) {
      if (!t_down_since) t_down_since = GetTickCount64();
      SetPhase(Phase::Hosting, "the other player's link dropped; waiting for them on UDP port " + port);
    } else {
      t_down_since = 0;  // it left on purpose (or never got in): nobody is expected back
      SetPhase(Phase::Hosting, "player left; waiting on UDP port " + port);
    }
    t_rejected = false;
    return;
  }
  CloseHost();
  if (t_rejected) {  // the Error phase and its reason are already set
    ForgetLink();
    return;
  }
  if (left) {  // the host stopped hosting on purpose: nothing to go back to
    ForgetLink();
    return SetPhase(Phase::Error, "the host ended the session");
  }
  // A session that was live is tried again by itself (and every try that fails plans the next
  // one); a first connection that never came up is an error as before.
  if (was_live && !t_down_since) {
    t_down_since = GetTickCount64();
    t_retry = 0;
  }
  if (!t_down_since) return SetPhase(Phase::Error, "disconnected (host unreachable, closed or timed out)");
  PlanRetry("link lost");
}

void ProcessCommands() {
  std::deque<Command> cmds;
  {
    std::lock_guard lock(g_mutex);
    cmds.swap(g_commands);
  }
  // Every command starts from scratch (CloseHost), so only the newest one matters: this also
  // absorbs double clicks queued while the thread was busy (e.g. resolving a host name).
  if (cmds.empty()) return;
  if (cmds.size() > 1) Log(0, "Skipping %zu superseded command(s)", cmds.size() - 1);
  {
    const Command& c = cmds.back();
    switch (c.kind) {
      case Command::kHost: DoHost(c.port, c.host); break;
      case Command::kJoin: DoJoin(c.host, c.port); break;
      case Command::kRejoin:
        if (t_hosting || t_join_host.empty()) break;  // only a joiner has somewhere to go back to
        DoJoin(std::string(t_join_host), t_join_port, true);
        break;
      case Command::kDisconnect:
        core::crash::last = "net.disconnect";
        CloseHost(kByeLeft);
        ForgetLink();
        t_rejected = false;
        t_reject_reason.clear();
        {
          std::lock_guard lock(g_mutex);
          g_status.hosting = false;
          g_status.resumed = false;
        }
        SetPhase(Phase::Idle, "not connected");
        break;
    }
  }
}

void SendGameQueued() {
  std::deque<OutMsg> out;
  {
    std::lock_guard lock(g_mutex);
    out.swap(g_out);
    if (!t_peer || !t_peer_ok) return;  // not connected: drop them
    g_status.game_sent += static_cast<uint32_t>(out.size());
  }
  for (const OutMsg& m : out)
    Send(m.bytes, m.reliable ? proto::kChanReliable : proto::kChanEnemies, m.reliable);
}

void SendStateIfDue() {
  if (!t_peer || !t_peer_ok) return;
  // Fixed schedule (not "50 ms since the last send"): GetTickCount64 ticks every ~15.6 ms,
  // which would otherwise round each interval up to 62.5 ms (16 Hz instead of 20).
  const ULONGLONG now = GetTickCount64();
  if (now < t_next_send) return;
  t_next_send = (now - t_next_send > 4 * kSendIntervalMs) ? now + kSendIntervalMs
                                                          : t_next_send + kSendIntervalMs;
  proto::State s;
  {
    std::lock_guard lock(g_mutex);
    if (!g_has_local) return;
    s = g_local;
    ++g_status.sent;
    g_status.ping_ms = t_peer->roundTripTime;
    g_status.remote_age_ms = g_status.has_remote ? static_cast<uint32_t>(now - t_last_remote) : 0;
  }
  s.seq = ++t_seq;
  Send(proto::Encode(s), proto::kChanState, false);
}

DWORD WINAPI NetThread(LPVOID) {
  core::crash::network = GetCurrentThreadId();
  Log(0, "Network thread started (ENet %u.%u.%u, protocol %u)", ENET_VERSION_MAJOR,
      ENET_VERSION_MINOR, ENET_VERSION_PATCH, proto::kVersion);
  while (!g_stop.load()) {
    ProcessCommands();
    PublishLink();
    if (!t_host) {
      if (t_next_retry && GetTickCount64() >= t_next_retry) DoRetry();
      else Sleep(20);
      continue;
    }
    if (t_challenger && GetTickCount64() - t_challenger_since > kChallengerMs) {
      ENetPeer* late = t_challenger;  // it never said who it is
      t_challenger = nullptr;
      RefuseFull(late);
    }
    if (g_test_drop.exchange(false) && t_peer && t_peer_ok) {
      Log(1, "TEST: dropping the link without telling the other side");
      ENetPeer* gone = t_peer;
      enet_peer_reset(gone);
      OnDisconnect(gone);
      continue;
    }
    ENetEvent ev;
    // Wait up to 5 ms for traffic, then drain whatever else is queued without waiting.
    int r = enet_host_service(t_host, &ev, 5);
    while (r > 0) {
      switch (ev.type) {
        case ENET_EVENT_TYPE_CONNECT: OnConnect(ev.peer); break;
        case ENET_EVENT_TYPE_RECEIVE:
          OnReceive(ev.peer, ev.packet->data, ev.packet->dataLength);
          enet_packet_destroy(ev.packet);
          break;
        case ENET_EVENT_TYPE_DISCONNECT: OnDisconnect(ev.peer, ev.data); break;
        default: break;
      }
      if (!t_host) break;  // a handler closed the host
      r = enet_host_check_events(t_host, &ev);
    }
    if (r < 0) Log(2, "enet_host_service failed");
    if (t_host) SendGameQueued();
    if (t_host) SendStateIfDue();
  }
  CloseHost(kByeLeft);
  enet_deinitialize();
  Log(0, "Network thread stopped");
  return 0;
}

void Push(Command c) {
  std::lock_guard lock(g_mutex);
  g_commands.push_back(std::move(c));
}

}  // namespace

const char* PhaseName(Phase p) {
  switch (p) {
    case Phase::Idle: return "Idle";
    case Phase::Hosting: return "Hosting";
    case Phase::Connecting: return "Connecting";
    case Phase::Handshake: return "Handshake";
    case Phase::Connected: return "Connected";
    case Phase::Error: return "Error";
  }
  return "?";
}

void SetLogger(LogFn fn) { g_log = fn ? fn : &StderrLog; }

bool Start(const Config& cfg) {
  std::lock_guard lock(g_mutex);
  if (g_thread) return true;
  if (enet_initialize() != 0) {
    g_status.phase = Phase::Error;
    g_status.detail = "ENet failed to initialize (Winsock)";
    return false;
  }
  g_cfg = cfg;
  g_stop = false;
  g_status.detail = "not connected";
  g_thread = CreateThread(nullptr, 0, NetThread, nullptr, 0, nullptr);
  return g_thread != nullptr;
}

void Host(uint16_t port, const std::string& bind_ip) { Push({Command::kHost, bind_ip, port}); }
void Join(const std::string& host, uint16_t port) { Push({Command::kJoin, host, port}); }
void Disconnect() { Push({Command::kDisconnect, {}, 0}); }
void Rejoin() { Push({Command::kRejoin, {}, 0}); }
void SetAutoReconnect(uint32_t seconds) { g_auto_ms = std::min<uint32_t>(seconds, 3600) * 1000; }
uint32_t AutoReconnect() { return g_auto_ms.load() / 1000; }
void TestDropLink() { g_test_drop = true; }

void Shutdown() {
  HANDLE t;
  {
    std::lock_guard lock(g_mutex);
    t = g_thread;
    g_thread = nullptr;
  }
  if (!t) return;
  g_stop = true;
  WaitForSingleObject(t, 5000);
  CloseHandle(t);
}

uint32_t NowMs() {
  static const LONGLONG freq = [] {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return f.QuadPart;
  }();
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  return static_cast<uint32_t>(now.QuadPart / freq * 1000 + now.QuadPart % freq * 1000 / freq);
}

void SetLocalState(const proto::State& s) {
  std::lock_guard lock(g_mutex);
  g_local = s;
  g_has_local = true;
}

void SendGame(std::vector<uint8_t> bytes, bool reliable) {
  std::lock_guard lock(g_mutex);
  if (g_out.size() >= kMaxQueued) {
    g_out.pop_front();
    ++g_status.game_dropped;
  }
  g_out.push_back({std::move(bytes), reliable});
}

std::vector<GameMsg> TakeGame() {
  std::lock_guard lock(g_mutex);
  std::vector<GameMsg> out(std::make_move_iterator(g_in.begin()), std::make_move_iterator(g_in.end()));
  g_in.clear();
  return out;
}

std::vector<GameMsg> TakeSide() {
  std::lock_guard lock(g_mutex);
  std::vector<GameMsg> out(std::make_move_iterator(g_side.begin()), std::make_move_iterator(g_side.end()));
  g_side.clear();
  return out;
}

std::vector<GameMsg> TakeCompanion() {
  std::lock_guard lock(g_mutex);
  std::vector<GameMsg> out(std::make_move_iterator(g_companion.begin()), std::make_move_iterator(g_companion.end()));
  g_companion.clear();
  return out;
}

std::vector<GameMsg> TakeWorld() {
  std::lock_guard lock(g_mutex);
  std::vector<GameMsg> out(std::make_move_iterator(g_world.begin()), std::make_move_iterator(g_world.end()));
  g_world.clear();
  return out;
}

Status GetStatus() {
  std::lock_guard lock(g_mutex);
  return g_status;
}

namespace {
std::string Utf8(const wchar_t* w) {
  char buf[256] = {};
  if (w) WideCharToMultiByte(CP_UTF8, 0, w, -1, buf, sizeof(buf) - 1, nullptr, nullptr);
  return buf;
}

std::string Ipv4String(const in_addr& a) {
  char ip[INET_ADDRSTRLEN] = {};
  inet_ntop(AF_INET, &a, ip, sizeof(ip));
  return ip;
}

// Which local address Windows would use as the source when talking to another machine on
// the subnet of `addr` (host order), or 0 if that cannot be determined.
uint32_t BestSourceForSubnet(uint32_t addr, uint8_t prefix) {
  if (prefix == 0 || prefix >= 31) return 0;  // /31, /32 (e.g. Tailscale): no neighbours
  const uint32_t mask = ~0u << (32 - prefix);
  uint32_t probe = (addr & mask) + 1;
  if (probe == addr) ++probe;
  SOCKADDR_INET dst{};
  dst.Ipv4.sin_family = AF_INET;
  dst.Ipv4.sin_addr.s_addr = htonl(probe);
  MIB_IPFORWARD_ROW2 route{};
  SOCKADDR_INET src{};
  if (GetBestRoute2(nullptr, 0, nullptr, &dst, 0, &route, &src) != NO_ERROR) return 0;
  if (src.si_family != AF_INET) return 0;
  return ntohl(src.Ipv4.sin_addr.s_addr);
}
}  // namespace

std::vector<LocalAddr> LocalIPv4() {
  std::vector<LocalAddr> out;
  ULONG size = 16 * 1024;
  std::vector<unsigned char> buf;
  ULONG rc = ERROR_BUFFER_OVERFLOW;
  for (int i = 0; i < 3 && rc == ERROR_BUFFER_OVERFLOW; ++i) {
    buf.resize(size);
    rc = GetAdaptersAddresses(AF_INET,
                              GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                                  GAA_FLAG_SKIP_DNS_SERVER,
                              nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data()), &size);
  }
  if (rc != NO_ERROR) return out;
  for (auto* a = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data()); a; a = a->Next) {
    if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
    const std::string name = Utf8(a->FriendlyName);
    // The description ("Tailscale Tunnel") survives the user renaming the connection.
    const bool ts = name.find("Tailscale") != std::string::npos ||
                    Utf8(a->Description).find("Tailscale") != std::string::npos;
    for (auto* u = a->FirstUnicastAddress; u; u = u->Next) {
      if (u->Address.lpSockaddr->sa_family != AF_INET) continue;
      const auto* sin = reinterpret_cast<const sockaddr_in*>(u->Address.lpSockaddr);
      const uint32_t h = ntohl(sin->sin_addr.s_addr);
      LocalAddr la;
      la.ip = Ipv4String(sin->sin_addr);
      la.adapter = name;
      la.tailscale_adapter = ts;
      la.cgnat = (h & 0xFFC00000u) == 0x64400000u;  // 100.64.0.0/10
      la.link_local = (h & 0xFFFF0000u) == 0xA9FE0000u;  // 169.254.0.0/16
      if (!la.link_local) {
        const uint32_t best = BestSourceForSubnet(h, u->OnLinkPrefixLength);
        if (best && best != h) {
          in_addr b{};
          b.s_addr = htonl(best);
          la.reply_from = Ipv4String(b);
        }
      }
      out.push_back(std::move(la));
    }
  }
  return out;
}

}  // namespace it::net
