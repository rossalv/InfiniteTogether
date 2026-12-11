# AGENTS.md: for any AI coding agent (Codex, Claude, others)

Read these first; they hold every rule and fact for this project:
1. **`CLAUDE.md`**: hard rules (never modify game files, offline only, no hardcoded
   addresses, game-thread-only writes, fault-free reads), build steps, layout and code style.
   These rules apply to every agent, not only Claude.
2. **`PLAN.md`**: verified findings, the phase roadmap with progress, and the open bugs.
   *§5 Phase 4* and *§6 Open questions 7–9* say where work stands right now.
3. `docs/signatures.md`, `docs/offsets.md`: every signature and offset, and how each was found.

## How the user likes to work
- Do it right rather than cheap. Don't cut corners to save tokens or time.
- Installing dev tools this project needs is pre-approved.
- Launching the game for test runs is approved. Close only game instances you started
  (by PID), never the user's own.
- Ask before running multi-agent or parallel-agent workflows. You may recommend one in a
  sentence, with a rough cost.
- Finish a step, update PLAN.md (findings and open questions), commit, then report in
  plain language. Manual steps for the user are written as exact numbered steps.
- The repo is local-only (no remote). Commit on `main` unless asked otherwise.

## Useful tools in the repo
- `tools/recon/live.py`: external, crash-proof, read-only inspector (ReadProcessMemory) of the
  running game. `python -I tools/recon/live.py props =Full.Object.Path` prints an object's
  reflected fields. Prefer this over rebuild-and-restart loops.
- `tools/recon/natives.py`: lists UFunctions with their native index. Numbered natives
  (iNative > 0) **cannot** be called through ProcessEvent.
- `tools/recon/structs.py`: prints the fields of script structs and function parameters.
- `tools/recon/attach_scan.py`: lists XActorAttachment actors (heads etc.) with mesh and owner.
- Object and class dumps (`ObjectDump.txt`, `ClassDump.txt`, `NameDump.txt`) are written
  next to the DLL in the game folder by the overlay's Player tab > Dump buttons.
- `scripts/install.ps1` builds-to-game install, `scripts/package.ps1` makes the zip for a
  second PC, and `tools/fakepeer` is a fake network peer for net tests.
