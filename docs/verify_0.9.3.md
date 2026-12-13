# 0.9.3 in-game checks: one PC against the test peer (about 30 minutes)

> **With 0.10.0 installed** (it contains all of 0.9.3 and has not run in the game either): run
> this list first, then docs/verify_0.10.0.md. `ctest` shows 10 tests, the overlay title says
> 0.10.0, fakepeer must be built from the same commit (protocol 8), and step 25 (packaging)
> moves to the end of the 0.10.0 list. New corner lines about the lobby and the waves may show.

0.9.3 was written in the cloud after the first two-PC run (2026-12-12, PLAN.md "First two-PC
run"). Checked there: unit tests (new: `gate`), the syntax check of every DLL file, fakepeer
and 13 two-fakepeer scenarios (new: `player`, `wavewait`). **Nothing below has run in the game
yet.** Most of each check is read from the log; the lines marked **Eyes** need a screenshot.

What 0.9.3 changes:
- The other player's stand-in is kept (hidden) from the hub on, and shown in the arena too.
- The wave gate: what the other player did to an enemy is applied here only while this game's
  own wave runs, unpaused. The host gives enemies to the client only while both waves run.
- A client that kills an enemy before the host's game has it: the host's enemy dies too.

## Setup
1. Build with MSVC (`cmake --build build --config Release`), `ctest --test-dir build -C Release`
   (**7** tests now), install the DLL (scripts/install.ps1). The overlay title must say 0.9.3.
2. Note what `InfiniteTogether.ini` next to the DLL holds, then set `[Dev] Commands=1`.
   **Put the file back at the end** (step 26).
3. `WAVE` below stands for
   `--enemies "DLCA_Arc_Melee.DLCA_Melee_Pawn:2,DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn:3"`.
   Every `fakepeer host` line also gets `--section 1 --bind 127.0.0.1`.
4. Start the game, Clash in the Clouds, wait in the hub.

## Check A. The stand-in is made in the hub and can be hidden (5 min)
5. Dev command `host` (or overlay > Net > Host), nobody joined yet. Log, within a few seconds:
   `Puppet: spawned the other player's puppet #1: ... animated, hidden until the other player is here`.
   - If the log says `Actor.SetHidden is not callable` instead, 0.9.3 falls back to the old way
     (the stand-in only exists in the hub). **Stop and report**: the arena part cannot work.
   - **Eyes:** nothing is standing at or inside the player.
6. `fakepeer join 127.0.0.1 --tour`. Log: `other player's puppet shown (floating section 0)`.
   **Eyes:** the man in the suit walks and runs as in 0.9.2, head on the neck.
7. Stop fakepeer. Within 4 s: `other player's puppet hidden: no link to the other player`.
   **Eyes:** he is gone. No `actor gone` line.

## Check B. The stand-in in the arena (8 min)
8. Still hosting, nobody joined: enter The O.P.S. Zeal, close the boxes, Enter on "Prepare for
   battle" (dev command `god` first, so the wave cannot end the test). The log must NOT say
   `actor gone (map change or destroyed)` and must not repeat `not loaded here`.
9. `fakepeer join 127.0.0.1 --tour --player-section same`. Log:
   `other player's puppet shown (floating section 1)` (the deck).
   - **Eyes:** a screenshot with the stand-in in view: body and head are drawn (not an
     invisible or headless figure), feet on the boards, legs moving while he walks.
   - Watch 30 s: he rides the deck up and down with the player (no floating above it, no
     sinking in), no ERR, no crash.
   - `tools/recon/track.py` on the stand-in's body actor for 20 s if the look is unclear.
10. Overlay > "Restart the arena on both PCs", Enter on the box. The stand-in is still shown
    afterwards (no `not loaded here`).
11. Stop fakepeer, leave the arena (back to the hub: a full reload). Log: `actor gone`, then a
    new `spawned the other player's puppet ... hidden` in the hub. That is expected.
12. As client: `fakepeer host WAVE --section 1 --bind 127.0.0.1 --tour --player-section same`,
    dev command `join 127.0.0.1` in the hub, enter the Zeal, Enter. Same **Eyes** check as 9,
    and the five enemy copies pair and stand on the deck as in 0.9.2.

## Check C. The host's wave gate: a kill before Enter (6 min)
This is the bug of the two-PC run: the client killed an enemy 7 s before the host pressed
Enter, and the host's wave 1 never ended.
13. Fresh arena entry while hosting (from the hub). **Stay on "Prepare for battle".**
14. `fakepeer join 127.0.0.1 --shoot 400 --every 1500 --still`. While the box is open the log
    must show:
    - `wave gate closed here (the game is paused; wave 1 of 15, active, 0 left)`
    - `enemies stay with the host: the wave does not run here yet (or the game is paused)`
    - `the client's hits wait until the wave runs here (first: hit #1 on enemy #N...)`
    - and NO `hit #... killed enemy` line. Overlay: "N hits of the other player wait until
      your wave runs".
15. After 20 s press Enter. Log, in this order: `the game's wave counter: wave 1 of 15, active,
    5 enemies left`, `wave gate open here (the wave runs; ...)`, `the wave runs here: N waiting
    client hits applied now`, `hit #1 killed enemy #N (XKilledBy called)`.
16. Let fakepeer shoot the rest. **The point of the check:** the game's counter goes 4, 3, 2,
    1, 0 and then `wave 1 of 15, not active, 0 enemies left` and `wave 2 of 15`. The HUD shows
    the wave as complete. (0.9.2 stopped at "1 enemies left".)

## Check D. The client's wave gate: the host kills before our Enter (6 min)
17. `fakepeer host WAVE --section 1 --bind 127.0.0.1 --kill-every 6`, `join 127.0.0.1` in the
    hub, enter the Zeal. **Stay on "Prepare for battle" for 20 s.** Log:
    - `client: host enemy #1 died (killer host)` (and #2, #3) as the fake host kills them,
    - `the host's kills wait until the wave runs here`,
    - and NO `host killed enemy #...: local copy killed` line. Overlay: "N enemies the host
      killed fall here once your wave runs".
18. Press Enter. Log: `wave gate open here`, then one `host killed enemy #N: local copy killed
    (XKilledBy called)` per waiting kill, and the game's counter reads 5 minus that number.
19. The fake host kills the rest. The game's counter reaches 0, the wave ends, `wave 2 of 15`.
    Note any enemy left standing that the host had killed (a count that does not reach 0).

## Check E. Enemies stay with the host until the client's wave runs (3 min)
20. Hosting, in the arena, wave running. `fakepeer join 127.0.0.1 --at <a point on the deck
    near the enemies> --wave-wait 30`. For 30 s: `enemies stay with the host: the client has
    not started its wave yet`, no `now targets the client`.
21. After 30 s: `both waves run: enemies can go to the client`, then `enemy #N now targets the
    client` and `the client's copy leads now` as before.
22. Open the pause menu (Esc) for 5 s during a hand-over: `wave gate closed here (the game is
    paused; ...)`, the enemies go back to the host at once, and return to the client a few
    seconds after the menu closes.

## Regression (2 min)
23. In any client run above: `[steer] resolved: ...` shows every part, no `not moved` line, no
    `is ... units from the host's: moved back` line (if one shows, copy it: it now carries the
    numbers), 0 ERR, no crash.
24. Dev command `combat` at the end of C and D (it logs the combat and wave status).

## Wrap-up
25. Package: `scripts/package.ps1` gives `dist\InfiniteTogether-0.9.3.zip`; record both SHA-256.
26. Restore `InfiniteTogether.ini` to what step 2 noted, with `[Combat] CopyMode=0` and
    `[Dev] Commands=0` (test runs before 0.9.3 left CopyMode=2 and Commands=1 behind on this PC,
    so the host ran "walking" copies in the two-PC run while the client ran "frozen").
27. Close the game (only the instance this run started).

## Not covered by these checks
- A pre-kill (the client starts a wave first and kills an enemy the host's game does not have
  yet): needs two real games.
- How the stand-in looks to a person over minutes of play, and two real PCs.
