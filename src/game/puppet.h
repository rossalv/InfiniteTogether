#pragma once
#include <string>

#include "game/player.h"

// Phase 4: a visible stand-in ("puppet") for the other player: two mesh actors, body and
// head. The body is a copy of the game's animated crowd-figure archetype and plays
// idle/walk/run/sprint clips matched to its speed (falls back to a static pose). Not an NPC
// pawn: see PLAN.md open question 7 before revisiting that. While connected it follows the
// other player's network state (game/interp.h) wherever both players are in the same part of
// the map, the hub or an arena (0.9.3), in the floating section that player is in. Its meshes
// are part of the hub: it is spawned there once we host or join, and hidden (not removed)
// while the other player cannot be shown, which keeps the meshes loaded in the arena. The
// overlay can also spawn it as a test puppet (hub only).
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
// Moves the test puppet to the right for 2 s and back for 2 s at WalkTestSpeed(), facing
// where it goes. A new request cancels the one still running.
void RequestWalkTest();
float WalkTestSpeed();
void SetWalkTestSpeed(float units_per_s);
// Tuning: the ground speed at which a clip's feet don't slide at play rate 1.
// gait 1 = walk, 2 = run, 3 = sprint.
float ClipSpeed(int gait);
void SetClipSpeed(int gait, float units_per_s);
// Logs each clip's measured ground speed (from the planted foot) every 2 s while it moves.
bool FootProbe();
void SetFootProbe(bool on);

// Show the other player as a puppet while connected (default on; the overlay saves it).
bool FollowNet();
void SetFollowNet(bool on);

void Tick(const PlayerSnapshot& s);  // sampler thread

struct Status {
  bool alive = false;
  bool net = false;   // it is the other player's puppet, not the test puppet
  bool hidden = false;  // kept but not shown (the other player is not where we are); `last` says why
  std::string actor;  // full name
  std::string anim;   // e.g. "walk x1.05 at 180 u/s" (empty: not animated)
  std::string gear;   // e.g. "Machine Gun in the hand", or why it is not shown (empty: nothing held)
  std::string last;   // result of the last request
  // 0.13.0: on a skyline, how the stand-in follows the rail ("exact on <piece>", or why it
  // follows the smoothed position instead); "" = not on a skyline.
  std::string rail;
  uint32_t rail_exact_frames = 0, rail_smoothed_frames = 0;
  // 0.14.0: the skyline clip on the stand-in now (latch, hang idle, lean frame, dismount, falls;
  // game/rails.h RideAnim); "" = none (it walks or stands).
  std::string ride;
};
Status GetStatus();

}  // namespace it::game::puppet
