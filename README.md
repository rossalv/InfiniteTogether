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
