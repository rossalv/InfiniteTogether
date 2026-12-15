// Tests for game/interp.h (snapshot interpolation of the other player's puppet).
#include <cmath>
#include <cstdio>

#include "game/interp.h"

namespace {
int g_failed = 0;
void Check(bool ok, const char* what, int line) {
  if (ok) return;
  ++g_failed;
  std::printf("FAIL line %d: %s\n", line, what);
}
#define CHECK(x) Check((x), #x, __LINE__)
bool Near(float a, float b, float tol = 0.5f) { return std::fabs(a - b) <= tol; }

using it::game::Interp;
using it::game::Pose;

Pose At(float x, int yaw = 0) { return Pose{{x, 0, 0}, yaw}; }
}  // namespace

int main() {
  // The sender's clock is 1,000,000 ms behind ours and packets take 30 ms.
  const uint32_t kSkew = 1000000, kLag = 30;
  {
    Interp in;
    Pose p;
    CHECK(!in.Sample(0, p));
    // 100 units every 50 ms = 2000 units/s.
    for (uint32_t i = 0; i < 10; ++i)
      CHECK(in.Push(i * 50, i * 50 + kSkew + kLag, At(static_cast<float>(i) * 100)));
    CHECK(!in.Push(450, 450 + kSkew + kLag, At(0)));  // duplicate time
    CHECK(!in.Push(400, 500 + kSkew + kLag, At(0)));  // out of order
    // Our time for sender time 325 + delay: between samples 6 and 7.
    CHECK(in.Sample(325 + kSkew + kLag + Interp::kDelayMs, p));
    CHECK(Near(p.loc[0], 650));
    // Exactly on a sample.
    CHECK(in.Sample(200 + kSkew + kLag + Interp::kDelayMs, p) && Near(p.loc[0], 400));
    // 40 ms past the newest sample: extrapolated along the last velocity.
    CHECK(in.Sample(490 + kSkew + kLag + Interp::kDelayMs, p) && Near(p.loc[0], 980));
    // Far past the newest: extrapolation is capped, then it holds.
    CHECK(in.Sample(5000 + kSkew + kLag + Interp::kDelayMs, p) && Near(p.loc[0], 1100));
    // Before the oldest sample still held.
    CHECK(in.Sample(kSkew, p) && Near(p.loc[0], 0));
  }
  {
    // Jitter: every other packet arrives 40 ms late. Shown movement must stay even,
    // because the timeline is the sender's.
    Interp in;
    Pose p;
    float last = -1;
    bool even = true;
    uint32_t pushed = 0;
    for (uint32_t now = kSkew; now < kSkew + 2000; now += 5) {
      while (pushed * 50 + kSkew + kLag + (pushed % 2 ? 40u : 0u) <= now) {
        in.Push(pushed * 50, now, At(static_cast<float>(pushed) * 100));
        ++pushed;
      }
      if (!in.Sample(now, p)) continue;
      if (last >= 0 && now > kSkew + 400) even = even && Near(p.loc[0] - last, 10, 1.5f);
      last = p.loc[0];
    }
    CHECK(even);
  }
  {
    // Yaw takes the short way across 0, and a teleport snaps instead of sliding.
    Interp in;
    Pose p;
    in.Push(0, kSkew, At(0, 65000));
    in.Push(50, 50 + kSkew, At(10, 536));
    CHECK(in.Sample(25 + kSkew + Interp::kDelayMs, p));
    CHECK(p.yaw == 0);  // halfway from 65000 to 536 through 65536
    in.Push(100, 100 + kSkew, At(50000, 536));
    CHECK(in.Sample(75 + kSkew + Interp::kDelayMs, p) && Near(p.loc[0], 50000));
    // A long pause restarts the timeline: the old samples are dropped.
    in.Push(100 + 5000, 5100 + kSkew, At(7, 0));
    CHECK(in.Count() == 1);
    CHECK(in.Sample(5100 + kSkew, p) && Near(p.loc[0], 7));
  }
  {
    // uint32 clock wrap on both clocks.
    Interp in;
    Pose p;
    const uint32_t s0 = 0xFFFFFF00u, r0 = 0xFFFFFFE0u;
    for (uint32_t i = 0; i < 12; ++i) in.Push(s0 + i * 50, r0 + i * 50, At(static_cast<float>(i)));
    CHECK(in.Sample(r0 + 325 + Interp::kDelayMs, p) && Near(p.loc[0], 6.5f, 0.01f));
  }
  {
    // An enemy that crouches: its location drops 60 units between two samples and its crouch
    // goes 0 -> 1 with it. The crouch is blended like the location, so "height + 60 * crouch"
    // (what a standing copy is put at) never moves, at any moment of the change.
    Interp in;
    Pose p;
    const auto at = [](float z, float crouch) {
      Pose q;
      q.loc[2] = z;
      q.crouch = crouch;
      return q;
    };
    in.Push(0, kSkew, at(1000, 0));
    in.Push(50, 50 + kSkew, at(1000, 0));
    in.Push(100, 100 + kSkew, at(940, 1));  // crouched
    in.Push(150, 150 + kSkew, at(940, 1));
    in.Push(200, 200 + kSkew, at(940, 1));
    in.Push(250, 250 + kSkew, at(1000, 0));  // stands up again
    bool level = true;
    for (uint32_t t = 0; t <= 250; t += 5) {
      CHECK(in.Sample(t + kSkew + Interp::kDelayMs, p));
      level = level && Near(p.loc[2] + 60.0f * p.crouch, 1000, 0.01f);
      CHECK(p.crouch >= 0.0f && p.crouch <= 1.0f);
    }
    CHECK(level);
    CHECK(in.Sample(75 + kSkew + Interp::kDelayMs, p) && Near(p.crouch, 0.5f, 0.01f) && Near(p.loc[2], 970, 0.01f));
    CHECK(in.Sample(150 + kSkew + Interp::kDelayMs, p) && p.crouch == 1.0f);
    // Past the newest sample right after a crouch change: the one-off rise is not carried on as
    // a vertical speed (the copy would shoot upward for 100 ms).
    CHECK(in.Sample(300 + kSkew + Interp::kDelayMs, p) && Near(p.loc[2], 1000, 0.01f) && p.crouch == 0.0f);
    // Without a crouch change the height is extrapolated like the rest (a jump, a fall).
    Interp fall;
    fall.Push(0, kSkew, at(1000, 0));
    fall.Push(50, 50 + kSkew, at(990, 0));
    CHECK(fall.Sample(90 + kSkew + Interp::kDelayMs, p) && Near(p.loc[2], 982, 0.01f));
  }
  {
    // The other player steps from the level (section 0) onto a floating deck (section 1): the
    // same spot reads 150 units lower in the deck's frame. No blend across the change (a blend
    // would put the puppet between two frames), no extrapolation across it, and the section
    // travels with the pose.
    Interp in;
    Pose p;
    const auto at = [](float x, float z, int section) {
      Pose q;
      q.loc[0] = x;
      q.loc[2] = z;
      q.section = section;
      return q;
    };
    in.Push(0, kSkew, at(0, 1000, 0));
    in.Push(50, 50 + kSkew, at(10, 1000, 0));
    in.Push(100, 100 + kSkew, at(20, 850, 1));
    in.Push(150, 150 + kSkew, at(30, 850, 1));
    CHECK(in.Sample(25 + kSkew + Interp::kDelayMs, p) && p.section == 0 && Near(p.loc[0], 5, 0.01f) &&
          Near(p.loc[2], 1000, 0.01f));
    // Between the last sample in section 0 and the first in section 1: the newer one, whole.
    CHECK(in.Sample(75 + kSkew + Interp::kDelayMs, p) && p.section == 1 && Near(p.loc[0], 20, 0.01f) &&
          Near(p.loc[2], 850, 0.01f));
    CHECK(in.Sample(125 + kSkew + Interp::kDelayMs, p) && p.section == 1 && Near(p.loc[0], 25, 0.01f) &&
          Near(p.loc[2], 850, 0.01f));
    // Past the newest sample right after the change: held, not carried on at "150 units in 50 ms".
    Interp step;
    step.Push(0, kSkew, at(0, 1000, 0));
    step.Push(50, 50 + kSkew, at(10, 850, 1));
    CHECK(step.Sample(90 + kSkew + Interp::kDelayMs, p) && p.section == 1 && Near(p.loc[0], 10, 0.01f) &&
          Near(p.loc[2], 850, 0.01f));
  }
  {  // 0.13.0: Target names the sender moment that Sample shows (the skyline spot follows it).
    Interp t;
    uint32_t at_ms = 0;
    CHECK(!t.Target(1000, at_ms));
    Pose q;
    t.Push(500, 520, q);  // 20 ms between the clocks (and the trip)
    CHECK(t.Target(1000, at_ms) && at_ms == 1000 - 20 - Interp::kDelayMs);
    t.Clear();
    CHECK(!t.Target(1000, at_ms));
  }
  if (g_failed) return 1;
  std::puts("interp: all checks passed");
  return 0;
}
