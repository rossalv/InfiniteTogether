#pragma once
#include <string>

#include "game/player.h"

// Phase 4: a visible stand-in for the other player. Step 2 = a manually spawned test actor
// (SkeletalMeshActorSpawnable + a skeletal mesh loaded in the current map).
// Requests come from the overlay (any thread). Tick() runs on the sampler thread: it resolves
// classes/meshes/functions (slow object scans stay off the game thread) and posts the short
// game-thread work. The actor pointer is re-validated before every use; a map change destroys
// the actor and Tick() notices.
namespace it::game::puppet {

inline constexpr const char* kDefaultMesh = "Costume_Male_Continental.ContinentalSoldier_Body";

void RequestSpawn(const std::string& mesh_path);  // ~200 units in front of the player
void RequestNudge();  // floating location +100 X, yaw +90 deg; logs all coordinate spaces
void RequestRemove();

void Tick(const PlayerSnapshot& s);  // sampler thread

struct Status {
  bool alive = false;
  std::string actor;  // full name
  std::string last;   // result of the last request
};
Status GetStatus();

}  // namespace it::game::puppet
