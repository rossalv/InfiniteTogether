# 0.14.0 in the game: the other player's skyline clips

For Ross, on his PC. About 25 minutes. **Cloud only, nothing here has been seen in the game.**
Written and checked on the Linux server only (clang-cl cross-build, unit tests under Wine,
fakepeer under Wine). The MSVC build on the PC is still the reference: build it once first.

0.14.0 is still protocol 11. It connects to 0.13.0, and it changes nothing on the wire. Only the
game that **watches** a rider needs 0.14.0 to see the new clips.

**0.14.1 (2026-12-19, review against the game files, still protocol 11, still cloud only):** this
file applies to 0.14.1 as written. Two fixes: (1) a jump off a rail or hook without the drop value
17 now shows the dismount and the plain fall, not the arms-up rail-to-rail fall (step 12);
(2) the other player shooting and then jumping or falling no longer loses the stand-in's fall
clip for good (step 11b). The install line says `InfiniteTogether 0.14.1 (developer build)`.

docs/test_0.13.0.md has not been run yet either. Run its Parts 0 to E with this build first:
everything in it still applies, and its Part D (skylines) gives Part F below the rider it needs.

What is new (code: `game/rails.h` `RideAnim`, unit test `tests/ride_test.cpp`; `game/puppet.cpp`
`ShowRide`, `ResolvePoses`):
- **Latching on.** When the other player catches a skyline or a hook, the stand-in plays
  `TBar_LatchAndSwing_Light` once (1.07 s), or `_Hard` (2.4 s) after a fall of 1 s or more.
- **Riding.** Hanging still, or on a hook, it plays `Tbar_StoppedIdle` (the 0.13.0 hang). Riding
  faster than about 150 units/s, it holds one frame of `Tbar_Lean_Poses` (9 frames), picked from
  how fast its path turns: the middle frame when straight, an end frame in a tight curve.
  **Which end leans left is not known.**
- **Getting off.** A drop to the ground (`PHYS_XTBarToGround`), landing straight from the rail,
  dropping off a hook, or any jump off before the watched game has ever logged the drop value
  (17) plays `TBar_DismountBase` once (0.47 s), then the fall or the walk. (0.14.1: the
  2026-12-14 run read a hook drop as 16 -> 2 -> 1, with no 17.) Only once a real drop has shown
  17 does a jump from one rail to another (or to a hook) show `TBarToTBar_Fall_Controlled_Base`
  for the whole time in the air, instead of the plain fall.
- Any clip that does not play on the stand-in is dropped for that stand-in (log `the skyline clip
  ... did not play`), and a simpler one is used: lean -> hang, rail fall -> fall, no latch or
  dismount.

Switches in `InfiniteTogether.ini`, section `[Puppet]` (they take effect at the next game start):
- `RailClips=0`: no latch, no dismount, no rail-to-rail fall (the 0.13.0 clips only).
- `RideLean=-1`: lean the other way round. `RideLean=0`: no lean, the hang idle while riding.

## Part F1. Against fakepeer, one copy (10 min, in the hub)
This shows every clip without needing a real skyline. The fake player rides "a skyline" 250 units
up while it walks its circle, then drops, falls and lands, and does that again every 8 s.
1. Build (MSVC, 0 warnings expected), `ctest` (**18** tests, all pass), `scripts\install.ps1`.
   **Note:** the install line says `InfiniteTogether 0.14.1 (developer build)`.
2. Start the fake host in a console: `build\Release\fakepeer.exe host 7777 --bind 127.0.0.1 --rail 4 --rail-drop`
3. Start the game, go to the Clash in the Clouds hub, F8 > Net > Join `127.0.0.1`.
4. Look at the stand-in for three or four rounds. The log has these lines; **note** whether
   what you see matches each one:
   - `Puppet: the drop from a skyline is EPhysics 17 (PHYS_XTBarToGround)` (once, early)
   - `Puppet: skyline clip ready: ...` for all 7 clips (no `has no full-body ...` warning)
   - `Puppet: skyline clip: latch on (light)`: does it swing up onto an invisible bar?
   - `Puppet: skyline clip: riding (lean pose)`: does it hang leaning to one side?
   - `Puppet: skyline clip: dismount`: does it let go, then `fall`, then walk again?
5. **Lean direction (the open question).** The fake player circles turning **right** (seen from
   above, clockwise) at about 109 degrees a second, so the stand-in should lean **into** the
   circle, toward its middle. F8 > Player tab shows `Skyline clip: riding (lean pose), frame 9
   of 9 (turning 109 deg/s)` or close. **Note:** does it lean toward the middle of the circle,
   or outward? If outward, set `[Puppet] RideLean=-1`, restart the game and look again (it
   should then show frame 1 of 9 and lean inward).
   **Also note (0.14.1 review) the SHAPE of that pose:** a plain sideways lean, or bent forward /
   backward as well (or twisted)? The game drives its own skyline sway with a 2-D value
   (`XPFTBarSwayDirection.TBarSwayDirection`, a Vector2D), so the 9 frames may be a 3 x 3 grid
   like an aim-pose strip; then frames 1 and 9 are corners (side + forward/back) and only frames
   4 to 6 lean straight sideways. A screenshot of frame 9 and of frame 1 (`RideLean=-1`) answers it.
6. **Note:** the hang height. In 0.13.0 the hang idle sat where the fake player's position is.
   Do the latch and the dismount clips move the body up or down a lot (a jump of half a body
   or more), or float beside the rail? Screenshots help.
7. Set `[Puppet] RailClips=0`, restart, join again. **Note:** no latch and no dismount (the log
   says `RailClips=0` at the start), the 0.13.0 hang and fall instead.
8. Put the ini back (`RailClips` and `RideLean` lines removed).

## Part F2. Two copies, a real skyline (10 min, in The O.P.S. Zeal)
Set-up as in docs/test_0.13.0.md Part 0 (copy 1 hosts, copy 2 joins, both in the Zeal).
9. In copy 2, jump onto a skyline from the deck and ride a full round. Watch in copy 1.
   **Note:** latch on (light; hard if copy 2 fell far onto it), then the lean in the curves.
   Does the stand-in lean into the curves, the same way as in step 5?
10. In copy 2, ride slowly to a stop if the rail allows it (or hang from a freight hook).
    **Note:** copy 1 shows the still hang (`Skyline clip: hang (stopped idle)`).
11. In copy 2, jump from the skyline down to the deck. **Note:** copy 1 shows the dismount,
    then the fall, then the walk. Copy 2's log has `PHYS_XTBarToGround` (17) for that jump, or
    only `PHYS_Falling` (2). Say which: it decides whether the rail-to-rail fall (step 12) can
    ever show (0.14.1: the dismount shows either way).
11b. (0.14.1) In copy 2, take out a gun, shoot once and at once jump down from the deck edge
    (or off any ledge). **Note:** copy 1 shows the fall clip in the air, and copy 1's log has
    **no** `the skyline clip Falling_Controlled_Base_untitled (fall) did not play` line. Do it
    twice: the second fall must show the fall clip too.
12. If the Zeal has two skylines close together: jump from one to the other in copy 2. **Note:**
    copy 1 shows the arms-up rail-to-rail fall (`rail-to-rail fall`) in the air, then a latch.
    This needs step 11 to have shown 17 first (in the same session): if copy 2 only ever logs 2,
    copy 1 shows `dismount`, then `fall`, then the latch instead (0.14.1). Also note copy 2's
    `Player: physics ...` lines during the jump: whether it goes through 2 at all, or stays 16.
13. Copy both logs to `dist\test-0.14.0\`. Put the inis back.

## What to send back
- For each step: matches / looks wrong (one line), and screenshots of anything odd.
- Step 5 and 9: the lean direction, and whether `RideLean=-1` was better.
- Step 6: how far the clips move the body from the rail, if they do.
- Step 11: the physics values copy 2 logged for the jump down.
