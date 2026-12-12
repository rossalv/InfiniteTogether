# InfiniteTogether — 2-player co-op for BioShock Infinite: Legacy Edition

Long-term reverse-engineering project. Host-authoritative co-op, modelled on
"BioShock Together" (BioShock Remastered). The first playable milestone is the
**Clash in the Clouds** arena DLC (`DLC\DLCA`), not the main campaign.

---

## 1. Phase 0 findings (verified on disk, 2026-12-11)

### Install
| Item | Value |
|---|---|
| Path | `C:\Program Files (x86)\Steam\steamapps\common\BioShock Infinite` |
| Steam app / build | 8870, buildid **26635214** ("BioShock Infinite: Legacy Edition") |
| Exe | `Binaries\Win32\BioShockInfinite.exe`, 20,787,480 bytes |
| **SHA-256** | `BFE69D104A1D83CB25EEE33155D31F57321D0CDDFB6E6DEFCDC533488CA876C4` |
| Version.ini | Branch=Master, Config=Shipping, **Changelist=29795**, BuildTime "Thu Nov 12 19:43:41 PST 2026" |
| PE timestamp | 2026-11-13 03:00:22 UTC |
| Build tag (`.2k` section) | `2K_2E7D4BC7008BC63E82A220C9500EAE67.20261113_034344_6717148` |
| PDB path | `L:\jenkins\workspace\Bioshock3_CI_Nightly\Binaries\Win32\ShippingPC-XGame.pdb` (no PDB shipped) |

### Bitness and toolchain
- **Still 32-bit.** Machine `0x14C` (x86), PE32, ImageBase `0x400000`, Large Address Aware.
- **ASLR is on** (`DYNAMIC_BASE`) and so is NX. CFG is *not* enabled: there is a `.gfids` section, but the `GUARD_CF` flag is off. Every address must be taken relative to the module base. Never hardcode VAs.
- **Rebuilt with a modern MSVC** (linker 14.x, imports `MSVCP140`/`VCRUNTIME140`/UCRT). The 2013 build used an older CRT, so code generation differs throughout. **Every pre-2026 offset and byte pattern should be treated as invalid.**
- ⇒ Our DLL is **Win32 (x86)**, built with MSVC v143, `/MT`.

### Rendering
- `d3d9.dll` is imported statically (`Direct3DCreate9`, `D3DPERF_*`).
- `d3d11.dll` (`D3D11CreateDevice`) and `dxgi.dll` (`CreateDXGIFactory/1`) are **delay-loaded**.
- `BaseEngine.ini`: `AllowD3D10=True`, `AllowD3D11=True`. On modern hardware the **DX11 path is the expected renderer**, and DX9 is the fallback.
- ⇒ Hook `IDXGISwapChain::Present` (vtable index 8) using a dummy device and swapchain. Add a D3D9 `EndScene`/`Present` fallback later, only if needed.

### Proxy DLL choice
Static imports that load from the game folder and are not KnownDLLs:
`DINPUT8.dll` (only `DirectInput8Create`), `XINPUT1_3.dll` (ordinals 2, 3), `d3d9.dll`, `d3dx9_43`, `d3dx11_43`.
- **Chosen: `dinput8.dll`.** It has one trivial export, loads at process start before the engine initializes, and is the de facto standard.
  - Conflict risk: ReShade and Ultimate ASI Loader may also want `dinput8.dll`. Mitigation: if `dinput8_chain.dll` exists, forward to it; otherwise forward to the system `dinput8.dll`.
- Install = copy one file into `Binaries\Win32`. Uninstall = delete it. **No original file is modified.**

### Other DLLs and online code
- `Binaries\Win32`: Apex/APEX Clothing, PhysX3, binkw32, nvtt, steam_api, steamclient. **No new 2K/telemetry DLL ships.**
- `2kLauncherRemoved.txt`: the **2K Launcher was removed** in Legacy Edition. The game exe is launched directly.
- The 2K services SDK ("2kcoretech", 2K Account linking, MQTT push, telemetry) is **statically linked into the exe**. This shows in strings such as `Link 2K Account button` and `TelemetryDNAInterface::*`, and in imports from `WS2_32`, `CRYPT32` and `ADVAPI32 Crypt*`. Per the rules, we **do not hook, patch, read or call any of it**.
- **Injection detection:** I found no evidence of anti-tamper. The `.2k` section is only a 4 KB build watermark. The only debug-related import is `IsDebuggerPresent`, the stock UE3 crash path. There is no Toolhelp/EnumProcessModules usage and no integrity code in the imports. One string, `Incompatible anti-cheat`, sits in a block of 2K-SDK service error codes and looks like an error enum, not an active check. This is a static check only: runtime behaviour is confirmed in Phase 1, when the DLL first loads.

### Content and package layout
- Main game: `XGame\CookedPCConsole_FR\*.xxx` (1,396 packages) + `.tfc` texture caches + Wwise `.bnk/.pck` audio.
- **Package format is unchanged:** tag `0x9E2A83C1`, **version 727 / licensee 75**, the same as the original release. UModel and UE Explorer should still read them.
- Script packages (`Core.xxx`, `Engine.xxx`, `Startup.xxx`, and probably `XGame.xxx` and others) are **fully compressed**: the header is followed by block size `0x20000`. Decompress them before decompiling.
- DLCs: `DLC\DLCA` = **Clash in the Clouds** (`DLCName="DLCA"`, `FirstMapName="DLCA_Master_P"`, SteamAppID 214930; maps `DLCA_HUB_P`, `DLCA_BW_P` Boardwalk, `DLCA_EMP_P` Emporia, `DLCA_TWN_P` Town, `DLCA_ZEP_P` Zeppelin, plus 15 wave packages each). `DLCB`/`DLCC` = Burial at Sea 1/2.
- The exe still contains UnrealScript native-thunk names such as `AXPawnexec…` and `UXAIBehavior…`, plus leftover MP strings (`MPSuccessfulSubstantiation…`). These are useful anchors.

### Steam beta branch
**None.** Properties → Betas lists no branches (user-verified 2026-12-11).
**Decision:** target Legacy Edition build 26635214.

---

### Phase 1 runtime results (2026-12-11, user-tested in main menu)
- ✔ The proxy loads, the hash check passes, the D3D11 Present/ResizeBuffers hooks work, and the F8 overlay works. No warnings or errors.
- **The renderer is D3D11** (d3d9.dll is loaded too, but unused for presenting). The backbuffer is 1920x1080, format 28 (`R8G8B8A8_UNORM`), windowed, 1 buffer.
- **ASLR confirmed:** the exe was loaded at `0x00030000`, not its preferred `0x400000`.
- **Threads:** the init thread, the game thread (calls `DirectInput8Create` with version 0x800), and the render thread (calls Present) are all different. UObject work must be marshalled to the game thread.
- The game uses DirectInput8, so the wrapper planned in open question 5 is viable for blocking input while the overlay is open.

### Phase 2 runtime results (2026-12-11, test-driven by Claude via desktop control)
- ✔ GNames and GObjects are found by byte signature (the structural scan remains as a fallback), and the UObject, UStruct and UProperty layouts self-calibrate. Values are in `docs/offsets.md`.
- ✔ Live in Clash in the Clouds: map `DLCA_Master_P`, controller `XPlayerControllerSPChallenge`, pawn `XHuman`. Position and yaw update live while walking and turning. XHealth/XHealthMax read 1600/1600.
- ✔ The dumps work: NameDump (62k), ObjectDump (~82k), ClassDump (3,110 classes with property offsets).
- **The game turns ANY access violation into a fatal error,** even inside our `__try`, because its own first-chance handler runs first. All game-memory reads must be pre-validated (`core::IsReadable` uses VirtualQuery). SEH is not a safety net here.
- **The UObject is only 0x28 bytes, and Actor has no script `Location`.** The engine exposes `XPrivateLocalLocation`/`Rotation` instead, which are probably relative to the floating section the actor rides on. This matters for Phase 3/4: positions must be synced together with the section/base they are relative to.
- External read-only inspection with `tools/recon/live.py` (ReadProcessMemory) is crash-proof and avoids game restarts. Use it for future RE.
- Not yet verified: a health change under damage (needs combat), and controller view pitch.

### Phase 3 progress (resume here)
- [x] Step 1 – game-thread hook: `src/game/game_thread.cpp` hooks `UObject::ProcessEvent`, found by behaviour (no RTTI): the UObject vtable slot that calls the stack probe, ends with `ret 0Ch` and is overridden by an AActor function that calls it. CL 29795: slot 31, RVA 0x27A920 (`tools/recon/find_processevent.py`). `gt::Post()` runs tasks on the game thread after the outermost ProcessEvent returns.
- [x] Step 2 – ultracode review (3 reviewers + 1 skeptic): 5 findings confirmed and fixed. The game thread is now the owner of the game window, not "first caller". Tasks drain once per frame after the outermost `PlayerInput`/`PlayerTick` (measured at runtime, 60/s at 60 fps), not at any depth-0 call. The call counter is a single-writer 32-bit counter. A failure while Engine.u is still loading is retried. The queue is capped at 1024. The derivation is in signatures.md. Verified live in the menu and after loading Clash in the Clouds: tasks run on the game thread, 0 calls from other threads.
  - Lesson: the log may lag a little behind; don't diagnose a "hang" from the log alone (the process can be checked with `tools/recon/live.py`).
- [x] Step 3 – `src/net` (static lib `itnet`, game-independent): ENet v1.3.18 on its own Win32 thread (not std::thread, which would `terminate` at game exit). Protocol v1 (`net/protocol.h`): field-by-field encoding with bounds-checked decoding. Both sides send Hello (protocol version + exe SHA-256), and either side rejects with a reason. State goes at 20 Hz, unreliable sequenced on channel 1 (map, base, location, rotation, health). Exactly one remote player; a third gets "session full". The connect attempt gives up after about 7.5 s, and a silent peer is dropped after about 8 s.
- [x] Step 4a – `tools/fakepeer` (built as `build/Release/fakepeer.exe`): `fakepeer host [port] [--bind 127.0.0.1]` / `fakepeer join <ip> [port]`, walks a circle in the CitC hub; `--hash` fakes a different exe. Verified on loopback: normal session (20 Hz, 1 ms), exe mismatch rejected on both sides, nobody listening → error after ~7.5 s, session full, host leaving → joiner notices.
- [x] Step 4b – wired into the DLL (v0.3.0). `net::Start` runs in the init thread with the mod version + exe hash; net logs go to InfiniteTogether.log as `[net]`. The sampler feeds `SetLocalState` at its 10 Hz (map, Actor.Base name, location, rotation, XHealth/XHealthMax; non-finite floats zeroed); the net thread still sends at 20 Hz. Overlay **Net** tab: Host / Join (IP or name, port), Disconnect, state + detail, peer + mod version, ping, packet counts, the other player's live data (+ distance when on the same map/base), and this PC's IPv4 addresses (`net::LocalIPv4`, iphlpapi) with a 100.64.0.0/10 address highlighted green; a Tailscale adapter without one is flagged yellow. Verified 2026-12-11 in the menu against `fakepeer host 7777 --bind 127.0.0.1` (no firewall prompt): Join → Connected, ping 3 ms, 20 Hz both ways, the peer's position/yaw update live; Disconnect → Idle, re-Join → Connected; killing the peer → "timed out" error after ~8 s; fakepeer with `--hash 000…` → rejected on both sides with the exe-mismatch reason.
  - Found: on this PC the Tailscale adapter only has 169.254.x (Tailscale not signed in/connected). It must show a 100.x address before the internet test.
  - Not yet verified: hosting from the game (needs the firewall prompt), our own Actor.Base value while standing on a moving platform, and the yellow Tailscale hint (added after the test run; builds clean).
- [ ] Step 5 – package for the second PC; final test with two games: LAN first, then over Tailscale (host's 100.x address or MagicDNS name; no port forwarding).
  - [x] 5a – packaging: `scripts/package.ps1` → `dist/InfiniteTogether-<ver>.zip` (DLL + PDB, install/uninstall/firewall scripts, double-click `Install.cmd` / `Uninstall.cmd` / `Firewall.cmd`, player `README.txt`). The scripts find the game in any Steam library (registry + `libraryfolders.vdf`, read as UTF-8). Install is crash-safe: the manifest is written before a foreign `dinput8.dll` is moved, an interrupted install resumes as chained, and an ambiguous folder is refused untouched. The overlay remembers the last Join address/port in `InfiniteTogether.ini` (in the uninstall manifest).
  - [x] 5b – ultracode review of 4b + 5a (4 reviewers, 2 skeptics per finding): 13 of 15 findings confirmed, 9 distinct, all fixed:
    - **Crash risk (pre-existing since Phase 1):** ImGui input was fed on the game thread (WndProc) while the render thread ran NewFrame. That is a heap race, and typing in the Join field made it a required path. Fix: one lock around both. It must be a **recursive** mutex: the backend's `ReleaseCapture()` makes Windows send `WM_CAPTURECHANGED` back into HkWndProc on the same thread, and a plain `std::mutex` aborted the game (0xC0000409 in Steam's crashhandler.dll). That crash was caught by the in-game retest, not by the review.
    - firewall.ps1: Windows' Block rules for the exe (from a Cancelled or Private-only prompt) beat any Allow rule. It now disables them, records their names in its own rule's description, and `-Remove` re-enables exactly those. It elevates itself; `Firewall.cmd` added.
    - net: "looking up <name>..." phase during name resolution; only the newest queued command runs (absorbs double clicks); a host that rejected a player returns to Hosting with the reason in the detail text; Disconnect is enabled in every non-Idle state.
    - Address list: green only for a 100.64/10 address on an adapter named/described "Tailscale"; a 100.64/10 address on another adapter is flagged as carrier NAT; 169.254 greyed. Two adapters on one subnet: `GetBestRoute2` finds the source Windows would answer from (ENet ignores replies from another address), and the other address is greyed with "give <that one>".
    - Player README: commands that work under the default execution policy (`Install.cmd -GameDir ...`, `Firewall.cmd`), unblocking the zip, "the firewall prompt may not appear", and a timeout checklist in likely order.
  - [x] 5c – verified 2026-12-11. In game: typing and clicking in the overlay (no crash); Join with spaces around the address (trimmed); Join `localhost` (name lookup); Disconnect → Join; the **game hosting** on all interfaces with fakepeer joining (no firewall prompt on this PC: Steam pre-created Allow rules for all profiles); a hash-mismatched joiner rejected while the host stays Hosting with the reason; a correct joiner accepted afterwards; ini remembered; the Tailscale-down hint. Scripts on a fake game folder under Windows PowerShell 5.1: 15/15 checks (plain and chained install, re-install, exact restore, interrupted install, ambiguous refusal, `.cmd` with spaces/parentheses, library discovery).
  - `Firewall.cmd` verified 2026-12-11 with the user's OK: self-elevates (UAC), adds the rule (inbound, Allow, UDP 7777, program = game exe, all profiles); `-Remove` deletes it and leaves Steam's own rules untouched. Its block-rule path (disable + re-enable) did not run: this PC has no Block rules for the game.
  - Not verified: the "answers from another address" case (needs a PC with two adapters on one subnet); the real two-PC sessions (5d).
  - [x] 5d – two-PC test by the user over the **internet via Tailscale: PASS (2026-12-11)**, package build `3D82B911…` on both PCs.
    - This PC (100.x.y.z, host, Tailscale) was one end; the other PC came from 100.x.y.z, joiner.
    - Net tab: Connected, ping 66 ms, state packets sent 225 / received 223, newest state 32 ms old. The other side's map (XEntry_P, title menu) showed up live.
    - Not tested: LAN on its own. It's the same code path, and Tailscale was the harder case.
    - Tailscale is shared through the admin console: Machines > ⋯ > Share.

### Phase 4 progress (resume here)
Goal: a visible puppet for the other player on each PC, moving smoothly in the CitC hub.
- [x] Step 1 – calling UnrealScript from our code: `game/call.{h,cpp}`. `Describe("Pkg.Class.Func")` reflects the UFunction's children (params + offsets); `Params` sets/gets them by name; `Invoke` runs the ORIGINAL ProcessEvent on the game thread only, after `IsValid` checks; FString/TArray params are refused. Verified 2026-12-11 at the menu: `PC.IsLocalPlayerController()` = 1, `PC.IsBasedOn(PC)` = 1, `IsBasedOn(None)` = 0.
  - **Numbered natives (`native(N)`, e.g. `Core.Object.Abs`) cannot be called this way**: they read their parameters from the bytecode stream, not the ProcessEvent buffer (Abs(-2.5) returned 0). Unnumbered natives and script functions work. Since step 2, `Describe` reads iNative from the UFunction header (docs/offsets.md) and `Invoke` refuses numbered natives; verified for Abs (186) and Destroy (279).
  - Infinite's `Actor.Spawn` (reflected): `SpawnClass@0, SpawnOwner@4, SpawnTag@8 (FName), SpawnLocation@0x10, SpawnRotation@0x1C, ActorTemplate@0x28, bNoCollisionFail@0x2C, FloatingSectionIndex@0x30 (Irrational addition), ReturnValue@0x34`.
  - Observation: the drain point measured 364 depth-0 PlayerInput calls/s once at the menu (60/s before). The menu probably runs uncapped; re-check the rate in game before relying on "once per frame" for puppet updates.
- [x] Step 2 – test puppet (`game/puppet.{h,cpp}`, overlay Player tab: Spawn / Nudge / Remove). Verified 2026-12-11 in the CitC hub:
  - `Actor.Spawn(Engine.SkeletalMeshActorSpawnable, loc, rot, bNoCollisionFail, FloatingSectionIndex)` called on the PlayerController, then `SkeletalMeshComponent.SetSkeletalMesh(Costume_Male_Continental.ContinentalSoldier_Body)`: a visible soldier body 200 units in front, facing the player. Feet on the floor after subtracting the pawn's `CylinderComponent.CollisionHeight` (130).
  - **Infinite has no callable SetLocation/SetRotation**: they are renamed `XSetLocal{Location,Rotation}AndMoveActor` but still numbered natives (267/299). The unnumbered `XSetFloating{Location,Rotation}AndMoveActor` work (+100 X and +90° yaw verified on screen and in memory). Also unnumbered: `SetRelativeLocation/Rotation`, `MoveToFloatingSection`, `SetHidden`, `XGet{Local,Floating,World}{Location,Rotation}`.
  - In the hub (floating section 0) private/local/floating/world locations are identical for the player and the puppet. They will differ on floating islands; the puppet code must convert using the getters when sections ≠ 0 (step 4).
  - Removal: `Actor.Destroy` is numbered (279), so Remove writes `LifeSpan = 0.001` on the game thread and the engine destroys the actor itself next tick. Verified.
  - Map change (Exit to Main Menu with the puppet alive): the sampler noticed "actor gone" and cleared state, no crash. The actor is re-validated (GObjects entry + class) before every use.
  - **Fixed open question 5 (input):** the game reads mouse and keyboard via DirectInput `GetDeviceData` (it creates two mouse devices and reads the first). `ui/input_block.cpp` hooks `IDirectInput8::CreateDevice` from our proxy, then `GetDeviceState/GetDeviceData`, and returns no input for the system mouse/keyboard while the overlay is open. Verified: large mouse moves over the overlay no longer turn the camera.
- [x] Step 3 – puppet representation (settled 2026-12-11: two inert mesh actors, see "Final design" at the end of this step). Recon done (CitC hub ObjectDump, 2026-12-11): the player pawn's `Mesh` has **no SkeletalMesh** (Booker is first-person only). Loaded full-body candidates in the hub: `Costume_Male_Continental.ContinentalSoldier_Body`, `DLCA_Toasty.DLCA_MaleBody_Toasty` + `DLCA_MaleHead_Toasty` (a matching head), `SP_TownCenter.Chump*` bodies, `Patriot.AlphaPatriotClean`, `Elizabeth_Corset.Elizabeth_Corset_6Emporia_RIG`. Bodies and heads are separate meshes, so a full person needs a second (head) component, and the body stands in its bind pose until it gets an AnimTree/AnimSets. Options to decide: (a) SkeletalMeshActor + attached head component + animations copied from an NPC archetype (`Arc_XAIBase.XAI_HumanBase_Pawn`); (b) spawn a real XAI pawn from an archetype (animated, but AI and combat systems must be suppressed); (c) keep a simple marker until Phase 5.
  - **Decision (user, 2026-12-11): controller-less NPC pawn**, with (a) as the fallback. (a) alone cannot walk: Infinite animates people with Morpheme networks driven by XPawn state (`XSkeletalMeshComponent.AnimTreeTemplate` = `GenCharacters_Network`, MorphemeAnimSets), which a plain mesh actor lacks.
  - **Verified in the CitC hub:**
    - **Spawn:** `Actor.Spawn` with `ActorTemplate = DLCA_Arc_Melee.DLCA_Melee_Pawn` (SpawnClass = the template's class, XHuman) gives an XHuman with **controller none** and physics 1 (walking). No AI runs, nothing attacks.
    - **Look:** `SetSkeletalMesh(DLCA_Toasty.DLCA_MaleBody_Toasty)` on `Pawn.Mesh`, then a head. For the head, write our instance's `XPawn.AttachmentSetArchetype = DLCA_Arc_XActorAttachments.DLCA_MaleHead_Toasty_SET` and call `XPawn.OnRestoreAttachmentsForDeadPawn` (unnumbered, 0 params). The result is a full character with a head, playing its **idle animation**.
    - **Nudge, Remove, map change:** all pass. The head attachment actor is destroyed together with the pawn: no `XActorAttachment` is left in the level afterwards.
  - **Open: the walk animation.** Moving the pawn each frame with `XSetFloatingLocationAndMoveActor` moves it smoothly, but it **glides**: the legs don't walk.
    - Setting `Acceleration` and letting walking physics move it moves it **0 units** without a controller.
    - We write `Velocity` every frame, but it reads back 0 before the animation sees it (physics resets it), so `XPawn.SpeedBlendWeightParams.SpeedCPLastSetValue` stays 0.
    - Writing the cut-multiplayer field `XPawn.ReplicatedAnimatedSpeed` (`bUseAnimatedSpeedOverride` bit 0 at +0, `AnimatedSpeedOverride` float at +4) gave SpeedCP 200 in one run and 0 in another, with `CurrentSpeedWeight` 0 in both, and it still glided.
    - Leads to try next:
      - `Physics` = PHYS_None (0) or PHYS_Interpolating, so that our Velocity survives;
      - `bIsInControlOfMovement`;
      - setting `Role` / `RemoteRole` the way a replicated proxy would have them;
      - the Kismet-facing `XPawn.OnSetMovementType` / `OnSoftMoveAI`;
      - reading the player pawn's own SpeedBlendWeightParams while it walks, as a reference.
    - Test tools: the overlay buttons Walk / Walk+speed (`puppet::RequestWalkTest`) place the puppet 500 units ahead of the view and walk it right and back for 4 s. They log `walk probe` lines with SpeedCP, SpeedWeight, Velocity and post-physics velocity.
  - **Controller experiment failed on spawn (2026-12-11).** SpawnDefaultController created AIController_0 with walking physics 1, then the game thread faulted at +0x7D4CD5 accessing 0x234 before any input. Walk (accel) was unreachable. Retain the original procedure here for a future properly initialized controller: these tools are committed but not tested in the game yet, so not in the package. `SpawnSpec.controller` (overlay "with controller") calls `Pawn.SpawnDefaultController`, which gives the puppet its template's plain `Engine.AIController`. Then "Walk (accel)" only writes `Acceleration` (scaled to `AccelRate`) and lets walking physics move the puppet, like player input. "Probe me" logs the player's own animation inputs for 4 s, as a reference. Remove also expires the controller. To run it: spawn with the box ticked, then check the log for whether SpawnDefaultController is callable, whether any AI behaviour starts, and whether Walk (accel) moves the puppet with legs walking.
  - **Final design (2026-12-11): two inert mesh actors, no pawn.** The controllerless XHuman crashes the game whenever a shot is fired near it (Q7), and the controller variant crashes on spawn, so the puppet is now two `Engine.SkeletalMeshActorSpawnable` actors: body `DLCA_Toasty.DLCA_MaleBody_Toasty` and head `DLCA_Toasty.DLCA_MaleHead_Toasty`. Collision off (`SetCollisionType(COLLIDE_NoCollision)`, `SetTraceBlocking(false,false)`, `bProjTarget`/`bBlocksBullets` cleared by reflection). The pawn/controller/walk-probe code is gone from `game/puppet.cpp`.
    - **Head placement:** game heads sit on the body mesh's socket `HeadRIGsocket` (bone `GenericHumanNeck`, relative rotation pitch −16384). `SkeletalMeshComponent.SetParentAnimComponent` on the head did **not** work (set correctly, head stayed at the feet), and `Actor.SetBase` is numbered native 298. So `FitHead` reads the socket once (`GetSocketByName`, `GetBoneLocation`, `GetBoneQuaternion`), stores the offset in body space (229.3 units up, −4 forward), and `Move` places the head actor itself on every move. Retried for up to 120 frames after spawn until the mesh has bones.
    - **Verified in the CitC hub (CL 29795):** body + head visible, head on the neck facing forward; Nudge moves both; shots fired at and near the puppet (5 in total, ammo counted down): **no crash**, no exception records; Exit to Main Menu with the puppet alive: "actor gone", no crash.
    - ~~Not done: animation.~~ Done 2026-12-11, see "Animated body" below.
  - **Animated body (2026-12-11): walk/run/sprint clips on a plain mesh actor, no pawn.** The game itself plays Morpheme clips on non-pawn crowd actors through ordinary UE3 AnimTrees, so the body no longer needs XPawn state:
    - **Body = `Actor.Spawn(XReactiveSkeletalMeshActor, ActorTemplate = Arc_ActorBase.XIdleActor)`** (the hub's idle-NPC archetype). Its `SkeletalMeshComponent` (an XSkeletalMeshComponent) comes with `AnimTreeTemplate = GenMale_AnimTrees.Idle_Base_AT`: root BlendPerBone `IsTalking`, child node `Idle` = `AnimNodeMorphemeSequence`. Its `AnimSets` array has 6 slots (2 face sets, 4 empty); the spawn gives us the engine's own copy, so we write `GenMale_Unarmed_Animations.GenMale_UA_Locomotion_AnimSet` (76 clips) into the first empty slot, with no allocation of our own. Then `SetSkeletalMesh(DLCA_MaleBody_Toasty)`, collision off as before, head actor as before. Template and set are looked up per spawn (never cached across maps); if either is missing the inert `SkeletalMeshActorSpawnable` body is used and the log says "not animated".
    - **Clips** (all `_untitled`): `IdleBase` 3.0 s, `WalkFwd` 1.13 s, `RunFwd` 0.6 s, `SprintFwd` 0.6 s. Driven through unnumbered natives only: `SkeletalMeshComponent.FindAnimNode('Idle')` (checked IsA AnimNodeSequence), `AnimNodeSequence.SetAnim`, `PlayAnim(bLoop, Rate, StartTime)`, `SetRootBoneAxisOption(RBA_Discard, RBA_Discard, RBA_Default)` (clips stay in place; we move the actor). Field writes: `Rate` (+0xA4) each frame.
    - **Gait choice (`Animate`, game thread, per frame):** ground speed = EMA (τ 0.12 s) of the actor's own frame-to-frame motion; idle below 25/45 u/s (hysteresis), walk/run/sprint split at the midpoints between clip speeds (±3 %). Play rate = speed / clip speed, clamped 0.5–1.8. Changing between moving clips keeps the stride phase. While moving, the body faces its direction of travel (only forward clips), easing over ~6 frames; standing, it faces where the other player looks.
    - **Clip ground speeds (foot probe, overlay "Foot probe (log)"):** measured from the planted foot's speed in component space (`GetBoneLocation(.., Space=1)`) divided by play rate: **walk ~185, run ~420, sprint ~580 u/s** (defaults now; tunable in the overlay "Clip speeds"). The pelvis stays within 5 units horizontally, so root motion really is discarded. Body bone 0 is `GenMaleRoot`. For reference, the player's own pawn moves at ~570 u/s (median, strafing).
    - **Head:** placed every move from the animated `HeadRIGsocket` bone transform (`GetBoneLocation`/`GetBoneQuaternion` composed with the socket's relative transform), so it follows the neck through the stride; fallback is the stored offset.
    - **Verified in the CitC hub vs `fakepeer --tour`** (stand 2 s, walk 180 u/s, stand, run 450 u/s, stand, sprint a 400-unit circle at 750 u/s): screenshots show natural idle, walking, running and sprinting strides with arm swing, facing the direction of travel, head on the neck. 8 pistol shots along its path: no crash, no exception records. Restart Checkpoint while connected: "actor gone", new animated puppet spawned 2.6 s later. Test puppet Walk at 150 and 445 u/s: walk and run clips.
    - **Limits:** no backwards/strafe clips are used (the body turns instead); no turn-in-place, start/stop transitions or blending between clips (a hard switch with phase kept); no foot IK on slopes or stairs; the puppet passes through walls (it follows the other player's real path, so only visible when interpolation cuts corners). Candidates if needed: `GenMale_ME_Locomotion_AnimSet` has WalkBwd/RunBwd; the BlendPerBone root could carry a second sequence for cross-fades.
    - Identity (Q8): every actor we hold is an `ActorRef` = pointer + GObjects index + FName (index and number) + class + `bDeleteMe`, all re-checked before each use. Walk test: one at a time, generation counter + puppet serial. Verified: Walk clicked 3 times in 2 s, the log shows walks #2–#4 starting and only #4 ending (241 frames, one step per frame).
- [x] Step 4 – drive it from net state (done 2026-12-11, verified against fakepeer on loopback; **two-PC retest still to do**, and both PCs need the 0.4.0 package or later because the protocol changed; 0.4.1 adds the animated body).
  - **Protocol v2:** `State` gained `int32 section` (FloatingSectionIndex) and `uint32 time_ms` (sender's clock, `net::NowMs()`). Version 1 peers are refused at the handshake. The sampler now runs at 20 Hz (50 ms).
  - **Smoothing (`game/interp.h`, unit test `interp`):** snapshot interpolation on the sender's timeline, shown 100 ms in the past; clock offset by min-filter (drifts up slowly only when samples arrive ≥64 ms late); up to 100 ms extrapolation when a packet is late; a 2 s gap or a jump faster than 6000 u/s snaps instead of sliding; yaw takes the shortest arc.
  - **Per-frame drive:** `gt::SetFrameCallback` runs `puppet::Frame` once per game frame at the PlayerInput drain point. It pushes any new network sample, samples the track and moves body + head.
  - **Lifecycle:** the puppet spawns by itself when connected, both players are in `DLCA_Master_P`, and the overlay box "Show the other player" is ticked (saved as `[Puppet] ShowOtherPlayer` in InfiniteTogether.ini). It is removed after 3 s without state, on disconnect, when either player leaves the hub map, or when the box is unticked; it comes back by itself (1 s retry).
  - **Measured (fakepeer circling at 760 u/s, track.py reading the actor from outside):** 59.8 poses/s, mean step 12.77 units, sd 2.21, max 27.5, 0 uneven steps; feet at z 5250.5 (pawn 5380.5 − 130), head on the same path. Peer stopped → puppet removed about 3 s later. Exit to menu and back into the hub while connected → puppet #3 spawned by itself 1 s after the controller appeared. 3 shots with the net puppet circling: no crash.
  - **Open after step 4:**
    - Only floating section 0 is handled (the whole hub). The section is sent but not yet applied (`MoveToFloatingSection` + floating coordinates) — needed for arenas with moving islands.
    - ~~No walk animation~~ — done (step 3, "Animated body"). Not yet seen on two PCs.
    - The puppet copies position and yaw only: no pitch, crouch, weapon.
    - The net State health field shows 800/1600 instead of health/shield-like values: the stat loop lets `Health` override `XHealth`. Cosmetic until Phase 5.
    - The first `puppet::Resolve()` stalls the sampler thread for about 2 s (reflection lookups with logging).

### Phase 5 progress (resume here)
Goal: both players can fight one Clash in the Clouds wave together (host-authoritative). Tested against `tools/fakepeer` first; the second PC is only sometimes available.
- [x] Step 0 – recon tools (committed f8c3ad7): `InfiniteTogether.cmd` dev commands (`trace`, `trace stop`, `watch`, `call`, `set`, `get`, `list`; only with `[Dev] Commands=1` in the ini), `gt::AddEventHook` (run or skip a UFunction by name on the game thread), `tools/recon/funcs.py` (UFunctions by name + params), `tools/recon/classes.py` (live objects by class), `tools/recon/combatrec.py` (every XPawn's controller, position, Health/XHealth/XShield at 10 Hz, from outside).
- [x] Step 1 – recon, 2026-12-12, CL 29795. The user played The Blue Ribbon wave 1 (pistol, then shotgun, 5 kills, took hits) while the tools recorded:
  - **Firing:** `XPlayerController.StartFireWeapon(FireModeNum)` → `XWeapon.StandardFire` → `XWeapon.GetAdjustedAim(StartFireLoc)` (script, twice), then `StopFireWeapon`, `XWeapon.OnFireSucceeded` / `OnEndFireSucceeded`. The bullet trace and the damage are native C++ and never pass through ProcessEvent. `XWeapon.StartFireTowardLoc(FireModeNum, TargetLocation)` exists (unnumbered native), the likely AI fire path.
  - **Damage:** only `XPawn.XHealth` (+0x25FC) and `XPawn.XShield` (+0x2604) change; `Pawn.Health` (+0x2AC) is a constant (player 800, enemies 560/380) and is not the real health. Wave-1 enemies: XHuman with `XAIController_N`, XHealth 294 or 540, no shield. Player in the arena: XHealth 1600 + XShield 400; the shield takes hits first (≈25–40 per hit) and regenerates ≈140/s after a ≈5 s delay. Pistol hits took 90–110 per shot; one shotgun hit 334.
  - **Death:** `XGameInfo.Killed(Killer, KilledPlayer, KilledPawn, DamageType)` runs through ProcessEvent at depth 0 for every kill (5/5 seen), with Killer = our PlayerController. The dead pawn's `Controller` becomes None in the same 100 ms sample in which XHealth hits 0. `Actor.OnActorDamaged`, `XPawn.KilledBy`/`XKilledBy`, `Controller.PawnDied` and `NotifyKilled` never appeared in ProcessEvent (native-to-native), so there is **no script damage event to hook**; hits must be detected by watching XHealth/XShield.
  - **Spawning (candidates, not yet traced; the full trace was lost when the game closed before it printed — hence `trace stop`):** `XAISpawningManager` (`OnAIDied` delegate, `HandleAIStatusChanged(Pawn, StatusChange)`), `XSeqAct_SpawnScriptedAI.OnAISpawned`, `XSeqAct_SpawnRadialAI.AISpawned`, `XSeqAct_InstancePattern` and `XPatternEvent_AIPawnSpawned` (waves are "patterns" instanced by Kismet), `XSeqAct_DespawnAI`, `XSeqAct_SetAIHealthPercentage`.
  - **AI suppression candidates:** `XPawn.FreezePawn(bEnabled)`, `XPawn.OnToggleAICanSeePawns/OnTogglePawnVisibilityToAllAI` (Kismet handlers, take the action object), `Controller.UnPossess`.
  - **Hub navigation:** arena entrances are the four `DLCA_*_Transition` levels' XReactiveStaticMeshActors along x≈49655 in the hub (BW −17021, ZEP −16721, TWN −17992, EMP −18262). `set pc XPrivateLocalRotation r:p,y,r` turns the camera (game thread write), useful for test driving.
  - **Online code seen and avoided:** `XGameInfoSPChallenge` has `StartLeaderboardSession`, `WriteOnlineStats`, `CreateLeaderboardSession`, `EndOnlineGame`. The mod must never call or hook these, and a co-op client must not post scores (see design).
  - **Arena entry (verified 2026-12-12):** the first arena (The O.P.S. Zeal, painting `DLCA_ZEP_Transition…XReactiveStaticMeshActor_3`) has no use prompt on a fresh save until the player has picked up a starter item in the hub. The user first thought it was the free vigor, then said it is the **shield upgrade on the desk**; on this PC the prompt appeared after taking Possession from the vigor stand (`DLCA_Hub_Game…XLootContainerKActor_0`, near (52248, −17293, 5380)), and later the same save could enter directly. Exact unlock condition unverified; on a fresh save take both. Then the painting says "Go to the OPS Zeal". The other three paintings are "Unlock … $250/$1000". Test route: teleport to the stand, hold F, teleport to (49790, −16721, 5380) facing yaw 32768, hold F; the arena loads in ≈20 s, then dismiss three tutorial boxes with Enter. `get pc ButtonUseTarget` shows what F would use.
- [x] Step 2 – protocol v3 design (below), reported; the user chose option A (real enemy copies, AI off).
- [x] Step 3 – protocol v3 messages + queues (068165f), fakepeer `--shoot <dmg> --every <ms>` (1b6138e).
- [x] Step 4 – host side (1b6138e), **verified in-game 2026-12-12** on The O.P.S. Zeal wave 1 vs `fakepeer --still --shoot 120 --every 1500`: the host announced all 5 enemies (3× `DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn` 294 hp, 2× `DLCA_Arc_Melee.DLCA_Melee_Pawn` 540 hp) with archetype + per-archetype order, streamed states, applied 22 hits (shield→health), and killed each through `XKilledBy` with the host's controller. The game treated them as real kills: death effect, kill bonuses in the score ("Stealth kill", "Double kill"), wave counter to 0, "Wave 1 over / return to airship". Hits after death are refused ("already dead"); the fakepeer saw all 5 deaths with killer = client. Side effect: kills without a weapon damage type satisfied that wave's Blue Ribbon ("Sky-line strikes only") — the client's real weapon damage type should be sent in `Hit` and passed to the kill (later).
- [x] Step 5 – client side (27e4824, 78a7b58), **verified in-game 2026-12-12 vs `fakepeer host --enemies "DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn:3,DLCA_Arc_Melee.DLCA_Melee_Pawn:2"`** (the game as client in The O.P.S. Zeal wave 1):
  - **AI off — what works:** `XPawn.FreezePawn(true)` stops the AI pawn in place (pose frozen); a frozen pawn can still be moved with `XSetFloatingLocationAndMoveActor` and still takes the player's damage (3 pistol shots 515→237, verified). But **a hit reaction unfreezes it** (a frozen melee soldier walked over and killed the player after being shot), and **frozen pistol soldiers keep firing**: `XWeapon.StandardFire` runs through ProcessEvent from `OnFireSucceeded` with the weapon's `Instigator` = the frozen pawn (46 calls in 12 s). So the client re-freezes every local enemy every 0.5 s and right after each detected hit, and skips `StandardFire` (event hook) for any weapon whose Instigator is a local enemy.
  - **AI off — what does not:** `Actor.SetTickIsDisabled(true)` on the XAIController: the pawns still moved 2000–11000 units in 35 s.
  - **Pairing:** host enemies (EnemySpawn: archetype + per-archetype order) are matched to local enemies of the same archetype, same order first, then any order. 4/5 paired at once, the 5th when the client's game spawned it 5 s later. A host enemy that dies before its local copy exists keeps waiting (2 min) and claims the copy when it spawns, which is then killed — otherwise the client's wave would never end. **Log-only result 2026-12-12, not seen on screen** (client joined the fake host in the hub; the host killed 4 enemies before the client used the ZEP painting by command): when the client's wave spawned (4 local enemies listed), 3 dead host enemies claimed their copies and `XKilledBy` was called on them and returned. The user, watching the game, reported it looked paused the whole time with nobody dead, so whether the arena really loaded and the copies visibly died is **unverified**; no screenshot was taken. Bug found in the same run, fixed after it (not re-run in-game): the 4th claimed a pawn killed one tick earlier (still in the local list, and its first owner's reservation had expired because the 3 s grace counted from the host death, not from the late pairing). Pairing now skips dead pawns, and the grace counts from the later of death and pairing.
  - **Drive:** a game-thread frame callback moves each paired pawn to the host position 100 ms in the past (linear between the two newest states, ≤25 % extrapolation) with `XSetFloating{Location,Rotation}AndMoveActor`.
  - **Hits:** each frame the paired pawn's XHealth/XShield is compared with the last known value; a drop is sent as `Hit`. Once the host acks the hit seq, the host's health is written back. A lethal local hit kills the pawn natively at once, so its remaining health is sent as one last Hit (verified: hit 120 → host 180; local kill → final hit 180 → host death "killed by the client" → our pawn was already dead). Host deaths kill the paired pawn through `XKilledBy(client controller)` (verified 4/4, the game counts them: kill bonus, wave counter).
  - **Wave:** with every copy dead the client's own wave ended by itself ("Wave 1 over", armory) — verified in the first run.
  - Overlay Player tab: one "Combat (host/client)" line with counts (paired, hits sent, deaths, shots blocked).
  - **Not verified yet (needs the second PC):** real host↔client traffic with real enemy movement (fakepeer's enemies walk circles; their positions were applied but smoothness was not measured), the client's real weapon hitting a moving copy, the "Prepare for battle" timing between two players, wave 2+.
  - **Test tooling added:** dev commands `god [off]`, `ai off <tick|freeze|both>` / `ai on`, `set` on BoolProperty bits, `console <cmd>` (PlayerController.ConsoleCommand; `call::InvokeWithStrings` allows FString inputs for dev use only). `console open DLCA_Master_P` at the title screen did nothing (no travel), so starting CitC still needs the menu keys. Using the painting works without keys: `call pc XCore.XPlayerController.StartUsingButtonUseTarget` then `Stop…`. Firing works the same way (`StartFireWeapon FireModeNum=0` / `StopFireWeapon`) but **not while a modal box ("Prepare for battle") is open**, and no script function was found that closes those boxes.
- [x] Step 6 – `docs/two_pc_test.md` (15-minute script incl. the Phase 4 puppet retest, shipped in the zip as TWO-PC-TEST.md), package 0.5.0. A full wave against fakepeer was run for the host side (step 4) and the client side (step 5) separately; **two players clearing a wave together is still to be seen on two PCs** (the Phase 5 exit criterion).

#### Phase 5 design (proposal, 2026-12-12)
**Principle:** the host's game is the only one where enemies think, take damage and die. The client sees copies of the host's enemies and reports its hits; the host applies them.

**Hits: client-side detection, host applies ("favour the shooter").** The client fires its own real weapon (own ammo, recoil, effects). Its shots hit its local copies of the enemies, and its own native damage code computes the damage (weapon upgrades, headshots, gear). Each frame the client compares every copy's XHealth/XShield with the last value the host sent; a drop is a hit: it sends `Hit{enemy, health_dmg, shield_dmg, seq}` and keeps showing the lowered value until the host's next state includes it. The host, on the game thread, re-validates the enemy, subtracts shield then health, and if health reaches 0 kills it through the game (`XPawn.XKilledBy` with the host's own controller as instigator, so score, loot and the wave counter stay the game's own). Damage numbers therefore come from the real game on the shooter's PC; the host only clamps them (≤ the enemy's max health per hit, ≤ 30 hits/s).

**Enemy copies on the client — two options:**
- **A (recommended): real enemy pawns made by the client's own game, with their brains switched off.** The client enters the same arena and wave; its own spawner makes real, fully-initialised enemies (so no "controller-less pawn" crash like Q7). The mod pairs each with a host enemy (by archetype + spawn order, host sends the list), freezes its AI (`FreezePawn`, perception toggles) and moves it to the host's position every frame. Hits, blood, hit reactions and death animations are the game's own. Extra local spawns are hidden and parked; missing ones are a desync to log.
- **B (fallback): mesh puppets like the player puppet.** Robust and already proven, but no hit reactions/attack animations, and the client's native damage cannot hit them, so damage would come from a per-weapon table instead of the game. Used only if A cannot be made stable.

**Messages (protocol v3; Hello refuses v2):**
| Message | Dir | Channel | Content |
|---|---|---|---|
| `EnemySpawn` | host→client | reliable | net id (u16), archetype path, spawn order, section, location, yaw |
| `EnemyState` | host→client | unreliable seq., 20 Hz, batched ≤40 per packet | net id, location, yaw, XHealth, XShield, flags (alive, aggro, crouch) |
| `EnemyDeath` | host→client | reliable | net id, killer (host/client), damage-type name |
| `WaveState` | host→client | reliable | arena, wave number, phase (intro, fighting, cleared), enemies left |
| `Fire` | client→host | unreliable | time, weapon name, fire mode (cosmetic: muzzle flash/sound on the host's puppet, later) |
| `Hit` | client→host | reliable | shot seq (u32), net id, health damage, shield damage, headshot flag |
| `HitAck` | host→client | in `EnemyState` | last applied hit seq per enemy |
Net ids are assigned by the host per pawn it sees (the Phase 4 `ActorRef` identity check), never reused within a map.

**Host side:** a game-thread hook on `XGameInfo.Killed` reports deaths; a per-frame scan (pawn list refreshed when `HandleAIStatusChanged`/`OnAISpawned` fire, or every second) sends state. No friendly fire: the client's stand-in on the host is the inert mesh puppet, which bullets already pass through.

**Client side:** wave spawning keeps running so pawns exist (option A), but AI is frozen and the client's own `XGameInfo.Killed`/wave-clear logic is gated: the client never ends a wave, awards loot or posts anything on its own. Score/leaderboard calls on the client are blocked by never reaching them (the client's wave is never "won" locally).

**Known gaps for Phase 5 (accepted, fixed in Phase 6):** host enemies only see and attack the host player, because the client's stand-in on the host is a mesh, not a pawn. So the client cannot be hurt yet. Making the stand-in targetable needs a working pawn (Q7). Vigors, Elizabeth, skylines, money and loot are host-only for now.

**Risks:** (1) pairing the client's own spawns with the host's (different random spawn points/types) — mitigated by teleporting each paired pawn to the host's position, but if the types differ the pairing must fall back to B; (2) `FreezePawn` may also freeze animation — then use perception toggles or UnPossess (crash risk, Q7); (3) `XKilledBy` called from outside may skip loot/score — to be tested with `call` in the arena; (4) hit detection by health drops also catches damage from other sources on the client (fall damage, explosions the client triggered) — acceptable, it is still the client's doing; (5) latency: the client aims at copies shown ~100 ms in the past; at 20 Hz with interpolation that is small next to arena enemy speeds.


### Phase 6 progress (resume here, paused 2026-12-12 at the user's request)
- [x] Step 1 (code only, 0c96be5, **not tested in-game**): the client can take damage. Instead of making the client's stand-in targetable on the host (needs a pawn, Q7), the host gives each enemy to the nearer player (switch when the other is < 0.75× the distance, held ≥ 3 s; only while the client's State is fresh, same map, alive) and sends `kEnemyTargetsClient` (EnemyEntry flags bit 1, protocol v4). Host: StandardFire is skipped for enemies given to the client. Client: the copies of those enemies keep their weapons (the frozen pawn's own AI aims at the client); all other local enemies stay silent. Melee enemies cannot hurt the client yet. fakepeer host: `--target-client <n>` gives its first n enemies to the client.
- [x] Step 1 tested in-game 2026-12-12 (OPS Zeal wave 1, this PC):
  - **Frozen copies never fire**: a pawn frozen from spawn never starts fighting (0 StandardFire in 60 s, health unchanged); when unfrozen, it fired within seconds. So copies handed to the client are **unfrozen** and fight with the client's own AI (a40a0ef).
  - **Per-frame teleporting breaks fighting**: XSetFloatingLocationAndMoveActor every frame kept the copy in PHYS_Falling (Physics 2, BaseChange ~140/s) and it never shot. Now a fighting copy is only pulled back when it drifts > 400 units from the host's enemy, at most once a second; its yaw is its own.
  - **Client takes damage — verified** vs `fakepeer host --enemies … --target-client 2`: god off 25 s → health 1600/400 → 327/0; all 49 StandardFire calls came from the copy of host enemy #1 (XHuman_5); the frozen copies fired none. Screenshot: the unfrozen soldier walks and aims at the player (animated), damage vignette on screen. Host enemy #2's copy (also handed over) did not shoot in that window.
  - **Host blocks handed-over enemies — verified** vs `fakepeer join --at x,y,z` (new option) standing between the host and the enemies: before the hand-over XHuman_5 and XHuman_6 both fired at the host; after "enemy #6 (XHuman_5) now targets the client" only XHuman_6's weapon fired (watch runs after the event hooks, so a blocked call is not logged).
  - **The game pauses itself when its window loses focus** (WorldInfo.Pauser = the player's PRI; the pause menu shows). The modal arena boxes pause it too. Dev workaround: `set =DLCA_Master_P.TheWorld.PersistentLevel.XWorldInfo_0 Pauser none` resumes the world under the menu. `PlayerController.SetPause` is not callable (delegate param). This explains the 2026-12-11 "paused, nobody dead" report.
- [x] Animation (partial): copies handed to the client animate (their own AI walks/aims them). Copies not handed over are still frozen statues sliding to the host's positions.
- [ ] Melee damage to the client (melee copies handed over are unfrozen too, untested), and whether the host's view of a handed-over enemy (aims at host, does not fire) is acceptable.
- [ ] Two-PC test with package 0.7.0 or later (protocol v5; 0.6.0 and older do not match).

#### Phase 6 overnight work (2026-12-12, cloud, code only: NOTHING below has run in the game)
Built and unit-tested on Linux (g++/clang for the pure parts, mingw `-fsyntax-only` for the DLL files); not built with MSVC, not run in the game. Version 0.7.0, protocol 5.
- **Protocol 5:** `EnemyEntry.vel` (Actor.Velocity), `kMaxEnemiesPerPacket` 24 (1042 B full packet); `OwnedStates` (client→host, unreliable): the client's copies of the enemies it owns; `PlayerEvent` (reliable, both ways): Died / Respawned / WaveRestart. `net.cpp` queues both for combat. Tests: `tests/protocol_test.cpp`.
- **Target choice (`game/assign.h`, tests `tests/assign_test.cpp`):** nearer player with the old hysteresis (0.75, 3 s hold); aggro: whoever hit the enemy in the last 4 s counts as 0.6× as far; balance: one player holds at most ceil(n/2)+1 of n live enemies (from 4 enemies up); client not ok → everything to the host at once. The host marks its own hits as health drops the client's Hits do not explain. New enemies wait the hold time (3 s) before they can go to the client.
- **Ownership flip:** an enemy given to the client is run by the client's game (unfrozen copy, fights the client) and the client streams it in `OwnedStates` at 20 Hz. While those reports are fresh (< 1 s), the host freezes its own pawn, blocks its weapon and moves it every frame (`HostFrame`, snapshot interpolation from `game/interp.h` on the client's clock). Stale reports: the host pawn is unfrozen (fights the host again); no reports for 3 s after the hand-over: the enemy goes back to the host. The client no longer pulls its fighting copy back after 400 units (the host follows it now); only a > 2000-unit desync is corrected, at most every 3 s. Health and death stay the host's (a lethal hit unfreezes first).
- **Smoother copies:** client copies now use the same buffered interpolation as the player puppet (host clock, 100 ms behind) instead of two samples on receive time (which stepped at 20 Hz).
- **Copy animation (experimental, off):** overlay checkbox "animate frozen enemy copies (velocity)" / `[Combat] CopyVelocity=1` writes the other PC's Actor.Velocity into frozen copies every frame, hoping the speed-driven anim blend plays walk/run. Unknown whether FreezePawn stops animation itself.
- **Deaths:** each side sends Died when its player's XHealth reaches 0 and Respawned when alive again; the overlay shows it (yellow line, 20 s). The host stops handing enemies to a dead client (already). Fix found in review: the player snapshot let the constant `Pawn.Health` (800) override `XHealth`, so health never reached 0; XHealth now wins.
- **Wave state / restart (heuristic):** the host sends `WaveState` from what it sees (wave = count of "enemies appeared after ≥5 s cleared", phase, enemies left); the client's overlay shows it. Restart: when ≥2 tracked enemies all vanish within 1 s without any being killed, the host sends `WaveRestart` instead of their deaths; the client drops its copies and shows "press Esc > Restart Checkpoint here too". Vanished pawns are held 1 s before a death is sent. A short host no-pawn gap (≤15 s) no longer forgets the enemies.
- **fakepeer:** host mode follows the client's `OwnedStates` for client-owned enemies, sends velocity and `WaveState`, `--restart-after <s>`; join mode owns flagged enemies (walks them toward itself, sends `OwnedStates`), `--die-after <s>`.
- **To verify in-game (in this order):** (1) the DLL builds with MSVC /W4; (2) host vs `fakepeer join --at …` near the enemies: the overlay shows "the client's copy leads now", the host's pawn freezes and walks toward the fake client, does not fire, unfreezes when handed back; (3) client vs `fakepeer host --enemies … --target-client 2`: copies smoother than 0.6.0; (4) die once on each side: the other side's overlay shows it; (5) Esc > Restart Checkpoint on the host mid-wave: "wave restarted" notice on the host, not on a normal wave end; (6) the CopyVelocity checkbox: do frozen copies animate, or do they slide off?
- **Second code review (2026-12-12): all 12 fixed in code** (thread "Build co-op enemy sync overnight", branch `claude/project-thread-hmf5t9`; unit tests + fakepeer pairs pass, nothing run in the game):
  1. Client no-pawn gap: the client role stays on without a pawn once resolved; host messages are still handled and host deaths applied; copies are forgotten only after 15 s; the host re-announces its live enemies when the client sends Respawned.
  2. Host no-pawn gap: client messages are handled (hits applied when we have a controller, else acked); every refused hit (unknown enemy, rate limit, pawn gone, dead) is acked so the client's health write-back never stalls.
  3. A pawn that vanishes after a seen kill (g_killers or a client kill) sends its death at once; only unkilled vanishes are held as a possible restart.
  4. Restart detection counts only enemies seen before the first vanish (`seen_at`); new-wave enemies already announced are renumbered from order 0 and announced again after the reset message. The host no longer forgets its enemies over a no-pawn gap on the same map; any reset while connected (map change) sends `EnemiesReset` (protocol 6) first.
  5. A hand-over with no client report backs off 6, 9, 15, 27, 30 s (target_since in the future); the first OwnedStates report resets it.
  6. The client's final hit has flags bit 0; the host kills if at most half the enemy's maximum health is left.
  7. `Pair(now)` uses ClientTick's clock (no unsigned wrap that erased a fresh late pairing at once).
  8. g_killers overwrites (cleared at 256 entries), entries are erased when the death is sent and on restart; g_hits likewise, and pruned of ids no longer tracked.
  9. `net::TakeGame()` returns `GameMsg{bytes, recv_ms}` stamped by the network thread on arrival; enemy and owned-state interpolation use it. Every combat type is queued generically.
  10. TrackLife needs 3 samples in a row before Died/Respawned.
  11. HostFrame re-freezes when a new pawn reuses a remembered address (`SameRef`).
  12. g_hits cleared on a new session; `uint8_t phase` cast; g++ `-Wconversion` shows nothing in the changed files.
- **Open questions:** does CitC destroy the player's pawn on death? Are gibbed/fallen enemies destroyed before XHealth reads 0 (would look like a vanish)? The game's own wave counter (would replace the heuristic).

## 2. Old vs. Legacy target

**Recommendation: target Legacy Edition (build 26635214), and freeze a copy of it for development.**

| | Pre-Legacy (2013 build) | Legacy Edition (2026) |
|---|---|---|
| Availability | Only if 2K published a beta branch (none known yet), or via `steamcmd download_depot` of an old manifest | Default; what every player has |
| Existing knowledge | Old CE tables and offsets *might* apply | Nothing public yet; we derive everything |
| Stability | Frozen forever | Can be patched again; the hash check flags it |
| Extras | Needs the old 2K Launcher flow | Launcher removed, simpler startup |
| Players | Co-op partners must also downgrade | Works for anyone who just installs |

**Freezing a dev copy:** download the *current* Legacy depots into a separate folder with `steamcmd` (or copy the install). Develop against that copy, so a surprise Steam update can't break work in progress. The mod refuses or warns on a hash mismatch either way.

---

## 3. UE3 reverse-engineering approach for Infinite

What has worked for UE3 games of this era:
- **GNames** (`TArray<FNameEntry*>`) and **GObjects** (`TArray<UObject*>`). Find them via xrefs from known strings, or via the code of `FName::Init` / `UObject::StaticFindObject`, then turn that code into byte signatures.
- **ProcessEvent** (`UObject::ProcessEvent(UFunction*, void* Params, void* Result)`) is a virtual on UObject. Hooking it gives every UnrealScript event and function call. It is the main "observe and inject" point in UE3 modding (Borderlands' `unrealsdk`, Rocket League SDKs, UE3SDKGenerator).
- **SDK generators** (UE3SDKGenerator, TheFeckless-style) need the UObject, UField, UStruct and UProperty field offsets of *this* fork. Irrational heavily modified UE3, so stock offsets will be wrong.

**Plan for Infinite (Phase 2):**
1. Find GNames first. Entry 0 is `"None"`, followed by `"ByteProperty"`, `"IntProperty"` and so on. Scan `.data` for a `TArray` whose `Data[0]` points to an entry containing `"None"`, then confirm by cross-referencing it from code and building a signature.
2. Find GObjects: a `TArray<UObject*>` in `.data` whose elements have a vtable in `.rdata` and a plausible FName index at a fixed offset.
3. **Self-calibrate UObject layout** at runtime: probe offsets for `Name`, `Outer` and `Class` until `Class->Name == "Class"` for the `Core.Class` object. Log the result, then pin it as a constant once stable.
4. Walk `UStruct::Children` and `UProperty::Offset` to find field offsets **by name through reflection** (e.g. `Pawn.Health`, `Actor.Location`). This avoids hardcoded struct offsets, which is the single most patch-resistant technique available.
5. ProcessEvent: index into UObject's vtable, verified by hooking it and logging function names. Phase 3+ only.

Offline tools that help: **x32dbg** (dynamic), **Ghidra/IDA** (static, 32-bit), **ReClass.NET** (layouts), **Cheat Engine** (quick value hunting), **UModel**/**UE Explorer** (decompile UnrealScript from the decompressed `.xxx` files to learn class and property names).

---

## 4. Architecture (target)

```
BioShockInfinite.exe (host)                 BioShockInfinite.exe (client)
 └─ dinput8.dll (InfiniteTogether)           └─ dinput8.dll (InfiniteTogether)
     ├─ core/    log, hash check, pattern scanner, MinHook wrapper
     ├─ ui/      D3D11 Present hook + Dear ImGui overlay (F8)
     ├─ ue/      GNames/GObjects, reflection walker, object helpers
     ├─ game/    player/pawn access, puppet spawning, world-state capture/apply
     └─ net/     ENet transport (direct IP, over Tailscale for internet play), message protocol, snapshot interpolation
```
- **Host-authoritative.** The host runs all AI, damage, waves and story. The client is a "puppet Booker": it sends input, position, view rotation and actions (fire, vigor, skyline attach). It receives the host world state (enemy transforms and health, wave/round state, the host Booker as a puppet) and **does not simulate the AI on its own**. That requires suppressing or freezing client-side AI.
- **Tick hook:** run all game access on the game thread (via ProcessEvent or a known Tick function). Never touch UObjects from the network thread. Use lock-free queues between threads.
- **Network:** ENet over UDP, direct IP and port, 20–30 Hz snapshots with interpolation. Steam networking comes later (GameNetworkingSockets/Steam P2P), separately and only on request.
- **Internet play goes over Tailscale, not port forwarding** (user decision, 2026-12-11). Both PCs run Tailscale in the same tailnet (or the host shares their machine with the friend). The joiner connects to the host's Tailscale address (100.x.y.z, or its MagicDNS name: `Join` resolves host names). So there is no router setup, the host's real IP is never exposed, and NAT traversal is Tailscale's job. Consequences for the mod:
  - ENet's packet size is capped at 1200 bytes (`net.cpp`), below Tailscale's 1280-byte tunnel MTU.
  - The overlay should show the host's Tailscale address (a local IPv4 in 100.64.0.0/10) so they can read it out.
  - The Windows Firewall rule for the game must also cover the Tailscale adapter, which Windows may classify as a Public network.
  - If Tailscale can't connect directly, it relays through DERP, which adds latency. Check with `tailscale ping <host>` ("via DERP" vs a direct address). The 8 s peer timeout has room for that.
  - LAN play keeps working the same way, with the host's LAN IP.

## 5. Phase roadmap

| Phase | Goal | Done when |
|---|---|---|
| 0 | Recon, plan, conventions | This file + CLAUDE.md ✔ |
| 1 | dinput8 proxy, MinHook, D3D11 Present hook, ImGui overlay (F8), hash check, log console | ✔ Done 2026-12-11 |
| 2 | GNames/GObjects pattern scans, object dump to text, local pawn: position, rotation, health, map | ✔ Done 2026-12-11 (damage → health change still to confirm) |
| 3 | Two game instances exchange player transforms via ENet (no visual puppet yet) | Each overlay shows the other player's live position |
| 4 | Spawn a visible puppet pawn for P2 on the host, and the host Booker on the client | Puppets move smoothly in CitC hub — ✔ on one PC vs fakepeer 2026-12-11 (walk/run/sprint animation added the same day); two-PC check pending |
| 5 | CitC combat: client inputs → host fires/damages; enemy state replicated to client; client AI suppressed | Both can fight one wave together |
| 6 | Full CitC: waves, deaths/respawn, money, Elizabeth, skylines, arena transitions | A full arena completes in co-op |
| 7+ | Main campaign: scripted-sequence teleports, level streaming, saves, Steam join | Long-term |

## 6. Open questions
1. ~~Steam Betas tab~~: none. Targeting Legacy.
2. ~~Build toolchain~~: the user is installing VS 2022 Build Tools (C++ workload + CMake).
3. Which renderer actually runs on your machine (DX11 assumed)? The first Phase 1 log will tell us.
4. ~~Git~~: yes, repo initialized.
5. ~~Mouse input while the overlay is open~~ **Solved 2026-12-11** (Phase 4 step 2): DirectInput `GetDeviceData` is blanked for the system mouse/keyboard while the overlay is open.
   - 2026-12-11: F8 now uses the first WM_KEYDOWN edge, so a tap between render frames works. Player tab "Tap F for pickups" defaults on, saved under Input/TapUse in InfiniteTogether.ini. With the default F key a short tap (<200 ms) uses the challenge controller's reflected Start/StopUsingButtonUseTarget on a loot container only. CitC hub pickup confirmed with one tap. The game prompt still says hold. Delaying a window key release alone failed.
6. Config found under redirected Documents/My Games/BioShock Infinite/XGame/Config. Still need to locate saves. Original question: Where the user config and save files live (no `Documents\My Games\BioShock Infinite` found; possibly OneDrive Documents or Steam Cloud). This matters for Phase 7 save handling.
7. **Known bug (user, 2026-12-11): shooting the NPC puppet crashes the game.** The game shows "Fatal error!" with the stack `GetOutermost()` twice; the exe was on the second PC (`D:\SteamLibrary`), with the package build `3D82B911…`. It's game code walking an object's Outer chain through a null or invalid object.
   - Likely cause: hit handling on a pawn that has no controller. Damage, hit reactions, AI perception or stats could each look up the instigator's or victim's controller. Another candidate is the head attachment built by `OnRestoreAttachmentsForDeadPawn` with fields left unset.
   - **2026-12-11 retest failed (f32ec52).** User shot the controllerless pawn and crashed. Spawn read back 0004C076 -> 0004C016 (masks 20/40 hex). First-chance logging captured a game-thread access violation at BioShockInfinite.exe+0x771517, followed 3 s later by another at +0xDC3200. No proof of cause from those addresses alone.
   - 2026-12-11 retry with Actor.SetCollisionType(COLLIDE_NoCollision), SetTraceBlocking(false,false) on two owned primitives and both projectile flags cleared: same game-thread fault on click, camera moved to floor. Hit not established. At RVA 0x771517 the instruction reads through the first argument of a reference-counted data copy. The dialog label GetOutermost is insufficient to identify the caller. Added bounded access violation diagnostics (access address and possible host return RVAs only, not a stack unwind).
   - Original hypothesis: make the puppet ignore hits, by clearing `Actor.bProjTarget` and `bBlocksBullets` on our instance (and `bGodMode` if it applies to pawns), so bullets pass through it. That's also what co-op wants: no friendly fire on the other player's stand-in. Damage to the real other player is decided by the host later.
   - **Off-target control, 2026-12-11:** pistol works in first room without a puppet (12 to 11). With XHuman nudged clear of the reticle, firing still faults at +0x771517 reading 0x1A8, return +0x77BDD3. A direct hit is unnecessary. The nearby-pawn path calls +0x6ADF10 which, without a suitable controller, reads the pawn's KynapseHandle and KynapsePointer and can return null + 0x1A8. Read-only inspection of this run confirmed the pointer was null only on XHuman_2 (the puppet), populated on XHuman_0 (player) and XHuman_1 (Elizabeth). This is strong evidence of missing navigation initialization. Do not borrow another pawn's navigation state.
   - Controller variant failed even earlier. See step 3. Use the inert mesh fallback for now.
   - **Resolved for now (2026-12-11):** the puppet is two inert mesh actors (step 3 "Final design"). Shots at and near it no longer crash. The question reopens only if we go back to a real pawn.
   - **The second PC's log** (2026-12-11, 16:45–16:51) has no crash entry: the game's handler takes over first. The last line is a walk test ending at 16:50:59, so nothing of ours was running when the shot landed. That points at the game's hit path.
8. ~~Bugs in the walk test~~ **Fixed 2026-12-11** (generation counter; `ActorRef` identity, see step 3). Original report, from the same log:
   - **Walk tests overlap.** Every click on Walk starts another 4 s chain of per-frame tasks without cancelling the one already running (about 10 at once from 16:50:39). Fix: one active walk, tracked by a generation counter, and a new request cancels the old one.
   - **A removed puppet's address gets reused.** Remove (LifeSpan) at 16:50:35, then the next spawn came up at the same address with the same class, so `Alive()` (IsValid + class) accepted it and the old walk drove the new puppet ("ended 55050 units"). Fix: also keep and compare the GObjects index and the FName (or a spawn serial) for every actor pointer we hold. This matters for the real networked puppet too.
9. **First-chance logging installed and tested (2026-12-11).** Release CTest raises a synthetic error while holding the log mutex, verifies module+RVA and action, downstream SEH and subsequent logging. Game startup verified on CL 29795. Records use UTC, the OS thread ID, role and a static action label. Error-severity exceptions only, excluding C++ throws. Recursive/concurrent records are skipped. Subsequently captured the real shot crash in Q7. A later first-priority handler or fail-fast termination can still prevent logging.
   - A separate sampler first-chance access violation during a hub load resolved to memcpy in the matching DLL PDB. SafeCopy now uses ReadProcessMemory on self after the page check to avoid a stale page fault during concurrent unload. Next hub load succeeded without a logged exception. Exact source object unknown.
   - Original request: Add a first-chance vectored exception handler that logs a crash before the game's "Fatal error!" dialog: the exception code, address, module + RVA, our thread role and the last puppet or net action. It only logs, never handles the crash, and must stay fault-free itself.

## 7. Risks
- **Future patches.** The exe was just rebuilt and may be patched again. Mitigation: signatures plus reflection-by-name, a hash check with an overlay warning, and a frozen dev copy.
- **Modified engine.** Irrational rewrote large parts of UE3. Stock UE3 SDK layouts won't apply directly, so runtime calibration and documented signatures are needed.
- **No engine networking for us.** UE3 replication exists, but Infinite was built single-player. We do not rely on it; we sync manually. Expect desync bugs (enemy dead on one screen, alive on the other).
- **Elizabeth AI.** She is tied to the player (supplies, tears, lockpicks) and assumes a single Booker. In co-op she stays bound to the host's Booker, and the client sees a puppet Elizabeth.
- **Skylines and skyhook.** These are special movement states with rail-following physics and melee executions. Puppet support needs rail ID + parameter sync rather than raw transforms. Expect this to be one of the hardest pieces.
- **Scripted sequences and cinematics** (locked camera, forced walk, Kismet). Follow the BioShock Together model: teleport P2 to the host and freeze or hide P2 during the sequence.
- **Level streaming.** Infinite streams sublevels aggressively. Both clients must have the same levels loaded, and the host drives streaming. CitC is a good start because its arenas are small and self-contained.
- **Vigors and tears.** Many effects are client-visual and host-gameplay; each needs its own replication.
- **Save games / checkpoints.** The host only. The client never saves a co-op session; guard against the client autosaving over its own single-player progress.
- **Online code.** The 2K SDK lives inside the exe. Our hooks must never be placed in or call into it. The Present hook and ProcessEvent hook are engine-side.
- **Other mods.** ReShade or ASI loaders may also use `dinput8.dll`; chain-loading handles this.
