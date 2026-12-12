#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "net/protocol.h"

// Pure decisions for steering a copy of an enemy that the other PC runs (game/steer.h): when it
// stands and when it walks, where its movement model is pointed, how far a crouching enemy's
// standing copy is raised, and which floating section a copy is moved into. No
// game or Windows dependencies, so tests/gait_test.cpp can exercise it.
//
// The rules follow the published notes of another BioShock Infinite co-op project, measured
// there on another exe build (github.com/cranebeaker/coop-anything,
// games/bioshock-infinite/NOTES.md, "Enemy locomotion, stops and turns on the client"):
// - an enemy whose Acceleration is zero does not walk, however fast it still moves (it is
//   stopping, or an animation carries it): its copy stands for as long as that lasts;
// - HasArrived alone comes 0.15 to 0.3 s after the stop began, or never, and can stay set while
//   the enemy already walks again: it makes the copy stand for at most kArrivedHoldMs.
namespace it::game::gait {

namespace proto = net::proto;

inline constexpr float kStartSpeed = 45.f;       // u/s; enemies walk at 150 and more
inline constexpr float kStopSpeed = 25.f;        // idle drift stays below
inline constexpr uint64_t kArrivedHoldMs = 1000;
inline constexpr float kMinAhead = 150.f;        // the steering point is at least this far away
inline constexpr float kDirSpeed = 10.f;         // below this speed the velocity has no direction
inline constexpr float kMaxSpeed = 2000.f;       // faster is a teleport or a bad value
inline constexpr float kMaxCrouchLift = 150.f;

// Per copy.
struct Decider {
  bool idle = true;
  uint64_t arrived_since = 0;  // when "arrived, but accelerating" began (0 = it is not)
};

// Should the copy stand now? `flags`: the sender's Gait flags (0 = it sent none: speed alone,
// with hysteresis). `speed`: the sender's horizontal speed in units/s.
inline bool Idle(Decider& d, uint8_t flags, float speed, uint64_t now_ms) {
  if (!std::isfinite(speed)) speed = 0.f;
  if (flags & proto::kGaitAccel) {
    if (flags & proto::kGaitBraking) {
      d.arrived_since = 0;
      return d.idle = true;
    }
    if ((flags & proto::kGaitModel) && (flags & proto::kGaitArrived)) {
      if (!d.arrived_since) d.arrived_since = now_ms ? now_ms : 1;
      const uint64_t held = now_ms > d.arrived_since ? now_ms - d.arrived_since : 0;
      return d.idle = held < kArrivedHoldMs;
    }
    d.arrived_since = 0;
    return d.idle = false;
  }
  d.arrived_since = 0;
  if (d.idle) {
    if (speed > kStartSpeed) d.idle = false;
  } else if (speed < kStopSpeed) {
    d.idle = true;
  }
  return d.idle;
}

// Where a walking copy's movement model is pointed: one second ahead along the sender's
// velocity (at least kMinAhead away), in the copy's own coordinate space. At (almost) no speed
// the direction is the way the enemy faces. `yaw` in UE units (65536 = 360 degrees).
struct Ahead {
  float target[3] = {};
  float dir[2] = {1.f, 0.f};  // unit vector, horizontal
  float speed = 0.f;          // horizontal, clamped to [0, kMaxSpeed]
};
inline Ahead SteerAhead(const float loc[3], const float vel[3], int32_t yaw) {
  Ahead a;
  const float vx = std::isfinite(vel[0]) ? vel[0] : 0.f, vy = std::isfinite(vel[1]) ? vel[1] : 0.f;
  const float speed = std::sqrt(vx * vx + vy * vy);
  if (speed > kDirSpeed && std::isfinite(speed)) {
    a.dir[0] = vx / speed;
    a.dir[1] = vy / speed;
  } else {
    const float rad = static_cast<float>(yaw & 0xFFFF) * (6.2831853f / 65536.f);
    a.dir[0] = std::cos(rad);
    a.dir[1] = std::sin(rad);
  }
  a.speed = std::isfinite(speed) ? std::min(speed, kMaxSpeed) : 0.f;
  const float ahead = std::max(a.speed, kMinAhead);
  a.target[0] = loc[0] + a.dir[0] * ahead;
  a.target[1] = loc[1] + a.dir[1] * ahead;
  a.target[2] = loc[2];
  return a;
}

// ---- the movement model part of a Gait ---------------------------------------------------------
// Each enum travels in a nibble; a value that does not fit means "model not read" (never seen:
// EXPedalType, EXMovementType and EXMovementIntention have a handful of values each).
struct Model {
  uint8_t intent = 0;                        // DesiredMovementIntention
  uint8_t move = 0, move_override = 0;       // DesiredMovementType, OverrideDesiredMovementType
  uint8_t pedal = 0, pedal_actual = 0;       // DesiredPedalType, ActualPedalType
  bool arrived = false, manage = false, overriding = false;
};

// Adds the model part to `g` (kGaitModel and its bits). False, and `g` untouched, if a value
// does not fit.
inline bool PackModel(const Model& m, proto::Gait& g) {
  if (m.intent > 15 || m.move > 15 || m.move_override > 15 || m.pedal > 15 || m.pedal_actual > 15) return false;
  g.flags = static_cast<uint8_t>(g.flags | proto::kGaitModel | (m.arrived ? proto::kGaitArrived : 0) |
                                 (m.manage ? proto::kGaitManage : 0) | (m.overriding ? proto::kGaitOverride : 0));
  g.pedal = static_cast<uint8_t>(m.pedal | (m.pedal_actual << 4));
  g.move = static_cast<uint8_t>(m.move | (m.move_override << 4));
  g.intent = m.intent;
  return true;
}

// False if `g` carries no (usable) model part.
inline bool UnpackModel(const proto::Gait& g, Model& m) {
  if (!(g.flags & proto::kGaitModel) || g.intent > 15) return false;
  m.intent = g.intent;
  m.move = g.move & 15;
  m.move_override = static_cast<uint8_t>(g.move >> 4);
  m.pedal = g.pedal & 15;
  m.pedal_actual = static_cast<uint8_t>(g.pedal >> 4);
  m.arrived = (g.flags & proto::kGaitArrived) != 0;
  m.manage = (g.flags & proto::kGaitManage) != 0;
  m.overriding = (g.flags & proto::kGaitOverride) != 0;
  return true;
}

// ---- crouch ---------------------------------------------------------------------------------
// A crouching pawn's collision cylinder is shorter and its location (the cylinder's centre)
// lower by the difference of the half heights. A copy that stands while the sender's enemy
// crouches is raised by that much, so its feet stay on the floor. `standing` / `crouching`: the
// copy's own CylinderComponent.CollisionHeight and Pawn.CrouchHeight (0 = not read).
inline float CrouchLift(bool sender_crouched, bool copy_crouched, float standing, float crouching) {
  if (!sender_crouched || copy_crouched) return 0.f;
  if (!std::isfinite(standing) || !std::isfinite(crouching) || crouching <= 0.f || standing <= crouching) return 0.f;
  return std::min(standing - crouching, kMaxCrouchLift);
}

// ---- floating sections --------------------------------------------------------------------------
// Positions are relative to the floating section the enemy rides (0 = the level itself). In The
// O.P.S. Zeal the deck is section 1 and bobs up to 151 units every 8 s, at its own phase in each
// game (measured 2026-12-12), so a copy has to be put into the sender's section: placed in
// section 0 at the same numbers it floats above or sinks into the deck. The engine takes a pawn
// that was just moved out of section 1 again before the next frame (its Base is gone), so "the
// copy is in that section already" is not a usable test. A copy is moved into the sender's
// section if this game has shown that section on this map (the player's own pawn or an enemy was
// in it: `seen_here`), or if the copy is in it right now; into a section this game has never
// shown it is not moved, because moving an actor into a section that does not exist here can
// crash the game (per the notes above).
// Returns the section to pass to XSetFloatingLocationAndMoveActor, or -1: do not move the copy.
inline int MoveSection(int sender_section, int copy_section, bool seen_here) {
  if (sender_section <= 0) return 0;  // 0, or not sent (older logic: everything is in section 0)
  return sender_section == copy_section || seen_here ? sender_section : -1;
}

inline int8_t WireSection(int section) {
  return static_cast<int8_t>(section < 0 ? -1 : std::min<int>(section, proto::kMaxSection));
}

}  // namespace it::game::gait
