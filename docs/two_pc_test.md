# Two-PC test (Phase 4 puppet retest + Phase 5/6 co-op wave) — about 15 minutes

Two players: the **Host** (the PC that hosts) and the **Client** (the PC that joins). Both run
the same package (`InfiniteTogether-0.7.0.zip` or later; the overlay title shows the version).
Read a step out loud, both do it, then go on. Write down anything marked **Note:**.

## Part 1. Setup (3 min)
1. Both: close the game, run `Install.cmd` from the new zip, start the game from Steam.
2. Both: main menu > Downloadable Content > Clash in the Clouds. Wait in the hub.
3. Both: click into the game, hold **F8** for half a second, open the **Net** tab.
4. Host: press **Host**. Read out the address (LAN: white 192.168…, internet: green 100.…).
5. Client: type the address, press **Join**. Both: the Net tab says **Connected** with a ping.
   **Note:** the ping.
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
12. Both: press **Enter** on "Prepare for battle" at about the same moment (count down 3-2-1).
13. Client: open the overlay (F8) for a second. The **Combat (client)** line should show
    "host enemies 5 alive, 5 paired" within a few seconds (fewer paired is fine while the
    Client's own enemies are still spawning). Close the overlay. **Note:** the numbers.
14. Client: enemies near the Host stand still (frozen) and slide to where the Host's enemies
    are; they do not shoot the Client. Enemies clearly nearer to the Client than to the Host
    (or that the Client shot recently) are handed to the Client: they come alive on the
    Client's screen, walk, aim and SHOOT the Client (melee ones should hit too).
    Host: an enemy handed to the Client freezes on the Host's screen and follows where it is
    on the Client's screen; it does not shoot the Host. The Host's overlay line says
    "the client's copy leads now". With 4+ enemies, neither player should get them all.
    **Note:** does the Client take damage (guns and melee)? On each screen, do the other PC's
    enemies move smoothly, glide, or jump? Does an enemy ever stand around doing nothing?
    Tip: the Client can stand apart from the Host (other side of the deck) so some enemies
    go to the Client.
15. Host: fight normally. Client: watch an enemy the Host kills: it should die on the
    Client's screen within about a second. **Note:** delay.
16. Client: shoot enemies too. Each hit should also cost the enemy health on the Host's
    screen; an enemy the Client kills should die on the Host's screen.
    **Note:** did the Client's kills count on the Host (score, wave counter)?
17. Clear the wave together. **Note:** does "Wave 1 over" appear on BOTH PCs?
18. If there is time: both walk to the armory door, the Host presses **F** ("Start next
    wave"), then the Client. Repeat 13–17 for wave 2.

## Part 4. Wrap-up (1 min)
19. Both: Esc > Exit to Desktop.
20. Both: send `<game>\Binaries\Win32\InfiniteTogether.log` (one file per PC).

## Extra checks for 0.7.0 (if there is time)
- One player dies on purpose: the other player's overlay (F8) shows a yellow line
  "the ... player died", then "... is back" after the respawn. **Note:** did it?
- Host: Esc > Restart Checkpoint in the middle of a wave. The Client's overlay should say
  "the host restarted the wave: press Esc > Restart Checkpoint here too"; do that.
  **Note:** did the notice appear, and only then (not at a normal wave end)?
- Both: tick "Experimental: animate frozen enemy copies (velocity)" in the overlay.
  **Note:** do the frozen copies now walk, or do they slide/drift off? Untick it if it
  looks wrong.

## Known limits in this build (not bugs to report)
- If the Client dies, the Client's game shows its own death screen; restart the wave on both
  PCs if things get out of step.
- Enemies the other PC runs are frozen copies on your screen: without the experimental
  checkbox they slide without walking animations.
- Vigors, Elizabeth, skylines, money and loot are not shared.
- If the Host restarts the wave, the Client must restart too (Esc > Restart Checkpoint).
