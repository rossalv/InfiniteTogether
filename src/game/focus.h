#pragma once
#include <string>

// 0.11.2: keep the game running while its window is in the background.
//
// The game pauses itself when its window loses the focus (the pause menu opens and
// WorldInfo.Pauser is set). With two copies of the game on one PC (core/copy.h) only one window
// has the focus, so the other copy would always stand still. The engine has a stock setting for
// this, Engine.bPauseOnLossOfFocus (TRUE in BaseEngine.ini, [Engine.Engine]). While another copy
// of the game runs on this PC we clear that bit on the live engine object, on the game thread,
// and put the old value back when we are alone again. No ini file is written, and a player with
// one copy of the game never sees a difference.
//
// Whether that one bit is all the game looks at is checked in game, not here: see PLAN.md
// ("Two copies on one PC").
namespace it::game::focus {

// [Dev] KeepRunning in InfiniteTogether.ini, or the developer command "focus <n>":
inline constexpr int kNever = 0;   // leave the game alone
inline constexpr int kAlways = 1;  // also with a single copy (tests)
inline constexpr int kAuto = 2;    // the default: only while another copy runs on this PC

// Pure: should the pause on loss of focus be off right now?
inline bool Want(int mode, bool others_running) {
  return mode == kAlways || (mode == kAuto && others_running);
}

// Sampler thread, every sample; decides once a second. Needs ue::Ready().
void Tick();

void SetMode(int mode);  // any other value counts as kAuto

struct Status {
  int mode = kAuto;
  bool others = false;   // another copy of the game with the mod runs on this PC
  bool found = false;    // the engine object and its bPauseOnLossOfFocus bit were found
  bool applied = false;  // we cleared the bit (and still owe the old value back)
  int original = -1;     // the bit before we touched it (-1 not read yet)
  int current = -1;      // the bit at the last look (-1 not read yet)
  std::string engine;    // the engine object's full name
};
Status GetStatus();

}  // namespace it::game::focus
