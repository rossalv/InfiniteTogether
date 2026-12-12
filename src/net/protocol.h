#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// Wire format (Phase 3). Little-endian, explicitly serialized field by field: never memcpy a
// struct onto the wire. Every packet: u32 magic 'ITCO', u8 type, then the body.
// Strings: u8 length + bytes (max kMaxStr, no terminator).
namespace it::net::proto {

inline constexpr uint32_t kMagic = 0x4F435449;  // "ITCO"
inline constexpr uint16_t kVersion = 2;          // bump on ANY wire change
inline constexpr size_t kMaxStr = 96;

// ENet channels.
inline constexpr uint8_t kChanReliable = 0;  // Hello, Reject
inline constexpr uint8_t kChanState = 1;     // State (unreliable, sequenced)
inline constexpr uint8_t kChannels = 2;

enum class Type : uint8_t { Hello = 1, Reject = 2, State = 3 };

// Both sides send Hello on connect; each side validates the other's.
struct Hello {
  uint16_t version = kVersion;
  std::string mod_version;
  std::string exe_hash;  // SHA-256 hex of the peer's BioShockInfinite.exe
};

struct Reject {
  std::string reason;
};

// The sender's local player, ~20 Hz.
struct State {
  uint32_t seq = 0;
  bool has_pawn = false;
  std::string map;   // outermost package of the player controller, e.g. "DLCA_Master_P"
  std::string base;  // name of the actor the pawn stands on; "" = none/world
  int32_t section = -1;  // Actor.XFloatingSectionIndex of the pawn; loc is in that space
  // Sender's clock (net::NowMs) when loc/rot were read. The receiver interpolates on this
  // timeline, so uneven packet arrival does not show as uneven movement.
  uint32_t time_ms = 0;
  float loc[3] = {};
  int32_t rot[3] = {};  // pitch, yaw, roll in UE units (65536 = 360 deg)
  float health = 0, health_max = 0;
};

std::vector<uint8_t> Encode(const Hello& m);
std::vector<uint8_t> Encode(const Reject& m);
std::vector<uint8_t> Encode(const State& m);

// Returns the type if the header is valid, else nullopt.
std::optional<Type> PeekType(const uint8_t* data, size_t size);
// Decoders return false on any malformed input (short, overlong string, non-finite float,
// trailing bytes). Strings are sanitized to printable ASCII.
bool Decode(const uint8_t* data, size_t size, Hello& out);
bool Decode(const uint8_t* data, size_t size, Reject& out);
bool Decode(const uint8_t* data, size_t size, State& out);

}  // namespace it::net::proto
