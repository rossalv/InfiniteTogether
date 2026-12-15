# Two copies of the game on one PC

For trying the mod alone, and for test sessions: a real game on both ends without a second PC.
What it does not replace: a second person playing at the same time (only the window with the
focus gets the keyboard and mouse) and a test across two networks.

The game allows it by itself. Its own command line switch `-AllowMultipleInstances` skips the
"There is already another instance of BioShock Infinite running" box. Nothing in the game
folder is changed and Steam is not involved. Background and what was checked: PLAN.md, "Two
copies of the game on one PC".

## By hand
The order matters, because of how the game handles its one Clash in the Clouds save (see
"The save trap" below).

1. Install the mod (0.11.2 or newer) and start the game from Steam as usual.
2. In its lobby panel click **Host**. Then start Clash in the Clouds and **wait until you stand
   in the hub**.
3. Only now double-click `SecondCopy.cmd` (in the unzipped package, or `scripts\` in the
   repository). A second game window opens. Its lobby panel says "(copy 2 on this PC)".
4. In the second copy click **Join** with the address `127.0.0.1`, then start Clash in the
   Clouds there too. The two players stand on the same spot at first: walk a few steps.

0.12.0: with the second copy started after the first one entered the hub, its lobby panel
offers **Go to the host** instead of step 4's menu clicks. **Play** from the lobby (both copies
at the main menu, both Ready, the host presses Play) starts Clash in the Clouds in both copies at
the same moment, before either has written a new save; whether the second copy then loads
cleanly is checked in docs/verify_0.12.0.md (if it says "Failed to Load Game": Esc, restart it,
Go to the host).

To see both at once, start the copies in windows, side by side:

    SecondCopy.cmd -Window 960x540@0,40
    SecondCopy.cmd -Window 960x540@960,40

The game saves a window size given this way into your display settings. The script keeps a
copy of those settings first and puts them back when the last copy of the game has closed, so
leave its window open. If it was closed early: `SecondCopy.cmd -Restore` (with the game closed).

## The save trap
Every copy reads and writes the same save files. Each time a copy enters Clash in the Clouds,
the game writes a new save file and deletes the old one. A copy that was started before that
still looks for the old file and shows the game's own box:

    Failed to Load Game: The save file appears to be damaged and cannot be loaded.
    Start new game overwriting saved data?   [Enter] OK   [Esc] Cancel

**Press Esc, never Enter** (Enter starts a new game over your save). Close that copy and start
it again: it then finds the new file. This is why the first copy goes into the hub before the
second one is started. Expect the same box when a copy has to load its checkpoint again
(Restart Checkpoint) after the other copy entered the hub.

As a safety net `SecondCopy.cmd` keeps a copy of your saves before every start, the newest 5,
in `%LOCALAPPDATA%\InfiniteTogether\saves\<date_time>\<Steam id>\8870`. To go back to one:
close the game, and copy that `8870` folder over `Steam\userdata\<Steam id>\8870`.

## What to know
- **Saves and settings are shared**, and Steam Cloud syncs them: see the save trap above.
- **Focus.** The game normally pauses when its window is in the background. While another copy
  runs on the same PC the mod switches that off (and back on afterwards), so the copy you are
  not looking at keeps running (seen in the hub, 2026-12-14). `[Dev] KeepRunning=0` in
  `InfiniteTogether.ini` turns this off.
- **Files.** Copy 1 writes `InfiniteTogether.log`. Copy 2 writes `InfiniteTogether.2.log`. All
  copies share `InfiniteTogether.ini`, unless `InfiniteTogether.2.ini` exists when copy 2
  starts: then copy 2 uses only that one (handy for a second player name).
- The second copy's 2K badge in the main menu says "ACCOUNT OFFLINE". The mod does not use it.
- Up to four copies get files of their own.

## For test sessions (developer commands)
With `[Dev] Commands=1`, each copy reads its own command file, so a test can talk to each one:

| Copy | Commands | Log |
|---|---|---|
| 1 | `InfiniteTogether.cmd` | `InfiniteTogether.log` |
| 2 | `InfiniteTogether.2.cmd` | `InfiniteTogether.2.log` |

Typical start of a two-copy test (PowerShell, from the repository):

    scripts\second_copy.ps1 -Window 960x540@0,40 -NoWait     # copy 1, prints its process id
    # "host" into InfiniteTogether.cmd; bring copy 1 into the hub (the save trap!)
    scripts\second_copy.ps1 -Window 960x540@960,40 -NoWait   # copy 2, only now
    # "join 127.0.0.1" into InfiniteTogether.2.cmd; bring copy 2 into the hub
    # ... the test ...
    # stop both copies by their process ids, then:
    scripts\second_copy.ps1 -Restore

`focus` (developer command) prints whether another copy is seen and what the mod did to the
pause on loss of focus. Keys and clicks still go only to the window in front: check which game
window has the focus before sending any.
