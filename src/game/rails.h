#pragma once
#include <cstdint>
#include <initializer_list>
#include <string>

#include "net/protocol.h"

// 0.11.0: skylines, freight hooks, jumps and falls. Pure logic, no game or network dependencies,
// so tests/rails_test.cpp can exercise it.
//
// The sender judges how its player moves (proto::State.move) from what it reads of its pawn:
//  - Actor.Physics, by the NAME of its value in the game's own EPhysics enum (read at run time).
//    The game's script packages (docs/recon/classes_0.11.0.md, part 1b, static read) have
//    16 PHYS_XTBar while on a skyline or a freight hook, 17 PHYS_XTBarToGround during the drop
//    from a rail to the ground, and 2 PHYS_Falling for jumps and falls. A value named for a
//    skyline, a T-bar, a rail or a spline means riding; "...ToGround" means the drop (in the air).
//  - XPawn.TBarActor, the rail or hook ridden, by its archetype's name: freight hooks are
//    XTBarSplineActors made from Arc_XZiplines.XTBarSplineActor_Hangpoint (and prefabs named
//    Hangpoint_* / HangPoint_*), skylines from ZiplineSplineActorBasic.
//  - Actor.Base, the actor it hangs from or stands on, by name, for a build whose rider keeps
//    another physics value.
//  - Pawn.bIsCrouched.
// None of this is confirmed in the running game yet (docs/test_night_0.11.0.md has the step that
// logs it); until then a rider may show as plain walking or falling.
//
// The receiver's stand-in (game/puppet.cpp) then holds a pose instead of walking: the T-bar
// hang clip on a skyline or hook, the falling loop in the air. PoseFilter keeps a short jump or
// one odd sample from flickering the body between clips.
namespace it::game::rails {

namespace proto = net::proto;

inline std::string Upper(std::string s) {
  for (char& c : s)
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  return s;
}

inline bool HasAny(const std::string& upper, std::initializer_list<const char*> words) {
  for (const char* w : words)
    if (upper.find(w) != std::string::npos) return true;
  return false;
}

// What a physics value's name or a base actor's name says: kMoveRail, kMoveHook, or 0. An
// actor's name comes from its class ("XTBarSplineActor_3"); "rail" alone is not trusted there (a
// railing mesh actor), only in a physics value's name. A hook is an XTBarSplineActor too, so an
// actor named for a hang point or bollard counts as a hook first.
inline uint8_t RideOf(const std::string& name, bool is_actor = false) {
  const std::string u = Upper(name);
  if (u.empty()) return 0;
  if (is_actor && HasAny(u, {"HANGPOINT", "HANG_POINT", "BOLLARD"})) return proto::kMoveHook;
  if (HasAny(u, {"SKYLINE", "SKY_LINE", "TBAR", "T_BAR", "SPLINE", "ZIPLINE"}) ||
      (!is_actor && HasAny(u, {"RAIL"})))
    return proto::kMoveRail;
  if (HasAny(u, {"HOOK"})) return proto::kMoveHook;
  return 0;
}

// The drop from a rail to the ground (PHYS_XTBarToGround): in the air, not hanging.
inline bool IsDrop(const std::string& physics_name) {
  return HasAny(Upper(physics_name), {"TOGROUND", "TO_GROUND"});
}

// `ridden` = the archetype name of the actor XPawn.TBarActor points to ("" = none or not read).
inline uint8_t MoveOf(const std::string& physics_name, const std::string& base_name, bool crouched,
                      const std::string& ridden = "") {
  uint8_t move = 0;
  if (IsDrop(physics_name)) {
    move = proto::kMoveAir;
  } else if ((move = RideOf(physics_name)) != 0) {
    // A skyline physics value: a hook when the ridden actor is one.
    if (RideOf(ridden, true) == proto::kMoveHook) move = proto::kMoveHook;
  } else if ((move = RideOf(base_name, true)) == 0 && Upper(physics_name) == "PHYS_FALLING") {
    move = proto::kMoveAir;
  }
  if (crouched && !(move & (proto::kMoveRail | proto::kMoveHook))) move |= proto::kMoveCrouched;
  return move;
}

enum class Pose : uint8_t { Ground, Hang, Fall };

inline const char* PoseName(Pose p) {
  switch (p) {
    case Pose::Hang: return "hanging (skyline or hook)";
    case Pose::Fall: return "in the air";
    default: return "on the ground";
  }
}

// Hang shows at once and ends after kLeaveMs without a rail; Fall shows after kAirMs in the air
// (a hop stays a walk) and ends after kLeaveMs on the ground. A rider dropping off a skyline
// goes Hang -> Fall -> Ground.
struct PoseFilter {
  static constexpr uint32_t kAirMs = 250, kLeaveMs = 150;
  Pose pose = Pose::Ground;
  uint32_t air_since = 0, off_since = 0;
  bool in_air = false, off = false;

  Pose Step(uint8_t move, uint32_t now_ms) {
    const bool hang = (move & (proto::kMoveRail | proto::kMoveHook)) != 0;
    const bool air = !hang && (move & proto::kMoveAir) != 0;
    if (air) {
      if (!in_air) air_since = now_ms;
      in_air = true;
    } else {
      in_air = false;
    }
    Pose want = hang ? Pose::Hang : (air && now_ms - air_since >= kAirMs) ? Pose::Fall : Pose::Ground;
    if (want == pose) {
      off = false;
      return pose;
    }
    // Into Hang, or from Ground into Fall: at once. Out of Hang or Fall: after kLeaveMs.
    const bool leaving = pose == Pose::Hang || (pose == Pose::Fall && want == Pose::Ground);
    if (!leaving) {
      pose = want;
      off = false;
      return pose;
    }
    if (!off) {
      off = true;
      off_since = now_ms;
    }
    if (now_ms - off_since >= kLeaveMs) {
      // Leaving a rail in the air: fall at once (no new kAirMs wait).
      pose = hang ? Pose::Hang : air ? Pose::Fall : Pose::Ground;
      off = false;
    }
    return pose;
  }
};

}  // namespace it::game::rails
