# 0.12.0 in the game: Play from the lobby, and the armory ready-up

What 0.12.0 adds (protocol 10, `game/ready.h`, `game/menu.cpp`, `game/side.cpp`):
- **Play.** In the lobby panel both players press Ready; the host presses **Play Clash in the
  Clouds**. The host's mod tells the joiner (Lobby `Start`), and each mod takes its own game
  from the main menu into Clash in the Clouds the way the keys do: on the main menu
  (`XMainMenu`) `XGFXMovie.NavigateDown`/`NavigateUp` to the DLC entry
  (`XMainMenu.ConvertEnumToIndex(EMMS_DLCMissions)`), `XSequentialMenu.AcceptOrSelect`; on the
  DLC screen (`XDLCMissionsScreen`) the same to Clash in the Clouds (`UniqueDLCIDs` = 1),
  `AcceptOrSelect`. Every step is checked in the screens' fields (`CurrentSelectedIndex` of the
  screen's `XClikDataProviderList`, `bIsOnMovieStack`, `bIsLoadedAndReady`,
  `bIsTransitioningBetweenViews`). Nothing is pressed while a game message box
  (`XModalDialog`) is up; one that comes after the last Accept stops the walk ("press Esc,
  never Enter").
- **Go to the host.** A joiner at the main menu while the host is in Clash in the Clouds gets
  that button in the panel: the same walk.
- **Armory ready-up.** Both players in the same arena: a player's use of the armory door
  (`DLCA_<X>_Armory_Game...XReactiveInterpActor_*`, archetype `DLCA_InterstitialRoom_PFB_Arc0`)
  is held and makes that player "ready" (Lobby `WaveReady` with the game's wave counter). When
  both are ready, each mod fires its own armory start step
  (`...DLCA_InterstitialRoom_PFB_Seq.XSeqAct_ToggleReactiveActorUse_3`, input 1; Check O). A
  second use of the door 1.5 s or more after the first starts the wave alone (the game's own
  door). If the other player's wave already runs, the door is not held. `[Lobby] WaveReady=0`
  switches it off.
- Dev commands: `menu` (log the screens as the walk sees them), `menuwalk`, `menucancel`,
  `ready [0]`, `play` (host: Play; joiner: Go to the host), `lobby`, `killwave` (host: every live
  enemy dies, to reach the armory quickly).

Not known before this run (each step below says which one it answers):
1. Does `CurrentSelectedIndex` follow `NavigateDown`, and is it the entry the game shows?
2. Are `bIsLoadedAndReady` / `bIsTransitioningBetweenViews` what the walk thinks on these two
   screens? Is `UniqueDLCIDs` in the list's order?
3. Does the map change soon after the DLC screen's Accept, or does the game block in the load?
4. Two copies starting Clash in the Clouds at the same moment: does the second copy load the
   save, or does it get "Failed to Load Game"?
5. Is the armory door our controller's `ButtonUseTarget`, and do the Use hooks see its use?
6. Are the two games' wave counters equal in the armory (both N, or both N+1)?

## Part 0. Set-up (Ross's PC, two copies, docs/two_copies.md)
1. Build the branch (MSVC, `/W4`, 0 warnings expected), run ctest (16 tests), install.
   Note the DLL's SHA-256.
2. Keep copies of: `InfiniteTogether.ini` and the saves (`Steam\userdata\<id>\8870`, the whole
   folder) in `dist\test-0.12.0\before\`. `second_copy.ps1` keeps one too.
3. ini for the test: `[Dev] Commands=1`; no `JoinHost`, no `[Lobby] Name`; leave the rest.
4. Start copy 1: `scripts\second_copy.ps1 -Window 960x540@0,40 -NoWait`. Pass "press any key"
   (one Alt tap with copy 1's window in front). Wait for the main menu and the lobby panel.
   **Do not enter Clash in the Clouds in copy 1 yet** (the save trap).
5. Start copy 2: `scripts\second_copy.ps1 -Window 960x540@960,40 -NoWait`. Pass its start
   screen the same way (check which window has the focus before every key).

## Part 1. The menus as the walk sees them (answers 1 and 2 in part)
6. `menu` into `InfiniteTogether.cmd` (copy 1). **Log:** the `[menu] resolved` line, "screens on
   the stack", the main menu line (ready, changing views, state, list, selected). Note whether
   it says `XMainMenu` is on the stack and ready, the state name, and the selected index (the
   game's menu shows which entry is highlighted: compare).
7. Copy 1: `call` nothing yet. Copy 2: `menu` into `InfiniteTogether.2.cmd`: the same lines.

## Part 2. Play (answers 1-4)
8. `host` into copy 1's file; `join 127.0.0.1` into copy 2's. Both logs: "Connected".
9. `ready` into both files. The panels show both players ready, and copy 1 (host) shows the
   **Play Clash in the Clouds** button enabled ("Press Play: both games start..."). Screenshot
   both panels.
10. Press Play: `play` into copy 1's file (or the button; the panel has the mouse). **Eyes:**
    both games leave the main menu, the DLC screen opens in both, both load the hub. **Log** in
    both: `[menu] walk to Clash in the Clouds started`, the moves ("main menu: down"), "on to
    the DLC screen", "DLC screen: accept", "walk done ... (n s)", then "[lobby] we are in the
    hub". Screenshot both windows in the hub.
    - If a copy shows **"Failed to Load Game"**: press **Esc** there, never Enter. Close that
      copy (by its PID), start it again (copy 1 is in the hub now, so it loads), `join
      127.0.0.1`, and use **Go to the host** (`play` into its file). Note this as the answer to 4.
    - If a walk stops: copy its `[menu]` lines. They say which screen and what was read. Then
      start Clash in the Clouds in that copy by hand (keys), as before 0.12.0.
11. Copy both logs to `dist\test-0.12.0\` (`log-play-1.txt`, `log-play-2.txt`).

## Part 3. Go to the host (if part 2 did not already)
12. Copy 2 only: Esc > Restart Checkpoint is NOT this; instead close copy 2, start it again
    (copy 1 stays in the hub), `join 127.0.0.1`. Its panel shows **Go to the host** (the host
    is in Clash in the Clouds). `play` into its file. **Eyes/Log:** the same walk, hub.

## Part 4. The armory ready-up (answers 5 and 6)
13. Both in the hub. Copy 1 (host) takes the Zeal painting (citc_testing: `god`; move to
    49790,-16721,5380, turn yaw 32768, then in a LATER write `StartUsingButtonUseTarget`,
    ~1.6 s later `StopUsingButtonUseTarget`). Copy 2 follows by itself.
14. Both at "Prepare for battle": Enter in each window (focus first). Wave 1 starts.
15. `killwave` into copy 1's file every ~3 s until the wave is over on both (both logs: the
    game's wave counter "not active"). Both players are taken to the armory.
16. Host at the armory door. Find the door: `list XReactiveInterpActor` (the one in
    `DLCA_ZEP_Armory_Game`), `get =<its path> Location`. Put the host's player ~150 units in
    front of it, facing it; `get pc ButtonUseTarget` must name the door (answers 5).
17. Host uses the door: `console StartUsingButtonUseTarget`, ~1.6 s later `console
    StopUsingButtonUseTarget` (the key binding's path; `call pc ...` goes around the
    ProcessEvent hooks, so the mod never sees that use and the door works as usual; seen
    2026-12-15). The door is the `ButtonUseTarget` only after the arena's NextBlueRibbon box has
    been accepted. **Expect:** nothing happens in the game (held). Host log:
    `[lobby] armory door of ZEP used (wave counter N, not active, 0 left): ready` and "told the
    other player: we are ready for the next wave". Host's corner: "Ready for the next wave.
    Waiting for the other player...". Copy 2's log: "the other player is ready for the next
    wave (arena ZEP, wave counter N)" and its corner: "The other player is ready for the next
    wave: use the armory door". Note N on both (answers 6).
18. Copy 2 does the same at its door (steps 16-17 in copy 2's file). **Expect:** both logs
    "both players are ready: starting the next wave here", both screens fade, both players at
    the wave start, wave 2 comes on both. Screenshot both.
19. The way out: `killwave` until wave 2 is over. Host uses its door (ready), ~3 s later uses it
    again. **Expect:** the second use is let through ("alone"), the host's wave 3 starts; copy 2
    still in the armory. Copy 2 uses its door: **expect** "pass" (the other player's wave
    runs) and the game's own door starts wave 3 there.
20. Copy both logs to `dist\test-0.12.0\` (`log-armory-1.txt`, `log-armory-2.txt`).

## Part 5. Put everything back
21. Close both copies (only the PIDs this run started). `scripts\second_copy.ps1 -Restore`
    (display settings: 1920x1080, DisplayMode=2).
22. Saves: put the folder kept in step 2 back exactly (the test's kills, money and rotated save
    files go; Ross's progress is as before). Compare by hash.
23. ini: play settings (`[Combat] CopyMode=0`, `[Dev] Commands=0`, `TapUse=0`, no `JoinHost`, no
    `[Lobby] Name`; `Painting_ZEP` kept).
24. Report: each step's result, the `[menu]` lines of every walk, the armory lines, what failed.
