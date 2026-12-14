#pragma once
#include <algorithm>
#include <cstdint>

// 0.9.3: the wave gate. Pure logic, no game or network dependencies (tests/gate_test.cpp).
//
// Each player starts a Clash in the Clouds wave in their own game (the "Prepare for battle"
// box), and the arena's Kismet only counts kills once its wave runs. Seen in the first two-PC
// run (2026-12-12): the client killed an enemy 7 s before the host closed its box; the host's
// game took the kill at once, then set "5 enemies left" with 4 alive and wave 1 never ended.
//
// So what the OTHER player did to an enemy (a hit, a kill) is only applied here while this
// game's own wave runs and the game is not paused; until then it waits, in order. The host
// gives enemies to the client only while both games' waves run.
//
// "Runs" goes by the game's own counter (game/arena.h). Readings seen in the Zeal:
//   at the box            host "wave 1 of 15, active, 0 left", client "wave 0 of 0, not active"
//   after Enter           "not active, 5 left" for 0.3 s, then "active, 5 left"
//   wave cleared          "active, 0 left", then "not active, 0 left" until the next wave
// No counter (not an arena): nothing to wait for.
namespace it::game::gate {

inline bool Running(bool known, bool active, int left) { return !known || (active && left > 0); }

// 0.11.1: the OTHER game's wave, as the host reads it before giving the client an enemy. Its
// counter has to have arrived first: seen 2026-12-14, an enemy went to the client 2.3 s after the
// link came up, before the client's first wave message said whether its wave ran. Every protocol
// 9 peer sends its counter on connect and on every change, so "not heard yet" only lasts a moment.
inline bool OtherRunning(bool heard, bool known, bool active, int left) {
  return heard && Running(known, active, left);
}

// 0.11.1: a new player controller means the game loaded the world again (Restart Checkpoint, the
// way back to the hub; every load made a new XPlayerControllerSPChallenge_N, seen 2026-12-14).
// The enemies go with the old world, all at once and none killed: that looks like an arena
// restart, but the player left the arena, and the other PC must not restart its own (seen
// 2026-12-14: a client's Restart Checkpoint to the hub told the host to restart wave 1). An
// arena's own restart ("Restart room from wave 1") keeps the controller.
struct Reload {
  uint64_t pc = 0;     // the controller of the last pass that had one
  uint64_t until = 0;  // a mass vanish before this time is the load, not a restart
};
inline constexpr uint64_t kReloadWindowMs = 5000;
// Once per pass, `pc` 0 while there is none (loading). True on the pass a new one is first seen.
inline bool NoteController(Reload& w, uint64_t pc, uint64_t now_ms) {
  if (!pc) return false;
  const bool fresh = w.pc && pc != w.pc;
  w.pc = pc;
  if (fresh) w.until = now_ms + kReloadWindowMs;
  return fresh;
}
inline bool Reloading(const Reload& w, uint64_t now_ms) { return now_ms < w.until; }

// Safety valve: enemies are alive and the game is not paused, but the counter says no wave runs
// for this long (an arena whose Kismet counts differently). Then the enemies are trusted over
// the counter until the counter says a wave runs again.
inline constexpr uint64_t kValveMs = 20000;
// The gate opens once the wave has been running, unpaused, this long (the counter is set a
// moment before the wave's other steps).
inline constexpr uint64_t kSettleMs = 300;
// One Update() counts at most this much time (a stalled thread is not 20 s of fighting).
inline constexpr uint64_t kMaxStepMs = 500;

struct Gate {
  uint64_t last_ms = 0;
  uint64_t idle_ms = 0;  // unpaused time with enemies alive and no wave running
  uint64_t ok_ms = 0;    // unpaused time with the wave on, up to kSettleMs
  bool valve = false;
  // Results of the last Update():
  bool wave_on = false;  // a wave runs here (the counter says so, or the valve)
  bool open = false;     // the other player's hits and kills may be applied now
};

// Once per tick. `running`: Running() of this game's counter. `enemies`: any enemy alive here.
inline void Update(Gate& g, bool paused, bool running, bool enemies, uint64_t now_ms) {
  const uint64_t dt = g.last_ms && now_ms > g.last_ms ? std::min(now_ms - g.last_ms, kMaxStepMs) : 0;
  g.last_ms = now_ms ? now_ms : 1;
  if (running) {
    g.idle_ms = 0;
    g.valve = false;
  } else if (!enemies) {
    g.idle_ms = 0;  // nothing to fight: not a wave the counter missed (an open valve stays)
  } else if (!paused) {
    g.idle_ms += dt;
    if (g.idle_ms >= kValveMs) g.valve = true;
  }
  g.wave_on = running || g.valve;
  g.ok_ms = g.wave_on && !paused ? std::min(g.ok_ms + dt, kSettleMs) : 0;
  g.open = g.ok_ms >= kSettleMs;
}

}  // namespace it::game::gate
