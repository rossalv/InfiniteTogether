# Two-PC test (1.0 candidate): about 40 minutes

Two players: the **Host** (the PC that hosts) and the **Client** (the PC that joins). Both run
the same package, `InfiniteTogether-0.13.0.zip` (the overlay title shows the version; 0.12.x and
older do not connect to 0.13.0). Both run `Check.cmd` from the zip first and compare the "Mod"
lines: the SHA-256 must be the same on both PCs.

This sheet is for what only two people on two PCs can show: two humans fighting at the same
time, a real network between them (LAN or Tailscale), and two different saves. What one person
can check alone with two copies of the game on one PC is in `docs/test_0.13.0.md` (in the
repository). Seen so far between two PCs: 0.9.2 on 2026-12-12 (connect, see each other in the
hub, one wave in The O.P.S. Zeal with synced kills). Seen with two copies on one PC: the hub,
Play from the lobby, Go to the host, the armory ready-up, the muzzle flash (0.11.2 to 0.12.2).

Read a step out loud, both do it, then go on. Write down anything marked **Note:**.

## Part 1. Lobby and Play (5 min)
1. Both: close the game, run `Install.cmd` from the zip, start the game from Steam.
2. Both: at the main menu the panel "InfiniteTogether - co-op lobby" opens by itself (else hold
   **F8**, **Net** tab > "Open the lobby panel"). Type a name.
3. Host: press **Host**, read out the address (LAN: white 192.168…, internet: green 100.…).
4. Client: type it, press **Join**. Both: **Connected**, both names listed. **Note:** the ping
   (F8 > Net).
5. Both: **Ready**. Host: **Play Clash in the Clouds**. Hands off the keys: both games walk
   through their menus into the hub by themselves. **Note:** did both arrive? Any game box?
6. Client: press Esc on the lobby panel once after clicking in it. **Note:** one press closes it.

## Part 2. Seeing each other (5 min, hub)
7. Both look around: the other player is a man in a suit, head on the body, face lit like the
   body (not a pale mask). **Note** on each PC.
8. Host: walk, run, stop, with a gun out. Client watches, then swap. **Note:** smooth or jerky;
   gun held up in both hands while walking; raised with each shot, flash at the muzzle.

## Part 3. A wave together (15 min, The O.P.S. Zeal)
9. Host takes the Zeppelin painting; the Client's game follows by itself. Both press Enter on
   "Prepare for battle", the Host first.
10. Both fight at the same time, apart from each other on the deck. **Note:** enemies near the
    Client shoot and hit the Client (the Client's overlay "Hits on you" line); enemies near the
    Host do the same to the Host; kills by either player die on both screens within about a
    second; the wave counters on the two PCs agree (F8 > Net, "Game's wave here ... other PC").
11. **Possession, both ways.** The Client possesses an enemy near the Client. **Note:** on the
    Client's screen it fights the other enemies; on the Host's screen it follows that enemy and
    does not shoot the Host; the Host's corner says "The other player possessed enemy #n". Then
    the Host possesses one. **Note:** the Client's corner says "The host possessed enemy #n", and
    the enemy does not shoot the Client on the Client's screen.
12. **Elizabeth.** Each catches an item she throws (F). **Note:** the other PC's corner says what
    was caught.
13. **Skylines.** The Client rides a skyline while the Host watches, then swap. **Note:** does the
    rider hang under the rail and follow its curves, or cut corners? (F8 > Player tab: "Skyline:
    exact on ..." or why it is smoothed.) Both ride at the same time once.
14. Clear the wave. In the armory both shop, then each uses the armory door; the next wave
    starts for both once both have. **Note:** does it?
15. Money (F8 > Player tab, "shared income"): **Note:** what each earned this wave, and did the
    other player's money go up by the same amount?

## Part 4. Turrets and gun balloons (10 min, needs an arena unlocked in BOTH saves)
Duke and Dimwit Theater ($250), Raven's Dome ($500), Emporia Arcade ($1000). If the Client's
save has it locked, the Client's corner says so with the price.
16. Host picks it, the Client follows, both start the wave.
17. One player shoots a turret or gun balloon until it breaks; the other watches the same one.
    **Note:** on the watcher's screen its health drops with each hit and stops at a sliver; once it
    is destroyed on the shooter's screen, it stops shooting at the watcher. The watcher can then
    finish it (it dies normally there).
18. Both shoot the same turret at the same time. **Note:** does it die on both screens, and how
    many hits it took on each.

## Part 5. Link and rejoin (3 min)
19. Mid-wave, the Client turns Wi-Fi off for 10 s, then on. **Note:** the Client's game connects
    again by itself and the fight goes on. Once more for over 60 s: the Client's corner says to
    use Rejoin; F8 > Net > **Rejoin**. **Note:** does it continue?

## Part 6. Wrap-up (2 min)
20. Both: Esc > Exit to Desktop. Send `<game>\Binaries\Win32\InfiniteTogether.log` from each PC
    (copy it before starting the game again: it starts over at every game start).

## Known limits in this build (not bugs to report)
- The other player is a stand-in body: stands, walks, runs, holds and fires the gun, hangs on a
  skyline or hook, falls. No vigor in the left hand, no sound of the shots, no mount or dismount
  moves. Not shown while the two of you are in different places (hub and arena).
- Each game keeps its own Elizabeth (only her throws are told), loot and vigor effects. Each
  player's wallet, purchases and upgrades are their own (income is shared by default).
- Turrets: damage from the other player stops one hit short of destroying a turret in your game,
  so the last shot (and its loot) is always a player's own.
- A turret that comes from one player's tear fights only in that player's game; in the other
  game the same tear is closed.
- Each game keeps its own wave counter and score; the overlay shows both. If the two games end
  up out of step, F8 > "Restart the arena on both PCs".
- Esc > Restart Checkpoint takes that player back to the hub, not to wave 1.
