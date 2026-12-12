#pragma once
#include <cstdint>

// Clash in the Clouds arena state the game keeps itself (Phase 6).
//
// The wave counter lives on the player controller, XCore.XPlayerControllerSPChallenge
// (CurrentWaveNumber, MaxWaveNumber, NumberOfEnemiesLeft, bWaveIsActive, CurrentScore; names
// from this exe's class dump, 2026-12-12; the arenas' Kismet sets them: "Current Wave Number",
// "Set Enemies Left", "Wave Started" / "Wave Finished"). Read by name through reflection.
namespace it::game::arena {

struct GameWave {
  bool known = false;   // our controller is an XPlayerControllerSPChallenge and the fields were read
  bool active = false;  // bWaveIsActive
  int wave = 0;         // CurrentWaveNumber
  int waves = 0;        // MaxWaveNumber
  int left = 0;         // NumberOfEnemiesLeft
  int score = 0;        // CurrentScore
  // What goes over the wire and is compared between the two PCs (the score is each PC's own).
  bool SameWave(const GameWave& o) const {
    return known == o.known && active == o.active && wave == o.wave && waves == o.waves && left == o.left;
  }
};

// Sampler thread only (guarded reads; resolves its fields once, not thread-safe). `pc`: the
// local player controller (0 = none).
GameWave ReadGameWave(uintptr_t pc);

}  // namespace it::game::arena
