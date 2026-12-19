// 0.14.0: the skyline clips on the other player's stand-in (game/rails.h RideAnim).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "game/rails.h"

namespace rails = it::game::rails;
using rails::Pose;

static int g_failed = 0;
#define CHECK(c)                                         \
  do {                                                   \
    if (!(c)) {                                          \
      std::printf("FAILED line %d: %s\n", __LINE__, #c); \
      ++g_failed;                                        \
    }                                                    \
  } while (0)

int main() {
  using rails::Ride;
  using RA = rails::RideAnim;
  const auto In = [](Pose pose, uint32_t now, float rail_speed = 0, float vx = 0, float vy = 0, bool drop = false,
                     bool hook = false) {
    rails::RideIn in;
    in.pose = pose;
    in.now = now;
    in.rail_speed = rail_speed;
    in.vel[0] = vx;
    in.vel[1] = vy;
    in.drop = drop;
    in.hook = hook;
    return in;
  };
  {  // Onto a skyline from the ground: a light latch, then the stopped idle (slow), then riding.
    RA m;
    uint32_t t = 1000;
    CHECK(m.Step(In(Pose::Ground, t)).clip == Ride::None);
    rails::RideOut o = m.Step(In(Pose::Hang, t += 16));
    CHECK(o.clip == Ride::MountLight && o.start);
    o = m.Step(In(Pose::Hang, t += 16));
    CHECK(o.clip == Ride::MountLight && !o.start);  // still the same one-shot
    CHECK(m.Step(In(Pose::Hang, t += 1000)).clip == Ride::MountLight);  // 1032 ms of 1067
    CHECK(m.Step(In(Pose::Hang, t += 100)).clip == Ride::Hang);         // over: standing still
    CHECK(m.Step(In(Pose::Hang, t += 16, 120)).clip == Ride::Hang);     // 120 < kRideOn
    o = m.Step(In(Pose::Hang, t += 16, 900));                             // riding
    CHECK(o.clip == Ride::Ride && o.frame == 4);                          // straight: middle frame
    CHECK(m.Step(In(Pose::Hang, t += 16, 100)).clip == Ride::Ride);     // 100 > kRideOff: still riding
    CHECK(m.Step(In(Pose::Hang, t += 16, -100)).clip == Ride::Ride);    // the sign of Speed does not count
    CHECK(m.Step(In(Pose::Hang, t += 16, 60)).clip == Ride::Hang);      // < kRideOff: stopped
    CHECK(m.Step(In(Pose::Hang, t += 16, 0, 200, 0)).clip == Ride::Ride);  // the stand-in's own speed counts too
    CHECK(m.Step(In(Pose::Hang, t += 16, 900, 0, 0, false, true)).clip == Ride::Hang);  // a hook never rides
  }
  {  // The real length of a one-shot replaces the recon one.
    RA m;
    m.SetLength(Ride::MountLight, 500);
    CHECK(m.Length(Ride::MountLight) == 500);
    m.SetLength(Ride::MountLight, 0);  // nonsense: ignored
    m.SetLength(Ride::Hang, 500);      // not a one-shot: ignored
    CHECK(m.Length(Ride::MountLight) == 500 && m.Length(Ride::Hang) == 0);
    uint32_t t = 0;
    m.Step(In(Pose::Ground, t));
    CHECK(m.Step(In(Pose::Hang, t += 16)).clip == Ride::MountLight);
    CHECK(m.Step(In(Pose::Hang, t += 480)).clip == Ride::MountLight);
    CHECK(m.Step(In(Pose::Hang, t += 30)).clip == Ride::Hang);
  }
  {  // After a long fall the latch is hard; Hard falls back to Light; a short fall latches light.
    RA m;
    uint32_t t = 0;
    m.Step(In(Pose::Ground, t));
    m.Step(In(Pose::Fall, t += 16));
    CHECK(m.Step(In(Pose::Fall, t += 1200)).clip == Ride::Fall);
    CHECK(m.Step(In(Pose::Hang, t += 16)).clip == Ride::MountHard);
    CHECK(m.Step(In(Pose::Hang, t += 2000)).clip == Ride::MountHard);  // 2.4 s
    RA m2;
    m2.SetAvailable(rails::kRideAll & ~rails::RideBit(Ride::MountHard));
    t = 0;
    m2.Step(In(Pose::Fall, t));
    CHECK(m2.Step(In(Pose::Hang, t += 1500)).clip == Ride::MountLight);
    RA m3;
    t = 0;
    m3.Step(In(Pose::Ground, t));
    m3.Step(In(Pose::Fall, t += 16));
    CHECK(m3.Step(In(Pose::Hang, t += 600)).clip == Ride::MountLight);
  }
  {  // The drop (PHYS_XTBarToGround) seen as the pose leaves the rail: a dismount, then the fall.
    RA m;
    uint32_t t = 0;
    m.Step(In(Pose::Hang, t));
    m.Step(In(Pose::Hang, t += 2000, 900));
    m.Step(In(Pose::Hang, t += 16, 900, 0, 0, true));  // the drop begins (PoseFilter still Hang)
    rails::RideOut o = m.Step(In(Pose::Fall, t += 150, 0, 0, 0, true));
    CHECK(o.clip == Ride::Dismount && o.start);
    CHECK(m.Step(In(Pose::Fall, t += 300)).clip == Ride::Dismount);  // 300 of 467 ms
    CHECK(m.Step(In(Pose::Fall, t += 200)).clip == Ride::Fall);      // over: the plain fall, not the rail fall
    CHECK(m.Step(In(Pose::Ground, t += 500)).clip == Ride::None);
  }
  {  // The drop seen a while ago (> kDropRecentMs) does not count; straight to the ground does.
    RA m;
    uint32_t t = 0;
    m.Step(In(Pose::Hang, t, 0, 0, 0, true));
    m.Step(In(Pose::Hang, t += 1000));
    CHECK(m.Step(In(Pose::Fall, t += 16)).clip == Ride::RailFall);
    RA g;
    t = 0;
    g.Step(In(Pose::Hang, t));
    g.Step(In(Pose::Hang, t += 2000));
    rails::RideOut o = g.Step(In(Pose::Ground, t += 16));
    CHECK(o.clip == Ride::Dismount && o.start);
    CHECK(g.Step(In(Pose::Ground, t += 500)).clip == Ride::None);  // over: the gait
  }
  {  // A jump from rail to rail: the TBarToTBar fall for the whole air time, then a latch. Only
     // once this player's game has shown the drop value (so a fall without it is no drop).
    RA m;
    uint32_t t = 0;
    m.Step(In(Pose::Hang, t, 0, 0, 0, true));  // an earlier drop: this game reports PHYS_XTBarToGround
    m.Step(In(Pose::Hang, t += 2000, 900));
    CHECK(m.Step(In(Pose::Fall, t += 16)).clip == Ride::RailFall);
    CHECK(m.Step(In(Pose::Fall, t += 800)).clip == Ride::RailFall);
    CHECK(m.Step(In(Pose::Hang, t += 16)).clip == Ride::MountLight);  // 816 ms < kHardFallMs
    // Without the rail fall clip: the plain fall.
    RA n;
    n.SetAvailable(rails::kRideAll & ~rails::RideBit(Ride::RailFall));
    t = 0;
    n.Step(In(Pose::Hang, t, 0, 0, 0, true));
    n.Step(In(Pose::Hang, t += 2000));
    CHECK(n.Step(In(Pose::Fall, t += 16)).clip == Ride::Fall);
    // A drop showing up in the air turns the rail fall into the plain one.
    RA d;
    t = 0;
    d.Step(In(Pose::Hang, t, 0, 0, 0, true));
    d.Step(In(Pose::Hang, t += 2000));
    CHECK(d.Step(In(Pose::Fall, t += 16)).clip == Ride::RailFall);
    CHECK(d.Step(In(Pose::Fall, t += 16, 0, 0, 0, true)).clip == Ride::Fall);
    // A plain jump from the ground is a plain fall.
    RA j;
    t = 0;
    j.Step(In(Pose::Ground, t));
    CHECK(j.Step(In(Pose::Fall, t += 16)).clip == Ride::Fall);
  }
  {  // The game never showed the drop value (the 2026-12-14 run: a hook drop read 16 -> 2 -> 1):
     // leaving a rail into the air is a drop, not a jump to another rail: dismount, plain fall.
    RA m;
    uint32_t t = 0;
    m.Step(In(Pose::Hang, t));
    m.Step(In(Pose::Hang, t += 2000, 900));
    rails::RideOut o = m.Step(In(Pose::Fall, t += 16));
    CHECK(o.clip == Ride::Dismount && o.start);
    CHECK(m.Step(In(Pose::Fall, t += 600)).clip == Ride::Fall);
    CHECK(m.Step(In(Pose::Ground, t += 500)).clip == Ride::None);
    // Off a hook: the same, even once the drop value was seen (a hook drop reads 2).
    RA h;
    t = 0;
    h.Step(In(Pose::Hang, t, 0, 0, 0, true, true));
    h.Step(In(Pose::Hang, t += 2000, 0, 0, 0, false, true));
    o = h.Step(In(Pose::Fall, t += 16));
    CHECK(o.clip == Ride::Dismount && o.start);
    CHECK(h.Step(In(Pose::Fall, t += 600)).clip == Ride::Fall);
    // From a hook back onto a rail, then off the rail: the rail fall again.
    CHECK(h.Step(In(Pose::Hang, t += 16)).clip == Ride::MountLight);
    h.Step(In(Pose::Hang, t += 2000, 900));
    CHECK(h.Step(In(Pose::Fall, t += 16)).clip == Ride::RailFall);
  }
  {  // One-shots are cut when the pose no longer fits.
    RA m;
    uint32_t t = 0;
    m.Step(In(Pose::Ground, t));
    CHECK(m.Step(In(Pose::Hang, t += 16)).clip == Ride::MountLight);
    CHECK(m.Step(In(Pose::Fall, t += 200)).clip == Ride::Dismount);  // the latch is cut at once
    RA d;
    t = 0;
    d.Step(In(Pose::Hang, t));
    d.Step(In(Pose::Hang, t += 2000));
    CHECK(d.Step(In(Pose::Ground, t += 16)).clip == Ride::Dismount);
    rails::RideOut o = d.Step(In(Pose::Hang, t += 100));  // straight back onto a rail
    CHECK(o.clip == Ride::MountLight && o.start);
  }
  {  // RailClips=0 (the 0.13.0 clips only): no latch, no dismount, no rail fall.
    RA m;
    m.SetAvailable(rails::kRideClips013);
    uint32_t t = 0;
    m.Step(In(Pose::Ground, t));
    CHECK(m.Step(In(Pose::Hang, t += 16)).clip == Ride::Hang);
    CHECK(m.Step(In(Pose::Fall, t += 2000)).clip == Ride::Fall);
    CHECK(m.Step(In(Pose::Hang, t += 2000)).clip == Ride::Hang);
    CHECK(m.Step(In(Pose::Ground, t += 2000)).clip == Ride::None);
  }
  {  // Failures fall back: Ride -> Hang -> gait; RailFall -> Fall -> gait; one-shots skipped.
    RA m;
    uint32_t t = 0;
    m.Step(In(Pose::Hang, t, 0, 0, 0, true));  // the drop value seen once: a rail fall is possible
    t += 3000;
    CHECK(m.Step(In(Pose::Hang, t += 16, 900)).clip == Ride::Ride);
    m.Fail(Ride::Ride);
    CHECK(m.Step(In(Pose::Hang, t += 16, 900)).clip == Ride::Hang);
    m.Fail(Ride::Hang);
    CHECK(m.Step(In(Pose::Hang, t += 16, 900)).clip == Ride::None);
    CHECK(m.Step(In(Pose::Fall, t += 16)).clip == Ride::RailFall);
    m.Fail(Ride::RailFall);
    CHECK(m.Step(In(Pose::Fall, t += 16)).clip == Ride::Fall);
    m.Fail(Ride::Fall);
    CHECK(m.Step(In(Pose::Fall, t += 16)).clip == Ride::None);
    RA s;
    t = 0;
    s.Step(In(Pose::Ground, t));
    CHECK(s.Step(In(Pose::Hang, t += 16)).clip == Ride::MountLight);
    s.Fail(Ride::MountLight);  // ends the latch now, and no latch again
    CHECK(s.Step(In(Pose::Hang, t += 16)).clip == Ride::Hang);
    s.Step(In(Pose::Ground, t += 2000));
    s.Fail(Ride::Dismount);
    CHECK(s.Step(In(Pose::Ground, t += 16)).clip == Ride::None);
    CHECK(s.Step(In(Pose::Hang, t += 16)).clip == Ride::Hang);
    CHECK(!s.Usable(Ride::MountLight) && !s.Usable(Ride::None) && s.Usable(Ride::Hang));
  }
  {  // The lean: the frame follows the smoothed turn rate of the travel direction.
    const auto Ride1 = [&](int lean, float deg_s, int ms, int step = 1, int max = 4) {
      RA m;
      m.SetLean(lean);
      m.SetLeanRange(step, max);
      uint32_t t = 0;
      m.Step(In(Pose::Hang, t));
      t += 2000;  // the latch is over
      const float speed = 1000.f, r = deg_s / 57.2957795f;
      rails::RideOut o;
      for (int i = 0; i <= ms / 16; ++i) {
        const float h = r * static_cast<float>(i) * 0.016f;
        o = m.Step(In(Pose::Hang, t += 16, speed, speed * std::cos(h), speed * std::sin(h)));
      }
      return o;
    };
    // The whole strip (0.14.0's range: RideLeanStep=1, RideLeanMax=4).
    rails::RideOut o = Ride1(1, 0, 1000);
    CHECK(o.clip == Ride::Ride && o.frame == 4);
    o = Ride1(1, 90, 2000);  // a hard right (yaw growing): fully to the last frame
    CHECK(o.clip == Ride::Ride && o.frame == 8);
    o = Ride1(1, -90, 2000);
    CHECK(o.frame == 0);
    o = Ride1(-1, 90, 2000);  // mirrored
    CHECK(o.frame == 0);
    o = Ride1(1, 22.5f, 2000);  // half the full rate: half way
    CHECK(o.frame == 6);
    o = Ride1(0, 90, 2000);  // RideLean=0: the stopped idle while riding
    CHECK(o.clip == Ride::Hang);
    // 0.14.1: the default range is the middle row (frames 3..5): frame 8 hung the body flat.
    {
      RA d;
      d.SetLean(1);
      uint32_t t = 0;
      d.Step(In(Pose::Hang, t));
      t += 2000;
      for (int i = 0; i <= 125; ++i) {
        const float h = 90.f / 57.2957795f * static_cast<float>(i) * 0.016f;
        o = d.Step(In(Pose::Hang, t += 16, 1000, 1000 * std::cos(h), 1000 * std::sin(h)));
      }
      CHECK(o.clip == Ride::Ride && o.frame == 5);
    }
    CHECK(Ride1(1, 90, 2000, 1, 1).frame == 5);
    CHECK(Ride1(1, -90, 2000, 1, 1).frame == 3);
    CHECK(Ride1(-1, 90, 2000, 1, 1).frame == 3);
    CHECK(Ride1(1, 5, 2000, 1, 1).frame == 4);    // a gentle curve stays straight
    CHECK(Ride1(1, 90, 2000, 3, 1).frame == 7);   // the middle column of a 3 x 3 grid
    CHECK(Ride1(1, -90, 2000, 3, 1).frame == 1);
    CHECK(Ride1(1, 90, 2000, 3, 4).frame == 7);   // a step of 3 allows at most one step each way
    CHECK(Ride1(1, 90, 2000, 1, 0).frame == 4);   // RideLeanMax=0: the middle frame only
    CHECK(Ride1(1, 90, 2000, 9, 9).frame == 8);   // out of range: clamped to step 4, max 1
    // Wrap-around at +-180 degrees does not look like a fast turn.
    RA w;
    uint32_t t = 0;
    w.Step(In(Pose::Hang, t));
    t += 2000;
    for (int i = 0; i < 60; ++i) {
      const float h = (i % 2 ? 179.f : -179.f) / 57.2957795f;  // 2 degrees each frame
      o = w.Step(In(Pose::Hang, t += 16, 900, 900 * std::cos(h), 900 * std::sin(h)));
    }
    CHECK(o.frame >= 3 && o.frame <= 5);
    // Small wobbles around a frame do not switch it (hysteresis).
    RA h;
    t = 0;
    h.Step(In(Pose::Hang, t));
    t += 2000;
    int changes = 0, last = -1;
    float yaw = 0;
    for (int i = 0; i < 200; ++i) {
      yaw += ((i / 10) % 2 ? 1.f : -1.f) * 0.003f;  // +-11 deg/s, swapping every 160 ms
      o = h.Step(In(Pose::Hang, t += 16, 900, 900 * std::cos(yaw), 900 * std::sin(yaw)));
      if (o.frame != last) ++changes, last = o.frame;
    }
    CHECK(changes == 1);
    CHECK(std::fabs(h.TurnRate()) < 15.f);
  }
  CHECK(std::string(rails::RideName(Ride::MountHard)).find("hard") != std::string::npos);
  CHECK(rails::IsOneShot(Ride::Dismount) && !rails::IsOneShot(Ride::RailFall) && rails::IsMount(Ride::MountLight));

  if (g_failed) {
    std::printf("ride_test: %d check(s) FAILED\n", g_failed);
    return EXIT_FAILURE;
  }
  std::printf("ride_test: all checks passed\n");
  return EXIT_SUCCESS;
}
