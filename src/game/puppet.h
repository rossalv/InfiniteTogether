#pragma once
#include <string>

#include "game/player.h"

// Phase 4: a visible stand-in ("puppet") for the other player: two inert mesh actors, body
// and head, in the CitC hub. Not an NPC pawn: see PLAN.md open question 7 before revisiting
// that. While connected and both players are in the hub it follows the other player's
// network state (game/interp.h). The overlay can also spawn it as a test puppet.
// Objects are resolved on the sampler thread; spawning, moving and removing run on the game
// thread. Every actor is re-identified (pointer + GObjects index + name) before each use.
namespace it::game::puppet {

struct SpawnSpec {
  std::string body_mesh = "DLCA_Toasty.DLCA_MaleBody_Toasty";
  std::string head_mesh = "DLCA_Toasty.DLCA_MaleHead_Toasty";
};

void RequestSpawn(const SpawnSpec& spec);  // ~200 units in front of the player, facing them
void RequestNudge();   // floating location +100 X, yaw +90 deg; logs all coordinate spaces
void RequestRemove();
// Moves the test puppet 300 units to the right and back over 4 s (it slides: mesh actors
// have no walk animation). A new request cancels the one still running.
void RequestWalkTest();
// Logs the animation inputs of the player's own pawn once a second for 4 s (walk with W).
void RequestProbeMe();

// Show the other player as a puppet while connected (default on; the overlay saves it).
bool FollowNet();
void SetFollowNet(bool on);

void Tick(const PlayerSnapshot& s);  // sampler thread

struct Status {
  bool alive = false;
  bool net = false;   // it is the other player's puppet, not the test puppet
  std::string actor;  // full name
  std::string last;   // result of the last request
};
Status GetStatus();

}  // namespace it::game::puppet
