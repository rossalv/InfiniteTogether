# Two-PC test (Phase 4 puppet retest + Phase 5/6 co-op wave): about 15 minutes

Two players: the **Host** (the PC that hosts) and the **Client** (the PC that joins). Both run
the same package, `InfiniteTogether-0.9.3.zip` (the overlay title shows the version; 0.8.1 and
older do not connect to 0.9.x).

The first run of this sheet was on 2026-12-12 with 0.9.2 (PLAN.md, "First two-PC run"). It
found three things, and 0.9.3 is the answer to them:
- the other player was only drawn in the hub: 0.9.3 draws them in the arena too (step 12b);
- a wave got stuck when one player pressed Enter on "Prepare for battle" before the other:
  0.9.3 holds kills back until both waves run (steps 12 and 18 can now be done apart);
- the other player only stands, walks and runs (no gun, no shooting or jumping moves): still
  so in 0.9.3, see "Known limits".

Read a step out loud, both do it, then go on. Write down anything marked **Note:**.

## Part 1. Setup (3 min)
1. Both: close the game, run `Install.cmd` from the new zip, start the game from Steam.
2. Both: main menu > Downloadable Content > Clash in the Clouds. Wait in the hub.
3. Both: click into the game, hold **F8** for half a second, open the **Net** tab.
4. Host: press **Host**. Read out the address (LAN: white 192.168…, internet: green 100.…).
5. Client: type the address, press **Join**. Both: the Net tab says **Connected** with a ping.
   **Note:** the ping.
   Connect here, **in the hub, before any arena**: the other player's body is part of the hub
   and each game keeps it from there on. A player who connects (or reconnects) inside an arena
   stays invisible until both have been back to the hub once.
6. Both: close the overlay (F8).

## Part 2. Seeing each other, Phase 4 (3 min)
7. Both: look around the hub. Each should see the other player as a man in a suit.
   **Note:** yes/no on each PC.
8. Host: walk in a circle around the vigor stand, then run (Shift), then stop.
   Client watches: legs walk / run / stand, the body faces where it moves, no teleporting.
   **Note:** smooth / jerky / sliding.
9. Swap: the Client walks and runs, the Host watches. **Note:** same.

## Part 3. Co-op wave, Phase 5/6 (8 min)
10. Both: if the first painting shows no prompt yet, pick up the shield upgrade on the desk
    and the free vigor at the stand ("Pick up Possession") in the hub.
11. Both: at the red Zeppelin painting (next to the CLOSED gate) press **F**: "Go to the OPS Zeal".
    Both arenas load. Click away the tutorial boxes with Enter.
12. Both: press **Enter** on "Prepare for battle". Since 0.9.3 this need not be at the same
    moment: a player still at the box gets no enemies, and what the other player kills
    meanwhile is counted when the box is closed. **Note:** who pressed first, and by how long.
12b. Both: look for the other player on the deck. **Note:** yes/no on each PC; feet on the
    boards or floating/sunk; does the head sit on the body; does he ride up and down with the
    deck like you do?
13. Client: open the overlay (F8) for a second. The **Combat (client)** line should show
    "host enemies 5 alive, 5 paired" within a few seconds (fewer paired is fine while the
    Client's own enemies are still spawning). Close the overlay. **Note:** the numbers.
14. Client: enemies near the Host stand still (frozen) and slide to where the Host's enemies
    are; they do not shoot the Client. Enemies clearly nearer to the Client than to the Host
    (or that the Client shot recently) are handed to the Client: they come alive on the
    Client's screen, walk, aim and SHOOT the Client (melee ones should hit too).
    Host: an enemy handed to the Client freezes on the Host's screen and follows where it is
    on the Client's screen; it does not shoot the Host. The Host's overlay line says
    "the client's copy leads now". (This step keeps the default "frozen (slide)" setting.) With 4+ enemies, neither player should get them all.
    **Note:** does the Client take damage (guns and melee)? The Client's overlay line
    "Hits on you: N (N from enemies fighting you, N melee)" counts them; a red "from held
    copies" part there is a bug. On each screen, do the other PC's
    enemies move smoothly, glide, or jump? Does an enemy ever stand around doing nothing?
    Tip: the Client can stand apart from the Host (other side of the deck) so some enemies
    go to the Client.
15. Host: fight normally. Client: watch an enemy the Host kills: it should die on the
    Client's screen within about a second. **Note:** delay.
16. Client: shoot enemies too. Each hit should also cost the enemy health on the Host's
    screen; an enemy the Client kills should die on the Host's screen.
    **Note:** did the Client's kills count on the Host (score, wave counter)?
17. Clear the wave together. **Note:** does "Wave 1 over" appear on BOTH PCs? Both: the
    overlay line "Game's wave here: ... | other PC: ..." shows each game's own wave counter.
    **Note:** are the two the same (wave number and enemies left) during the fight and after it?
18. If there is time: both walk to the armory door, the Host presses **F** ("Start next
    wave"), then the Client. Repeat 13–17 for wave 2. **Note:** does wave 2 end on both PCs?
    (Host first is the safer order. If the Client starts a wave first and kills an enemy
    before the Host has started, 0.9.3 kills that enemy on the Host's side when the Host's
    wave begins: the Host sees one enemy drop at once. **Note** it if you see that.)

## Part 4. Wrap-up (1 min)
19. Both: Esc > Exit to Desktop.
20. Both: send `<game>\Binaries\Win32\InfiniteTogether.log` (one file per PC).

## Extra checks (if there is time)
All of these are in the overlay (F8), Net tab, under the Combat line. Seen working on one PC
against a test program (not yet between two real PCs): the death lines, the restart button,
and a restart from the death screen being noticed.
- **Deaths.** One player dies on purpose: the other player's overlay shows a yellow line
  "the ... player died", then "... is back" after the respawn. **Note:** did it?
- **Restart button.** Mid-wave, the Host presses **Restart the arena on both PCs**. Both games
  should restart the room from wave 1 by themselves, in about 3 seconds, the same as the
  death screen's "Restart room from wave 1". The Client's yellow line says "the host
  restarted the arena for both: restarting here too". Both press Enter on "Prepare for
  battle" (3-2-1). **Note:** did both PCs restart? After the restart, does the Client's
  Combat line show the Host's enemies alive and paired again?
  Then once more with the **Client** pressing the button. **Note:** same questions.
  (While a game box such as "Prepare for battle" is open the game is paused, and the restart
  is refused there: the yellow line says "not restarted: a game box is open here". Press it
  during the fight. **Note:** after a restart, when you press Enter on "Prepare for battle",
  does the wave start normally, or does it say "Wave Complete" and send you to the armory?)
- **A restart from the game's own death screen.** The Host lets the enemies win. On "You have
  died" the Host picks **Restart room from wave 1**. The Client's yellow line should say
  "the host restarted the arena: press "Restart the arena on both PCs" (F8) to restart here
  too". The Client presses that button. **Note:** did the line appear, and only then (not at
  a normal wave end)? Do not use Esc > Restart Checkpoint: it goes back to the hub.
- **Walking copies (new in 0.9.0).** Both: next to "Other PC's enemies here" pick **walking
  (experimental)**. Watch enemies the OTHER PC is fighting. **Note:** do they walk with moving
  legs where the other PC's enemies go, stop when those stop, and walk backward when those
  back off? Or do they slide, spin on the spot, float, sink into the floor, or act on their
  own (shoot, run off)? Host: does an enemy handed to the Client now walk on the Host's screen
  too? Do the Host's own enemies still turn normally? A grey line under the buttons counts
  the walking copies and their starts and stops. Switch back to **frozen (slide)** if it
  looks wrong. The log records which one is on.

## Known limits in this build (not bugs to report)
- The other player is a stand-in body that stands, walks and runs. He holds no gun and has no
  shooting, jumping, vigor or skyline moves yet, and he is not shown while the two of you are
  in different places (one in the hub, one in an arena).
- Connect in the hub (step 5). After a dropped link inside an arena the fight goes on, but the
  other player is invisible until both have been to the hub, and the two games can be one
  enemy apart: use the restart button.
- While one player has the pause menu or a game box open, that game takes nothing from the
  other player: the kills are applied when it resumes. If the Host pauses, the enemies stop
  going to the Client until the Host is back.
- If the Client dies, the Client's game shows its own death screen; use the restart button
  if things get out of step. Pressing the button while a death screen is open is untested.
- Esc > Restart Checkpoint takes that player back to the hub, not to wave 1.
- Enemies the other PC runs are frozen copies on your screen by default: they slide without
  walking animations (the "walking" setting above is the experiment to fix that).
- With "walking": for about 2.5 seconds after it appears, a new enemy runs on your own game
  (its gun is blocked, a melee swing in that moment is not).
- Each game keeps its own wave counter and score. The overlay shows both counters; they are
  not forced to match.
- A restart from the game's own menu on one PC is announced on the other PC but not copied
  by itself; the button restarts both.
- Vigors, Elizabeth, skylines, money and loot are not shared.
