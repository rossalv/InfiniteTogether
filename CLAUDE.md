# CLAUDE.md — InfiniteTogether conventions

2-player host-authoritative co-op mod for **BioShock Infinite: Legacy Edition** (PC/Steam).
Read `PLAN.md` first: it holds verified recon facts, the roadmap, open questions and risks.

## Hard rules
- **Never modify original game files.** The mod is a single added `Binaries\Win32\dinput8.dll` (plus its log and config). If an install step would overwrite an existing file, back it up to `<name>.infinitetogether.bak` first. `scripts/uninstall.ps1` must restore the folder exactly.
- **Offline, single-player only.** Do not hook, patch, read, call or scan *for the purpose of using* any 2K Account, 2K services SDK ("2kcoretech"), telemetry, Steam online, DRM or anti-cheat code. When a signature lands inside such code, discard it.
- **No hardcoded addresses.** Use pattern/signature scans relative to the module base (ASLR is on). Resolve struct fields **by name through UE reflection** wherever possible. Every signature gets a comment saying *what* it finds, *how* it was derived (string xref, function name), and the exe hash it was verified on.
- **Hash check:** `kExpectedExeSha256` in `src/core/version.h` = the build the mod was verified on. On a mismatch, the overlay shows a red warning, and the log records both hashes. Continue only if every signature still resolves.
- **Log everything** to `InfiniteTogether.log` next to the DLL (timestamped, thread-id, level). Never log secrets or account data.
- Re-verify any old (pre-Dec-2026) offset, pattern or guide against the files on disk before using it.

## Target facts (see PLAN.md §1)
- Exe: 32-bit x86, PE32, LAA, ASLR, built with MSVC 14.x. SHA-256 `BFE69D104A1D83CB25EEE33155D31F57321D0CDDFB6E6DEFCDC533488CA876C4` (Steam build 26635214, CL 29795).
- Renderer: D3D11 (delay-loaded), D3D9 fallback.
- Packages: UE3 v727 / licensee 75, `.xxx` extension; script packages are fully compressed.

## Build
- **C++20, CMake ≥ 3.24, MSVC v143, Win32 (x86) only.** Configure with `cmake -S . -B build -G "Visual Studio 17 2022" -A Win32`.
- On this machine: VS 2022 Community (MSVC 14.38) and CMake 4.4 (`C:\Program Files\CMake\bin\cmake.exe`, via winget) are installed. The user has approved installing dev tools the project needs.
- Static CRT (`/MT`), `/W4`, warnings matter. Release builds keep PDBs.
- Third-party code via CMake `FetchContent` pinned to a **tag or commit**: MinHook, Dear ImGui (Win32 + DX11 backends), ENet (Phase 3+). No other dependencies without asking.
- **Linux cross-build (server):** `scripts/build-linux.sh` builds the same DLL with clang-cl + lld-link against the MSVC CRT/Windows SDK from `xwin` (toolchain: `cmake/clang-cl-xwin.cmake`, output `build-linux/`) and runs the unit tests under 32-bit Wine. MSVC on Windows stays the reference build: before a release, build once with MSVC too. The toolchain adds `-Wshadow` so clang-cl reports what MSVC /W4 calls C4456/C4459; MSVC's C4706 has no clang equivalent, so never assign inside a condition (`if ((x = f()))`).
  - Pair tests on the server (fakepeer vs fakepeer under Wine, no game): needs `mingw-w64` (i686/x86_64 `-posix` g++), `g++` and `wine wine32:i386 wine64` from apt (`tools/linux/check.sh setup` installs them). Run `IT_BUILD_DIR=$TMPDIR/it-build tools/linux/fakepeer_pair.sh` (all scenarios, ~15 min; or name some: `... fakepeer_pair.sh skyline skyclips`); it builds the i686 mingw fakepeer on demand. To test the clang-cl one instead: `FAKEPEER=$PWD/build-linux/fakepeer.exe`. Two runs at once need different `IT_PAIR_PORT` and `IT_BUILD_DIR`. A wine prefix made before wine64 was installed, or by `wine wineboot` without `WINEARCH=win64` (Debian then makes a 32-bit-only `#arch=win32` prefix), cannot start 64-bit exes ("Bad EXE format"): `tools/linux/lib.sh` now creates new prefixes as win64 when wine64 is installed; for an old one, point `IT_WINEPREFIX` (or `IT_BUILD_DIR`) at a new one.
  - fakepeer must keep stdout **and stderr** unbuffered (`setvbuf` in `main`): the pair script starts the join when `[net INF] Hosting: waiting` (stderr) is in the host's file, and the UCRT of the MSVC/clang-cl builds buffers a redirected stderr until exit (that, not Wine or `--bind 127.0.0.1`, broke every pair scenario run with the clang-cl fakepeer until fakepeer unbuffered stderr too).
- Output DLL name: `dinput8.dll`. It forwards `DirectInput8Create` (and the other standard exports) to `dinput8_chain.dll` if present, else to `%WINDIR%\SysWOW64\dinput8.dll`.

## Layout
```
src/loader   proxy exports, DllMain → start init thread (no heavy work in DllMain)
src/core     log, sha256, pattern scanner, hook manager (MinHook wrapper), version.h
src/ui       D3D11 Present/ResizeBuffers hooks, WndProc hook, ImGui overlay (F8)
src/ue       GNames/GObjects, FName, UObject helpers, reflection walker, dumpers
src/game     player/pawn/world accessors (game-thread only)
src/net      transport + protocol (Phase 3+)
scripts      install.ps1 / uninstall.ps1 (take -GameDir)
tools/recon  offline Python analysis scripts (python -I, read-only on game files)
docs         RE notes: signatures.md (every signature + derivation), offsets.md
```

## Code style
- `namespace it::<module>`. Files `snake_case.cpp/.h`, types `PascalCase`, functions `PascalCase`, locals `snake_case`, constants `kPascalCase`.
- **Calling** game code or **writing** UObject memory happens only on the **game thread** (via a game-thread hook such as ProcessEvent, from Phase 3).
- **Read-only** sampling from other threads (the `game/player.cpp` sampler) is allowed, but only through guarded reads (`ue/mem.h`, `core/safe_read.h`) and only after `objects::IsValid()` checks.
- **Never let a read fault.** The game's own first-chance exception handler turns any access violation into "Fatal error!", even inside `__try`, so SEH alone is not enough. `core::SafeCopy` checks pages with VirtualQuery first and keeps `__try` as a second layer. Never dereference game pointers directly.
- For RE work, prefer the external, crash-proof inspector `tools/recon/live.py` (ReadProcessMemory) over rebuild-and-restart loops.
- Network I/O runs on its own thread, and the threads talk through queues.
- Fail soft: if a signature or hook fails, log it, show it in the overlay, and disable the dependent feature. Never crash the game.
- Read raw game memory defensively (`IsBadReadPtr` is banned; use SEH-wrapped readers in `core/safe_read.h`).

## Workflow
- Phases are in PLAN.md. Finish and report a phase before starting the next one, and update PLAN.md's findings and open questions as facts are verified.
- Manual steps for the user (Cheat Engine, in-game checks) are written as exact numbered steps, and then you wait for the result.
- The user has approved Claude launching the game for test runs (2026-12-11). Still close only game instances Claude started.
- Two copies of the game on one PC (0.11.2, docs/two_copies.md): `scripts\second_copy.ps1 -Window 960x540@0,40 -NoWait` starts a copy with the game's own `-AllowMultipleInstances`; copy 2 reads `InfiniteTogether.2.cmd` and writes `InfiniteTogether.2.log`. Bring copy 1 into the hub BEFORE starting copy 2, and never press Enter on a "Failed to Load Game ... overwriting saved data?" box (Esc, then restart that copy). Check which game window has the focus before every key. End with `second_copy.ps1 -Restore`.
- Test-driving tips: hold F8 for about 0.3 s, because the overlay polls the key once per frame and instant taps are missed. Click into the game window first so it has keyboard focus. Dismiss 2K/promo pop-ups with Esc ("Maybe Later"); never opt in. When driving through desktop control: overlay buttons need a tiny click-drag (a plain click is not seen by ImGui), game menus need the keyboard, and the app to request is `BioShockInfinite.exe`. `tools/recon/track.py <ActorName> <seconds>` measures how evenly an actor moves.
