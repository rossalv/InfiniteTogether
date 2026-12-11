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
void Shutdown();                                  // stop the thread (tools; the DLL never calls it)

// Latest local player state; the network thread sends it at 20 Hz while connected.
void SetLocalState(const proto::State& s);

struct Status {
  Phase phase = Phase::Idle;
  std::string detail;  // human-readable: what we are doing / why it failed
  std::string peer;    // "ip:port"
  std::string peer_mod_version;
  uint32_t ping_ms = 0;
  uint32_t sent = 0, received = 0;  // state packets
  bool has_remote = false;
  proto::State remote;
  uint32_t remote_age_ms = 0;  // since the last remote state arrived
};
Status GetStatus();

// This PC's IPv4 addresses on adapters that are up (loopback excluded), for the host to read
// out. tailscale = inside 100.64.0.0/10 (Tailscale's CGNAT range).
struct LocalAddr {
  std::string ip;
  std::string adapter;
  bool tailscale = false;
};
std::vector<LocalAddr> LocalIPv4();

}  // namespace it::net
