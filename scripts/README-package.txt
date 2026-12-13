InfiniteTogether {VERSION} - 2-player co-op mod for BioShock Infinite (Steam, Legacy Edition)
=========================================================================================
Work in progress: it connects the two games and, in Clash in the Clouds, shows the other
player as a walking, running character (a stand-in body: no gun or shooting moves yet), in
the hub and in the arena. In the first arena (The O.P.S. Zeal) the two players fight the
host's wave together: the host's game runs the enemies, the joiner sees copies that follow
them, and the joiner's hits and kills count on the host. Enemies nearer the joiner are handed
to the joiner: they shoot or hit the joiner instead of the host.
Connect in the hub, before entering an arena: the other player's body comes from the hub.
If a wave goes wrong, overlay (F8) > "Restart the arena on both PCs" restarts the room from
wave 1 on both. (Esc > Restart Checkpoint takes you back to the hub.)
Not shared yet: vigors, money, loot and Elizabeth are separate.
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

PLAY
  Both PCs need the same game build (Steam keeps it current) and should run the same mod
  version. The Net tab shows "different game exe" if the builds differ.

  Host (one player):
    - Overlay > Net > Host (port 7777). The state changes to "Hosting".
    - Windows Firewall may ask about BioShockInfinite.exe the first time. If it does, click
      Allow and tick BOTH Private and Public (Tailscale often counts as Public). Often Steam
      has already allowed the game, so no prompt appears; that is fine.
    - Read out one of the addresses the Net tab lists:
        same house / LAN : the white 192.168.x.x (or 10.x.x.x) one
        over the internet: the green 100.x.y.z (Tailscale) one
      Grey lines are not usable; a yellow line explains what is wrong.
  Joiner (other player):
    - Overlay > Net > type the host's address (digits only, no ":7777") > Join.
      Your last address is remembered.
    - "Connected" plus a ping and the host's position means it works.

  Over the internet, use Tailscale (https://tailscale.com) instead of router port
  forwarding: both install it and sign in to the same tailnet (or the host shares their PC
  with the joiner from the Tailscale admin console). Both Tailscale apps must show
  "Connected". On a Tailscale network the host's MagicDNS name works as the address too.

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
  Arena: both players enter the same arena. Each player starts a wave in their own game
  ("Prepare for battle", later the armory door); the host should start first. A player who
  has not started yet gets no enemies, and kills made meanwhile are counted once they start.
  The other player is not visible in the arena: both go back to the hub once while connected.
  "protocol version": the two PCs run different mod versions. Install the same zip on both.
  Logs: <game>\Binaries\Win32\InfiniteTogether.log on each PC.
