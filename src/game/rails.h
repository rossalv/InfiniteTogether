#pragma once
#include <algorithm>
#include <cmath>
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

// ---- 0.13.0 (protocol 11): the exact spot on a skyline ---------------------------------------
// The sender reads where its player is on the rail (XPawn.CurrentPathInfo.CurrentPosition: the
// rail piece ridden, `Node`, and the distance along it, `SplineDistance`) and sends it with
// every State while kMoveRail, together with the point on the rail there and the player's own
// location. The receiver puts the stand-in on its own copy of that rail piece, at the distance
// the timeline asks for, plus the offset the sender's player had from the rail (the hang
// below it). A straight blend of two positions cuts the corners of a curved rail, 20 times a
// second at skyline speed; a blend of the distance stays on the rail.
//
// RailTrack keeps the newest samples on the sender's clock and answers for a moment on that
// clock (Interp::Target, so the rail spot and the smoothed pose show the same moment). Two
// samples on one rail piece blend their distance and offset; across two pieces the nearer
// sample in time applies (each piece counts its distance from its own start).
struct RailSample {
  uint32_t t = 0;      // sender clock
  std::string node;    // the rail piece's full path
  float dist = 0;      // along that piece
  float off[3] = {};   // the player's location minus the rail point (sender's frame)
  float point[3] = {}; // the rail point itself (to check that our piece agrees)
  int section = -1;    // floating section of the rail point
};

struct RailSpot {
  std::string node;
  float dist = 0;
  float off[3] = {};
  int section = -1;
  // The sample nearest in time, as sent: our evaluation of `check_node` at `check_dist` must
  // land near `check_point`, or this rail piece is not where the sender's is.
  std::string check_node;
  float check_dist = 0, check_point[3] = {};
};

class RailTrack {
 public:
  static constexpr uint32_t kMaxExtrapMs = 100;
  static constexpr uint32_t kGapMs = 1000;    // a pause this long restarts the track
  static constexpr float kMaxOffset = 400.f;  // a hang further from the rail is not a hang

  void Clear() { n_ = 0; }
  int Count() const { return n_; }

  // Off-rail samples are not pushed: the caller clears the track then.
  bool Push(const RailSample& s) {
    if (s.node.empty()) return false;
    for (float f : s.off)
      if (!(std::fabs(f) <= kMaxOffset)) return false;
    if (n_ > 0) {
      const int32_t dt = static_cast<int32_t>(s.t - buf_[n_ - 1].t);
      if (dt == 0) return false;
      if (dt > static_cast<int32_t>(kGapMs) || dt < -static_cast<int32_t>(kGapMs)) Clear();
      else if (dt < 0) return false;
    }
    if (n_ == kCap) {
      for (int i = 1; i < kCap; ++i) buf_[i - 1] = buf_[i];
      --n_;
    }
    buf_[n_++] = s;
    return true;
  }

  // The spot at `target` on the sender's clock. False while empty, or when `target` is more
  // than kGapMs away from every sample (the stand-in then follows the smoothed pose).
  bool At(uint32_t target, RailSpot& out) const {
    if (n_ == 0) return false;
    const RailSample& newest = buf_[n_ - 1];
    const int32_t ahead = static_cast<int32_t>(target - newest.t);
    if (ahead > static_cast<int32_t>(kGapMs) || static_cast<int32_t>(buf_[0].t - target) > static_cast<int32_t>(kGapMs))
      return false;
    if (ahead >= 0) {
      Take(newest, out);
      if (ahead > 0 && n_ >= 2) {
        const RailSample& prev = buf_[n_ - 2];
        const float span = static_cast<float>(newest.t - prev.t);
        if (prev.node == newest.node && span > 0 && span <= 250) {
          const float e = static_cast<float>(std::min<uint32_t>(static_cast<uint32_t>(ahead), kMaxExtrapMs));
          out.dist += (newest.dist - prev.dist) / span * e;
        }
      }
      return true;
    }
    for (int i = n_ - 2; i >= 0; --i) {
      const RailSample& a = buf_[i];
      const int32_t into = static_cast<int32_t>(target - a.t);
      if (into < 0) continue;
      const RailSample& b = buf_[i + 1];
      const float span = static_cast<float>(b.t - a.t);
      const float f = span > 0 ? static_cast<float>(into) / span : 1.f;
      if (a.node != b.node || a.section != b.section) {
        Take(f < 0.5f ? a : b, out);
        return true;
      }
      Take(f < 0.5f ? a : b, out);  // the check comes from the nearer one
      out.dist = a.dist + (b.dist - a.dist) * f;
      for (int k = 0; k < 3; ++k) out.off[k] = a.off[k] + (b.off[k] - a.off[k]) * f;
      return true;
    }
    Take(buf_[0], out);  // older than everything we have
    return true;
  }

 private:
  static void Take(const RailSample& s, RailSpot& out) {
    out.node = s.node;
    out.dist = s.dist;
    for (int k = 0; k < 3; ++k) {
      out.off[k] = s.off[k];
      out.check_point[k] = s.point[k];
    }
    out.section = s.section;
    out.check_node = s.node;
    out.check_dist = s.dist;
  }
  static constexpr int kCap = 16;
  RailSample buf_[kCap];
  int n_ = 0;
};

}  // namespace it::game::rails
