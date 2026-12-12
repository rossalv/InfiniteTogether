# 0.9.0 in-game checks: one PC against the test peer (about 20 minutes)

**Run on 2026-12-12: checks 1 to 4 pass (results in PLAN.md, "In-game results").** Left for a
person: the lines marked **Eyes** in check 2, and check 5. 0.9.1 fixes the two small bugs that
run found (a short height pop at a crouch change, a missing log line). 0.9.2 fixes a freeze
that only showed once the test peer said `--section 1` (step 4 below): use 0.9.2 for any rerun
and for the two-PC test.

0.9.0 (protocol 7) was written and tested in the cloud first: unit tests and two test peers
talking to each other. These five checks are its first run in the game, on one PC, before
the two-PC run (docs/two_pc_test.md). Most of each check is read from the log, so
Claude can run them through the dev command file; the lines marked **Eyes** need a person
looking at the screen.

## Setup
1. Build with MSVC (`cmake --build build --config Release`), run
   `ctest --test-dir build -C Release` (6 tests), install the DLL (scripts/install.ps1). The
   overlay title must say the version under test (**0.9.2** for a rerun; the run recorded here
   was 0.9.0).
2. `InfiniteTogether.ini` next to the DLL: `[Dev] Commands=1`.
3. Start the game, Clash in the Clouds, enter The O.P.S. Zeal (wave 1 = 3 pistol soldiers and
   2 melee). Dev commands go into `InfiniteTogether.cmd` next to the DLL, one per line.
4. The test peer is `build\Release\fakepeer.exe`. `WAVE` below stands for
   `--enemies "DLCA_Arc_Melee.DLCA_Melee_Pawn:2,DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn:3"`.
   **Always add `--section 1` to a `fakepeer host` line in The O.P.S. Zeal**: its deck is
   floating section 1, which is what a real host says there. Without it the copies sit at one
   world height, up to 151 units off the bobbing deck, and the path two real PCs take is not
   tested (this hid a freeze in 0.9.0 and 0.9.1; fixed in 0.9.2). Add `--bind 127.0.0.1` so
   Windows Firewall does not ask.

## Check 1. The new fields resolve (2 min)
The game joins `fakepeer host WAVE` (`join 127.0.0.1`), `copymode 2`.
- Log: `[steer] resolved: steer gait manual-dest face-tracker turn-thresholds turn-action crouch section`.
  A part shown as `NO-<part>` did not resolve on this exe: note which.
- Log: `[arena] the game's wave counter: XPlayerControllerSPChallenge.CurrentWaveNumber +0x1C10, ...`.
- Log: `[combat] the game's wave counter: wave 1 of 15, active, 5 enemies left` after Enter on
  "Prepare for battle". Note the real numbers: do the game's wave and enemy count agree with
  the HUD ("Wave 1 of 15, 5 enemies remaining")? What does it say while "Prepare for battle"
  is still open?
- fakepeer prints `wave ... | game wave 1 of 15 ...` for the game's counter, and the overlay
  shows "Game's wave here: ... | other PC: wave 1 of 15".

## Check 2. Walking copies stop, start and turn (5 min)
The game joins `fakepeer host WAVE --stop-go --crouch`, `copymode 2`, `god`.
- Log: `[steer] XHuman_N: steered (movement model found, the other PC sends its gait)` for each
  copy, then `[steer] N XAction_TurnTo object(s) for the turn block` and `turn block on: ...`.
- Dev command `combat` twice, 10 s apart: "steered 5", "starts" and "stops" both go up (each
  circling copy stops and starts once every 6 s), "face targets cleared" above 0.
- `tools/recon/track.py <XHuman_N> 20` on a circling copy: it moves for about 4 s, then stays
  within a few units for about 2 s, again and again.
- **Eyes:** the four circling copies walk with moving legs, slow down and stand when the test
  peer's enemies stop, and start again without sliding. They do not spin on the spot toward
  the player while walking.
- **Eyes:** the copy that stands in front. The test peer lowers it by 60 units for 3 s of
  every 6 and says "crouching". A copy cannot crouch, so it is raised by the same amount: it
  must stand with its feet on the floor the whole time. If it sinks into the floor every 3 s,
  the crouch part failed (log: `NO-crouch` in check 1).
- If the walk looks wrong, try the kill switches one at a time and note which one helps:
  `steer 30` (no gait bytes), `steer 29` (trackers left alone), `steer 27` (no turn block),
  `steer 23` (no manual destination). `steer 31` is everything on.
- Then `disconnect`: log `[steer] turn block off: N of N XAction_TurnTo restored`, and the
  local enemies fight on their own again.

## Check 3. Melee enemies hurt the client (4 min)
The game joins `fakepeer host WAVE --target-client 2` (the two melee enemies are handed to
this PC), `copymode 0`, `god off`. Stand still near the arena start.
- Log: `[combat] we were hit: health ... by our copy of host enemy #1 DLCA_Arc_Melee... (given to us: fights us) [melee]`.
- Overlay: "Hits on you: N (N from enemies fighting you, N melee)". The red "from held copies"
  part must not appear.
- Repeat with `copymode 2`: the same, and no `... (the host's: held here, should NOT hurt us)`
  line during the first seconds of the wave (the 2.5 s before a new copy is suspended).
- If the player dies here: the log answers an open question with
  `dead: our pawn was destroyed N s after we died` or, after the respawn,
  `we are alive again after N s (the same pawn / a new pawn ...)`.

## Check 4. The game as host, with a handed-over enemy (4 min)
The game hosts (`host`), `fakepeer join 127.0.0.1 --at <x,y,z>` with a point between the
player and the enemies (as in the 0.8.0 run), `copymode 2`, `god`.
- Log: `[combat] host: enemy #N follows the client's copy (held, copy mode 2)` and
  `[steer] XHuman_N: steered (...)`. fakepeer prints `owner  #N is ours now (client-driven)`.
- Log, as host: `[combat] the game's wave counter: wave 1 of 15, active, 5 enemies left (the mod
  counts wave 1, 5 alive)`: the game's count next to the mod's own. Note any difference.
- Kill two enemies with different weapons (one headshot, one explosive or Devil's Kiss if at
  hand), then `combat`: "deaths seen: N dead pawn, N gone after a kill, N gone". "gone" above 0
  outside a restart answers the gibbed-enemies question: note the `enemy #N died (...)` lines.

## Check 5. What the host sees of a handed-over enemy (2 min, a judgement)
Same session as check 4.
- **Eyes:** on the host's screen, the enemy that fights the other player walks to where the
  test peer says it is, with moving legs, and does not shoot the host. Is that acceptable to
  look at, or does it need its aim and fire shown too? (The answer decides whether cosmetic
  aiming for handed-over enemies is worth doing before the campaign work.)
- **Eyes:** do the host's OWN enemies still turn and move normally while one enemy is handed
  over? (The turn block applies to all enemies. If they look stiff, `steer 27`.)

## Optional. Restart button in another arena
Needs a second arena unlocked ($250). Enter it, start wave 1, dev command `restart`.
- Log: `[kismet] restart step: DLCA_BW_Armory_Game...XSeqAct_DisplayModalDialog_0 -> ...XSeqAct_PlayerAbilityFilter_3 input 0`
  (or `DLCA_EMP_GameB`, `DLCA_TWN_Geo_Rooftops`) and the room restarts from wave 1. No
  `"Restart room" steps are loaded` warning.

## What to write down
For each check: pass / fail, the `NO-<part>` list from check 1, the real wave-counter numbers,
and one sentence on how the walking copies look. The package for the two-PC run is
`InfiniteTogether-0.9.2.zip` (scripts/package.ps1).
