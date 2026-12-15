#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace it::game {

struct PlayerSnapshot {
  std::string ue_status;
  bool ue_ready = false;
  bool has_pc = false;
  bool has_pawn = false;
  uintptr_t pc = 0, pawn = 0;  // raw pointers: re-validate (objects::IsValid) before use
  std::string map;
  std::string pc_name;
  std::string pawn_name;
  std::string pawn_class_chain;  // e.g. "XPlayerPawn > XPawn > GamePawn > Pawn > Actor"
  float location[3] = {};
  uint32_t sample_ms = 0;  // net::NowMs() when location/rotation were read
  int rotation[3] = {};  // pitch, yaw, roll in UE units (65536 = 360 deg)
  int floating_section = -1;  // Actor.XFloatingSectionIndex of the pawn (-1 = unknown)
  std::string base;  // name of Actor.Base (what the pawn stands on), "" = none/world
  bool has_health = false;
  float health = 0, health_max = 0;
  // 0.11.0 (game/rails.h): Actor.Physics as read (255 = not read), its name in the game's
  // EPhysics enum, Pawn.bIsCrouched, and the judgement sent as proto::State.move.
  uint8_t physics = 255;
  std::string physics_name;
  bool crouched = false;
  uint8_t move = 0;
  // 0.13.0 (protocol 11, game/rails.h RailTrack): where on a skyline, while `move` has
  // kMoveRail: XPawn.CurrentPathInfo.CurrentPosition (the rail piece's full path, the distance
  // along it, the point there) and CurrentPathInfo.Speed. "" = not on a rail, or not readable.
  std::string rail;
  float rail_dist = 0, rail_speed = 0;
  int rail_section = -1;
  float rail_point[3] = {};
  std::vector<std::pair<std::string, std::string>> stats;  // health-like properties
  std::string last_dump;                                   // result of the last dump request
};

enum class DumpKind { None = 0, Names, Objects, Classes };

// Starts the background sampler thread: initializes UE access, then samples the local
// player ~20x per second. Read-only, SEH-guarded memory access; it never calls game code.
void StartSampler();

bool TapUse();
void SetTapUse(bool enabled);
void RequestTap();
PlayerSnapshot GetSnapshot();
void RequestDump(DumpKind kind);

}  // namespace it::game
