// Tests for the pure copy-steering decisions (src/game/gait.h).
#include <cmath>
#include <cstdio>
#include <limits>

#include "game/gait.h"

using namespace it::game::gait;
using namespace it::net::proto;

static int g_fail = 0;
#define CHECK(c)                                                  \
  do {                                                            \
    if (!(c)) {                                                   \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);    \
      ++g_fail;                                                   \
    }                                                             \
  } while (0)

static bool Near(float a, float b, float eps = 0.01f) { return std::fabs(a - b) <= eps; }

int main() {
  // ---- Idle: no acceleration info (speed alone, with hysteresis) ------------------------------
  {
    Decider d;
    CHECK(d.idle);
    CHECK(Idle(d, 0, 0.f, 1000));
    CHECK(Idle(d, 0, 40.f, 1050));    // below the start speed: still standing
    CHECK(!Idle(d, 0, 46.f, 1100));   // walks
    CHECK(!Idle(d, 0, 30.f, 1150));   // between the two thresholds: keeps walking
    CHECK(Idle(d, 0, 24.f, 1200));    // stands
    CHECK(Idle(d, 0, 30.f, 1250));    // between the two: keeps standing
    CHECK(!Idle(d, 0, 150.f, 1300));
    CHECK(Idle(d, 0, std::numeric_limits<float>::quiet_NaN(), 1350));  // a bad speed is no speed
    CHECK(d.arrived_since == 0);
  }
  // ---- Idle: braking wins for as long as it lasts, at any speed --------------------------------
  {
    Decider d;
    d.idle = false;
    const uint8_t braking = kGaitAccel | kGaitBraking;
    CHECK(Idle(d, braking, 400.f, 1000));
    CHECK(Idle(d, braking, 120.f, 5000));
    CHECK(Idle(d, braking, 120.f, 60000));  // no time limit
    // Accelerating again: walks at once, even from a standstill.
    CHECK(!Idle(d, kGaitAccel, 0.f, 60050));
    CHECK(!Idle(d, kGaitAccel, 150.f, 60100));
    // Braking with the model's "arrived" too.
    CHECK(Idle(d, braking | kGaitModel | kGaitArrived, 150.f, 60150));
    CHECK(d.arrived_since == 0);
  }
  // ---- Idle: "arrived" while still accelerating holds for at most 1 s ---------------------------
  {
    Decider d;
    d.idle = false;
    const uint8_t arrived = kGaitAccel | kGaitModel | kGaitArrived;
    CHECK(Idle(d, arrived, 150.f, 10000));
    CHECK(Idle(d, arrived, 150.f, 10500));
    CHECK(Idle(d, arrived, 150.f, 10999));
    CHECK(!Idle(d, arrived, 150.f, 11000));  // 1 s of it: it really walks
    CHECK(!Idle(d, arrived, 150.f, 20000));
    // Not arrived for a moment: the 1 s starts over.
    CHECK(!Idle(d, kGaitAccel | kGaitModel, 150.f, 20050));
    CHECK(d.arrived_since == 0);
    CHECK(Idle(d, arrived, 150.f, 20100));
    CHECK(!Idle(d, arrived, 150.f, 21100));
    // Braking in between resets it too.
    CHECK(Idle(d, kGaitAccel | kGaitBraking, 0.f, 21150));
    CHECK(Idle(d, arrived, 150.f, 21200));
    CHECK(Idle(d, arrived, 150.f, 22199));
    CHECK(!Idle(d, arrived, 150.f, 22200));
    // kGaitArrived without kGaitModel means nothing (the model was not read).
    Decider e;
    CHECK(!Idle(e, kGaitAccel | kGaitArrived, 150.f, 30000));
    // A clock at 0 does not underflow.
    Decider z;
    CHECK(Idle(z, arrived, 150.f, 0));
    CHECK(Idle(z, arrived, 150.f, 999));
    CHECK(!Idle(z, arrived, 150.f, 1001));
  }
  // ---- SteerAhead -------------------------------------------------------------------------------
  {
    const float loc[3] = {1000.f, -2000.f, 300.f};
    {
      const float vel[3] = {300.f, 400.f, 50.f};  // 500 u/s
      const Ahead a = SteerAhead(loc, vel, 0);
      CHECK(Near(a.speed, 500.f) && Near(a.dir[0], 0.6f) && Near(a.dir[1], 0.8f));
      CHECK(Near(a.target[0], 1300.f) && Near(a.target[1], -1600.f) && a.target[2] == 300.f);  // 1 s ahead
    }
    {
      const float vel[3] = {0.f, -60.f, 0.f};  // slow: the point is still kMinAhead away
      const Ahead a = SteerAhead(loc, vel, 0);
      CHECK(Near(a.dir[0], 0.f) && Near(a.dir[1], -1.f) && Near(a.target[1], -2000.f - kMinAhead));
    }
    {
      const float vel[3] = {3.f, 4.f, 0.f};  // no real speed: along the yaw (90 degrees = +Y)
      const Ahead a = SteerAhead(loc, vel, 16384);
      CHECK(Near(a.dir[0], 0.f) && Near(a.dir[1], 1.f) && Near(a.target[0], 1000.f) &&
            Near(a.target[1], -2000.f + kMinAhead));
      const Ahead b = SteerAhead(loc, vel, -16384);  // negative yaws wrap
      CHECK(Near(b.dir[1], -1.f));
      const Ahead c = SteerAhead(loc, vel, 32768 + 65536 * 3);
      CHECK(Near(c.dir[0], -1.f) && Near(c.dir[1], 0.f, 0.02f));
    }
    {
      const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
      const float vel[3] = {nan, inf, 0.f};  // bad values are no velocity
      const Ahead a = SteerAhead(loc, vel, 0);
      CHECK(a.speed == 0.f && Near(a.dir[0], 1.f) && std::isfinite(a.target[0]) && std::isfinite(a.target[1]));
      const float fast[3] = {1e6f, 0.f, 0.f};
      const Ahead f = SteerAhead(loc, fast, 0);
      CHECK(f.speed == kMaxSpeed && Near(f.target[0], 1000.f + kMaxSpeed));
      const float huge[3] = {3e38f, 3e38f, 0.f};  // the length overflows
      const Ahead h = SteerAhead(loc, huge, 0);
      CHECK(std::isfinite(h.target[0]) && std::isfinite(h.target[1]) && h.speed == 0.f);
    }
  }
  // ---- the model part of a Gait -----------------------------------------------------------------
  {
    Gait g;
    g.flags = kGaitAccel;
    Model m;
    m.intent = 3;
    m.move = 2;
    m.move_override = 5;
    m.pedal = 2;
    m.pedal_actual = 1;
    m.arrived = true;
    m.overriding = true;
    CHECK(PackModel(m, g));
    CHECK(g.flags == (kGaitAccel | kGaitModel | kGaitArrived | kGaitOverride));
    CHECK(g.pedal == 0x12 && g.move == 0x52 && g.intent == 3);
    Model u;
    CHECK(UnpackModel(g, u));
    CHECK(u.intent == 3 && u.move == 2 && u.move_override == 5 && u.pedal == 2 && u.pedal_actual == 1 &&
          u.arrived && !u.manage && u.overriding);
    // A value that does not fit a nibble: nothing is packed.
    Gait h;
    h.flags = kGaitAccel | kGaitBraking;
    m.pedal_actual = 16;
    CHECK(!PackModel(m, h) && h.flags == (kGaitAccel | kGaitBraking) && h.pedal == 0 && h.move == 0);
    m.pedal_actual = 15;
    m.manage = true;
    CHECK(PackModel(m, h) && (h.flags & kGaitManage) && h.pedal == 0xF2);
    // Without kGaitModel there is nothing to unpack; an intent that does not fit is refused.
    Gait none;
    none.flags = kGaitAccel;
    none.pedal = 0x12;
    CHECK(!UnpackModel(none, u));
    Gait bad = g;
    bad.intent = 16;
    CHECK(!UnpackModel(bad, u));
    CHECK((g.flags & ~kGaitKnownFlags) == 0);
  }
  // ---- crouch -----------------------------------------------------------------------------------
  {
    CHECK(CrouchLift(true, false, 135.f, 75.f) == 60.f);  // the case measured in the notes
    CHECK(CrouchLift(false, false, 135.f, 75.f) == 0.f);  // the sender stands
    CHECK(CrouchLift(true, true, 135.f, 75.f) == 0.f);    // the copy crouches too
    CHECK(CrouchLift(true, false, 0.f, 75.f) == 0.f);     // heights not read
    CHECK(CrouchLift(true, false, 135.f, 0.f) == 0.f);
    CHECK(CrouchLift(true, false, 75.f, 135.f) == 0.f);   // nonsense
    CHECK(CrouchLift(true, false, 1000.f, 75.f) == kMaxCrouchLift);
    CHECK(CrouchLift(true, false, std::numeric_limits<float>::quiet_NaN(), 75.f) == 0.f);
  }
  // ---- floating sections ------------------------------------------------------------------------
  {
    CHECK(MoveSection(0, 0, false) == 0);
    CHECK(MoveSection(-1, 0, false) == 0);  // not sent: as before protocol 7
    CHECK(MoveSection(-1, 3, true) == 0);
    CHECK(MoveSection(0, 3, true) == 0);    // back to the level itself is always possible
    CHECK(MoveSection(0, 1, false) == 0);
    CHECK(MoveSection(3, 3, false) == 3);   // the copy is in that section here too
    // The engine takes a moved pawn out of a moving section before the next frame, so the copy
    // is usually not in the sender's section: it is put there if this game has shown the section.
    CHECK(MoveSection(1, 0, true) == 1);
    CHECK(MoveSection(3, 2, true) == 3);
    CHECK(MoveSection(3, -1, true) == 3);
    CHECK(MoveSection(3, 0, false) == -1);  // never into a section this game has not shown
    CHECK(MoveSection(3, 2, false) == -1);
    CHECK(MoveSection(3, -1, false) == -1);
    CHECK(WireSection(-5) == -1 && WireSection(0) == 0 && WireSection(127) == 127 && WireSection(4000) == 127);
  }
  if (g_fail) {
    std::printf("%d check(s) failed\n", g_fail);
    return 1;
  }
  std::printf("gait: all checks passed\n");
  return 0;
}
