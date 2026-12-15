#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "net/protocol.h"

// Co-op transport (Phase 3): ENet over UDP, direct IP, exactly one remote player.
// Internet play is meant to run over Tailscale (join the host's 100.x address or MagicDNS
// name; Join() resolves host names), so no port forwarding is needed. See README.md.
// All ENet work happens on one network thread. Other threads talk to it only through the
// functions below (commands in, a status snapshot out); nothing here touches the game.
namespace it::net {

inline constexpr uint16_t kDefaultPort = 7777;
inline constexpr uint32_t kSendIntervalMs = 50;  // 20 Hz state

enum class Phase { Idle, Hosting, Connecting, Handshake, Connected, Error };
const char* PhaseName(Phase p);

struct Config {
  std::string mod_version;
  std::string exe_hash;  // SHA-256 hex of the local exe; the peer must match
};

// level: 0 info, 1 warn, 2 error. Called from the network thread.
using LogFn = void (*)(int level, const char* msg);
void SetLogger(LogFn fn);  // default: stderr

// Starts the network thread (idempotent). Returns false if ENet fails to initialize.
bool Start(const Config& cfg);
// Listen for one player. bind_ip "" = all interfaces (what real hosting needs; Windows asks
// to allow it through the firewall the first time); "127.0.0.1" = this PC only (tests).
void Host(uint16_t port, const std::string& bind_ip = "");
void Join(const std::string& host, uint16_t port);  // IP or host name (e.g. Tailscale MagicDNS)
void Disconnect();                                // back to Idle
// Protocol 9, the joiner: connect again to the host of the last Join, as the same player (the
// session continues if that host is still in the same hosting run). Nothing happens without an
// earlier Join. The network thread also does this by itself when a live session drops, every
// few seconds for AutoReconnect seconds (default 60; 0 = never).
void Rejoin();
void SetAutoReconnect(uint32_t seconds);
uint32_t AutoReconnect();
// Tools and tests only: forget the other side without telling it, as a dead line would. The
// other side notices by its own timeout (about 8 s).
void TestDropLink();
void Shutdown();                                  // stop the thread (tools; the DLL never calls it)

// Monotonic milliseconds (QueryPerformanceCounter; wraps like any uint32 clock). The clock
// for proto::State::time_ms and Status::remote_recv_ms. Any thread.
uint32_t NowMs();

// Latest local player state; the network thread sends it at 20 Hz while connected.
void SetLocalState(const proto::State& s);

// Phase 5 combat messages (proto types EnemySpawn..Hit, already encoded). Any thread.
// Queued for the network thread, sent only while Connected (dropped otherwise). reliable=true
// goes on the reliable ordered channel, false on the unreliable sequenced enemy channel.
void SendGame(std::vector<uint8_t> bytes, bool reliable);
// A combat message as received: the raw packet (decode with proto::Decode) and NowMs() when the
// network thread received it. Interpolation needs the arrival time, not the time the game side
// got round to taking it (up to one sampler tick later).
struct GameMsg {
  std::vector<uint8_t> bytes;
  uint32_t recv_ms = 0;
  const uint8_t* data() const { return bytes.data(); }
  size_t size() const { return bytes.size(); }
};
// Combat messages received from the peer since the last call, in arrival order. Capped: the
// oldest are dropped if nobody takes them.
std::vector<GameMsg> TakeGame();
// The messages about the players themselves (proto::kFirstSideType and later: Action, Money,
// Place), kept apart from the combat messages so each has one reader (game/side.cpp).
// Send them with SendGame. Capped like TakeGame.
std::vector<GameMsg> TakeSide();
// Protocol 9: the messages about Elizabeth (Companion, Toss), read by game/liz.cpp.
std::vector<GameMsg> TakeCompanion();
// Protocol 11: the messages about the world's turrets (Turret), read by game/turrets.cpp.
std::vector<GameMsg> TakeWorld();

struct Status {
  Phase phase = Phase::Idle;
  bool hosting = false;  // this PC listens (the host); false = joined someone, or idle
  uint32_t session = 0;  // +1 every time a peer passes the handshake (resend per-session state)
  // Protocol 9: a link that can be picked up again.
  // resumed: the session that is up now continues the one before it: the same host run and the
  // same joiner (proto::Link), so both sides may keep what they knew (game/resume.h).
  bool resumed = false;
  // down_ms > 0: a live session dropped this long ago and the same player is expected back
  // (the host: it still listens; the joiner: it is trying again, or waits for Rejoin). 0 while
  // connected, after Host / Join to another address / Disconnect, and before any session.
  uint32_t down_ms = 0;
  bool reconnecting = false;   // the joiner: trying again by itself
  int retry = 0;               // the joiner: which try since the link dropped
  uint32_t retry_left_ms = 0;  // the joiner: how much longer it keeps trying by itself
  std::string last_host;       // the joiner: where Rejoin goes ("" = nowhere yet)
  uint16_t last_port = 0;
  std::string detail;  // human-readable: what we are doing / why it failed
  std::string peer;    // "ip:port"
  std::string peer_mod_version;
  uint32_t ping_ms = 0;
  uint32_t sent = 0, received = 0;  // state packets
  uint32_t game_sent = 0, game_received = 0, game_dropped = 0;  // combat messages
  bool has_remote = false;
  proto::State remote;
  uint32_t remote_age_ms = 0;  // since the last remote state arrived (refreshed at 20 Hz)
  uint32_t remote_recv_ms = 0;  // NowMs() when `remote` arrived
};
Status GetStatus();

// This PC's IPv4 addresses on adapters that are up (loopback excluded), for the host to read
// out to the other player.
struct LocalAddr {
  std::string ip;
  std::string adapter;             // friendly name, e.g. "Ethernet 4", "Tailscale"
  bool tailscale_adapter = false;  // friendly name or description contains "Tailscale"
  bool cgnat = false;              // in 100.64.0.0/10 (Tailscale's range, also carrier NAT)
  bool link_local = false;         // 169.254.x.x: no DHCP lease, unusable
  // Non-empty when Windows would send replies for this subnet from ANOTHER local address
  // (two adapters on one network). ENet ignores replies from an unexpected address, so the
  // joiner must be given reply_from instead.
  std::string reply_from;
};
std::vector<LocalAddr> LocalIPv4();

}  // namespace it::net
