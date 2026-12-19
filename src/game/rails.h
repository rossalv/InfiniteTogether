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

// ---- 0.14.0: the skyline clips (open question 12, second half) -------------------------------
// Which clip the stand-in's body shows around a skyline or hook, from the pose PoseFilter gives
// and what else the receiver knows (no protocol change: State.physics, move and rail_speed).
// The body has one full-body AnimNodeSequence and no additive layer, so this picks ONE clip:
//  - Into Hang: a one-shot latch (TBar_LatchAndSwing_Hard after a fall of kHardFallMs or more,
//    else _Light; Hard falls back to Light), then the steady hang.
//  - Steady Hang: on a hook, or slower than kRideOff..kRideOn (hysteresis), Tbar_StoppedIdle;
//    riding faster, "Ride": one held frame of the 9-frame strip Tbar_Lean_Poses, picked from the
//    smoothed turn rate of the stand-in's travel direction (middle frame when straight). Which
//    end of the strip leans left is not known: `lean` -1 mirrors the choice, 0 never leans.
//  - Out of Hang to the ground, or with the drop physics (PHYS_XTBarToGround) seen in the last
//    kDropRecentMs, or into the air off a hook, or before this player's game ever showed the
//    drop value: a one-shot TBar_DismountBase, then the plain fall (or the gait). The 2026-12-14
//    run read a hook drop as 16 -> 2 -> 1 (no 17), so a fall without the drop value only means a
//    jump rail -> rail or rail -> hook once that game has shown the value for a real drop: then
//    the TBarToTBar fall loop for the whole time in the air, instead of the plain fall.
//  - A one-shot ends at its length (SetLength with the real one once played), or at once when
//    the pose no longer fits it (a latch needs Hang, a dismount anything but Hang).
//  - A clip the caller cannot play is reported with Fail() and never chosen again: Ride falls
//    back to the hang idle, RailFall to the plain fall, a latch or dismount is skipped, and
//    without a hang or fall clip the result is None (the gait, as in 0.13.0).
enum class Ride : uint8_t { None, Hang, Ride, MountLight, MountHard, Dismount, RailFall, Fall, kCount };

inline const char* RideName(Ride r) {
  switch (r) {
    case Ride::Hang: return "hang (stopped idle)";
    case Ride::Ride: return "riding (lean pose)";
    case Ride::MountLight: return "latch on (light)";
    case Ride::MountHard: return "latch on (hard)";
    case Ride::Dismount: return "dismount";
    case Ride::RailFall: return "rail-to-rail fall";
    case Ride::Fall: return "fall";
    default: return "gait";
  }
}

constexpr uint32_t RideBit(Ride r) { return 1u << static_cast<unsigned>(r); }
constexpr uint32_t kRideAll = (1u << static_cast<unsigned>(Ride::kCount)) - 2u;  // all but None
// What [Puppet] RailClips=0 leaves: the 0.13.0 clips (hang idle, fall) and the lean.
constexpr uint32_t kRideClips013 = RideBit(Ride::Hang) | RideBit(Ride::Fall) | RideBit(Ride::Ride);

inline bool IsMount(Ride r) { return r == Ride::MountLight || r == Ride::MountHard; }
inline bool IsOneShot(Ride r) { return IsMount(r) || r == Ride::Dismount; }

struct RideIn {
  Pose pose = Pose::Ground;  // from PoseFilter
  bool drop = false;         // the other player's physics is the drop (PHYS_XTBarToGround) now
  bool hook = false;         // hangs from a freight hook (kMoveHook)
  float rail_speed = 0;      // CurrentPathInfo.Speed as sent (sign ignored; 0 = not sent)
  float vel[2] = {};         // the stand-in's smoothed ground velocity, units/s
  uint32_t now = 0;          // ms
};

struct RideOut {
  Ride clip = Ride::None;
  int frame = -1;      // Ride: the frame of the lean strip (0..kLeanFrames-1)
  bool start = false;  // a one-shot starts now (play it from its start even if it is shown)
};

class RideAnim {
 public:
  static constexpr uint32_t kHardFallMs = 1000;   // a fall at least this long latches hard
  static constexpr uint32_t kDropRecentMs = 400;  // the drop physics this recent: a dismount
  static constexpr float kRideOn = 150.f, kRideOff = 80.f;  // units/s
  static constexpr int kLeanFrames = 9;
  static constexpr float kLeanFullDegS = 45.f;   // this turn rate (deg/s) leans fully
  static constexpr float kTurnTauMs = 250.f;     // smoothing of the turn rate
  static constexpr float kMinHeadingSpeed = 50.f;  // slower: the travel direction means nothing
  static constexpr float kFrameHyst = 0.6f;      // lean steps: a new one only past this

  // Which frames of the 9-frame strip the lean may use: mid (4) + k * step, k in -max..max.
  // 0.14.1 default 1, 1 (frames 3..5): in the game (2026-12-19, F1 vs fakepeer) frame 9 of 9
  // hung the body almost horizontal, so the strip is not a gentle 1-D lean; it is most likely
  // a 3 x 3 grid like Tbar_Aim_Poses (same 0.267 s / 9 frames), whose middle row is 3..5 if
  // row-major (step 3 = the middle column 1, 4, 7). step 1, max 4 = all 9 (0.14.0).
  void SetLeanRange(int step, int max) {
    lean_step_ = std::clamp(step, 1, 4);
    lean_max_ = std::clamp(max, 0, (kLeanFrames - 1) / 2 / lean_step_);
  }

  // Which clips the caller can play (RideBit mask; the caller's switches and what resolved).
  void SetAvailable(uint32_t mask) { avail_ = mask; }
  // [Puppet] RideLean: 1, -1 (mirrored), 0 (no lean: the hang idle while riding).
  void SetLean(int lean) { lean_ = lean > 0 ? 1 : lean < 0 ? -1 : 0; }
  // The real length of a one-shot clip (ms), read after it played.
  void SetLength(Ride r, uint32_t ms) {
    if (IsOneShot(r) && ms >= 30 && ms <= 10000) len_[static_cast<int>(r)] = ms;
  }
  // `r` did not play on this body: never chosen again (until Reset).
  void Fail(Ride r) {
    bad_ |= RideBit(r);
    if (shot_ == r) shot_ = Ride::None;
  }
  bool Usable(Ride r) const { return r != Ride::None && (avail_ & RideBit(r)) && !(bad_ & RideBit(r)); }
  uint32_t Length(Ride r) const { return len_[static_cast<int>(r)]; }
  float TurnRate() const { return turn_; }  // deg/s, + = yaw growing
  void Reset() { *this = RideAnim{}; }

  RideOut Step(const RideIn& in) {
    const uint32_t now = in.now;
    const uint32_t dt = has_last_ ? now - last_now_ : 0;
    has_last_ = true;
    last_now_ = now;
    Turn(in.vel, dt);
    if (in.drop) {
      drop_seen_ = true;
      drop_ms_ = now;
    }
    const bool drop_recent = drop_seen_ && now - drop_ms_ <= kDropRecentMs;
    if (in.pose != last_pose_) {
      if (in.pose == Pose::Hang) {
        rail_fall_ = false;
        const bool long_fall = last_pose_ == Pose::Fall && now - fall_since_ >= kHardFallMs;
        Start(long_fall && Usable(Ride::MountHard) ? Ride::MountHard : Ride::MountLight, now);
      } else if (last_pose_ == Pose::Hang) {
        rail_fall_ = false;
        // A jump to another rail only when this player's game has shown the drop value before
        // (so a fall without it is not a drop) and the hang was not a hook: the 2026-12-14 run
        // read a hook drop as 16 -> 2 -> 1, never 17. Otherwise leaving into the air is a drop.
        const bool rail_jump = in.pose == Pose::Fall && !drop_recent && drop_seen_ && !hook_;
        if (rail_jump) rail_fall_ = true;
        else Start(Ride::Dismount, now);
      } else {
        rail_fall_ = false;  // ground <-> air: a plain jump or a landing
      }
      if (in.pose == Pose::Fall) fall_since_ = now;
      last_pose_ = in.pose;
    }
    if (in.pose == Pose::Fall && in.drop) rail_fall_ = false;  // the drop goes to the ground
    if (in.pose == Pose::Hang) hook_ = in.hook;                 // what it hangs from, for leaving it
    if (in.pose != Pose::Hang) riding_ = false;
    RideOut out;
    if (shot_ != Ride::None) {
      const bool fits = IsMount(shot_) ? in.pose == Pose::Hang : in.pose != Pose::Hang;
      if (fits && Usable(shot_) && now - shot_start_ < Length(shot_)) {
        out.clip = shot_;
        out.start = shot_new_;
        shot_new_ = false;
        frame_ = -1;
        return out;
      }
      shot_ = Ride::None;
    }
    switch (in.pose) {
      case Pose::Hang: {
        const float rail = std::isfinite(in.rail_speed) ? std::fabs(in.rail_speed) : 0.f;
        const float speed = std::max(rail, std::hypot(in.vel[0], in.vel[1]));
        riding_ = !in.hook && speed > (riding_ ? kRideOff : kRideOn);
        if (riding_ && lean_ != 0 && Usable(Ride::Ride)) {
          out.clip = Ride::Ride;
          out.frame = LeanFrame();
          return out;
        }
        if (Usable(Ride::Hang)) out.clip = Ride::Hang;
        break;
      }
      case Pose::Fall:
        out.clip = rail_fall_ && Usable(Ride::RailFall) ? Ride::RailFall : Usable(Ride::Fall) ? Ride::Fall : Ride::None;
        break;
      default:
        break;
    }
    frame_ = -1;
    return out;
  }

 private:
  void Start(Ride r, uint32_t now) {
    shot_ = Ride::None;
    if (!Usable(r)) return;  // skipped
    shot_ = r;
    shot_start_ = now;
    shot_new_ = true;
  }

  // The smoothed turn rate of the travel direction.
  void Turn(const float vel[2], uint32_t dt) {
    const float speed = std::hypot(vel[0], vel[1]);
    const float k = dt > 0 ? 1.f - std::exp(-static_cast<float>(dt) / kTurnTauMs) : 0.f;
    if (!(speed >= kMinHeadingSpeed)) {  // standing (or NaN): no direction, the lean fades
      heading_ok_ = false;
      turn_ += (0.f - turn_) * k;
      return;
    }
    const float h = std::atan2(vel[1], vel[0]) * kDeg;
    if (heading_ok_ && dt > 0 && dt <= 500) {  // after a stall: a new start, no rate
      float dh = h - heading_;
      while (dh > 180.f) dh -= 360.f;
      while (dh < -180.f) dh += 360.f;
      const float rate = std::clamp(dh * 1000.f / static_cast<float>(dt), -360.f, 360.f);
      turn_ += (rate - turn_) * k;
    }
    heading_ = h;
    heading_ok_ = true;
  }

  int LeanFrame() {
    constexpr int mid = (kLeanFrames - 1) / 2;
    const float k = std::clamp(turn_ / kLeanFullDegS, -1.f, 1.f) * static_cast<float>(lean_max_ * lean_);
    if (frame_ < 0 || std::fabs(k - static_cast<float>(step_)) > kFrameHyst)
      step_ = std::clamp(static_cast<int>(std::lround(k)), -lean_max_, lean_max_);
    frame_ = std::clamp(mid + step_ * lean_step_, 0, kLeanFrames - 1);
    return frame_;
  }

  static constexpr float kDeg = 57.2957795f;
  uint32_t avail_ = kRideAll, bad_ = 0;
  int lean_ = 1;
  uint32_t len_[static_cast<int>(Ride::kCount)] = {0, 0, 0, 1067, 2400, 467, 0, 0};
  Pose last_pose_ = Pose::Ground;
  uint32_t fall_since_ = 0, drop_ms_ = 0, last_now_ = 0;
  bool drop_seen_ = false, has_last_ = false, rail_fall_ = false, riding_ = false, hook_ = false;
  Ride shot_ = Ride::None;
  uint32_t shot_start_ = 0;
  bool shot_new_ = false;
  bool heading_ok_ = false;
  float heading_ = 0, turn_ = 0;
  int frame_ = -1;
  int step_ = 0;                      // the lean step shown (-lean_max_..lean_max_)
  int lean_step_ = 1, lean_max_ = 1;  // SetLeanRange
};

}  // namespace it::game::rails
