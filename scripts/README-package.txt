InfiniteTogether {VERSION} - 2-player co-op mod for BioShock Infinite (Steam, Legacy Edition)
=========================================================================================
Work in progress: it connects the two games and, in Clash in the Clouds, shows the other
player as a walking, running character (a stand-in body) with the gun that player holds, in
the hub and in the arenas, with its muzzle flashes. The two players fight the host's
waves together in all four arenas: the host's game runs the enemies, the joiner sees copies
that follow them, and the joiner's hits and kills count on the host. Enemies nearer the joiner
are handed to the joiner: they shoot or hit the joiner instead of the host. An enemy one
player possesses fights for that player in that player's game, and the other game lets it be.
Tear allies stay with the player whose Elizabeth opened the tear.
Lobby: at the main menu the mod shows its own lobby panel (Host, Join, names, Ready). When both
are Ready, the host presses Play and both games start Clash in the Clouds. From the hub on, the
joiner's game follows the host into the arena the host picks. Wave 1 starts in each game at its
"Prepare for battle" box; from wave 2 on, the next wave starts once both players have used the
armory door (using it again a moment later starts without the other player).
Money: by default what one player earns, the other gets too (F8 > Player tab, "Silver Eagles";
the host's choice counts). Wallets, purchases and loot stay each player's own.
Elizabeth: each game keeps its own Elizabeth. When she throws you salts, health or ammo, the
other player's corner says so (and the other way round).
Skylines: the other player's character hangs from a skyline or hook while they ride, and
follows the rail itself (falling back to a smoothed position if the two games disagree).
Turrets and gun balloons: what one player does to one (damage, destroyed, turned to the
players' side) happens to the same one in the other game, except that the other player's
damage never destroys it there: it is left with a sliver of health, and holds its fire while
the other game's one is destroyed or on the players' side. The last shot is always your own.
If the link drops, the joiner's game tries again by itself for 60 s; after that, Rejoin in the
lobby panel (or F8 > Net) goes back to the same session.
If a wave goes wrong, overlay (F8) > "Restart the arena on both PCs" restarts the room from
wave 1 on both. (Esc > Restart Checkpoint takes you back to the hub.)
Not shared: vigor effects, loot, Elizabeth's position.
Tried between two PCs so far: the hub and the first arena (version 0.9.2). Tried with two copies
of the game on one PC: Play from the lobby, the armory ready-up, the other player's gun and
muzzle flash (0.12.x). Turrets, possession by the joiner and the exact skyline spot (0.13.0)
and the other player's skyline clips (latching on, dismounting, leaning in curves; 0.14.0)
are new and may need fixes.
TWO-PC-TEST.md in this folder is the step-by-step test script.

INSTALL (each PC)
  1. Close the game.
  2. Before unzipping: right-click the zip > Properties > tick "Unblock" (if shown) > OK.
     (Otherwise Windows may warn about the .cmd files: "More info" > "Run anyway".)
  3. Unzip this folder anywhere (for example your Desktop).
  4. Double-click Install.cmd. It finds the game in your Steam libraries and only ADDS
     dinput8.dll (+ .pdb) to <game>\Binaries\Win32. No game file is changed.
     If it cannot find the game: open the unzipped folder, type cmd in Explorer's address
     bar, press Enter, and run (your path, no "\" at the end):
       Install.cmd -GameDir "D:\SteamLibrary\steamapps\common\BioShock Infinite"
  5. Start the game from Steam. A small "InfiniteTogether loaded - F8" note shows top-left.
     Click into the game, then hold F8 for a moment to open the overlay.

UNINSTALL
  Close the game, double-click Uninstall.cmd. The game folder is restored exactly.
  To keep your settings (name, last host address, learned arena paintings) for a later
  install: in a cmd window in this folder, run  Uninstall.cmd -KeepSettings

CHECK
  Check.cmd changes nothing. It shows the game folder, whether the game build matches, which
  mod version is installed (with its SHA-256: both players should see the same one), the
  settings, the firewall rule, the Tailscale address and errors in the last log. Send its
  window's text to whoever helps you.

PLAY
  Both PCs need the same game build (Steam keeps it current) and should run the same mod
  version. The Net tab shows "different game exe" if the builds differ.

  The lobby panel opens by itself at the game's main menu (after "press any key"). If it does
  not, hold F8 and use the Net tab: it has the same Host and Join, and a button that opens the
  panel. Esc closes the panel; a tick box in it stops it from opening by itself.

  Host (one player):
    - Type a name, press Host (port 7777). The state changes to "Hosting".
    - Windows Firewall may ask about BioShockInfinite.exe the first time. If it does, click
      Allow and tick BOTH Private and Public (Tailscale often counts as Public). Often Steam
      has already allowed the game, so no prompt appears; that is fine.
    - Read out one of the addresses the panel lists:
        same house / LAN : the white 192.168.x.x (or 10.x.x.x) one
        over the internet: the green 100.x.y.z (Tailscale) one
      Grey lines are not usable; a yellow line explains what is wrong.
  Joiner (other player):
    - Type a name and the host's address (digits only, no ":7777"), press Join.
      Your last address is remembered.
    - "Connected" and the host's name in the list mean it works.
  Both: press Ready. The host presses "Play Clash in the Clouds": both games leave the main
  menu and load the hub by themselves (hands off the keys until the hub is there). A joiner
  who comes later, while the host is in Clash in the Clouds already, presses "Go to the host".
  (Starting Clash in the Clouds from the game's own menu still works too.) In the hub the
  host picks the arena painting; the joiner's game follows by itself (hands off the keys
  for a few seconds). The joiner's own arena paintings only ask the host to go there.
  In the armory between two waves, each player uses the armory door when done shopping; the
  next wave starts for both once both have. To go on without the other player, use the door
  a second time.
  The name is only what you type here. The mod reads no account and uses no online service.

  Over the internet, use Tailscale (https://tailscale.com) instead of router port
  forwarding: both install it and sign in to the same tailnet (or the host shares their PC
  with the joiner from the Tailscale admin console). Both Tailscale apps must show
  "Connected". On a Tailscale network the host's MagicDNS name works as the address too.

TRYING IT ALONE: two copies of the game on one PC
  You can see the mod work without a second player (the game allows a second copy by itself
  with its own -AllowMultipleInstances switch; nothing in the game folder is changed).
  The order matters:
    1. Start the game from Steam. Press Host in the lobby panel, start Clash in the Clouds
       and wait until you stand in the hub.
    2. Only now double-click SecondCopy.cmd: a second game window opens.
    3. In it press Join with the address 127.0.0.1, then "Go to the host" in its lobby panel
       (or start Clash in the Clouds from its menu).
  Both copies share your saves. If a copy says "Failed to Load Game ... Start new game
  overwriting saved data?": press Esc, NEVER Enter, close that copy and start it again (it
  was started before the other copy entered the hub). SecondCopy.cmd keeps a copy of your
  saves before every start, under %LOCALAPPDATA%\InfiniteTogether\saves.
  Only the window you clicked gets your keyboard and mouse. To see both side by side:
    SecondCopy.cmd -Window 960x540@0,40      and     SecondCopy.cmd -Window 960x540@960,40
  Leave the SecondCopy window open: it puts your display settings back when the last copy of
  the game has closed ("SecondCopy.cmd -Restore" does it later).

TROUBLESHOOTING: joiner gets "host unreachable, closed or timed out"
  Check in this order:
    1. The host's Net tab says "Hosting" (they pressed Host first).
    2. The address is typed exactly, and both use the same Port.
    3. Internet: both Tailscale apps say Connected, and the host's Net tab shows a green
       100.x line. "tailscale ping <host>" on the joiner's PC should get answers.
    4. Only then the firewall: the HOST double-clicks Firewall.cmd (it asks for admin
       rights). It allows UDP 7777 for the game and disables Windows' own "block" rules for
       it. "Firewall.cmd -Remove" undoes exactly that.
  "different game exe": one PC has an older/newer game build. Let Steam update both.
  Arena: each player starts a wave in their own game ("Prepare for battle", later the armory
  door); the host should start first. A player who has not started yet gets no enemies, and
  kills made meanwhile are counted once they start.
  The joiner did not follow into the arena: the joiner holds F on the same painting. The
  first time, the mod has to learn a painting from the host using it.
  "still locked in your game": the host picked an arena the joiner has not unlocked yet. The
  joiner unlocks it at its painting in the hub (it costs Silver Eagles); then the mod follows.
  "Link lost": wait (the joiner's game tries again for 60 s), or F8 > Net > Rejoin.
  The other player is not visible in the arena: both go back to the hub once while connected.
  Something looks wrong with the other player's gun or flashes: F8 > Player tab > untick
  "Show what the other player holds and does". The way the character holds its gun while
  walking can be switched back in InfiniteTogether.ini: [Puppet] ArmedPose=0 (and its head:
  HeadLook=0). Restart the game after a change there.
  The other player looks odd on a skyline: [Puppet] RailClips=0 turns off the latch-on,
  dismount and rail-to-rail jump clips. Leave RideLean at 0 (the default): RideLean=1/-1 is an
  experiment that tips the other player far over on a skyline.
  Money looks wrong: F8 > Player tab > "separate" (the host's choice counts).
  "protocol version": the two PCs run different mod versions. Install the same zip on both.
  Logs: <game>\Binaries\Win32\InfiniteTogether.log on each PC.
