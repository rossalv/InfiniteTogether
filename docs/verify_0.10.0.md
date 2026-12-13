# 0.10.0 in-game checks: one PC against the test peer (about 50 minutes)

0.10.0 was written in one overnight cloud run (2026-12-13) on top of 0.9.3: the other player's
gun, shots, reloads, swings and casts on the stand-in; shared income (Silver Eagles); the lobby
(places, following the host through a painting, the joiner's painting lock) and the mod's own
lobby panel at the main menu. Checked in the cloud: unit tests (new: `actions`, `money`,
`lobby`), the syntax check of every DLL file, fakepeer, and 20 two-fakepeer scenarios (7 new).
**Nothing below has run in the game, and 0.9.3 under it has not either.** Every game-side part
was derived from the hub's class and object lists, so expect some of these to fail the first
time. Each check says what to copy from the log when it does.

**Order: run docs/verify_0.9.3.md first** (with this build: its log lines are unchanged; ctest
shows 10 tests, the title says 0.10.0). If the stand-in is not shown in the arena, check C here
can still be done in the hub.

Protocol 8: 0.10.0 does not connect to 0.9.x. Use the fakepeer built from this commit.

## Setup
1. Build with MSVC (`cmake --build build --config Release`), `ctest --test-dir build -C Release`
   (**10** tests), install the DLL (scripts/install.ps1). The overlay title must say 0.10.0.
2. Note what `InfiniteTogether.ini` next to the DLL holds, then set `[Dev] Commands=1`.
   **Put the file back at the end** (step 34).
3. Short names used below:
   - `MG` = `PreCoalescedItemAssets.MachineGunFounder`, `KISS` = `PreCoalescedItemAssets.Plasmid_DevilsKiss`
   - every `fakepeer host` line also gets `--bind 127.0.0.1`.

## Check A. The lobby panel at the main menu (8 min)
4. Start the game and **stay on the first screen ("press any key")** for 10 s.
   **Eyes:** no lobby panel yet. Log (one line whenever something in it changes):
   `[lobby] menu level: game info ..., start screen passed 0, ... => main menu not up`.
   **Copy every `menu level` line of this check** (they show which fields were read).
5. Press a key, dismiss pop-ups with Esc. At the main menu the panel opens by itself within
   about 2 s: `... start screen passed 1 ... => main menu up`.
   - **Eyes (screenshot):** the panel "InfiniteTogether - co-op lobby" is in view, the mouse pointer
     moves over it, and the game's menu behind it does not react to clicks.
   - If the panel never opens: copy the `menu level` lines. Net tab > "Open the lobby panel"
     opens it by hand for the rest of this check.
   - If it opened over a 2K or promo pop-up: note it (Close, then Esc on the pop-up).
6. Type a name in the name box, press **Host**. The state line says Hosting and the addresses
   are listed. The log has `Net:` lines for the host start and **no line with the name in it**.
7. `fakepeer join 127.0.0.1 --place menu --name Liz --ready-after 5 --seconds 60`.
   Panel: a second row "Liz", place "main menu", Ready after 5 s. Press **Ready**: fakepeer
   prints `player the other player is called '<your name>' and is ready`. Both ready: the
   green "Both players are ready."
8. Press **Esc**: the panel closes and the game's menu takes the mouse and keys again.
   Hold F8: the full overlay opens. Net tab > "Open the lobby panel": it is back.
9. **Recon for the next step (pulling the joiner into the hub), while at the main menu:**
   a. Overlay > "Dump objects" and "Dump classes" (copy both files: they are overwritten).
   b. Dev command `trace 15`, then within 15 s choose Clash in the Clouds in the game's menu
      (through to the hub load). Copy the `[dev] trace` lines.
10. In the hub, log: `[lobby] we are in the hub; levels loaded: ...`. **Copy the levels.**
    Later, on the way back from an arena to the hub (a full reload that passes the menu level
    for about 20 s): **Eyes:** does the panel flash up during that load? It should not; if it
    does, copy the `menu level` lines of that load (it closes by itself in the hub).

## Check B. Our own player's weapons and wallet are read (5 min)
11. Hub, hosting (dev command `host`). Log once:
    `[side] resolved: weapon slots +0x.../..., LastFiredTime ..., ... wallet ...`.
    - `the player's weapons cannot be read (missing: ...)` or `CurrentCharacterDefinition is a
      ... not a native pointer`: **copy it and stop that part** (actions or money stay off).
12. Log: `[money] our wallet: N Silver Eagles (compare with the game's own counter)`.
    **Eyes:** N equals the game's own money display. If not, money must stay off: set
    `[Money] Share=0` and report both numbers.
13. Overlay > Player tab, the players section: "You hold: ..." names the gun and vigor in hand.
    Switch weapon: `[side] sent: we hold <other gun>` (needs a connected peer:
    `fakepeer join 127.0.0.1 --seconds 600` in a second window from here on).
14. In the arena (or at the hub's shooting spot): fire 10 single shots, reload, swing (melee),
    cast the vigor. fakepeer's end line `side   totals: ... shots seen N`: **N is 10** (not 0,
    not 20+), and the log has one `we reload`, one `we swing`, one `we cast`. Hold fire with
    the machine gun for 3 s: shots seen rises by roughly the gun's rate, at most ~22 a second.

## Check C. The other player's gun, flash and moves on the stand-in (8 min)
15. Hub, hosting. `fakepeer join 127.0.0.1 --tour --weapon MG --vigor KISS --fire 6
    --reload-every 5 --melee-every 7 --cast-every 9 --seconds 120`. Log, in this order:
    - `[side] the other player holds PreCoalescedItemAssets.MachineGunFounder`
    - `[side] how to show MachineGunFounder: model ..., mesh ..., held by socket '...', muzzle
      '...', flash ..., holder's clip ...` and `[side] clips a holder of ... has: ...`
    - `Puppet: the body mesh ... has N sockets (name@bone): ...` (**copy it whole**)
    - `Puppet: gun held by ... (..., bone ...), N units up (offset ...)`
    - `Puppet: first muzzle flash: ... at ...`
    - any `... is not for the stand-in's rig, not used` line: expected for most sets, copy them.
16. **Eyes (screenshots, stand-in close and in view):**
    - a gun is drawn at his right hand (not at his feet, not floating beside him, not huge),
      it moves with him, and it points roughly forward;
    - a flash at the muzzle about 6 times a second while he "fires", and it ends (no flash
      left hanging in the air, no growing pile of them: watch 30 s, and the frame rate);
    - every 7 s a swing of the arm (`melee swings are shown with clip '...'`), and he goes
      back to standing or walking after it.
    Overlay line "On the stand-in: ..." says what is shown and what is not.
17. Stop fakepeer: the gun goes with him (hidden). Join again without `--weapon`: no gun.
18. 0 ERR, no "Fatal error!". If the game faults in this check: `[Puppet] ShowActions=0`
    turns the whole part off; `[Puppet] MuzzleFlash=0` only the flashes. Say which line came last.

## Check D. Money: the other player's income reaches our wallet (6 min)
19. Hosting in the hub, wallet N. `fakepeer join 127.0.0.1 --wallet 200 --earn 50
    --earn-every 5 --seconds 40`. Log: `[money] the other player's game paid 50 ...`, 2 s later
    `[money] +50 from the other player's income (wallet N -> N+50)`.
    - **Eyes:** the game's own display. It may only change at the game's next own money
      change: pick up a coin and compare. **Note:** right at once / after the pick-up / wrong.
    - No `did not hold` line. The overlay shows "+50 from the other player's income".
20. Overlay > "separate": fakepeer prints `money  the host's setting rules: separate` and its
    income lines end in `; not shared`. Our wallet no longer rises. Back to "shared income".
21. Earn money in the arena with fakepeer joined (`--wallet 200 --seconds 300`): kill one enemy,
    pick up one coin purse. Log: `[money] our game paid X (wallet ...)` at once, and about
    1.2 s later fakepeer prints `money  the other player's wallet ... (change +X, ...)`.
    **Note the amounts per kill, per pick-up, per wave end:** they decide the matching rule.
22. **Restart must not look like income.** Earn something, then "Restart the arena on both
    PCs" (and once: die and respawn; once: back to the hub). Log: either no money line at all,
    or `our wallet went from A to B while loading, restarting or respawning: taken as it is`
    / `... is not counted as income`. fakepeer must **not** print a `change +` with the
    restored amount.

## Check E. Following the host through a painting (as the joiner, 8 min)
23. Not connected: walk into The O.P.S. Zeal by yourself once. Log:
    `[lobby] learned: arena ZEP is entered through <actor path> (used from x y z, section n)`
    and `[lobby] we are in arena ZEP; levels loaded: ...`. **Copy both.** The ini now has a
    line `[Lobby] Painting_ZEP=<path>|<section>|<x>|<y>|<z>|<pitch>|<yaw>`: its value goes into
    the next step. (If the arena's name is not ZEP or `learned` is missing, copy the
    `levels loaded` lines of hub and arena and stop this check.)
24. Back in the hub. `fakepeer host --place hub --place-then 20:arena:ZEP --going
    "<the Painting_ZEP value>" --seconds 120`, dev command `join 127.0.0.1`,
    then **hands off**. After 20 s, log in this order:
    - `[lobby] the other player is in arena ZEP`, `[lobby] learned from the host: ...`
    - `[lobby] our player put where the host stood (...): moved, turned`
    - `[lobby] Use pressed`, about 2 s later the load starts, `[lobby] Use released`
    - `[lobby] we are in arena ZEP`
    - **Eyes:** the corner badge says what is happening during it; our player ends up in the
      Zeal without a key press.
    - `MOVE FAILED`, or Use pressed but no load: copy the lines from `the other player is in
      arena` on. `[Lobby] Follow=0` turns following off.
25. The lock: in the hub, joined to `fakepeer host --place hub --seconds 120`, hold F on the
    Zeal painting yourself. Expected: nothing loads, the badge says "The host picks the arena.
    The host was asked to go to arena ZEP", fakepeer prints `lobby  the other player asks for
    arena ZEP`.
    Log before that: `[lobby] watching N of the controller's Use functions` (N of 8).
    - If the arena loads anyway, none of the watched functions carries the key press: dev
      command `trace 5` while holding F on a painting, copy the lines.
    - Check that F still works on everything else (a vending machine, a pick-up, a door).
26. As host (`host`, `fakepeer join 127.0.0.1 --place hub --follow 4 --seconds 120`): take the
    Zeal painting. Log: `[lobby] told the joiner: we are in arena ZEP through ...`; fakepeer
    prints `lobby  the host is going to arena ZEP through ...` and, 4 s later,
    `place  we are in arena ZEP now (followed the host)`.

## Check F. Wave prompts (4 min)
The corner badge (overlay closed) says who has to start a wave. "Runs" means what the wave gate
means: the game's counter says active with enemies left.
27. As client: `fakepeer host --enemies "DLCA_Arc_Melee.DLCA_Melee_Pawn:2,DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn:3"
    --section 1 --place arena:ZEP --seconds 300`, `join 127.0.0.1` in the hub, enter the Zeal
    and **stay on "Prepare for battle"**. After about 2 s the badge says "The other player's
    wave 1 is running (5 left) and yours is not: start it (Enter on the box, or F at the armory
    door)". Press Enter: the line goes away within 2 s.
28. As host with our wave running: `fakepeer join 127.0.0.1 --place arena:ZEP --wave-wait 60
    --seconds 120`. Badge: "Your wave 1 is running. The other player's is not: they have to
    start it", gone after 60 s.
    **Recon for starting waves together:** dev command `trace 5` while pressing Enter on
    "Prepare for battle", and again while pressing F at the armory door. Copy the lines.

## Check G. Everything together in the arena (5 min)
29. As client in the Zeal: `fakepeer host --enemies "DLCA_Arc_Melee.DLCA_Melee_Pawn:2,DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn:3"
    --section 1 --tour --player-section same --place arena:ZEP --weapon MG --fire 6
    --reload-every 5 --wallet 500 --earn 25 --earn-every 6`, `join 127.0.0.1` in the hub first.
    **Eyes:** the stand-in on the deck holds the gun and flashes while the copies fight as in
    0.9.3. 2 minutes: 0 ERR, the frame rate stays, the wallet rises by 25 every 6 s.
30. Regression: `[steer] resolved: ...` shows every part; the combat lines of
    docs/verify_0.9.3.md are unchanged; dev command `combat` at the end.

## Wrap-up
31. Send the log (copy it before the next game start: it is overwritten).
32. Update PLAN.md "0.10.0": what was seen, what failed, the recon of steps 9 and 28.
33. Package only if A to G hold or the failing part is switched off by default:
    `scripts/package.ps1` gives `dist\InfiniteTogether-0.10.0.zip`; record both SHA-256.
34. Restore `InfiniteTogether.ini` to what step 2 noted, with `[Combat] CopyMode=0` and
    `[Dev] Commands=0`, and without a leftover `JoinHost=localhost` or test `[Lobby] Name`.
    The `[Lobby] Painting_ZEP` line learned in step 23 may stay.
35. Close the game (only the instance this run started).

## Not covered by these checks
- Two real games paying the same kill or wave (the matching rule), and the same painting path
  on two PCs: needs the two-PC run (docs/two_pc_test.md).
- Pulling the joiner from the main menu into the hub, and starting waves for the player: not
  built. Steps 9 and 28 collect what is needed for them.
- The other arenas (BW, EMP, TWN): their paintings are learned the first time the host takes them.
