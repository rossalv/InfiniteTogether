#pragma once
#include <cstdint>
#include <string>

#include "game/player.h"
#include "game/ready.h"

// 0.12.0: the menu walk (game/ready.h) in the running game. From the main menu into Clash in
// the Clouds the way the player's keys do it, on the game's own two screens: the main menu
// (XMainMenu: move to the DLC entry, accept) and the DLC screen (XDLCMissionsScreen: move to
// Clash in the Clouds, accept). Each step is checked in the screens' fields before the next one.
// Nothing is ever pressed on another screen, a message box of the game above all (the save
// trap of two copies on one PC, docs/two_copies.md).
//
// Every class, field and function is found by name (XCore, this exe's class lists); a missing
// one turns the walk off with a log line, and the player starts Clash in the Clouds from the
// game's menu as before. The screens are found by an object scan on the sampler thread; the
// calls run on the game thread (gt::Post).
namespace it::game::menu {

// Any thread: start a walk (on the next sampler tick). `why` goes to the log.
void Start(const char* why);
// Any thread: stop a walk under way (nothing more is pressed).
void Cancel(const char* why);

// Sampler thread, every tick (side::Tick calls it).
void Tick(const PlayerSnapshot& s);

struct Status {
  bool available = false;   // every name was found (else the walk cannot run here)
  std::string missing;      // if not: what was missing
  bool busy = false;        // a walk is under way
  ready::Step step = ready::Step::Idle;
  std::string why;          // Failed: what to tell the player
  bool message = false;     // Failed because the game put up a message box after the last Accept
  uint64_t changed_tick = 0;  // GetTickCount64() when step last changed
  uint32_t walks = 0;       // walks started since the game started
};
Status GetStatus();

// Sampler thread (dev command "menu"): logs what the walk would see now: the screens on the
// stack, their lists and selections, the DLC list.
void LogScreens();

}  // namespace it::game::menu
