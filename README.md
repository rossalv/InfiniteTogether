# InfiniteTogether

A work-in-progress **2-player co-op mod** for **BioShock Infinite: Legacy Edition** (PC, Steam).

One player hosts and the other joins, and you see each other in the game world. The goal is to fight through
the **Clash in the Clouds** arena DLC together, and one day the main campaign. The mod is a single
`dinput8.dll` that you drop next to the game exe. It changes no game files and is removed just as easily.

> **Work in progress, close to 1.0.** Two games connect, see each other and fight Clash in the
> Clouds waves together; a first real two-PC run (version 0.9.2) worked for that, and two copies
> of the game on one PC showed the lobby, Play and the armory ready-up working (0.12.x). The
> 0.13.0 additions (turrets, possession by the joiner, the exact skyline spot) are written and
> tested against a test peer but **not yet seen in the game**. See [Status](#status).

---

## Status

| Phase | What | State |
|---|---|---|
| 1 | Loader DLL, in-game overlay (F8), crash-safe logging | ✅ Done |
| 2 | Read the game's objects: player position, rotation, health, map | ✅ Done |
| 3 | Networking: two games connect directly (LAN or Tailscale) and exchange player state | ✅ Done, tested between two PCs |
| 4 | The other player appears as a character that walks, runs and sprints, with network smoothing | ✅ Done, seen between two PCs |
| 5 | Clash in the Clouds combat: the host runs the enemies, both players fight a wave | ✅ First two-PC run worked (0.9.2): pairing, synced kills, restart |
| 6 | Full Clash in the Clouds: lobby, all four arenas, money, Elizabeth, skylines, turrets, rejoin, installer | ⏳ Written (0.10.0 to 0.13.0); most of it seen in one game against the test peer or with two copies on one PC; 0.13.0's additions and a new two-PC run next |
| 7+ | Main campaign with saves | Long term |

The detailed roadmap, verified findings and open questions are in [PLAN.md](PLAN.md).

### Seen working between two PCs (0.9.2)
- **Connect** two games directly by IP: on the same network, or over the internet with [Tailscale](https://tailscale.com) (no port forwarding).
- **See the other player** in the Clash in the Clouds hub as a full character that walks, runs and sprints, smoothed over the network.
- **Fight a wave together** in The O.P.S. Zeal: the host's game runs the enemies, the joiner's game shows copies that follow them, kills count on both, and the overlay can restart the arena on both PCs.

### Seen with two copies of the game on one PC (0.11.2 to 0.12.2)
- Both copies in the hub, each showing the other player, neither pausing in the background.
- **Play** from the lobby panel takes both games from the main menu into the hub; **Go to the host** for a joiner who comes later.
- **Armory ready-up:** the next wave starts once both players have used the armory door.
- The other player's **muzzle flash**, from the game's own effect pool (about 850 shots, no crash).

### Seen in one game against the test peer, not yet between two PCs (0.9.3 to 0.11.1)
- The other player in the arena too, with the gun they hold, its muzzle flashes, melee swings and casts.
- A wave gate: each player starts the wave in their own game, kills made before that are kept.
- **Lobby panel** at the main menu (Host, Join, names, Ready); from the hub on, the joiner's game follows the host into the arena the host picks.
- **All four arenas** (The O.P.S. Zeal, Duke and Dimwit Theater, Raven's Dome, Emporia Arcade), with a message when the host picks one that is still locked in the joiner's save.
- **Shared income** (Silver Eagles), or separate wallets; the host's setting counts.
- **Allies:** enemies the host possessed, and tear allies, stay with the host's game.
- **Elizabeth:** each game keeps its own Elizabeth; what she throws to one player (salts, health, ammo) is shown to the other.
- **Skylines:** the other player's character hangs from a skyline or hook and falls; enemies riding a skyline are not handed between the games mid-ride.
- **Rejoin:** a dropped link comes back as the same player and the fight goes on (by itself for 60 s, or with the Rejoin button).
- **Installer** with Check.cmd, a read-only report for when something does not work.

### New in 0.13.0, not yet seen in the game
- **Turrets and gun balloons** kept in step: damage one player does comes off the same turret in the other game (down to a sliver), and it holds its fire there once it is destroyed or on the players' side.
- **Possession by the joiner:** an enemy the joiner possesses fights for the joiner, and the host's game keeps it with the joiner and lets it be.
- **The exact spot on a skyline:** the other player's character follows the rail's curves instead of a smoothed straight line.
- Fixes: the character's head hides with its body, its face is lit like the body, it holds its gun up while walking and raises it to fire; Esc closes the lobby panel with one press; enemies are not handed over in the first 2 seconds of a wave or after a death screen.

### Known limits
- Each game keeps its own Elizabeth, loot and vigor effects. A turret from one player's tear fights only in that player's game.
- The other player's damage never destroys a turret in your game: the last shot is always a player's own.
- The character's animations are forward only, so it turns to face where it moves; no mount or dismount moves on a skyline.

---

## Install (players)

There are no published releases yet (the first one follows once 0.13.0 has been tested in the
game). Build it yourself (see [Build](#build)) or get a zip from someone who did. **Both PCs need
the same mod version and the same game build.**

1. Close the game.
2. If you have a zip, right-click it, open **Properties**, tick **Unblock** if it's shown, then unzip it.
3. Double-click **`Install.cmd`**. It finds the game in your Steam libraries and only *adds*
   `dinput8.dll` (and its `.pdb`) to `<game>\Binaries\Win32`. If anything there would be
   overwritten, it is backed up first.
4. Start the game. A small "InfiniteTogether loaded - F8 for overlay" note appears top left.
   Click into the game window, then **hold F8 for a moment** to open the overlay.

To uninstall, close the game and double-click **`Uninstall.cmd`**. The game folder is restored
exactly as it was. `Uninstall.cmd -KeepSettings` keeps `InfiniteTogether.ini` (your name, the
last host address, the arena paintings the mod learned) for a later install.

**`Check.cmd`** changes nothing: it prints what is installed (mod version and its SHA-256, game
build, settings, firewall rule, Tailscale address, errors in the last log). Both players can
compare their lines when something does not work.

The log is at `<game>\Binaries\Win32\InfiniteTogether.log`.

## Play together

1. Both players start the game. At the main menu the mod's **lobby panel** opens by itself
   (otherwise: hold F8 > **Net** > "Open the lobby panel").
2. **Host:** type a name, press **Host** (UDP port 7777). Read out one of the addresses it lists:
   - same house / LAN: the `192.168.x.x` or `10.x.x.x` one
   - over the internet: the green `100.x.y.z` (Tailscale) one
3. **Joiner:** type a name and the host's address, press **Join**. "Connected" and the host's
   name in the list mean it works.
4. Both press **Ready**; the host presses **Play Clash in the Clouds**, and both games go into the
   hub by themselves. (A joiner who comes later presses **Go to the host**.) In the hub the host
   takes an arena painting; the joiner's game follows by itself.
5. Wave 1 starts in each game at its "Prepare for battle" box. In the armory between waves,
   the next wave starts once both players have used the armory door (a second use starts it
   without the other player).
6. If the link drops, the joiner's game tries again by itself for 60 s; after that, **Rejoin**
   in the lobby panel (or F8 > Net) goes back to the same session.

### Over the internet: Tailscale
The mod connects directly by IP, and [Tailscale](https://tailscale.com) makes that work over the
internet without opening router ports or exposing your real IP:

1. Both players install Tailscale and sign in, either to the same tailnet, or the host shares their PC with the other player from the Tailscale admin console.
2. The host's address is the `100.x.y.z` one shown in the Net tab (`tailscale ip -4` also prints it). Its MagicDNS machine name works too.
3. If the joiner times out, the **host** runs `Firewall.cmd`. It adds one Windows Firewall rule allowing UDP 7777 for the game. `Firewall.cmd -Remove` undoes it.

If it feels laggy, run `tailscale ping <host>`. A result that says "via DERP" means the traffic is relayed, which adds delay.

---

### Alone: two copies of the game on one PC
Since 0.11.2 one person can see the mod work without a second PC: the game lets a second copy
start with its own `-AllowMultipleInstances` switch, and `SecondCopy.cmd` does that for you.
Seen on 2026-12-14: both copies in the Clash in the Clouds hub, each showing the other
player, neither pausing in the background. The order matters (the first copy goes into the hub
before the second is started), because both copies share one set of saves:
[docs/two_copies.md](docs/two_copies.md).

## Build

Requirements: Windows, **Visual Studio 2022** (MSVC v143, "Desktop development with C++") and
**CMake ≥ 3.24**. The mod is **32-bit**, because the game is.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32
cmake --build build --config Release
ctest --test-dir build -C Release          # unit tests
```

Output: `build\Release\dinput8.dll`. Dependencies are fetched by CMake at pinned versions:
[MinHook](https://github.com/TsudaKageyu/minhook), [Dear ImGui](https://github.com/ocornut/imgui)
and [ENet](https://github.com/lsalzman/enet).

```powershell
.\scripts\install.ps1      # install into the game (optional: -GameDir "D:\...\BioShock Infinite")
.\scripts\uninstall.ps1    # restore the game folder exactly
.\scripts\package.ps1      # build and write dist\InfiniteTogether-<version>.zip for another PC
```

`package.ps1` prints the DLL's SHA-256 so both PCs can check they run the same build. The zip
carries `LICENSE.txt` and `THIRD-PARTY-NOTICES.txt` (the licenses of MinHook, Dear ImGui and ENet,
which are built into the DLL), so it is ready to attach to a GitHub release as it is.

Testing without the game: `tools/linux/check.sh` (unit tests, a syntax check of every source,
the test peer, the installer and the package under PowerShell for Linux) and
`tools/linux/fakepeer_pair.sh` (two test peers talking to each other under wine).

## How it works

- **Loader.** The game loads `dinput8.dll` from its own folder. Ours passes the real DirectInput
  calls on to the system DLL, then starts the mod on its own thread.
- **No hardcoded addresses.** Game functions are found by byte-pattern scans relative to the
  exe, and data fields are found **by name** through the engine's (Unreal Engine 3) own
  reflection data. A SHA-256 check warns in the overlay if the game exe differs from the
  build the mod was verified on.
- **Game thread only.** Game code is called, and game memory written, only from the game's own
  thread. Other threads only read, and only through guarded reads that can't crash the game.
- **Networking.** [ENet](https://github.com/lsalzman/enet) over UDP on its own thread, 20 state
  updates per second, with interpolation on the receiving side.
- **The other player** is drawn as game-spawned skeletal mesh actors (body and head). The body
  plays the game's own Morpheme animation clips through a standard UE3 AnimTree. It is not an
  AI pawn, so no AI or combat code runs for it.
- **Host-authoritative.** The host's game runs all enemies, damage and waves. The joiner's
  game shows copies of the host's enemies and sends its hits; enemies near the joiner are
  handed to the joiner's game so they fight the joiner there.

## Repository layout

```
src/loader   proxy exports, DllMain → init thread
src/core     logging, SHA-256, pattern scanner, hooks (MinHook), crash logging, version
src/ui       D3D11 Present hook, input blocking, ImGui overlay
src/ue       UE3 names/objects, reflection, safe memory reads, dumpers
src/game     player state, calling game functions, the other player's character
src/net      ENet transport and protocol
tests        unit tests (protocol, smoothing, enemy hand-over, lobby, money, rejoin, allies,
             Elizabeth, skylines, turrets)
tools/fakepeer  a stand-alone test peer that hosts or joins and plays a fake player, wave,
             wallet, Elizabeth, skyline rides, possession and a turret
tools/linux  cloud checks: unit tests, syntax check, two test peers under wine
tools/recon  read-only Python tools for reverse engineering (live process inspector, scanners)
scripts      install / uninstall / firewall / package
docs         every signature and how it was derived; field offsets
```

Contributor conventions (hard rules, code style, test tips) are in [CLAUDE.md](CLAUDE.md).

## Ground rules

- **Never modifies game files.** Only adds `dinput8.dll` (plus its log and settings file), and the uninstaller restores the folder exactly.
- **Offline and single-player only.** The mod does not touch 2K account services, telemetry, Steam online features, DRM or anti-cheat code.
- **You need your own copy of the game.** This repository contains no game files or assets.

## License

[MIT](LICENSE). This covers the code in this repository only. The libraries CMake downloads
keep their own licenses: MinHook is BSD-2-Clause, Dear ImGui and ENet are MIT. BioShock
Infinite and its files are not covered and are not included.

## Disclaimer

InfiniteTogether is an unofficial fan project. It is not affiliated with or endorsed by 2K,
Take-Two Interactive or Irrational Games. BioShock is a trademark of Take-Two Interactive
Software, Inc. Use at your own risk.
