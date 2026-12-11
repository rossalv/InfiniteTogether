#pragma once
#include <string>

#include "game/player.h"

// Phase 4: a visible stand-in for the other player.
// Two kinds while we evaluate (PLAN.md Phase 4 step 3):
//  - MeshActor: SkeletalMeshActorSpawnable + one skeletal mesh (no head, no animation).
//  - Pawn: a real character (e.g. XHuman) spawned from an NPC archetype with Actor.Spawn's
//    ActorTemplate, WITHOUT a controller (pawns spawned mid-game get none), so no AI runs.
//    Optional body mesh and head attachment set (XPawn.AttachmentSetArchetype).
// Requests come from the overlay (any thread). Tick() runs on the sampler thread: it resolves
// objects (slow scans stay off the game thread) and posts the short game-thread work. The
// actor is re-validated (GObjects entry + class) before every use; a map change destroys it.
namespace it::game::puppet {

struct SpawnSpec {
  bool pawn = true;
  std::string pawn_template = "DLCA_Arc_Melee.DLCA_Melee_Pawn";             // Pawn kind
  std::string body_mesh = "DLCA_Toasty.DLCA_MaleBody_Toasty";               // both kinds
  std::string head_set = "DLCA_Arc_XActorAttachments.DLCA_MaleHead_Toasty_SET";  // Pawn kind
  // Pawn kind: also call Pawn.SpawnDefaultController (the template's ControllerClass, plain
  // Engine.AIController for DLCA_Melee_Pawn), so walking physics runs.
  bool controller = false;
};

void RequestSpawn(const SpawnSpec& spec);  // ~200 units in front of the player, facing them
void RequestNudge();   // floating location +100 X, yaw +90 deg; logs all coordinate spaces
void RequestRemove();
// Phase 4 step 3 experiment: put the puppet 500 units ahead of the player's view and walk it
// right for 2 s and back for 2 s (moved every frame; Velocity written for the animation).
// Setting Acceleration and letting walking physics move it does nothing without a controller
// (0 units, verified), and physics zeroes our Velocity before the animation reads it.
enum class WalkMode {
  Teleport,          // move every frame, write Velocity
  TeleportOverride,  // + XPawn.ReplicatedAnimatedSpeed {bUseAnimatedSpeedOverride, speed}
  Accel,             // only write Acceleration and let walking physics move it (needs a controller)
};
void RequestWalkTest(WalkMode mode);
// Logs the animation inputs of the player's own pawn once a second for 4 s (walk with W).
void RequestProbeMe();

void Tick(const PlayerSnapshot& s);  // sampler thread

struct Status {
  bool alive = false;
  std::string actor;  // full name
  std::string last;   // result of the last request
};
Status GetStatus();

}  // namespace it::game::puppet
