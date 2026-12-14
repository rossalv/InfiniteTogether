// Tests for game/gate.h (when the other player's hits and kills may be applied here).
#include <cstdint>
#include <cstdio>

#include "game/gate.h"

namespace {
int g_failed = 0;
void Check(bool ok, const char* what, int line) {
  if (ok) return;
  ++g_failed;
  std::printf("FAIL line %d: %s\n", line, what);
}
#define CHECK(x) Check((x), #x, __LINE__)

namespace gt = it::game::gate;

// Feeds the same inputs every 50 ms (the sampler's pace) for `ms` of time.
void Run(gt::Gate& g, uint64_t& now, uint64_t ms, bool paused, bool running, bool enemies) {
  for (uint64_t t = 0; t < ms; t += 50) {
    now += 50;
    gt::Update(g, paused, running, enemies, now);
  }
}
}  // namespace

int main() {
  // The counter readings seen in the Zeal (two-PC run, 2026-12-12).
  CHECK(!gt::Running(true, true, 0));    // host at the "Prepare for battle" box
  CHECK(!gt::Running(true, false, 0));   // client at the box, and between two waves
  CHECK(!gt::Running(true, false, 5));   // just after Enter: the count is set, the wave is not on
  CHECK(gt::Running(true, true, 5));     // fighting
  CHECK(gt::Running(true, true, 1));
  CHECK(gt::Running(false, false, 0));   // no counter (not an arena): nothing to wait for
  CHECK(gt::Running(false, true, 0));
  // The other game's counter (host, before a hand-over): not heard yet = not running.
  CHECK(!gt::OtherRunning(false, false, false, 0));
  CHECK(!gt::OtherRunning(false, true, true, 5));
  CHECK(gt::OtherRunning(true, true, true, 5));
  CHECK(!gt::OtherRunning(true, true, false, 0));
  CHECK(gt::OtherRunning(true, false, false, 0));  // heard: no counter there (not an arena)

  {  // The box, then Enter: closed while paused, opens kSettleMs after the wave runs.
    gt::Gate g;
    uint64_t now = 1000;
    Run(g, now, 30000, true, false, true);  // 30 s at the box (paused): the valve does not count
    CHECK(!g.open && !g.wave_on && !g.valve);
    Run(g, now, 300, false, false, true);   // Enter: "not active, 5 left"
    CHECK(!g.open && !g.wave_on);
    gt::Update(g, false, true, true, now += 50);  // "active, 5 left"
    CHECK(g.wave_on);
    CHECK(!g.open);  // not settled yet
    Run(g, now, gt::kSettleMs, false, true, true);
    CHECK(g.open && g.wave_on && !g.valve);
    // A pause menu in the fight: the wave stays on (hand-overs stay), nothing is applied.
    Run(g, now, 5000, true, true, true);
    CHECK(!g.open && g.wave_on);
    gt::Update(g, false, true, true, now += 50);
    CHECK(!g.open);  // settles again after the pause
    Run(g, now, gt::kSettleMs, false, true, true);
    CHECK(g.open);
    // Wave cleared: "active, 0 left", then "not active" for 30 s with no enemy alive.
    Run(g, now, 32000, false, false, false);
    CHECK(!g.open && !g.wave_on && !g.valve);  // no enemies: the valve never counts
    // Next wave.
    Run(g, now, 1000, false, true, true);
    CHECK(g.open);
  }
  {  // The valve: enemies alive, unpaused, the counter never says a wave runs.
    gt::Gate g;
    uint64_t now = 5;
    Run(g, now, gt::kValveMs - 1000, false, false, true);
    CHECK(!g.open && !g.wave_on && !g.valve);
    Run(g, now, 1100, false, false, true);
    CHECK(g.valve && g.wave_on);
    Run(g, now, gt::kSettleMs, false, false, true);
    CHECK(g.open);
    // It stays open over a gap without enemies (the next group) and over a pause's end.
    Run(g, now, 3000, false, false, false);
    CHECK(g.valve && g.open);
    Run(g, now, 2000, true, false, true);
    CHECK(g.valve && g.wave_on && !g.open);
    Run(g, now, gt::kSettleMs + 50, false, false, true);
    CHECK(g.open);
    // The counter works after all: back to the counter (the valve is off again).
    Run(g, now, 500, false, true, true);
    CHECK(!g.valve && g.open);
    Run(g, now, 500, false, false, true);
    CHECK(!g.valve && !g.open && !g.wave_on);
  }
  {  // Paused time and gaps without enemies do not add up to the valve.
    gt::Gate g;
    uint64_t now = 100;
    for (int i = 0; i < 10; ++i) {
      Run(g, now, 5000, false, false, true);   // 5 s of enemies without a wave
      Run(g, now, 1000, false, false, false);  // none alive: start over
    }
    CHECK(!g.valve);
    for (int i = 0; i < 10; ++i) {
      Run(g, now, 5000, false, false, true);
      Run(g, now, 60000, true, false, true);  // paused: not counted, not reset
    }
    CHECK(g.valve);  // 50 s unpaused in all
  }
  {  // A stalled thread: one long step counts as kMaxStepMs at most.
    gt::Gate g;
    uint64_t now = 100;
    gt::Update(g, false, false, true, now);
    gt::Update(g, false, false, true, now += 60000);
    CHECK(!g.valve && g.idle_ms == gt::kMaxStepMs);
    // The clock going backwards counts nothing.
    gt::Update(g, false, false, true, now -= 1000);
    CHECK(g.idle_ms == gt::kMaxStepMs);
  }
  {  // No counter: open after the settle time, closed while paused.
    gt::Gate g;
    uint64_t now = 1000;
    gt::Update(g, false, gt::Running(false, false, 0), false, now);  // the first call counts nothing
    CHECK(!g.open && g.wave_on);
    Run(g, now, gt::kSettleMs, false, true, false);
    CHECK(g.open);
    Run(g, now, 100, true, true, false);
    CHECK(!g.open);
  }
  {  // 0.11.1: a new controller opens the reload window; the first one and gaps do not.
    gt::Reload w;
    CHECK(!gt::NoteController(w, 0x1000, 100));  // the first controller: no reload
    CHECK(!gt::Reloading(w, 100));
    CHECK(!gt::NoteController(w, 0, 200));  // loading: no controller, nothing changes
    CHECK(!gt::NoteController(w, 0x1000, 300));  // the same one back (death screen): no reload
    CHECK(!gt::Reloading(w, 300));
    CHECK(gt::NoteController(w, 0x2000, 1000));  // a new one: the world was loaded again
    CHECK(gt::Reloading(w, 1000) && gt::Reloading(w, 1000 + gt::kReloadWindowMs - 1));
    CHECK(!gt::NoteController(w, 0x2000, 1100));  // seen again: not new
    CHECK(!gt::Reloading(w, 1000 + gt::kReloadWindowMs));
  }
  if (g_failed) return 1;
  std::puts("gate: all checks passed");
  return 0;
}
