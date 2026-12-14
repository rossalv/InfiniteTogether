# Test night for 0.11.0: one script for everything not yet seen in the game

This is the single script for the next session on Ross's PC. It covers, in this order:
the leftovers from earlier test runs, the build, **docs/verify_0.9.3.md**, **docs/verify_0.10.0.md**
and the new 0.11.0 checks below (H to N). One PC, against the test peer (fakepeer); the second
two-PC run comes after it (docs/two_pc_test.md).

What is new in 0.11.0 (written in one overnight cloud run, 2026-12-14, on top of 0.10.0):

| Part | What it does | Check |
|---|---|---|
| Rejoin | a dropped link comes back as the same player, the session goes on | H |
| Installer | Install.cmd / Uninstall.cmd / Check.cmd from the zip, -KeepSettings | I |
| All four arenas | names, locked-arena message, table spots for BW/EMP/TWN, pairing by spawner | J |
| Allies | possessed enemies and tear allies stay with the host | K |
| Elizabeth | each game's throws are read and told to the other player | L |
| Skylines | the stand-in hangs from a skyline or falls; riders are not handed over | M |
| (recon) | can the mod start a wave by itself (for starting waves together later) | O |

Checked in the cloud: 14 unit tests (new: `foe`, `liz`, `rails`; `installer` has 64 checks under
PowerShell for Linux), the syntax check of every DLL file, fakepeer, and the two-fakepeer
scenarios (new: `resume`, `resumekill`, `hostdrop`, `repeat`, `leave`, `full`, `allies`, `liz`,
`skyline`). **Nothing of 0.9.3, 0.10.0 or 0.11.0 has run in the game.** The game-side reads come
from the game's script packages (docs/recon/classes_0.11.0.md, a static read on this PC), so
expect some steps to fail the first time. Each step says what to copy when it does.

Protocol 9: 0.11.0 does not connect to 0.10.0 or older. Use the fakepeer built from this commit.

**Time:** about 3 hours in all (Part 1 ~30 min, Part 2 ~50 min, Part 3 ~75 min). If the night is
short, do Part 0, then 0.9.3 B to E, 0.10.0 A and E, then H, J, M, L here, in that order.

**The log is overwritten at every game start:** copy `InfiniteTogether.log` (next to the DLL)
before each restart of the game, named after the part (`log-part1.txt`, ...).

## Part 0. Setup (15 min)
1. **Leftovers from earlier runs.** Open `<game>\Binaries\Win32\InfiniteTogether.ini` and write
   down what it holds. Earlier sessions left `[Combat] CopyMode=2`, `[Dev] Commands=1` and
   `JoinHost=localhost` in it. For tonight set `[Dev] Commands=1` and **`[Combat] CopyMode=0`**
   (CopyMode=2 made the copies "walk" on their own in the 2026-12-12 two-PC run). The file is
   put back in step 50.
   Also delete `<game>\DLC\DLCA\CookedPCConsole_FR\grep.exe.stackdump` (1,733 bytes, 2026-12-13
   23:42): a crash note a research tool left there during the static recon. It is not a game
   file and nothing reads it; deleting it puts the game folder back as it was. Say so in the report.
2. In the repo checkout on the PC (on 2026-12-14 it was on `claude/project-thread-1qgjru`, with
   0.9.3 installed; the recon worktree `dist\wt-recon` can be left alone): `git fetch origin
   claude/project-thread-s5aqak` and check out that branch (head = the commit this file came in,
   or newer).
3. Build: `cmake -S . -B build -G "Visual Studio 17 2022" -A Win32`, then
   `cmake --build build --config Release`. **0 warnings** in our files (FetchContent ones are fine).
4. `ctest --test-dir build -C Release`: **14 tests**, all pass.
5. Install the DLL: game closed, `scripts\Install.cmd` from the repo (it takes
   `build\Release\dinput8.dll`). Check I below repeats this the way a friend would, from the zip.
6. Start the game. The corner note and the overlay title (hold F8) say **0.11.0**. The log has
   `Net: a dropped link is tried again for 60 s`.
7. Short names used below:
   - `WAVE` = `"DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn:3,DLCA_Arc_Melee.DLCA_Melee_Pawn:2"`
   - `MG` = `PreCoalescedItemAssets.MachineGunFounder`, `KISS` = `PreCoalescedItemAssets.Plasmid_DevilsKiss`
   - `fakepeer` = `build\Release\fakepeer.exe`; every `fakepeer host` line also gets `--bind 127.0.0.1`.
   - "dev command X" = a line `X` in the dev command file (`[Dev] Commands=1`).
   - Entering the Zeal without walking: project memory citc_testing.md (teleport + Use).

## Part 1. docs/verify_0.9.3.md, checks A to E (30 min)
8. Run docs/verify_0.9.3.md with this build, skipping its Setup (done above) and its Wrap-up
   (done in Part 4). Its log lines are unchanged in 0.11.0, with two differences:
   - when a host enemy is paired with our copy, the line ends in how: `(same spawner)`,
     `(same order)`, `(same order, other spawner)` or `(other order)`. Against fakepeer the host's
     spawners are fake (`DCLA_FAKE_Wave1|...`), so expect **`same order, other spawner`** there.
   - the combat resolve is followed by a second line `[combat] spawner: SpawnInfo.NameOfSpawner
     ..., riding: Physics ok (20 names), ...`. **Copy it** (Check J uses it).
9. Copy the log as `log-part1.txt`.

## Part 2. docs/verify_0.10.0.md, checks A to G (50 min)
10. Run docs/verify_0.10.0.md with this build, again without its Setup and Wrap-up. Differences:
    - Check E step 23 also logs `[lobby] paintings: N known from earlier sessions, 3 from the
      arena table` at the start (BW, EMP, TWN are guessed until used; ZEP too if the ini has no
      `Painting_ZEP` line). The overlay's places read like "in The O.P.S. Zeal (ZEP), wave 2 of 15".
    - Its recon steps 9 and 28 (menu-to-hub, starting waves) still matter: **copy those traces**.
11. Copy the log as `log-part2.txt`.

## Part 3. The 0.11.0 checks

### Check H. Rejoin after a dropped link (10 min)
12. Game as **joiner**, hub: `fakepeer host --seconds 300 --place hub`, dev command
    `join 127.0.0.1`. Connected.
13. Dev command `droplink` (the link dies without a goodbye, as a dead Wi-Fi would). Log:
    `Connecting: link lost: connecting again to 127.0.0.1:7777...`, then within about 5 s
    `Connected: connected again to 127.0.0.1:7777 (the session continues)`. fakepeer prints
    the other player's link dropped, then that it is back. **Eyes:** the stand-in comes back,
    no double stand-in.
14. Dev command `autoreconnect 0`, then `droplink` again. **Eyes:** the corner badge says
    "Link lost. Press F8 and Rejoin (Net tab) to go on where you were". F8 > Net tab: a yellow
    "Link lost N s ago: Rejoin goes back to 127.0.0.1:7777 as the same player" and a **Rejoin**
    button. Also open the lobby panel (Net tab > "Open the lobby panel"): it has Rejoin too.
    Press Rejoin: `connected again ... (the session continues)`. Dev command `link`: the line
    says `(continues the one before)`. `autoreconnect 60` puts the default back.
15. In the arena, as **joiner**: `fakepeer host WAVE --section 1 --place arena:ZEP --kill-every 8
    --seconds 300`, join in the hub, enter the Zeal, Enter on "Prepare for battle". With the copies
    fighting: `droplink`. The copies stay (no "forgetting N enemies" line); `link` says
    `combat client (waiting for the link)`. After the rejoin: the notice "the link to the host is
    back: the fight goes on (N copies kept, M of our hits sent again)", `link` says `resumes 1`,
    and the copies the host killed while we were away die here too (`died while away N`).
    **Eyes:** no copy left standing that the host has killed.
16. As **host**: `host`, `fakepeer join 127.0.0.1 --shoot 300 --every 1500 --drop-after 20 --away 8
    --seconds 90` in the arena with a wave running. Log: `Hosting: the other player's link
    dropped; waiting for them on UDP port 7777` and the notice "the link to the other player
    dropped: their place in the fight is kept for N s", then `Connected: connected again to ...`.
    Our enemies were kept (no "forgetting" line), and hits sent during the gap arrive once:
    fakepeer's status lines have `hits resent N`; the log has `came again ... taken once` only
    for a hit that arrived twice.
17. If anything here fails: copy from the `droplink` line to the end, plus the `link` lines.

### Check I. Install, Check and Uninstall from the zip, as a friend would (10 min, game closed)
18. Copy the log (`log-part3a.txt`), close the game.
19. `powershell -ExecutionPolicy Bypass -File scripts\package.ps1`: `dist\InfiniteTogether-0.11.0.zip`
    and two SHA-256 lines. **Copy both.**
20. Unzip the zip to a new folder on the Desktop. Double-click `Check.cmd`. It prints
    "--- InfiniteTogether on this PC ---" with `Game build : OK`, `Mod : installed, 0.11.0 ...`
    (from step 5) and its DLL SHA-256, the ini's settings (yellow lines for `[Dev] Commands=1`),
    firewall, Tailscale, and the last log's error count.
    It changes nothing (compare the folder's file dates before and after). **Copy its output.**
21. In a `cmd` window in that folder: `Uninstall.cmd -KeepSettings`. Then: `dinput8.dll` and
    `InfiniteTogether.install.json` are gone from `<game>\Binaries\Win32`, the ini is still there
    ("InfiniteTogether.ini was kept, as asked"). No other file in the folder changed.
22. Double-click `Install.cmd`: it finds the game, installs 0.11.0, keeps the ini, and ends with the
    same report as Check.cmd. Start the game: the title says 0.11.0.
23. If any of it fails: copy the window's text whole. Do **not** run a plain `Uninstall.cmd`
    (without -KeepSettings) tonight: the ini holds the learned paintings.

### Check J. The four arenas (15 min)
24. In the hub, log: `[lobby] paintings: N known from earlier sessions, M from the arena table`.
    The overlay line "Arena paintings this PC knows: ..." lists BW, EMP and TWN with
    "(spot guessed)" until they are used once.
25. **Which arenas are open in this save?** For each of BW (Duke and Dimwit Theater, $250),
    TWN (Raven's Dome, $500) and EMP (Emporia Arcade, $1000): look at its painting in the hub.
    Note open or locked. **Do not buy an arena unless Ross says so** (it changes his save).
26. Locked-arena message, as **joiner**: `fakepeer host --place hub --place-then 15:arena:EMP
    --seconds 120` (no `--going`: our table's guess for EMP is used), dev command `join 127.0.0.1`,
    hands off. If EMP is locked here, after 15 s:
    - log `[lobby] the host went to arena EMP; it is locked in our game (its GO TO button is disabled)`
    - **Eyes:** the badge says "The host went to Emporia Arcade (EMP). It is still locked in your
      game: unlock it at its painting in the hub ($1000), then the mod takes you there".
    - nothing is pressed and our player is not moved (no `our player put where the host stood`).
    If EMP is open in this save, the step tests the guessed spot instead (step 27).
    If the log says `has no bUseDisabled: cannot tell if its arena is locked`: copy it.
27. A guessed spot, as **joiner**, for an arena that is open in this save (BW if open, else skip):
    `fakepeer host --place hub --place-then 15:arena:BW --seconds 120`, `join 127.0.0.1`, hands
    off. Log: `[lobby] following the host to arena BW through DLCA_BW_Transition...
    (the table's guessed spot, button open)`, `our player put where the host stood (...)`,
    `Use pressed`, then the load. **Eyes:** is our player in front of the BW painting's GO TO
    button, facing it, and does the load start? Note: loaded / not loaded / wrong button.
    If BW loaded: log `[lobby] we are in arena BW; levels loaded: ...` and `learned: arena BW is
    entered through ...` (the spot is now a used one; the ini gets `Painting_BW`). **Copy both.**
    Then back to the hub. Note: the packages give BW's button a yaw of 16384 where ZEP, EMP and
    TWN have -16384 (= 49152); the guess stands on the same side of the gallery wall for all four.
    If our player ends up behind the wall or facing away at BW only, that is why: say so.
28. Spawners, as **host** in the Zeal with `fakepeer join 127.0.0.1 --seconds 300`, wave 1
    running. Log:
    - `[combat] spawner: SpawnInfo.NameOfSpawner ok, ContainingLevelName ok, ...; side: Faction
      ok, ... PawnStateFlags ok; riding: Physics ok (20 names), Base ok, AITBarPathObjectUseStatus ok`
      (the line of step 8).
      Any `missing`: copy the line.
    - `[combat] enemy #N: spawner DLCA_ZEP_...|XAI...Spawner_K (SpawnInfo, rank R), faction
      Founders - Assasins / 6, enemy` for each enemy (the Zeal's waves are 'Founders - Assasins').
      **Copy the first 10.** `spawner unknown` for all of them means SpawnInfo is not filled.
    - fakepeer prints `origin #N spawner ...` with the same names.
29. As **joiner** in the Zeal (`fakepeer host WAVE --section 1 --place arena:ZEP --seconds 300`):
    no line `client: ... is our player's ally` unless an ally is really there (a possessed enemy
    or a tear's Patriot/turret in our own game).

### Check K. Allies: possessed enemies stay with the host (6 min)
30. As **host** in the Zeal, `fakepeer join 127.0.0.1 --seconds 300`, wave running. Cast
    Possession on an enemy. Log within a second:
    `[combat] enemy #N is the host's ally now (possessed?): it stays with the host`.
    fakepeer prints `friend #N is the host's ally (stays with the host)`; if fakepeer owned it, it
    gets `owner  #N back to the host`. When the possession ends (the enemy kills itself or turns
    back): `enemy #N is an enemy again`, or its death.
31. As **joiner** against `fakepeer host WAVE --section 1 --place arena:ZEP --friendly 1
    --target-client 1 --seconds 300` in the Zeal: the copy of enemy #2 (the host's "ally") is never
    given to us (no `enemy #2 now targets the client` on fakepeer's side), and it does not attack
    us. **Eyes:** note whether our copy of #2 still shoots at us (our game does not know it is
    an ally: only the host's game does; that is expected in 0.11.0, PLAN.md open question).

### Check L. Elizabeth (10 to 15 min)
32. In the hub, log once: `[liz] resolved: WorldInfo ok, ActiveElizabethController ok,
    ItemTossState ok, ItemToTossType ok, CurrentActiveCatchItemMode ok, TypeOfSpawnedItemToCatch
    ok => throws readable`. Any `missing` or `NOT readable`: copy the line.
33. Dev command `liz`: `[dev] liz: readable 1 | ours here, N units away, ...`. **Eyes:** is she
    really about N units away (Elizabeth in view, N roughly 100 to 1000)? Note "not here" if the
    line says so while she is in view.
34. The other player's throws reach us: hosting, `fakepeer join 127.0.0.1 --toss-every 20
    --seconds 120`. Every 20 s: log `[liz] the other player's Elizabeth: throw N salts, offered`,
    then `... caught (+75)` (then health +400, then ammo, every third one `lost`). **Eyes:** the
    corner badge (overlay closed) shows "Elizabeth threw the other player salts (+75)" for about
    8 s, and "The other player missed Elizabeth's ammo" for the third. Overlay > Player tab, the
    Elizabeth section shows the other player's counts.
35. Our own throws: in the Zeal (Elizabeth is in every arena), hosting with `fakepeer join
    127.0.0.1 --seconds 600`. Fight until she offers something (she waits 30 to 60 s between
    throws, and offers what you lack: get hurt or spend salts). Before catching: log
    `[liz] her toss state 0 -> 7 (type 2), our catch mode 0 -> 0 ...` and
    `[liz] our Elizabeth offers salts (throw 1)`. Press F to catch: `our catch mode ... -> 3`,
    `[liz] our player caught Elizabeth's salts (throw 1)`. fakepeer prints
    `liz    the other player's Elizabeth: throw 1 salts offered`, then `... caught (+75)`.
    - **Copy every `[liz] her toss state` line** (the order of the states is inferred from the
      packages, this is the first look at it).
    - Let one offer go (do not press F): `[liz] our Elizabeth's ... was not caught`, fakepeer `lost`.
    - Health: the amount fakepeer prints is the health gained; note the game's health bar change.
36. Dev command `liz` at the end: the counts match what happened.

### Check M. Skylines (12 min)
37. In the hub, log once: `Player: Actor.Physics ok, Pawn.bIsCrouched ok, XPawn.TBarActor ok;
    EPhysics: 0=PHYS_None 1=PHYS_Walking 2=PHYS_Falling ... 16=PHYS_XTBar 17=PHYS_XTBarToGround ...`.
    **Copy the whole EPhysics list** (the packages say 16 and 17 are the skyline ones).
38. Hub, hosting, `fakepeer join 127.0.0.1 --seconds 300`. Jump once: log `Player: physics 2
    (PHYS_Falling), base none, rides nothing, crouched 0 => move 0x04`, then back to
    `physics 1 (PHYS_Walking) ... => move 0x00`. Crouch: `crouched 1 => move 0x02`. fakepeer
    prints `move   the other player is in the air (physics 2)` and `... is on the ground`.
39. In the Zeal (it has 2 skylines and 5 freight hooks; its skylines are off in waves 8 and 12),
    still hosting: ride a skyline. Log: `Player: physics 16 (PHYS_XTBar), base ..., rides
    ZiplineSplineActorBasic (or similar), crouched 0 => move 0x01`; fakepeer `move   the other
    player rides a skyline (physics 16)`. Jump off it to the ground: `physics 17
    (PHYS_XTBarToGround) ... => move 0x04`, then walking. Hang from a freight hook: `rides
    XTBarSplineActor_Hangpoint (or Hangpoint_...) ... => move 0x08`; fakepeer `hangs from a hook`.
    - If riding shows `move 0x00`: copy the `Player: physics` lines of the ride (the names the
      game really uses there go into rails.h).
40. The stand-in's poses, in the hub as **host**: `fakepeer join 127.0.0.1 --tour --rail 3
    --seconds 120` (it stands 3 s, rides 3 s 250 units up, falls 1 s, again). Log once:
    `Puppet: skyline pose ready: Tbar_StoppedIdle_untitled of GenMale_Unarmed_Animations.GenMale_UA_SkyLine_AnimSet`
    and `Puppet: fall pose ready: Falling_Controlled_Base_untitled`, then on every change
    `Puppet: the other player is hanging (skyline or hook)` / `in the air` / `on the ground`.
    **Eyes (screenshots):** while up, the stand-in hangs by his raised arms (not walking in the
    air, not a T-pose, not twisted); while falling, the fall pose; then he walks the tour again.
    - `has no full-body ... for the body's rig ... no skyline pose`: copy it; the stand-in then
      just walks (fail soft).
    - `the hang clip did not play on the body`: copy it with the lines before it.
41. Riding enemies, as **host** (BW wave 1's shotgunners ride the DLCA_BW_SL skyline, if BW is
    open in this save; the Zeal's AI has skyline jump points too): `fakepeer join 127.0.0.1 --seconds 600`. When an enemy rides:
    log `[combat] enemy #N rides a skyline: it stays with the host while it rides`, fakepeer
    `riding #N rides a skyline at z ...`, and no `enemy #N now targets the client` for it until
    `enemy #N is off the skyline`.
42. As **joiner**: `fakepeer host WAVE --section 1 --place arena:ZEP --target-client 2 --riding 2
    --seconds 300` in the Zeal. The host says #2 and #3 ride 4 s of every 8; #3 (the host's) goes
    250 units up and comes back. **Eyes:** our copy of #3 is only placed there (no walking in the
    air, no fight with the steering). #2 is ours: it stays where our game has it and is not handed
    back while the host says it rides. fakepeer prints `riding #2 (client-driven): the client's
    copy is off the skyline` (our copy does not really ride).

### Check N. Regression and steadiness (5 min)
43. A full wave in the Zeal as host with `fakepeer join 127.0.0.1 --shoot 300 --every 1500
    --toss-every 25 --rail 6 --tour --player-section same --seconds 300`: 0 ERR, no "Fatal error!",
    the frame rate stays, the stand-in tours, hangs and falls while the copies fight.
44. Dev commands `combat`, `link` and `liz` at the end. Copy the log as `log-part3b.txt`.

### Check O. Recon: can the mod start a wave? (5 min, for "waves start once both are ready")
The packages say the armory door's chain ends in the op below, and that it can be fired through
`SequenceOp.ForceActivateInput` (docs/recon/arenas_0.11.0.md, part 2e; inferred, never tried).
45. Zeal, alone (no fakepeer needed; `god` helps), finish wave 1 and wait in the armory
    **without** using the door. Dev command `trace 10`, then:
    `call =DLCA_ZEP_Armory_Game.TheWorld.PersistentLevel.Main_Sequence.Prefabs.DLCA_InterstitialRoom_PFB_Seq.XSeqAct_ToggleReactiveActorUse_3 Engine.SequenceOp.ForceActivateInput InputIdx=1`
    **Eyes:** does the screen fade, our player land at wave 2's start, "Wave 2" show and enemies
    come? Log: the `[dev] call` result line. Copy the `[dev] trace` lines too.
46. If 45 did nothing: the same `call` on `...DLCA_InterstitialRoom_PFB_Seq.XSeqAct_ActivateRemoteEvent_51`
    with `InputIdx=0` (fires `StartNextWave` only: enemies, no teleport). Note what happened.
    Either way, restart the room afterwards (death screen or the overlay's restart) before going on.

## Part 4. Wrap-up
47. Send all the log copies and the noted results (the cloud thread turns them into fixes).
48. Update PLAN.md "0.11.0": what was seen, what failed, the EPhysics list, the toss states, the
    arena lock states of this save, and the recon of 0.10.0 steps 9 and 28.
49. Package only if the parts that failed are switched off by default: `scripts\package.ps1`
    gives `dist\InfiniteTogether-0.11.0.zip` (step 19 made one already: make it again after fixes).
50. **Put the ini back:** what step 1 noted, but with `[Combat] CopyMode=0` and `[Dev]
    Commands=0`, and without `JoinHost=localhost` or a test `[Lobby] Name`. The learned
    `[Lobby] Painting_XXX` lines may stay. Say in the report that this was done.
51. Close the game (only the instance this run started).

## Not covered tonight
- Two real games together (pairing by real spawners on both sides, the same arena paintings on two
  PCs, Elizabeth throws on both sides, the other player on a real skyline): the two-PC run,
  docs/two_pc_test.md.
- Pulling the joiner from the main menu into the hub, and starting waves together: not built;
  0.10.0's steps 9 and 28 and Check O here collect what they need.
- Possession shown on the joiner's copy (the copy does not know it is possessed), turrets and gun
  balloons (not pawns: not synced), coins from Elizabeth (CitC sets them to 0).
- Elizabeth herself is not moved in the other game: each game keeps its own Elizabeth; only her
  throws are told.
