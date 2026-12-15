#pragma once
#include <cstdint>
#include <string>

// The arena's own Kismet steps, fired by the mod (Phase 6).
//
// "Restart room from wave 1" (verified in game 2026-12-12, The O.P.S. Zeal): the death screen is
// a Kismet XSeqAct_DisplayModalDialog (archetype DLCA_Arc_GFxMovies.DLCA_SelectionModal) whose
// output link "RestartRoom" leads to the op that restarts the room in place (an
// XSeqAct_PlayerAbilityFilter, input 0). Engine.SequenceOp.ForceActivateInput(InputIdx) on that
// op restarts the room from wave 1 about 3 s later, with no dialog, and keeps the player
// controller. The console has no working restart on this build (LoadCheckpoint does nothing;
// the pause menu's "Restart Checkpoint" reloads the map to the hub).
namespace it::game::kismet {

struct Step {
  uintptr_t op = 0;   // the SequenceOp the link leads to
  uintptr_t cls = 0;  // its class, re-checked before the call
  std::string name;   // its object name, re-checked before the call
  int32_t input = 0;  // the input it is linked to
  std::string path;   // for the log
  int found = 0;      // how many live dialogs had the link (the first is used)
};

// Sampler thread (guarded reads only): the live op that the first live death-screen dialog's
// "RestartRoom" output leads to. False if there is none (not in an arena, or loading).
bool FindRestartRoom(Step& out);

// 0.12.0, sampler thread: the step the armory door of `arena` ("ZEP") leads to, the armory
// prefab's XSeqAct_ToggleReactiveActorUse_3 with input 1 (game/ready.h ArmoryStartPath; static
// recon of all four arenas, docs/recon/arenas_0.11.0.md part 2e). Firing it starts the next wave
// as the door does: fade, teleport to the wave's start, the wave (seen 2026-12-14, Check O).
// False if that armory level is not loaded.
bool FindArmoryStart(const std::string& arena, Step& out);

// GAME THREAD ONLY: re-validates `s` and calls ForceActivateInput(s.input) on it.
bool Fire(const Step& s);

// Sampler thread only (guarded reads; resolves its fields once, not thread-safe): is the game
// paused (pc.WorldInfo.Pauser set)? Kismet does not run while it is: a fired step waits until
// the game unpauses (seen 2026-12-12: "Prepare for battle" pauses the game, and a restart
// fired then ran the moment the box was closed).
bool GamePaused(uintptr_t pc);

}  // namespace it::game::kismet
