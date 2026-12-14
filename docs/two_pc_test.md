# Two-PC test (lobby, seeing each other, co-op wave, money, Elizabeth, skylines, rejoin): about 30 minutes

Two players: the **Host** (the PC that hosts) and the **Client** (the PC that joins). Both run
the same package, `InfiniteTogether-0.11.0.zip` (the overlay title shows the version; 0.10.0
and older do not connect to 0.11.0). Both can run `Check.cmd` from the zip first and compare
the "Mod" lines: the SHA-256 must be the same on both PCs.

The first run of this sheet was on 2026-12-12 with 0.9.2 (PLAN.md, "First two-PC run"). What
it found, and what answers it:
- the other player was only drawn in the hub: 0.9.3 draws them in the arena too (step 14);
- a wave got stuck when one player pressed Enter on "Prepare for battle" before the other:
  0.9.3 holds kills back until both waves run, and 0.10.0 says in the corner of the screen who
  has to start (step 13);
- the other player only stood, walked and ran: 0.10.0 gives him the gun the other player
  holds, a muzzle flash, and (where the game has a fitting clip) a swing or a reload (step 10);
- "both go to dlc, then connect, then click painting at the same time": 0.10.0 has a lobby
  panel at the main menu, and the Client's game follows the Host into the arena (steps 2-6, 12);
- money: what one player earns, both get (step 20).
0.11.0 adds: the other arenas (extra checks), Elizabeth's throws told to the other player
(step 19a), the other player hanging from a skyline (step 19b), and Rejoin after a dropped
link (extra checks).

Read a step out loud, both do it, then go on. Write down anything marked **Note:**.

## Part 1. Lobby (4 min)
1. Both: close the game, run `Install.cmd` from the new zip, start the game from Steam.
2. Both: at the main menu a panel "InfiniteTogether - co-op lobby" opens by itself.
   **Note:** did it, on each PC? (If not: click into the game, hold **F8** for half a second,
   **Net** tab > "Open the lobby panel".) Type a name in the name box (any name you like).
3. Host: press **Host**. Read out the address (LAN: white 192.168…, internet: green 100.…).
4. Client: type the address, press **Join**. Both: the panel says **Connected** and lists both
   players with their names. **Note:** the ping (F8 > Net shows it).
5. Both: press **Ready**. Both panels show "Both players are ready."
6. Both: press Esc to close the panel. Host: start Clash in the Clouds from the game's own
   menu. Client: when the top left corner says "Co-op: The host is in Clash in the Clouds:
   start it from the game's menu to join", do the same. **Note:** did the line appear?
   (The mod does not start the mode for the Client yet. Connecting later, in the hub, through
   F8 > Net still works as before.)
7. Both wait in the hub. Both must be in the hub together once before an arena: the other
   player's body is part of the hub, and each game keeps it from there on. A player who
   connects (or reconnects) inside an arena stays invisible until both have been back.

## Part 2. Seeing each other (4 min)
8. Both: look around the hub. Each should see the other player as a man in a suit.
   **Note:** yes/no on each PC.
9. Host: walk in a circle around the vigor stand, then run (Shift), then stop.
   Client watches: legs walk / run / stand, the body faces where it moves, no teleporting.
   **Note:** smooth / jerky / sliding. Then swap.
10. New in 0.10.0. Host: hold a gun, stand still, fire a few shots, reload, swing (melee), cast
    a vigor, switch to another gun. Client watches, then swap. **Note** on each PC:
    - does he hold a gun, in his hand (not at his feet or beside him), the right way round?
    - a flash at the muzzle with each shot? Does any flash stay hanging in the air?
    - does his arm swing on a melee hit? Anything on reload or cast? (Likely nothing yet.)
    - does the gun change when the other player switches?
    - F8 > Player tab: the line "Other player holds: ..." and "On the stand-in: ...".
    If the game misbehaves here: F8 > Player tab > untick "Show what the other player holds
    and does", and go on.

## Part 3. Co-op wave (10 min)
11. Both: if the first painting shows no prompt yet, pick up the shield upgrade on the desk
    and the free vigor at the stand ("Pick up Possession") in the hub.
12. **Host only:** at the red Zeppelin painting (next to the CLOSED gate) hold **F**: "Go to
    the OPS Zeal". **Client: hands off the keyboard.** The Client's corner should say "Co-op:
    following the host to arena ZEP", the Client's player is put at the painting and the arena
    loads by itself. **Note:** did the Client follow without a key press? What did the corner
    say? If nothing has happened after 15 s, the Client holds F on the painting as before.
    Both: click away the tutorial boxes with Enter.
13. Both: press **Enter** on "Prepare for battle", **the Host first, the Client 10 s later**.
    While only one has pressed, each corner says whose wave is running and who has to start.
    **Note:** the two lines. A player still at the box gets no enemies, and what the other
    player kills meanwhile is counted when the box is closed.
14. Both: look for the other player on the deck. **Note:** yes/no on each PC; feet on the
    boards or floating/sunk; does the head sit on the body; does he ride up and down with the
    deck like you do; does he hold his gun and flash when the other player shoots?
15. Client: open the overlay (F8) for a second. The **Combat (client)** line should show
    "host enemies 5 alive, 5 paired" within a few seconds (fewer paired is fine while the
    Client's own enemies are still spawning). Close the overlay. **Note:** the numbers.
16. Client: enemies near the Host stand still (frozen) and slide to where the Host's enemies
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
17. Host: fight normally. Client: watch an enemy the Host kills: it should die on the
    Client's screen within about a second. **Note:** delay.
18. Client: shoot enemies too. Each hit should also cost the enemy health on the Host's
    screen; an enemy the Client kills should die on the Host's screen.
    **Note:** did the Client's kills count on the Host (score, wave counter)?
19. Clear the wave together. **Note:** does "Wave 1 over" appear on BOTH PCs? Both: the
    overlay line "Game's wave here: ... | other PC: ..." shows each game's own wave counter.
    **Note:** are the two the same (wave number and enemies left) during the fight and after it?
19a. New in 0.11.0, Elizabeth. Each game keeps its own Elizabeth. When yours offers you
    something (salts, health, ammo) and you catch it (F), the **other** player's top left
    corner says "Elizabeth threw the other player salts (+75)" for a few seconds, or "The other
    player missed Elizabeth's ..." if you let it go. **Note:** for each throw: what it was,
    caught or not, and did the other PC's corner say the same?
19b. New in 0.11.0, skylines. One player rides a skyline (and once hangs from a freight hook)
    while the other watches. **Note:** does the watching PC show the rider hanging by the arms
    (not walking in the air), falling when they jump off, and walking again after landing? Is
    it roughly in the right place along the rail, or behind it? Also: an enemy that rides a
    skyline: does it stay on the same PC's side (Combat line) until it is off?
20. Money, new in 0.10.0 (F8 > Player tab, "Silver Eagles": the Host's choice rules; leave it
    on "shared income"). Both: write down your money before the wave and after it, and what
    the line "This session: you earned ..., got ... from the other player's income (...
    counted once: both games paid it)" says. One player picks up a coin purse while the other
    watches their own money. **Note:** did the other player's money go up by the same amount
    (the game's own number may only catch up at its next change)? Did a kill or the wave's
    end pay each player once, or twice?
21. If there is time: both walk to the armory door, the Host presses **F** ("Start next
    wave"), then the Client (the corner tells the Client to start). Repeat 15-19 for wave 2.
    **Note:** does wave 2 end on both PCs?
    (Host first is the safer order. If the Client starts a wave first and kills an enemy
    before the Host has started, the mod kills that enemy on the Host's side when the Host's
    wave begins: the Host sees one enemy drop at once. **Note** it if you see that.)

## Part 4. Wrap-up (1 min)
22. Both: Esc > Exit to Desktop.
23. Both: send `<game>\Binaries\Win32\InfiniteTogether.log` (one file per PC). Copy it before
    starting the game again: it starts over at every game start.

## Extra checks (if there is time)
All of these are in the overlay (F8), Net tab, under the Combat line. Seen working on one PC
against a test program (not yet between two real PCs): the death lines, the restart button,
and a restart from the death screen being noticed.
- **Rejoin (new in 0.11.0).** In the hub, the Client pulls the network cable or turns Wi-Fi off
  for 10 s, then on again. The Client's game connects again by itself (corner: "Link lost ...",
  then gone); the Host's overlay says the other player's link dropped and then that they are
  back. Then once for longer than 60 s: the Client's corner says "Link lost. Press F8 and
  Rejoin (Net tab) to go on where you were"; F8 > Net > **Rejoin**. **Note:** did both come
  back, and is the other player shown again? Once more in the arena during a wave: does the
  fight go on afterwards without a restart?
- **Other arenas (new in 0.11.0).** Back in the hub, the Host picks another arena that is
  unlocked in BOTH saves (Duke and Dimwit Theater $250, Raven's Dome $500, Emporia Arcade
  $1000). The Client's game should follow. If the arena is still locked in the Client's save,
  the Client's corner says so and names the price. **Note:** which arena, did the Client follow
  (and land in front of the right painting), do the enemies pair (Combat line) and die on both?
- **The Client cannot pick the arena (new in 0.10.0).** Back in the hub together, after one
  arena visit together: the Client holds F on the Zeppelin painting. Nothing should load; the
  Client's corner says "The host picks the arena. The host was asked to go to arena ZEP" and
  the Host's corner says "The other player would like to go to arena ZEP". **Note:** did it?
  Does F still work for the Client on everything else (pick-ups, the vending machines)?
  (A painting neither PC has used yet is not known to the mod: there the Client can still
  walk in alone.)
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
- The other player is a stand-in body that stands, walks and runs, with the other player's gun
  in his hand and a muzzle flash. On a skyline or hook he holds one hanging pose, and one
  falling pose in the air (no mount, dismount or landing moves). He has no vigor in the left
  hand, no sound of his shots, and mostly no reload or recoil moves. He is not shown while the
  two of you are in different places (one in the hub, one in an arena).
- The lobby panel connects the two games at the main menu, but each player starts Clash in the
  Clouds in their own game's menu, and each player starts every wave in their own game. The
  mod says when to. From the hub on, the Client follows the Host into an arena by itself.
- Coming back from an arena to the hub is each player's own choice; the mod only says where
  the other player is.
- Money: with "shared income" each player keeps their own wallet and their own purchases; what
  one player's game pays out, the other gets too. Prices, upgrades and loot are each player's own.
- After a dropped link the joiner's game tries again for 60 s, then offers Rejoin. If the two
  games end up one enemy apart, use the restart button.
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
- Vigor effects and loot are not shared. Each game keeps its own Elizabeth (only her throws are
  told); turrets and gun balloons are each game's own. An enemy the Host possessed is the
  Host's ally, but on the Client's screen its copy may still act as an enemy.
