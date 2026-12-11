# InfiniteTogether

Work-in-progress 2-player co-op mod for **BioShock Infinite: Legacy Edition** (PC/Steam, offline).
See [PLAN.md](PLAN.md) for the roadmap and [CLAUDE.md](CLAUDE.md) for conventions.

## Build (32-bit)
Requires Visual Studio 2022 (MSVC v143, "Desktop development with C++") and CMake ≥ 3.24.
```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32
cmake --build build --config Release
```
Output: `build\Release\dinput8.dll`

## Install / uninstall
Close the game first. The mod only *adds* files to `Binaries\Win32`. No game file is modified.
```powershell
.\scripts\install.ps1      # optional: -GameDir "D:\...\BioShock Infinite"
.\scripts\uninstall.ps1    # restores the folder exactly
```
The log is written to `Binaries\Win32\InfiniteTogether.log`. Press **F8** in game for the overlay.

## Playing together over the internet (Tailscale)
The mod connects directly by IP. To play over the internet, use [Tailscale](https://tailscale.com) instead of opening ports on your router:

1. Both players install Tailscale and sign in. Either use the same tailnet, or the host shares their PC with the other player from the Tailscale admin console.
2. The host finds their Tailscale address: `tailscale ip -4` (a `100.x.y.z` address). The MagicDNS machine name works too.
3. The host clicks **Host** in the overlay (UDP port 7777). Windows Firewall may ask whether to allow the game; allow it, including on the network type the Tailscale adapter uses (often *Public*). Steam often pre-allows the game, so no prompt may appear. If the joiner still times out, the host runs `scripts\Firewall.cmd` (adds one UDP 7777 rule for the game and disables Windows' own block rules for it; `-Remove` undoes it).
4. The other player clicks **Join** and enters the host's `100.x.y.z` address (or MagicDNS name) and port 7777.

No port forwarding is needed. If the connection feels laggy, run `tailscale ping <host>`. "via DERP" means traffic is relayed rather than direct, which adds latency.

On the same home network you can skip Tailscale and join the host's LAN IP instead.

## Packaging for another PC
`.\scripts\package.ps1` builds Release and writes `dist\InfiniteTogether-<version>.zip` (DLL, PDB, the scripts, double-click `Install.cmd` / `Uninstall.cmd` / `Firewall.cmd`, and a player README). It prints the DLL's SHA-256 so both PCs can be compared.
