#pragma once
#include <cmath>
#include <cstdint>

// Snapshot interpolation for the other player's puppet (Phase 4 step 4). Pure math, no game
// or network dependencies, so tests/interp_test.cpp can exercise it.
//
// The sender stamps every position with its own clock. We learn the difference between the
// two clocks from the fastest packets seen, then show the other player kDelayMs in the past,
// between the two samples around that moment. Uneven packet arrival (jitter) therefore does
// not become uneven movement, as long as it stays below kDelayMs minus one send interval.
namespace it::game {

struct Pose {
  float loc[3] = {};
  int32_t yaw = 0;  // UE units, 65536 = 360 degrees
  // Enemies only (0.9.1): 1 while the sender's enemy crouches, else 0. A crouching pawn's
  // location is lower by a fixed amount, so the crouch is blended between two samples exactly
  // like the location: whoever corrects the height for it (game/steer.h CrouchLift) then stays
  // in step with the position instead of running kDelayMs ahead of it.
  float crouch = 0;
  // The floating section `loc` is in (0.9.3; 0 for users that do not set it). Positions in two
  // sections are numbers in two frames that can move against each other, so a change of
  // section between two samples is treated like a teleport: no blend and no extrapolation
  // across it, the newer sample applies at once.
  int section = 0;
};

class Interp {
 public:
  static constexpr uint32_t kDelayMs = 100;      // 2 send intervals at 20 Hz
  static constexpr uint32_t kMaxExtrapMs = 100;  // then hold the last position
  static constexpr uint32_t kGapMs = 2000;       // a pause this long restarts the timeline
  static constexpr float kTeleportSpeed = 6000;  // units/s between samples: snap, don't slide

  void Clear() {
    n_ = 0;
    has_offset_ = false;
  }
  int Count() const { return n_; }

  // send_ms: the sender's clock when the pose was read. recv_ms: our clock when it arrived.
  // Duplicates and out-of-order samples are ignored. Returns true if the sample was stored.
  bool Push(uint32_t send_ms, uint32_t recv_ms, const Pose& p) {
    if (n_ > 0) {
      const int32_t dt = static_cast<int32_t>(send_ms - buf_[n_ - 1].t);
      if (dt == 0) return false;
      if (dt > static_cast<int32_t>(kGapMs) || dt < -static_cast<int32_t>(kGapMs))
        Clear();  // the sender paused, restarted, or its clock jumped
      else if (dt < 0)
        return false;
    }
    const uint32_t d = recv_ms - send_ms;  // clock difference + this packet's travel time
    if (!has_offset_) {
      offset_ = d;
      has_offset_ = true;
    } else {
      const int32_t late = static_cast<int32_t>(d - offset_);
      // The fastest packet defines the offset. Later ones pull it up only when they are
      // 64 ms or more behind (a route change, or clocks drifting apart), 1/64 at a time:
      // ordinary jitter never moves the timeline.
      if (late < 0) offset_ = d;
      else offset_ += static_cast<uint32_t>(late / 64);
    }
    if (n_ == kCap) {
      for (int i = 1; i < kCap; ++i) buf_[i - 1] = buf_[i];
      --n_;
    }
    buf_[n_++] = {send_ms, p};
    return true;
  }

  // The moment on the sender's clock that Sample(now_ms) shows (0.13.0: the skyline spot,
  // game/rails.h RailTrack, follows the same timeline). False before the first sample.
  bool Target(uint32_t now_ms, uint32_t& sender_ms) const {
    if (!has_offset_) return false;
    sender_ms = now_ms - offset_ - kDelayMs;
    return true;
  }

  // The pose to show at our clock time now_ms. False while there is no sample.
  bool Sample(uint32_t now_ms, Pose& out) const {
    if (n_ == 0) return false;
    const uint32_t target = now_ms - offset_ - kDelayMs;  // on the sender's timeline
    const S& newest = buf_[n_ - 1];
    const int32_t ahead = static_cast<int32_t>(target - newest.t);
    if (ahead >= 0) {
      out = newest.p;
      if (ahead == 0 || n_ < 2) return true;
      const S& prev = buf_[n_ - 2];
      const float span = static_cast<float>(newest.t - prev.t);
      if (span <= 0 || span > 250 || Jump(prev, newest)) return true;
      const float e = static_cast<float>(ahead > static_cast<int32_t>(kMaxExtrapMs)
                                             ? kMaxExtrapMs : static_cast<uint32_t>(ahead));
      // A crouch change between the last two samples is a one-off drop or rise of the
      // location, not a vertical speed: the height is not carried on.
      const int axes = prev.p.crouch != newest.p.crouch ? 2 : 3;
      for (int i = 0; i < axes; ++i) out.loc[i] += (newest.p.loc[i] - prev.p.loc[i]) / span * e;
      return true;
    }
    for (int i = n_ - 2; i >= 0; --i) {
      const S& a = buf_[i];
      const int32_t into = static_cast<int32_t>(target - a.t);
      if (into < 0) continue;
      const S& b = buf_[i + 1];
      if (Jump(a, b)) {
        out = b.p;
        return true;
      }
      out.section = b.p.section;
      const float f = static_cast<float>(into) / static_cast<float>(b.t - a.t);
      for (int k = 0; k < 3; ++k) out.loc[k] = a.p.loc[k] + (b.p.loc[k] - a.p.loc[k]) * f;
      out.crouch = a.p.crouch + (b.p.crouch - a.p.crouch) * f;
      // Shortest way round: the difference as a signed 16-bit angle.
      const int32_t turn = static_cast<int16_t>(static_cast<uint16_t>(b.p.yaw - a.p.yaw));
      out.yaw = (a.p.yaw + static_cast<int32_t>(std::lround(static_cast<float>(turn) * f))) & 0xFFFF;
      return true;
    }
    out = buf_[0].p;  // older than everything we have
    return true;
  }

 private:
  struct S {
    uint32_t t = 0;  // sender clock
    Pose p;
  };
  static bool Jump(const S& a, const S& b) { return a.p.section != b.p.section || Teleport(a, b); }
  static bool Teleport(const S& a, const S& b) {
    const float dx = b.p.loc[0] - a.p.loc[0], dy = b.p.loc[1] - a.p.loc[1],
                dz = b.p.loc[2] - a.p.loc[2];
    const float dt = static_cast<float>(b.t - a.t) / 1000.0f;
    return dt <= 0 || std::sqrt(dx * dx + dy * dy + dz * dz) > kTeleportSpeed * dt;
  }
  static constexpr int kCap = 16;
  S buf_[kCap];
  int n_ = 0;
  uint32_t offset_ = 0;  // our clock minus the sender's clock (plus the shortest travel time)
  bool has_offset_ = false;
};

}  // namespace it::game
