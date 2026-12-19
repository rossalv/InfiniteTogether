# 0.14.0 in the game: the other player's skyline clips

For Ross, on his PC. About 25 minutes. **Cloud only, nothing here has been seen in the game.**
Written and checked on the Linux server only (clang-cl cross-build, unit tests under Wine,
fakepeer under Wine). The MSVC build on the PC is still the reference: build it once first.

0.14.0 is still protocol 11. It connects to 0.13.0, and it changes nothing on the wire. Only the
game that **watches** a rider needs 0.14.0 to see the new clips.

**0.14.1 (2026-12-19, review against the game files and the first F1 run, still protocol 11):**
this file applies to 0.14.1 with these changes. (1) A jump off a rail or hook without the drop
value 17 now shows the dismount and the plain fall, not the arms-up rail-to-rail fall (step 12).
(2) The other player shooting and then jumping or falling no longer loses the stand-in's fall
clip for good (step 11b). (3) **The lean is off by default** (`RideLean=0`: the hang idle while
riding): in the first F1 run (0.14.0) the end frame of the lean strip hung the body almost
horizontal. With `RideLean=1` it only uses the middle three frames (4 to 6 of 9), but those are
far over too (2026-12-19), so `RideLean` is experimental and known bad (step 5: done).
**In game 2026-12-19 (0.14.1, 2718567, MSVC 0 warnings, ctest 18/18):** F1 with the defaults
matched step 4 (latch, upright hang, dismount, fall, walk every 8 s, no `did not play`).
(4) The 3 MSVC warnings of the 0.14.0 build are fixed. The install line says
`InfiniteTogether 0.14.1 (developer build)`.

docs/test_0.13.0.md has not been run yet either. Run its Parts 0 to E with this build first:
everything in it still applies, and its Part D (skylines) gives Part F below the rider it needs.

What is new (code: `game/rails.h` `RideAnim`, unit test `tests/ride_test.cpp`; `game/puppet.cpp`
`ShowRide`, `ResolvePoses`):
- **Latching on.** When the other player catches a skyline or a hook, the stand-in plays
  `TBar_LatchAndSwing_Light` once (1.07 s), or `_Hard` (2.4 s) after a fall of 1 s or more.
- **Riding.** Hanging still, or on a hook, it plays `Tbar_StoppedIdle` (the 0.13.0 hang). With
  `RideLean=1` (0.14.1: off by default), riding faster than about 150 units/s it holds one frame
  of `Tbar_Lean_Poses` (9 frames), picked from how fast its path turns: the middle frame (5 of 9)
  when straight, 4 or 6 in a curve. (0.14.0 used all 9; frame 9 hung the body almost flat.)
  **Which end leans left is not known, nor whether the strip is a 3 x 3 grid.**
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
- `RailClips=0`: no latch, no dismount, no rail-to-rail fall. It does not touch the lean, which
  only `RideLean` switches (seen 2026-12-19: 0.14.0 with RailClips=0 still showed `riding (lean
  pose)`, because 0.14.0's default was RideLean=1; with 0.14.1's default the result is the 0.13.0
  hang and fall).
- `RideLean=0` (default since 0.14.1): no lean, the hang idle while riding. **`RideLean=1`/`-1`
  are experimental and known bad** (2026-12-19, in game: every frame of the strip tried, the
  middle ones included, tips the body 45 to 90 degrees; see step 5). Leave them off.
- `RideLeanStep` (default 1) and `RideLeanMax` (default 1), with `RideLean` on: the frames used
  are 5 of 9 plus or minus up to `RideLeanMax` steps of `RideLeanStep` frames. 1/1 = frames 4 to 6
  (the middle row, if the strip is a 3 x 3 grid stored row by row); 3/1 = frames 2, 5, 8 (the
  middle column); 1/4 = all 9 (0.14.0).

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
   - `Puppet: skyline clips: RailClips=1 (...), RideLean=0 (RideLeanStep=1, RideLeanMax=1)` (start)
   - `Puppet: skyline clip: latch on (light)`: does it swing up onto an invisible bar?
   - `Puppet: skyline clip: hang (stopped idle)` while it rides (0.14.1: no lean by default):
     does it hang upright under the invisible bar?
   - `Puppet: skyline clip: dismount`: does it let go, then `fall`, then walk again?
5. **Done 2026-12-19, result: no usable lean; skip this step.** 0.14.0: frame 9 of 9
   (`RideLean=1`) hangs the body near horizontal, frame 1 (`RideLean=-1`) nearly upright with one
   arm up, so the two ends are not mirror images. 0.14.1 `RideLean=1` (frames 4 to 6): one shot
   near horizontal again, another tilted 45 degrees or more. The strip is no set of small leans
   (most likely poses the game blends in at a low weight). The lean stays off. Kept for the
   record, the step as it was: Set `[Puppet] RideLean=1`, restart, join again. The fake
   player circles turning **right** (seen from above, clockwise) at about 109 degrees a second,
   so the stand-in should lean **into** the circle, toward its middle. F8 > Player tab shows
   `Skyline clip: riding (lean pose), frame 6 of 9 (turning 109 deg/s)` or close.
   **Note:** (a) is the body still roughly upright (a lean of some 10 to 30 degrees), or again
   far over? (b) does it lean toward the middle of the circle, or outward? (c) is the lean
   sideways, or forward/backward? Screenshots of frame 6 (and of frame 4 with `RideLean=-1`).
   - If it leans forward/backward instead of sideways: the strip is a grid stored the other way.
     Set `RideLeanStep=3` as well, restart and look again (frames 2/5/8; the overlay then says
     `frame 8 of 9`).
   - If frame 6 is still too far over: set `RideLeanMax=0` (the middle frame only, 5 of 9) and
     say whether that straight riding pose looks better than the hang idle (`RideLean=0`).
   - If it leans outward: `RideLean=-1` (frame 4 of 9).
6. **Note:** the hang height. In 0.13.0 the hang idle sat where the fake player's position is.
   Do the latch and the dismount clips move the body up or down a lot (a jump of half a body
   or more), or float beside the rail? Screenshots help.
7. Set `[Puppet] RailClips=0`, restart, join again. **Note:** no latch and no dismount (the log
   says `RailClips=0` at the start), the 0.13.0 hang and fall instead (and the hang while riding,
   with `RideLean` left at 0). (0.14.0, 2026-12-19: no latch/dismount OK.)
8. Put the ini back (`RailClips`, `RideLean`, `RideLeanStep` and `RideLeanMax` lines removed).

## Part F2. Two copies, a real skyline (10 min, in The O.P.S. Zeal)
Set-up as in docs/test_0.13.0.md Part 0 (copy 1 hosts, copy 2 joins, both in the Zeal).
9. In copy 2, jump onto a skyline from the deck and ride a full round. Watch in copy 1.
   **Note:** latch on (light; hard if copy 2 fell far onto it), then the hang idle while riding
   (the default, no lean).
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
- Step 9: whether the hang under the rail looks right for a whole ride.
- Step 6: how far the clips move the body from the rail, if they do.
- Step 11: the physics values copy 2 logged for the jump down.
