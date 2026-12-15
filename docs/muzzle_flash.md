# The stand-in's muzzle flash (0.12.1, on by default from 0.12.2)

## The crash (0.10.0 to 0.12.0)

Found in the two-copy run of 0.12.0 on Ross's PC (2026-12-15, evidence in `dist\test-0.12.0`
there: crash dumps, `log-flash-crash-*`, `flash-investigation.json`). The game that shows the
other player crashed when that player fired: access violation at exe+0x574674 reading 0x88,
stack exe+0x52AA4D / 0x512A1A / 0xE7596E / 0x3D7445. It happened once by accident and once on
purpose. Before that the flash had never run: fakepeer's guns never resolved a flash particle.

The cause (static and live analysis on the PC, exe SHA-256 BFE69D10...A876C4, CL 29795):

1. `Actor.Spawn(Engine.EmitterSpawnable)` copies the class's default `ParticleSystemComponent`.
   It has `Template = None` and `bAutoActivate = True`.
2. Infinite's `AEmitter::PostBeginPlay` (exe+0x5128D0) runs inside Spawn. It calls
   `UParticleSystemComponent::StartStateEffects` (exe+0x52AA30).
3. That reads `Template->AliveEffect` (`ParticleSystem.AliveEffect`, +0x88) through the missing
   Template. This is the fault at exe+0x574674.

`EmitterSpawnable.SetTemplate` would have set the Template, but it only runs after Spawn
returns, which is too late. The game itself never spawns emitter actors for gun flashes. It plays
them through the effect pool every world has (`WorldInfo.MyEmitterPool`, an `XEmitterPool` in
`XEntry_P`). Its components are `XParticleSystemComponent`s whose Outer is the pool.

## The fix: the game's own effect pool

`game/puppet.cpp` `Flash()` does the following, all on the game thread, and checks every object
again on every flash:

1. `pool = <stand-in body>.WorldInfo.MyEmitterPool`. It must be live, be an `EmitterPool` and not
   have `bDeleteMe` set.
2. `psc = pool.GetPooledComponent(flash, bAutoActivate=False, group)`. `group` is the effect's own
   `XEffectParticle.ParticleSystemGroup` (A, B or C; A if unreadable). It must be a live
   `ParticleSystemComponent` whose Outer is the pool. None means no flash this time.
3. Right away, write `__OnSystemFinished__Delegate = {pool, 'OnParticleSystemFinished'}`. The pool
   takes a finished component back through this delegate and clears it when it does.
   GetPooledComponent does not set it.
4. `Template` must be the flash. If it is not, the component goes back to the pool.
5. Placement: the component must use world coordinates (`AbsoluteTranslation` and
   `AbsoluteRotation` set); otherwise it goes back to the pool. Then `SetTranslation(muzzle)` and
   `SetRotation`. Write `OldPosition = muzzle` and `PartSysVelocity = 0`, because a reused
   component still holds the place it last played at. Then
   `pool.AttachComponentToSpecificFloatingSection(psc, 0)`. Section 0 is where the gun's world
   position is, and the old emitter was spawned there too.
6. `psc.SetActive(True)`. `bIsActive` must read back as set; otherwise the component goes back to
   the pool. The mod never calls `StartStateEffects` itself.
7. Making sure it ends: a flash whose particles end by themselves is left alone, and the pool takes
   it back. A flash where any emitter's `LODLevels[0].RequiredModule.EmitterLoops` is 0 (it loops
   forever, e.g. `fx_GatlinGun.MuzzleFlash_par`), or that cannot be read, is remembered by
   GObjects identity (index, name, class). It is stopped with `DeactivateSystem` after 300 ms, but
   only if it is still the same component, of the same pool, with the same template, and still
   active. At most 4 wait at once. If all 4 slots are full, the shot shows no flash.
8. The component pointer is never kept otherwise, because the pool may hand the component out again
   at once. Components that the mod took but did not start go back through the pool's own
   `OnParticleSystemFinished`. That is the most derived one, because `XEmitterPool` overrides it
   and ProcessEvent calls exactly the UFunction it is given. After three failures, flashes stop for
   that gun, with a log line naming the step that failed. The first flash is logged once:
   `Puppet: first muzzle flash: <template> (group N) from <pool> at x y z (...)`.

Every name is resolved through reflection (`ResolveFlash`). If one is missing, the log says
`the game's effect pool cannot be used (missing: ...)` and no flash is shown.

A fallback that was not chosen: clear `bAutoActivate` on
`Default__EmitterSpawnable.ParticleSystemComponent0` around the Spawn call. It writes a shared
default object, and the next Spawn by anyone would inherit it if anything went wrong in between.

## Seen working in game (2026-12-15)

On Ross's PC, 20:19 to 20:40 his time, with evidence and REPORT.txt in `dist\test-0.12.1`:

- One copy against fakepeer firing the pistol: 794 shots over three runs, and the game stayed up.
  The log showed `FX_MachineGun.Particles.MuzzleFlashThird_par`, then
  `first muzzle flash ... from ...XEmitterPool_1 at 52465 -18249 5323 (the gun's muzzle socket)`.
- Two copies, 30 shots each way: no crash, `first muzzle flash` in both logs, and the flash showed
  on screenshots in both directions.
- No `muzzle flash not shown`, no `no more flashes` and no `effect pool cannot be used` line.

That met the condition set for it (two copies, 30 shots each way, no crash, the flash on a
screenshot), so 0.12.2 turns `[Puppet] MuzzleFlash` on by default again. It is still an ini
switch: set it to 0 to turn the flash off.

Seen but not fixed: the stand-in holds the gun low at its hip, so the flash shows near the floor.
This affects only how it looks.

## In-game test (Ross's PC, two copies; read docs/two_copies.md and the save trap first)

1. Copy the mod's logs aside, and keep the ini as it is
   (`copy InfiniteTogether.ini InfiniteTogether.ini.before-flash`).
2. Set `[Dev] Commands=1` in `InfiniteTogether.ini` (both copies read it). Up to 0.12.1, also set
   `[Puppet] MuzzleFlash=1`; from 0.12.2 the flash is on by default.
3. **A: one copy and fakepeer first.** Start copy 1, go to the hub and host. Run
   `fakepeer join 127.0.0.1 --weapon PreCoalescedItemAssets.PistolFounder --fire 5` for 60 s
   (about 300 shots). In copy 1's log, look for `[side] how to show ...PistolFounder ... flash <path>`
   (if it says `flash (none found)`, part A cannot test the flash: go on to B), then
   `Puppet: first muzzle flash`, and no `muzzle flash: ...; no more flashes` warning. Take a
   screenshot of the stand-in while it fires. Stop fakepeer.
4. **B: two copies.** Start copy 2 the usual way (`scripts\second_copy.ps1 -Window ...`; copy 1 is
   already in the hub), connect (`host` in copy 1, `join 127.0.0.1` in copy 2), and give each
   copy a pistol. Ross's save has no pistol on the hub's desk, so use dev commands. The exact
   steps used on 2026-12-15 are in `dist\test-0.12.1\doc-fix.diff` on Ross's PC. Fire from the dev
   command file with `console StartFireWeapon` and `console StopFireWeapon`; no key or click is
   needed. Fire 30 shots in copy 2 and screenshot copy 1. Then fire 30 shots in copy 1 and
   screenshot copy 2.
   A copy running alone pauses when it is not the active window. Resume it with a dev command,
   not a key.
5. Pass: no crash in either copy, `first muzzle flash` in both logs, the flash visible on at least
   one screenshot, and no `no more flashes for this gun` warning. A gun whose log line says that
   it `does not end by itself` should also show its flash end (screenshot 0.5 s after the last shot).
6. Put back the ini (`InfiniteTogether.ini.before-flash`), close only the copies the test started,
   and run `scripts\second_copy.ps1 -Restore`. Then check the saves against the copy taken before
   the start (see two_copies.md).
