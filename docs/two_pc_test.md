# Two-PC test (Phase 4 puppet retest + Phase 5 co-op wave) — about 15 minutes

Two players: **H** (host PC) and **C** (client / joiner PC). Both run the same package
(`InfiniteTogether-0.5.0.zip` or later; the overlay title shows the version). Read a step out
loud, both do it, then go on. Write down anything marked **Note:**.

## A. Setup (3 min)
1. Both: close the game, run `Install.cmd` from the new zip, start the game from Steam.
2. Both: main menu > Downloadable Content > Clash in the Clouds. Wait in the hub.
3. Both: click into the game, hold **F8** for half a second, open the **Net** tab.
4. H: press **Host**. Read out the address (LAN: white 192.168…, internet: green 100.…).
5. C: type the address, press **Join**. Both: the Net tab says **Connected** with a ping.
   **Note:** the ping.
6. Both: close the overlay (F8).

## B. Puppet retest, Phase 4 (3 min)
7. Both: look around the hub. Each should see the other player as a man in a suit.
   **Note:** yes/no on each PC.
8. H: walk in a circle around the vigor stand, then run (Shift), then stop.
   C watches: legs walk / run / stand, the body faces where it moves, no teleporting.
   **Note:** smooth / jerky / sliding.
9. Swap: C walks and runs, H watches. **Note:** same.

## C. Co-op wave, Phase 5 (8 min)
10. Both: if the first painting shows no prompt yet, pick up the shield upgrade on the desk
    and the free vigor at the stand ("Pick up Possession") in the hub.
11. Both: at the red Zeppelin painting (next to the CLOSED gate) press **F**: "Go to the OPS Zeal".
    Both arenas load. Click away the tutorial boxes with Enter.
12. Both: press **Enter** on "Prepare for battle" at about the same moment (count down 3-2-1).
13. C: open the overlay (F8) for a second. The **Combat (client)** line should show
    "host enemies 5 alive, 5 paired" within a few seconds (fewer paired is fine while the
    client's own enemies are still spawning). Close the overlay. **Note:** the numbers.
14. C: the enemies should stand still (frozen) and move to where H's enemies are. They should
    not shoot at you. **Note:** do they move smoothly, glide, or jump?
15. H: fight normally. C: watch an enemy H kills: it should die on C's screen within about
    a second. **Note:** delay.
16. C: shoot enemies too. Each hit should also cost the enemy health on H's screen; an enemy
    C kills should die on H's screen. **Note:** did C's kills count on H (score, wave counter)?
17. Clear the wave together. **Note:** does "Wave 1 over" appear on BOTH PCs?
18. If there is time: both walk to the armory door, H presses **F** ("Start next wave"), then C.
    Repeat 13–17 for wave 2.

## D. Wrap-up (1 min)
19. Both: Esc > Exit to Desktop.
20. Both: send `<game>\Binaries\Win32\InfiniteTogether.log` (one file per PC).

## Known limits in this build (not bugs to report)
- H's enemies attack only H. C cannot be hurt yet (C's stand-in on H is a mesh, not a pawn).
- C's enemies are frozen copies: they slide to H's positions without walking/attack
  animations.
- Vigors, Elizabeth, skylines, money and loot are not shared.
- If H dies and restarts the wave, C must restart too (Esc > Restart Checkpoint).
