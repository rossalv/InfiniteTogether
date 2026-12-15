# 0.13.0 in the game: the 1.0 fix list, possession by the joiner, turrets, the skyline spot

For Ross, on his PC, with **two copies of the game** (docs/two_copies.md). About 60 minutes;
parts can be done on different days. Everything here is written and checked in the cloud (unit
tests, fakepeer pairs under wine) but **none of it has been seen in the game yet**.

0.13.0 is protocol 11: it does **not** connect to 0.12.x. Both copies run the same DLL anyway.

What is new (and where it is in the code):
- **Fix list.** The stand-in's head hides with the body (`PrimitiveComponent.SetHidden` on the
  head's mesh too); the stand-in holds its gun up while walking (the game's machine-gun walking
  set while a gun is in the hand) and raises it to aim when the other player fires; the head is
  lit like the body and gets the Toasty head material (no pale mask); Esc closes the lobby panel
  with one press after a click in it; enemy hand-overs wait 2 s after a wave starts, after the
  other player arrives, and after a death screen; the dev command `get` prints bools as 0/1;
  Check.cmd shows one kind of slash in its paths.
- **Possession by the joiner.** An enemy the joiner possesses in the joiner's game is led by the
  joiner's game (its AI fights for the joiner there); the host's game is told (`EnemyAct`), keeps
  that enemy with the joiner and flags it friendly; its copy in the host's game follows the
  joiner's and does not shoot. When the possession ends, it goes back to the usual sharing.
- **Turrets and gun balloons** (`game/turrets.h`, `game/turrets.cpp`). Each game tells the
  other what its player did to each placed turret: its damage, destroyed, on the players' side.
  The other game takes the same damage off its copy (never below 1 health: the last shot stays
  with a player) and its copy **holds its fire** while the other game's one is destroyed or on
  the players' side. `[World] TurretRemoteKill=1` (off by default) is an experiment that asks
  the game to destroy the copy instead.
- **The exact spot on a skyline.** The rider's game sends the rail piece and the distance along
  it; the watching game puts the stand-in on its own copy of that rail instead of the smoothed
  straight-line position. If anything does not agree, it falls back to the smoothed position and
  says so in the log.

Switches in `InfiniteTogether.ini` to compare (each takes effect at the next game start):
`[Puppet] HeadLook=0` (the old head), `[Puppet] ArmedPose=0` (the old walk), `[Puppet] AimPoseMs=133`
(how long the aim pose shows per shot), `[World] TurretRemoteKill=1` (the experiment above).

Ground rules from earlier runs: bring copy 1 into the hub **before** starting copy 2; on a
"Failed to Load Game ... overwriting saved data?" box press **Esc, never Enter**, then close that
copy and start it again. Only the window that was clicked gets the keys. Copy the logs before a
game restart (each copy overwrites its log at start). End with `SecondCopy.cmd -Restore`.

## Part 0. Set-up (5 min)
1. Build branch `claude/project-thread-u56frk` (MSVC, 0 warnings expected), `ctest` (17 tests,
   all pass), then `scripts\install.ps1`. **Note:** the install line says `InfiniteTogether
   0.13.0 (developer build)`.
2. `Check.cmd`. **Note:** every path in its output uses `\` only (0.12.x mixed in `/`), and the
   Mod line names 0.13.0.
3. Start copy 1 from Steam. Lobby panel: Host. Play Clash in the Clouds (or the game's own menu)
   and wait in the hub.
4. `SecondCopy.cmd -Window 960x540@960,40 -NoWait`. In copy 2's lobby panel: Join `127.0.0.1`,
   then **Go to the host**. Both copies in the hub.

## Part A. The fix list (10 min, in the hub)
5. **Lobby Esc.** In copy 2 open the lobby panel (F8 > Net > "Open the lobby panel"), click once
   inside it (the name box), then press Esc **once**. **Note:** did one press close it?
6. **Head and body hide together.** In copy 1, F8 > Player tab: untick "Show the other player
   (while connected)", look at where the stand-in stood, then tick it again. **Note:** did the
   head vanish with the body (0.12.x left a head floating there), and do both come back?
   Log: no `SetHidden(...) on the head failed` warning.
7. **Head look.** Look closely at the stand-in's face in both copies. **Note:** is the face
   lit like the body (not a pale white mask), and does it get the body's shadow? The log line
   `Puppet: head look: lighting from the body [...]` says what was copied.
8. **Gun held up.** In copy 2, take a gun out and walk and run in a circle; copy 1 watches.
   **Note:** does the stand-in walk with the gun up in both hands (the machine-gun walk), not
   low at the hip? Log: `Puppet: gun in the hand: armed walking set`. Put the gun away (or
   switch to a vigor): `unarmed walking set again`.
9. **Aim on fire.** In copy 2, fire a few single shots, then a burst. **Note:** does the
   stand-in raise the gun for each shot, and is the muzzle flash at the muzzle now (0.12.2 had
   it near the floor)? Pistol and a long gun if Ross's save has one. If it looks wrong, try
   `[Puppet] AimPoseMs=250` or `ArmedPose=0` and say which is better.
10. **`get` bools.** Dev command file of copy 1: `get pc bGodMode`. **Note:** the log line ends in
    `0 (bit 0x... of 0x...)` or `1 (...)`, not a raw dword.

## Part B. Possession by the joiner (15 min, in The O.P.S. Zeal)
Both copies need Possession (Ross's save has it from the hub's vigor stand).
11. Copy 1 (host) takes the Zeppelin painting; copy 2 follows by itself. Both: Enter on
    "Prepare for battle", host first. (Hand-overs: the log says `[combat] hand-overs wait 2.0 s
    (...)` at the wave start, then enemies are shared as before.)
12. In **copy 2** (the joiner): pick Possession and cast it on an enemy near copy 2's player.
    **Note** in copy 2: the corner says "You possessed enemy #n"; the enemy turns on the other
    enemies (shoots them), not on you. Log (copy 2): `[combat] client: enemy #n is possessed by
    our player: we lead it now (host told)`.
13. Click **copy 1** (the host). **Note:** the corner says "The other player possessed enemy
    #n"; that enemy does not shoot the host; it moves where it moves in copy 2. Log (copy 1):
    `enemy #n was possessed by the client's player: it fights for the players there, ours follows
    it`. Dev command `combat` in copy 1: the client possessions count is 1.
14. Wait until the possession ends (the enemy turns back, or kills itself). **Note** in copy 2's
    log: `is no longer our player's ally (possession over, dead or gone): host told`, and does the
    enemy fight on normally in both copies afterwards (shared as before, dies in both)?
15. The host side, never tried before (PLAN.md K30/K31): in **copy 1** cast Possession on an
    enemy. **Note** in copy 2: the corner says "The host possessed enemy #n"; in copy 1 that
    enemy stays with the host (Combat line) and fights for the host.

## Part C. Turrets and gun balloons (10 min, needs an arena with turrets)
The Zeal's only turrets come from Elizabeth's tear (they fight for the players once the tear is
open). The gun balloons and sandbag guns are in Duke and Dimwit Theater ($250), Raven's Dome
($500) and Emporia Arcade ($1000), all locked in Ross's save. **Unlocking one spends Silver
Eagles in Ross's own save: Ross's choice.** Without one, do step 16 only.
16. In the Zeal, in copy 2: open the tear with the turret (Elizabeth offers it, hold the tear key).
    **Note:** copy 2's log `[turrets] ... fights for our player here`; copy 1's log `... fights for
    the players in the other game`; dev command `turrets` in both (`here N ... other game told N`).
17. (Only with an arena that has turrets.) Host takes that arena, both start the wave. In copy 1,
    shoot one turret or gun balloon until it breaks; then click copy 2 and look at the same one.
    **Note:** did its health bar drop with each of copy 1's hits (log copy 2: health writes in
    `turrets`), does it stay at a sliver instead of dying, and does it stop shooting at copy 2's
    player once copy 1's is destroyed (`... holds its fire (destroyed in the other game)`)?
    Then destroy it in copy 2 too: it dies normally (loot, counters).
18. (Optional, same arena) set `[World] TurretRemoteKill=1` in **copy 2's** ini (`InfiniteTogether.2.ini`
    if it exists, else the shared one), restart copy 2, repeat 17. **Note:** does copy 2's turret
    blow up by itself when copy 1's does, and does anything break (counters, a stuck wave)?
    Set it back to 0.

## Part D. Skylines (10 min, in the Zeal; never tried in the game before)
19. In copy 2, jump onto a skyline and ride it all the way round; jump off once mid-ride.
    **Note** (copy 2's log): `Player: physics 16 (PHYS_XTBar) ...`, `Player: on skyline piece
    <path>`, and on the jump-off `PHYS_XTBarToGround` or `PHYS_Falling` (this drop was never seen).
20. Click copy 1 while copy 2 rides (or watch copy 1's half of the screen). **Note:** does the
    stand-in hang under the rail and follow its curve (not cut corners or float beside it)? F8 >
    Player tab in copy 1: `Skyline: exact on <piece> | frames exact N, smoothed M`. Log copy 1:
    `Puppet: skyline: following rail piece ... exactly (... units from the sender's point)` or the
    warning `does not agree with the sender's point` (then it follows the smoothed position; send
    the log, the numbers say why).
21. Freight hook: hang from one in copy 2. **Note:** copy 1 shows the hang pose at the hook.

## Part E. Never tried in the game yet (5 min, do what fits)
22. **Catching Elizabeth's throw.** In the Zeal, when Elizabeth calls out an item, press the catch
    key (F) in that copy. **Note:** the other copy's corner says "Elizabeth threw the other
    player <item> (+N)"; dev command `liz` counts it as caught.
23. **The other arenas.** Only if Ross unlocks one (his Silver Eagles): the host picks it, the
    joiner follows, the wave pairs (Combat line), the armory ready-up works there too.

## Wrap-up
24. Both copies: Esc > Exit to Desktop. `SecondCopy.cmd -Restore`.
25. Copy both logs (`InfiniteTogether.log`, `InfiniteTogether.2.log`) to `dist\test-0.13.0\`.
26. Put `InfiniteTogether.ini` back as it was (no `[Dev] Commands=1`, no test switches left on).
27. Saves: look at the save folder at the start of the next test too (Steam Cloud has brought
    test saves back before, see the 0.12.1 notes).
