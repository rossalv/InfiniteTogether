#pragma once
#include <cstdint>
#include <string>

#include "game/arena.h"
#include "game/player.h"

// Phase 5: co-op combat, host-authoritative (PLAN.md "Phase 5 design").
//
// Host: every AI enemy pawn on the map (an XPawn possessed by an XAIController that is not
// Elizabeth's) gets a net id and is announced (EnemySpawn); its position, health and shield go
// out at 20 Hz (EnemyStates); its death goes out once (EnemyDeath). Hits the client reports
// (Hit) are applied on the game thread: shield first, then health; a lethal hit kills the
// enemy through the game (XPawn.XKilledBy, instigator = the host's own controller), so score,
// loot and the wave counter stay the game's own.
//
// Client: its own game spawns the same wave; every local enemy is frozen (FreezePawn) and its
// weapon blocked (StandardFire skipped); each host enemy is paired with a local pawn of the same
// archetype, which then follows the host's position/health. Health drops the host did not send
// are the client's hits (Hit); a host death kills the pawn through the game.
//
// Enemies are found and read on the sampler thread (guarded reads only); every write or call
// runs on the game thread and re-identifies the pawn first (pointer + GObjects index + name).
namespace it::game::combat {

void Tick(const PlayerSnapshot& s);  // sampler thread, ~20 Hz

struct Status {
  std::string role;  // "off", "host", "client"
  int tracked = 0, alive = 0;
  uint32_t spawns_sent = 0, deaths_sent = 0, hits_applied = 0, hits_refused = 0, kills_by_client = 0;
  uint32_t client_possessions = 0;  // enemies the joiner possessed (host side, protocol 11)
  uint32_t msgs_received = 0;
  uint32_t fire_blocked = 0;  // client: frozen enemies' shots skipped
  // Client meaning of the shared counters: spawns_sent = host enemies paired with a local pawn,
  // tracked = local enemy pawns, hits_applied = hits sent, deaths_sent = host deaths received.
  std::string last;  // newest notable event
  // Phase 6: the other player (died, back, wave restarted), and the host's wave as seen.
  std::string notice;
  unsigned long long notice_ms = 0;  // GetTickCount64 when `notice` was set
  // The host's wave as the mod counts it from the enemies it sees (client: from WaveState).
  int wave = 0, wave_left = 0;
  int wave_phase = 0;           // 0 none, 1 fighting, 2 cleared
  // The game's own wave counter (game/arena.h), here and on the other PC (protocol 7).
  arena::GameWave game, other_game;
  bool other_game_heard = false;  // the other PC's counter arrived since the link came up
  // 0.9.3, the wave gate (game/gate.h): what the other player did to an enemy is applied here
  // only while this game's own wave runs, unpaused. `waiting`: host = the client's hits held
  // back, client = enemies the host killed whose copies here are not killed yet.
  // `handover_wait` (host): enemies stay with the host because 1 = our wave does not run (or we
  // are paused), 2 = the client has not started its wave.
  bool gate_open = true, gate_valve = false;
  int waiting = 0;
  int handover_wait = 0;
  // Host: how enemy deaths showed (PLAN.md open question on gibbed enemies): the pawn still
  // there (health 0 or unpossessed), gone after a kill we saw, gone with no kill seen.
  uint32_t deaths_seen_dead = 0, deaths_gone_killed = 0, deaths_gone = 0;
  // The damage log: hits our player took; from enemies this PC's AI runs against us (expected),
  // from copies that only follow the other PC (must stay 0), and how many came from melee enemies.
  uint32_t dmg_hits = 0, dmg_ours = 0, dmg_held = 0, dmg_melee = 0;
  // 0.11.0, a link that can be picked up again (game/resume.h). link_waiting: the link is down
  // and this side keeps what it knows for the other player to come back (keep_left_ms more).
  // resumes: how often a session was picked up again. hits_owed (client): hits of ours the
  // host has not answered yet. hits_resent (client) / hits_repeated (host): sent again after a
  // rejoin / arrived twice and taken once. roster_died (client): copies whose enemies died on
  // the host while the link was down.
  bool link_waiting = false;
  uint32_t keep_left_ms = 0;
  uint32_t resumes = 0, hits_owed = 0, hits_resent = 0, hits_repeated = 0, roster_died = 0;
};
Status GetStatus();

// How copies of enemies the other PC runs are held here: 0 frozen (verified; they slide in a
// frozen pose), 1 frozen + velocity (unverified), 2 suspended + steered (unverified: AI off,
// animation on, legs follow the other PC's movement). Saved as [Combat] CopyMode.
int CopyMode();
void SetCopyMode(int mode);

// Restarts in sync (Phase 6). RequestRestartBoth: our player pressed "Restart the arena on both
// PCs": the other PC is asked to restart too (RestartRequest) and the arena's own "Restart room
// from wave 1" step fires here (game/kismet.h; verified on one PC, 2026-12-12; [Combat]
// RestartCommand, default empty, is a console fallback). AutoRestart (default on): obey
// the other player's button. FollowRestarts (default off): also restart when the other PC's
// arena was reset by the game itself (detected, so less certain). Saved in InfiniteTogether.ini.
void RequestRestartBoth();
// 0.12.0, dev command "killwave" (host, tests only): every live enemy the host runs dies, killed
// by the host's controller, on the next tick.
void TestKillWave();
bool AutoRestart();
void SetAutoRestart(bool on);
bool FollowRestarts();
void SetFollowRestarts(bool on);

}  // namespace it::game::combat
