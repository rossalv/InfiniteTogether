#pragma once
#include <cstdint>
#include <string>

#include "game/player.h"

// Developer commands for reverse engineering (Phase 5): a text file next to the DLL,
// InfiniteTogether.cmd, is read and deleted by the sampler thread, one command per line. (A
// second copy of the game on this PC reads InfiniteTogether.2.cmd instead: core/copy.h.)
// Only active when InfiniteTogether.ini has [Dev] Commands=1, so a player's install ignores
// it. Results go to InfiniteTogether.log ("[dev]" lines). Calls and writes run on the game
// thread; everything else only reads.
//
//   trace <seconds> | trace stop       every distinct ProcessEvent (function, class) + counts
//   watch <seconds> <Name>[,<Name>..]  each call of these functions: self, stack, params
//   call <target> <Pkg.Class.Func> [param=value ...]   then logs every param after the call
//   set <target> <Property> <value>    writes one reflected field
//   get <target> <Property>[,<Property>..]
//   list <ClassName> [max]             live instances (IsA), with distance to the player
//   host [port] | join <ip> [port] | disconnect   networking without the overlay (host: 127.0.0.1)
//   console <command...>              PlayerController.ConsoleCommand (e.g. "open <map>")
//   god [off]                          refill the player's health and shield every frame
//   restart                            the overlay's "Restart the arena on both PCs" button
//   copymode <0|1|2>                   how the other PC's enemies are held here (saved, like the overlay)
//   steer <mask>                       game/steer.h options for suspended copies (kOpt* bits, not saved)
//   combat                             logs the combat and steering status (what the overlay shows)
//   ai off [tick|freeze|both] | ai on  AI enemies' brains off (re-applied every second) / on
//   droplink | rejoin | autoreconnect <s> | link   0.11.0: cut the link without a goodbye (as a dead
//                                      line would), Rejoin, the joiner's retry time, log the link status
//   liz                                0.11.0: logs what is known of both Elizabeths and their throws
//   menu | menuwalk | menucancel       0.12.0: log the game's menu screens as the menu walk sees them
//                                      (game/menu.h) / walk into Clash in the Clouds / stop the walk
//   ready [0] | play | lobby           0.12.0: the lobby panel's Ready, Play (host) or Go to the host
//                                      (joiner), and what the panel would show
//   killwave                           0.12.0, host: every live enemy dies (to reach the armory in tests)
//
// Targets: pc | pawn | weapon | =Full.Path | #GObjectsIndex | near:<Class> | first:<Class>
// Values: numbers, objects (target syntax), names (n:Name), vectors (v:x,y,z), rotators
// (r:p,y,r), "none".
namespace it::game::devcmd {

void Tick(const PlayerSnapshot& s);  // sampler thread

// The dev "god" mode is on (the player's health and shield are refilled every frame, so a hit
// leaves no health drop to see). Any thread.
bool GodOn();

// Shared helpers (also used by Phase 5 code): resolve a target / find live instances.
uintptr_t ResolveTarget(const std::string& spec, const PlayerSnapshot& s);

}  // namespace it::game::devcmd
