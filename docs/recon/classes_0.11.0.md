# Script classes for 0.11.0 (static recon, 2026-12-14)

- **Game build:** Steam build 26635214, CL 29795, exe SHA-256 `BFE69D104A1D83CB25EEE33155D31F57321D0CDDFB6E6DEFCDC533488CA876C4`.
- **Sources:** the script packages Core, Engine, GFxUI, KynapseEngine and XCore, read with `tools/recon/pkg.py` (online code was skipped on purpose); the mod's dumps from the Clash in the Clouds (CitC) hub: `ClassDump.txt` (2026-12-11 12:32), `ObjectDump.txt` (2026-12-11 16:41), `NameDump.txt` (2026-12-11 12:32); the content packages under `DLC\DLCA\CookedPCConsole_FR` (base `XGame\CookedPCConsole_FR` packages where a part says so). Part 1c also read the exe's code on disk with `dumpbin` (read-only).
- **Offsets are documentation only.** Every `+0x...` is a ClassDump offset of this build. The mod resolves classes, fields and functions by name through UE3 reflection. Bool bit masks are not in ClassDump: resolve them by reflection too.
- Nothing here was seen in the running game; it is all static.
- Each part was written by one agent and then re-checked against the tools by a second agent. `[verifier fix: ...]` marks that agent's corrections, `[editor: ...]` marks changes made while merging. `(inferred)` = not read directly; `(unverified)` = could not be checked statically.
- References such as "§4" or "see 5" inside a part point to that part's own subsections. Scratch paths in "How found" lines (`p1d_clips\`, `verify_*\`, ...) are relative to `dist\recon-0.11.0\`, which is git-ignored and not in the repo. Callability rule used throughout: iNative > 0 = numbered native, NOT callable through ProcessEvent; iNative 0 with the Native flag = unnumbered native, callable; no Native flag = script function, callable, and a ProcessEvent hook sees it when script calls it.

Contents: Key answers · 1a Elizabeth (pawn, controller, archetypes) · 1a tosses (Elizabeth tossing supplies) · 1b Skylines and freight hooks · 1c Friend or foe · 1d Animation clips · Appendix (callability of the 0.10.0 by-name calls) · Open points.

## Key answers

**1a Elizabeth**
- Pawn class `XCore.XHuman` (XHuman > XHumanoid > XPawn > Pawn > Actor > Object); controller class `XCore.XAIElizabethController` (XAIElizabethController > XAIController > AIController > Controller > Actor > Object). Hub run-time objects: `DLCA_Master_P.TheWorld.PersistentLevel.XHuman_1` and `DLCA_Master_P.TheWorld.PersistentLevel.XAIElizabethController_0` (ObjectDump index 121005).
- CitC adds no Elizabeth class or archetype. It spawns the base archetype `Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia` (> `XAI_ElizabethAdult_Pawn` > `XAI_ElizabethBase_Pawn`), which carries `CharacterType = XCT_Elizabeth` (2), `Faction = Elizabeth` and `DefaultControllerArchetype = Arc_XAIElizabeth.XAIElizabethController_Controller`.
- Finding her at run time: `XWorldInfo.ActiveElizabethPawn` (+0x0778) / `ActiveElizabethController` (+0x077C) on `DLCA_Master_P.TheWorld.PersistentLevel.XWorldInfo_0` (that they are filled at spawn is inferred). Or take the one `XAIElizabethController` object whose path is in a level, then `Controller.Pawn` (+0x01FC). Skip `XCore.Default__XAIElizabethController` and the archetype `Arc_XAIElizabeth.XAIElizabethController_Controller` (index 72455): both have that exact class too. Confirm with `XPawn.CharacterType` (+0x12B8) == 2 and `XPawn.Faction` (+0x5418) == `Elizabeth`. `XWorldInfo.GetActiveElizabethPawn()` is an unnumbered native, so it can be called through ProcessEvent (game thread only).
- She is spawned, not placed. Remote event `ActivateElizabeth` (fired by DLCA_HUB_P, DLCA_ZEP_P, DLCA_EMP_P and DLCA_TWN_P once the Elizabeth levels are visible, and by DLCA_BW_Game on load) leads to `SpawnLiz`, which runs `Elizabeth_AdultLiz.TheWorld.PersistentLevel.Main_Sequence.XSeqAct_SpawnRadialAI_1`. `Elizabeth_Base` then hides her and turns on god mode: `XPawn.OnToggleGodMode` calls `AddInvulnerableFlag(IF_GOD_MODE = 4)`, with the 4 read from the bytecode. `TeleportLiztoMarker` unhides her in Kismet; `TeleportElizabethToPlayer` moves her to the player (unhiding there is inferred to be native) and is fired in every arena. One pawn is reused across hub and arenas (inferred).
- She uses the same AI plumbing as the enemies: `XAIController.bIsSuspended` (dword +0x0254, which holds 16 bools: take the mask from reflection), `XPawn.ActionModel` (+0x5400) -> `XActionModel.MovementModel` (+0x0E30, class `XAIMovementModel`).
- Her three own functions (`OnAIPerceptionStateChanged`, `XPossess`, `UnPossess`) are unnumbered natives; none is about tossing.

**1a tosses**
- The toss system is native C++. No UFunction exists for offer, throw or catch, so poll memory. Her side: `XAIElizabethController.ItemTossState` (+0x16AB, `EXLizItemTossState` 0..9), `ItemToTossType` (+0x16AC: 1 Weapon, 2 VigorAmmo, 3 Health, 4 Coin; there is no armor type), `SpawnedItemToThrow` (+0x1C20). Player side: `XPlayerController.CurrentActiveCatchItemMode` (+0x14AA, `EXItemCatchMode` 0..3), `TypeOfSpawnedItemToCatch` (+0x14A9), `SpawnedItemToCatch` (+0x14DC). Prompt on screen: `XClikHUDButtonActionFeedback.CurrentlyDisplayedButtonActionHUDPromptType` (+0x0195).
- Phases (the order is inferred, because the transitions are native). Offered: `ItemTossState` 7 (combat) or 3 (coin), with `SpawnedItemToThrow` set. In flight: 8 or 4, with `SpawnedItemToCatch` set. Caught: `CurrentActiveCatchItemMode` 3, then 0. Dropped: `ItemTossState` 9, then 0.
- CitC uses `DLCA_Arc_DifficultyRuleSets.Difficulty_DLCA` (archetype `Arc_DifficultyRuleSets.Difficulty_Hard`) in all 5 difficulty slots. Salts `LizVigorAmmoTossAmount` 75, health `LizHealthBatteryTossAmount` 1, weapon `PercentMaxWeaponAmmoForTossedWeapon` 0.4. Coins are zeroed (`LizCoinTossAmountRange` 0..0, `MaxIdealCashAmount` 0, `ChanceToThrowCoinsWhenNoIdealValue` 0). Cooldowns: weapon 30, health 40, salts 30, coin 60, plus `LizPostItemTossAdditionalCooldownTime` 60. The live countdowns are `XPlayerController.CurCatch*CooldownTime`. Whether the rule set or the loot definition sets the granted amount is not readable statically.
- Enable bits: Kismet `XSeqAct_SetElizabethAbilities` (input 0 Enable, 1 Disable) changes `XWorldInfo.CurrentElizabethAbilities` (+0x0688). The hub disables CoinToss, DLCA_BW_Game disables CoinToss and LizRes, and DLCA_ZEP_P enables all four tosses. EMP and TWN have no such action, so they most likely keep the hub's state (inferred).
- Toss starts come from the pattern command `XPatternCommand_TriggerLizTossOpportunity` in `Arc_XPattern_Elizabeth.Containers.PatternContainer_LizTossTriggers` (6 patterns). Pattern events are matched natively. The only script-visible exits are the delegate `XPatternMatcher.OnPatternMatched` and Kismet `XSeqEvent_PatternMatched`, and no DLCA package places the latter on a toss container. `XSeqAct_ForceLizToss` is not used in any DLCA package.

**1b skylines**
- Rails and freight hooks are both `XCore.XTBarSplineActor` (XTBarSplineActor > XSplineLoftReactiveActor > XReactiveActor > Actor > Object). A hook has `TBarConfigData.bIsBollard = True`, set through the archetype chain ending in `Arc_XZiplines.XTBarSplineActor_Hangpoint`. Every rail and hook is in `XWorldInfo.WorldXTBarSplineActors` (+0x7D4). CitC has 8 rails (2 per arena) and 50 hooks (BW 16, EMP 20, TWN 9, ZEP 5). `XTBarSplineActor.Id` (+0x1784) is unique per arena, and full paths look like `DLCA_ZEP_Skyline.TheWorld.PersistentLevel.XTBarSplineActor_4`.
- Riding state: `Actor.Physics` (+0x84) is 16 `PHYS_XTBar` on a rail or hook, 17 `PHYS_XTBarToGround` during the drop and 2 `PHYS_Falling` in jumps. The rail is `XPawn.TBarActor` (+0x502C). The position is `XPawn.CurrentPathInfo` (+0x5070, `XTBarPathInfo`: `TotalSplineDistance`, `CurrentPosition.SplineDistance`, `Speed`, `TransferType`). The game's own MP data is `XPawn.ReplicatedTBarAttachData` (+0x5030) and `ReplicatedTotalTBarSplineDistance` (+0x5044). The pawn state `EPS_OnTBar` (26) is bit 25 of `XPawn.PawnStateFlags` (+0x0824), by 1c's native decode; on the game thread `XPawn.InPawnState(26)` also works.
- AI riders have the same fields plus `XPawn.AITBarPathObjectUseStatus` (+0x12BC, 2 = `TBUS_RidingOnTBar`). `XTBarSplineActor.ActorsRidingThisTBar` (+0x17E4) lists who is on a rail. Mounting is native.
- Every skyline verb is an unnumbered native, callable through ProcessEvent. Input handlers: `XPlayerController.XPerformGroundToTBarTransfer()`, `XJumpOffTBar()` and others (K2Override). RPCs: `ServerPerformGroundToTBarTransfer(XUsableTBarInfo)` and others; a ProcessEvent hook likely sees these (verify in a run). No script function attaches a pawn to a rail. `Actor.SetPhysics` is numbered (iNative 3970) and cannot be called.
- Kismet: BW fires `SkylineOn` / `SkylineOff` and EMP fires `TurnOnSkyline` / `TurnOffSkyline`. These toggle `XTBarSplineActor.IsEnabled` through `OnToggle`, and EMP's off event also runs `XSeqAct_DetachFromSkyline` on the player. ZEP hides the level `DLCA_ZEP_Skyline` in waves 8 and 12 (`UpdateSkylinesEnabled`). TWN never toggles its rails.

**1c friend or foe**
- Rule: `E = (XPawn.CurrentMesmerizedLevel > 0 || PawnStateFlags bit 55) ? XPawn.MesmerizedFactionID : XPawn.FactionID` (the game's own getter, disassembled). With `P` = the local player's `FactionID` and `T` = `XWorldInfo.GameConfig` (+0x0574) -> `CurrentFactionTable` (+0x0070) -> `Factions` (+0x0028, index = FactionID): ally if `E == P` or `E` is in `T[P].FriendlyFactionIDs`; enemy if `T[E].OtherFactionAggroTable` has an entry with `OtherFactionID == P` and `Aggro > 0`; else neutral. This ally/enemy test is derived from the table data; the game's own hostility test was not disassembled.
- CitC's only table is `Arc_XAIFactionTables.SPFactionTable_Default`. Ally IDs: 0 Players, 1 Mesmerized, 2 Elizabeth, 5 'Founders - PlayerAllied', 9 'Vox Populi - PlayerAllied', 15 PlayerAllies. Enemy IDs: 3 Founders, 6 'Founders - Assasins', 7 'Vox Populi', 10 'Vox Populi - Assassins', 13 'Neutral Assassins'. Neutral: 4, 8, 11, 12, 14. 255 = `FACTION_INVALID`.
- Possession does not change `FactionID` (+0x12BD) or `Faction`. It sets `CurrentMesmerizedLevel` (+0x4CB8, > 0), `MesmerizedFactionID` (+0x12BE, 1 Mesmerized), `MesmerizePermanent`, and, for non-permanent possession only, `TimePawnWillUnMesmerize` (+0x4CD0).
- Turrets are `XTurret` actors, not pawns, and have no controller. Their faction is `XTurret.FactionID` (+0x177D), their health `XReactiveActor.CurrentHealth` (+0x04B0) / `MaxHealth` (+0x04AC). Tear allies: "MOSQUITO" `Arc_TearPrefabs.Turret_GunBalloon.Turret_GunBalloon_Arc1` (Mesmerized); "GUN AUTOMATON" (PlayerAllies); "ROCKET AUTOMATON" (spawned as hacked, so Mesmerized, inferred). The Patriot ally is the `XHuman` pawn `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear`, held in `XSubstantiatableAISpawner.CurrentSpawnedPawn` (+0x14FC). Read `XTurret.FactionID` at run time, never the archetype name.
- Every CitC enemy is an `XHuman` with an `XAIController`; they differ only by archetype and `XPawn.CharacterType`. Wave enemies take their faction from the spawner: 'Founders - Assasins' on the Zeal (ZEP), 'Vox Populi' or Founders in BW, Founders in EMP and TWN (15 `XAIGroupSpawner`s in DLCA_TWN_Game set none). The spawner values were read directly; that the spawner writes them into `XPawn.Faction` is inferred. No script function sets or reads a faction. The only script-visible test is `XPawn.InPawnState` (`EPS_MesmerizedAny` = 22), an unnumbered native.

**1d clips**
- Reference set `GenMale_Unarmed_Animations.GenMale_UA_Locomotion_AnimSet`: `RigID = -932567970`, 69 `TrackBoneNames`, 76 clips. It holds the jump, fall and land clips. The game's AI jump (`Arc_XAIBase.XAI_BetaBase_JumpSelector`) plays `Leap_Intro_{Fwd,L90,R90,L180,R180}_untitled` -> `Leap_Takeoff_Fwd_untitled` -> `Leap_untitled` -> `Leap_Recovery_Fwd_untitled`.
- Skyline clips are in `GenMale_Unarmed_Animations.GenMale_UA_SkyLine_AnimSet` (same rig, 34 clips). Both sets are loaded in the hub and exported by DLCA_HUB_P and all four arena `_P` packages.
- No hook-hang clip and no full-body riding loop exist for this rig. Riding and hanging: `Tbar_StoppedIdle_untitled` (2.667 s); the two riding idles are additive layers only. Mount: `TBar_LatchAndSwing_Light_untitled`. Dismount: `TBar_DismountBase_untitled`. Air toward a rail: `GroundToTBar_Fall_Controlled_Base_untitled`. Fall: `Falling_Controlled_Base_untitled`. Land: `LandMedium_untitled`. Never play `LandLight_untitled` as a base pose (additive).
- Filter sets by `RigID` plus an identical `TrackBoneNames` list; the bone count alone passes wrong rigs. `GenMale_Base_Animations.GenMale_Skyline_SA_AnimSet` is not a riding set: it has 2 melee-victim clips. A lookup by name should also check `XSequenceAliasArray`.

**Appendix (0.10.0 by-name calls)**
- `Object.Abs` (iNative 186) and `Actor.Destroy` (279) are numbered natives. `XGameInfo.Killed` is a script function. Every other function 0.10.0 calls by name is an unnumbered native and callable through ProcessEvent; `Actor.SetHidden` is also not Final.

---

## 1a Elizabeth: pawn, controller, archetypes in Clash in the Clouds

### Key answers
- **Pawn** class `XCore.XHuman` (XHuman > XHumanoid > XPawn > Pawn > Actor > Object); **controller** class `XCore.XAIElizabethController` (XAIElizabethController > XAIController > AIController > Controller > Actor > Object). Hub run-time objects: `DLCA_Master_P.TheWorld.PersistentLevel.XHuman_1` and `DLCA_Master_P.TheWorld.PersistentLevel.XAIElizabethController_0` (ObjectDump, 2026-12-11). `XDLCBAIElizabethController` (Burial-at-Sea subclass) exists only as `XCore.Default__XDLCBAIElizabethController`: no archetype of it in any base or DLCA package, so CitC does not use it.
- **Archetypes used by CitC**: the spawn action uses pawn `Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia` (> `XAI_ElizabethAdult_Pawn` > `XAI_ElizabethBase_Pawn` > `Arc_XAIBase.XAI_HumanBase_Pawn`). That chain sets `DefaultControllerArchetype = Arc_XAIElizabeth.XAIElizabethController_Controller` (class XAIElizabethController), `CharacterType = XCT_Elizabeth` (2) and `Faction = Elizabeth`. **No DLCA-specific Elizabeth pawn/controller class or archetype exists**: the five CitC P maps carry copies of the base-game `Arc_XAIElizabeth` archetypes. The only DLCA-specific Elizabeth content is the opportunity `DLCA_Arc_XAIElizabeth_Opps.Combat_FinalWaveAI` (she marks the final AI of a wave), the pattern container `DLCA_Arc_XPatterns.Combat_PatternContainer_Elizabeth_Callouts`, and DLCA level packages.
- **She is spawned, not placed**: `Elizabeth_AdultLiz.TheWorld.PersistentLevel.Main_Sequence.XSeqAct_SpawnRadialAI_1` (remote event `SpawnLiz`), with `SpawnInfo.PawnArch = Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia`, `Faction = Elizabeth`, spawn point `XMarker_ElizabethInitialSpawnLocation` (Z=100000) at radius 200–1000. The `Elizabeth_Base` level then sets her **hidden, PHYS_None (inferred: newPhysics left at default 0) and god mode** (`SeqAct_ToggleGodMode` "Enable" → `XPawn.OnToggleGodMode` → `AddInvulnerableFlag(IF_GOD_MODE = 4)`; the 4 is read from the bytecode) before it teleports her to a marker or the player. `TeleportElizabethToPlayer` is fired in every arena (InterstitialRoom prefab in each `DLCA_*_Armory_Game`, `DLCA_{BW,ZEP,TWN}_IntroCam_Nar`, `DLCA_BW_Game`, `DLCA_EMP_GameB`), not only in BW.
- **Present in the hub and in all four arenas**: DLCA_HUB_P, DLCA_ZEP_P, DLCA_EMP_P and DLCA_TWN_P each fire remote event `ActivateElizabeth` once `Elizabeth_Base`/`Elizabeth_AdultLiz` are visible, and DLCA_BW_Game fires it on load. Each of the five P maps streams `Elizabeth_Base`, `Elizabeth_AdultLiz` and `Elizabeth_Awareness`. `Elizabeth_Base` spawns her only if `XSeqVar_ElizabethIsActive` is false, so (inferred) one pawn, living in DLCA_Master_P's persistent level, is reused across hub and arenas.
- **Same AI plumbing as enemies**: she inherits `XAIController.bIsSuspended` (+0x0254, one of 16 bools in that dword; take the mask from reflection). Her pawn has `XPawn.ActionModel` (+0x5400): `XActionModel` (hub: `XHuman_1.XActionModel_1`), and its `XActionModel.MovementModel` (+0x0E30) is an `XAIMovementModel` (`XHuman_1.XActionModel_1.XAIMovementModel_1`). Archetypes: `Arc_XAIElizabeth.XAI_Elizabeth*_Pawn.ActionModel0` / `.ActionModel0.XAIMovementModel0`. Behaviour tree `Arc_XAIElizabeth_Behavior.XAI_Elizabeth_BehaviorTree`, perception `Arc_XAIElizabeth.XAI_Elizabeth_PerceptionModel_V2`.
- **Finding her at run time**: (1) `XWorldInfo.ActiveElizabethPawn` (+0x0778) and `XWorldInfo.ActiveElizabethController` (+0x077C) on `DLCA_Master_P.TheWorld.PersistentLevel.XWorldInfo_0` (inferred to be set at spawn; not yet read live). (2) The only object of class `XAIElizabethController` whose path is in a level (`...PersistentLevel.XAIElizabethController_N`); read its `Controller.Pawn` (+0x01FC). [verifier fix: the hub ObjectDump also holds two other objects of that exact class, `XCore.Default__XAIElizabethController` and the archetype `Arc_XAIElizabeth.XAIElizabethController_Controller` (index 72455); skip both, e.g. by requiring the outer chain to contain a `Level`.] (3) Check on the pawn: `XPawn.CharacterType` (+0x12B8) == 2 (`XCT_Elizabeth`), `Object.ObjectArchetype` (+0x24) == `XAI_ElizabethAdult_Pawn_6Emporia` (the game's own patterns test "ArchIsA `Arc_XAIElizabeth.XAI_ElizabethBase_Pawn`"), and `XPawn.Faction` (+0x5418) == `Elizabeth`. `XWorldInfo.GetActiveElizabethPawn()` is an unnumbered native, so it can be called through ProcessEvent (game thread only).
- **Kismet switches**: `XSeqAct_SetElizabethAbilities` toggles 8 bits of `XAIElizabethAbilities` (WeaponToss, VigorAmmoToss, HealthToss, CoinToss, SystemicSmartTerrain, LizAggroDecoy, LizRes, LockPicking) through inputs Enable/Disable. Uses in CitC: the hub disables CoinToss; BW disables CoinToss and LizRes; ZEP enables Weapon/VigorAmmo/Health/CoinToss after its intro move. EMP and TWN do not use it. `XSeqAct_SetElizabethChameleon`, `XSeqAct_EnableDisableLizLocationGuide` and `XSeqAct_ForceLizToss` appear in **no** CitC package. Item tossing details: see 1a tosses.

---

### 1. Classes (parent chains, ClassDump presence)

| Class | Parent chain | ClassDump |
|---|---|---|
| XHuman | XHuman > XHumanoid > XPawn > Pawn > Actor > Object | yes |
| XAIElizabethController | XAIElizabethController > XAIController > AIController > Controller > Actor > Object | yes (line 9948; own props start +0x03F0) |
| XDLCBAIElizabethController | XDLCBAIElizabethController > XAIElizabethController > ... | yes (line 10153; class loaded, unused in CitC) |
| XActionModel | XActionModel > Object | yes |
| XAIMovementModel | XAIMovementModel > Object | yes |
| XAIElizabethIdlePerceptionState | > XAIIdlePerceptionState > XAIPerceptionState > Object | yes |
| XAIBehaviorElizabethMoveBesidePlayer | > XAIBehaviorBase > Object (also ...MoveDirectlyToPlayer, ...MoveToCoverNearPlayer; XAIBehaviorElizabethSmartTerrain > XAIBehaviorSmartTerrain) | yes |
| XElizabethAggroDecoy (the "decoy" tear) | > XTurret > XReactiveSkeletalMeshActor > XReactiveActor > Actor > Object | yes |
| XAIElizabethBanCoverVolume | > Volume > BRUSH > Actor > Object | yes |
| XAILizLocationGuideTrigger | > Actor > Object | yes |
| XAILizNavDestinationGoalMarker | > XMarker > Note > Actor > Object | yes |
| XPatternUObjectSet_ElizabethPawns | > XPatternUObjectSet_KeyCharacter > XPatternUObjectSet > XPatternValueResolver > XPatternSubobject > XPatternAtom > Object | yes |
| XPatternPredicateObj_IsAnElizabeth | > XPatternPredicateObj > XPatternPredicate > XPatternValueResolver > ... > Object | yes |
| XSeqVar_Elizabeth | > SeqVar_Object > SequenceVariable > SequenceObject > Object | yes |
| XSeqVar_ElizabethIsActive | > SeqVar_Bool > SequenceVariable > SequenceObject > Object | yes |

Other Liz classes in XCore (full list, from script DB): XAIElizabethAttackingPerceptionState, XAIElizabethSearchingPerceptionState, XAILizNavDestinationBreadCrumbMarker, XCamMode_LizRes, XClikHUDLizPromptImages, XPatternCommand_AIElizabethActivateOpportunity, XPatternCommand_TriggerLizTossOpportunity, XPatternContext_AIElizabethItemTossAvailable, `XPatternEvent_AIElizabeth*` (toss/view events), XPatternEvent_LizStarted/FinishedIdleOpportunity, `XPatternEvent_PlayerCaught*FromLiz`, XPatternFunction_AIElizabethVisibility, XPatternPredicateObj_IsPlayerOrElizabeth, XReactionPlayEffectOnLiz, XReactionRequestLizAction, XSeqAct_ElizabethForcePerceptionState, XSeqAct_EnableDisableLizLocationGuide, XSeqAct_ForceLizToss, XSeqAct_SetElizabethAbilities, XSeqAct_SetElizabethChameleon, XSeqAct_SetPlayerLizNavDestination, XSeqAct_TeleportElizabethToPlayer, XSeqEvent_AIElizabethHitLedgeTeleport, XSeqEvent_LizEntered/ExitedLocationGuideInnerCylinder, XSeqEvent_LizTossedCoin.

How found: `python -I lizclasses.py` (script DB scan for class names matching liz|elizabeth); `pkg.py class <C> "^$"`; `grep -n "class XCore.XAIElizabethController" ClassDump.txt`.

### 2. Controller: XAIElizabethController

**Which controller CitC uses, and why.** `XPawn.DefaultControllerArchetype` (+0x132C) is set on `Arc_XAIElizabeth.XAI_ElizabethBase_Pawn` to `Arc_XAIElizabeth.XAIElizabethController_Controller`, and the Adult and 6Emporia archetypes inherit it. That archetype's class is `XAIElizabethController`. It is exported in DLCA_HUB_P, DLCA_BW_P, DLCA_EMP_P, DLCA_TWN_P and DLCA_ZEP_P. The hub ObjectDump holds the instance `DLCA_Master_P.TheWorld.PersistentLevel.XAIElizabethController_0`. The export index has 20 exports of class XAIElizabethController/XDLCBAIElizabethController: 18 `Arc_XAIElizabeth.XAIElizabethController_Controller` (5 DLCA P maps + 13 base `S_*_P` maps), plus the two class defaults.

**Controller archetype defaults** (`Arc_XAIElizabeth.XAIElizabethController_Controller`, non-default values only): `BehaviorTreeDefinition = Arc_XAIElizabeth_Behavior.XAI_Elizabeth_BehaviorTree`, `PerceptionArchetype = Arc_XAIElizabeth.XAI_Elizabeth_PerceptionModel_V2` (states `XAIElizabethIdlePerceptionState_0`, `XAIElizabethSearchingPerceptionState_0`, `XAIElizabethAttackingPerceptionState_0`, `XAIEnragedPerceptionState_4`), `GammaEventDetector = ...XAIElizabethController_Controller.GammaEventDetector0`, `IdleOpportunityManager = Arc_XAIElizabeth.XAI_Elizabeth_IdleOpportunityManager`, `AutomaticTossTriggersActive = False`, `MaxFollowPlayerFailureTimeToTeleport = 1`, `AnimSetForLizToTossItems = Elizabeth_Animations.GenLiz_PlayerPickups_AnimSet`, `LizRes{Intro,Looping,Success,Failure}AnimNames = [PlayerRez_Intro_untitled] / [PlayerRez_LoopB_untitled] / [PlayerRez_Outro_untitled] / [PlayerRez_Outro_Fail_untitled]`, `InstantiationEffectContainer.VisualEffect = Arc_InstantiationFX.InstantiationLiz_FX`, `LizItemCalloutSpeech/InfusionItemCalloutSpeech/LockPickItemCalloutSpeech/AudioLogItemCalloutSpeech = ...XEffectSpeech_0/_7/_1/_9`, `EffectToPlayOnItemToCallout.VisualEffect = FX_LizLookat.LizLookat_FX`, 11 `LizPreSmartTerrainCalloutIdleOpportunities` / 11 `LizPreItemCalloutIdleOpportunities`, and 7 `AnimationForAngleToItemTable` rows. Also serialized (verifier addition): `InstantiationEffectTearPositionParameter = TearPosition`, and the curves `DistanceOffPathForSTSearchCurve`, `InitialDistanceToSTTeleportDelayCurve`, `PlayerMovingToNavDestinationExpectationInterpCurve` (XCurveFloat values not expanded here).

**Inherited from XAIController (relevant, ClassDump offsets):** `BehaviorTreeDefinition` +0x0244, `IdleRoleBehaviorTreeDefinition` +0x0248, `BehaviorTree` +0x024C, `BehaviorTreeData` +0x0250. Bitfield dword +0x0254 holds **16** bools (ClassDump order): `ThinkingBehaviorTree`, `CanRespondToFrob`, `bForceAdjustedAim`, `bHasSmartTerrainEffectSocketInfo`, `bLimitSmartTerrainSearchToEquippedState`, `bKismetSmartTerrainMultiPhaseCustomAnimRequestOnceOnly`, `TBarPathObjectAccident`, `AmOnNavMesh`, **`bIsSuspended`** (9th), `MoveAsideRequestsChanged`, `MoveAsideActive`, `IsIssuingMoveAsideCommand`, `MoveAsidePermitted`, `bUpdatedPerceptionAlways`, `bUpdatedBehaviorTree`, `bHasRightToContinueRatingVerts`; resolve the bit mask by reflection (do not count positions). [verifier fix: the earlier text listed only 5 of the 16, which suggested bIsSuspended was the 3rd bit.] Further: `PerceptionArchetype` +0x0258, `InstancedPerception` +0x025C, `GammaEventDetector` +0x0264. From Controller: `Pawn` +0x01FC, `bGodMode` +0x020C (bitfield). **She inherits bIsSuspended: yes.**

**Functions (own, all three):**

| Owner.Function(params) | iNative | Flags | ProcessEvent |
|---|---|---|---|
| XAIElizabethController.OnAIPerceptionStateChanged(`Object<XPawn>` ThePawn, `Byte<EAIPerceptionStateType>` OldPerceptionState, `Byte<EAIPerceptionStateType>` NewPerceptionState) | 0 | Final, Native, Public | callable; native, so a PE hook sees it only if something calls it through ProcessEvent (inferred). No script function references it (`pkg.py callers OnAIPerceptionStateChanged`) |
| XAIElizabethController.XPossess(`Object<Pawn>` inPawn) | 0 | Native, Public | callable; same note. Overrides `XAIController.XPossess` (same signature, iNative 0); script caller: `XAIController.Possess` (virtual call `*XPossess`) |
| XAIElizabethController.UnPossess() | 0 | Native, Public | callable; same note. Overrides `Controller.UnPossess`/`XAIController.UnPossess`; script callers (virtual `*UnPossess`): `Controller.Possess`, `Controller.OnPossess`, `Controller.ServerRestartPlayer`, `PlayerController.Possess`, `PlayerController.Reset`, `XPlayerController.ServerSpawnAs` |

No states. EAIPerceptionStateType: 0=EAIPST_None, 1=EAIPST_Idle, 2=EAIPST_Searching, 3=EAIPST_Attacking, 4=EAIPST_Enraged, 5=EAIPST_Suspicious.

**Enums used by its Byte properties** (numbers = values):
- EXLizCoverNearPlayerState: 0 EXLCNPS_Invalid, 1 EXLCNPS_MovingToPlayer, 2 EXLCNPS_SearchForCover, 3 EXLCNPS_TeleportToCover, 4 EXLCNPS_MovingToCover, 5 EXLCNPS_MovingToFallbackCover, 6 EXLCNPS_ArrivedAtCover, 7 EXLCNPS_ArrivedAtFallbackCover, 8 EXLCNPS_Covering, 9 EXLCNPS_FallbackCovering
- EXCoverStance (XGameUtils): 0 EXCS_Standing, 1 EXCS_Crouching
- EXMoveBesidePlayerState: 0 _IdlingNearPlayer, 1 _MovingWithPlayer, 2 _GoalSide (prefix EXMoveBesidePlayerState)
- EXMoveBesidePlayerIdleSubState: 0 _Idle, 1 _IdlyTryingToWanderIntoPlayerView, 2 _IdlyMovingTowardsTrackTarget, 3 _PlayerZoomed, 4 _PlayerTooClose, 5 _ComingToAStop, 6 _MovingToLocationGuide, 7 _PerformingIdleOppMovement
- EXMoveBesidePlayerMovingSubState: 0 _MovingToKeepUp, 1 _MovingToKeepUpComplicated, 2 _FollowPlayerOnTBar
- EXMoveBesidePlayerGoalSideSubState: 0 _MovingTowardPlayerNavDestination, 1 _ComingToAStop, 2 _StopOnPathAheadOfPlayer, 3 _GoalSideSmartTerrain
- EXLizItemTossState (own) and EXLizItemToTossType (owner XPlayerController): all values are in 1a tosses §2. [editor: duplicate value lists removed]
- EXRescuePlayerState (XGameUtils): 0 None, 1 Intro, 2 Looping, 3 Outro, 4 Success, 5 Failure (prefix EXRescuePlayerState_)
- EXActorVisibilityState (XPawnToActorVisibility): 0 AVS_Unknown, 1 AVS_Obstructed, 2 AVS_NotVisibleButHasClearLine, 3 AVS_HasClearLineButHidden, 4 AVS_HiddenInView, 5 AVS_Visible
- EXLizProceduralMouthState: 0 _Idle, 1 _Activated
- Other own enums (not used by fields): XItemToCalloutInProximityState, EXLizCoverFailureReason, EXLizTeleportToPlayerResult (0 Success, 1 PlayerOffNavMesh, 2 LizIsVisible, 3 LizIsUnderMatineeControl, 4 MoveFailed), EXLizCoverNearPlayerBehaviorState, EXAILiz_CoverVisibilityProcessState, EXAILiz_CoverDirectionState, EXAILiz_CoverInfoState, EBEMBP_BoostDirection.

**All own properties of XAIElizabethController (203; every one is in ClassDump).** The size column is the element size; `[n]` gives the static array dimension from the script DB. For a Bool, "decl #k" is its declaration order inside that dword. The bit mask is not in ClassDump: resolve it by reflection. Rows marked toss-related (`ItemToss*`, `*Toss*`, `Determined*TossParams`, `ItemsToCallout*`) are explained in 1a tosses §3.

| Offset | Size | Name | Type | Flags |
|---|---|---|---|---|
| +0x03F0 | 4 | VfTable_IXProximityOverlapListener | `Struct<Pointer>` | Const, Native, NoExport |
| +0x03F4 | 4 | IdleOpportunityManager | `Object<XAIIdleOpportunityManager>` | Edit, ExportObject, NeedCtorLink, NoClear, EditInline |
| +0x03F8 | 4 | MaxGroundSlopeAngleDegForSprinting | Float | Edit |
| +0x03FC | 12 | BufferedSurfaceNormalChecks | `Array<Struct<XLizCoverSurfaceNormalCheck>>` | Transient, NeedCtorLink |
| +0x0408 | 12 | BufferedGroundUnderCoverSurfaceChecks | `Array<Struct<XLizCoverGroundUnderCoverSurfaceCheck>>` | Transient, NeedCtorLink |
| +0x0414 | 12 | BufferedLateralShapeChecks | `Array<Struct<XLizCoverLateralShapeCheck>>` | Transient, NeedCtorLink |
| +0x0420 | 12 | BufferedVerticalShapeChecks | `Array<Struct<XLizCoverVerticalShapeCheck>>` | Transient, NeedCtorLink |
| +0x042C | 12 | BufferedGoToLocationChecks | `Array<Struct<XLizCoverGoToLocationCheck>>` | Transient, NeedCtorLink |
| +0x0438 | 12 | BufferedVisibilityChecks | `Array<Struct<XLizCoverVisibilityToPlayerCheck>>` | Transient, NeedCtorLink |
| +0x0444 | 12 | RegisteredLocationGuides | `Array<Object<XAILizLocationGuideTrigger>>` | Transient, NeedCtorLink |
| +0x0450 | 72 | RefreshedVerticiesWorkList | `Struct<XRefreshedVerticiesWorkList>` | Transient |
| +0x0498 | 4 | CoverPawnHeight | Float | Transient |
| +0x049C | 4 | CoverPawnRadius | Float | Transient |
| +0x04A0 | 48 | ClosestVertsAroundPlayerInfoArray1 | `Struct<XLizVertexInfo>` [32] | Transient |
| +0x0AA0 | 48 | ClosestVertsAroundPlayerInfoArray2 | `Struct<XLizVertexInfo>` [32] | Transient |
| +0x10A0 | 4 | ActiveVertsAroundPlayerArray | `Struct<Pointer>` | Native, Transient |
| +0x10A4 | 4 | PrevVertsAroundPlayerArray | `Struct<Pointer>` | Native, Transient |
| +0x10A8 | 4 | ClosestVertsAroundPlayerCount | Int | Transient |
| +0x10AC | 4 | PrevFrameClosestVertsAroundPlayerCount | Int | Transient |
| +0x10B0 | 72 | FallbackCoverInfoArray1 | `Struct<XLizFallbackCoverInfo>` [10] | Transient |
| +0x1380 | 72 | FallbackCoverInfoArray2 | `Struct<XLizFallbackCoverInfo>` [10] | Transient |
| +0x1650 | 4 | ActiveFallbackCoverInfoArray | `Struct<Pointer>` | Native, Transient |
| +0x1654 | 4 | PrevFallbackCoverInfoArray | `Struct<Pointer>` | Native, Transient |
| +0x1658 | 16 | LastKnownPlayerLocationOnNavMesh | `Struct<XFloatingPosition>` | Transient |
| +0x1668 | 16 | LastKnownLizLocationOnNavMesh | `Struct<XFloatingPosition>` | Transient |
| +0x1678 | 44 | CurrentCoverInfoVertexInUse | `Struct<XGraphVertexWeakPtr>` | Transient |
| +0x16A4 | 1 | CurrentCoverNearPlayerState | `Byte<EXLizCoverNearPlayerState>` | Transient |
| +0x16A5 | 1 | PrevCoverNearPlayerState | `Byte<EXLizCoverNearPlayerState>` | Transient |
| +0x16A6 | 1 | CurrentCoverStance | `Byte<EXCoverStance>` | Transient |
| +0x16A7 | 1 | MoveBesidePlayerState | `Byte<EXMoveBesidePlayerState>` | Transient |
| +0x16A8 | 1 | MoveBesidePlayerIdleSubState | `Byte<EXMoveBesidePlayerIdleSubState>` | Transient |
| +0x16A9 | 1 | MoveBesidePlayerMovingSubState | `Byte<EXMoveBesidePlayerMovingSubState>` | Transient |
| +0x16AA | 1 | MoveBesidePlayerGoalSideSubState | `Byte<EXMoveBesidePlayerGoalSideSubState>` | Transient |
| +0x16AB | 1 | ItemTossState | `Byte<EXLizItemTossState>` | Transient |
| +0x16AC | 1 | ItemToTossType | `Byte<EXLizItemToTossType>` | Transient |
| +0x16AD | 1 | LizResState | `Byte<EXRescuePlayerState>` | Edit |
| +0x16AE | 1 | LastPlayerToLizVisibilityState | `Byte<EXActorVisibilityState>` | Transient |
| +0x16AF | 1 | ProceduralMouthState | `Byte<EXLizProceduralMouthState>` | Transient |
| +0x16B0 | 4 | HasAvoidanceSnapshotForPathingToCover | Bool (decl #0) | Transient |
| +0x16B0 | 4 | CoverNearPlayerBehaviorThinking | Bool (decl #1) | Transient |
| +0x16B0 | 4 | IsRunningMoveBesidePlayerBehavior | Bool (decl #2) | Transient |
| +0x16B0 | 4 | MoveBesidePlayerBehaviorAllowsSmartTerrain | Bool (decl #3) | Transient |
| +0x16B0 | 4 | MoveBesidePlayerBehaviorAllowsGoldMomentSmartTerrain | Bool (decl #4) | Transient |
| +0x16B0 | 4 | AutomaticTossTriggersActive | Bool (decl #5) | Edit |
| +0x16B0 | 4 | ItemTossParamsValid | Bool (decl #6) | Transient |
| +0x16B0 | 4 | LizTossHasBeenForced | Bool (decl #7) | Transient |
| +0x16B0 | 4 | bSmartTerrainDefAllowsPreSmartTerrainOpportunity | Bool (decl #8) | Transient |
| +0x16B0 | 4 | RunningItemCalloutBehavior | Bool (decl #9) | Transient |
| +0x16B0 | 4 | CachedLizLocalEffectivePlayerLocationOnBollardIsValid | Bool (decl #10) | Transient |
| +0x16B0 | 4 | CachedLizLocalEffectivePlayerLocationForPathErrorIsValid | Bool (decl #11) | Transient |
| +0x16B0 | 4 | TeleportCoverLocationIsValid | Bool (decl #12) | Transient |
| +0x16B0 | 4 | bSystemicInstantationAnimationsAreDisabled | Bool (decl #13) | Transient |
| +0x16B0 | 4 | IsWillingToSubstantiate | Bool (decl #14) | 0 |
| +0x16B0 | 4 | IsRunningPlayerCentricMovementBehavior | Bool (decl #15) | 0 |
| +0x16B0 | 4 | bForceTeleportToPlayer | Bool (decl #16) | Transient |
| +0x16B0 | 4 | HeadIsVisible | Bool (decl #17) | Transient |
| +0x16B0 | 4 | TorsoIsVisible | Bool (decl #18) | Transient |
| +0x16B0 | 4 | FeetAreVisible | Bool (decl #19) | Transient |
| +0x16B0 | 4 | HeadWasVisibleLastFrame | Bool (decl #20) | Transient |
| +0x16B0 | 4 | TorsoWasVisibleLastFrame | Bool (decl #21) | Transient |
| +0x16B0 | 4 | FeetWereVisibleLastFrame | Bool (decl #22) | Transient |
| +0x16B0 | 4 | ShouldUpdateProceduralMouthRegisterThisFrame | Bool (decl #23) | Transient |
| +0x16B4 | 20 | CurrentCoverActionHandle | `Struct<XActionHandle>` | Transient |
| +0x16C8 | 20 | CurrentCoverWithItemActionHandle | `Struct<XActionHandle>` | Transient |
| +0x16DC | 20 | CurrentTossItemActionHandle | `Struct<XActionHandle>` | Transient |
| +0x16F0 | 20 | CurrentNonCombatTossItemActionHandle | `Struct<XActionHandle>` | Transient |
| +0x1704 | 4 | DurationInCoverAction | Float | Transient |
| +0x1708 | 4 | ItemTossAnimSequence | `Object<MorphemeAnimSequence>` | Transient |
| +0x170C | 4 | ItemHandOffAnimSequence | `Object<MorphemeAnimSequence>` | Transient |
| +0x1710 | 4 | CoverStandingWithItemAnimSequence | `Object<MorphemeAnimSequence>` | Transient |
| +0x1714 | 4 | CoverCrouchingWithItemAnimSequence | `Object<MorphemeAnimSequence>` | Transient |
| +0x1718 | 8 | ItemToTossAttachPoint | Name | Transient |
| +0x1720 | 4 | MaxPathDistanceMoveBesidePlayerAllowsForSTSearch | Float | Transient |
| +0x1724 | 4 | MaxDistanceOffPathMoveBesidePlayerAllowsForSTSearch | Float | Transient |
| +0x1728 | 12 | MoveBesidePlayerAllowedSmartTerrainTagTypes | `Array<XWeakReference<XSmartTerrainTag>>` | Transient, NeedCtorLink |
| +0x1734 | 4 | MaxDeltaZMoveBesidePlayerAllowsForSTSearch | Float | Transient |
| +0x1738 | 12 | MoveBesidePlayerGoldMomentStartTerrainTagTypes | `Array<XWeakReference<XSmartTerrainTag>>` | Transient, NeedCtorLink |
| +0x1744 | 4 | MoveBesidePlayerPreferredDistanceFromPlayerForGoldMomentSTSearch | Float | Transient |
| +0x1748 | 4 | MoveBesidePlayerRequiredMinDistanceFromPlayerForGoldMomentSTSearch | Float | Transient |
| +0x174C | 4 | MoveBesidePlayerMaxDistanceFromPlayerForGoldMomentSTSearch | Float | Transient |
| +0x1750 | 24 | DistanceOffPathForSTSearchCurve | `Struct<XCurveFloat>` | Edit, NeedCtorLink |
| +0x1768 | 24 | InitialDistanceToSTTeleportDelayCurve | `Struct<XCurveFloat>` | Edit, NeedCtorLink |
| +0x1780 | 4 | PostCombatDelaySmartTerrainSeconds | Float | Edit |
| +0x1784 | 4 | PostCombatDelaySmartTerrainEndTime | Float | Transient |
| +0x1788 | 4 | PostSuccessfulSmartTerrainDelaySeconds | Float | Edit |
| +0x178C | 4 | PostSuccessfulSmartTerrainEndTime | Float | Transient |
| +0x1790 | 4 | CombatComfortHeadingYawOffsetDegOverride | Float | Edit |
| +0x1794 | 4 | CombatArrivedInnerThresholdOverride | Float | Edit |
| +0x1798 | 4 | CombatArrivedOuterThresholdOverride | Float | Edit |
| +0x179C | 4 | MinDistanceAwayFromPlayerToEnterCover | Float | Edit |
| +0x17A0 | 4 | MaxDistanceAwayFromPlayerToEnterCover | Float | Edit |
| +0x17A4 | 4 | CoverAvoidanceConeMaxLength | Float | Edit |
| +0x17A8 | 4 | CoverAvoidanceConeAngle | Float | Edit |
| +0x17AC | 4 | CoverAvoidanceConeMaxLengthPadding | Float | Edit |
| +0x17B0 | 4 | MinDistanceBetweenPlayerPositionSamplesForCover | Float | Edit |
| +0x17B4 | 4 | VerticalFallbackCoverDistanceFromPlayer | Float | Edit |
| +0x17B8 | 4 | AcceptableLizScreenHeightRatioForTeleportingToCover | Float | Edit |
| +0x17BC | 4 | MinDistanceFromPlayerToConsiderTeleportingToCoverWhenLizIsNotVisibleButStillHasLOS | Float | Edit |
| +0x17C0 | 4 | MinDistanceFromPlayerToTeleportCover | Float | Edit |
| +0x17C4 | 4 | AcceptableDistanceFromPlayerToVertexWhenCalculatingEffectivePlayerLocationOnBollard | Float | Edit |
| +0x17C8 | 4 | MaxDistancePlayerToNavMeshToUsePlayerTraversalForCoverCalculations | Float | Edit |
| +0x17CC | 4 | PlayerLocationOnBollardTolerance | Float | Edit |
| +0x17D0 | 4 | MinDurationNoVisibleToPlayerToCreateItemToToss | Float | Edit |
| +0x17D4 | 4 | VisibleEnoughForItemToTossStartTime | Float | 0 |
| +0x17D8 | 8 | DefaultAttachPointForHoldingItemToToss | Name | Edit |
| +0x17E0 | 4 | AnimSetForLizToTossItems | `Object<MorphemeAnimSet>` | Edit |
| +0x17E4 | 260 | DeterminedWeaponTossParams | `Struct<XCatchWeaponParams>` | Transient, NeedCtorLink |
| +0x18E8 | 4 | DeterminedWeaponTossParamsArchetype | `Object<XWeapon>` | Transient |
| +0x18EC | 236 | DeterminedHealthTossParams | `Struct<XCatchHealthParams>` | Transient |
| +0x19D8 | 236 | DeterminedCoinTossParams | `Struct<XCatchCoinParams>` | Transient |
| +0x1AC4 | 236 | DeterminedVigorAmmoTossParams | `Struct<XCatchVigorAmmoParams>` | Transient |
| +0x1BB0 | 4 | WeaponTossChanceBonus | Float | Transient |
| +0x1BB4 | 4 | VigorAmmoTossChanceBonus | Float | Transient |
| +0x1BB8 | 4 | HealthTossChanceBonus | Float | Transient |
| +0x1BBC | 4 | CoinTossChanceBonus | Float | Transient |
| +0x1BC0 | 96 | CurrentTossedItemEffectSetup | `Struct<XCatchItemEffects>` | Transient |
| +0x1C20 | 4 | SpawnedItemToThrow | `Object<Actor>` | Transient |
| +0x1C24 | 4 | TimeRemainingForNonCombatItemToss | Float | Transient |
| +0x1C28 | 12 | LizResIntroAnimNames | `Array<Name>` | Edit, NeedCtorLink |
| +0x1C34 | 12 | LizResLoopingAnimNames | `Array<Name>` | Edit, NeedCtorLink |
| +0x1C40 | 12 | LizResSuccessAnimNames | `Array<Name>` | Edit, NeedCtorLink |
| +0x1C4C | 12 | LizResFailureAnimNames | `Array<Name>` | Edit, NeedCtorLink |
| +0x1C58 | 24 | InstantiationEffectContainer | `Struct<XEffectContainer>` | Edit |
| +0x1C70 | 8 | InstantiationEffectTearPositionParameter | Name | Edit |
| +0x1C78 | 4 | CurrentInstantiationTarget | `Object<Actor>` | Transient |
| +0x1C7C | 4 | TimeSinceLastPlayerPositionSample | Float | Transient |
| +0x1C80 | 16 | PlayerPositions | `Struct<XFloatingPosition>` [20] | Transient |
| +0x1DC0 | 4 | NumPositionsSampled | Int | Transient |
| +0x1DC4 | 4 | LastKynapseConnectivityResultToPlayer | Int | Transient |
| +0x1DC8 | 16 | LastPlayerPositionWhenKynapseConnected | `Struct<XFloatingPosition>` | Transient |
| +0x1DD8 | 4 | CachedApproxPathCostBetweenPlayerAndLiz | Float | Transient |
| +0x1DDC | 4 | TimeSinceLastPlayerPositionSampleForCover | Float | Transient |
| +0x1DE0 | 16 | PlayerPositionsForCover | `Struct<XFloatingPosition>` [5] | Transient |
| +0x1E30 | 4 | NumPositionsSampledForCover | Int | Transient |
| +0x1E34 | 28 | RunAheadToNavDestinationAtMinDistance | `Struct<XPlayerNavDestinationTimings>` | Edit |
| +0x1E50 | 28 | RunAheadToNavDestinationAtMaxDistance | `Struct<XPlayerNavDestinationTimings>` | Edit |
| +0x1E6C | 24 | PlayerMovingToNavDestinationExpectationInterpCurve | `Struct<XCurveFloat>` | Edit, NeedCtorLink |
| +0x1E84 | 12 | LizPreSmartTerrainCalloutIdleOpportunities | `Array<Struct<XLizSTCalloutForEmotion>>` | Edit, NeedCtorLink |
| +0x1E90 | 12 | LizPreItemCalloutIdleOpportunities | `Array<Struct<XLizSTCalloutForEmotion>>` | Edit, NeedCtorLink |
| +0x1E9C | 24 | PreSmartTerrainOpportunityHandle | `Struct<XAIIdleOpportunityHandle>` | Transient |
| +0x1EB4 | 4 | PrevPlayerDistanceToNavDestinationFromClosestPoint | Float | Transient |
| +0x1EB8 | 4 | PlayerDistanceToNavDestination | Float | Transient |
| +0x1EBC | 4 | PlayerDistanceToNavDestinationFromClosestPoint | Float | Transient |
| +0x1EC0 | 4 | LizDistanceToNavDestination | Float | Transient |
| +0x1EC4 | 4 | LizDistanceToNavDestinationFromClosestPoint | Float | Transient |
| +0x1EC8 | 4 | LizDistanceToNavPathIntersectionPoint | Float | Transient |
| +0x1ECC | 4 | PlayerDistanceToNavPathIntersectionPoint | Float | Transient |
| +0x1ED0 | 16 | LizClosestNavPathIntersectionPoint | `Struct<XFloatingPosition>` | Transient |
| +0x1EE0 | 16 | PlayerClosestNavPathIntersectionPoint | `Struct<XFloatingPosition>` | Transient |
| +0x1EF0 | 4 | LizStartVertIndexAfterIntersectionPointAlongPlayerNavPath | Int | Transient |
| +0x1EF4 | 4 | PlayerStartVertIndexAfterIntersectionPointAlongPlayerNavPath | Int | Transient |
| +0x1EF8 | 4 | PlayerMovingToNavDestinationExpectation | Float | Transient |
| +0x1EFC | 4 | TimestampOfNavData | Float | Transient |
| +0x1F00 | 32 | RunAheadNavDataSnapShot | `Struct<XLizNavData>` | Transient, NeedCtorLink |
| +0x1F20 | 4 | PostItemCalloutCooldownTimeSeconds | Float | Edit |
| +0x1F24 | 4 | ApproximateRadialDistanceFromPlayerToSearchForItems | Float | Edit |
| +0x1F28 | 4 | MaxDeltaZFromPlayerToSearchForItems | Float | Edit |
| +0x1F2C | 4 | ItemCalloutsProximityQueryHandle | Int | Transient |
| +0x1F30 | 4140 | ItemsToCalloutDataSet | `Struct<XItemsToCalloutCalculations>` | Transient, NeedCtorLink |
| +0x2F5C | 128 | SelectedItemToCallout | `Struct<XItemToCalloutInProximity>` | Transient |
| +0x2FDC | 12 | AnimationForAngleToItemTable | `Array<Struct<XItemAngleToAnimation>>` | Edit, NeedCtorLink |
| +0x2FE8 | 64 | SelectedAnimDataForItemToCallout | `Struct<XItemAngleToAnimation>` | Transient |
| +0x3028 | 4 | LizItemCalloutSpeech | `Object<XEffectSpeechBase>` | Edit, ExportObject, NeedCtorLink, EditInline |
| +0x302C | 4 | InfusionItemCalloutSpeech | `Object<XEffectSpeechBase>` | Edit, ExportObject, NeedCtorLink, EditInline |
| +0x3030 | 4 | LockPickItemCalloutSpeech | `Object<XEffectSpeechBase>` | Edit, ExportObject, NeedCtorLink, EditInline |
| +0x3034 | 4 | AudioLogItemCalloutSpeech | `Object<XEffectSpeechBase>` | Edit, ExportObject, NeedCtorLink, EditInline |
| +0x3038 | 24 | EffectToPlayOnItemToCallout | `Struct<XEffectContainer>` | Edit |
| +0x3050 | 4 | PlayerSmoothedSpeedSpringConstant | Float | Edit |
| +0x3054 | 32 | PlayerSmoothedSpeedSpring | `Struct<XNearCriticallyDampedSpring>` | Transient |
| +0x3074 | 4 | DefaultLizToPlayerAxisLengthWhileInCover | Float | Edit |
| +0x3078 | 4 | DefaultLizToPlayerConeAngle | Float | Edit |
| +0x307C | 4 | DefaultMinDistanceBetweenPlayerAndLizForCone | Float | Edit |
| +0x3080 | 4 | DefaultMaxNumHostilesWhenPlayerInsideCone | Int | Edit |
| +0x3084 | 4 | DefaultMaxNumHostilesWhenPlayerOutsideCone | Int | Edit |
| +0x3088 | 16 | CachedLizLocalEffectivePlayerLocationOnBollard | `Struct<XFloatingPosition>` | Transient |
| +0x3098 | 16 | CachedLizLocalEffectivePlayerLocationForPathError | `Struct<XFloatingPosition>` | Transient |
| +0x30A8 | 16 | CachedPlayerLocationOnBollard | `Struct<XFloatingPosition>` | Transient |
| +0x30B8 | 4 | PlayerInputDesiresMovement | Float | Transient |
| +0x30BC | 12 | CachedCollisionFilterInfo | `Struct<XCollisionFilterInfo>` | Transient |
| +0x30C8 | 4 | MostRecentFollowPlayerFailureTimestamp | Float | Transient |
| +0x30CC | 4 | FollowPlayerFailureStartTimestamp | Float | Transient |
| +0x30D0 | 4 | FollowPlayerSuccessTimestamp | Float | Transient |
| +0x30D4 | 16 | MostRecentFollowPlayerFailureLocation | `Struct<XFloatingPosition>` | Transient |
| +0x30E4 | 4 | AccumulatedFollowPlayerFailureTime | Float | Transient |
| +0x30E8 | 4 | MaxFollowPlayerFailureTimeToTeleport | Float | Edit |
| +0x30EC | 4 | HeadViewRadius | Float | Edit |
| +0x30F0 | 4 | TorsoViewRadius | Float | Edit |
| +0x30F4 | 4 | FeetViewRadius | Float | Edit |
| +0x30F8 | 4 | ViewDataNextTimeIndex | Int | Transient |
| +0x30FC | 4 | ViewDataTimeUntilNextStoreTime | Float | Transient |
| +0x3100 | 28 | HeadVisible | `Struct<BitArray_Mirror>` | Native, Transient |
| +0x311C | 28 | TorsoVisible | `Struct<BitArray_Mirror>` | Native, Transient |
| +0x3138 | 28 | FeetVisible | `Struct<BitArray_Mirror>` | Native, Transient |
| +0x3154 | 8 | HeadLineCheck | `Struct<XSpatialQueryHandle>` | Transient |
| +0x315C | 8 | TorsoLineCheck | `Struct<XSpatialQueryHandle>` | Transient |
| +0x3164 | 8 | FeetLineCheck | `Struct<XSpatialQueryHandle>` | Transient |
| +0x316C | 8 | FallBackMouthOpenNodeName | Name | Edit |
| +0x3174 | 4 | LizVoiceDecibelLevel | Float | Transient |
| +0x3178 | 4 | LizVoiceDecibleValueType | Int | Transient |
| +0x317C | 4 | PrevLizVoiceDecibelLevel | Float | Transient |
| +0x3180 | 4 | NonCombatForceTreeRevalidationCountdown | Float | Transient |
| +0x3184 | 4 | LastEndedKismetBehaviorTime | Float | Transient |
| +0x3188 | 12 | EffectsToPassPositionTo | `Array<Struct<XEffectToPassPositionTo>>` | Transient, NeedCtorLink |

**XDLCBAIElizabethController own properties (9, all in ClassDump). Not used in CitC.** The class adds chameleon and outfit options for Burial at Sea. ChameleonMode is a XLizChameleonMode: 0 LCM_Systemic, 1 LCM_ForceOn, 2 LCM_ForceOff. It has no functions.

| Offset | Size | Name | Type | Flags |
|---|---|---|---|---|
| +0x3194 | 12 | LizOutfitOverrides | `Array<Struct<LizOutfit>>` | Edit, NeedCtorLink |
| +0x31A0 | 4 | LizWillTossItemsWhenPlayerThreatened | Bool (decl #0) | Edit |
| +0x31A0 | 4 | bShouldChameleonWhenPlayerDoes | Bool (decl #1) | Edit |
| +0x31A0 | 4 | bShouldAlwaysChameleonInCombat | Bool (decl #2) | Edit |
| +0x31A0 | 4 | bShouldContinueToChameleonInCombat | Bool (decl #3) | Edit |
| +0x31A0 | 4 | PlayerHasUsedChameleonThisCombat | Bool (decl #4) | 0 |
| +0x31A0 | 4 | bShouldBreakChameleonWhenTossing | Bool (decl #5) | Edit |
| +0x31A4 | 4 | CurrentLizOutfitOverride | Int | 0 |
| +0x31A8 | 1 | ChameleonMode | `Byte<XLizChameleonMode>` | 0 |

How found: `pkg.py class XAIElizabethController` / `XDLCBAIElizabethController`, `pkg.py enum <name>`, ClassDump parsed into `classdump.json` (scratch) → `mktable2.py`; `awk -F'\t' '$3 ~ /^(XAIElizabethController|XDLCBAIElizabethController)$/' exports_index.tsv`; `pkg.py props DLCA_HUB_P.xxx "XAIElizabethController_Controller$"`; ObjectDump `grep "XAIElizabethController"`.

### 3. Pawn archetypes

**Archetypes in the CitC packages** (exported in DLCA_HUB_P, DLCA_BW_P, DLCA_EMP_P, DLCA_TWN_P and DLCA_ZEP_P, and loaded in the hub ObjectDump). Paths are exactly what a pawn's `ObjectArchetype` names:

| Archetype (full path) | Class | Archetype parent | Notable own values |
|---|---|---|---|
| `Arc_XAIElizabeth.XAI_ElizabethBase_Pawn` | XHuman | `Arc_XAIBase.XAI_HumanBase_Pawn` | `CharacterType = XCT_Elizabeth`; `DefaultControllerArchetype = Arc_XAIElizabeth.XAIElizabethController_Controller`; `Faction = Elizabeth`; `ActionModel = ...XAI_ElizabethBase_Pawn.ActionModel0`; `KynapseHandle = ...PawnKynapseHandle`; `DefaultInventoryArchetypes = [Arc_XAIElizabeth.XAI_Elizabeth_Weapon]` (XWeapon: InstantHit + Melee fire modes); `DefaultBaseEmotion = Arc_XAIElizabeth_Emotion.Emotion_LizIdle`; `DefaultCombatEmotion = ...Emotion_LizFear_Combat`; `JogSpeed = 580`; `SprintingPct = 1.452`; `WalkingPct = 0.376`; `BaseEyeHeight = 95`; `MaxStepHeight = 36`; `UseProximityCylinderRadius = 4000`; `UsablePriority = 2`; `SecondsWithoutHarmRequiredForShieldRecharge = 4.5`; `ShieldRechargeRate = 1.5`; `SpeakerInfo.VoiceTypeCollection = Arc_XGroup_AI.arc_VOGroup_Elizabeth`; `FootstepEffect = Arc_Footstep_SFX.FootstepEffects_HighHeels`; mesh `SkeletalMesh = None` |
| `Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn` | XHuman | `...XAI_ElizabethBase_Pawn` | `DefaultPostCombatEmotion = Arc_XAIElizabeth_Emotion.Emotion_LizAfterCombat_OldLiz`; `PostCombatEmotionDurationSeconds = 7`; mesh `Shared_Textures.Elizabeth_CHARACTERWRONG` |
| **`Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia`** (used by CitC) | XHuman | `...XAI_ElizabethAdult_Pawn` | `DefaultBaseEmotion = Arc_XAIElizabeth_Emotion.Emotion_LizDetermined`; mesh `Elizabeth_Corset.Elizabeth_Corset_6Emporia_RIG` (the corset mesh PLAN.md saw loaded in the hub) |

- **Health and god mode defaults:** none of the three Elizabeth archetypes sets health. They inherit from `Arc_XAIBase.XAI_HumanBase_Pawn`: `BaseHealthMax = 200` (XPawn +0x2558), `Health = 200` (Pawn +0x02AC), `HealthGrowth = 1.3` (XPawn +0x2530), `Faction = Founders` (overridden to Elizabeth). No archetype sets an invulnerable or god flag. God mode is switched on by Kismet after the spawn (§4): `XPawn.OnToggleGodMode(Object<SeqAct_ToggleGodMode> inAction)` (script, Defined|Public, 125 bytes) calls `XPawn.AddInvulnerableFlag(Byte<EInvulnerableFlag> Flag)` (iNative 0, Final|Native|Public). **The flag is IF_GOD_MODE (4), read from the bytecode** (verifier): every one of its five calls (Add for input 0 'Enable', Remove for input 1 'Disable', Has/Remove/Add for input 2 'Toggle') is followed by `24 04` = EX_ByteConst 4. `Controller.OnToggleGodMode` (script, sets `Controller.bGodMode` +0x020C) also exists; whether the native Kismet dispatch also calls it on her controller cannot be read statically. Run-time state lives in `XPawn.InvulnerableState` (+0x2178, Int, Transient; inferred to be a flag mask of `XPawn.EInvulnerableFlag`, whose values are listed in 1a tosses §2: 4 IF_GOD_MODE, 5 IF_CATCH_ITEM). The real health fields are `XPawn.XHealth` +0x25FC and `XHealthMax` +0x2600; their values for Elizabeth cannot be read statically.
- **ActionModel / MovementModel:** `...XAI_Elizabeth{Base,Adult,Adult_6Emporia}_Pawn.ActionModel0` is an `XActionModel`. Its `MovementModel` is `....ActionModel0.XAIMovementModel0` (class `XAIMovementModel`, the same class the enemies' `Arc_XAIBase.XAI_HumanBase_Pawn.ActionModel0.XAIMovementModel0` uses). Base values: `LocomotionConstraints.bCanSprintForwards = True`; trackers `AimTrackerDef = Arc_XAIElizabeth_Tracker.XAI_Elizabeth_Tracker_Aim`, `LookTrackerDef = ...XAI_Elizabeth_Tracker_Look`, `FaceTrackerDef = ...XAI_Elizabeth_Tracker_Face`, `EyeTrackerDef = ...XAI_Elizabeth_Tracker_Eye`, `PassiveTrackerTargetControllerDef = Arc_XAIElizabeth_Tracker.Controller.XAI_Elizabeth_TrackerController_Passive`. Offsets: `XPawn.ActionModel` +0x5400, `XActionModel.MovementModel` +0x0E30, `AimTrackerDef` +0x0E40, `AimTracker` +0x0E44, `LookTrackerDef` +0x0E48, `LookTracker` +0x0E4C, `FaceTrackerDef` +0x0E50, `EyeTrackerDef` +0x0E58. Hub instances: `DLCA_Master_P.TheWorld.PersistentLevel.XHuman_1.XActionModel_1` and `...XHuman_1.XActionModel_1.XAIMovementModel_1`. Her pawn also has the subobject `DLCA_Master_P.TheWorld.PersistentLevel.XHuman_1.KynapseBotHandle_1` (ObjectDump). [verifier fix: PLAN.md (Q7 crash notes, ~line 456) says the pawn's **KynapseHandle / KynapsePointer** was populated on XHuman_1 (Elizabeth) and XHuman_0 (player) and null only on the puppet XHuman_2; it says nothing about KynapseBotHandle_1 itself.]
- **Other Arc_XAIElizabeth objects in CitC P maps:** `XAI_Elizabeth_PerceptionModel` / `_V2` (XAIPerceptionModel), `XAI_Elizabeth_ConstraintConfig` (XKynapseConstraintConfig, `Ally_Radius = 200`), `XAI_Elizabeth_IdleOpportunityManager`, `Arc_XAIElizabeth_Default_IdleOppExecutionPref`, `XAI_Elizabeth_Weapon` (XWeapon), `XAI_Elizabeth_Weapon_TPModel` (XWeaponModelThirdPerson).
- **Base-game-only Elizabeth pawn archetypes** (not in any DLCA package, not used by CitC): `XAI_ElizabethYoung_Pawn` (`S_BW*`/`S_Fink*`/S_LizT_P), `XAI_ElizabethYoung_Pawn_1Pristine` (S_LizT_P), `_2Beach` (S_BW_P), `_3PostAmbush` (S_BW2/3_P), `_4Finkton` (`S_Fink*_P`), `XAI_ElizabethAdult_Pawn_8DarkPheonix` (S_CHU/S_DCOM/S_Lut_P). `XPawn.IsYoungLiz` (+0x06E0, bitfield) is not set on the adult chain.
- **Is there a CitC-specific (DLCA) Elizabeth class or archetype?** No pawn or controller one (verifier: no DLCA package exports any object of class `Class`, so CitC adds no script classes at all). DLCA-only Elizabeth objects: `DLCA_Arc_XAIElizabeth_Opps.Combat_FinalWaveAI` (XAIOpportunityMultiPhase, phases "A HUD marker appears on the final AI" with `LizHUDMarkers.LizHUDMarkers_GenericAlert_64` and "Liz looks toward the final AI"). It is started by `DLCA_Arc_XPatterns.Combat_PatternContainer_Elizabeth_Callouts.XPattern_AutomaticallyRun_0/_10.XPatternCommand_AIElizabethActivateOpportunity_*` in DLCA_ZEP_P, DLCA_BW_P, DLCA_EMP_Game and DLCA_TWN_Game. Also DLCA-only: the statue meshes (StaticMesh, gallery props, not pawns) `DLCA_Gallery_Elizabeth_Corset.Liz_Corset`, `DLCA_Gallery_Elizabeth_E3.Liz_E3_Demo`, `DLCA_Gallery_Elizabeth_OldLady.Liz_Old`, `DLCA_Gallery_Elizabeth_Student.Liz_Student`, `DLCA_Gallery_Elizabeth_Young.Liz_Young` [verifier fix: E3 was missing], the kinetoscope movie `DLCA_Arc_Kinetoscopes.DLCA_LizBegsForBooker` (TextureMovie) and the levels `DLCA_Hub_Liz`, `DLCA_Hub_LutLab_Liz` and `DLCA_BW_Liz_Tears`. `Elizabeth_Base/_AdultLiz/_Awareness.xxx` also exist in XGame; the DLCA copies differ in bytes, but both AdultLiz copies spawn `XAI_ElizabethAdult_Pawn_6Emporia`.
- **Which Elizabeth pawn archetypes are loaded in the hub** (verifier, ObjectDump): only `Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia` [72361], `...XAI_ElizabethAdult_Pawn` [72414] and `...XAI_ElizabethBase_Pawn` [72458] (plus `Elizabeth_Corset.Elizabeth_Corset_6Emporia_RIG` [95609]); no Young or 8DarkPheonix archetype is loaded. This supports (does not prove) ObjectArchetype = 6Emporia for XHuman_1.
- **The other Elizabeth level packages (DLC\DLCA)** (verifier, `pkg.py kismet` / `exports`): `Elizabeth_Awareness` has no spawn: 3 `XSeqAct_PatternContainerLoader` loading `Arc_XPattern_Elizabeth.*` containers (`PatternContainer_Elizabeth`, `PatternContainer_Elizabeth_Lockpicking`, `Combat_PatternContainer_Elizabeth_{Global,Seeing,CatchItem,Substantiation}`, `NonCombat_PatternContainer_Elizabeth_{Global,CatchCoin,Substantiation,PlayerStatCallOut,PlayerStatTrackers}`, `Containers.PatternContainer_LizTossTriggers`), 12 `XSeqAct_InstancePattern`, and remote events `Liz_CombatCallout_*` / `LizGlobal_LizStarted|FinishedSystemicST`. `DLCA_Hub_LutLab_Liz` has no Kismet ops; it holds 46 `XAIContextMarkerAILookAtInterestPoint` and 11 `XAIContextMarkerSmartTerrain` (look-at and smart-terrain markers for her). `DLCA_BW_Liz_Tears` holds 7 StaticMeshActors and 2 `XSeqAct_SubstantiateObject` (tear props). The base-game `XGame\...\Elizabeth_{Base,AdultLiz,Awareness}.xxx` differ in bytes from the DLCA copies; which copy the game loads cannot be read statically (unverified), but both AdultLiz copies spawn the same archetype.

How found: `awk -F'\t' '$3=="XHuman" && $4 ~ /^Arc_XAIElizabeth\./' exports_index.tsv`; `pkg.py props DLCA_HUB_P.xxx "^Arc_XAIElizabeth\."` (scratch `hub_arc_liz_props.txt`, `hub_liz_am.txt`); `pkg.py props DLCA_HUB_P.xxx "^Arc_XAIBase\.XAI_HumanBase_Pawn$"`; `pkg.py class XPawn Invulnerable`, `pkg.py func XPawn.OnToggleGodMode --refs`; `refs.py <each DLCA .xxx> "Combat_FinalWaveAI|..."` (scratch `refs_finalwave.txt`).

### 4. How she gets into the world (spawn chain), per CitC place

**Spawn and init (Elizabeth_Base + Elizabeth_AdultLiz, both DLC\DLCA, both streamed by all five CitC P maps):**
1. A level fires remote event `ActivateElizabeth`. That reaches `Elizabeth_Base...XSeqEvent_RemoteEvent_14`, which sets named bool `ElizabethShouldBeActive = True`, then `SeqAct_Gate_12`, then `SeqAct_Toggle_1` (enables `SeqEvent_PlayerSpawned_0`), then `SeqCond_CompareBool_0` on **`XSeqVar_ElizabethIsActive`**. If she is already active, it only logs. Otherwise, with `ElizabethShouldBeActive` true, it fires remote events `DisableLizSpawn` and then **`SpawnLiz`**.
2. `Elizabeth_AdultLiz...XSeqEvent_RemoteEvent_0` (`SpawnLiz`) triggers `XSeqAct_SpawnRadialAI_1`: `SpawnInfo = {PawnArch = Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia, bGiveDefaultLoot = False, bCanBeReapedByCorpseManager = False, Faction = Elizabeth}`, `Actor To Spawn Around = Elizabeth_AdultLiz.TheWorld.PersistentLevel.XMarker_ElizabethInitialSpawnLocation` (Tag `LizSpawnLocationMarker`, at X=2879.458 Y=-4111.976 Z=100000), MinRadius 200, MaxRadius 1000. It then fires remote event `LizSpawnComplete`.
3. `Elizabeth_Base` on `LizSpawnComplete`: `SeqAct_SetPhysics_1` (newPhysics not serialized, and `Engine.Default__SeqAct_SetPhysics` serializes none either, so 0 = PHYS_None, inferred) on XSeqVar_Elizabeth, then `SeqAct_ToggleHidden_0` input "Hide", then `SeqAct_AttachToActor_5` (attaches `Elizabeth_Base...Emitter_6` to bone `R_Grip`), then **`SeqAct_ToggleGodMode_0` input "Enable"**, then remote events `LoadLizPatterns`, `LoadLizFoundCashPattern` and `LizInitComplete`. In parallel it runs `XSeqAct_InstancePattern_0`, whose match fires `EnableLizSpawn`.
4. She is shown again by a teleport. On remote `TeleportLiztoMarker` (Instigator = the marker, stored in `SeqVar_Object_0` 'Liz Teleport Location'): `SeqCond_CompareObject_0` ('A != B') → `XSeqAct_AITeleport_0`, then `SeqAct_SetPhysics_0` (PHYS_Walking), then `SeqAct_ToggleHidden_1` input "UnHide", then remote `ElizabethWasTeleportedToMarker`. On remote `TeleportElizabethToPlayer`, if XSeqVar_ElizabethIsActive is true: `XSeqAct_TeleportElizabethToPlayer_0` (`PreferredDistanceFromPlayer = 1000`), then remote `ElizabethWasTeleportedToPlayer`. Unhiding on this path is inferred to happen natively. **Senders of `TeleportElizabethToPlayer`** (verifier; the name occurs in exactly 14 of the 194 DLCA packages): `DLCA_BW_Game` (on LizInitComplete), the prefab `DLCA_Prefabs.DLCA_InterstitialRoom_PFB` (2 senders, `XSeqAct_ActivateRemoteEvent_7` / `_78`; exported in DLCA_{BW,EMP,TWN,ZEP}_P, instanced in each `DLCA_*_Armory_Game` as `Prefabs.DLCA_InterstitialRoom_PFB_Seq`), `DLCA_{BW,ZEP,TWN}_IntroCam_Nar`, `DLCA_EMP_GameB`, plus Elizabeth_Base itself (receiver and console event). So she is teleported to the player in every arena, not only in BW.
5. Other Elizabeth_Base reactions. `ElizabethEntersCombat` → `XSeqAct_ToggleDontShootMeTarget_0` "Off". `ElizabethLeavesCombat` and `LizInitComplete` → "On"; this is `XPawn.bIsDontShootMeTarget` +0x06E8, bitfield. `ElizabethLockResources` → `XSeqAct_AIOpportunityResource_0` "Deferred Lock". `ElizabethUnlockResources` → "Unlock". `EnableLockpicking` / `DisableLockpicking` → `XSeqAct_SetElizabethAbilities_0` (Enable LockPicking) / `_1` (Disable LockPicking). Respawn: `SeqEvent_PlayerSpawned_0` 'Respawn Only' → TeleportElizabethToPlayer, gated by remotes `Liz_EnableTeleportOnPlayerDeath` / `Liz_DisableTeleportOnPlayerDeath`. `DeactivateElizabeth` → `SeqAct_Toggle_0` → `SeqAct_SetBool_13` (ElizabethShouldBeActive) → **`XSeqAct_DespawnAI_1`** → `UnloadLizPatterns` → `ElizabethIsDespawned`. No CitC level fires `DeactivateElizabeth`; only Elizabeth_Base itself and the console event `LizDebug_NukeLiz` can (verifier: the name `DeactivateElizabeth` occurs in no DLCA package name table except Elizabeth_Base; `ActivateElizabeth` occurs only in DLCA_BW_Game, DLCA_EMP_P, DLCA_EMP_Transition, DLCA_HUB_P, DLCA_TWN_P, DLCA_ZEP_P and Elizabeth_Base). Console events in Elizabeth_Base: `LizDebug_LaunchLiz`, `LizDebug_NukeLiz`, `TeleportElizabethToPlayer`, `LizDebug_Perception_{Systemic,NonCombat,Combat}`, `LizDebug_{Lock,Unlock}Resources` and others.

**Per place:**

| Place | Elizabeth present? | What its Kismet does with her |
|---|---|---|
| Hub `DLCA_HUB_P` (+ `DLCA_Hub_Liz`, `DLCA_Hub_LutLab_Liz`, `DLCA_HUB_Gallery_Game`, `DLCA_Hub_LutLab_Game`) | yes (`XHuman_1` in ObjectDump) | `SeqEvent_LevelLoaded_4` → `SeqAct_WaitForLevelsVisible_0` [Elizabeth_Base, Elizabeth_Awareness, Elizabeth_AdultLiz] → `ActivateElizabeth`. On `LizInitComplete`, or on load when XSeqVar_ElizabethIsActive is true: `TeleportLiztoMarker` (DLCA_HUB_P.TheWorld.PersistentLevel.XMarker_0 at X=51202.38 Y=-18263.63 Z=5321.11, Yaw 13504), then `XSeqAct_ElizabethForcePerceptionState_0` (State Systemic, bResetElizabethCombatPerceptionData=True), then `XSeqAct_SetElizabethAbilities_0` **Disable CoinToss**. DLCA_Hub_Liz: 7 `XSeqAct_SetPlayerLizNavDestination` driven by touch volumes and remotes `SetLizRunAhead_Museum` / `SetLizRunAhead_Lutece` (targets `XAILizNavDestinationGoalMarker_0/1/2`); `SendLizToTear` → `XSeqAct_SoftMoveAI_1` (MT_Jog to XMarker_25); `TearSubstantiated` → `XSeqAct_SoftMoveAI_0` (MT_Sprint to XMarker_26); arrival → `XSeqAct_AIChangeFocus_2` (`Arc_XAIElizabeth_Focus.LookAndFace`, emotion `Emotion_LizEnergized`). DLCA_HUB_Gallery_Game holds two `LizRez_B` prefab sequences (scripted behaviour, Interp, `TeleportLiztoMarker`) |
| Zeppelin `DLCA_ZEP_P` | yes | `SeqEvent_LevelLoaded_0` → WaitForLevelsVisible [Elizabeth_AdultLiz, Elizabeth_Base, DLCA_ZEP_Kyn] → `ActivateElizabeth`, which enables `XSeqEvent_RemoteEvent_13` (`LizInitComplete`, MaxTriggerCount 1). That runs `Sequence_21`: `TeleportLiztoMarker` (XMarker_2 at X=-256 Y=-3421 Z=10389), then `XSeqAct_BeginScriptBehavior_4`, then `XSeqAct_EndScriptBehavior_0`, then `XSeqAct_SetElizabethAbilities_3` **Enable WeaponToss, VigorAmmoToss, HealthToss, CoinToss**. `DLCA_ZEP_IntroCam_Nar` teleports her to its XMarker_3 |
| Battleship Bay `DLCA_BW_P` / `DLCA_BW_Game` | yes | DLCA_BW_Game `SeqEvent_LevelLoaded_2` → `ActivateElizabeth`; `LizInitComplete` → `TeleportElizabethToPlayer`, then `XSeqAct_SetElizabethAbilities_0` **Disable CoinToss, LizRes**. `DLCA_BW_Barge_1` `ResurrectionStation_PFB_Seq` teleports her to `XDynamicMarker_1`. `DLCA_BW_Liz_Tears` holds only tear props (`XSeqAct_SubstantiateObject`) |
| Emporia `DLCA_EMP_P` | yes | `SeqEvent_PlayerSpawned_0` → WaitForLevelsVisible [Elizabeth_Base, Elizabeth_AdultLiz] → `ActivateElizabeth`; `DLCA_EMP_Transition` also fires `ActivateElizabeth`; `DLCA_EMP_IntroCam_Nar` uses `TeleportLiztoMarker` (its XMarker_0) and scripted behaviour on XSeqVar_Elizabeth. No SetElizabethAbilities |
| Town Center `DLCA_TWN_P` | yes | `SeqEvent_PlayerSpawned_0` → WaitForLevelsVisible [Elizabeth_Base, Elizabeth_AdultLiz] → `ActivateElizabeth`; `DLCA_TWN_IntroCam_Nar` `TeleportLiztoMarker` (XMarker_0). No SetElizabethAbilities |
| All arenas (combat music) | – | `DLCA_Arc_XCombatMusic.DLCA_CombatMusicPackagedSequence` (exported in the 4 arena P maps): remote `StartedCombatMusic` → `SeqAct_Gate_8` → `XSeqAct_ElizabethForcePerceptionState_0` **State=Combat**; on the end path, `SeqAct_Delay_7` (2 s) → `_1` State=Systemic (default) with bResetElizabethCombatPerceptionData=True. The same two ops, with the same values, sit in `DLCA_Sound_Global...Main_Sequence.Sequence_3` and `DLCA_TWN_Sound_Global...Main_Sequence.Sequence_2` (wiring not traced there) |
| `DLCA_Reset_Level_P` | uses her | on load, teleports the player to XMarker_1; if XSeqVar_ElizabethIsActive is true, `TeleportLiztoMarker` (XMarker_0 at X=0 Y=1540.06 Z=136.40) |

Placed Elizabeth-related actors (not her): `XAIElizabethBanCoverVolume` (cover bans). [verifier fix: the earlier counts included prefab archetypes. Placed actors (`<Level>.TheWorld.PersistentLevel.XAIElizabethBanCoverVolume_N`): DLCA_EMP_Game 31, DLCA_BW_Game 20, DCLA_ZEP_Tear_Ship 19, DLCA_ZEP_Tear_Ext 13, DLCA_TWN_Geo_Rooftops 9 / Atrium 7 / Hotel 6, DLCA_BW_Barge_1 6, DLCA_BW_Zep 4, DLCA_BW_Game3 2, DLCA_EMP_GameB 2, and 1 each in DLCA_BW_Barge_4, DLCA_BW_Barge_C, DLCA_BW_Geo, DLCA_EMP_Brg7/Brg11/Brg12/Brg13, DLCA_EMP_Zep, DLCA_HUB_Gallery_Game. The 24 in DLCA_ZEP_P, 14 in DLCA_BW_P and 1 in DLCA_HUB_P are prefab archetypes such as `Arc_TearPrefabs.Cover_BrickWall.Cover_BrickWall_13Arc0`, not placed actors.] `XElizabethAggroDecoy` (the decoy tear, archetype `Arc_TearPrefabs.Decoy_Booker.Decoy_LizRoom_21Arc0` > `Arc_XElizabeth_CombatAssist.Tear_Decoy_Booker`, placed in DCLA_ZEP_Tear_Ship, DLCA_BW_Game, DLCA_EMP_Brg12/Game/Zep and DLCA_TWN_Geo_Atrium/Rooftops); `XAILizNavDestinationGoalMarker` (DLCA_Hub_Liz ×3, DLCA_ZEP_Armory_Game ×1); 2× `XSeqAct_SetPlayerLizNavDestination` in each `DLCA_*_Armory_Game` and in the `DLCA_Prefabs.DLCA_InterstitialRoom_PFB` prefab. Damage volumes and tesla-coil touches exclude her with `ExclusionList = [weak:Arc_XAIElizabeth.XAI_ElizabethBase_Pawn, weak:Arc_XPlayer.XPlayerPawn]`, which is an ArchIsA test.

How found: `pkg.py kismet Elizabeth_AdultLiz.xxx`; `pkg.py props Elizabeth_AdultLiz.xxx XSeqAct_SpawnRadialAI`; `refs.py <every DLCA .xxx> "XAI_Elizabeth(Base|Adult|Young)_Pawn|XAIElizabethController_Controller|XElizabethAggroDecoy" "^Arc_XAIElizabeth\."` (scratch `refs_all_dlca.txt`: the only PawnArch is the one above); `trace.py kfull/<level>.txt "EventName=(ActivateElizabeth|...)"` over the prior kismet dumps; `pkg.py dump <P>.xxx "^LevelStreaming"`; `pkg.py actors <file> "^XMarker$" <path>`; input-link names from `pkg.py props Engine.xxx "Default__SeqAct_Toggle(GodMode|Hidden)?$"` and `XCore.xxx "Default__XSeqAct_..."`.

### 5. Kismet actions about Elizabeth (class, properties, ClassDump offsets, CitC usage)

All are handled natively: none of these classes has a script function (no `Activated` in script). "Not used in any DLCA package" was re-checked exhaustively by the verifier: the class names `XSeqAct_SetElizabethChameleon`, `XSeqAct_EnableDisableLizLocationGuide` and `XSeqAct_ForceLizToss` occur in none of the 194 readable DLCA package name tables (`GuidCache_dlca.xxx` is empty and was skipped). Input and output names come from the class defaults in XCore.xxx.

| Class | Own properties (ClassDump offset, type) | Inputs / outputs / vars | Used in CitC |
|---|---|---|---|
| XSeqAct_SetElizabethAbilities | `AbilitiesToModify` +0x0084 `Struct<XAIElizabethAbilities>` (4 bytes, 8 bools: WeaponToss, VigorAmmoToss, HealthToss, CoinToss, SystemicSmartTerrain, LizAggroDecoy, LizRes, LockPicking); `AllAbilities` +0x0088 Bool decl #0; `ShouldCancelTossOnTossDisable` +0x0088 Bool decl #1 (default True) | in: 0 Enable, 1 Disable (consts INPUT_ENABLE_INDEX 0, INPUT_DISABLE_INDEX 1); no variable links (acts globally, inferred on `XWorldInfo.CurrentElizabethAbilities`) | hub (Disable CoinToss), ZEP (Enable Weapon/VigorAmmo/Health/CoinToss), BW_Game (Disable CoinToss+LizRes), Elizabeth_Base (LockPicking on/off) |
| XSeqAct_SetElizabethChameleon | none | in: 0 'Force On', 1 'Force Off', 2 Systemic | **not used in any DLCA package** |
| XSeqAct_TeleportElizabethToPlayer | `PreferredAngleRelativeToPlayerFacing` +0x0084 Float (def 180); `HalfAngleSpread` +0x0088 (def 45); `PreferredDistanceFromPlayer` +0x008C (def 500); `bNoFailTeleporting` +0x0090 Bool #0 (def True); `bOperationFinished` +0x0090 Bool #1; `TeleportRetryDelay` +0x0094 (def 0.25); `TeleportRetryCountdown` +0x0098; `DoNotTeleportBehindActor` +0x009C `Object<Actor>`; `ReferenceAxisOfDoNotTelportBehindActor` +0x00A0 `Byte<DoNotTeleportBehindActorAxis>` (0 _X, 1 _Y, 2 _Z, 3 _X_Negative, 4 _Y_Negative, 5 _Z_Negative) | in: 0 In, 1 Cancel; out: 0 Out, 1 Success, 2 Failure; var 'Do Not Teleport Behind Actor (Optional)' | only `Elizabeth_Base...XSeqAct_TeleportElizabethToPlayer_0` (Preferred 1000), reached by remote `TeleportElizabethToPlayer` (fired by DLCA_BW_Game, the InterstitialRoom prefab in every arena, DLCA_{BW,ZEP,TWN}_IntroCam_Nar and DLCA_EMP_GameB; see §4 step 4) [verifier fix: was "fired by DLCA_BW_Game" only] |
| XSeqAct_ElizabethForcePerceptionState | `State` +0x0084 `Byte<EXElizabethForcedPerceptionState>` (0 _Systemic, 1 _NonCombat, 2 _Combat); `bResetElizabethCombatPerceptionData` +0x0088 Bool | in: default; no variable links (`VariableLinks = []` in the class default, so it acts globally, inferred on `XWorldInfo.ElizabethForcedPerceptionState`) | hub (Systemic+reset), combat-music sequences in all arenas (Combat / Systemic+reset), Elizabeth_Base debug consoles |
| XSeqAct_EnableDisableLizLocationGuide | `bDisableLocationGuides` +0x0084 Bool | in: default; var 'Location Guides' (SeqVar_Object, PropertyName `Targets`) [verifier addition] | **not used in any DLCA package** |
| XSeqAct_SetPlayerLizNavDestination | `TargetObject` +0x0084 `Object<Actor>` | in: 0 Set, 1 Clear [verifier addition]; var 'Target' (PropertyName `TargetObject`) | DLCA_Hub_Liz ×7; each `DLCA_*_Armory_Game` ×2; InterstitialRoom prefab ×2 |
| XSeqAct_ForceLizToss (toss, see 1a tosses §9; parent SeqAct_Latent) | `ItemType` +0x0094 `Byte<EXLizItemToTossType>`; `WeaponOverride` +0x0098 `Object<XWeapon>` [verifier addition] | – | **not used in any DLCA package** |
| XSeqVar_Elizabeth | none (SeqVar_Object resolved natively, inferred to the active Elizabeth pawn) | – | hub ×6, Hub_Liz ×3, Gallery ×12, ZEP_P ×3, DLCA_{EMP,TWN,ZEP}_IntroCam_Nar ×4 each (DLCA_BW_IntroCam_Nar: none) [verifier fix], Elizabeth_Base ×17, Awareness ×2 |
| XSeqVar_ElizabethIsActive | none (SeqVar_Bool resolved natively) | – | hub, Reset_Level_P, Elizabeth_Base ×4 |

World-level state (class `XWorldInfo`; CitC instance `DLCA_Master_P.TheWorld.PersistentLevel.XWorldInfo_0`). Bitfield dword +0x0594 holds, among 8 bools, `LizCoinBudgetUsedInitialized`, `ShouldTeleportLizDueToLevelStreamingOut`, `ShouldTeleportLizDueToHittingLedgeTeleport` and `ElizabethIsSpeaking` (bits by reflection). Further fields: `CachedLizNavDataGoalActor` +0x0644; `DefaultElizabethAbilities` +0x066C `Struct<XAIElizabethAbilities>` (class default: all 8 True; DLCA_Master_P's XWorldInfo_0 does not override it); `LizCoinBudgetMax` +0x0670; `DefaultLizCoinBudgetUsed` +0x0674; `LizCoinBudgetUsed` +0x0678; `LizTossedCoinKismetEventList` +0x067C; **`CurrentElizabethAbilities` +0x0688** (Struct, 4 bytes); **`ElizabethForcedPerceptionState` +0x068C** `Byte<EXElizabethForcedPerceptionState>`; **`ActiveElizabethSpawnInfo` +0x0690** `Struct<AISpawnInfo>` (232 bytes; first members GammaPack, **PawnArch**, ...; internal struct offsets not in ClassDump); **`ActiveElizabethPawn` +0x0778** `Object<XPawn>` Transient; **`ActiveElizabethController` +0x077C** `Object<XAIElizabethController>` Transient; `ActiveLizTeleportToPlayerKismetAction` +0x0780; `RegisteredElizabethBanCoverVolumes` +0x0784. Functions: `XWorldInfo.GetActiveElizabethPawn()` → `Object<XPawn>` (return), iNative 0, Final|Native|Public, callable via ProcessEvent. `XWorldInfo.OnElizabethPawnDestroyed(Object<Actor> InActor)`, iNative 0, Final|Native|Private (inferred to be the destroy callback that clears ActiveElizabethPawn). Verifier notes: no script function references `GetActiveElizabethPawn`, `ActiveElizabethPawn` or `ActiveElizabethController` (`pkg.py callers` returns nothing), so they are set and read only by native code. The hub ObjectDump also holds `DLCA_HUB_P.TheWorld.PersistentLevel.XWorldInfo_0` and other streamed levels' WorldInfos (e.g. `DLCA_Hub_LutLab_Liz...XWorldInfo_2`); read the one of the map `DLCA_Master_P` (PLAN.md: the map name stays DLCA_Master_P in hub and arenas).

How found: `pkg.py class XSeqAct_*`; consts from `scriptdb.json["consts"]`; `pkg.py props XCore.xxx "^XCore\.Default__(XSeqAct_...)$" --depth 4`; `python -I cd.py XWorldInfo "Liz|Elizabeth"` (ClassDump); `pkg.py func XWorldInfo.GetActiveElizabethPawn`; `pkg.py props XCore.xxx "^XCore\.Default__XWorldInfo$"`; `pkg.py props DLCA_Master_P.xxx "PersistentLevel\.XWorldInfo_[0-9]+$"`; export-index counts per package (scratch `dlca_lizops_counts.tsv`).

### 6. How an observer finds her at run time (read-only)

| Way | Exact names / offsets | Status |
|---|---|---|
| World pointer | `XWorldInfo.ActiveElizabethPawn` +0x0778, `.ActiveElizabethController` +0x077C on the XWorldInfo of `DLCA_Master_P` | field names and offsets read; that they are filled at spawn is inferred (Transient, native) |
| Controller class | the only object whose class is exactly `XAIElizabethController` and whose path is in a level (hub: `DLCA_Master_P.TheWorld.PersistentLevel.XAIElizabethController_0`, ObjectDump index 121005); `Controller.Pawn` +0x01FC → pawn. Skip `XCore.Default__XAIElizabethController` (2575) and the archetype `Arc_XAIElizabeth.XAIElizabethController_Controller` (72455): both are also loaded objects of that exact class | read from ObjectDump/ClassDump |
| Pawn class + type byte | class `XHuman`; `XPawn.CharacterType` +0x12B8 == 2 (`XCT_Elizabeth`; enum `XFactionMember.EXCharacterType`, all values in 1c §2) | value from archetype |
| Archetype | `Object.ObjectArchetype` +0x24 → `Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia` (chain → `XAI_ElizabethAdult_Pawn` → `XAI_ElizabethBase_Pawn`); test "chain contains XAI_ElizabethBase_Pawn" like the game's own ArchIsA patterns and exclusion lists | spawn archetype read; the live ObjectArchetype of XHuman_1 is not in ObjectDump (inferred) |
| Other markers | `XPawn.Faction` +0x5418 (FName) == `Elizabeth`; `XPawn.DefaultControllerArchetype` +0x132C == `Arc_XAIElizabeth.XAIElizabethController_Controller`; `Pawn.Controller` +0x0218 → XAIElizabethController | read from archetype |
| Pattern helpers | `XPatternUObjectSet_ElizabethPawns` (props `bAllowScriptedBehaviorMode`, `bAllowMatineeMode` at +0x009C), `XPatternPredicateObj_IsAnElizabeth` (`bInvertTest` +0x00A4), `XPatternUObjectSet_KeyCharacter` | the test is native code and cannot be read statically |
| Call (game thread) | `XWorldInfo.GetActiveElizabethPawn()` via ProcessEvent | unnumbered native, callable |

Related player-side fields (XPlayerController, ClassDump): `LizSubstantiationEffect` +0x0D1C, `LizSubstantiationDelay` +0x0D38, `LizFailedSubstantiationEffect` +0x0D54, `MaxTimeLizWillWaitForNonCombatItemToss` +0x1378, `DefaultLizResCameraModeArchetype` +0x1488, `LizResOffsetFromPlayer` +0x148C, `GetItemFromLizMode` +0x14A8 `Byte<XGetItemFromLizMode>`, `LizResCameraMode` +0x14B8, `LizNavData` +0x1694 `Struct<XLizNavData>`, `LizNavPlayerPredictionModel` +0x16B4. XPawn (player side): `LizResurrectionChanceAttrib` +0x45C0, `MaxLizResRescuableTime` +0x4BB4, `PawnDownedLizResState*` +0x0908..+0x0A28. XGameInfo: `bIsLizTraversalFixEnabled` +0x03B4 (bitfield). XCheckpoint: `ElizabethRecord` +0x0120 `Struct<XElizabethRecord>` (332 bytes). Non-CitC: `XDLC2AIController.bAvoidLizInChameleon`, `XDLC2Pawn.DesiredLizOutfitAttrib`, `XDLC2PlayerController.EnemiesThatCanSeeLizThreaten` (DLC2 classes, not the CitC controller `XPlayerControllerSPChallenge`).

How found: `python -I lizmembers.py "Liz|Elizabeth|ELIZ|Eliz"` (case-sensitive member scan of the script DB, scratch `lizmembers.txt`); `python -I cd.py <Class> <regex>` over the ClassDump; `pkg.py enum "XCharacterType|EXCharacterType"`; `refs.py` exclusion-list hits (scratch `refs_all_dlca.txt`).

### 7. Not readable statically (one line each)
- Which object `XHuman_1.ObjectArchetype` names at run time. It is inferred to be `XAI_ElizabethAdult_Pawn_6Emporia`, because that is the only Elizabeth spawn action in the loaded packages and its corset mesh is loaded in the hub.
- Run-time values of `XHealth`/`XHealthMax`, `InvulnerableState`, `CurrentElizabethAbilities` and `ActiveElizabeth*`: read them live with `tools/recon/live.py`.
- What the native `XPatternUObjectSet_ElizabethPawns`, `XPatternPredicateObj_IsAnElizabeth`, `XSeqVar_Elizabeth` and `XSeqVar_ElizabethIsActive` test (native C++).
- ~~Which `EInvulnerableFlag` `XPawn.OnToggleGodMode` passes~~ **Resolved by the verifier**: IF_GOD_MODE (4), read from the raw bytecode (`EX_ByteConst 0x24, 0x04` after each `AddInvulnerableFlag`/`RemoveInvulnerableFlag`/`HasInvulnerableFlag` call; helper `verify_p1a_liz_core\godmode_bytes.py`). Still unverified: that `InvulnerableState` is a bit mask of `1 << flag` (native code).
- Whether `SeqAct_ToggleGodMode` on `XSeqVar_Elizabeth` also reaches `Controller.OnToggleGodMode` (sets `Controller.bGodMode`) on her controller: native dispatch, not readable statically.

### 8. Verifier notes (adversarial check, 2026-12-14)
- Re-checked with the tools: all 203 + 9 own-property rows of XAIElizabethController / XDLCBAIElizabethController (offset, size, type, flags, static-array dim, Bool declaration order) against ClassDump and `pkg.py class`: no mismatch. All 19 enum tables used in the section, the 3 controller functions (iNative 0, flags), XWorldInfo/XPawn/XActionModel/XPlayerController/XGameInfo/XCheckpoint offsets, the Kismet-class offsets, defaults and input/output names, the three pawn archetypes' values, the controller archetype, the spawn action, the marker locations, every per-place Kismet chain in §4 (hub, ZEP, BW_Game, EMP, TWN, Reset_Level_P, Hub_Liz, combat-music sequence) and the export-index counts: confirmed, except the items marked "verifier fix".
- Fixed: (1) "only non-default object of class XAIElizabethController" (the archetype is one too); (2) the +0x0254 bitfield has 16 bools, not 5; (3) TeleportElizabethToPlayer is fired in all arenas, not only BW; (4) XAIElizabethBanCoverVolume "placed" counts included prefab archetypes; (5) XSeqVar_Elizabeth is not in DLCA_BW_IntroCam_Nar; (6) PLAN.md says KynapseHandle/KynapsePointer (not KynapseBotHandle_1) were non-null; (7) E3 statue mesh was missing. Resolved: the god-mode flag is IF_GOD_MODE (4) (bytecode). Added: missing Kismet link names, ForceLizToss props, script callers of XPossess/UnPossess, Awareness/LutLab_Liz/BW_Liz_Tears contents, loaded-archetype evidence.
- How found (verifier, scratch `dist\recon-0.11.0\verify_p1a_liz_core\`): `cdp.py <Class> <regex>` (ClassDump parser, walks parents); `chk_table.py` + `chk_types.py` (row-by-row check of the property tables against ClassDump and `pkg.py class`); `pkg.py enum "\.<Enum>$"`; `pkg.py props XCore.xxx "^XCore\.Default__(XSeqAct_...)$" --depth 4` and `Engine.xxx "^Engine\.Default__(SeqAct_Toggle|SeqAct_ToggleGodMode|SeqAct_ToggleHidden|SeqAct_SetPhysics)$"`; `pkg.py kismet <level>.xxx` for Elizabeth_Base/AdultLiz/Awareness, DLCA_HUB_P, DLCA_ZEP_P, DLCA_BW_Game, DLCA_EMP_P, DLCA_TWN_P, DLCA_Reset_Level_P, DLCA_Hub_Liz, DLCA_ZEP_Armory_Game, DLCA_ZEP_IntroCam_Nar, DLCA_EMP_GameB, DLCA_BW_Barge_1; `namescan.py <names...>` (name tables of all DLCA packages); `godmode_bytes.py OnToggleGodMode XPawn` (raw bytecode); `pkg.py callers "\*?(XPossess|UnPossess)$"`; `awk -F'\t'` over exports_index.tsv; `grep` over ObjectDump.txt.

---

## 1a tosses: Elizabeth tossing supplies to the player

### Key answers
- **The whole toss system is native C++.** No script function anywhere starts a toss, catches an item or gives it to the player (`callers 'Toss|CatchItem|ItemToCatch|LizCoin|GetItemFromLiz|ElizabethAbilit|EXLizItem'` = no hits; `XAIElizabethController` declares only 3 functions, none about tossing). No toss-specific UFunction exists, so a ProcessEvent hook cannot see offer / throw / catch **by name**. Whether the native grant passes through generic `Native|Event` UFunctions (which native code invokes through ProcessEvent), e.g. `XPlayerController.ClientAdjustCurrency` or `XPlayerController.ClientAcquireLootItem`, cannot be read statically (unverified; see 5). The reliable route is **reading memory** (fields below).
- **State lives in two places:** `XAIElizabethController.ItemTossState` (+0x16AB, `EXLizItemTossState` 0..9) + `ItemToTossType` (+0x16AC, `EXLizItemToTossType`: 1 Weapon, 2 VigorAmmo, 3 Health, 4 Coin) on Elizabeth's controller, and `XPlayerController.CurrentActiveCatchItemMode` (+0x14AA, `EXItemCatchMode` 0..3), `TypeOfSpawnedItemToCatch` (+0x14A9), `SpawnedItemToCatch` (+0x14DC) on the player's controller. The prompt is in the HUD widget: `XClikHUDButtonActionFeedback.CurrentlyDisplayedButtonActionHUDPromptType` (+0x0195, `EHUDPromptType`: 4 LizCatchAmmo, 5 LizCatchEveAmmo, 6 LizCatchHealth, 8 LizCoin).
- **There is no "armor" toss type.** The enum has only Weapon / VigorAmmo / Health / Coin. The pattern events named `...Armor...` are the **health** toss (pattern `OfferItemHealth` uses `XPatternEvent_AIElizabethArmorTossAvailable`).
- **Amounts are set by the active `XDifficultyRuleSet`** (inferred from the field names; the catch params' loot definitions also carry amounts, e.g. salts 100 vs the rule set's 75, and which one wins is not readable statically), and CitC always uses `DLCA_Arc_DifficultyRuleSets.Difficulty_DLCA` (archetype `Arc_DifficultyRuleSets.Difficulty_Hard`) for all 5 difficulty slots: salts `LizVigorAmmoTossAmount` = 75, health `LizHealthBatteryTossAmount` = 1, weapon ammo `PercentMaxWeaponAmmoForTossedWeapon` = 0.4, **coins `LizCoinTossAmountRange` = 0..0, `MaxIdealCashAmount` = 0, `ChanceToThrowCoinsWhenNoIdealValue` = 0** (coin tosses are zeroed in CitC).
- **Cooldowns:** rule-set values `WeaponTossCooldown` 30, `HealthTossCooldown` 40, `VigorAmmoTossCooldown` 30, `CoinTossCooldown` 60 (class default), `LizPostItemTossAdditionalCooldownTime` 60; live countdowns are `XPlayerController.CurCatchWeaponCooldownTime` (+0x116C), `CurCatchHealthCooldownTime` (+0x1370), `CurCatchCoinCooldownTime` (+0x1374), `CurCatchVigorAmmoCooldownTime` (+0x1468).
- **What starts a toss:** the pattern command `XPatternCommand_TriggerLizTossOpportunity` (fields `Type`, `ProbabilityModifier`, `TriggerRejectionPattern`) in container `Arc_XPattern_Elizabeth.Containers.PatternContainer_LizTossTriggers` (6 patterns: Player Low Health / Low Salt / Low Ammo / Engaged Alpha / Left Vending / Gained Cash From Container), or Kismet `XSeqAct_ForceLizToss` (not used in any DLCA package). The archetype `Arc_XAIElizabeth.XAIElizabethController_Controller` sets `AutomaticTossTriggersActive = False`.
- **Enable / disable:** Kismet `XSeqAct_SetElizabethAbilities` (inputs `Enable` = 0, `Disable` = 1; struct `XAIElizabethAbilities`: `WeaponToss`, `VigorAmmoToss`, `HealthToss`, `CoinToss`, ...) writes `XWorldInfo.CurrentElizabethAbilities` (+0x0688). CitC: hub disables `CoinToss`; DLCA_BW_Game disables `CoinToss` + `LizRes`; DLCA_ZEP_P enables all four tosses; EMP and TWN have no such action. Because the live world stays `DLCA_Master_P` (one `XWorldInfo_0`) while the hub and arenas stream in and out (PLAN.md), EMP / TWN most likely keep the hub's state (`CoinToss` off, the rest True), not the all-True defaults (inferred).
- **Pattern events** (`XPatternEvent_AIElizabeth*`, `XPatternEvent_PlayerCaught*FromLiz`) are raised and matched natively inside `XPatternMatcher`; the only script-visible exit is the delegate `XPatternMatcher.OnPatternMatched(Name PatternName, Name FilterName, out Array Parameters)` and Kismet `XSeqEvent_PatternMatched`; no DLCA Kismet listens to a toss pattern.

---

### 1. Classes

| Class | Parent chain | In ClassDump | Script functions |
|---|---|---|---|
| `XCore.XAIElizabethController` | XAIElizabethController > XAIController > AIController > Controller > Actor > Object | yes | 3 functions, all unnumbered natives (iNative 0): `OnAIPerceptionStateChanged`, `UnPossess`, `XPossess`; full signatures in 1a Elizabeth §2. None about tossing |
| `XCore.XDLCBAIElizabethController` | > XAIElizabethController > ... | yes | none. Burial at Sea class; no instance in any DLCA package |
| `XCore.XPlayerController` | XPlayerController > PlayerController > Controller > Actor > Object | yes | no toss / catch function (see 5) |
| `XCore.XPlayerControllerSPChallenge` | > XPlayerController > ... | yes | CitC's controller class (`DLCA_Arc_General.PlayerController_DLCA`); own functions are challenge / leaderboard only (online, skipped) |
| `XCore.XDLC2PlayerController`, `XCore.XDLC2Pawn` | > XPlayerController / > XHuman | yes | Burial at Sea "upgraded toss" fields; no instance in DLCA |
| `XCore.XAction_TossItem` | XAction_TossItem > XAction > XActionGraphNode > Object | yes | none |
| `XCore.XAction_NonCombatTossItem` | > XAction_TossItem > ... | yes | none |
| `XCore.XCamMode_CatchItem` | XCamMode_CatchItem > XCamMode_FirstPerson > XCameraMode > Object | yes | none |
| `XCore.XSeqAct_ForceLizToss` | > SeqAct_Latent > SequenceAction > SequenceOp > SequenceObject > Object | yes | none |
| `XCore.XSeqAct_SetElizabethAbilities` | > SequenceAction > SequenceOp > SequenceObject > Object | yes | none; consts `INPUT_ENABLE_INDEX`, `INPUT_DISABLE_INDEX` |
| `XCore.XSeqEvent_LizTossedCoin` | > SequenceEvent > SequenceOp > SequenceObject > Object | yes | none |
| `XCore.XPatternCommand_TriggerLizTossOpportunity` | > XPatternCommand > XPatternElement > XPatternSubobject > XPatternAtom > Object | yes | none |
| `XCore.XPatternContext_AIElizabethItemTossAvailable` | > XPatternContext > XPatternElement > XPatternSubobject > XPatternAtom > Object | yes | none |
| `XCore.XPatternEvent_AIElizabethItemToss` (base) | > XPatternEvent > XPatternElement > XPatternSubobject > XPatternAtom > Object | yes (only the 3 internal `_OffsetsComputed/_ResetCalled/_InitCalled` bools at +0x0078) | none |
| `XCore.XPatternEvent_AIElizabethRejectedItemTossOpportunity` | > XPatternEvent > ... | yes | none |
| `XCore.XDifficultyRuleSet`, `XCore.XIntensityRuleSet` | > Object | yes | - |
| `XCore.XLootDropItemDefinition` | > XLootDropDefinition > Object | yes: +0x0080 `ItemLookupID` Qword, +0x0088 `MinAmount` Int, +0x008C `MaxAmount` Int, +0x0090 `Validator` Object, +0x0094 `bAwardAsAGift` / `bWeaponConsumablesAutomaticallyApplyAmmo` Bool | - |
| `XCore.XClikHUDButtonActionFeedback`, `XCore.XClikHUDLizPromptImages` | > XClikWidgetWithPathBinding > XClikWidget > XGFxObject > GFxObject > Object | yes | `XClikHUDButtonActionFeedback` only: `CompletedButtonUse()` (Final, Native), `OnButtonActionAliasUpdateRequired()` (Native); both iNative 0. `XClikHUDLizPromptImages` declares no functions |
| `Engine.XActorAttachment` | > Actor > Object | yes | class of the catch item archetypes `Arc_XPlayer.XPlayer_Catch{Health,Coin,VigorAmmo}_ActorAttachment` (the spawned in-flight actor is presumably of this class (inferred)) |

How found: `pkg.py search 'Toss|Supply|Supplies|Need|Scavenge|Catch|Tossable|Companion|Liz|Elizabeth|Coin|Opportunit'`, `pkg.py class <name> --refs`, ClassDump.txt (awk on `class XCore.<name> :`).

### 2. Enums (all values)

| Enum (owner) | Values |
|---|---|
| `XAIElizabethController.EXLizItemTossState` | 0 `EXLizItemTossState_None`, 1 `_InitialCovering`, 2 `_CoveringItemDataSelected`, 3 `_NonCombatHoldingItem`, 4 `_NonCombatTossingItem`, 5 `_CoveringItemCreationFailed`, 6 `_CoveringItemCreationSuccess`, 7 `_CoveringWithItem`, 8 `_TossingItem`, 9 `_DroppingItem`, 10 `_MAX` |
| `XPlayerController.EXLizItemToTossType` | 0 `EXLizItemToTossType_None`, 1 `_Weapon`, 2 `_VigorAmmo`, 3 `_Health`, 4 `_Coin`, 5 `_MAX` |
| `XPlayerController.EXItemCatchMode` | 0 `EXItemCatchMode_None`, 1 `_RequestCatch`, 2 `_PendingCatch`, 3 `_PerformCatch`, 4 `_MAX` |
| `XPlayerController.EXLizItemTossRejectionReason` | 0 `_None`, 1 `_Cooldown`, 2 `_DDA`, 3 `_CombatState`, 4 `_ResourceLevel`, 5 `_Disabled`, 6 `_AlreadyTossingItem`, 7 `_PlayerDead`, 8 `_AudioLogPlaying`, 9 `_MAX` (prefix `EXLizItemTossRejectionReason`) |
| `XGameUtils.XGetItemFromLizMode` | 0 `XGetItemFromLizMode_None`, 1 `_CatchItem`, 2 `_GrabItem`, 3 `_MAX` |
| `XUIUtils.EHUDPromptType` | 0 `HPT_Default`, 1 `HPT_StartsCombat`, 2 `HPT_LIZ_PROMPT_START`, 3 `HPT_LizSubstantiate`, 4 `HPT_LizCatchAmmo`, 5 `HPT_LizCatchEveAmmo`, 6 `HPT_LizCatchHealth`, 7 `HPT_LizLockPick`, 8 `HPT_LizCoin`, 9 `HPT_LizGrift`, 10 `HPT_LizCantSubstantiate`, 11 `HPT_LizCantLockPick`, 12 `HPT_LizCantGrift`, 13 `HPT_LizAbsentCantLockPick`, 14 `HPT_MAX` |
| `XPawn.EDDARuleType` | 0 `EDRT_Normal`, 1 `EDRT_LizToss`, 2 `EDRT_MAX` |
| `XPawn.EInvulnerableFlag` | 0 `IF_NONE`, 1 `IF_JUST_SPAWNED`, 2 `IF_TELEPORTING`, 3 `IF_SCRIPTED`, 4 `IF_GOD_MODE`, 5 `IF_CATCH_ITEM`, 6 `IF_EXECUTION`, 7 `IF_PHASINGOUT`, 8 `IF_GRACEFULREAP`, 9 `IF_MAX` |
| `XItem.ECurrencyType` | 0 `CT_None`, 1 `CT_Money`, 2 `CT_SkillPoints`, 3 `CT_ExperiencePoints`, 4 `CT_VigorEnergy`, 5 `CT_SubstantiationResource`, 6 `CT_Lockpicks`, 7 `CT_AutoHacks`, 8 `CT_MAX` |

Consts: `XAIElizabethController.TIME_TO_DISPLAY_TOSS_RECORDS` = '60.0f'.

How found: `pkg.py enum 'EXLizItemTossState|EXLizItemToTossType|EXLizItemTossRejectionReason|EXItemCatchMode|XGetItemFromLizMode|EDDARuleType|EHUDPromptType|EInvulnerableFlag|ECurrencyType'`.

### 3. Fields: Elizabeth side (`XCore.XAIElizabethController`)

Toss-related properties only (the class has ~200 more for cover / navigation / callouts: `pkg.py class XAIElizabethController`). Bit numbers of bools are **(inferred)** from declaration order inside the shared DWORD; the mod should read the mask from the BoolProperty.

| Offset | Name | Type | Flags | Meaning |
|---|---|---|---|---|
| +0x16AB | `ItemTossState` | Byte<`EXLizItemTossState`> | Transient | toss state machine |
| +0x16AC | `ItemToTossType` | Byte<`EXLizItemToTossType`> | Transient | what she is tossing |
| +0x16B0 bit 5 (0x20) (inferred) | `AutomaticTossTriggersActive` | Bool | Edit | class default True; archetype `Arc_XAIElizabeth.XAIElizabethController_Controller` = **False** |
| +0x16B0 bit 6 (0x40) (inferred) | `ItemTossParamsValid` | Bool | Transient | the `Determined*TossParams` below are filled |
| +0x16B0 bit 7 (0x80) (inferred) | `LizTossHasBeenForced` | Bool | Transient | set by `XSeqAct_ForceLizToss` (inferred from name) |
| +0x16C8 | `CurrentCoverWithItemActionHandle` | Struct<`XActionHandle`> (20) | Transient | |
| +0x16DC | `CurrentTossItemActionHandle` | Struct<`XActionHandle`> | Transient | running `XAction_TossItem` |
| +0x16F0 | `CurrentNonCombatTossItemActionHandle` | Struct<`XActionHandle`> | Transient | running `XAction_NonCombatTossItem` |
| +0x1708 | `ItemTossAnimSequence` | `Object<MorphemeAnimSequence>` | Transient | |
| +0x170C | `ItemHandOffAnimSequence` | `Object<MorphemeAnimSequence>` | Transient | hand-off (grab) variant |
| +0x1710 / +0x1714 | `CoverStandingWithItemAnimSequence` / `CoverCrouchingWithItemAnimSequence` | `Object<MorphemeAnimSequence>` | Transient | |
| +0x1718 | `ItemToTossAttachPoint` | Name | Transient | |
| +0x17D0 | `MinDurationNoVisibleToPlayerToCreateItemToToss` | Float | Edit | default 1 |
| +0x17D4 | `VisibleEnoughForItemToTossStartTime` | Float | | default -1 |
| +0x17D8 | `DefaultAttachPointForHoldingItemToToss` | Name | Edit | default `R_Grip` |
| +0x17E0 | `AnimSetForLizToTossItems` | `Object<MorphemeAnimSet>` | Edit | archetype: `Elizabeth_Animations.GenLiz_PlayerPickups_AnimSet` |
| +0x17E4 | `DeterminedWeaponTossParams` | Struct<`XCatchWeaponParams`> (260) | Transient | chosen weapon params |
| +0x18E8 | `DeterminedWeaponTossParamsArchetype` | `Object<XWeapon>` | Transient | **weapon archetype being tossed** |
| +0x18EC | `DeterminedHealthTossParams` | Struct<`XCatchHealthParams`> (236) | Transient | |
| +0x19D8 | `DeterminedCoinTossParams` | Struct<`XCatchCoinParams`> (236) | Transient | |
| +0x1AC4 | `DeterminedVigorAmmoTossParams` | Struct<`XCatchVigorAmmoParams`> (236) | Transient | |
| +0x1BB0 | `WeaponTossChanceBonus` | Float | Transient | grows on rejection (see `*TossRejectionBonus`) (inferred) |
| +0x1BB4 | `VigorAmmoTossChanceBonus` | Float | Transient | |
| +0x1BB8 | `HealthTossChanceBonus` | Float | Transient | |
| +0x1BBC | `CoinTossChanceBonus` | Float | Transient | |
| +0x1BC0 | `CurrentTossedItemEffectSetup` | Struct<`XCatchItemEffects`> (96) | Transient | |
| +0x1C20 | `SpawnedItemToThrow` | `Object<Actor>` | Transient | **the item actor in her hand (non-null = she holds an item)** |
| +0x1C24 | `TimeRemainingForNonCombatItemToss` | Float | Transient | coin offer countdown (starts from `XPlayerController.MaxTimeLizWillWaitForNonCombatItemToss` = 30) (inferred) |

Struct `XAIElizabethController.XLizTossRecord` (debug record): `Type` Byte<`EXLizItemToTossType`>, `Reason` Byte<`EXLizItemTossRejectionReason`>, `Time` Float, `Silent` Bool. No property of this struct type is exposed.

`XCore.XDLCBAIElizabethController` (Burial at Sea only): +0x31A0 `LizWillTossItemsWhenPlayerThreatened` Bool, +0x31A0 `bShouldBreakChameleonWhenTossing` Bool (default True).

How found: `pkg.py class XAIElizabethController --refs`; ClassDump `class XCore.XAIElizabethController`; defaults: `pkg.py props XCore.xxx '^(XCore\.)?Default__XAIElizabethController$'`; archetype: `pkg.py props DLCA_HUB_P.xxx '^Arc_XAIElizabeth\.XAIElizabethController_Controller$'`.

### 4. Fields: player side (`XCore.XPlayerController`; CitC instance class `XPlayerControllerSPChallenge`)

"Meaning" texts in sections 3 and 4 are read from the field names (inferred) unless a value is given; values are tool output.

| Offset | Name | Type | Meaning / archetype value (`Arc_XPlayer.XPlayerController`, inherited by `DLCA_Arc_General.PlayerController_DLCA`) |
|---|---|---|---|
| +0x069C | `CanTossCoinDuringAudioLog` | Bool | |
| +0x069C | `bControlBallisticMovementOfItemToCatch` | Bool | controller moves the item along the arc |
| +0x069C | `ShouldReEquipWeaponsAfterCatch` | Bool | |
| +0x069C | `bWasReloadInProgressBeforeCatch` | Bool | |
| +0x0D94 | `RightHandWeaponCatchParams` | Array<Struct<`XCatchWeaponParams`>> | 12 entries, see 7 |
| +0x0DA0 | `LastSelectedCatchWeaponParams` | Struct<`XCatchWeaponParams`> (260) | |
| +0x0EA4 | `LastSelectedCatchHealthParams` | Struct<`XCatchHealthParams`> (236) | |
| +0x0F90 | `LastSelectedCatchCoinParams` | Struct<`XCatchCoinParams`> (236) | |
| +0x107C | `LastSelectedCatchVigorAmmoParams` | Struct<`XCatchVigorAmmoParams`> (236) | |
| +0x1168 | `LastSelectedCatchWeaponArchetype` | `Object<XWeapon>` | **last weapon archetype caught / selected** |
| +0x116C | `CurCatchWeaponCooldownTime` | Float | live weapon-toss cooldown |
| +0x1170 | `CatchHealthParams` | Struct<`XCatchHealthParams`> | |
| +0x125C | `CatchCoinParams` | Struct<`XCatchCoinParams`> | |
| +0x1360 | `CachedCoinTossMaterialsReferencedByEffects` | `Array<XWeakReference<MaterialInterface>>` | `[weak:PU_Coins.HERO_PU_LargeCoin_MAT]` (set in `Arc_XPlayer.XPlayerController` and set again, same value, in `DLCA_Arc_General.PlayerController_DLCA`) |
| +0x1370 | `CurCatchHealthCooldownTime` | Float | live health-toss cooldown |
| +0x1374 | `CurCatchCoinCooldownTime` | Float | live coin-toss cooldown |
| +0x1378 | `MaxTimeLizWillWaitForNonCombatItemToss` | Float | 30 |
| +0x137C | `CatchVigorAmmoParams` | Struct<`XCatchVigorAmmoParams`> | |
| +0x1468 | `CurCatchVigorAmmoCooldownTime` | Float | live salts-toss cooldown |
| +0x1474 | `CountAsHoldingCoinCooldownTime` | Float | |
| +0x1484 | `DefaultCatchItemCameraModeArchetype` | `Object<XCamMode_CatchItem>` | `Arc_XPlayer.XPlayer_CamMode_CatchItem` |
| +0x1498 | `CatchItemMinYawRotationRate` | Float | 360 |
| +0x149C | `CatchItemMinYawRotationRateWhenReturning` | Float | |
| +0x14A0 | `CatchItemMinRotationDuration` | Float | |
| +0x14A4 | `CatchItemEaseInEaseOutStrength` | Int | |
| +0x14A8 | `GetItemFromLizMode` | Byte<`XGetItemFromLizMode`> | 1 `_CatchItem` = thrown catch, 2 `_GrabItem` = close hand-off grab (meaning inferred from the enum names and `ItemHandOffAnimSequence` / `TimeInAnimToGrabItem`) |
| +0x14A9 | `TypeOfSpawnedItemToCatch` | Byte<`EXLizItemToTossType`> | **type of the item in flight** |
| +0x14AA | `CurrentActiveCatchItemMode` | Byte<`EXItemCatchMode`> | **catch state machine** |
| +0x14B4 | `CatchItemCameraMode` | `Object<XCamMode_CatchItem>` | live camera mode |
| +0x14DC | `SpawnedItemToCatch` | `Object<Actor>` | **the item actor flying to the player** |
| +0x14E0 / +0x14F0 | `ItemToCatchStartLocation` / `ItemToCatchStartRotation` | `Struct<XFloatingPosition>` / `<XFloatingRotator>` (16) | |
| +0x1500 / +0x1510 | `ItemToCatchEndLocation` / `ItemToCatchEndRotation` | same | |
| +0x1520 / +0x1530 | `CatchItemCameraStartRotation` / `CatchItemCameraEndRotation` | `Struct<XFloatingRotator>` | |
| +0x1540 | `CatchItemTime` | Float | time into the catch |
| +0x1544 | `TimeToFinishCatchItemRotation` | Float | |
| +0x1548 | `TimeToRotateBackAfterCatchingItem` | Float | |
| +0x154C | `TimeTookControlOfCatchItem` | Float | |
| +0x1550 | `GravityForCatchItem` | Float | |
| +0x1554 | `InitialLocalVelocityOfCatchItem` | `Struct<Vector>` | |

Structs (owner `XPlayerController`):
- `XCatchItemParamsBase`: `PlayerCatchWeaponEffect` `Struct<XEffectContainer>`, `TimeInAnimToCatchItem` Float, `TimeInAnimToGrabItem` Float, `CatchItemAnimTotalTime` Float, `GrabItemAnimTotalTime` Float, `BoneToAttachItemToCatch` Name, `BoneToAttachItemToTossOverride` Name, `AttachBoneOffsetAtItemCatch` Vector, `AttachBoneRotationAtItemCatch` Rotator, `LizItemTossAnimSequence` Name, `LizItemHandOffAnimSequence` Name, `LizStandingCoverWithItemAnimSequence` Name, `LizCrouchingCoverWithItemAnimSequence` Name, `ItemScaleWhenHeldByLiz` Float, `ItemScaleWhenHeldByPlayer` Float, `MinDistanceToLizForToss` Float, `EffectsPlayedOnTossedItem` Struct<`XCatchItemEffects`>, `AnimSetForLizToTossItem` `Object<MorphemeAnimSet>`, `bCatchParamsAreValid` Bool.
- `XCatchWeaponParams` : XCatchItemParamsBase + `WeaponArchetypeToCatchWeakRef` `XWeakReference<XWeapon>`.
- `XCatchHealthParams` : base + `HealthItemActorArchetype` `Object<XActorAttachment>`, `HealthItemDefinition` `Object<XLootDropItemDefinition>`.
- `XCatchCoinParams` : base + `CoinItemActorArchetype` `Object<XActorAttachment>`, `CoinItemDefinition` `Object<XLootDropItemDefinition>`.
- `XCatchVigorAmmoParams` : base + `VigorItemActorArchetype` `Object<XActorAttachment>`, `VigorAmmoItemDefinition` `Object<XLootDropItemDefinition>`.
- `XCatchItemEffects`: `LizHoldingItemEffect`, `LizTossingItemEffect`, `ItemInAirEffect`, `PlayerCatchingItemEffect` (each `Struct<XEffectContainer>`).
- Sizes from ClassDump: weapon 260, the other three 236, so the base is 228 and the two object pointers of health / coin / vigor sit at struct +0xE4 and +0xE8 (inferred from sizes).

Burial at Sea only (no DLCA instance): `XDLC2PlayerController` +0x1C00 `UpgradedRightHandWeaponCatchParams` Array<`XUpgradedCatchWeaponParams`>, +0x1C0C `UpgradedCatchVigorAmmoParams`, +0x1D04 `UpgradedCatchHealthParams`, +0x1DFC `UpgradedCatchCoinParams` (each adds `AdditionalItemDefinitions` `Array<XLootDropItemDefinition>`; weapon also `RequestedWeaponArchetypeWeakRef`); `XDLC2Pawn` +0x5920 `UpgradeWeaponTossAttrib`, +0x5944 `UpgradeVigorAmmoTossAttrib`, +0x5968 `UpgradeHealthTossAttrib`, +0x598C `UpgradeCoinTossAttrib` (`Struct<XDynamicGameplayAttribute>`).

Other holders:

| Class | Offset | Name | Type | Notes |
|---|---|---|---|---|
| `XWorldInfo` (> WorldInfo > Info > Actor > Object) | +0x066C | `DefaultElizabethAbilities` | Struct<`XAIElizabethAbilities`> (4) | class default all True; no DLCA level overrides it |
| | +0x0688 | `CurrentElizabethAbilities` | Struct<`XAIElizabethAbilities`> | **live enable bits** |
| | +0x0670 | `LizCoinBudgetMax` | Int | Edit; not set in DLCA levels (0) |
| | +0x0674 | `DefaultLizCoinBudgetUsed` | Int | Edit |
| | +0x0678 | `LizCoinBudgetUsed` | Int | Transient; coins given so far in the level |
| | +0x0594 | `LizCoinBudgetUsedInitialized` | Bool | |
| | +0x067C | `LizTossedCoinKismetEventList` | `Array<Object<XSeqEvent_LizTossedCoin>>` | Transient |
| | +0x0778 / +0x077C | `ActiveElizabethPawn` / `ActiveElizabethController` | `Object<XPawn>` / `Object<XAIElizabethController>` | **how to find her controller** (see 1a Elizabeth §6) |
| `XGameHUD` (> XGFXMovie) | +0x0384 / +0x038C / +0x0394 / +0x039C | `CatchWeaponInputAlias` / `CatchVigorAmmoInputAlias` / `CatchHealthInputAlias` / `CatchCoinInputAlias` | Name | all `CatchFromLiz` in `Arc_GFxHUDMovies.HUD.SinglePlayerHUD` (inherited by `DLCA_Arc_GFxMovies.DLCA_SinglePlayerHUD`) |
| `XClikHUDButtonActionFeedback` | +0x0194 | `LastButtonActionHUDPromptType` | Byte<`EHUDPromptType`> | Transient |
| | +0x0195 | `CurrentlyDisplayedButtonActionHUDPromptType` | Byte<`EHUDPromptType`> | **prompt on screen now** |
| | +0x00B8 | `LizHUDPromptButtonHintsArchetype` | `Object<XClikButtonHintsContainer>` | |
| `XClikHUDLizPromptImages` | +0x00B4 | `CurrentHUDPromptType` | Byte<`EHUDPromptType`> | Liz portrait prompt |
| `XPawn` | +0x4B14 / +0x4B18 | `NeedsWeaponAmmoIconThresholdPercent` / `NeedsVigorAmmoIconThresholdPercent` | Float (Edit) | HUD "needs" icons (inferred) |
| `XPawn` | +0x2178 | `InvulnerableState` | Int (Transient) | invulnerability flags; `EInvulnerableFlag.IF_CATCH_ITEM` = 5 suggests the player is flagged while catching (inferred). Query on the game thread with `XPawn.HasInvulnerableFlag(Byte<EInvulnerableFlag> Flag)` returns Bool (iNative 0, Final, Native: unnumbered, callable via ProcessEvent); the bit layout of the Int is not readable statically |
| `XSeqEvent_LizTossedCoin` | +0x008C / +0x0090 | `LizCashAmountGiven` / `LizCashBudgetRemaining` | Int | Kismet event output vars (same link names); no instance placed in any package |

`XGameUtils.XAIElizabethAbilities` members in order: `WeaponToss`, `VigorAmmoToss`, `HealthToss`, `CoinToss`, `SystemicSmartTerrain`, `LizAggroDecoy`, `LizRes`, `LockPicking` (8 Bools in one 4-byte struct; masks 0x01..0x80 in that order (inferred)).

Live objects in the hub ObjectDump: `XPlayerControllerSPChallenge DLCA_Master_P.TheWorld.PersistentLevel.XPlayerControllerSPChallenge_0`, `XClikHUDButtonActionFeedback Transient.XDLCA_SinglePlayerGFxHUD_1.XClikHUDButtonActionFeedback_1`, `XClikHUDLizPromptImages Transient.XDLCA_SinglePlayerGFxHUD_1.XClikHUDLizPromptImages_1`, `XWorldInfo DLCA_Master_P.TheWorld.PersistentLevel.XWorldInfo_0`, `XPatternMatcher DLCA_Master_P.TheWorld.PersistentLevel.XWorldInfo_0.XPatternMatcher_1`. The live controller `XAIElizabethController DLCA_Master_P.TheWorld.PersistentLevel.XAIElizabethController_0` is in that dump too (index 121005; see 1a Elizabeth §6). [editor fix: this line said the dump held the archetype only; `grep` of ObjectDump.txt lists the class default [2575], the archetype [72455] and this instance [121005].]

How found: `pkg.py class XPlayerController` / `XWorldInfo 'Liz|Elizabeth'` / `XClikHUDButtonActionFeedback` / `XClikHUDLizPromptImages`; helper q2.py (struct dump from scriptdb.json); ClassDump; ObjectDump grep.

### 5. Functions (what exists, what a ProcessEvent hook can see)

| Owner | Function | iNative | Flags | Callable via ProcessEvent | Seen by a ProcessEvent hook |
|---|---|---|---|---|---|
| `XPlayerController` | `ClientAdjustCurrency(Byte<ECurrencyType> CurrencyType, Int Cost)` | 0 | Net, NetReliable, Simulated, Native, Event, NetClient | yes | possibly (it is an Event; whether the native catch code routes money / salts through it cannot be read statically) |
| `XPlayerController` | `ClientAcquireLootItem(Struct<XItemDefinition> ItemDefinitionToBeLooted, Qword ParentMetaItemID)` | 0 | Net, NetReliable, Simulated, Native, Event, Public, NetClient | yes | possibly (an Event taking an item definition; whether the catch of an `XLootDropItemDefinition` routes through it is unverified) |
| `XPlayerController` | `ServerTransactLootItem(Qword ItemToBeAwardedID, Int ItemQuantity, Byte<ECurrencyType> CurrencyType, Int Cost)` | 0 | Net, NetReliable, Native, Event, Public, NetServer | yes | possibly (same caveat; unverified) |
| `XPlayerController` | `AcceptNextItemFromContainer()` | 0 | Final, Native | yes | loot-container flow, not the toss |
| `XPlayerController` | `XAllUseButtonPress()`, `XUseAnyObject()`, `XUseNonWeaponObject()` ... (return Bool) | 0 | Final, Native, K2Override | yes | input handlers; none is named for the catch. The catch key is the input alias `CatchFromLiz` (binding lives in the coalesced ini: not readable as loose config) |
| `XPatternMatcher` | `OnPatternMatched(Name PatternName, Name FilterName, out Array<Object<XPatternPassedOutParameter>> Parameters)` | 0 | Public, Delegate, HasOutParms (script, 3 bytes) | yes | **yes, if the delegate `__OnPatternMatched__Delegate` (+0x029C) is bound and the engine fires it through ProcessEvent (inferred)** |
| `XClikHUDButtonActionFeedback` | `CompletedButtonUse()` (Final, Native), `OnButtonActionAliasUpdateRequired()` (Native) | 0 | see left | yes | - |
| `XPawn` | `HasInvulnerableFlag(Byte<EInvulnerableFlag> Flag)` returns Bool; also `AddInvulnerableFlag` / `RemoveInvulnerableFlag` (same param) | 0 | Final, Native | yes | - (query `IF_CATCH_ITEM` = 5; link to the catch inferred) |
| `XAIScenarioActor` / `XSeqAct_AITacticPattern` | `OnScenarioPatternMatched` / `OnTacticPatternMatched` (same params as `XPatternMatcher.OnPatternMatched`) | 0 | Final, Native, HasOutParms (Private / Public) | yes | delegate targets for their own patterns (inferred from the signature); not toss related |

Not repeated here (not toss related): Elizabeth's own three functions (1a Elizabeth §2) and `XWorldInfo.GetActiveElizabethPawn()` / `XWorldInfo.OnElizabethPawnDestroyed` (1a Elizabeth §5). [editor: rows moved out as duplicates]

- **Start of a toss:** native handler of `XPatternCommand_TriggerLizTossOpportunity` (no function object exists), or native `XSeqAct_ForceLizToss` (`bCallHandler = False`, latent: no `On...` script handler).
- **Giving the item:** native, inside the catch (presumably at `CurrentActiveCatchItemMode` = `EXItemCatchMode_PerformCatch` (inferred)). No script function `Give*` / `Catch*` / `Award*` exists for it. The item definition is an `XLootDropItemDefinition` (`ItemLookupID` Qword, `MinAmount` Int, `MaxAmount` Int, `Validator`, `bAwardAsAGift`, `bWeaponConsumablesAutomaticallyApplyAmmo`).
- Numbered natives involved: none (there is no script entry point at all).
- Weapon toss: no weapon-giving function is named for the toss. `XWeapon.ClientStartGivenTo` / `ServerStartGivenTo(Object<XPawn> PawnOwner, Bool bDoNotActivate)` are script Events (Defined, Net, NetReliable, Event; a ProcessEvent hook would see them when called), `XWeapon.StartGivenTo` / `PerformGivenTo` and `XWeapon.AddAmmo(Int Amount, optional Bool NotifyGameStats)` are unnumbered natives; whether the native catch uses any of them is unverified.

How found: `pkg.py class XAIElizabethController --refs`, `pkg.py callers '<regex above>'` (only hit: `ClientAdjustCurrency` referencing its own params), helper q1.py / q3.py over scriptdb.json (functions named `Toss|Catch|Coin|Liz|Elizabeth|Caught|Currency|Money|Cash|Prompt`).

### 6. How an observer reads the state (answers 1 and 2)

State meanings below follow the enum value names; the transitions themselves are native, so the order is **(inferred)**.

| Phase | Read |
|---|---|
| Opportunity triggered, she is preparing | `ItemTossState` 1 `_InitialCovering` -> 2 `_CoveringItemDataSelected` -> 6 `_CoveringItemCreationSuccess` (or 5 `_CoveringItemCreationFailed`); `ItemToTossType` != 0; `ItemTossParamsValid` set |
| **OFFERED (prompt shown)** | combat: `ItemTossState` = 7 `_CoveringWithItem`; coin: 3 `_NonCombatHoldingItem`; `SpawnedItemToThrow` != null; HUD `CurrentlyDisplayedButtonActionHUDPromptType` = 4 (weapon / ammo), 5 (salts), 6 (health), 8 (coin) (type mapping inferred from the enum names `HPT_LizCatchAmmo` / `HPT_LizCatchEveAmmo` / `HPT_LizCatchHealth` / `HPT_LizCoin`); `XClikHUDLizPromptImages.CurrentHUDPromptType` same; pattern events `XPatternEvent_AIElizabeth{Weapon,VigorAmmo,Armor,Coin}TossAvailable` |
| Player pressed the key | `XPlayerController.CurrentActiveCatchItemMode` = 1 `_RequestCatch` -> 2 `_PendingCatch`; `GetItemFromLizMode` = 1 catch / 2 grab |
| **IN FLIGHT** | `ItemTossState` = 8 `_TossingItem` (combat) / 4 `_NonCombatTossingItem` (coin); `CurrentTossItemActionHandle` / `CurrentNonCombatTossItemActionHandle` active; `XPlayerController.SpawnedItemToCatch` != null, `TypeOfSpawnedItemToCatch` = type, `CatchItemTime` advancing, `ItemToCatchStartLocation` / `ItemToCatchEndLocation`; pattern events `XPatternEvent_AIElizabethTossed{Weapon,VigorAmmo,Armor,Coin}` |
| **CAUGHT** | `CurrentActiveCatchItemMode` = 3 `_PerformCatch` then 0; `SpawnedItemToCatch` back to null; `ItemTossState` back to 0; the matching `CurCatch*CooldownTime` restarts; `LastSelectedCatch*Params` / `LastSelectedCatchWeaponArchetype` hold what was caught; pattern events `XPatternEvent_PlayerCaught{Weapon,VigorAmmo,Armor,Coin}FromLiz`; Kismet `XSeqAct_ForceLizToss` output `Caught`; for coins `XWorldInfo.LizCoinBudgetUsed` grows and `XSeqEvent_LizTossedCoin.LizCashAmountGiven` is set |
| Offer expired / not taken | `ItemTossState` = 9 `_DroppingItem` then 0; `TimeRemainingForNonCombatItemToss` reached 0 (coin); pattern events `XPatternEvent_AIElizabethDropped{Weapon,VigorAmmo,Armor,Coin}`; `ForceLizToss` outputs `Failed` / `Cancelled` |
| Trigger rejected by the system (no offer) | pattern event `XPatternEvent_AIElizabethRejectedItemTossOpportunity` with item type + `EXLizItemTossRejectionReason`; the matching `*TossChanceBonus` on her controller grows by the rule set's `*TossRejectionBonus` (inferred) |

**What and how much:**

| Type (`ItemToTossType` / `TypeOfSpawnedItemToCatch`) | Item identity | Amount source | CitC value (`Difficulty_DLCA` over `Difficulty_Hard`) |
|---|---|---|---|
| 1 Weapon | `XAIElizabethController.DeterminedWeaponTossParamsArchetype` (XWeapon), then `XPlayerController.LastSelectedCatchWeaponArchetype`; candidates = `RightHandWeaponCatchParams[].WeaponArchetypeToCatchWeakRef` | `XDifficultyRuleSet.PercentMaxWeaponAmmoForTossedWeapon` (share of max ammo); offered when ammo share is under `LizWeaponTossPlayerAmmoPercentageThreshold` | 0.4 / threshold 0.4 |
| 2 VigorAmmo (salts) | `CatchVigorAmmoParams.VigorAmmoItemDefinition` = `Arc_Consumable_Loot.Loot_Currency_VigorEnergy_100` (`ItemLookupID` 284, Min/Max 100); actor `Arc_XPlayer.XPlayer_CatchVigorAmmo_ActorAttachment` (mesh `Pickups.EveFlask`) | `XDifficultyRuleSet.LizVigorAmmoTossAmount`; offered under `PlayerVigorAmmoPctForVigorAmmoToss` | 75 / threshold 0.4 |
| 3 Health | `CatchHealthParams.HealthItemDefinition` = `Arc_Consumable_Loot.Loot_Consumable_Health_LargeBattery` (`ItemLookupID` 429); actor `Arc_XPlayer.XPlayer_CatchHealth_ActorAttachment` (mesh `Loot.health_pack`) | `XDifficultyRuleSet.LizHealthBatteryTossAmount`; offered under `PlayerHealthPctForHealthToss` | 1 (class default; Hard does not override) / threshold 0.5 |
| 4 Coin | `CatchCoinParams.CoinItemDefinition` = `Arc_Consumable_Loot.Loot_Currency_Money_25to49` (`ItemLookupID` 158, Min 25, Max 49); actor `Arc_XPlayer.XPlayer_CatchCoin_ActorAttachment` (mesh `PU_Coins.Loot_Coin_MESH_toss`) | `XDifficultyRuleSet.LizCoinTossAmountRange` (XIntRange `Value1`..`Value2`), `MaxIdealCashAmount`, `ChanceToThrowCoinsWhenNoIdealValue`, capped by `XWorldInfo.LizCoinBudgetMax` - `LizCoinBudgetUsed`; result in `XSeqEvent_LizTossedCoin.LizCashAmountGiven` | **0..0, 0, 0** (coins zeroed) |

Whether the rule-set amount or the loot definition's Min/Max wins when they differ (salts 75 vs 100, coins) cannot be read statically. The exact amount actually granted is not stored in a named field except for coins (`LizCashAmountGiven`); for the rest, diff the player's health / salts / ammo across the catch.

### 7. Timers, cooldowns, chances (answer 3)

`XCore.XDifficultyRuleSet` (> Object), toss fields with ClassDump offsets and values:

| Offset | Field | Type | Class default | Easy | Medium | Hard | Hardcore ("1999" mode: inferred) | SuperEasy | **Difficulty_DLCA** |
|---|---|---|---|---|---|---|---|---|---|
| +0x0068 | `LizWeaponTossPlayerAmmoPercentageThreshold` | Float | 0.25 | 0.5 | 0.5 | 0.4 | 0.4 | 0.25 | 0.4 |
| +0x006C | `PercentMaxWeaponAmmoForTossedWeapon` | Float | 1 | 0.75 | 0.5 | 0.4 | 0.3333 | 1 | 0.4 |
| +0x0070 | `LizHealthBatteryTossAmount` | Int | 1 | 2 | 2 | 1 | 1 | 2 | 1 |
| +0x0074 | `WeaponTossCooldown` | Float | 20 | 30 | 30 | 30 | 30 | 20 | 30 |
| +0x0078 | `HealthTossCooldown` | Float | 20 | 40 | 40 | 40 | 40 | 20 | 40 |
| +0x007C | `VigorAmmoTossCooldown` | Float | 20 | 30 | 30 | 30 | 30 | 20 | 30 |
| +0x0080 | `WeaponTossRejectionBonus` | Float | 0 | 5 | 3 | 2 | 2 | 0 | 2 |
| +0x0084 | `HealthTossRejectionBonus` | Float | 0 | 25 | 10 | 3 | 3 | 10 | 3 |
| +0x0088 | `VigorAmmoTossRejectionBonus` | Float | 0 | 5 | 3 | 2 | 2 | 0 | 2 |
| +0x008C | `CountAsHoldingWeaponCooldown` | Float | 120 | 120 | 120 | 120 | 120 | 120 | 120 |
| +0x0090 | `CountAsHoldingHealthCooldown` | Float | 120 | 120 | 120 | 120 | 120 | 120 | 120 |
| +0x0094 | `CountAsHoldingVigorAmmoCooldown` | Float | 120 | 120 | 120 | 120 | 120 | 120 | 120 |
| +0x0098 | `PlayerHealthPctForHealthToss` | Float | 0.25 | 0.6667 | 0.5 | 0.5 | 0.5 | 0.25 | 0.5 |
| +0x009C | `PlayerVigorAmmoPctForVigorAmmoToss` | Float | 0.25 | 0.5 | 0.4 | 0.4 | 0.4 | 0.25 | 0.4 |
| +0x00A0 | `CoinTossCooldown` | Float | 60 | 60 | 60 | 60 | 60 | 60 | 60 |
| +0x00A4 | `CoinTossRejectionBonus` | Float | 0 | 5 | 5 | 3 | 2 | 5 | **0** |
| +0x00A8 | `CountAsHoldingCoinCooldown` | Float | 120 | 120 | 120 | 120 | 120 | 120 | 120 |
| +0x00AC | `ChanceToThrowCoinsWhenNoIdealValue` | Float | 0.25 | 0.5 | 0.5 | 0.5 | 0.5 | 1 | **0** |
| +0x00B0 | `LizCoinTossAmountRange` | `Struct<XIntRange>` (`Value1`, `Value2`) | 1..100 | 5..25 | 5..25 | 5..25 | 5..25 | 25..45 | **0..0** |
| +0x00B8 | `MaxIdealCashAmount` | Int | 500 | 300 | 250 | 200 | 200 | 350 | **0** |
| +0x00BC | `LizVigorAmmoTossAmount` | Int | 100 | 150 | 100 | 75 | 50 | 100 | 75 |
| +0x00C0 | `LizPostItemTossAdditionalCooldownTime` | Float | 0 | 5 | 15 | 60 | 60 | 0 | 60 |

Values not listed for an archetype in the tool output are the class default (filled in above). Archetypes: `Arc_DifficultyRuleSets.Difficulty_{SuperEasy,Easy,Medium,Hard,Hardcore}`; CitC: `DLCA_Arc_DifficultyRuleSets.Difficulty_DLCA` (archetype `Arc_DifficultyRuleSets.Difficulty_Hard`), set in `DLCA_Arc_General.DLCAGameInfo_Base` (class `XGameInfoSPChallenge`) `DifficultyRuleSets[0..4].DifficultyRuleSet` (all five slots), inherited by `DLCAGameInfo_Hub`, `DLCAGameInfo_Room01` (ZEP), `_Room02` (BW), `_Room03` (TWN), `_Room04` (EMP). Live in the hub ObjectDump: `XDifficultyRuleSet DLCA_Arc_DifficultyRuleSets.Difficulty_DLCA`.

`XCore.XIntensityRuleSet`: +0x013C `ProximityLootWeight` Float (default 0.5; `Intensity_Base` 0.9), +0x0140 `LizTossProximityLootWeight` Float, +0x0144 `LizHeldLootWeight` Float (the last two are not set in any `Arc_DifficultyRuleSets.Intensity_*` / `DLCA_Arc_DifficultyRuleSets.*Intensity*` archetype = 0).

Other timers / chances:
- Live cooldowns: `XPlayerController.CurCatchWeaponCooldownTime` +0x116C, `CurCatchHealthCooldownTime` +0x1370, `CurCatchCoinCooldownTime` +0x1374, `CurCatchVigorAmmoCooldownTime` +0x1468, `CountAsHoldingCoinCooldownTime` +0x1474.
- Live chance bonuses: `XAIElizabethController.WeaponTossChanceBonus` +0x1BB0, `VigorAmmoTossChanceBonus` +0x1BB4, `HealthTossChanceBonus` +0x1BB8, `CoinTossChanceBonus` +0x1BBC.
- `XPlayerController.MaxTimeLizWillWaitForNonCombatItemToss` = 30; `XAIElizabethController.TimeRemainingForNonCombatItemToss` +0x1C24; `MinDurationNoVisibleToPlayerToCreateItemToToss` = 1.
- Per-item catch timing (`Arc_XPlayer.XPlayerController`): weapons `TimeInAnimToCatchItem` 0.8 (RPG 0.766, FlakCannon 0.7666), `CatchItemAnimTotalTime` 1.5, `MinDistanceToLizForToss` 250; health 0.73 / 1.34; coin 1.22 / 2.3; salts 0.8157 / 1.34.
- `RightHandWeaponCatchParams` (12): `PreCoalescedItemAssets.CarbineFounder`, `.CarbineVP`, `.SniperRifleFounder`, `.ShotgunFounder`, `.ShotgunVP`, `.RPGFounder`, `.FlakCannonFounder`, `.FlakCannonVP`, `.MachineGunFounder`, `.MachineGunVP`, `.PistolFounder`, `.HandCannonFounder`.
- `XAction_TossItem` class defaults (`XCore.Default__XAction_TossItem`; `Default__XAction_NonCombatTossItem` adds nothing): `CustomAnimationActionName` = `CustomAnimationStart`, `CustomAnimationHookName` = `CustomAnim`, `OnePartNotLoopedTypeAttributeName` = `Type_OnePart_NotLooped`, `TossAnimName` = `GiveAmmo_Toss_untitled`, `AttachPointName` = `R_Grip` (offsets +0x0090, +0x0098, +0x00A0, +0x00A8, +0x00B0). The action-graph instances that run in game override some of them: `Gen_ActionGraph.Gen_Human_FullBody.XAction_TossItem_0`: `CustomAnimationActionName` = `CoverCustomAnim`, `CustomAnimationHookName` = `CoverCustomAnim`; `Gen_ActionGraph.Gen_Human_FullBody.XAction_NonCombatTossItem_0`: `CustomAnimationActionName` = `GenericSingleAnim_FullBody`, `CustomAnimationHookName` = `GenericSingleAnim_AnimHook`, `TossAnimName` = `MoneyToss_untitled` (both cooked into every DLCA `_P` package). Struct `XActionModel.XActionContext_TossItemParams`: `TargetWorldLocation` Vector, `OptionalObjectToAttach` `Object<Actor>`, `OptionalAttachPointOverride` Name, `ShouldDetachObject` Bool, `OptionalSocketBoneName` Name, `TossItemAnimSequence` `Object<MorphemeAnimSequence>`.
- `XCamMode_CatchItem`: +0x0054 `ThrowZOffsetForCameraTargetPoint` (default 90), +0x0058 `GrabZOffsetForCameraTargetPoint`; archetype `Arc_XPlayer.XPlayer_CamMode_CatchItem` (`FOVSpeed` 25).
- Opportunity archetypes (`Arc_XAIElizabeth_Opportunities.CatchItem.*`): `Combat_OfferWeapon_Liz`, `Combat_OfferEve_Liz`, `Combat_OfferArmor_Liz`, `NonCombat_OfferMoney_Liz` (class `XAIOpportunityObserve`); `Combat_RejectGenericTossCooldown_Liz`, `Combat_RejectGenericTossDDA_Liz` (class `XAIOpportunityMultiPhase`, `PostExecutionCooldown` 120, `OpportunityExecutionTimeModification` 15); `NonCombat_ReceiveMoney_Booker` (`XAIOpportunityMultiPhase`, `PostExecutionCooldown` 1). These are her voice / gesture, not the toss itself.

How found: `pkg.py props XCore.xxx '^(XCore\.)?Default__(XDifficultyRuleSet|XIntensityRuleSet|XAction_TossItem|XCamMode_CatchItem|...)$'`; `pkg.py props DefaultPCBenchmarkMap.xxx '^Arc_DifficultyRuleSets\.Difficulty_'`; `pkg.py props DLCA_BW_P.xxx '^(DLCA_)?Arc_DifficultyRuleSets\.(Difficulty_|DLCA_Intensity_Base$|Intensity_Base$)'`; `pkg.py props DLCA_HUB_P.xxx '^Arc_XPlayer\.(XSinglePlayerPlayerController|XPlayerController|XPlayer_CamMode_CatchItem)$'`, `'^DLCA_Arc_General\.PlayerController_DLCA$'`, `'^DLCA_Arc_General\.DLCAGameInfo_(Base|Hub|Room0[1-4])$'`, `'^Arc_Consumable_Loot\.(Loot_Consumable_Health_LargeBattery|Loot_Currency_Money_25to49|Loot_Currency_VigorEnergy_100)$'`, `'^Arc_XAIElizabeth_Opportunities\.CatchItem\.[A-Za-z_]+$'`.

### 8. Pattern system (answers 4, 5 and the hook question)

`XPatternCommand_TriggerLizTossOpportunity` fields: +0x0054 `TriggerRejectionPattern` Bool (default True), +0x0058 `Type` Byte<`EXLizItemToTossType`> (default `EXLizItemToTossType_Coin`), +0x005C `ProbabilityModifier` Float (default 1).
`XPatternContext_AIElizabethItemTossAvailable`: +0x0064 `ItemType` Byte<`EXLizItemToTossType`>.
`XPatternEvent_AIElizabethRejectedItemTossOpportunity`: +0x007C `PredicateItemType`, +0x0080 `PredicateRejectionReason` (`Object<XPatternPredicateEnum>`).

Event classes (all `> XPatternEvent_AIElizabethItemToss > XPatternEvent > XPatternElement > XPatternSubobject > XPatternAtom > Object`, no own fields): `XPatternEvent_AIElizabethWeaponTossAvailable`, `...VigorAmmoTossAvailable`, `...ArmorTossAvailable`, `...CoinTossAvailable`; `XPatternEvent_AIElizabethTossedWeapon`, `...TossedVigorAmmo`, `...TossedArmor`, `...TossedCoin`; `XPatternEvent_AIElizabethDroppedWeapon`, `...DroppedVigorAmmo`, `...DroppedArmor`, `...DroppedCoin`; `XPatternEvent_PlayerCaughtWeaponFromLiz`, `...CaughtVigorAmmoFromLiz`, `...CaughtArmorFromLiz`, `...CaughtCoinFromLiz`. `XPatternEvent_AIElizabethRejectedItemTossOpportunity` is `> XPatternEvent`.

**Trigger container `Arc_XPattern_Elizabeth.Containers.PatternContainer_LizTossTriggers`** (class `XPatternContainer`, `AutomaticallyRunPatternArchetypes` = 6 `XPattern_AutomaticallyRun`):

| Pattern (`PatternName`) | Object | Sequence | `TriggerLizTossOpportunity` settings |
|---|---|---|---|
| `'Player Low Health'` | `XPattern_AutomaticallyRun_0` | `XPatternEvent_PawnDamaged` (player-related pawn, amount > 0) -> `XPatternContext_TestPasses` (`XPatternFunction_PawnHealthBatteryEnergy` <= 0) -> trigger -> `XPatternEvent_TimeElapsed` 5 s -> `XPatternCommand_ActivatePatternMatchedKismetEvent` | `Type` Health, modifier 1, rejection pattern True |
| `'Engaged Alpha'` | `XPattern_AutomaticallyRun_1` | `XPatternEvent_AIPawnSpawned` (archetype is `Arc_XAIPatriot.Patriot_Pawn`, `Arc_XAIHandyman.CoreParts.Handyman_Pawn`, `Arc_XAIHandyman.CoreParts.Handyman_Vox_Pawn`, `Arc_XAIMoCMan.MoCMan_Pawn` or `Arc_XAIDKBeta.DKBeta_Pawn`) -> `XPatternEvent_PawnPrimaryTargetAcquired` (targets the player) -> trigger Weapon -> trigger VigorAmmo -> `XPatternContext_TestPasses` (health battery <= 0) -> trigger Health | each: modifier 0.5, `TriggerRejectionPattern` False |
| `'Left Vending'` | `XPattern_AutomaticallyRun_3` | `XPatternEvent_PlayerUIMovieOpened` (`Arc_GFxSinglePlayerMovies.VendingMachineScreenBase`) -> `XPatternEvent_PlayerUIMovieClosed` -> 2 s -> trigger -> 10 s | `Type` Coin (default), modifier 3 |
| `'Gained Cash From Container'` | `XPattern_AutomaticallyRun_4` | `XPatternEvent_PlayerCurrencyGainedMoney` (amount > 0) -> 2 s -> trigger -> 5 s | `Type` Coin (default), modifier 0.5 |
| `'Player Low Salt'` | `XPattern_AutomaticallyRun_5` | `XPatternEvent_PlayerCurrencyGainedVigorEnergy` (amount < 0, i.e. salts spent) -> trigger VigorAmmo -> trigger Weapon -> 5 s | modifier 1 |
| `'Player Low Ammo'` | `XPattern_AutomaticallyRun_6` | `XPatternEvent_PawnWeaponFired` (player, not `WT_DedicatedMelee`) -> any of `XPatternEvent_PlayerAttemptedToEndFiringWeapon` / 3 s -> trigger Weapon -> trigger VigorAmmo -> 5 s | modifier 1 |

The low-health / low-salt / low-ammo decision itself ("Need") is then made natively against the rule-set thresholds (`PlayerHealthPctForHealthToss`, `PlayerVigorAmmoPctForVigorAmmoToss`, `LizWeaponTossPlayerAmmoPercentageThreshold`), cooldowns, DDA (`XPawn.EDDARuleType.EDRT_LizToss`) and `CurrentElizabethAbilities`; a failed check raises the Rejected event with the reason (inferred from the enum and pattern names).

**Reaction containers** (voice / gesture after the native events):
- `Arc_XPattern_Elizabeth.Combat_PatternContainer_Elizabeth_CatchItem` (10 patterns): `OfferItemWeaponAmmo` (`...WeaponTossAvailable` -> opportunity `Combat_OfferWeapon_Liz` -> 3 s), `OfferItemEve` (`...VigorAmmoTossAvailable` -> `Combat_OfferEve_Liz`), `OfferItemHealth` (`...ArmorTossAvailable` -> `Combat_OfferArmor_Liz`), `OfferItem_BookerRequestItem` (any of `TossedWeapon` / `TossedVigorAmmo` / `TossedArmor` -> `XPatternCommand_PlaySpeech` x2), `RejectWeaponAmmoCooldown` / `RejectEveCooldown` / `RejectHealthCooldown` (Rejected event with type Weapon / VigorAmmo / Health + reason `_Cooldown` -> `Combat_RejectGenericTossCooldown_Liz` -> 2 s), `RejectWeaponAmmoDDA` / `RejectEveDDA` / `RejectHealthDDA` (reason `_DDA` -> `Combat_RejectGenericTossDDA_Liz`).
- `Arc_XPattern_Elizabeth.NonCombat_PatternContainer_Elizabeth_CatchCoin` (3 patterns): `OfferCoin` (`...CoinTossAvailable` -> `NonCombat_OfferMoney_Liz` with context `XPatternContext_AIElizabethItemTossAvailable.ItemType` = Coin -> `...DroppedCoin`), `TossCoin` (`...TossedCoin` -> PlaySpeech -> `...DroppedCoin`), `CatchCoin` (`XPatternEvent_PlayerCaughtCoinFromLiz` -> `NonCombat_ReceiveMoney_Booker` -> 3 s).

**CitC specifics:** the same three containers (same paths, same values: identical dump hash for DLCA_BW_P, DLCA_HUB_P, DLCA_ZEP_P, DLCA_EMP_P, DLCA_TWN_P and DLCA_Reset_Level_P; not in DLCA_Master_P) are cooked into every CitC `_P` level and were loaded in the hub (ObjectDump: `XPatternContainer Arc_XPattern_Elizabeth.Containers.PatternContainer_LizTossTriggers` etc. with all their `XPattern_AutomaticallyRun_*`). There is **no DLCA-only toss pattern, toss archetype or catch-params override**: no `DLCA_Arc_XPatterns.*` container contains a toss event or `TriggerLizTossOpportunity`; `DLCA_Arc_General.PlayerController_DLCA` (archetype `Arc_XPlayer.XSinglePlayerPlayerController` -> `Arc_XPlayer.XPlayerController`) only adds `CachedCoinTossMaterialsReferencedByEffects`, `HUDMovie` and challenge screens; Elizabeth uses the base `Arc_XAIElizabeth.XAIElizabethController_Controller` (via `Arc_XAIElizabeth.XAI_ElizabethBase_Pawn.DefaultControllerArchetype`; DLCA also carries `XAI_ElizabethAdult_Pawn`, `XAI_ElizabethAdult_Pawn_6Emporia`). The only CitC-specific toss setting is `Difficulty_DLCA` (coins zeroed). Which export references the three containers could not be found by tagged property in DLCA_HUB_P (not read statically): `refs.py DLCA_HUB_P.xxx 'Arc_XPattern_Elizabeth\.' '^Arc_XPattern_Elizabeth\.'` gives 0 hits, i.e. no export outside the containers references any `Arc_XPattern_Elizabeth.*` container there (loaded natively or through config, not readable statically).

**Delivery / hooking:** events are queued and matched in native `XPatternMatcher` (`XWorldInfo_0.XPatternMatcher_1`; native maps `EventToWaitingPatternsMap` +0x00A4, `EventToListeningElementsMap` +0x0120, `GlobalFlagNameSet` +0x022C). No `On*` / `Notify*` / `Event*` script function is declared on any `XPatternEvent_*`, `XPatternCommand_*`, `XPattern` (only `GetPatternName()` native) or `XPatternContainer` (only delegate `OnPatternContainerChanged(XPatternContainer PatternContainer)`). Script-visible exits:
1. Delegate `XPatternMatcher.OnPatternMatched(Name PatternName, Name FilterName, out Array<Object<XPatternPassedOutParameter>> Parameters)` (property `__OnPatternMatched__Delegate` +0x029C). Whether anything binds it is not readable statically.
2. Kismet `XSeqEvent_PatternMatched` (> `XSeqEvent_KismetPatternCommand` > SequenceEvent; `ContainerRef` +0x0090, `BasePatternArchetype` +0x00B0, `FilterName` +0x00D0, `CachedInGamePatternArchetype` +0x00D8, `QueuedActivationData` +0x00DC), fired by `XPatternCommand_ActivatePatternMatchedKismetEvent` (last element of every toss pattern). An observer can watch `SequenceEvent.TriggerCount` (+0x0078) / `ActivationTime` (+0x0074) of such an event, but **no DLCA package places a `XSeqEvent_PatternMatched` on any of the three toss containers** (DLCA ones point at `DLCA_Arc_XPatterns.*`, `Arc_XCombatMusic.*`, `Arc_SEmporia.UnDeadSpawned`, `Arc_XPattern_Elizabeth.PatternContainer_Elizabeth` and three `NonCombat_PatternContainer_Elizabeth_{Global,PlayerStatCallOut,PlayerStatTrackers}`).

So for 0.11.0: poll the memory fields in sections 3 and 4; the pattern events are not observable through ProcessEvent.

How found: `exports_index.tsv` (awk on class column for `XPatternEvent_AIElizabeth*`, `XPatternCommand_TriggerLizTossOpportunity`, ...); `pkg.py props DLCA_BW_P.xxx '^Arc_XPattern_Elizabeth\.(Containers\.PatternContainer_LizTossTriggers|Combat_PatternContainer_Elizabeth_CatchItem|NonCombat_PatternContainer_Elizabeth_CatchCoin)' --depth 6`; `pkg.py class XPatternMatcher` / `XPattern` / `XSeqEvent_KismetPatternCommand`; `pkg.py dump <DLCA file> '^XSeqEvent_PatternMatched$'` over every DLCA package with such an event; ObjectDump grep.

### 9. Kismet (answer 6)

`XSeqAct_SetElizabethAbilities`: +0x0084 `AbilitiesToModify` Struct<`XAIElizabethAbilities`>, +0x0088 `AllAbilities` Bool, +0x0088 `ShouldCancelTossOnTossDisable` Bool (default True). Input links: 0 `Enable`, 1 `Disable`; no variable links; `bCallHandler` False (native).

| Package | Op | Input driven | Abilities | Driven by |
|---|---|---|---|---|
| `DLCA_HUB_P.xxx` | `Main_Sequence.XSeqAct_SetElizabethAbilities_0` | 1 `Disable` | `CoinToss` | `XSeqEvent_RemoteEvent_13` (`EventName` = `LizInitComplete`) or `SeqCond_CompareBool_0` TRUE -> `XSeqAct_ActivateRemoteEvent_8` (`TeleportLiztoMarker`) -> `XSeqAct_ElizabethForcePerceptionState_0` (`bResetElizabethCombatPerceptionData` True) -> this |
| `DLCA_BW_Game.xxx` | `Main_Sequence.XSeqAct_SetElizabethAbilities_0` | 1 `Disable` | `CoinToss`, `LizRes` | `XSeqEvent_RemoteEvent_0` (`LizInitComplete`) -> `XSeqAct_ActivateRemoteEvent_8` (`TeleportElizabethToPlayer`) -> this |
| `DLCA_ZEP_P.xxx` | `Main_Sequence.XSeqAct_SetElizabethAbilities_3` | 0 `Enable` | `WeaponToss`, `VigorAmmoToss`, `HealthToss`, `CoinToss` | `XSeqEvent_RemoteEvent_13` (`LizInitComplete`, `MaxTriggerCount` 1, `bEnabled` False; turned on by `SeqAct_Toggle_6` input 0 from `XSeqAct_ActivateRemoteEvent_1` (`EventName` = `ActivateElizabeth`), and off again by its own output to `SeqAct_Toggle_6`:1) -> `Sequence_21` 'In' ... 'Done' -> `XSeqAct_EndScriptBehavior_0` -> this |
| `Elizabeth_Base.xxx` (DLCA copy) | `XSeqAct_SetElizabethAbilities_0` / `_1` | 0 `Enable` / 1 `Disable` | `LockPicking` (`ShouldCancelTossOnTossDisable` False) | `XSeqAct_PatternMatcherSetGlobalFlag_0` / `_2` (`FlagNames` = [`LockpickingDisabled`]) |
| `DLCA_EMP_*`, `DLCA_TWN_*` | none | - | - | no op of their own. `CurrentElizabethAbilities` lives on the one live `DLCA_Master_P.TheWorld.PersistentLevel.XWorldInfo_0` (no Liz overrides in its props), and arenas stream into that world (PLAN.md: map name stays `DLCA_Master_P`), so EMP / TWN most likely inherit the hub's state (`CoinToss` off) rather than the all-True `DefaultElizabethAbilities` (inferred; read +0x0688 live to confirm) |

`XSeqAct_ForceLizToss`: +0x0094 `ItemType` Byte<`EXLizItemToTossType`> (default `EXLizItemToTossType_Coin`), +0x0098 `WeaponOverride` `Object<XWeapon>`; inputs 0 `Throw`, 1 `Catch`, 2 `Cancel`; outputs 0 `Out`, 1 `Failed`, 2 `Caught`, 3 `Cancelled`; variable link `Elizabeth` (`PropertyName` `Targets`). **Not placed in any DLCA package**; only 4 placed in the base game (`S_BW_Madison_A_Liz.xxx` `XSeqAct_ForceLizToss_0`, `_1`; `S_BW_Sherman_Liz.xxx` `XSeqAct_ForceLizToss_0`, `_2`).

`XSeqEvent_LizTossedCoin`: output `Activated`; variable links `LizCashAmountGiven`, `LizCashBudgetRemaining` (Int, writeable); `MaxTriggerCount` 0. No instance placed in any package (only `Default__`).

Other Elizabeth Kismet in DLCA (not toss): `XSeqAct_ElizabethForcePerceptionState` x16, `XSeqAct_SetPlayerLizNavDestination` x23, `XSeqAct_TeleportElizabethToPlayer` x1.

How found: `exports_index.tsv` grep for `XSeqAct_SetElizabethAbilities|XSeqAct_ForceLizToss|XSeqEvent_LizTossedCoin|XSeq*Liz*|XSeq*Elizabeth*` in DLCA rows; `pkg.py kismet <file> '.' 'SetElizabethAbilities'`; full `pkg.py kismet` of DLCA_HUB_P / DLCA_BW_Game / DLCA_ZEP_P / Elizabeth_Base and awk for links into the op; `pkg.py props XCore.xxx 'Default__XSeqAct_ForceLizToss'` (link names); `pkg.py props <DLCA *_P.xxx> 'PersistentLevel\.XWorldInfo_\d+$'` (no Liz overrides; `GameInfoArchetype` = `DLCA_Arc_General.DLCAGameInfo_Hub` / `_Room01`..`_Room04` / `_Base`).

### 10. Not readable statically
- Exact order and timing of `ItemTossState` transitions, and which state coincides with the prompt (native state machine).
- Bit masks of the Bool fields and inner offsets of the catch-param structs (take them from reflection at run time).
- Whether the granted amount comes from the rule set or the loot definition when both exist, and whether the native catch calls `ClientAdjustCurrency` through ProcessEvent.
- The key bound to input alias `CatchFromLiz` (coalesced ini). Checked: not in loose `XGame\Config\DefaultInput.ini`, not as a string in `BioShockInfinite.exe`; the name exists in NameDump (`[49474] CatchFromLiz`).
- Whether CitC arenas keep the hub's `CurrentElizabethAbilities` (`CoinToss` off) in EMP / TWN (inferred from the single persistent world; read `XWorldInfo_0` +0x0688 live).
- Whether the native catch calls any Event UFunction (`ClientAdjustCurrency`, `ClientAcquireLootItem`, `ServerTransactLootItem`, `XWeapon.ClientStartGivenTo`) that a ProcessEvent hook would see.
- Who binds `XPatternMatcher.__OnPatternMatched__Delegate`, and which object references the three toss pattern containers.

### Verification note (adversarial pass, 2026-12-14)
Re-ran the tools on every ClassDump offset in sections 3, 4, 7, 8 and 9, every enum value, all function flags and params, the rule-set table (class default plus 6 archetypes), the catch-param archetype values, the loot definitions, the pattern containers (names, sequences, `Type` / `ProbabilityModifier` / `TriggerRejectionPattern`, delays), the Kismet ops and their links, and the ObjectDump paths: all matched. Fixed: the `XAction_TossItem` values were the class defaults, not the `Gen_ActionGraph` instances (which override them); "In ClassDump" for `XPatternEvent_AIElizabethItemToss` / `XLootDropItemDefinition` (both present); `XClikHUDLizPromptImages` has no functions; EMP / TWN abilities (persistent-world caveat); the absolute "ProcessEvent sees nothing" claim (softened to "unverified"); the amount source (marked inferred). Added: `XPawn` `Needs*` offsets, `InvulnerableState` / `HasInvulnerableFlag` (`IF_CATCH_ITEM`), candidate Event UFunctions for the grant, the ZEP event enable chain, `DLCA_Reset_Level_P`, the `XLootDropItemDefinition` offsets. Scratch: `dist\recon-0.11.0\verify_p1a_liz_toss\`.

---

## 1b Skylines and freight hooks

### Key answers
- **One class for both.** Skyline rails and freight hooks (hang points) are both `XCore.XTBarSplineActor` (XTBarSplineActor > XSplineLoftReactiveActor > XReactiveActor > Actor > Object). A hook is an XTBarSplineActor whose archetype chain ends in `Arc_XZiplines.XTBarSplineActor_Hangpoint`, which sets `TBarConfigData.bIsBollard = True` and `bAICanUse = False`. A rail uses archetype `Arc_XZiplines.BasicSkyline.ZiplineSplineActorBasic`, which keeps the class defaults `bIsBollard = False` and `bAICanUse = True`. Rails come in pairs (`InboundTBar`/`OutboundTBar`) under one `XTBarSplineParent`. All rails and hooks are listed in `XWorldInfo.WorldXTBarSplineActors` (+0x7D4).
- **Riding now:** `Actor.Physics` (+0x84) = `PHYS_XTBar` (16) while on a rail or hook, and `PHYS_XTBarToGround` (17) during the rail-to-ground drop. `PHYS_Falling` (2) covers jumps and falls. The rail is `XPawn.TBarActor` (+0x502C, `Object<XTBarSplineActor>`). The position along it is `XPawn.CurrentPathInfo` (+0x5070, XTBarPathInfo): `.TotalSplineDistance`, `.CurrentPosition.SplineDistance`, `.CurrentPosition.Node`, `.Speed`, `.SpeedFactor`, `.TransferType`. The game's own MP sync data is `XPawn.ReplicatedTBarAttachData` (+0x5030, {TBarToAttachTo, TotalSplineDistance, IsJumpingOff, TimeToAttach, TransferType}) plus `XPawn.ReplicatedTotalTBarSplineDistance` (+0x5044).
- **AI on a rail:** the same `Physics` and `TBarActor` fields, plus `XPawn.AITBarPathObjectUseStatus` (+0x12BC, `XPawn.EAITBarUseStatus`: 0 TBUS_None, 1 TBUS_JumpingToTBar, 2 TBUS_RidingOnTBar, 3 TBUS_JumpingFromTBarToTBar, 4 TBUS_JumpingFromTBar, 5 TBUS_AccidentDetected). AI mounting is native (`XActionRequest_MountTBar` = 1 in XActionModel.EXActionRequest, played by `XAction_TBar_Mount`). No script path exists.
- **Rail identity across machines:** each placed actor has a full path such as `DLCA_ZEP_Skyline.TheWorld.PersistentLevel.XTBarSplineActor_4`, and `XTBarSplineActor.Id` (+0x1784, Int) is unique within each arena (checked for all 58 placed actors). CitC has 8 rails (2 per arena) and 50 hooks (BW 16, EMP 20, TWN 9, ZEP 5).
- **Callability:** every skyline verb is native. The player verbs are unnumbered natives on XPlayerController: input handlers `XPerformGroundToTBarTransfer()`, `XJumpOffTBar()` and others, and RPCs `ServerPerformGroundToTBarTransfer(XUsableTBarInfo)` and others. All are iNative 0 and callable through ProcessEvent. A ProcessEvent hook most likely sees the `Server*` RPCs (Native|Event|Net), the Kismet handlers (`XTBarSplineActor.OnToggle`, `XPawn.OnDetachFromSkyline`), the XPawn `On…DelayComplete` timer callbacks and the engine events `Landed` (for XHuman the override `XHumanoid.Landed`, script event, which super-calls `Pawn.Landed` in script), `Pawn.Falling` and `NotifyLanded` (`PlayerController.NotifyLanded` overrides `Controller.NotifyLanded`) (inferred; verify in a run). `Actor.SetPhysics` is numbered (3970) and cannot be called that way.
- **Kismet:** arena wave scripts fire remote events `SkylineOn`/`SkylineOff` (BW) and `TurnOnSkyline`/`TurnOffSkyline` (EMP). These toggle the rails (`SeqAct_Toggle` -> `XTBarSplineActor.OnToggle`, which sets `IsEnabled`). EMP's `TurnOffSkyline` also runs `XSeqAct_DetachFromSkyline` on the player (-> `XPawn.OnDetachFromSkyline`). ZEP gates its rails by streaming: `UpdateSkylinesEnabled` (DLCA_ZEP_P) hides level `DLCA_ZEP_Skyline` when `CurrentWave` is 8 or 12 and makes it visible otherwise; TWN rails are never toggled. There is no Kismet or pattern marker for an individual jump or landing. The pattern events (`XPatternEvent_PlayerPerformingGroundToTBarTransfer` etc.) are fired natively and are used only by Elizabeth's barks and the `DLCA_Arc_XPatterns.CashAwards` patterns.

---

### 1. Classes (rails, hooks, nodes, markers, volumes)
All are in XCore and in ClassDump (the hub run loaded the classes, but no rail or hook instance exists in the hub: ObjectDump has only `XCore.Default__XTBarSplineActor`).

| Class | Parent chain | Role |
|---|---|---|
| XTBarSplineActor | XSplineLoftReactiveActor > XReactiveActor > Actor > Object | rail or hook (implements interface XTBarImplementation, field `VfTable_IXTBarImplementation` +0x1214) |
| XTBarSplineParent | Actor > Object | pairs two rails: `OutboundTBar` +0x1FC, `InboundTBar` +0x200 (`Object<XTBarSplineActor>`), `InstancedStaticMeshComponent` +0x204 |
| XTBarSplineLoftNode | XSplineLoftActor > SplineLoftActor > SplineActor > Actor > Object | spline node (hooks use LoftNode) |
| XTBarSplineChildNode / XTBarSplineParentNode | XTBarSplineLoftNode > ... | rail spline nodes (no own props) |
| XTBarToGroundVolume | XAnnotationVolume > XAnnotationBase > Volume > BRUSH > Actor > Object | where rail-to-ground drops may land: `MaxSlopeDegrees` +0x238, `DetachEffectOverride` +0x23C |
| XGroundToTBarVolume | same | `TBarToJumpTo` +0x238 `XWeakReference<XTBarSplineActor>`, `TargetActor` +0x258 (none placed in CitC) |
| XTBarLocationMarker | XMarker > Note > Actor > Object | `TBar` +0x204 `XWeakReference<XTBarSplineActor>`, `TBarLocation` +0x224 XSplinePosition (none placed in CitC) |
| XKynapseTBarPathObjectComponent | ActorComponent > Component > Object | AI path data of a rail: `TBarPathObjectMap` +0x48 MapProperty, `bInitialized` +0x84 |
| XKynapseBollardPathObjectComponent | ActorComponent > Component > Object | `BollardPathObjectPointerArray` +0x48, `bInitialized` +0x54 |
| XAIContextMarkerTBarJumpPoint | XAIContextMarkerBase > Actor > Object | AI ground<->rail jump points (archetype `Arc_XZiplines.TBarJumpPoint` in BW_SL/TWN_Geo_Skyline/ZEP_Skyline; `Arc_XZiplines.TBarJumpPoint_BigJumps` for all 49 in DLCA_EMP_SL): `bProcessAsRegularPointOnTBar`/`bIsSongbirdAttachment` +0x20C (bits), `JumpToJumpPoints` +0x210, `MaxYawDetachAngleDeviationDeg` +0x21C, `MinDetachSpeedScale` +0x220, `MaxDetachSpeedScale` +0x224, `MaxAngleFromVerticalForValidSongbirdTransfer` +0x228, `PathObjectsRelationshipManager` +0x22C |
| XAIContextMarkerActualTBarJumpFromLocation | XAIContextMarkerTBarJumpPoint > ... | `JumpPointToActualLocationMatching` +0x238 (ELocationMatching: 0 ELM_Approaching, 1 ELM_Leaving, 2 ELM_Always), `PathActivationDistance` +0x23C, `JumpActivationDistance` +0x240, `JumpPitchDegrees` +0x244 |
| XAIContextMarkerDynamicGroundToTBarJumpPoint | XAIContextMarkerTBarJumpPoint > ... | `ActualJumpFromLocationMarkersArray` +0x238 |
| XAIContextMarkerBollardBase | XAIContextMarkerBase > Actor > Object | `PathObjectComponent` +0x20C, `AutoGenerateConnections` +0x228 (bit), `Id` +0x22C |
| XAIContextMarkerBollardAttachPoint | XAIContextMarkerBollardBase > ... | one per hook in CitC: `ManualJumpToBollards` +0x230, `ManualJumpToGroundPoints` +0x23C, `AutoGenJumpToGroundPoints` +0x248, `AutoGenJumpToBollards` +0x254 |
| XAIContextMarkerGroundToBollardJumpPoint | XAIContextMarkerBollardBase > ... | `ManualJumpToBollards` +0x230, `AutoGenJumpToBollards` +0x23C |
| XAISkylinePatrolPathVolume | Volume > BRUSH > Actor > Object | no own props |
| XSkylineCrate | XReactiveSkeletalMeshActor > XReactiveActor > Actor > Object | rides rails (not placed in CitC) |
| XSkylineMine | XReactiveInterpActor > ... > Actor > Object | `TimeoutDuration` +0x1248, `SkylineWeaponLockoutDelay` +0x124C; `Touch` (script event) -> `XTouch` (native) (not placed in CitC) |
| XTBarAttachment family (XStandardTBarAttachment, XIndexedTBarAttachment, XManualTBarAttachment, XTBarBridgeAttachment) | XTBarAttachment > Actor > Object (XTBarBridgeAttachment > XIndexedTBarAttachment > XStandardTBarAttachment > XTBarAttachment) | decoration attached along rails |
| Attachment managers (XTBarAttachmentManager, XIndexedTBarAttachmentManager, XManualTBarAttachmentManager, XTBarEvenSpacingAttachmentManager, XTBarNodeAttachmentManager, XTBarBridgeAttachmentManager) | XTBarAttachmentManager > Object (not actors) | placement helpers |
| Interfaces XUsesTBar, XTBarImplementation, XCausesTBarDodge | Interface > Object | no script functions |

"Skyline", "Zipline" (archetype package `Arc_XZiplines`, `UseDisplayString = ZIPLINE`), "Hangpoint", "Bollard" and "SkyHook" (the player's hand tool, `XPawn.SkyHook` +0x72C XSkeletalMeshComponent) all point to the TBar system. No classes named Rail, Freight, Grapple or Magnet exist. "Hook" in class names appears only as `XAIBehaviorIsTargetOnHookPoint`.

Other TBar/Skyline-named XCore classes (not detailed here; chains from `pkg.py class`): Kismet `XSeqAct_DisconnectFromTBar` (own prop `bJumpingOff` Bool; no script handler), `XSeqAct_ScaleTBarSpeed` (`FactorToScaleSpeedBy`, `BlendInOutTime`), `XSeqAct_ScaleReactiveActorTBarSpeed` (handler `XReactiveActor.OnScaleReactiveActorTBarSpeed`, script), `XSeqAct_PerformTBarDenial`, `XSeqAct_ChangeHandymanSkylineDenial`, `XSeqEvent_TBarUsed` (SequenceEvent, no props, fired natively; none placed in CitC) (all > SequenceAction/SequenceEvent > SequenceOp > SequenceObject > Object); cameras `XCamMode_TBar`, `XCamMode_TBarToGround`, `XCamMode_TBarMeleeTransferToTBar` (> XCamMode_FirstPerson > XCameraMode > Object); anim `XPFOnTBar`, `XPFTBarSwayDirection` (> XAnimationParamFilterBase > Object), `XSkelControlSkylineActor` (> SkelControlBase > AnimObject > Object), `XAnimNotify_DenySkyline` (> AnimNotify > Object); `XDenySkylineGameplayProc` (> XGameplayProc > Object); HUD `XClikHUDSkylineControls` (GFx); `XRB_TBarConnectionJointHandle` (> XRB_JointHandle > Object); `XTBarUtils` (> Object, struct holder). Pattern classes: 31 `XPatternEvent_*TBar*/*Skyline*` and `XPatternContext_*` classes (e.g. `XPatternEvent_PlayerTBar`, `XPatternEvent_PlayerToOtherTBar`, `XPatternEvent_PlayerStartingAirToTBarTransfer`, `XPatternContext_PlayerCanJumpToSkyline`), none with functions.

How found: `python -I lib.py <Class>` (scratch helper over the script DB plus ClassDump), and a name scan of `data["classes"]` for `TBar|Sky.?line|Bollard|Hook|Hang|Zip.?line|Rail|Freight|Grapple|Magnet|Spline`.

#### XTBarSplineActor own properties (ClassDump offsets)

| Offset | Name | Type | Meaning |
|---|---|---|---|
| +0x1218 | MaxFacingAngleDegreesForUse | Float | default 120, rail archetype 90, hook archetype 180 |
| +0x121C | TBarRequiresLineOfSight, bDisregardGameDifficultyTBarScaling, bIsSongbirdSpline, bIsTBarDenied, IsEnabled | Bool (bits, resolve by reflection) | `IsEnabled` = toggled by Kismet (OnToggle); `bIsTBarDenied` = Handyman denial active |
| +0x1220 / +0x1224 | ClientFixupTime / ClientMaxDistanceToAllowAccelerationFixup | Float | MP client correction (0.5 s / 1000) |
| +0x1228 | TBarConfigData | Struct XTBarConfigurationData | see 3. |
| +0x124C / +0x1478 | PawnTBarEffects / ActorTBarEffects | Struct XTBarEffects | FX |
| +0x1720 | Spline | `Object<XTBarSplineLoftNode>` | first node |
| +0x1744 | SpeedScale | Float (Transient) | Kismet speed scale (set by XSeqAct_ScaleTBarSpeed, inferred from names; that action has no script handler) |
| +0x176C / +0x1770 | Head / Tail | `Object<XTBarSplineLoftNode>` | rails: Head == Tail (closed loop, inferred); hooks: two nodes |
| +0x1774 / +0x1778 | MinSpeed / MaxSpeed | Float | baked |
| +0x177C / +0x1780 | BeginningThresholdPct / EndThresholdPct | Float | 0.2 / 0.8 |
| +0x1784 | Id | Int | unique per arena (table in 6.) |
| +0x1788 | TBarPathObjectComponent | `Component<XKynapseTBarPathObjectComponent>` | AI path data |
| +0x17A4 / +0x17A8 / +0x17AC | AISpeedFactor / AISkylineTransferGravityFactor / AIPathDataHeightAdjustment | Float | AI tuning |
| +0x17E0 | TotalLengthOfAssociatedSpline | Float | rails 29,655 to 80,075; hooks 8.24 / 9.71 / 41.7 / 152.2 |
| +0x17E4 | ActorsRidingThisTBar | `Array<Object<Actor>>` | **who is on this rail now** (pawns and riding actors) |
| +0x17F0 | TBarDenialParams | Struct XTBarDenialParams | |
| +0x1888 / +0x188C | TBarDenialStartTime / TBarDenialDamageInstigator | Float / `Object<Actor>` | |
| +0x18A0 | TBarSplineParent | `Object<XTBarSplineParent>` | rails only |
| +0x18A8 | ManagedEdges | `Array<Struct XTBarPathObjectEdgeData>` | AI edges |

Inherited: `XSplineLoftReactiveActor.CachedSplineConnections` +0x1204 (`Array<XSplineConnectionInfo {Node, Bounds}>`), `IsSplineLoftReactiveActorGameplayDirty` +0x1210.

#### XTBarSplineLoftNode (and child/parent nodes)
`ControlsSpeed` +0x2A4 Bool, `ZoneStartSpeed` +0x2A8, `SpeedCurvePoint` +0x2AC InterpCurvePointFloat (rails: `OutVal` = zone speed), `ActorSpeedCurvePoint` +0x2C0, `MaterialReplacedByTranslucentMaterial` +0x2D4, `MaterialIndexOfTranslucentMaterial` +0x2D8. Engine `SplineActor`: `Connections` +0x1FC (`Array<SplineConnection {SplineComponent, ConnectTo}>`), `SplineActorTangent` +0x208, `LinksFrom` +0x218, `nextOrdered` +0x224, `prevOrdered` +0x228. `SplineComponent`: `SplineInfo` +0x1C4 (InterpCurveVector), `SplineReparamTable` +0x1E4. Callable spline maths (unnumbered natives, iNative 0): `SplineComponent.GetLocationAtDistanceAlongSpline(Float Distance) -> Vector`, `GetTangentAtDistanceAlongSpline(Float Distance) -> Vector`, `GetSplineLength() -> Float`.

#### XTBarSplineActor functions

| Function | iNative | Flags | ProcessEvent |
|---|---|---|---|
| OnToggle(`Object<SeqAct_Toggle>` Action) | 0 | Defined Simulated Public (script, 206 B) | callable; seen when Kismet toggles a rail (inferred: Kismet handlers run through ProcessEvent). Calls `OnTBarUsageToggled` and sets `IsEnabled` |
| OnTBarUsageToggled(Bool WasEnabled) | 0 | Final Native Private | callable; not seen when OnToggle's bytecode calls it (a script-to-native call goes through CallFunction, not ProcessEvent; UE3 convention, inferred) |
| OnToggleAICanUseTBar(`Object<XSeqAct_ToggleAICanUseTBar>` Action) | 0 | Final Native Public | Kismet handler (seen via Kismet, inferred) |
| OnPerformTBarDenial(`Object<XSeqAct_PerformTBarDenial>` KismetAction) | 0 | Defined Public (script) | Kismet handler; calls StartTBarDenial |
| StartTBarDenial(out `Struct<XTBarDenialParams>` Params, `Object<Actor>` DamageInstigator) | 0 | Final Native Public HasOutParms | callable |
| StopTBarDenial(), StartTBarDenialEffects(), ApplyTBarDenialDamage() (Private), OnReactionDestroySelf() | 0 | Native | callable |

How found: `python -I pkg.py class XTBarSplineActor`, `grep 'Function XCore.XTBarSplineActor' ObjectDump.txt` (all 9 exist at run time).

---

### 2. Enums
`Actor.EPhysics` (Engine): 0 PHYS_None, 1 PHYS_Walking, 2 PHYS_Falling, 3 PHYS_Swimming, 4 PHYS_Flying, 5 PHYS_Rotating, 6 PHYS_Projectile, 7 PHYS_Interpolating, 8 PHYS_Spider, 9 PHYS_Unused2, 10 PHYS_RigidBody, 11 PHYS_SoftBody, 12 PHYS_NavMeshWalking, 13 PHYS_Unused, 14 PHYS_Custom, 15 PHYS_XAnimControlled, **16 PHYS_XTBar, 17 PHYS_XTBarToGround**, 18 PHYS_XCharging, 19 PHYS_MAX.

| Enum (owner) | Values |
|---|---|
| XUsesTBar.EXTBarTransferType | 0 ETT_None, 1 ETT_PlayerAirToTBarAttach, 2 ETT_PlayerTBarToTBarLookAtAttach, 3 ETT_PlayerTBarToTBarMeleeAttach, 4 ETT_PlayerReverseTBarToTBarAttach, 5 ETT_PlayerTBarSameLineDodgeAttach, 6 ETT_PlayerGroundToTBarAttach, 7 ETT_AITBarAttach, 8 ETT_ActorGroundToTBarAttach, 9 ETT_MAX |
| XPawn.EAITBarUseStatus | 0 TBUS_None, 1 TBUS_JumpingToTBar, 2 TBUS_RidingOnTBar, 3 TBUS_JumpingFromTBarToTBar, 4 TBUS_JumpingFromTBar, 5 TBUS_AccidentDetected, 6 TBUS_MAX |
| XPawn.XForceAttachToTBarResult | 0 _Success, 1 _SplinePositionInvalid, 2 _AttachingDeadPawn, 3 _IncorrectTransferTypeForPawnType, 4 _FarMoveActorFailure, 5 _FailureUnknown, 6 _MAX (prefix `XForceAttachToTBarResult`; no script function returns it, so the attach routine is native only) |
| XPawn.EXLandingMufflingResult | 0 ELMR_Uninitialized, 1 ELMR_Success, 2 ELMR_Failure, 3 ELMR_MAX |
| XMiscUtils.EXGameplayState (Engine) | relevant: 14 EPS_AirborneNoControl, 16 EPS_Walking, 17 EPS_LongFalling, 18 EPS_Sprinting, **26 EPS_OnTBar**, 27 EPS_HitSkylineMine (0 EPS_None ... 64 EPS_StuckWithProjectile, 65 EPS_MAX) |
| XGameUtils.EPawnStatusChange | relevant: 30/31 EPSC_Entered/LeftAirborneNoControlState, 36/37 EPSC_Entered/LeftLongFallingState, **48 EPSC_EnteredOnTBarState, 49 EPSC_LeftOnTBarState**, 50/51 EPSC_Entered/LeftHitSkylineMineState (72 EPSC_MAX) |
| XActionModel.EXActionRequest | 1 XActionRequest_MountTBar, 16 _PathObjectLeap, 17 _BallisticLeap, 19 _DenyTBarLeap, 32 _TBarReactToMelee, 58 _FullBody_IncomingTBarToGroundMelee (73 _MAX) |
| XAction_TBar_Mount.EXActionTBarMountType | 0 _GroundToTBar_Blended, 1 _GroundToTBar_Ballistic, 2 _TBarToTBar_Ballistic, 3 _TBarToTBar_Immelman, 4 _GroundToTBar_Songbird, 5 _TBarToTBar_Songbird, 6 _TBarToTBar_Immelman_Songbird, 7 _MAX (prefix `EXActionTBarMountType`) |
| XAction_TBar_Mount.EXActionTBarMount_BallisticState | 0 _GroundToTBarIntro, 1 _Diving, 2 _Attached, 3 _MAX (prefix `EXActionTBarMount_BallisticState`) |
| XAction_SkylineDenialJump.XSkylineDenialJumpState | 0 ESDJS_StartIntro, 1 ESDJS_Intro, 2 ESDJS_StartLeap, 3 ESDJS_InAir, 4 ESDJS_StartRecovery, 5 ESDJS_Recovery, 6 ESDJS_FallToGround, 7 ESDJS_MAX |
| XAIBehaviorDenyTBar.EXDenyTBarState | 0 XDTS_MoveRequest, 1 XDTS_MovingToLeap, 2 XDTS_Leaping, 3 XDTS_Finished, 4 XDTS_MAX |
| XAction_BallisticJump.XBallisticJumpState | 0 EBJS_StartLeap ... 7 EBJS_StartLanded, 8 EBJS_Landing, 9 EBJS_ForcePosition, 10 EBJS_FallToGround, 11 EBJS_Finished |
| XCamMode_TBarMeleeTransferToTBar.EXTBarMeleeToTBarCamState | 0 XTMTCS_TrackTarget, 1 XTMTCS_FollowSkyline |
| XDLCBDamageType.EPhysicsWhenKickedOffSkyline | 0 PCSB_None, 1 PCSB_Ragdoll, 2 PCSB_Falling (Burial at Sea) |
| XHomingProjectile.TBarTrackingState | 0 TBTS_Default, 1 TBTS_Buffetting, 2 TBTS_InDangerZone, 3 TBTS_SimulatingNearMiss |
| XTBarSplineChildNode.ESplineChildNodeContext / ESplineChildNodeMode | SCNC_Parent/External/Force; SCNM_Auto/User |

Other TBar-related enums (not movement modes; added by verifier, from `pkg.py enum`):

| Enum (owner) | Relevant values |
|---|---|
| XPawn.EXWeaponTypeLockedFlag | 9 XWeaponLocked_OnTBar, 10 XWeaponLocked_NotOnTBar, 11 XWeaponLocked_TBarToGround (17 _MAX) |
| XAction_Idle.EXAction_Idle_Type | 4 EXAction_Idle_Type_TBar (5 _MAX) |
| XAction_Frozen.EXAction_Frozen_State | 0 EXAction_Frozen_State_TBarFrozen, 1 _Frozen, 2 _Recovering |
| XGameUtils.EContextMarkerType | 2 CMT_TBarPoint, 9 CMT_BollardAttach, 10 CMT_BollardGroundJump (13 CMT_MAX) |
| XAIPatrolPath.EPatrolPathType | 3 PPT_SkylineMeandering (0 Loop, 1 Shuttling, 2 Meandering) |
| XAITargetSelector.EXTargetSelectionConstraintType | 22 TSCT_IsOnTBar |
| XAIElizabethController.EXMoveBesidePlayerMovingSubState | 2 EXMoveBesidePlayerMovingSubState_FollowPlayerOnTBar |
| XAIElizabethController.EXLizCoverNearPlayerBehaviorState | 2 EXCoverNearPlayerBehaviorState_FollowPlayerOnTBar |
| XHomingProjectile.HomingTrackingState | 2 HTS_TBarTracking, 3 HTS_Dismounting, 4 HTS_TBarBeingDodged |
| XAIContextMarkerActualTBarJumpFromLocation.ELocationMatching | 0 ELM_Approaching, 1 ELM_Leaving, 2 ELM_Always |
| XSkelControlSkylineActor.EXSkylineActorAxis | 0 EXSAA_Yaw, 1 EXSAA_Pitch, 2 EXSAA_Roll |

No other custom movement-mode enum exists. Skyline state is Physics 16/17 plus the pawn state EPS_OnTBar.
How found: `pkg.py enum 'EPhysics$'`, `pkg.py enum 'TBar|Skyline|Bollard|EXGameplayState|EPawnStatusChange|LandingMuffling'`, `pkg.py enum 'EXActionRequest$'`.

---

### 3. Structs (members; offsets inside the struct are inferred from member sizes and match the ClassDump gaps; resolve them by reflection)
**XUsesTBar.XTBarPathInfo** (size 0x98; at XPawn +0x5070, XReactiveActor +0xEF4, XFloatingSection +0x290)

| +off | Member | Type |
|---|---|---|
| 0x00 | CurrentPosition | XSplinePosition (0x00 PositionOnSpline XFloatingPosition {LocalVector +0, SectionIndex +0xC}; 0x10 SplineDistance Float; 0x14 Node `Object<XSplineLoftActor>`) |
| 0x18 | TotalSplineDistance | Float (distance along the whole rail, inferred from the replicated twin) |
| 0x1C | LastHitActor | `Object<Actor>` |
| 0x20 | Speed | Float |
| 0x24 | bSpeedFactorLocked, bAttachedAtBeginning | Bool bits |
| 0x28 / 0x2C / 0x30 | SpeedFactor / MomentumSpeedBonus / ThrottleSpeedBonus | Float |
| 0x34 | AttachFactor | Float (0..1 progress of the attach jump, inferred) |
| 0x38 | TimeToAttach | Float |
| 0x3C / 0x4C | BeginAttachPoint / EndAttachPoint | XFloatingPosition |
| 0x5C | TransferType | `Byte<EXTBarTransferType>` |
| 0x60 | BallisticCalculator | XBallisticZCalculator {InitialZVelocity, InitialZDelta, GravityZ, SectionIndex} |
| 0x70 | EndAttachTangent | XFloatingDirection |
| 0x80 | TranslucentNodes | `Array<Object<XTBarSplineLoftNode>>` |
| 0x8C | RadialBlurEffectActor | `Object<RadialBlurActor>` |
| 0x90 / 0x94 | ClientFixupSpeed / ClientFixupAcceleration | Float |

**XUsesTBar.XTBarAttachReplicationData** (0x14; XPawn +0x5030, XReactiveActor +0xFD0, XFloatingSection +0x338): 0x00 TBarToAttachTo `Object<XReactiveActor>`, 0x04 TotalSplineDistance Float, 0x08 IsJumpingOff Bool, 0x0C TimeToAttach Float, 0x10 TransferType `Byte<EXTBarTransferType>`.
**XGameUtils.XUsableTBarInfo** (0x1C): 0x00 ClosestPosition XSplinePosition, 0x18 TBar `Object<XTBarSplineActor>`.
**XPawn.XTBarToGroundData** (0x5C; XPawn +0x5290): 0x00 LandingPoint XFloatingPosition, 0x10 LandingRotation XFloatingRotator, 0x20 DetachPoint XFloatingPosition, 0x30 BallisticCalculator, 0x40 TransferSeconds Float, 0x44 MeleeTarget `Object<Actor>`, 0x48 MeleeTargetInitialLocation XFloatingPosition, 0x58 bInitialized / **bIsBollardToGround** (bits).
**XTBarImplementation.XTBarConfigurationData** (XTBarSplineActor +0x1228): DistanceFromEndToIgnoreAttach Float, CameraMode `Object<XCamMode_TBar>`, bPlayerCanUse, bPlayerCanJumpOff, bPlayerShouldAutoImmelman, **bIsBollard**, bAICanUse, ShouldBuildPathData, bUseSplineRotation (Bool bits), MinDistanceToGroundToUse, AIMaxAttachHeight, AIMaxDetachHeight, AIMaxDistanceFromDeatchPointToGenerateDetachNode, PathLockoutTimeSeconds, TimeToAttach (Float). Class defaults (`XCore.Default__XTBarSplineActor` in XCore.xxx): DistanceFromEndToIgnoreAttach 512, bPlayerCanUse True, bPlayerCanJumpOff True, bPlayerShouldAutoImmelman False, bIsBollard False, bAICanUse True, ShouldBuildPathData True, bUseSplineRotation False, MinDistanceToGroundToUse 100, AIMaxAttachHeight 1200, AIMaxDetachHeight 800, PathLockoutTimeSeconds 4, TimeToAttach 0.5. Hook archetype `Arc_XZiplines.XTBarSplineActor_Hangpoint`: DistanceFromEndToIgnoreAttach 0, **bIsBollard True, bAICanUse False**, ShouldBuildPathData False. The hook prefabs (`Hangpoint_Prefab_Arc5`, `Hangpoint_Barge_PFB_Arc0/_Arc4`, `HangPoint_Small_Arc4`, `HangPoint_Balcony_Arc3`) add CameraMode `Arc_XZiplines.ZiplineCameraModeBasicLoose` and TimeToAttach 0.01. Rail archetype `ZiplineSplineActorBasic`: CameraMode ZiplineCameraModeBasicLoose, AIMaxDetachHeight 1600, AIMaxDistanceFromDeatchPointToGenerateDetachNode 3600, PathLockoutTimeSeconds 0.01.
**XUsesTBar.XTBarBankingParams** (XPawn +0x4F9C): MaxBankingAngleDegrees, MaxBankingAngleDegreesWhenZoomed, MaxBankingAngleDegreesChangePerSecond, BankingScalar, BankingStiffness, BankingDamping, BankingVelocity, BankingAngleRads (Float). XTBarPitchParams: MaxPitchAngleDegrees, ..., PitchAngleRads.
**XTBarImplementation.XTBarPathObjectEdgeData**: StartLocation, EndLocation, DetachVelocity (Vector), StartNode/EndNode `XWeakReference<XTBarSplineLoftNode>`, StartLocationSplineDistance, EndLocationSplineDistance, IsTBarToTBarPathObject, IsImmelman, StartJumpPoint `XWeakReference<XAIContextMarkerTBarJumpPoint>`, ActualTBarJumpPointLocation.
**XActionModel.XRequestMountTBarParams** (AI mount request, native only): DesiredTBar `Interface<XTBarImplementation>`, DesiredPawnStartPosition, DesiredPawnEndPosition, DesiredTBarAttachPosition (XFloatingPosition), DesiredTBarBallisticVelocity XFloatingDirection, DesiredTBarAttachNode, DesiredTBarAttachNodeDistance, ForceUseDesiredTBar, HasDesiredTBarBallisticVelocity, PerformImmelman, ActualJumpStartMarker.
**XActionModel.XActionContext_SkylineDenialParams**: DeniedSkyline `Object<XTBarSplineActor>`, DeniedSkylineEndPosition, DeniedSkylineMoveDirection XFloatingRotator.
**XTBarUtils.XTBarDenialParams**: LockoutSeconds (default 20), DamageType, StateEffect, PlayerFollowingStateEffect, TargetStateEffect, bOnlyPlayPlayerFollowingStateEffectOnOneTBar, IntensityParamName, TargetIntensityParamName, TargetIntensityVsTime, ApplyDamageDeltaSeconds, DamageStartSeconds, StateEffectStartSeconds, EffectIntensityRangeSeconds, DamageIntensityRangeSeconds.
How found: script DB `data["structs"][...]` (scratch x_structs.txt); `pkg.py props XGame/CookedPCConsole_FR/XCore.xxx 'Default__XTBarSplineActor$'`; `pkg.py props DLCA_ZEP_P.xxx 'XTBarSplineActor_Hangpoint$|Hangpoint_Prefab_Arc5$'`. ClassDump has no struct layouts (classes only).

---

### 4. Fields on pawns and controllers
The CitC player pawn is **XHuman** (ObjectDump: `DLCA_Master_P.TheWorld.PersistentLevel.XHuman_0`; controller `XPlayerControllerSPChallenge_0`). XHuman > XHumanoid > XPawn > Pawn > Actor > Object. XHuman and XHumanoid add no skyline fields; everything lives on XPawn. (XDLCCPawn's `LandingMufflingResult` +0x5EBC, `bIsTBarToGroundMufflingActive` +0x5EC0 and `TBarToGroundGroundLandingPoint` +0x5EC4 are Burial at Sea only.)

| Owner | Offset | Name | Type | Meaning |
|---|---|---|---|---|
| Actor | +0x84 | Physics | `Byte<EPhysics>` | 16 on rail or hook, 17 rail-to-ground drop, 2 falling or jumping |
| Actor | +0x90 | Base | `Object<Actor>` | |
| Actor | +0xBC | XFloatingSectionIndex | Int | |
| Actor | +0xE8 / +0xF4 | Velocity / Acceleration | Vector | |
| Actor | +0x60 | bNoCollidePlayerSkylineJump | Bool bit | geometry flag |
| XPawn | +0x502C | **TBarActor** | `Object<XTBarSplineActor>` | rail or hook being ridden (None otherwise; `XPawn.CannotJumpNow` reads it) |
| XPawn | +0x5070 | **CurrentPathInfo** | XTBarPathInfo | position, speed, transfer type |
| XPawn | +0x5030 | ReplicatedTBarAttachData | XTBarAttachReplicationData | MP attach data (TBarToAttachTo, IsJumpingOff) |
| XPawn | +0x5044 | ReplicatedTotalTBarSplineDistance | Float | MP distance along rail |
| XPawn | +0x12BC | AITBarPathObjectUseStatus | `Byte<EAITBarUseStatus>` | AI rail phase |
| XPawn | +0x0824 | PawnStateFlags | Qword | pawn-state bitmask (EPS_OnTBar 26, EPS_AirborneNoControl 14, EPS_LongFalling 17). [editor: 1c §2 / §3 decode the native "in state" test as bit = state value - 1, so EPS_OnTBar is bit 25; this part had the bit order as not readable statically.] On the game thread `InPawnState(26)` also works |
| XPawn | +0x0840 | ReplicatedPawnStateFlags | Qword | |
| XPawn | +0x0834 | LatentPawnStates | `Array<Byte<EXGameplayState>>` | |
| XPawn | +0x5010 | GroundToTBarTarget | XUsableTBarInfo | rail targeted by a ground-to-rail jump |
| XPawn | +0x4FE0 / +0x4FF0 | GroundToTBarJumpPoint / GroundToTBarJumpDirection2D | XFloatingPosition / XFloatingDirection | ground-to-rail run-up |
| XPawn | +0x6E8 | bIsGroundToTBarSprinting, IsLockedOutOfTBarUse, bTBarToGroundDetachEffectPlaying (+HasResetAttachmentsSinceDeath) | Bool bits | |
| XPawn | +0x6E0 | TBarUsageAllowed (+bImmuneToFallingDamage, DealtDamageOnThisFall, CrushPawnsThatAreLandedOn) | Bool bits | |
| XPawn | +0x6E4 | TBarUsagePendingDisable, bIsInControlOfMovement, bNoTerrestrialJumps | Bool bits | |
| XPawn | +0x5290 | TBarToGroundData | XTBarToGroundData | drop target: LandingPoint, DetachPoint, TransferSeconds, MeleeTarget, bIsBollardToGround |
| XPawn | +0x52EC | TBarToGroundInterpolant | Float | drop progress (inferred) |
| XPawn | +0x528C | TBarToGroundLandingVolume | `Object<XTBarToGroundVolume>` | |
| XPawn | +0x131C | LastTBarLandingLocation | XFloatingPosition | |
| XPawn | +0x504C / +0x5048 | TimeLastAttachedToTBar / TimeLastDismountedTBar | Float | edge timestamps (WorldInfo time, inferred) |
| XPawn | +0x5054 / +0x5058 | PawnStartUsingTBarTimestamp / PawnStopUsingTBarTimestamp | Float | |
| XPawn | +0x5114 / +0x5118 | TBarUseLockoutSeconds / TimeAfterAttachToLockoutDetach | Float | |
| XPawn | +0x5108 / +0x510C / +0x5110 | PercentTBarMomentumConservedOnDismount / InitialVelocityJumpingOffTBar / InitialUpVelocityJumpingOffTBar | Float | launch-off tuning |
| XPawn | +0x4F70 / +0x4F78 | LastTimeCollidedWhileOnTBar / TBarCollisionSplineDistance | Float | |
| XPawn | +0x4F9C / +0x4FBC | TBarBankingParams / TBarHeightAdjustment | struct / Float | |
| XPawn | +0x505C, +0x5068, +0x506C | TBarCameraMode, TBarToGroundCameraMode, TBarMeleeTransferToTBarCameraMode | camera objects | |
| XPawn | +0x28E8 / +0x28EC | FallApexLocationZ / FallApexLocationSection | Float / Int | fall apex |
| XPawn | +0x0E78 / +0x0CC8 / +0x0C38 / +0x0EA8 | PawnOnTBarState / PawnLongFallingState / PawnAirborneNoControlState / PawnHitSkylineMineState | PawnStateConfiguration | FX only |
| XPawn | +0x213C | PawnStatusChangedDelegates | `Array<Delegate>` | listeners for EPawnStatusChange |
| XPawn | +0x5514 | PhysicsChangeDelegates | `Array<Delegate>` | listeners for OnPhysicsChange |
| XPawn | +0x5400 | ActionModel | `Object<XActionModel>` | AI and animation action model |
| XPawn | +0x072C | SkyHook | `Component<XSkeletalMeshComponent>` | the hand skyhook mesh |
| Pawn | +0x270 / +0x264 / +0x27C / +0x288 | JumpZ / AirSpeed / AirControl / MaxFallSpeed | Float | |
| Pawn | +0x22C | bJumpCapable, bCanJump (bits) | Bool | |
| Controller | +0x20C | bNotifyPostLanded | Bool bit | |
| PlayerController | +0x248 | bPressedJump, bDoubleJump (bits) | Bool | |
| PlayerController | +0x41C | LastJumpedTime | Float | |
| XPlayerController | +0x69C | bCanJumpOffTBarManually, TBarMeleeTransferCanBePerformed, TBarToTBarMeleeTransferCanBePerformed, bTBarMeleeTransferTargetIsOnTBar, TBarMeleeTargetBlocksDismount, bReplicatedHasTBarThreatsPromptingForDodge, bIsPlayerHoldingDownTBarToGroundButton, bPlayerShouldSprintOnLand | Bool bits | |
| XPlayerController | +0xCE4 | GroundToTBarTarget | XUsableTBarInfo | currently highlighted rail target |
| XPlayerController | +0x1748 | AirToTBarTarget | XUsableTBarInfo | |
| XPlayerController | +0x96C / +0xA4C | TBarToTBarLookAtTarget / TBarToTBarReverseTarget | XUsableTBarInfo | rail-to-rail targets |
| XPlayerController | +0x988 | InvalidTBarTarget | `Object<XTBarSplineActor>` | |
| XPlayerController | +0xA30 / +0xA34 | TBarMeleeTransferTarget / TBarToTBarMeleeTransferTarget | `Object<Actor>` / `Object<XPawn>` | skyline-strike target |
| XPlayerController | +0x7B0 / +0x860 | TBarLineSpeedLastFrame / TBarLastProcessedYStick | Float | speed and throttle |
| XPlayerController | +0x1744 | TimeTBarUseWindowActivated | Float | |
| XPlayerController | +0x798 / +0x79C | TBarBrakeAcceleration / TBarBoostAcceleration | Float | |
| XAIController | +0x254 | TBarPathObjectAccident | Bool bit | |
| XActionModel | +0xE30 | MovementModel | `Object<XAIMovementModel>` | |
| XActionModel | +0xE20 | bPawnStopUsingTBarTimestampPrimed, StartSkylineDenialNextFrame, AllowSkylineDenial | Bool bits | |
| XActionModel | +0x1520 | SkylineDenialSettings | XTBarDenialParams | |
| XAIMovementModel | +0x58 | bTBarStopMovingPostponed, bPreferSkylineMovement | Bool bits | |
| XAIMovementModel | +0x88 / +0x90 | TargetTBarUser / TargetTBarOverride | `Interface<XUsesTBar>` / `Object<XTBarSplineActor>` | |
| XAIPerceptionModel | +0x774 | KynapseTargetTBar | `Object<XTBarSplineActor>` | via XAIController.InstancedPerception +0x25C |
| XAIElizabethController | +0x30A8 / +0x17CC | CachedPlayerLocationOnBollard / PlayerLocationOnBollardTolerance | XFloatingPosition / Float | Liz following a hooked player |
| XReactiveActor | +0xEF4 / +0xF8C / +0xFD0 / +0x1038 | CurrentPathInfo / CurrentTBarInterface / ReplicatedTBarAttachData / TimeFullyAttachedToTBar | | non-pawn riders (crates) |
| XFloatingSection | +0x290 / +0x328 / +0x330 | CurrentPathInfo / CurrentTBarInterface / TBarBanking | | floating sections can also ride a TBar |
| XWorldInfo | +0x7D4 | WorldXTBarSplineActors | `Array<Object<XTBarSplineActor>>` | all rails and hooks in the world |
| XGameInfo | +0x3E0 | TBarCrateInfos | `Array<XSubstatatiatedTBarInfo {SkylineCrate}>` | |
| XSeqAct_SoftMoveAI / XSeqAct_MoveToActor | +0xB0 / +0xE4 | TBarToConnectTo | `Object<XTBarSplineActor>` | Kismet "Skyline (optional)" |
| XAIPatrolEntry / XAIPatrolPath | +0x38 / +0x200 | PatrolTBar / IsSkylineOnlyPatrol | | |
| BlockingVolume | +0x230 | bBlockPlayerSkylineToGroundTransfers | Bool bit | |

XPlayerControllerSPChallenge adds nothing skyline-related (its only function, OnLoginChange, is online code and was skipped).
How found: `python -I lib.py XPawn/'TBar|Skyline|Rail|Hook|Hang|Jump|Fall|Land|Air|Attach'` (and the same for the other classes); a scan of all classes for props whose name or type matches `TBar|Skyline|Bollard|Hook|Zip` (scratch x_otherprops.txt); `grep 'PersistentLevel\.' ObjectDump.txt | grep -i pawn`.

---

### 5. Functions: script vs native, ProcessEvent visibility
Rules used: iNative > 0 means not callable through ProcessEvent. iNative 0 plus Native means callable. Unless noted, the "seen by a ProcessEvent hook" column is inferred from UE3 conventions: C++ calls Event functions through generated `eventX()` wrappers (ProcessEvent); Kismet `On<Action>` handlers, SetTimer callbacks and delegates are dispatched through ProcessEvent; plain natives called from C++ are not seen. Every function below exists at run time (ObjectDump `Function XCore....`).

**Player verbs (XPlayerController)**

| Function | iNative | Flags | Seen by PE hook |
|---|---|---|---|
| Bool XPerformGroundToTBarTransfer() | 0 | Final Native Public K2Override | only if the input dispatcher calls handlers via ProcessEvent (unknown, test) |
| Bool XActiveAirToTBarWindow() | 0 | same | same |
| Bool XJumpOffTBar() | 0 | same | same (DefaultInput.ini lists it under "Dead verbs") |
| Bool XPerformTBarToGroundTransfer(), XPerformTBarDodge(), XPerformTBarToTBarReverse(), XPerformTBarToTBarLookAtTransfer(), XPerformTBarMeleeTransfer(), XStartTBarZoom(), XStopTBarZoom() | 0 | same | same |
| ServerPerformGroundToTBarTransfer(`Struct<XUsableTBarInfo>` TBarUseInfo) | 0 | Final Net NetReliable Native Event Public NetServer | likely yes (Event RPC) |
| ServerStartAirToTBarTransfer(`Struct<XUsableTBarInfo>` TBarUseInfo) | 0 | same | likely yes |
| ServerPerformTBarToTBarLookAtTransfer(`Struct<XUsableTBarInfo>` TBarUseInfo) | 0 | same | likely yes |
| ServerPerformTBarToTBarReverse(`Object<XTBarSplineActor>` TBarToUse) | 0 | same | likely yes |
| ServerPerformTBarToTBarMeleeTransfer(`Object<XPawn>` TransferTarget) | 0 | same | likely yes |
| ServerPerformTBarToGroundMeleeTransfer(`Object<Actor>` TransferTarget) | 0 | same | likely yes |
| ServerPerformTBarToGroundTransfer(), ServerPerformTBarSameLineDodge(), ServerJumpOffTBar(), ServerStartTBarZoom(), ServerStopTBarZoom() | 0 | same | likely yes |
| ServerSetTBarProcessedYStick(Float ProcessedLeftStickY) | 0 | Final Net Native Event Public NetServer (unreliable) | likely yes, probably every frame on a rail |
| OnPlayerLeftSkyline() | 0 | Final Native Private | if it is a timer or delegate target (unknown) |
| OnTestTBarToTBarMeleeSyncDelayComplete() | 0 | Final Native Public | timer callback (inferred from the name) |
| OnJumpFailed() | 0 | Final Native Public | called from script CheckJumpOrDuck (script-to-native call, not seen) |
| CheckJumpOrDuck() | 0 | Defined Public (script, 243 B; calls `*DoJump`, OnJumpFailed; reads bPressedJump, Physics) | called from script `PlayerController.ProcessMove` (callers: PlayerMove, ReplicateMove, MoveAutonomous), so not seen; `XPlayerController.PlayerMove(Float DeltaTime)` (Defined Event) is the per-tick event a hook does see (inferred) |

The K2Override bit appears on 54 functions, all input-handler style (XPlayerController XReloadWeapon, XUseAnyObject, `XPerform*TBar*` ..., XDLC2PlayerController/XDLCCPlayerController extras). DefaultInput.ini calls these "XInputHandlers": they return Bool, and the first one that returns True stops the chain. The ini also names handlers that are neither UFunctions nor FNames (`XActivateGroundToTBarTransfer`, `XActivateAllTBarHighlightEffectsNoBlock` ...), so the dispatcher is partly C++-only. PC bindings: `SpaceBar = XActivateAllTBarHighlightEffectsNoBlock + XActivateTBarToTBarLookAtTransfer + XActivateTBarToGroundTransfer + XActivateGroundToTBarTransfer + Jump | OnRelease XDeactivateAllTBarHighlightEffectsNoBlock + XPerformTBarToTBarLookAtTransfer + XPerformTBarToGroundTransfer + XPerformGroundToTbarTransfer | XActiveAirToTBarWindow`; `BackSpace = XActiveAirToTBarWindow | XJumpOffTBar + Jump`; `C`/`LeftControl = XPerformTBarToTBarReverse + ToggleCrouch`; `V = XPerformTBarMeleeTransfer + ...`. (DefaultInput.ini lines 57-77, 171-180.)

**Pawn (XPawn, XHumanoid, Pawn, Controller)**

| Function | iNative | Flags | Seen by PE hook |
|---|---|---|---|
| XPawn.Bool InPawnState(`Byte<EXGameplayState>` PawnState) | 0 | Final Native Public | callable: `InPawnState(26)` = on TBar |
| XPawn.ClientSetPawnState(Byte NewPawnState) | 0 | Final Net NetReliable Simulated Native Event Public NetClient | maybe (MP-only RPC) |
| XPawn.Bool IsFalling() | 0 | Final Native Public | callable |
| XPawn.Bool DoJump(Bool bUpdating) | 0 | Native Event Public | not seen when CheckJumpOrDuck calls it (script call); seen only if C++ calls eventDoJump |
| XPawn.Bool CannotJumpNow() | 0 | Defined Public (script, 40 B; reads TBarActor, bIsInControlOfMovement) | callable |
| XPawn.OnDetachFromSkyline(`Object<XSeqAct_DetachFromSkyline>` KismetAction) | 0 | Final Native Public | yes, as a Kismet handler (EMP `TurnOffSkyline`) |
| XPawn.OnGroundToTBarSprintComplete(), OnTBarToGroundHookHideDelayComplete(), OnTBarToGroundMeleeAttackDelayComplete(), OnTBarToGroundMeleeLookAtTargetDelayComplete(), OnTBarToGroundMeleeAICowerDelayComplete(), OnTBarToTBarMeleeSecondsToKeepCameraModeDelayComplete(), OnTBarToGroundMeleeTargetDestroyed() (Private), TurnOffTBarLockout() (Private) | 0 | Final Native | timer callbacks (inferred from the names): seen at the end of a ground-to-rail sprint, after a rail-to-ground landing (hook hide), and when the lockout ends |
| XPawn.ClearAirborneNoControlState(), ClearHitSkylineMineState(), MPSuccessfulSubstantiationHideSkyHook() | 0 | Final Native Public | callable |
| XPawn.NotifyPawnStatusChangedListeners(`Byte<EPawnStatusChange>` StatusChange) | 0 | Final Native Public | callable (do not call: fires listeners) |
| XPawn.OnPawnStatusChanged(`Object<XPawn>` Pawn, `Byte<EPawnStatusChange>` StatusChange) | 0 | Public Delegate | delegate signature: a PE hook sees the bound listener (e.g. `XAISpawningManager.HandleAIStatusChanged`, `XGameInfo.OnTargetPawnStatusChangedForAIMeleeManager`, `XPawn.OnLookAtPawnStatusChanged`) with StatusChange 48/49 when a watched pawn enters or leaves the OnTBar state (inferred) |
| XPawn.OnPhysicsChange(`Object<Actor>` PhysicsChangeActor, `Byte<EPhysics>` OldPhysics, `Byte<EPhysics>` newPhysics) | 0 | Public Delegate | listeners by matching signature: `XUndertowInstanceData.OnTargetPhysicsChanged`, `XWeaponDedicatedMelee.OnExecutedPawnPhysicsChanged` (both Final Native, iNative 0; only bound during those effects, inferred) |
| XPawn.AddPawnStatusChangedDelegate(Delegate Delegate), XPawn.RemovePawnStatusChangedDelegate(Delegate Delegate) | 0 | Final Native Public | callable (registration of PawnStatusChangedDelegates listeners). Other listeners with the OnPawnStatusChanged signature: `XAIPerceptionModel.OnOtherPawnStatusChanged`, `XAIIdleOpportunityManager.OnPlayerPawnStatusChanged`, `XGameInfo.OnAttackerPawnStatusChangedForAIMeleeManager`, `XReactiveActor.OnProximityPawnStatusChanged`, `XWeaponDedicatedMelee.OnPawnStatusChanged` (all unnumbered natives; whether bound in CitC: unverified) |
| XPawn.AttemptLandingMuffling(), ResetLandingMuffling() | 0 | Native Public | callable |
| XHumanoid.Landed(`Struct<Vector>` HitNormal, `Object<Actor>` FloorActor) | 0 | Defined Event Public (script, 25 B; calls Pawn.Landed, XLanded) | yes (engine event, on every landing) |
| XHumanoid.XLanded() | 0 | Final Native Public | script-to-native (not seen) |
| Pawn.Falling() | 0 | Event Public (empty) | yes (on walking -> falling) |
| Pawn.Bool DoJump(Bool bUpdating), Pawn.JumpOffPawn(), Pawn.PlayLanded(Float ImpactVel) | 0 | script | overridden or rarely used |
| Controller.Bool NotifyLanded(`Struct<Vector>` HitNormal, `Object<Actor>` FloorActor) / PlayerController.NotifyLanded (Defined Event) | 0 | Event | yes |
| Controller.NotifyPostLanded(), Controller.MayFall(Bool bFloor, `Struct<Vector>` FloorNormal) | 0 | Event Public | yes (if bNotifyPostLanded / walking off ledges) |
| Actor.SetPhysics(`Byte<EPhysics>` newPhysics, optional `Object<Actor>` NewBase) | **3970** | Final Native | NOT callable through ProcessEvent |
| Actor.SetTimer(...) | **280** | Final Native | not callable; `ClearTimer`, `IsTimerActive` are iNative 0 |
| SplineComponent.GetLocationAtDistanceAlongSpline(Float Distance) -> Vector | 0 | Final Native Public | callable (puppet placement along a node) |

There is no script-callable "attach pawn to rail" function. Attaching is native: Kismet `XSeqAct_AttachPawnToTBar` (`TBarToConnectTo` +0x84, `AttachNearMarker` +0x88, `TBarTransferType` +0x8C `Byte<EXTBarTransferType>`; variable links from its class default: 'Pawn(s)' -> Targets, 'Skyline' -> TBarToConnectTo, 'Nearest Actor (Optional)' -> AttachNearMarker) and `XSeqAct_ConnectActorToTBar` (`TBarToConnectTo` +0x84; links 'Actor(s)', 'TBar To Connect To') have no script handler function, so they run inside native `Activated()` (inferred). Neither is placed in CitC.
How found: `pkg.py func <Class.Function> --refs`, `pkg.py callers 'TBar|Skyline|Bollard|PHYS_XTBar'` (20 hits; the only script bodies are the Kismet handlers, Server RPC param stubs, XPawn.CannotJumpNow, XReactiveActor.OnScaleReactiveActorTBarSpeed and crate/mine functions; nothing references PHYS_XTBar), scratch q2.py signature scans, `grep -n TBar XGame/Config/DefaultInput.ini`, `grep ' Function XCore.X' ObjectDump.txt`, NameDump (no FName for the `XActivate*` handlers).

---

### 6. AI riding rails and hooks
- **Behaviour-tree conditions and behaviours** (config objects, no functions; in ClassDump). Chains: XAIBehaviorOnTBar / XAIBehaviorIsPrimaryTargetOnSkyline / XAIBehaviorIsTargetOnHookPoint > XAIBehaviorConditionBase > XAIBehaviorBase > Object; XAIBehaviorConditionTargetPawnIsOnTBar > XAIBehaviorConditionHasTargetPawn > XAIBehaviorConditionHasTarget > XAIBehaviorConditionBase > XAIBehaviorBase > Object; XAIBehaviorChaseOnSkyline / XAIBehaviorDenyTBar > XAIBehaviorBase > Object. `XAIBehaviorOnTBar` (self is on a TBar, inferred from the name; in MachineGunner, ShotGunner and ThreeShotCarbine trees, incl. `DLCA_Arc_Shotgun.DLCA_ShotGunner_BehaviorTree_Base`), `XAIBehaviorConditionTargetPawnIsOnTBar` (`TimeOnTBar` +0x90 XFloatRange; almost every enemy tree), `XAIBehaviorIsPrimaryTargetOnSkyline` (no instance in any DLCA package), `XAIBehaviorIsTargetOnHookPoint` (`TargetType` +0x84; in Handyman, MachineGunner, Melee, MoCMan, Patriot, ShotGunner trees incl. `DLCA_Arc_Handyman.DLCA_Handyman_BehaviorTree_Default`, `DLCA_Arc_Melee.DLCA_Melee_BehaviorTree_Base`, `DLCA_Arc_Shotgun.DLCA_ShotGunner_BehaviorTree_Base`), `XAIBehaviorChaseOnSkyline` (`TargetType` +0x68, `MaxNumberOfPredictions` +0x6C, `DistanceThresholdForNeverRubberband` +0x70, `DistanceThresholdForAlwaysRubberband` +0x74, `MaxAccelRubberbandFactor` +0x78, `MinDeccelRubberbandFactor` +0x7C, `MinGapDistanceBetween` +0x80; Elizabeth follow trees, DKBeta, HandCannon, Melee, ShotGunner, etc.), `XAIBehaviorDenyTBar` (Handyman: `Arc_XAIHandyman_Tech.Handyman_BehaviorTree_Default` and `DLCA_Arc_Handyman.DLCA_Handyman_BehaviorTree_Default`; state enum EXDenyTBarState). Elizabeth: `XAIBehaviorElizabethMoveBesidePlayer.ChasePlayerOnSkylineBehavior` +0x134.
- **Action-graph nodes** (native, in `Gen_ActionGraph.Gen_Human_FullBody`): `XAction_TBar_Mount_0`, `XAction_TBar_Idle_0`, `XAction_TBar_ReactToMelee_0`, `XAction_SkylineDenialJump_0`, plus `Gen_ActionGraph.Gen_Human_TBar.XAction_TBar_Substantiate_0`. Their per-instance POD structs hold the runtime state; offsets are computed at run time (`*_PODOffset` fields), so they are not usable statically.
- **Action-graph node classes:** XAction_TBar_Mount / XAction_TBar_Idle / XAction_TBar_ReactToMelee / XAction_SkylineDenialJump / XAction_TBar_Substantiate > XAction > XActionGraphNode > Object (no functions; all five instances are loaded in the hub, ObjectDump). Their POD structs (`XCore.XAction_TBar_Mount.XAction_TBar_Mount_POD`, `..._Objects`, `XAction_TBar_Idle_POD`, `XAction_SkylineDenialJump_POD`, `XAction_TBar_Substantiate_POD`) exist as ScriptStructs at run time.
- **Navigation markers:** rails carry `XAIContextMarkerTBarJumpPoint` (archetype `Arc_XZiplines.TBarJumpPoint` in BW 67 / TWN 80 / ZEP 44; `Arc_XZiplines.TBarJumpPoint_BigJumps` for all 49 in EMP); hooks carry one `XAIContextMarkerBollardAttachPoint` each (archetypes `Arc_XZiplines.Hangpoint.Hangpoint_Barge_PFB.Hangpoint_Barge_PFB_2Arc0/_2Arc1` 15+15, `Arc_XZiplines.Hangpoint.Hangpoint_Prefab.Hangpoint_Prefab_3Arc0` 12, `Arc_TearPrefabs.HangPoint_Small.HangPoint_Small_16Arc0` 7, `Arc_TearPrefabs.HangPoint_Balcony_FirstAid_Full.HangPoint_Balcony_FirstAid_Full_16Arc0` 1).
- **Kismet-driven AI rides:** `XSeqAct_SoftMoveAI` with the variable link `'Skyline (optional)'` (= `TBarToConnectTo`) sends wave AIs along a rail, e.g. DLCA_BW_SL Wave1ShotgunnerA/B/C -> `XTBarSplineActor_1`, and DLCA_EMP_SL Wave2Shotgun A-D and Wave9Gunner1-4 -> `XTBarSplineActor_0/_1`. `XSeqAct_SoftMoveAI` inputs (from `XCore.Default__XSeqAct_SoftMoveAI`): 0 `Set`, 1 `Clear` (the `Clear*SoftMoves` remote events use input 1). `XSeqAct_ToggleAICanUseTBar` (BW_SL, targets both BW rails; inputs from `XCore.Default__XSeqAct_ToggleAICanUseTBar`: 0 `EnableCanUse`, 1 `DisableCanUse`, 2 `Toggle`): `Brg3Arrived` -> 0 EnableCanUse, `StartWave08` -> 1 DisableCanUse; handler `XTBarSplineActor.OnToggleAICanUseTBar`. `XSeqAct_AIEnableDisableTBarUsage` (`bAllowedToUseTBars` +0x84, class default True; no script handler, native): BW_Game `_0` sets False and `_1` (default True) for the same `XSeqVar_AIs_15`; EMP_Game `_0/_1/_2` set False for `Wave15Siren`, `Wave9Siren`, `Wave2GunnerA`+`Wave2GunnerB`.
- **Fields that show an AI pawn is on a rail:** `Physics == 16`, `XPawn.TBarActor != None`, `XPawn.AITBarPathObjectUseStatus == 2` (TBUS_RidingOnTBar; 1/3/4 = jumping to, between or off), `XTBarSplineActor.ActorsRidingThisTBar` contains the pawn, and `XPawn.CurrentPathInfo` as for the player (TransferType 7 = ETT_AITBarAttach).
How found: `grep exports_index.tsv` for `XAIBehavior.*(TBar|Skyline|HookPoint)` and `XAction_(TBar|Skyline)` in DLC\DLCA, grouped by outer path; `pkg.py kismet DLCA_BW_SL.xxx`, `DLCA_EMP_SL.xxx`, `DLCA_BW_Game.xxx`, `DLCA_EMP_Game.xxx`.

---

### 7. CitC placements (all `.TheWorld.PersistentLevel.` actors)
**Rails** (archetype `Arc_XZiplines.BasicSkyline.ZiplineSplineActorBasic`; parent archetype `Arc_XZiplines.BasicSkyline.XTBarSplineParent_Basic`)

| Arena | Package | Actor | Id | Length | Min/Max speed | Parent (Inbound / Outbound) | Nodes | AI jump points |
|---|---|---|---|---|---|---|---|---|
| BW (Boardwalk) | DLCA_BW_SL | XTBarSplineActor_0 / _1 | 3 / 4 | 38,707 / 37,295 | 937-2107 / 929-2153 | XTBarSplineParent_0: In _0, Out _1 | 10 | 67 |
| EMP (Emporia) | DLCA_EMP_SL | XTBarSplineActor_0 / _1 | 3 / 4 | 29,655 / 30,982 | 845-2583 / 803-2278 | XTBarSplineParent_0: In _0, Out _1 | 12 | 49 |
| TWN (Town) | DLCA_TWN_Geo_Skyline | XTBarSplineActor_2 / _3 | 3 / 4 | 80,075 / 76,695 | 1000-1000 both | XTBarSplineParent_1: In _2, Out _3 | 44 | 80 |
| ZEP (Zeppelin) | DLCA_ZEP_Skyline | XTBarSplineActor_4 / _5 | 5 / 6 | 32,284 / 33,976 | 947-1876 / 1061-1569 | XTBarSplineParent_2: In _4, Out _5 | 22 | 44 |

**Hooks** (all archetypes chain to `Arc_XZiplines.XTBarSplineActor_Hangpoint`, bIsBollard True; prefab archetypes `Arc_XZiplines.Hangpoint.Hangpoint_Prefab.Hangpoint_Prefab_Arc5` (length 41.7), `Arc_XZiplines.Hangpoint.Hangpoint_Barge_PFB.Hangpoint_Barge_PFB_Arc0/_Arc4` (152.2, two per barge), `Arc_TearPrefabs.HangPoint_Small.HangPoint_Small_Arc4` (8.24), `Arc_TearPrefabs.HangPoint_Balcony_FirstAid_Full.HangPoint_Balcony_Arc3` (9.71, a tear))

| Arena | Count | Package: actor (Id) |
|---|---|---|
| BW | 16 | Barge_2: _0 (9), _1 (10); Barge_4: _0 (11), _1 (12); Barge_5: _2 (13), _3 (14); Barge_B: _4 (7), _5 (8); Barge_C: _2 (5), _3 (6); Game: _0 (0, Small), _6 (1, Prefab), _7 (2, Small); Geo2: _0 (15), _1 (16); Zep: _7 (17) |
| EMP | 20 | Brg5: _4 (5), _5 (6); Brg6: _4 (10), _5 (11); Brg7: _2 (12), _3 (13); Brg11: _1 (14), _2 (15); Brg12: _3 (16), _4 (17); Brg13: _2 (18), _3 (19); Brg14: _0 (20), _1 (21); Game: _1 (0), _2 (1), _3 (2) (Small); GameB: _0 (8), _1 (9) (Small); Zep: _7 (7) |
| TWN | 9 | BHook_A/B/C: _0 (0/1/2); Barge_D: _7 (5), _8 (6); Barge_E: _5 (7), _6 (8); Barge_G: _3 (9), _4 (10) |
| ZEP | 5 | Game: _4 (3), _5 (2); Geo: _0 (1), _1 (0); DCLA_ZEP_Tear_Ship (sic, "DCLA"): _1 (4, Balcony tear) |

Note: `DLCA_EMP_Brg6...XTBarSplineActor_5` (Id 11) carries no tagged `TotalLengthOfAssociatedSpline`; it inherits 152.2269 from its archetype `Hangpoint_Barge_PFB_Arc4` (read the value at run time, not from the package).
`XTBarToGroundVolume` (valid drop zones): BW 20, EMP 21, TWN 10, ZEP 1. No XSkylineCrate, XSkylineMine, XGroundToTBarVolume, XTBarLocationMarker or XSeqEvent_TBarUsed is placed in CitC. Barge hooks are placed in the barge sub-levels (`XPrivateLocalLocation` only, no tagged XFloatingSectionIndex or Base). Whether they ride a moving floating section at run time cannot be read statically.

**Example rail actor** (`pkg.py actors DLCA_ZEP_Skyline.xxx XTBarSplineActor`): `DLCA_ZEP_Skyline.TheWorld.PersistentLevel.XTBarSplineActor_4 [XTBarSplineActor] archetype Arc_XZiplines.BasicSkyline.ZiplineSplineActorBasic`; at (X=-9440, Y=-3098, Z=11648); `Spline = Head = Tail = ...XTBarSplineChildNode_15`; `SteepnessRTPC/VelocityRTPC/BankingRTPC/AttachDurationRTPC = ...XTBarSplineActor_4.XAKAudioRTPCID_96..99`; `MinSpeed 946.6453`, `MaxSpeed 1875.8433`, `Id 5`, `TotalLengthOfAssociatedSpline 32284.3906`, `TBarSplineParent = ...XTBarSplineParent_2`, `CachedSplineConnections [11] {Node, Bounds}`, `Tag = XTBarSplineActor`. A rail node (`XTBarSplineChildNode_15`) has `ControlsSpeed True`, `SpeedCurvePoint.OutVal 1409.6973`, `Connections[0].ConnectTo = XTBarSplineChildNode_49`, `LinksFrom = [XTBarSplineChildNode_23]`. Hook example `DLCA_ZEP_Game...XTBarSplineActor_4`: archetype Hangpoint_Prefab_Arc5, `Head = XTBarSplineLoftNode_8`, `Tail = XTBarSplineLoftNode_9`, `Id 3`, length 41.7081.
**Identify by name:** class `XTBarSplineActor`, plus a full path from the table, or `Id` within an arena. Rail or hook: read `TBarConfigData.bIsBollard` (resolved through the archetype at run time), or `TotalLengthOfAssociatedSpline < 1000`.
How found: scratch ids.py (pkg.Package over each package listed in placed_rails.tsv); `pkg.py actors <pkg> 'XTBarSplineActor|XTBarSplineParent$'`; `awk` over exports_index.tsv for classes XTBarSplineActor, XTBarToGroundVolume and `XAIContextMarker*` with `PersistentLevel` in DLC\DLCA.

---

### 8. Kismet and pattern markers
Input numbers (verified from the class defaults' `InputLinks[].XLinkName`: `pkg.py props XGame/CookedPCConsole_FR/Engine.xxx 'Default__SeqAct_Toggle$' --depth 5`): SeqAct_Toggle 0 'Turn On' / 1 'Turn Off' / 2 Toggle; SeqAct_ToggleHidden 0 Hide / 1 UnHide / 2 Toggle; SeqAct_LevelVisibility 0 'Make Visible' / 1 Hide.

| Arena | Sender (wave script) | Receiver | Effect |
|---|---|---|---|
| BW | DLCA_BW_Game: `XSeqAct_ActivateRemoteEvent` `SkylineOff` x5, `SkylineOn` x4 (between waves) | DLCA_BW_SL: `SkylineOn` -> `SeqAct_Toggle_8` input 0 (on) + `SeqAct_ToggleHidden_0` input 1 (unhide 10 child nodes); `SkylineOff` -> Toggle input 1 (off) + ToggleHidden input 0 (hide); `StartWave01` -> Toggle on; `Intro_Video_START` -> Toggle off | rails `XTBarSplineActor_0/_1` on/off (`OnToggle` -> `IsEnabled`) |
| BW | DLCA_BW_Game `SeqAct_Toggle_0/_2/_232/_345/_1524` | hook `XTBarSplineActor_6`; `SeqAct_Toggle_1` -> 7 `XTBarToGroundVolume`s | hook on/off |
| EMP | DLCA_EMP_Game: `TurnOffSkyline` x4, `TurnOnSkyline` x3 | DLCA_EMP_SL: `TurnOffSkyline` -> `XSeqAct_DetachFromSkyline_0` (Pawn(s) = `XSeqVar_SinglePlayerController`) -> `SeqAct_Toggle_4` input 1 (off) + ToggleHidden; `TurnOnSkyline` -> unhide + Toggle input 0 | player forced off the rail, rails off |
| ZEP | DLCA_ZEP_P: `XSeqEvent_RemoteEvent_62` `UpdateSkylinesEnabled` -> `SeqCond_CompareInt_1` (named var `CurrentWave` vs 12: `==` -> `SeqAct_LevelVisibility_4` input 1 Hide; `>`/`<` -> `SeqCond_CompareInt_0` (`CurrentWave` vs 8: `==` -> Hide; `>`/`<` -> input 0 Make Visible)). `SeqAct_LevelVisibility_4.LevelName = DLCA_ZEP_Skyline`. Sender of `UpdateSkylinesEnabled` not found statically (not in ZEP_P, ZEP_Game, DCLA_ZEP_Wave1-15, DLCA_Master_P Kismet) | (no Kismet in DLCA_ZEP_Skyline) | the whole ZEP rail level is hidden in waves 8 and 12 and made visible otherwise (whether a hidden level's rails are unusable: inferred) |
| TWN | none found in DLCA_TWN_P / DLCA_TWN_Game / DLCA_TWN_Geo_Skyline (no toggle, no LevelVisibility of DLCA_TWN_Geo_Skyline) | | rails always on (inferred) |

Pattern events are fired natively and have no functions. `Arc_XPattern_Elizabeth.PatternContainer_Elizabeth.XPattern_AutomaticallyRun_2` (Liz barks) holds `XPatternEvent_PlayerPerformingGroundToTBarTransfer`, `_PlayerPerformingTBarToGroundTransfer` and `_PlayerPerformingTBarToGroundMeleeTransfer`; `DLCA_Arc_XPatterns.CashAwards.XPattern_AutomaticallyRun_44` (cash award for skyline strikes) holds `_PlayerPerformingTBarToGroundMeleeTransfer` and `_PlayerPerformingTBarToTBarMeleeTransfer`. Both are cooked into DLCA_BW_P, DLCA_EMP_P, DLCA_TWN_P, DLCA_ZEP_P and DLCA_HUB_P; DLCA_Reset_Level_P has only the Elizabeth one. The base game also has `XPatternEvent_PlayerJumpOffTBar`, `_PlayerStartTBarBoost/Brake`, `XPatternContext_IsOnTBar` (`bIncludeBollards`/`bIncludeTBars` +0x60) and others. None marks a jump or landing in a way a ProcessEvent hook can see.
How found: `pkg.py kismet <pkg>` for DLCA_BW_SL, DLCA_EMP_SL, DLCA_ZEP_Skyline, DLCA_TWN_Geo_Skyline, DLCA_{BW,EMP,TWN,ZEP}_{P,Game} (scratch `k_*.txt`), grep `EventName=.*Skyline|ObjValue=.*XTBarSplineActor`; exports_index for `XPattern(Event|Context).*(TBar|Skyline)`.

---

### Notes for 0.11.0 (inferred, not verified in a run)
- Minimal sync tuple per player: rail full path (or arena + `Id`), `Physics` (16/17/2), `CurrentPathInfo.TotalSplineDistance`, `.Speed`, `.TransferType`, and `TBarToGroundData.LandingPoint` during state 17. This mirrors the game's own MP replication (`ReplicatedTBarAttachData` + `ReplicatedTotalTBarSplineDistance`).
- Edge detection without hooks: poll `TBarActor` and `Physics` on the game thread, or watch `TimeLastAttachedToTBar` and `TimeLastDismountedTBar` change.
- To confirm in a run: whether `XPlayerController.ServerPerformGroundToTBarTransfer` and the other `Server*TBar*` RPCs, `XPawn.OnGroundToTBarSprintComplete` and `HandleAIStatusChanged(…, 48)` show up in a ProcessEvent log while riding; and the PawnStateFlags bit used for EPS_OnTBar (bit 25 by the native decode in 1c §3; confirm once).

### Verifier notes (adversarial pass, 2026-12-14)
- Re-checked with the tools: all 190 ClassDump offsets quoted in this section (scratch `verify_p1b_skyline/chk.py`, 0 mismatches); every function signature, iNative and flag set in sections 1 and 5 (`pkg.py func/class`); every enum number in section 2; the 58 placed XTBarSplineActor exports (paths, archetypes, `Id`, length, Min/MaxSpeed; scratch `ids2.py`); parent `InboundTBar`/`OutboundTBar`; node, jump-point, attach-point and drop-volume counts (exports_index); class defaults and archetype `TBarConfigData`; struct members and sizes (CurrentPathInfo 152 B, ReplicatedTBarAttachData 20 B, TBarToGroundData 92 B, GroundToTBarTarget 28 B, TBarConfigData 36 B in ClassDump); the BW_SL / EMP_SL / BW_Game / EMP_Game / ZEP_P Kismet; K2Override count (54); DefaultInput.ini lines; NameDump (no FName `XActivateGroundToTBarTransfer`); runtime existence of the listed functions in ObjectDump.
- Fixed: EMP jump points use archetype `Arc_XZiplines.TBarJumpPoint_BigJumps` (not `TBarJumpPoint`); attachment managers are `XTBarAttachmentManager > Object`, not actors; pattern-event placement made exact (which events sit in which pattern; DLCA_Reset_Level_P lacks CashAwards); the "Landed" event a PE hook gets for XHuman is `XHumanoid.Landed`.
- Resolved (was inferred/open): SeqAct_Toggle / SeqAct_ToggleHidden / SeqAct_LevelVisibility / XSeqAct_ToggleAICanUseTBar / XSeqAct_SoftMoveAI input order, read from the class defaults' `XLinkName`s; the ZEP `UpdateSkylinesEnabled` logic (level visibility of DLCA_ZEP_Skyline by wave).
- Added: other TBar-named classes and enums, behaviour/action class chains, behaviour-tree usage of XAIBehaviorIsTargetOnHookPoint, attach-point archetypes, XSeqAct_AIEnableDisableTBarUsage targets, extra PawnStatusChanged listeners, the EMP_Brg6 untagged length.
- Still open (not readable statically): PawnStateFlags bit layout [editor: answered by 1c §3, bit = state value - 1]; ProcessEvent visibility of the K2Override handlers, Server RPCs, timer callbacks and delegate listeners; struct member offsets (computed from sizes, consistent with ClassDump gaps); whether barge hooks ride a floating section at run time; who fires ZEP `UpdateSkylinesEnabled`.

---

## 1c Friend or foe: factions, allies, possessed enemies

### Key answers

- **Rule (pawns, all `XPawn` subclasses):** `E = (XPawn.CurrentMesmerizedLevel > 0.0 || PawnStateFlags bit 55 (EPS_Suiciding) set) ? XPawn.MesmerizedFactionID : XPawn.FactionID`. With `P` = the local player pawn's `FactionID` (0 = `Players`) and `T` = `XWorldInfo.GameConfig.CurrentFactionTable.Factions`: **ally** if `E == P` or `E` is in `T[P].FriendlyFactionIDs`; **enemy** if `T[E].OtherFactionAggroTable` has an entry with `OtherFactionID == P` and `Aggro > 0`; otherwise neutral. The `E` part is the game's own getter (`IXFactionMember` vtable slot +0x18 of XPawn, disassembled, see "Native code"); the ally/enemy test on `T` is this section's rule derived from the table data (the game's own hostility test was not disassembled).
- With the only table CitC uses (`Arc_XAIFactionTables.SPFactionTable_Default`, identical in Master/HUB/BW/EMP): **ally IDs = 0 Players, 1 Mesmerized, 2 Elizabeth, 5 'Founders - PlayerAllied', 9 'Vox Populi - PlayerAllied', 15 PlayerAllies; enemy IDs = 3 Founders, 6 'Founders - Assasins', 7 'Vox Populi', 10 'Vox Populi - Assassins', 13 'Neutral Assassins'**; neutral = 4, 8, 11, 12, 14. `FactionID` is the index into `Factions` (255 = `FACTION_INVALID`).
- **Possession does not change `FactionID` / `Faction`.** It sets `CurrentMesmerizedLevel` (>0), `MesmerizedFaction` + `MesmerizedFactionID` (= `Mesmerized`, 1, from `XDamageType.MesmerizedFaction`), `MesmerizePermanent`, and (non-permanent possession only, confirmed in native code) the timers `MesmerizeStateStartTime` / `MesmerizeDuration` / `TimePawnWillUnMesmerize`. So a reader must look at the mesmerize fields, not only at `FactionID`.
- **Turrets are not pawns:** class `XTurret` (XTurret > XReactiveSkeletalMeshActor > XReactiveActor > Actor), no controller, health in `XReactiveActor.CurrentHealth` / `MaxHealth` (not XHealth/XShield). Their current faction is the single byte `XTurret.FactionID` (+0x177D) (name: `XTurret.TurretStateInfo.Faction`); rule for a turret: same table test with `E = XTurret.FactionID`.
- **Tear allies:** "MOSQUITO" = `XTurret` archetype `Arc_TearPrefabs.Turret_GunBalloon.Turret_GunBalloon_Arc1` (Faction `Mesmerized`); "GUN AUTOMATON" / "ROCKET AUTOMATON" = `XTurret` (`PlayerAllies` / archetype `Founders` + `HackingData.bSpawnAsHacked True`, so hacked -> `Mesmerized` (inferred)); the Motorized Patriot ally = an `XHuman` pawn `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear` spawned by an `XSubstantiatableAISpawner` (`SpawnInfo.Faction = Mesmerized`, `SpawnedAIsShouldBeMesmerized = True`).
- **Every CitC enemy (soldier, Fireman, Crow, Handyman, Patriot, Siren, Flakman...) is class `XHuman` with an `XAIController`**; they differ only by archetype and `XPawn.CharacterType`. All have `XPawn.XHealth` / `XShield`. Wave enemies get their faction from the spawner (`'Founders - Assasins'` on the Zeal, `'Vox Populi'` / `Founders` elsewhere), not from the pawn archetype (`Founders`). The spawner field values were read directly. That the spawner writes them into `XPawn.Faction` is inferred: the write path was not disassembled; the native setter is `IXFactionMember` slot +0x10, see section 3.
- No script function sets or reads factions (all native, no UFunction); the mod must read fields. `XPawn.InPawnState(EXGameplayState)` (unnumbered native, callable) is the only script-visible test: `EPS_MesmerizedAny` = 22. Whether its native special-cases 22 or only tests bit 21 was not checked (unverified). Script calls it only from `XPlayerController.ToggleCrouch`.
- `XProtectionObjectiveActor`: not placed anywhere in DLCA; one in the base game. It is an `XReactiveSkeletalMeshActor` with its own `Faction` / `FactionID` / `bTargetableForAI`; AI will only attack it if its faction is hostile to theirs (inferred from the shared `IXFactionMember` interface; not verified). So a stand-in for the other player would need `Faction = Players`.

---

### 1. Faction table (where factions are defined)

Chain at run time: `Actor.WorldInfo` (+0x00A4) -> `XWorldInfo.GameConfig` (+0x0574, `XGameplayConfigurationData`, transient instance; in the hub dump: `DLCA_Master_P.TheWorld.PersistentLevel.XWorldInfo_0.XGameplayConfigurationData_1`) -> `CurrentFactionTable` (+0x0070, `XFactionTable`) -> `Factions` (+0x0028).
Config archetypes: `DLCA_Arc_General.DLCA_GameConfig` <- `Arc_XGameConfig.SPGameConfig` <- `Arc_XGameConfig.XGameConfigBase` (`CurrentFactionTable = Arc_XAIFactionTables.SPFactionTable_Default`). Only one `XFactionTable` object exists in the whole game: `Arc_XAIFactionTables.SPFactionTable_Default` (29 package copies).

| Class (chain) | Field | Type | ClassDump | Meaning |
|---|---|---|---|---|
| XWorldInfo > WorldInfo > Info > Actor > Object | GameConfigArchetype | `Object<XGameplayConfigurationData>` | +0x0570 | archetype |
| XWorldInfo | GameConfig | `Object<XGameplayConfigurationData>` (Transient) | +0x0574 | live config (the one native code reads) |
| XWorldInfo | RegisteredFactionMembers | `Struct<Array_Mirror>` (native) | +0x087C | native array of every registered faction member (pawns, turrets, ...) |
| XWorldInfo | FactionMemberVisibilityHandles | `Array<Int>` | +0x0888 | |
| XGameplayConfigurationData > Object | CurrentFactionTable | `Object<XFactionTable>` | +0x0070 | |
| XGameplayConfigurationData | FactionDamageModifiers | `Array<Struct<XFactionDamageModifier>>` {DamageScalar Float, DamageeFactionName Name, DamagerFactionName Name} | +0x0074 | |
| XFactionTable > Object | Factions | `Array<Struct<XFactionInfo>>` | +0x0028 | index = FactionID |
| XFactionTable | const FACTION_INVALID | '255' | | |

Struct `XFactionTable.XFactionInfo` (element size 0x24, from the native lookup loop): `FactionName` Name (+0x00), `FriendlyFactionIDs` `Array<Byte>` (+0x08, inferred from sizes), `OtherFactionAggroTable` `Array<Struct<XOtherFactionAggroInformation>>` (+0x14, confirmed in native code), `LoneWolf` Bool, `ShowGreenCrosshairWhenAggroNegative` Bool (+0x20, inferred).
Struct `XFactionTable.XOtherFactionAggroInformation`: `OtherFactionID` Byte, `Aggro` Float.

`Arc_XAIFactionTables.SPFactionTable_Default` (16 entries; read from DLCA_Master_P, identical in DLCA_HUB_P, DLCA_BW_P, DLCA_EMP_P):

| ID | FactionName | FriendlyFactionIDs | OtherFactionAggroTable (OtherFactionID:Aggro) | LoneWolf |
|---|---|---|---|---|
| 0 | Players | 2, 1, 5, 9, 15 | 3:25, 6:25, 4:0, 7:25, 10:25, 8:0, 12:0, 13:25, 14:0 | False |
| 1 | Mesmerized | 2, 0 | 3:25, 6:25, 4:0, 7:25, 10:25, 8:0, 11:0, 12:0, 13:25 | False |
| 2 | Elizabeth | 0, 1 | 3:25, 6:25, 7:25, 10:25, 13:25 | False |
| 3 | Founders | 4, 5, 6 | 0:25, 2:0, 7:20, 9:20, 8:10, 11:10, 10:10, 12:-10, 1:25 | False |
| 4 | 'Founders - Neutral' | 3, 5, 6 | 0:0, 1:0, 2:0, 7:5, 9:5, 8:4, 11:4, 10:4, 12:0 | False |
| 5 | 'Founders - PlayerAllied' | 3, 4, 6 | 0:-50, 2:0, 7:5, 9:5, 8:4, 11:4, 10:4, 12:0, 1:-10 | False |
| 6 | 'Founders - Assasins' (spelling as in the data) | 3, 4, 5 | 0:25 | False |
| 7 | 'Vox Populi' | 8, 9, 10 | 0:25, 2:0, 3:20, 5:20, 4:10, 6:10, 12:-10, 1:25 | False |
| 8 | 'Vox Populi - Neutral' | 7, 9, 10 | 0:0, 2:0, 3:5, 5:5, 4:4, 6:4, 12:-10, 1:0 | False |
| 9 | 'Vox Populi - PlayerAllied' | 7, 8, 10, 11 | 0:-50, 2:0, 3:20, 4:10, 5:25, 6:25, 12:0, 1:-10 | False |
| 10 | 'Vox Populi - Assassins' | 7, 8, 9 | 0:25 | False |
| 11 | 'Vox Populi - LoneWolf' | 7, 8, 10, 9 | 0:-75, 2:0, 3:5, 4:4, 5:5, 6:5, 12:0, 1:-10 | True (ShowGreenCrosshairWhenAggroNegative True) |
| 12 | 'True Neutral' | (none) | all listed are 0 | False |
| 13 | 'Neutral Assassins' | (none) | 0:25 | False |
| 14 | Catatonic | 13 IDs (0..13) | (none) | False |
| 15 | PlayerAllies | 1, 2 | 0:-50, 3:25, 6:25, 7:25, 10:25, 13:25 | False |

Notes: 'Founders - Assasins' (6) only has aggro against Players (0), so it ignores Mesmerized (1) and PlayerAllies (15) pawns/turrets unless attacked (inferred from the table). `Players.FriendlyFactionIDs` does not hold 0 itself: test `E == P` first.

How found: `pkg.py search 'Faction|Allegiance'`; `pkg.py class XFactionTable`; `grep XFactionTable exports_index.tsv`; `pkg.py props DLCA_Master_P.xxx 'Arc_XAIFactionTables\.SPFactionTable_Default$' --depth 8` (same for HUB/BW/EMP, outputs compared by hash); `pkg.py props DLCA_Master_P.xxx 'DLCA_GameConfig$|SPGameConfig$|XGameConfigBase$'`; `grep 'XFactionTable \|XGameplayConfigurationData ' ObjectDump.txt`.

### 2. Faction fields per class (how a faction is stored at run time)

Interface `XCore.XFactionMember` (XFactionMember > Interface > Object; no script functions) is implemented natively by XPawn, XTurret, XProtectionObjectiveActor, XSecurityCamera (each has a `VfTable_IXFactionMember` field). Enum `XFactionMember.EXCharacterType`: 0 XCT_Invalid, 1 XCT_Player, 2 XCT_Elizabeth, 3 XCT_Songbird, 4 XCT_Handyman, 5 XCT_Patriot, 6 XCT_Siren, 7 XCT_Silence, 8 XCT_StEBeta, 9 XCT_DKBeta, 10 XCT_MoCBeta, 11 XCT_CombatAI, 12 XCT_CivilianAI, 13 XCT_Turret, 14 XCT_CallBox, 15 XCT_UnspawnablePawn, 16 XCT_ProtectionObjective, 17 XCT_SecurityCamera, 18 XCT_Bouncer.

**XPawn** (XPawn > Pawn > Actor > Object; XHumanoid, XHuman, XDLC2Pawn, XDLCCPawn add no faction fields. XDLC2Pawn / XDLCCPawn add mesmerize-related fields: `CorpseShouldPlayRaiseAnimationWhenMesmerized`, `MesmerizedCorpseInfo`, `PossessionUpgradeProcChanceAttrib`, `bShouldGetPerfectKnowledgeWhenMesmerizeWearsOff`, `bNeverShowEnemyHealthBar`. These are not relevant here: every DLCA pawn export is plain `XHuman`, 173 exports):

| Field | Type (flags) | ClassDump | Meaning |
|---|---|---|---|
| VfTable_IXFactionMember | `Struct<Pointer>` | +0x03D8 | interface vtable |
| Faction | Name (Edit) | +0x5418 | base faction name. Class default None; archetypes: `Arc_XBasePawns.XBaseHuman` 'True Neutral', `Arc_XAIBase.XAI_HumanBase_Pawn` Founders, `Arc_XPlayer.XPlayerPawn` Players, `Arc_XAIElizabeth.XAI_ElizabethBase_Pawn` Elizabeth. Spawners override it. |
| FactionID | Byte | +0x12BD | index of `Faction` in the table (default 255). Recomputed natively from `Faction`; NOT changed by possession. |
| MesmerizedFaction | Name | +0x5420 | faction used while mesmerized (copy of `Faction` if the damage type names none) |
| MesmerizedFactionID | Byte | +0x12BE | its index (default 255) |
| CurrentMesmerizedLevel | Float (Transient) | +0x4CB8 | > 0 = mesmerized (this is the native "is mesmerized" test) |
| MesmerizeStateStartTime | Float (Transient) | +0x4CBC | |
| MesmerizeDuration | Float (Transient) | +0x4CC0 | |
| MesmerizeBeginTime / MesmerizeEndTime | Float (Edit) | +0x4CC4 / +0x4CC8 | transition lengths (EndTime 2.25 on AI archetypes) |
| TimePawnWillUnMesmerize | Float (Transient) | +0x4CD0 | |
| KilledWhileMesmerizedByPawn | `Object<XPawn>` (Transient) | +0x4CCC | |
| MesmerizePermanent | Bool (Transient) | +0x06E4 (mask 0x02000000, from native code) | permanent possession (tear allies / hacked machines) |
| RegenerateWhileMesmerized, bKillSelfAfterMesmerize (Edit), bIsPerformingMesmerizeSuicide (Transient) | Bool | +0x06E4 | bKillSelfAfterMesmerize = True on all the human soldier archetypes (they shoot themselves when possession ends) |
| bChangeFactionOnHacked, bMesmerizeOnHacked (Edit) | Bool | +0x06E4 | True only on `Arc_XAIPatriot.Patriot_Pawn` (+ children) |
| FactionToSetOnHacked | Name (Edit) | +0x312C | Patriot: Mesmerized |
| HackMesmerizeLevel | Float (Edit) | +0x3128 | Patriot: 1 |
| bRegisteredAsFactionMember | Bool (Transient) | +0x06E8 | |
| bIsOrganic (Edit) | Bool | +0x06E8 | default True; Patriot False |
| bIsHighValueTarget, bIsDontShootMeTarget (Edit) | Bool | +0x06E8 | Handyman: bIsHighValueTarget True |
| CharacterType | `Byte<EXCharacterType>` (Edit) | +0x12B8 | see table in section 4 |
| ActivePerceptionStateEffect | `Byte<EAIPerceptionStateType>` (Transient) | +0x12B7 | `XGameUtils.EAIPerceptionStateType`: 0 EAIPST_None, 1 EAIPST_Idle, 2 EAIPST_Searching, 3 EAIPST_Attacking, 4 EAIPST_Enraged, 5 EAIPST_Suspicious |
| PawnStateFlags | Qword (Transient) | +0x0824 | bit (EXGameplayState - 1), confirmed in native code |
| PawnStateFlagsWhenDied / ReplicatedPawnStateFlags | Qword (Transient) | +0x082C / +0x0840 | |
| ReplicatedPlayerPawnAggroStatus | `Struct<XAggroStatusTowardsPlayerPawn>` {PlayerID Int, PlayerAggroStatus `Byte<EXPlayerAggroStatus>`} (Transient) | +0x20EC | EXPlayerAggroStatus: 0 EPAS_None, 1 EPAS_Hostile, 2 EPAS_Neutral, 3 EPAS_Friendly. Whether it is filled in single player was not readable statically. |
| PawnEnragedState | `Struct<PawnStateConfiguration>` (Edit) | +0x0D58 | effects only |
| AggroToAddWhenMesmerizeWearsOff, MesmerizerDamageScalar, PercentHealthRegeneratedPerSecondWhileMesmerized | Float (Edit) | +0x4D1C, +0x4CF8, +0x4D18 | defaults 100, 0.1, 0.1 |
| EnemyHealthBarFriendlyFrameName | Name (Config) | +0x2088 | HUD |
| DefaultControllerArchetype | `Object<Controller>` (Edit) | +0x132C | controller archetype of the pawn archetype |
| XHealth / XHealthMax / XShield / XShieldMax | Float (Transient) | +0x25FC / +0x2600 / +0x2604 / +0x2608 | every XPawn |
| VfTable_IXHackable | `Struct<Pointer>` | +0x03E0 | XPawn also implements `XHackable` (the Patriot hack path) |
| HackingData | `Struct<XHackData>` {bIsHackable, bSpawnAsHacked, bHacked (Transient)} (Edit) | +0x30F4 | pawn hack state (not set on any DLCA pawn archetype) |
| PawnStatusChangedDelegates | `Array<Delegate>` (Const) | +0x213C | listeners of `OnPawnStatusChanged` |

`XMiscUtils.EXGameplayState` values that matter (bit = value - 1 in `PawnStateFlags`): 1 EPS_Dead (bit 0), 19 EPS_Mesmerizing (bit 18), 20 EPS_Mesmerized (bit 19), 21 EPS_UnMesmerizing (bit 20), 22 EPS_MesmerizedAny (bit 21; may be a query-only value), 46 EPS_Substantiated (bit 45), 45 EPS_PhasingOut (bit 44), 56 EPS_Suiciding (bit 55), 63 EPS_Aggroed (bit 62).

**XAIController** (XAIController > AIController > Controller > Actor > Object) has no faction field of its own:

| Field | Type | ClassDump | Meaning |
|---|---|---|---|
| CachedFactionAggroTable | `Array<Struct<XOtherFactionAggroInformation>>` | +0x02A4 | native copy of `Factions[pawn.FactionID].OtherFactionAggroTable` |
| CachedEnragedFactionAggroTable | `Array<Struct<XOtherFactionAggroInformation>>` | +0x02B0 | native copy of `Factions[pawn.MesmerizedFactionID].OtherFactionAggroTable` (empty until mesmerized) |
| InstancedPerception | `Object<XAIPerceptionModel>` (Transient) | +0x025C | |
| bIsSuspended | Bool (Transient) | +0x0254 | |
| Controller.Pawn | `Object<Pawn>` | +0x01FC | |

**XAIPerceptionModel** (> Object): `CurrentPerceptionState` `Object<XAIPerceptionState>` +0x0220 (equals `EnragedState` +0x017C, class `XAIEnragedPerceptionState`, while possessed (inferred from names)), `PrimaryTarget` `Object<Actor>` +0x0464, `PrimaryTargetFactionMember` `Interface<XFactionMember>` +0x0468, `FriendlyTarget` `Object<XPawn>`.

**Controller, PlayerController, XPlayerController, PlayerReplicationInfo:** no faction/team field is used. XPlayerController only has `bIsSafeFromHostiles` (Bool), `AIsAttackingFriendlyTargetsCauseCombat` (Bool). The player's faction is its pawn's `Faction = Players`.

**XTurret** (XTurret > XReactiveSkeletalMeshActor > XReactiveActor > Actor > Object):

| Field | Type | ClassDump | Meaning |
|---|---|---|---|
| VfTable_IXFactionMember | `Struct<Pointer>` | +0x1400 | |
| TurretStateInfo | `Struct<TurretStateInfo>` {TracerSocketIndex, AsyncHitTestHandle, TurretState `Byte<EXTurretState>`, TargetInfo, ConicCheck, TraceCheck, **Faction Name**} (Edit) | +0x1618 (Faction at +0x1660, from native code) | current faction name |
| FactionID | Byte (Transient) | +0x177D | current faction index (the getter returns this byte directly) |
| DefaultFaction | Name (Transient) | +0x179C | original faction (inferred: restored when a timed possession ends) |
| FactionToSetOnHacked | Name (Edit) | +0x17A4 | `Mesmerized` on the `Arc_XTurret` bases (GunBalloon, MachineGun, Rocket) and children. NOT set (None) on `Arc_XZeppelins.BombardmentTurretANarrow` / `BombardmentTurretA_Shanty` / `BombardmentTurretAWide_BW2Gunship`; set again (Mesmerized) on `DLCA_Arc_Turret.DLCA_Turret_BombardmentBW2Gunship` and the tear bombardment chain |
| MesmerizePermanent | Bool (Transient) | +0x16E4 | |
| MesmerizeBeginTime / MesmerizeEndTime | Float (Edit) | +0x17C8 / +0x17CC | |
| KilledWhileMesmerizedByPawn | `Object<XPawn>` | +0x1820 | |
| bTargetableForAI | Bool (Edit) | +0x16E4 | class default True |
| TurretCreatorPlayer | `Object<XPlayerController>` (Transient) | +0x16F4 | |
| ReplicatedTurretState | `Byte<EXTurretState>` | +0x177C | `XTurretInterface.EXTurretState`: 0 EXTS_Invalid, 1 EXTS_Deactivated, 2 EXTS_Idle, 3 EXTS_SpinningUp, 4 EXTS_Active, 5 EXTS_Suppressing, 6 EXTS_Dead, 7 EXTS_TrackingNeutral, 8 EXTS_Disabled |
| TargetToFireAt | `Object<Actor>` (Transient) | +0x1784 | |
| XReactiveActor.MesmerizedByPawn | `Object<XPawn>` (Transient) | +0x0260 | who possessed it |
| XReactiveActor.bEnemyHealthBarDisplayingFriendly | Bool | +0x0254 | HUD shows it as friendly |
| XReactiveActor.StateFlags / ReplicatedStateFlags | Qword | +0x0E8C / +0x0E94 | state bits (bit meaning not read) |
| XReactiveActor.MaxHealth / CurrentHealth | Float | +0x04AC / +0x04B0 | turret health |
| XReactiveActor.HackingData | `Struct<XHackData>` {bIsHackable, bSpawnAsHacked, bHacked (Transient)} | +0x103C | |
| XReactiveActor.ReplicatedSubstantiationState | `Byte<ESubstantiationState>` | +0x047F | `XCanSubstantiateTear.ESubstantiationState`: 0 ESS_None, 1 ESS_Exhausted, 2 ESS_Substantiated, 3 ESS_Focused, 4 ESS_Unsubstantiated, 5 ESS_SubTransition, 6 ESS_UnsubTransition, 7 ESS_FocusTransition, 8 ESS_UnfocusTransition |
| XReactiveActor.SubstantiateTearStateInfo | `Struct<XSubstantiateTearStateInfo>` {Substantiator `Object<XPawn>`, SubstantiationCount Int, SubstantiationState `Byte<ESubstantiationState>`, PreviousCollisionType, bIsMarkedForSubstantiation, ActorBounds, TimeOfLastSubstantiationStateChange, IndexOfLastPlayedTransitionEffect} | +0x0B44 | who opened the tear |
| XReactiveActor.MesmerizingState / MesmerizedState / UnMesmerizingState | `Struct<XReactiveActorStateConfiguration>` (Edit) | +0x0C48 / +0x0C88 / +0x0CC8 | possession effect configs for reactive actors (effects only) |

**XProtectionObjectiveActor** (> XReactiveSkeletalMeshActor > XReactiveActor > Actor > Object): `VfTable_IXFactionMember` +0x13FC, `Faction` Name (Edit) +0x1400, `bTargetableForAI` Bool (Edit, default True) +0x1408, `FactionID` Byte (Transient) +0x140C. No functions. Health = `XReactiveActor.CurrentHealth`. Placed instances: none in DLC\DLCA; one in the base game (`S_CHU_Zep_Top_Gam.TheWorld.PersistentLevel.XProtectionObjectiveActor_2`: Faction Founders, MaxHealth 30000, ImmuneToDamageByPlayers True).

**XSecurityCamera** (not in CitC): `FactionID` Byte +0x1732, `FactionName` Name +0x17CC. **XTrapBoltProjectile:** `Faction` Name +0x05B8, `FactionID` Byte +0x05C0.

**Spawners (who sets the faction of a spawned pawn):** `XAISpawner.SpawnInfo` `Struct<AISpawnInfo>` (+0x01FC; has `PawnArch` `Object<XPawn>`, `Faction` Name, `bGainsFactionMemberKnowledge`, `bGainsFactionMemberAggro`, `bIsDontShootMeTarget`, `Spawner`, ...); `XAIGroupSpawner.Faction` Name (+0x032C; `XAIRandomAppearanceGroupSpawner` inherits it); `XAIGammaPack.Faction` Name (+0x0048). Values found in every DLCA spawner:

| Package | Spawner class | Faction | Count |
|---|---|---|---|
| DCLA_ZEP_Wave1..15 (The O.P.S. Zeal; DCLA_ZEP_Wave10 holds no spawner) | XAIRandomAppearanceGroupSpawner | 'Founders - Assasins' | 69 |
| DLCA_ZEP_Game | XAIScriptedSpawner / XAIDeadSpawner | 'Founders - Assasins' | 5 / 3 |
| DLCA_BW_Game / DLCA_BW_Zep | XAIGroupSpawner | BW_Game: 'Vox Populi' 109, Founders 4; BW_Zep: 'Vox Populi' 3 | 113 / 3 |
| DLCA_EMP_Game | XAIGroupSpawner / XAIDeadSpawner | Founders | 119 / 6 |
| DLCA_EMP_Brg8Corpse / Brg9Corpse / Brg10Corpse | XAIDeadSpawner | Founders | 4 / 4 / 3 |
| DLCA_TWN_Game, DLCA_TWN_Barge_A_Nar, DLCA_HUB_Gallery_Game | XAIScriptedSpawner | Founders | 111 / 2 / 1 |
| DLCA_TWN_Game | XAIGroupSpawner | not set on the instance (class default None); which faction the pawn then gets was not readable statically | 15 |
| DLCA_EMP_Game, DLCA_EMP_Brg11, DLCA_ZEP_Tear_Ext (tear) | XSubstantiatableAISpawner (archetype `DLCA_Arc_TearPrefabs.DLCA_Patriot.Patriot_Arc0`) | no instance override; effective `SpawnInfo.Faction` = Mesmerized (from `Arc_XSubstantiatableActors.AIs.Substantiable_AI_Friendly_Patriot`, see section 5). `PlayerAllies` exists only on the unplaced root archetype `Substantiatable_AI_Friendly_MG_Beta` | 1 / 1 / 1 |

Kismet: `XSeqAct_ActorSetFaction` (FactionToSet Name; no script functions, so handled natively (inferred)) is used only in DLCA_ZEP_IntroCam_Nar (FactionToSet Founders / Catatonic on intro actors). `XSeqAct_AIAggroModify`, `XSeqAct_AIAggroClear`, `XSeqAct_ChangeFactionTable`, `XSeqAct_ChangeFactionDamageModifiers` are not used in DLCA; `XSeqAct_AIAggroDefaultsModify` only in Elizabeth_Base.

How found: `pkg.py search 'Faction|Mesmer|Hostile|Enrage|Hacked|Allied|Friendl|Aggro|Betray|Charm|Convert|Team'`; `pkg.py class XPawn 'Faction|Mesmer|Aggro|PawnState|...'`; `pkg.py class XTurret`, `XReactiveActor`, `XAIController`, `XAIPerceptionModel`, `XProtectionObjectiveActor`; `pkg.py enum 'EXGameplayState|EXCharacterType|EXPlayerAggroStatus|EXTurretState|ESubstantiationState'`; awk over ClassDump.txt for the field names; `pkg.py props XCore.xxx 'Default__(XPawn|XTurret|XProtectionObjectiveActor|XSubstantiatableAISpawner)$'`; `pkg.py dump <pkg> 'Spawner$'` over the DLCA spawner packages (script in scratch). The verifier re-ran this over all 26 DLCA packages with placed spawners (`awk -F'\t' '$3 ~ /Spawner/ && $4 ~ /TheWorld/'` on exports_index.tsv, then `verify_p1c_faction\spf.py`); `pkg.py kismet DLCA_ZEP_IntroCam_Nar.xxx '' ActorSetFaction`.

### 3. Native code (what possession really changes)

There is no script function for factions. These facts come from disassembling the exe on disk (read-only, `dumpbin /disasm /range`, exe SHA-256 BFE69D10...C4; addresses are image addresses at base 0x400000 and are given only as derivation notes, do not hardcode them):

| What | Where | Decoded behaviour |
|---|---|---|
| XPawn `IXFactionMember` vtable | 0x013BA69C (set in the XPawn constructor at +0x3D8; two subclass vtables 0x0142BA98 / 0x01436CBC hold the same slot functions) | slot +0x10 = set faction name, +0x14 = get faction name, +0x18 = get faction ID, +0x1C = push aggro tables to the controller, +0x20 = recompute FactionID |
| Set faction name (slot +0x10) | 0x00AC6210 | if the FName differs: `Faction (+0x5418) = name`; call slot +0x20 (recompute `FactionID`); if `Pawn.Controller` is an AI controller, refresh `CachedFactionAggroTable` / `CachedEnragedFactionAggroTable` (same 0x00B6DA00 call as slot +0x1C). XTurret slot +0x10 (0x00DC8EA0) is the same: writes `TurretStateInfo.Faction` (+0x1660), then recomputes `FactionID` |
| Get faction ID (slot +0x18) | 0x00AAC820 | `if (CurrentMesmerizedLevel (+0x4CB8) > 0.0f \|\| PawnStateFlags (+0x824) has bit 55 (state 0x38 = EPS_Suiciding)) return MesmerizedFactionID (+0x12BE); else return FactionID (+0x12BD);` |
| Get faction name (slot +0x14) | 0x00AAC7F0 | same test, returns `&MesmerizedFaction` (+0x5420) or `&Faction` (+0x5418) |
| "Is mesmerized" (`IXModifiedDamagee` slot +0x84) | 0x00AB5D60 | `return CurrentMesmerizedLevel > 0.0f` (constant at 0x01512B14 = 0.0) |
| "In state" (`IXDamagee` slot +0x34) | 0x00AB3590 | `state == 0 ? flags == 0 : (PawnStateFlags >> (state - 1)) & 1` |
| Recompute ID (slot +0x20) | 0x00AC3770 | `FactionID = WorldInfo(+0xA4).GameConfig(+0x574).CurrentFactionTable(+0x70).IndexOf(Faction)` |
| Table lookup | 0x00A91E00 -> 0x00A88430 | linear search of `Factions` (data +0x28, count +0x2C, stride 0x24) by FName; returns the index, 0xFF if none or no table |
| Start mesmerize (inside a larger XPawn function) | around 0x00ABE5F8-0x00ABE6F7 | sets `MesmerizePermanent` (mask 0x02000000 at +0x6E4) from a "permanent" argument, `CurrentMesmerizedLevel` (+0x4CB8) = a float argument; if not permanent, calls 0x00AC8540 (timers, next row); if no faction name is passed: `MesmerizedFaction = Faction; MesmerizedFactionID = FactionID`; else `MesmerizedFaction = <name>; MesmerizedFactionID = IndexOf(name)`; then calls slot +0x1C |
| Mesmerize timers (non-permanent only) | 0x00AC8540 | `MesmerizeDuration (+0x4CC0) = CurrentMesmerizedLevel`; `MesmerizeStateStartTime (+0x4CBC) = <global game time read at [[0x01720558]+0x58]>`; `TimePawnWillUnMesmerize (+0x4CD0) = MesmerizeStateStartTime + MesmerizeBeginTime + CurrentMesmerizedLevel + MesmerizeEndTime`. So `CurrentMesmerizedLevel` holds the possession duration in seconds (inferred: it is added to times). These are the only `movss` stores to +0x4CC0 / +0x4CD0 in `.text`. Whether that global time equals `WorldInfo.TimeSeconds` (+0x03A0) is unverified |
| Push aggro tables (slot +0x1C -> XAIController) | 0x00ABA330 -> 0x00B6DA00 | if `Pawn.Controller` (+0x218) is an AI controller: `CachedFactionAggroTable = Factions[FactionID].OtherFactionAggroTable; CachedEnragedFactionAggroTable = Factions[MesmerizedFactionID].OtherFactionAggroTable` |
| XTurret `IXFactionMember` | vtable 0x01406A94 (at +0x1400) | get name = `&TurretStateInfo.Faction` (+0x1660); get ID = `FactionID` (+0x177D), no mesmerize branch; recompute (0x00DC8430) = `FactionID = IndexOf(TurretStateInfo.Faction)` |

Consequences:
- A possessed pawn keeps its controller object (no re-possess; `XAIController.Possess/XPossess/UnPossess` are not involved (inferred: the mesmerize code only touches the fields above)).
- A possessed turret has its `TurretStateInfo.Faction` / `FactionID` rewritten (inferred from the single ID getter and the `DefaultFaction` backup field), so `XTurret.FactionID` alone is enough for turrets.
- Damage types that possess: `Arc_XMesmerize.DamageTypes.Enrage` (the Possession vigor projectile `Arc_XMesmerize.Projectiles.Plasmid_Enrage_Projectile` has `DamageOnImpact = Arc_XMesmerize.DamageTypes.Enrage`; weapon `Arc_XMesmerize.Weapons.Plasmid_EnrageBase`) and `Arc_XMesmerize.DamageTypes.Plasmid_MesmerizeTrap_Damage` (trap; the link to `Arc_XMesmerize.Projectiles.Mesmerize_Trap_Projectile` was not found in tagged properties, so it is inferred from the names). Both have: `bUsesSpecificMesmerizedFaction = True`, `MesmerizedFaction = Mesmerized`, `CanMesmerizeOrganicTargetsIfConditionExists = DTC_UpgradeTwo` (3), `DamageStimuli[0].StimulusType = DST_Enraging` (7), and `PermanentMesmerizeRules` = {`ArchetypeInclusionExclusionRules.ExclusionList` = [weak:`Arc_XZeppelins.BombardmentTurretAWide_BW2GunshipHighHP`, weak:`Arc_XZeppelins.BombardmentTurretAWide_BW2Gunship`]; `ClassInclusionExclusionRules.InclusionList` = [], `ExclusionList` = [`XCore.XPawn`, `XCore.XTurret`]}. How the native code combines these lists was not read. `Enrage` also has `CausesRegenerationIfConditionExists = DTC_UpgradeOne`. Also `Arc_XDamageTypes.Proc_Mesmerize`: "gear proc" is inferred from the name; it has `DamageStimuli` [0] DST_ExplosiveImpact, [1] DST_Enraging, `CanMesmerizeOrganicTargetsIfConditionExists = DTC_None`, and no `bUsesSpecificMesmerizedFaction`. That the pawn then keeps its own faction ID as mesmerized ID is inferred from the "no faction name" branch above. The base turrets `Arc_XTurret.Turret_MachineGun_BaseFounder` / `Turret_Rocket_BaseFounder` list `Enrage` and `Plasmid_MesmerizeTrap_Damage` in `SelectiveDamagedReactions.InclusionList` (the turret possession reaction (inferred)). XDamageType fields: `bUsesSpecificMesmerizedFaction` Bool +0x009C, `bDontHurtFriendlyFactionMembers` Bool +0x009C, `MesmerizedFaction` Name +0x0100, `CanMesmerizeOrganicTargetsIfConditionExists` / `CanMesmerizeMechanicalTargetsIfConditionExists` `Byte<DamageTypeCondition>` +0x010A / +0x010B, `PermanentMesmerizeRules` +0x010C.

Script-visible functions (all unnumbered natives, iNative 0, so all callable via ProcessEvent). Script bytecode calls only `XPawn.InPawnState`, from `XPlayerController.ToggleCrouch`; `pkg.py callers` finds no script caller for the others. A script-to-native call does not pass through ProcessEvent in stock UE3 (unverified for this build), so do not rely on a ProcessEvent hook to see any of these:

| Owner | Function | Flags | Use |
|---|---|---|---|
| XPawn | `Bool InPawnState(Byte<EXGameplayState> PawnState)` (return Bool) | Final, Native, Public | callable via ProcessEvent on the game thread; `InPawnState(22 /*EPS_MesmerizedAny*/)` |
| XPawn | `OnMesmerizeSuicideRequestFailed()` | Final, Native, Public | timer callback (inferred from the name) |
| XPawn | `ClientSetPawnState(Byte NewPawnState)` | Final, Net, NetReliable, Simulated, Native, Event, Public, NetClient | not for the mod |
| XPawn | `NotifyPawnStatusChangedListeners(Byte<EPawnStatusChange> StatusChange)`, `AddPawnStatusChangedDelegate(Delegate Delegate)`, `RemovePawnStatusChangedDelegate(Delegate Delegate)` | Final, Native, Public | status-change broadcast / listener registration |
| XTurret | `OnMesmerizeBeginComplete()`, `OnMesmerizeTimeComplete()`, `OnMesmerizeStateEnd()` | Final, Native, Private | timer callbacks (inferred from the names) |
| XTurret | `EnableTurret()` | Final, Native, Public | |
| XAIPerceptionModel | `OnOtherFactionMemberDestroyed(Object<Actor> OtherActor)` | Final, Native, Private | |
| XSubstantiatableAISpawner | `OnAISpawned(Object<XPawn> SpawnedPawn)` | Native, Public | delegate target when the tear pawn spawns |
| XPawn | `OnPawnStatusChanged(Object<XPawn> Pawn, Byte<EPawnStatusChange> StatusChange)` | Public, Delegate (script, 3 bytes) | status delegate; `XGameUtils.EPawnStatusChange` 40 EPSC_EnteredMesmerizedState, 41 EPSC_LeftMesmerizedState. Registered with native `AddPawnStatusChangedDelegate(Delegate)`. Functions with this signature (likely bound targets) are all unnumbered natives: `XAIPerceptionModel.OnOtherPawnStatusChanged(Object<XPawn> OtherPawn, Byte<EPawnStatusChange> StatusChange)` (Final, Native, Private), `XGameInfo.OnTargetPawnStatusChangedForAIMeleeManager` / `OnAttackerPawnStatusChangedForAIMeleeManager` (Final, Native, Private), `XAIIdleOpportunityManager.OnPlayerPawnStatusChanged` / `XPawn.OnLookAtPawnStatusChanged` (Final, Native, Public). If the native notifier dispatches delegates through ProcessEvent (stock UE3 `ProcessDelegate` does), a ProcessEvent hook would see `XAIPerceptionModel.OnOtherPawnStatusChanged(pawn, 40/41)` on every possession start and end (unverified, worth one live check). |

How found: `pkg.py` helper over scriptdb.json (all functions whose name/params match `Faction|Mesmer|Enrage|Hostile|Friendly|Aggro|Hack|...`: only the ones above exist); byte scan of `.text` for the field displacements 0x12BD / 0x12BE / 0xEE5 / 0xEE6 / 0x37D (scratch `scan.py`), constructor vtable stores (scratch `vt.py`), then `dumpbin /nologo /disasm:nobytes /range:<a>,<b> BioShockInfinite.exe`; `pkg.py dump DLCA_ZEP_P.xxx '^XDamageType$'` + grep `MesmerizedFaction|DST_Enraging`. Verifier additions: `dumpbin /disasm:nobytes /range:0x00AC6210,0x00AC6270` (set faction), `/range:0x00AC8540,0x00AC85B0` (timers), `/range:0x00DC8EA0,0x00DC8EE0` (turret set faction); `verify_p1c_faction\dscan.py <exe> 4CB8,4CBC,4CC0,4CD0` (stores to the mesmerize fields); `pkg.py props DLCA_ZEP_P.xxx '^(Arc_XMesmerize\.DamageTypes\.(Enrage|Plasmid_MesmerizeTrap_Damage)|Arc_XDamageTypes\.Proc_Mesmerize)$' --depth 6`; `pkg.py callers 'InPawnState'` / `'PawnStatusChanged'`.

### 4. Enemy and ally types in Clash in the Clouds

All AI pawns: class **`XHuman`** (XHuman > XHumanoid > XPawn > Pawn > Actor > Object); controller class **`XAIController`** (XAIController > AIController > Controller > Actor > Object), spawned from the pawn archetype's `DefaultControllerArchetype`. Elizabeth: `XAIElizabethController`. All have `XPawn.XHealth` / `XShield` (shield capacity 0 on every AI archetype's `BaseShieldCapacity` except variants). No "Mosquito", "Fireman", "Zealot", "Beast" pawn names exist in DLCA exports (those words only appear in `XAccomplishmentItem` names); the archetype names below are the ones to match.

| Game name | Pawn archetype (DLCA) <- base | CharacterType | Controller archetype | Base faction | Notes (effective archetype values) |
|---|---|---|---|---|---|
| Soldier (pistol) | `DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn` <- `Arc_XAIPistol.XAI_PistolBeta_Pawn` | XCT_CombatAI | `DLCA_Arc_Pistol.DLCA_PistolBeta_Controller` | Founders | bKillSelfAfterMesmerize True |
| Soldier (hand cannon) | `DLCA_Arc_HandCannon.DLCA_HandCannonBeta_Pawn` <- `Arc_XAIHandCannon.XAI_HandCannonBeta_Pawn` | XCT_CombatAI | `DLCA_Arc_HandCannon.DLCA_HandCannonBeta_Controller` | Founders | same |
| Soldier (machine gun) | `DLCA_Arc_MachineGunner.DLCA_MachineGunner_Pawn` <- `Arc_XAIMachineGunner.XAI_GunnerBeta_Pawn` | XCT_CombatAI | `DLCA_Arc_MachineGunner.DLCA_MachineGunner_Controller` | Founders | same |
| Soldier (carbine) | `DLCA_Arc_CarbineBeta.DLCA_CarbineBeta_Pawn` <- `Arc_XAIThreeShotCarbine.XAI_CarbineBeta_Pawn` | XCT_CombatAI | `DLCA_Arc_CarbineBeta.DLCA_CarbineBeta_Controller` | Founders | same |
| Soldier (shotgun) | `DLCA_Arc_Shotgun.DLCA_ShotgunBeta_Pawn` <- `Arc_XAIShotgun.XAI_ShotgunBeta_Pawn` | XCT_CombatAI | `DLCA_Arc_Shotgun.DLCA_ShotgunBeta_Controller` | Founders | same |
| Sniper | `DLCA_Arc_Sniper.DLCA_Sniper_Pawn` <- `Arc_XAISniper.XAI_Sniper_Pawn` <- GunnerBeta | XCT_CombatAI | `DLCA_Arc_Sniper.DLCA_Sniper_Controller` | Founders | same |
| RPG soldier | `DLCA_Arc_RPG.DLCA_RPGBeta_Pawn` <- `Arc_XAIRPG.Pawns.XAI_RPGBeta_Pawn` | XCT_CombatAI | `DLCA_Arc_RPG.DLCA_RPGBeta_Controller` | Founders | same |
| Melee (baton) | `DLCA_Arc_Melee.DLCA_Melee_Pawn` <- `Arc_XAIMelee.XAI_MeleeBeta_Pawn` | XCT_CombatAI | `DLCA_Arc_Melee.DLCA_MeleeBeta_Controller` | Founders | same |
| Heavy with volley gun ("Flakman"; "Beast" (inferred)) | `DLCA_Arc_Flakman.DLCA_Flakman_Pawn` <- `Arc_XAIFlakman.Flakman_Pawn` | XCT_CombatAI | `DLCA_Arc_Flakman.DLCA_Flakman_Controller` | Founders | bKillSelfAfterMesmerize True; `VariantShield = Arc_XAIFlakman.Shields.Flakman_RechargeShield` |
| Fireman ("DKBeta" = Devil's Kiss; appearance `AIAppearance_DevilsKissBeta_F/_VP`) | `DLCA_Arc_DKBeta.DLCA_DKBeta_Pawn` <- `Arc_XAIDKBeta.DKBeta_Pawn` | XCT_DKBeta | `DLCA_Arc_DKBeta.DLCA_DKBeta_Controller` | Founders | no self-kill after possession |
| Crow / Zealot of the Lady ("MoCMan" = Murder of Crows) | `DLCA_Arc_MoCMan.DLCA_MoCMan_Pawn` <- `Arc_XAIMoCMan.MoCMan_Pawn` | XCT_MoCBeta | `DLCA_Arc_MoCMan.DLCA_MoCMan_Controller` | Founders | probably uses state EPS_MoCTeleporting (54) (inferred from the enum name and `XPawn.PawnMoCTeleportingState` +0x11D8; not read from the archetype) |
| Handyman | `DLCA_Arc_Handyman.DLCA_Handyman_Pawn` <- `Arc_XAIHandyman.CoreParts.Handyman_Pawn` | XCT_Handyman | `DLCA_Arc_Handyman.DLCA_Handyman_Controller` | Founders | bIsHighValueTarget True; AggroToAddWhenMesmerizeWearsOff 1000 |
| Motorized Patriot (enemy) | `DLCA_Arc_Patriot.DLCA_Patriot_Pawn` <- `Arc_XAIPatriot.Patriot_Pawn` | XCT_Patriot | `DLCA_Arc_Patriot.DLCA_Patriot_Controller` | Founders | bIsOrganic False; bChangeFactionOnHacked True; bMesmerizeOnHacked True; FactionToSetOnHacked Mesmerized; HackMesmerizeLevel 1 |
| Motorized Patriot (tear ally) | `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear` <- `Arc_XAIPatriot.Patriot_Pawn_Tear` <- `Arc_XAIPatriot.Patriot_Pawn` | XCT_Patriot | `Arc_XAIPatriot.Controllers.XAI_Patriot_Controller` | archetype Founders; spawner sets Mesmerized | see section 5 |
| Siren | `DLCA_Arc_Siren.DLCA_Siren_Pawn` <- `Arc_XAISiren.Siren_Pawn` | XCT_Siren | `DLCA_Arc_Siren.DLCA_Siren_Controller` | Founders | archetype exported only in DLCA_EMP_Game and DLCA_ZEP_P; raised corpses: states EPS_Raising 42 / EPS_Undead 43 (inferred from enum names; EPS_SirenPhasedIn 47 / EPS_SirenPhasedOut 48 also exist) |
| Elizabeth | `Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia` <- `..._ElizabethAdult_Pawn` <- `..._ElizabethBase_Pawn` | XCT_Elizabeth | `Arc_XAIElizabeth.XAIElizabethController_Controller` (class XAIElizabethController) | Elizabeth | |
| Player | `DLCA_Arc_General.DLCA_XPlayerPawn` <- `Arc_XPlayer.XPlayerPawn` <- `Arc_XBasePawns.XBaseHuman` | XCT_Player | (player controller) | Players | BaseHealthMax 1600, BaseShieldCapacity 400 |

All the base pawn archetypes above derive from `Arc_XAIBase.XAI_HumanBase_Pawn` (Faction Founders, CharacterType XCT_UnspawnablePawn) <- `Arc_XBasePawns.XBaseHuman`; all controller archetypes from `Arc_XAIBase.XAI_HumanBase_Controller`. Packages holding the pawn archetypes: DLCA_ZEP_P (all), DLCA_BW_P, DLCA_EMP_Game, DLCA_TWN_Game (most).

Turrets (class `XTurret`; no controller; health `CurrentHealth`/`MaxHealth`; archetype chain `->` = "archetype is"):

| Archetype | Chain | TurretStateInfo.Faction (effective) | Hack / tear data | Role |
|---|---|---|---|---|
| `Arc_XTurret.Turret_GunBalloon_Base` | root | Founders | FactionToSetOnHacked Mesmerized; MaxHealth 670 | enemy gun balloon (placed in DLCA_TWN_Balloon_A..D) |
| `DLCA_Arc_Turret.DLCA_Turret_Balloon` | -> Turret_GunBalloon_Base | Founders; the placed one in DLCA_BW_Balloon_A overrides to 'Vox Populi' | | enemy balloon (BW) |
| `Arc_XSubstantiatableActors.Instantiable_GunBalloonTurret` | -> Turret_GunBalloon_Base | Founders | HackingData.bSpawnAsHacked True | tear base |
| `Arc_TearPrefabs.Turret_GunBalloon.Turret_GunBalloon_Arc1` | -> Instantiable_GunBalloonTurret | **Mesmerized** | bSpawnAsHacked False; SubstantiateDisplayString MOSQUITO; bShowEnemyHealthBar False | tear ally "Mosquito" (DLCA_BW_TurretBall_1, DLCA_EMP_Turret1..3, DLCA_TWN_Bloon_Tear_1..4) |
| `Arc_XTurret.Turret_MachineGun_BaseFounder` | root | Founders | FactionToSetOnHacked Mesmerized; MaxHealth 670 | enemy MG turret |
| `Arc_XTurret.Turret_MachineGun_VP` | -> BaseFounder | 'Vox Populi' | | enemy MG turret |
| `Arc_XSubstantiatableActors.Instantiable_MGTurret` | -> Turret_MachineGun_VP | **PlayerAllies** | bSpawnAsHacked True | tear base |
| `Arc_TearPrefabs.Turret_Sandbags_MachineGun.Turret_Statue_MachineGun_Arc1` | -> Instantiable_MGTurret | PlayerAllies | SubstantiateDisplayString 'GUN AUTOMATON' | tear ally (DCLA_ZEP_Tear_Ship, DLCA_BW_Barge_1, DLCA_BW_Game, DLCA_BW_Zep, DLCA_EMP_Game, DLCA_TWN_Geo_Atrium, DLCA_TWN_Geo_Rooftops) |
| `Arc_XTurret.Turret_Rocket_BaseFounder` | root | Founders | FactionToSetOnHacked Mesmerized; MaxHealth 670 | enemy rocket turret |
| `Arc_XSubstantiatableActors.Instantiable_RocketTurrret` (three r) | -> Turret_Rocket_BaseFounder | Founders (not overridden) | Duration 30 | tear base |
| `Arc_TearPrefabs.Turret_Sandbags_RPG.Turret_Sandbags_RPG_7Arc0`, `Arc_TearPrefabs.Turret_Statue_RPG.Turret_Statue_RPG_3Arc0` | -> Instantiable_RocketTurrret | archetype Founders; bSpawnAsHacked True -> becomes FactionToSetOnHacked = Mesmerized at spawn (inferred) | SubstantiateDisplayString 'ROCKET AUTOMATON'; bShowEnemyHealthBar False; `Turret_Sandbags_RPG_7Arc0` sets Duration 0 (overrides 30) | tear ally (ZEP_Tear_Ship, BW_Barge_1, BW_Game, EMP_Game, TWN_Geo_Rooftops) |
| `Arc_XZeppelins.BombardmentTurretANarrow` | root | not set (class default None) | MaxHealth 0; no FactionToSetOnHacked | base only, not placed in DLCA |
| `Arc_XZeppelins.BombardmentTurretAWide_BW2Gunship` -> `DLCA_Arc_Turret.DLCA_Turret_BombardmentBW2Gunship` | -> BombardmentTurretANarrow | Founders | MaxHealth 1800 (the placed one in DLCA_EMP_Zep overrides MaxHealth = 180000); FactionToSetOnHacked: None on AWide, Mesmerized on the DLCA child. `AWide_BW2Gunship` is listed in `Enrage.PermanentMesmerizeRules.ArchetypeInclusionExclusionRules.ExclusionList`; whether the DLCA child inherits the exclusion is unverified | enemy gunship turret (DLCA_BW_Barge_3 = DLCA child, DLCA_EMP_Zep = AWide) |
| `Arc_TearPrefabs.Turret_Airship_Bombardment.Turret_Airship_Bombardment_Arc1` | -> `Arc_XSubstantiatableActors.Instantiable_BombardmentTurret` -> `Arc_TearPrefabs.xDeprecated_Turret_Statue_Bombardment.Turret_Statue_Bombardment_10Arc0` -> `Arc_XZeppelins.BombardmentTurretA_Shanty` -> BombardmentTurretANarrow | archetype Founders; bSpawnAsHacked True (-> Mesmerized, inferred) | 'BOMBARDMENT TURRET'; MaxHealth 3000; FactionToSetOnHacked Mesmerized | tear ally (DLCA_EMP_Game) |
| `Arc_XWeaponSlave.Turrets.WeaponSlaveTurret_Base` + `_Carbine/_Flak/_Gatling/_HandCannon/_MG/_Pistol/_RPG/_Shotgun/_Sniper/_VP_*` | root | **Players** | bTargetableForAI False; MaxHealth 0 | the player's own floating guns (a vigor/gear effect (inferred from the names)) - always ally |

Because several tear turrets rely on "spawn as hacked", **read `XTurret.FactionID` at run time, never the archetype name**.

How found: `awk` on exports_index.tsv (DLC\DLCA rows) for classes XPawn/XHumanoid/XHuman/XDLC2Pawn/XDLCCPawn, `*Controller`, XTurret, XSubstantiatableAISpawner, XProtectionObjectiveActor; `pkg.py dump DLCA_ZEP_P.xxx '^XHuman$'` (effective values resolved through the archetype chain by a scratch script); `pkg.py dump <pkg> '^XTurret$'` for DLCA_BW_P, DLCA_BW_Balloon_A, DLCA_BW_Barge_3, DLCA_EMP_Game, DLCA_TWN_Geo_Rooftops, DLCA_TWN_Balloon_A; q.py `subs Pawn` / `subs Controller` over scriptdb.json.

### 5. Tear-spawned allies

Tears = "substantiation". Interface `XCanSubstantiateTear` on `XReactiveActor` (so on XTurret and XSubstantiatableAISpawner). Player side: `XPlayerController.SubstantiatedObjectsList` `Array<XWeakReference<XSubstantiatableActorGroup>>`, `XPlayerController.XPerformSubstantiateObject()` (Bool, Final|Native|Public|K2Override, iNative 0), `ClientOnSubstantiationRequested(Object<Actor> SubstantiatedTearActor, Bool bWasSuccessful, Int ResourceCost, Float CooldownCaused)` (native net event). Kismet: `XSeqAct_SubstantiateObject` (ActorToSubstantiate, ActorsToSubstantiate, ShouldUnsubstantiate), events `XSeqEvent_ActorSubstantiated`, `XSeqEvent_ActorUnsubstantiated`, `XSeqEvent_SubstantiationRequested`.

**Turret allies** are the placed `XTurret` actor itself: it exists unsubstantiated (`ReplicatedSubstantiationState` = 4 ESS_Unsubstantiated) and becomes active when the tear is opened (2 ESS_Substantiated) (state values inferred from the enum names; not read live). Difference from an enemy turret: only `XTurret.FactionID` (1 Mesmerized or 15 PlayerAllies instead of 3/7), `HackingData.bHacked` (inferred), `bShowEnemyHealthBar False`.

**Patriot ally** = `XSubstantiatableAISpawner` (XSubstantiatableAISpawner > XReactiveSkeletalMeshActor > XReactiveActor > Actor > Object):

| Field | Type | ClassDump | Meaning |
|---|---|---|---|
| SpawnInfo | `Struct<AISpawnInfo>` (Edit) | +0x13FC | PawnArch, Faction, ... |
| SpawnFloatingSectionGuid | `Struct<Guid>` | +0x14E4 | |
| bShouldSnapToFloor | Bool (Edit) | +0x14F4 | |
| SpawnedAIsShouldBeMesmerized | Bool (Edit) | +0x14F4 | class default **True**, not overridden in DLCA |
| SpawnedPawnAttachmentSetSeed | Int (Transient) | +0x14F8 | |
| CurrentSpawnedPawn | `Object<XPawn>` (Transient) | +0x14FC | the ally pawn while it lives |
| SpawnedPawnInfo | `Struct<XSpawnedPawnInfo>` {Valid, Location, Rotation, FloatingSectionGuid, SpawnedActorGuid, Health} (Transient) | +0x1500 | |

Archetypes: `DLCA_Arc_TearPrefabs.DLCA_Patriot.Patriot_Arc0` (PawnArch `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear`, PawnAppearanceOverride `Arc_XAIAppearanceOverrides.AIAppearance_Patriot_Tear`) <- `Arc_XSubstantiatableActors.AIs.Substantiable_AI_Friendly_Patriot` (PawnArch `Arc_XAIPatriot.Patriot_Pawn`, **Faction Mesmerized**, 'HACKED MOTORIZED PATRIOT') <- `Arc_XSubstantiatableActors.AIs.Substantiatable_AI_Friendly_MG_Beta` (PawnArch `Arc_XAIMachineGunner.XAI_GunnerBeta_Pawn`, Faction PlayerAllies). Placed: `DLCA_EMP_Game.TheWorld.PersistentLevel.XSubstantiatableAISpawner_1` (instance overrides only `SubstantiateDisplayString = 'OPEN TEAR'` among the checked fields), `DLCA_EMP_Brg11.TheWorld.PersistentLevel.XSubstantiatableAISpawner_2`, `DLCA_ZEP_Tear_Ext.TheWorld.PersistentLevel.XSubstantiatableAISpawner_0`; none overrides `SpawnInfo.Faction`. Base-game copies (not CitC) use `Arc_TearPrefabs.Patriot.Patriot_Arc0`.

So a tear Patriot differs from an enemy Patriot by: `XPawn.Faction` = Mesmerized / `FactionID` = 1 (from `SpawnInfo.Faction`; inferred that the spawner applies it like the wave spawners do), `CurrentMesmerizedLevel > 0` + `MesmerizePermanent` (from `SpawnedAIsShouldBeMesmerized`; inferred), pawn archetype `..._Pawn_Tear` (ObjectArchetype), and it is referenced by a spawner's `CurrentSpawnedPawn`. When the tear closes it phases out (inferred from the names): `PawnStateFlags` bit 44 (EPS_PhasingOut), `XPawn.TimeAfterPhaseOutToDespawn` (+0x1248) = 0.5 on `Arc_XAIPatriot.Patriot_Pawn_Tear`.

How found: `pkg.py search 'Tear|Rift|Substanti|PhaseOut|PhasingOut'`; `pkg.py class XSubstantiatableAISpawner`, `XSubstantiatableActorGroup`; `pkg.py dump DLCA_EMP_Game.xxx '^XSubstantiatableAISpawner$'`; `pkg.py props XCore.xxx 'Default__XSubstantiatableAISpawner$'`; ClassDump awk.

### 6. Rule for the mod (exact fields)

```
table   = XWorldInfo.GameConfig -> XGameplayConfigurationData.CurrentFactionTable -> XFactionTable.Factions
P       = local player pawn: XPawn.FactionID                     (0 "Players")

for an XPawn (any subclass; alive: XHealth > 0, PawnStateFlags bit 0 clear):
    mesmerized = XPawn.CurrentMesmerizedLevel > 0  ||  (XPawn.PawnStateFlags >> 55) & 1
    E = mesmerized ? XPawn.MesmerizedFactionID : XPawn.FactionID
for an XTurret:
    E = XTurret.FactionID
for an XProtectionObjectiveActor:
    E = XProtectionObjectiveActor.FactionID

if E == 255                                   -> unknown (not registered yet): treat as neutral, re-read later
ally    = (E == P) || (E in table[P].FriendlyFactionIDs)
enemy   = !ally && exists a in table[E].OtherFactionAggroTable: a.OtherFactionID == P && a.Aggro > 0
neutral = otherwise
```

- Fallback if the table cannot be read: ally IDs {0, 1, 2, 5, 9, 15}, enemy IDs {3, 6, 7, 10, 13}; or by name through `XPawn.Faction` / `XPawn.MesmerizedFaction` / `XTurret.TurretStateInfo.Faction` with the names in section 1.
- "Temporarily ally" (possessed enemy that will turn back or shoot itself) = `mesmerized && !MesmerizePermanent`; time left = `TimePawnWillUnMesmerize - <game time>`. The native code (0x00AC8540) sets `TimePawnWillUnMesmerize = MesmerizeStateStartTime + MesmerizeBeginTime + CurrentMesmerizedLevel + MesmerizeEndTime` only for non-permanent possession. Whether `MesmerizeStateStartTime` uses the same clock as `WorldInfo.TimeSeconds` is unverified; check live once.
- Co-op consequence: the host's possession only shows up on the client if the mod sends it: at least `CurrentMesmerizedLevel`, `MesmerizedFactionID` (and `MesmerizedFaction`), `MesmerizePermanent`. Writing those three on a copy makes the copy's own faction getter answer "Mesmerized", but the AI aggro caches (`CachedEnragedFactionAggroTable`) and effects are only refreshed by the native mesmerize path, i.e. by really applying the damage type `Arc_XMesmerize.DamageTypes.Enrage` (not verified live).

### Not readable statically

- Whether `XPawn.ReplicatedPlayerPawnAggroStatus` is filled in single player, and the exact values of `CurrentMesmerizedLevel` during begin/end transitions: needs one live look (`tools/recon/live.py`) at a possessed enemy.
- Which code runs for "spawn as hacked" turrets (assumed to set `TurretStateInfo.Faction = FactionToSetOnHacked`): confirm live by reading `XTurret.FactionID` of an opened 'ROCKET AUTOMATON'.
- Bit meanings of `XReactiveActor.StateFlags` for turrets.
- Which faction pawns from the 15 `XAIGroupSpawner`s in DLCA_TWN_Game get (no `Faction` set on the instance), and the native code path by which a spawner writes `SpawnInfo.Faction` / `XAIGroupSpawner.Faction` into the pawn (presumably `IXFactionMember` slot +0x10).
- How `XObjectInclusionExclusionRules` (Enrage `PermanentMesmerizeRules`, class ExclusionList [XPawn, XTurret]) is evaluated.

### Verification log (adversarial verifier, 2026-12-14)

Re-checked about 70 claims with the tools. The faction table (all 16 rows), every ClassDump offset in sections 1, 2 and 5, every enum value number, every function's flags, params and iNative, every pawn and controller archetype chain with its effective values, turret placements, display strings, and the native getters / recompute / lookup / aggro push / mesmerize code (dumpbin of the exe on disk, vtable slots read with pefile) all match. Corrections made in place:
- Spawner table: the tear row was wrong (it listed archetype values as placed counts). Added the missing DLCA_EMP_Brg8/9/10Corpse dead spawners and the 15 faction-less `XAIGroupSpawner`s in DLCA_TWN_Game; DCLA_ZEP_Wave10 has no spawner.
- Bombardment turret row: `BombardmentTurretANarrow` has no faction (None) and MaxHealth 0. Split the row and added the 180000 MaxHealth override in DLCA_EMP_Zep.
- `XTurret.FactionToSetOnHacked` is not set on the `Arc_XZeppelins` bombardment bases.
- The claim that "none is called through script" was wrong: `XPlayerController.ToggleCrouch` calls `XPawn.InPawnState`. `ClientSetPawnState` also has the Public flag.
- Enum values now carry their exact names (EXTS_, ESS_, EAIPST_ prefixes).
- Added: `IXFactionMember` slot +0x10 (set faction), the timer function 0x00AC8540, `PermanentMesmerizeRules` contents, the pawn-status delegate targets, `XPawn.HackingData` / `VfTable_IXHackable` / `PawnStatusChangedDelegates`.
- Marked as (inferred) / (unverified): timer-callback roles, MoC/Siren state usage, tear phase-out, the WeaponSlave role, the Proc_Mesmerize role, the trap projectile link, the AI targeting of `XProtectionObjectiveActor`, the spawner-to-pawn faction write, the turret substantiation state values, and `InPawnState(22)` semantics.
Scratch: `verify_p1c_faction\` (cd.py = ClassDump field lookup, eff.py / teff.py = effective archetype values, spf.py = placed spawner factions, rdvt.py / dscan.py = exe vtable and displacement scans).

---

## 1d Animation clips for the other player's stand-in (skyline, hang, jump, fall, land)

### Key answers
- The reference set `GenMale_Unarmed_Animations.GenMale_UA_Locomotion_AnimSet` (MorphemeAnimSet) has `RigID = -932567970`, `ReferenceRigIndex = 0`, 69 `TrackBoneNames`, 76 sequences. It already holds the jump / fall / land clips: `Leap_*`, `Falling_untitled`, `Falling_Controlled_*`, `LandMedium_untitled`, `LandHard_untitled`. The game's own AI jump names exactly these (read directly): `Arc_XAIBase.XAI_HumanBase_Pawn.JumpSelector = Arc_XAIBase.XAI_BetaBase_JumpSelector` (XJumpSelector, `AnimSets = [GenMale_UA_Locomotion_AnimSet]`): intro `Leap_Intro_{Fwd,L90,R90,L180,R180}_untitled` -> takeoff `Leap_Takeoff_Fwd_untitled` -> in air `Leap_untitled` -> recovery `Leap_Recovery_Fwd_untitled` (used for L90, Fwd and R90). See 4.3.
- Skyline riding clips for the same rig are in `GenMale_Unarmed_Animations.GenMale_UA_SkyLine_AnimSet` (MorphemeAnimSet, same RigID, identical 69-name TrackBoneNames list, 34 clips: `Tbar_StoppedIdle_untitled`, `TBar_*Mount*`, `TBar_Dismount*`, `TBarToTBar_Fall_Controlled_*`, `GroundToTBar_Fall_Controlled_*`, `TBar_LatchAndSwing_*`, `Tbar_Immelman_*`).
- Both sets are loaded in the CitC hub (in ObjectDump.txt, all 34 skyline sequences too) and are exported by every arena persistent package (`DLCA_ZEP_P`, `DLCA_BW_P`, `DLCA_EMP_P`, `DLCA_TWN_P`) and `DLCA_HUB_P`. They are `AnimSets[5]` (locomotion) and `AnimSets[3]` (skyline) on `Arc_XAIBase.XAI_HumanBase_Pawn.SkeletalMeshComponent0`, so they are present wherever a human AI archetype is (inferred).
- The lead `GenMale_Base_Animations.GenMale_Skyline_SA_AnimSet` is NOT a riding set: it has only 2 clips, `SA_SkylineMeleeGrab_untitled` and `Skyline_LLMelee_NeckSnap_untitled` (victim side of skyline melee). Same rig, loaded everywhere, but not useful for riding.
- There is no dedicated "hang from a hook" clip and no full-body "riding idle" loop for the GenMale rig anywhere in the game. The only full-body loop on the T-bar is `Tbar_StoppedIdle_untitled` (2.667 s); the two riding idles (`TBar_AdditiveFastRidingIdle_untitled`, `TBar_AdditiveSlowRidingIdle_untitled`) are additive (`bIsAdditive = True`) and must not be played as a base pose. The shared network `GenCharacters_Network.GenCharacters_Network.XMorphemeSharedNetwork_3` lists them as adjacent node clips 319 / 320 / 321 (`TBar_AdditiveSlowRidingIdle`, `TBar_AdditiveFastRidingIdle`, `Tbar_StoppedIdle`), consistent with "riding = StoppedIdle base + additive ride idle on top" (inferred; see 4.3).
- Skyline clips need no weapon state: the unarmed (`_UA_`) set is the only one with T-bar riding / mount / dismount clips (other sets only have T-bar death / hit-reaction clips, 4.2), and the armed melee AI keeps it (`Arc_XAIMelee.GenHuman_Melee_MetalRod_TPModel.OwnerAnimSets[3]`). Weapon sets only add `TBar_Fire_untitled` (additive, in `GenMale_MG_Weapon_AnimSet`) or alias it. `_SA_` in the set name stands with `SA_SkylineMeleeGrab` (a paired melee clip), not a weapon state (meaning of "SA" not readable statically).
- RigID and TrackBoneNames agree perfectly as a filter: all 403 sets with RigID -932567970 have the identical 69-name list, and no set with another RigID has it. Dangerous look-alikes: Handyman sets (RigID 231803985, also 69 bones, other names), `Silence_Animations.Silence_ChumpTurret_AS` (no RigID, also 69 bones, other names), `Chump_FaceAnimation.Face_Animation_AS` (79 bones, no RigID, loaded in hub), GenMale-named `*_MALECHUMPONLY` sets (no RigID, 79 bones), `GenMale_UA_ST_Exercise_AnimSet` (RigID 1723907855, 67 bones). "No RigID" = property not serialized; the class default (`Engine.Default__MorphemeAnimSet`) is `RigID = -1`, `ReferenceRigIndex = -1` (read from `Engine.xxx` #8719), so such a set's `RigID` reads -1 at run time (inferred); its `ReferenceRigIndex` may still be serialized (e.g. `Chump_FaceAnimation.Face_Animation_AS` and `SP_TownCenter_Animations.LotteryClumpStanding_A_Anims` have `ReferenceRigIndex = 0` and no `RigID`).
- Clip names carry the suffix `_untitled` in `SequenceName` (on this rig only 3 of 1,857 clips differ: `SprintFwd_InclineUp_Untitled` in `GenMale_ME_Locomotion_AnimSet`, and `Reclined_Idle_untitled_ADDITIVE` in `GenFemale_Unarmed_ST_Anims.GenFemale_ST_Sunbathers_Reclined_B_AnimSet` and `GenFemale_Unarmed_ST_Anims.GenFemale_ST_Reclined_AnimSet`); sets also have `XSequenceAliasArray` (QuerySequence -> ActualSequence), so a lookup by name should check aliases too.

### 1. Classes and fields used

Parent chains: `MorphemeAnimSet > AnimSet > Object`; `MorphemeAnimSequence > AnimSequence > Object` (all package Engine).

| Owner class | Field | Type | ClassDump offset | Meaning |
|---|---|---|---|---|
| AnimSet | bAnimRotationOnly | Bool | +0x0028 | |
| AnimSet | TrackBoneNames | `Array<Name>` | +0x002C | bone track names (compare whole list) |
| AnimSet | Sequences | `Array<Object<AnimSequence>>` | +0x0038 | the clips (equals the child MorphemeAnimSequence exports) |
| AnimSet | UseTranslationBoneNames | `Array<Name>` | +0x008C | |
| AnimSet | ForceMeshTranslationBoneNames | `Array<Name>` | +0x0098 | |
| AnimSet | XSequenceAliasArray | `Array<Struct<XAnimSequenceAlias>>` | +0x00A4 | members `QuerySequence`, `ActualSequence` (Names) |
| AnimSet | XSequenceAliasMap | Map (Native, Transient) | +0x00B0 | runtime form of the alias array |
| MorphemeAnimSet | ReferenceRigIndex | Int | +0x029C | |
| MorphemeAnimSet | RigID | Int | +0x02A0 | |
| MorphemeAnimSet | Version | Int | +0x02A4 | 50333769 in the reference set |
| AnimSequence | SequenceName | Name | +0x0028 | clip name |
| AnimSequence | Notifies | `Array<Struct<AnimNotifyEvent>>` | +0x0030 | |
| AnimSequence | SequenceLength | Float | +0x0048 | seconds |
| AnimSequence | NumFrames | Int | +0x004C | |
| AnimSequence | RateScale | Float | +0x0050 | not serialized in any clip below (class default) |
| AnimSequence | bNoLoopingInterpolation | Bool | +0x0054 | |
| AnimSequence | bIsAdditive | Bool (Const) | +0x0054 (same dword; declared right after bNoLoopingInterpolation, so second bit, inferred) | additive clip: never play as base pose |
| AnimSequence | ExtractedMotion | `Struct<XAnimMotion>` | +0x0088 (56 bytes) | AnimLength, TranslationTotal, RotationTotal etc. (root motion summary; struct has 10 members) |
| SkeletalMeshComponent | AnimTreeTemplate | Object | +0x0224 | `GenCharacters_Network.GenCharacters_Network` on the human AI pawn |
| SkeletalMeshComponent | AnimSets | `Array<Object<AnimSet>>` | +0x0304 | the 9 sets of `XAI_HumanBase_Pawn` (section 4) |
| XSkeletalMeshComponent | StartingMorphemeAnimSetName | Name | +0x0558 | `GenMale` on the human AI pawn |
| XPawn | JumpSelector | `Object<XJumpSelector>` | +0x1D80 | `Arc_XAIBase.XAI_BetaBase_JumpSelector` on `XAI_HumanBase_Pawn` |
| XPawn | TBarDeathAnimationSelector | Object | +0x1D54 | `Arc_XAnimation.XHitAnimationSelection_GenHuman_Skyline_Death` on `XAI_HumanBase_Pawn` |
| XJumpSelector | AvaliableJumpSpecifications (sic) | `Array<Struct<XJumpSpecification>>` | +0x0028 | members JumpGravityScale, MinDistanceForJump, MaxDistanceForJump, JumpAngles, JumpIntroSequenceName{L180,L90,Fwd,R90,R180}, JumpTakeoffSequenceName, JumpSequenceName, JumpRecoverySequenceName{L90,Fwd,R90} (14) |
| XJumpSelector | AnimSets | `Array<Object<MorphemeAnimSet>>` | +0x0034 | |
| MorphemeSharedNetwork | NodeAnimIndices | `Array<Int>` | +0x0168 | 384 node ids |
| MorphemeSharedNetwork | NodeAnimSequenceNameSets | `Array<Struct<NodeAnimSequenceNameSet>>` | +0x01C4 | 5 sets x 384 clip names (`NodeAnimSequenceNames`) |
| XMorphemeSharedNetwork | MorphemeRequests | `Array<Struct<XMorphemeRequest>>` | +0x0280 | request Name + Id (4.3) |

More parent chains: `XSkeletalMeshComponent > SkeletalMeshComponent > MeshComponent > PrimitiveComponent > ActorComponent > Component > Object`; `XJumpSelector > Object` (XCore); `XHuman > XHumanoid > XPawn > Pawn > Actor > Object`; `XMorphemeSharedNetwork > MorphemeSharedNetwork > Object`; `XHitAnimationSelection > XAnimationSelection > Object`; `XWeaponModelThirdPerson > XWeaponModel > Actor > Object`.

How found: `pkg.py class MorphemeAnimSet`, `class AnimSet`, `class AnimSequence`, `class MorphemeAnimSequence`, `class XJumpSelector`, `class XSkeletalMeshComponent`, `class MorphemeSharedNetwork`; `grep -n -A12 '^class Engine\.\(MorphemeAnimSet\|AnimSet\|AnimSequence\) ' ClassDump.txt`; `awk '/^class /{c=$2} /  AnimSets$|StartingMorphemeAnimSetName|JumpSelector$|NodeAnimSequenceNameSets$/{print c,$0}' ClassDump.txt`.

### 2. The reference set

`GenMale_Unarmed_Animations.GenMale_UA_Locomotion_AnimSet` (class MorphemeAnimSet; export 9577 of `DLC\DLCA\CookedPCConsole_FR\DLCA_HUB_P.xxx`)

- `ReferenceRigIndex = 0`, `RigID = -932567970`, `Version = 50333769`, `bOverrideClothMaxDistanceScale = True`
- `UseTranslationBoneNames = [TrajectoryBone, GenericHumanPelvis, R_Grip, L_Grip]`
- `Sequences`: 76 (= its 76 child MorphemeAnimSequence exports); `XSequenceAliasArray`: 54 entries
- `TrackBoneNames` (69, in order): Scene_Root, GenMaleRoot, TrajectoryBone, GenericHumanLFoot_IkTarget, GenericHumanRFoot_IkTarget, GenericHumanLPalm_IKTarget, GenericHumanRPalm_IKTarget, GenericHumanPelvis_offset, GenericHumanPelvis, GenericHumanLThigh, GenericHumanLCalf, GenericHumanLFoot, GenericHumanLToe1, GenericHumanRThigh, GenericHumanRCalf, GenericHumanRFoot, GenericHumanRToe1, GenericHumanSpine1, GenericHumanSpine2, GenericHumanSpine3, GenericHumanRibcage, Back_Grip, GenericHumanLCollarbone, GenericHumanLUpperarm, GenericHumanLUpperarm2, GenericHumanLForearm1, GenericHumanLForearm2, GenericHumanLPalm, L_Grip, GenericHumanLDigit11..13, 21..23, 31..33, 41..43, 51..53 (15), GenericHumanRCollarbone, GenericHumanRUpperarm, GenericHumanRUpperarm2, GenericHumanRForearm1, GenericHumanRForearm2, GenericHumanRPalm, R_Grip, GenericHumanLPalm_WpnIKTarget, GenericHumanRDigit11..13, 21..23, 31..33, 41..43, 51..53 (15), GenericHumanNeck, GenericHumanHead.

All 76 `SequenceName` values (length s / NumFrames; ADD = bIsAdditive):
Falling_Controlled_Base_untitled 3.000/45, Falling_Controlled_Up45_untitled 3.000/45, Falling_untitled 2.667/40, GetUpBack_untitled 1.333/41, GetUpStomach_untitled 0.867/13, IdleBase_untitled 3.000/45, IdleToRun{,L,R,L90,R90,L180,R180}_untitled 0.567/8, IdleToWalk{,L,R,L90,R90,L180,R180}_untitled 0.567/18, LandHard_untitled 0.267/9, LandLight_untitled 0.400/6 ADD, LandMedium_untitled 0.267/9, LeanL_untitled 0.033/1 ADD, LeanR_untitled 0.033/1 ADD, Leap_Intro_Fwd_untitled 0.267/9, Leap_Intro_L180_untitled 0.400/12, Leap_Intro_L90_untitled 0.267/9, Leap_Intro_R180_untitled 0.400/12, Leap_Intro_R90_untitled 0.267/9, Leap_Recovery_Fwd_untitled 0.300/10, Leap_Recovery_L90_untitled 0.933/14, Leap_Recovery_R90_untitled 0.933/14, Leap_Takeoff_Fwd_untitled 0.167/6, Leap_untitled 0.467/15, RunFwdToIdleL_TurnL180 / L90 0.567/8, RunFwdToIdleL_TurnLBase 0.933/14, RunFwdToIdleR_TurnR180 / R90 0.567/8, RunFwdToIdleR_TurnRBase 0.933/29, RunFwd_untitled 0.600/9, RunToIdle_untitled 0.533/8, SprintFwdToIdleL_Turn{L180,L90,LBase} 0.933/14, SprintFwdToIdleR_Turn{R180,R90,RBase} 0.933/14, SprintFwd_untitled 0.600/9, TurnInPlaceL180 1.667/25, TurnInPlaceL90 1.333/20, TurnInPlaceR180 1.067/16, TurnInPlaceR90 1.333/20, WalkFWD_BankL / BankR 1.133/35, WalkFwdToIdleL_Turn{L180,L90,LBase,R180,R90} 0.700/22, WalkFwdToIdleR_Turn{L180,L90,R180,R90,RBase} 0.700/22, WalkFwd_InclineDOWN / InclineUP 1.133/35, WalkFwd_untitled 1.133/17, WalkToIdleL_untitled 0.533/8, WalkToIdle_untitled 0.533/8, runFWD_BankL / BankR 0.600/19, runFWD_InclineDOWN / InclineUP 0.600/19, xx_OneFrameAdditive_xx_untitled 0.033/1 ADD, _PLACEHOLDER_PLEASE_DELETE_WHEN_NOT_ALIASED__untitled 1.000/15, _PLACEHOLDER_PLEASE_DELETE_WHEN_NOT_ALIASED_Additive__untitled 1.000/15 ADD. (Every name ends in `_untitled`; the suffix is left out above in the brace groups and in the shortened entries such as `RunFwdToIdleL_TurnL180 / L90`, `TurnInPlaceL180`, `SprintFwdToIdleL_Turn{...}`, `WalkFWD_BankL / BankR`.)

Relevant alias: `Falling_Controlled_Down45_untitled -> Falling_Controlled_Base_untitled`. The other 53 aliases: 14 mirror left/right `*ToIdle*_Turn*` clips (e.g. `RunFwdToIdleL_TurnRBase -> RunFwdToIdleL_TurnLBase`); 4 map `TurnInPlace{L180,L90,R180,R90}_3Step_untitled` onto `TurnInPlace{...}_untitled`; the rest map variants onto base clips (`WalkFwdB/C/D`, `WalkFwd_Initial`, `RunToWalkTransition` -> `WalkFwd_untitled`; `RunFwd_B/_C/_Aggressive/_Evasive/_Scared/_Initial` -> `RunFwd_untitled`; `SprintFwdB`, `SprintFwd_Initial/_BankL/_BankR` -> `SprintFwd_untitled`; `RunToIdleL`, `SprintToIdle`, `SprintToIdleL` -> `RunToIdle_untitled`; `IdleToSprint*` -> `IdleToRun*`; `SprintBwd`, `RunBwd`, `WalkBwd` -> `IdleBase_untitled`; `LookUp/Down/Left/Right` -> `_PLACEHOLDER_PLEASE_DELETE_WHEN_NOT_ALIASED_Additive__untitled`; `RunFwd_/WalkFwd_RandomAdditiveAnim_A/_B` -> `xx_OneFrameAdditive_xx_untitled`; all names end in `_untitled`). Note: there is no backwards walk/run clip (aliased to the idle), and no `Falling_Controlled_Up90/Down90` in this set.

NumFrames is not a constant frame rate (e.g. 3.000 s / 45 and 0.267 s / 9): use `SequenceLength` for timing.

How found: `grep 'GenMale_UA_Locomotion_AnimSet' exports_index.tsv`; `pkg.py props DLCA_HUB_P.xxx 'GenMale_UA_Locomotion_AnimSet$' --depth 2`; `pkg.py props DLCA_HUB_P.xxx 'GenMale_UA_Locomotion_AnimSet\.MorphemeAnimSequence' --depth 1`.

### 3. Survey method and rig groups

Every AnimSet / MorphemeAnimSet export in the export index was read once (1,039 unique set paths: 967 MorphemeAnimSet, 72 AnimSet; 4,367 unique clips; 0 read errors). The clip count of a set is the same in every package that exports it (no per-package stripping), so one read per set is valid. `Sequences` always equals the set's child sequence exports.

| RigID | Bones | Sets | In hub | What (first bones) |
|---|---|---|---|---|
| -932567970 | 69 | 403 | 52 | generic human: `GenMale*`, `GenFemale*`, `GenChild*`, scene sets (Scene_Root, GenMaleRoot, TrajectoryBone) - all 403 have the identical TrackBoneNames list |
| -1846656293 | 136 | 179 | 51 | Elizabeth (Scene_Root, GenericHumanRoot, ... DressBone) - other rig |
| -1780269522 | 45 | 110 | 29 | first-person player hands (Scene_Root, Particle_View_01, PlayerHandsChest) - other rig |
| 231803985 | 69 | 18 | 0 | Handyman (Scene_Root, HandyRoot) - same bone COUNT, other names |
| 770183515 | 55 | 15 | 2 | Patriot |
| 389430629 | 97 | 11 | 0 | Siren / Songbird_Skyline |
| -1246745515 | 11 | 3 | 2 | the Sky-Hook tool mesh (`SkyHook_AnimSets.SkyLineHook_AnimSet`: SpinUp / SpinLoop / SpinDown) |
| 1723907855 | 67 | 1 | 0 | `GenMale_Unarmed_ST_Animations.GenMale_UA_ST_Exercise_AnimSet` - GenMale name but other rig |
| (no RigID) | 79 | 12 | 1 | body+face "chump" rig (GenMaleRoot first, no Scene_Root): `Chump_FaceAnimation.Face_Animation_AS` (the one in the hub), `Chump_FaceAnimation.GenFemale_FaceEmote_AS`, and 10 `*CHUMPONLY` scene sets, some with GenMale names (`GenMale_Unarmed_ST_Animations.GenMale_UA_EatCottonCandy_MALECHUMPONLY`, `GenMale_UA_Smoking_MALECHUMPONLY`, `GenMale_UA_EatPopcorn_MALECHUMPONLY`) - other rig, dangerous |
| (no RigID) | 90 / 92 | 3 / 3 | 0 | `Fink_DaisyDeath.DaisyDeath_Daisy_FullBody`, `Fink_DaisyIntro.DaisyIntro_Daisy`, `Lighthouse_Basin.Lighthouse_Basin_Booker` (90); `Church_ComstockDead.ComstockDeadLoop_FullBody`, `Church_MeetComstock.MeetComstock_FullBodyComstock`, `TownCenter_ComstockProjection.CP_FullBodyComstock` (92) (body+face) |
| (no RigID) | 69 | 1 | 0 | `Silence_Animations.Silence_ChumpTurret_AS` (AlphaSilenceRoot, TrajectoryBone, RFoot_IKTarget) - same bone COUNT as the generic human, other names |
| (no RigID) | 129 | 17 | 0 | Songbird scene / attack sets (SongbirdRoot) |
| (no RigID) | 68 | 7 | 1 | `GenericStandingClump_Anims.*`, `SP_TownCenter_Animations.LotteryClumpStanding_A_Anims` (crowd clump rig) |
| (no RigID) | 2 | 85 + 14 AnimSet | 3 | mostly camera sets (80 of the 85 Morpheme ones have Cam in the name; bones CameraDirect, CameraOffset), incl. `PlayerCameraANIM.PlayerCamera_BaseAnimSet` (class AnimSet); the rest are 2-bone prop rigs (e.g. `Door_OFB.Door_OFB_RIG_Anims`) |

There is no third-person Booker / player locomotion, skyline or jump set. The only body sets with Booker / Player in the name are one-clip campaign scene sets: `Lighthouse_Basin.Lighthouse_Basin_Booker` (MorphemeAnimSet, no RigID, 90 bones, clip `Booker_Basin_untitled` 8.333 s; S_Light_Geo only), `Lighthouse_Lighthouse.Booker_AnimSet` (class AnimSet, 90 bones, clip `Lighthouse_Booker`; S_Light_Capsule only), and on the generic rig (RigID -932567970, 69 bones) `LuteceTower_Inf_NonRaptureLH.Booker_NonRaptureLH` (`Book_NonRaptureLHalt2_untitled` 35.0 s; S_Lut_LighthouseInf2_Geo only) and `Lighthouse_Boat.Lighthouse_Boat_PlayerLegs` (`PlayerLegs_Idle_untitled` 0.333 s; S_Light_Boat, S_Light_Capsule, S_Lut_Boat_Geo). None is in any DLCA package. The other player sets are the first-person hands (`Player_Hand_ANIMS.Player_Hand_Zipline_AnimSet`, `Pistol_Hand_ANIMS.Pistol_Hand_Zipline_AnimSet`, `Player_Hand_ANIMS.Player_Hand_Skyhook_Finishers_AnimSet`; RigID -1780269522, 45 bones) and the camera sets. Elizabeth has her own full skyline set `Elizabeth_Animations.GenLiz_SkyLine_AnimSet` (RigID -1846656293, 136 bones, ReferenceRigIndex 1; 37 clips; it has the full-body `TBar_FastRidingIdle_untitled` / `TBar_SlowRidingIdle_untitled` (1.000 s each) that the GenMale set lacks; loaded in the hub) - other rig, do not use.

Also loaded in the hub and NOT usable (class AnimSet, not Morpheme): `Chump_FaceAnimation.GenMale_FaceEmote_unreal_AS` (86 bones), `Chump_FaceAnimation.GenFemale_FaceEmote_unreal_AS` (71), `MurderOfCrows.MOC_ANIMSET`, `MurderOfCrows.MOC_AI_ANIMSET`, `Vendo.Vendo_Base_AnimSet`.

How found: scratch scripts `p1d_clips\idx.py` (index -> sets), `scan.py` (reads every set + child sequences through `pkg.Package.props`), `an1.py`..`an4.py`; results cached in `p1d_clips\sets_data.json`. Hub list: `grep -E ' (MorphemeAnimSet|AnimSet) ' ObjectDump.txt`.

### 4. Same-rig sets with skyline / jump / fall / land clips

All sets below: class MorphemeAnimSet, `RigID = -932567970`, `ReferenceRigIndex = 0`, TrackBoneNames identical (69/69, same order) to the locomotion set. Searched set names, SequenceName values and aliases for: sky, SL_, tbar, hook, hang, jump, fall, land, air, launch, rail, dismount, mount, leap, zip, freight, drop, vault, mantle, climb, hover, float, swing, dangle.

Where exported (package#export index; "base" = number of XGame\CookedPCConsole_FR packages):

| Set | Clips | In hub ObjectDump | ZEP | BW | EMP | TWN | base |
|---|---|---|---|---|---|---|---|
| `GenMale_Unarmed_Animations.GenMale_UA_Locomotion_AnimSet` | 76 | yes (HUB_P#9577) | ZEP_P#12672 | BW_P#11753 | EMP_P#7656 | TWN_P#7634 | 23 |
| `GenMale_Unarmed_Animations.GenMale_UA_SkyLine_AnimSet` | 34 | yes (HUB_P#9578) | ZEP_P#12674 | BW_P#11754 | EMP_P#7657 | TWN_P#7635 | 22 |
| `GenMale_Base_Animations.GenMale_Skyline_SA_AnimSet` | 2 | yes (HUB_P#9563) | ZEP_P#12621 | BW_P#11705 | EMP_P#7652 | TWN_P#7630 | 22 |
| `GenMale_Unarmed_Animations.GenMale_UA_SkyLine_Deaths_AnimSet` | 1 | yes (HUB_P#9579) | ZEP_P#12675 | BW_P#11755 | EMP_P#7658 | TWN_P#7636 | 22 |
| `GenMale_Base_Animations.GenMale_Skyhook_Finishers_AnimSet` | 7 | yes (HUB_P#9562) | ZEP_P#12619 | BW_P#11703 | EMP_P#7651 | TWN_P#7629 | 22 |
| `GenMale_Unarmed_Animations.GenMale_UA_Flinches_AnimSet` | 3 | yes (HUB_P#9575) | ZEP_P#12670 | BW_P#11751 | EMP_P#7654 | TWN_P#7632 | 22 |
| `GenMale_Base_Animations.GenMale_Deaths_AnimSet` | 44 | yes (HUB_P#9559) | ZEP_P#12616 | BW_P#11700 | EMP_P#7649 | TWN_P#7627 | 22 |
| `GenMale_Melee_Animations.GenMale_ME_Locomotion_AnimSet` | 85 | yes (HUB_P#9566) | ZEP_P#12644 | BW_P#11727 | EMP_Game#4637 | TWN_Game#2796 | 40 |
| `GenMale_Base_Animations.GenMale_Reactions_Animset` | 25 | yes (HUB_P#9561) | ZEP_P#12618 | BW_P#11702 | EMP_Game#4613 (+Brg8Corpse, Brg9Corpse, Brg10Corpse, Brg11) | TWN_Game#2773 (+Barge_A_Nar) | 59 |
| `GenMale_Base_Animations.GenMale_Skyhook_Finishers_Female_AnimSet` | 6 | no | ZEP_P#12620 | BW_P#11704 | EMP_Game#4614 | TWN_Game#2774 | 33 |
| `GenMale_DevilsKiss_animations.GenMale_DK_Locomotion_AnimSet` | 6 | no | ZEP_P#12624 | BW_P#11707 | EMP_Game#4617 | TWN_Game#2777 | 12 |
| `GenMale_MachineGun_Animations.GenMale_MG_Evasive_AnimSet` | 41 | no | ZEP_P#12631 | BW_P#11714 | EMP_Game#4624 (+Brg corpses, Brg11) | TWN_Game#2784 (+Barge_A_Nar) | 57 |
| `GenMale_MachineGun_Animations.GenMale_MG_Locomotion_AnimSet` | 80 | no | ZEP_P#12635 | BW_P#11718 | EMP_Game#4628 (+Brg) | TWN_Game#2787 (+Barge_A_Nar) | 57 |
| `GenMale_MachineGun_Animations.GenMale_MG_Weapon_AnimSet` | 7 | no | ZEP_P#12641 | BW_P#11724 | EMP_Game#4634 (+Brg) | TWN_Game#2793 (+Barge_A_Nar) | 56 |
| `GenMale_Unarmed_Animations.GenMale_UA_Deaths_AnimSet` | 24 | no | ZEP_P#12669 | - | - | TWN_Geo_Hotel#1299 | 56 |
| `TownCenter_Fair_SkyHookCop.SkyHook_Cop` | 4 | no | - | - | - | - | 1 (S_TWN_FairStreet_Nar#192) campaign only |
| `LuteceTower_Exchange.LuteceTower_Exchange_GenMale` | 9 | no | - | - | - | - | 2, campaign only |
| `GenMale_Refugee_Animations.GenMale_UA_CarryBox_AnimSet` | 4 | no | - | - | - | - | 1, campaign only |

Availability reading: "hub yes" = object present in the hub's ObjectDump.txt. A set in `DLCA_<ARENA>_P` is in that arena's persistent package (always loaded there, inferred); a set only in `DLCA_EMP_Game` / `DLCA_TWN_Game` comes with that streamed sub-level (loaded during play, inferred). No DLCA package other than HUB / ZEP / BW / EMP / TWN ones exports any of these sets (DLCA_Master_P exports none).

Why the first seven sets are everywhere (the references below are read directly; "everywhere because of them" is inferred). Five of the seven (Locomotion, SkyLine, Skyline_SA, Skyhook_Finishers, Flinches) are on the human AI pawn's mesh component; the other two come through hit-animation selectors: `GenMale_UA_SkyLine_Deaths_AnimSet` is `AnimSets` of `Arc_XAnimation.XHitAnimationSelection_GenHuman_Skyline_Death` (class XHitAnimationSelection; DLCA_HUB_P#47341; it is `TBarDeathAnimationSelector` of `Arc_XAIBase.XAI_HumanBase_Pawn` and of `Arc_XAIMelee.GenHuman_Melee_MetalRod_TPModel`), and `GenMale_Base_Animations.GenMale_Deaths_AnimSet` is `AnimSets` of `Arc_XAnimation.XHitAnimationSelection_GenHuman_Base_Death` (#51; `..._Unarmed_Death` #47342 also uses its clips). Other references in DLCA_HUB_P: `Arc_XAIBase.XAI_BetaBase_JumpSelector` (XJumpSelector, #47372) `AnimSets = [GenMale_UA_Locomotion_AnimSet]`; `Arc_XAIMelee.GenHuman_Melee_MetalRod_TPModel` (XWeaponModelThirdPerson, #586) `OwnerAnimSets = [0] GenMale_UA_Crouch_AnimSet, [1] GenMale_ME_HitEffects_AnimSet, [2] GenMale_ME_Locomotion_AnimSet, [3] GenMale_UA_SkyLine_AnimSet, [4] GenMale_ME_States_AnimSet, [5] GenMale_ME_Weapon_AnimSet, [6] GenMale_ME_Suicide_AnimSet` (an armed AI keeps the unarmed skyline set). In DLCA_ZEP_P, `GenMale_UA_SkyLine_AnimSet` is also on `Arc_XAIDKBeta.DKBeta_Pawn`, `Arc_XAIPistol.XAI_PistolBeta_Pawn`, `Arc_XAIShotgun.XAI_ShotgunBeta_Pawn`, `Arc_XAISniper.XAI_Sniper_Pawn` (`.SkeletalMeshComponent0`) and `Arc_XAIMoCMan.MoCMan_Weapon_Melee_TPModel`.

The mesh component: `Arc_XAIBase.XAI_HumanBase_Pawn.SkeletalMeshComponent0` (class XSkeletalMeshComponent, archetype `Arc_XBasePawns.XBaseHuman.SkeletalMeshComponent0`; DLCA_HUB_P#128) has `StartingMorphemeAnimSetName = GenMale`, `AnimTreeTemplate = GenCharacters_Network.GenCharacters_Network`, `PhysicsAsset = Gen_PhysicsAssets.GenMale_PhysicsAsset`, `Translation = (X=0, Y=0, Z=-138)` and
`AnimSets = [0] GenMale_Base_Animations.GenMale_Base_AnimSet, [1] GenMale_Unarmed_Animations.GenMale_UA_Crouch_AnimSet, [2] ...GenMale_UA_HitEffects_AnimSet, [3] ...GenMale_UA_SkyLine_AnimSet, [4] ...GenMale_UA_States_AnimSet, [5] ...GenMale_UA_Locomotion_AnimSet, [6] ...GenMale_UA_Flinches_AnimSet, [7] GenMale_Base_Animations.GenMale_Skyline_SA_AnimSet, [8] GenMale_Base_Animations.GenMale_Skyhook_Finishers_AnimSet`.

How found: `p1d_clips\an4.py`; `pkg.py props DLCA_HUB_P.xxx 'Arc_XAIBase\.XAI_HumanBase_Pawn\.SkeletalMeshComponent0$' --depth 3`; `python -I p1a_liz_toss\refs.py DLCA_HUB_P.xxx '(?m)(GenMale_UA_SkyLine_AnimSet|GenMale_UA_Locomotion_AnimSet|GenMale_Skyline_SA_AnimSet|GenMale_UA_Flinches_AnimSet|GenMale_Skyhook_Finishers_AnimSet|GenMale_ME_Locomotion_AnimSet)\]?$' 'AnimSequence_'` (note `(?m)`: without it a set that is not the last array element is missed), same with `'GenMale_UA_SkyLine_Deaths_AnimSet|GenMale_Base_Animations\.GenMale_Deaths_AnimSet'`, and on DLCA_ZEP_P.xxx.

#### 4.1 `GenMale_Unarmed_Animations.GenMale_UA_SkyLine_AnimSet` (all 34 clips)

`UseTranslationBoneNames = [GenericHumanPelvis, TrajectoryBone, L_Grip, R_Grip]`. One alias: `TBar_Mount_Jump_untitled -> TBar_JumpToMount_Far_untitled`. Object = export name under the set (same in every package). Numbers are read directly; the meaning in the Notes column is inferred from the clip names unless it quotes a property.

| SequenceName | Object | SequenceLength | NumFrames | Notes |
|---|---|---|---|---|
| Tbar_StoppedIdle_untitled | MorphemeAnimSequence_39 | 2.667 | 81 | full-body idle on the T-bar; only non-additive T-bar loop |
| TBar_AdditiveSlowRidingIdle_untitled | MorphemeAnimSequence_37 | 4.333 | 131 | bIsAdditive = True |
| TBar_AdditiveFastRidingIdle_untitled | MorphemeAnimSequence_38 | 4.033 | 122 | bIsAdditive = True |
| Tbar_Lean_Poses_untitled | MorphemeAnimSequence_11 | 0.267 | 9 | pose strip (9 frames), not a loop (inferred from name/length) |
| Tbar_Aim_Poses_untitled | MorphemeAnimSequence_9 | 0.267 | 9 | pose strip, not a loop (inferred) |
| TBar_MountClose_Fwd_untitled | MorphemeAnimSequence_30 | 0.733 | 23 | root motion (ExtractedMotion.TranslationTotal) X=88.1, Y=-0.8, Z=129.6 (climbs); 2 notifies |
| TBar_MountFar_Fwd_untitled | MorphemeAnimSequence_31 | 0.667 | 21 | root motion X=460.6, Z=100; 2 notifies |
| TBar_LowMountClose_Fwd_untitled | MorphemeAnimSequence_28 | 0.667 | 21 | root motion X=63 |
| TBar_LowMountFar_Fwd_untitled | MorphemeAnimSequence_29 | 0.667 | 21 | root motion X=460.6; 1 notify |
| TBar_JumpToMount_Close_untitled | MorphemeAnimSequence_5 | 0.833 | 26 | 1 notify |
| TBar_JumpToMount_Far_untitled | MorphemeAnimSequence_13 | 0.367 | 12 | alias target of TBar_Mount_Jump_untitled |
| TBar_LatchAndSwing_Light_untitled | MorphemeAnimSequence_27 | 1.067 | 33 | landing on the rail, light |
| TBar_LatchAndSwing_Hard_untitled | MorphemeAnimSequence_26 | 2.400 | 73 | landing on the rail, hard |
| TBar_DismountBase_untitled | MorphemeAnimSequence_21 | 0.467 | 15 | |
| TBar_DismountAccel_untitled | MorphemeAnimSequence_20 | 1.000 | 31 | |
| TBar_DismountDecel_untitled | MorphemeAnimSequence_22 | 0.500 | 16 | |
| GroundToTBar_Fall_Controlled_Base_untitled | MorphemeAnimSequence_14 | 3.000 | 91 | air loop while jumping ground -> rail |
| GroundToTBar_Fall_Controlled_Up45_untitled | MorphemeAnimSequence_17 | 3.000 | 91 | |
| GroundToTBar_Fall_Controlled_Up90_untitled | MorphemeAnimSequence_18 | 3.000 | 91 | |
| GroundToTBar_Fall_Controlled_Down45_untitled | MorphemeAnimSequence_15 | 3.000 | 91 | |
| GroundToTBar_Fall_Controlled_Down90_untitled | MorphemeAnimSequence_16 | 3.000 | 91 | |
| TBarToTBar_Fall_Controlled_Base_untitled | MorphemeAnimSequence_1 | 3.333 | 101 | air loop rail -> rail / rail -> hook |
| TBarToTBar_Fall_Controlled_Up45_untitled | MorphemeAnimSequence_4 | 3.333 | 101 | |
| TBarToTBar_Fall_Controlled_Up90_untitled | MorphemeAnimSequence_10 | 3.333 | 101 | |
| TBarToTBar_Fall_Controlled_Down45_untitled | MorphemeAnimSequence_2 | 3.333 | 101 | |
| TBarToTBar_Fall_Controlled_Down90_untitled | MorphemeAnimSequence_3 | 3.333 | 101 | |
| TBarToTBar_Fall_Controlled_Close_Base_untitled | MorphemeAnimSequence_19 | 0.800 | 25 | short hop |
| TBarToTBar_Fall_Controlled_Close_Up45_untitled | MorphemeAnimSequence_35 | 0.800 | 25 | |
| TBarToTBar_Fall_Controlled_Close_Up90_untitled | MorphemeAnimSequence_36 | 0.800 | 25 | |
| TBarToTBar_Fall_Controlled_Close_Down45_untitled | MorphemeAnimSequence_33 | 0.800 | 25 | |
| TBarToTBar_Fall_Controlled_Close_Down90_untitled | MorphemeAnimSequence_34 | 0.800 | 25 | |
| Tbar_Immelman_Start_untitled | MorphemeAnimSequence_7 | 0.567 | 18 | reverse direction on the rail |
| TBar_Immelman_InAir_untitled | MorphemeAnimSequence_6 | 1.233 | 38 | root motion Y=210.6 |
| Tbar_Immelman_End_untitled | MorphemeAnimSequence_0 | 0.933 | 29 | |

Note the mixed spelling: `TBar_` and `Tbar_` both occur (FName compare is case-insensitive in UE3, but copy the names exactly). Where the clip puts the body relative to the rail (root at feet or at the hook) is compiled Morpheme data: not readable statically.

#### 4.2 Other same-rig clips that matched

| Set | SequenceName | Length s | NumFrames | Notes |
|---|---|---|---|---|
| GenMale_UA_Locomotion_AnimSet | Leap_Intro_Fwd_untitled | 0.267 | 9 | jump wind-up (also _L90, _R90 0.267/9; _L180, _R180 0.400/12) |
| GenMale_UA_Locomotion_AnimSet | Leap_Takeoff_Fwd_untitled | 0.167 | 6 | 1 notify |
| GenMale_UA_Locomotion_AnimSet | Leap_untitled | 0.467 | 15 | in-air part of the leap |
| GenMale_UA_Locomotion_AnimSet | Leap_Recovery_Fwd_untitled | 0.300 | 10 | (also _L90, _R90 0.933/14) |
| GenMale_UA_Locomotion_AnimSet | Falling_untitled | 2.667 | 40 | uncontrolled fall loop |
| GenMale_UA_Locomotion_AnimSet | Falling_Controlled_Base_untitled | 3.000 | 45 | controlled fall loop; alias Falling_Controlled_Down45_untitled points here |
| GenMale_UA_Locomotion_AnimSet | Falling_Controlled_Up45_untitled | 3.000 | 45 | |
| GenMale_UA_Locomotion_AnimSet | LandMedium_untitled | 0.267 | 9 | 1 notify |
| GenMale_UA_Locomotion_AnimSet | LandHard_untitled | 0.267 | 9 | 1 notify |
| GenMale_UA_Locomotion_AnimSet | LandLight_untitled | 0.400 | 6 | bIsAdditive = True: do not play as base |
| GenMale_ME_Locomotion_AnimSet | Falling_untitled | 0.833 | 12 | melee-weapon stance |
| GenMale_ME_Locomotion_AnimSet | LandMedium_untitled | 0.667 | 10 | longer land than the UA one |
| GenMale_ME_Locomotion_AnimSet | LandHard_untitled | 1.000 | 15 | longer land than the UA one |
| GenMale_ME_Locomotion_AnimSet | Leap_Recovery_Fwd_untitled | 0.300 | 10 | |
| GenMale_MG_Locomotion_AnimSet | Leap_Recovery_Fwd_untitled | 0.300 | 10 | machine-gun stance; not in hub |
| GenMale_DK_Locomotion_AnimSet | JumpFwd_untitled | 0.800 | 25 | fireman jump; not in hub |
| GenMale_MG_Evasive_AnimSet | Dodge_JumpFWD_short1_untitled / Dodge_JumpFWD_short2_untitled / Dodge_JumpBWD_short1_untitled | 0.567 / 0.733 / 0.733 | 8 / 11 / 11 | dodges with gun; not in hub |
| GenMale_MG_Weapon_AnimSet | TBar_Fire_untitled | 0.133 | 4 | bIsAdditive = True (firing while riding) |
| GenMale_RPG_Weapon_AnimSet | alias TBar_Fire_untitled -> _PLACEHOLDER_PLEASE_DELETE_WHEN_NOT_ALIASED__untitled | | | |
| GenMale_SN_Weapon_AnimSet | alias TBar_Fire_untitled -> Fire_untitled | | | |
| GenMale_Skyline_SA_AnimSet | SA_SkylineMeleeGrab_untitled | 1.067 | 16 | skyline melee victim |
| GenMale_Skyline_SA_AnimSet | Skyline_LLMelee_NeckSnap_untitled | 1.000 | 15 | skyline melee victim |
| GenMale_UA_SkyLine_Deaths_AnimSet | Tbar_DeathB_Chest_SpinR_untitled | 0.800 | 12 | death on the rail |
| GenMale_UA_Flinches_AnimSet | TbarToGroundMelee_Reaction_untitled | 3.000 | 91 | victim of a skyline strike |
| GenMale_Deaths_AnimSet | Death_TbarToGroundMelee_untitled; Skyline_Melee_Death_F_untitled | 0.167; 0.533 | 6; 17 | deaths |
| GenMale_UA_Deaths_AnimSet | Skyline_Melee_Death_B_untitled; Skyline_Melee_Death_F_untitled | 1.500; 0.533 | 46; 17 | deaths; not in hub |
| GenMale_Skyhook_Finishers_AnimSet | Skyhook_Finish_BreakNeck / Chainsaw / DecapDrop / DecapSpin / FaceHit / GutLift / NeckHit `_untitled` | 4.600 / 3.800 / 4.167 / 4.333 / 2.500 / 3.800 / 4.333 | | execution victims (Female variant set aliases the same names) |
| GenMale_Reactions_Animset | `Reaction_*_Fall_*` (14 clips) | 1.3-3.0 | | knock-down falls on the ground, with root motion: not air falls |
| TownCenter_Fair_SkyHookCop.SkyHook_Cop | SkyHook_Cop_Idle_untitled; SkyHook_Cop_Loop_A / _B / _C_untitled | 3.000; 5.000 / 5.000 / 4.000 | 91; 151 / 151 / 121 | cop showing the hook; campaign only (S_TWN_FairStreet_Nar) |
| LuteceTower_Exchange_GenMale | Male_JumpAcross_untitled | 2.667 | 81 | scene clip; campaign only |

Sets that matched by name only and contain nothing useful: `Fink_DockWorkers.Fink_DockWorkers_DirectingCargo` (`GivingDirections_SkylineCargo_*`), `GenMale_UA_RailLean*_AnimSet`, `GenMale_UA_ST_BeachRail_AnimSet`, `GenMale_UA_StatueFalling*`, `GenMale_UA_PointingAtSky` (leaning on railings / watching; all campaign only except `GenMale_UA_RailLean_AnimSet` in the hub).

How found: `p1d_clips\an4.py` (output in `p1d_clips\an4.out`), `p1d_clips\an3.py <set path>...` for full clip lists.

#### 4.3 Game data that names these clips (added by the verifier)

All objects below are exported by DLCA_HUB_P and present in the hub ObjectDump.txt.

AI jump (read directly): `Arc_XAIBase.XAI_HumanBase_Pawn` (class XHuman, #88) has `JumpSelector = Arc_XAIBase.XAI_BetaBase_JumpSelector` (class XJumpSelector, #47372):

| Field (XJumpSpecification, entry [0] of `AvaliableJumpSpecifications`) | Value |
|---|---|
| JumpGravityScale / MinDistanceForJump / MaxDistanceForJump | 1 / 500 / 1300 |
| JumpIntroSequenceNameFwd / L90 / R90 / L180 / R180 | `Leap_Intro_Fwd_untitled` / `Leap_Intro_L90_untitled` / `Leap_Intro_R90_untitled` / `Leap_Intro_L180_untitled` / `Leap_Intro_R180_untitled` |
| JumpTakeoffSequenceName | `Leap_Takeoff_Fwd_untitled` |
| JumpSequenceName | `Leap_untitled` |
| JumpRecoverySequenceNameL90 / Fwd / R90 | `Leap_Recovery_Fwd_untitled` (all three) |
| (XJumpSelector) AnimSets | `[GenMale_Unarmed_Animations.GenMale_UA_Locomotion_AnimSet]` |

`Leap_Recovery_L90_untitled` / `_R90_untitled` exist in the set but this selector does not use them.

Morpheme network clip list (read directly; which node plays in which state is compiled Morpheme data, not readable): `GenCharacters_Network.GenCharacters_Network.XMorphemeSharedNetwork_3` (class XMorphemeSharedNetwork, #47953) has `NodeAnimIndices` (384 node ids) and `NodeAnimSequenceNameSets` (5 sets x 384 `NodeAnimSequenceNames`). Slots 274-332 are the only slots whose names match skyline / jump / fall / land, and they are identical in all 5 name sets:

| Slots | Clip names |
|---|---|
| 274-277 | `TBar_MountClose_Fwd`, `TBar_MountFar_Fwd`, `TBar_LowMountClose_Fwd`, `TBar_LowMountFar_Fwd` |
| 278-282 | `GroundToTBar_Fall_Controlled_` Up45, Base, Down45, Down90, Up90 |
| 283-292 | `TBarToTBar_Fall_Controlled_` Up45, Base, Down45, Down90, Up90, then `_Close_` Up45, Base, Down45, Down90, Up90 |
| 293-296 | `TBar_Immelman_InAir`, `TBar_LatchAndSwing_Light`, `TBar_LatchAndSwing_Hard`, `Tbar_Immelman_End` |
| 297-300 | `TBar_Fire` (x2), `TBar_Equip`, `InstantiateTBar_Base` |
| 301-318 | `Tbar_Lean_Poses` (9 slots), `Tbar_Aim_Poses` (9 slots): each 9-frame clip feeds 9 nodes, so these are pose strips (inferred) |
| 319-321 | `TBar_AdditiveSlowRidingIdle`, `TBar_AdditiveFastRidingIdle`, `Tbar_StoppedIdle` |
| 322-327 | `TBar_DismountBase`, `TBar_DismountDecel`, `TBar_DismountAccel`, `Tbar_Immelman_Start`, `TBar_JumpToMount_Close`, `TBar_JumpToMount_Far` |
| 328-332 | `Falling_Controlled_` Down90, Down45, Base, Up45, Up90 |

(all names end in `_untitled`). Findings: (1) every one of the 34 GenMale skyline clips is a network node clip; (2) the network asks for `TBar_Equip_untitled`, `InstantiateTBar_Base_untitled`, `Falling_Controlled_Up90_untitled` and `Falling_Controlled_Down90_untitled`, which no set on the generic-human rig has (they occur only in other rigs' sets, e.g. `Falling_Controlled_Down90_untitled` 1.667 s in `Elizabeth_Animations.GenLiz_Locomotion_AnimSet`, or as aliases there; what the GenMale network does with a missing clip is not readable statically); `TBar_Fire_untitled` is only in `GenMale_MG_Weapon_AnimSet` (additive); (3) `Leap_*`, `Land*` and `Falling_untitled` are not network node clips: they are played by name (the jump ones through the XJumpSelector above; land / fall path not found statically).

Network requests relevant to this section (`MorphemeRequests`, Name = Id): `rqEnterTBar` = 101, `rqFalling` = 107, `rqZipLineDismount` = 153, `rqZipLineRiding` = 154, `rqZipLineAttach` = 155, `rqZipLineBallisticJump` = 166, `rqTBarFire` = 167, `rqTBarBodyIdle` = 168, `rqTBarEquip` = 170, `rqInstantiateTBar` = 199 (95 requests in all).

Not for this rig: `Gen_ActionGraph.Gen_Human_FullBody.XAction_SkylineDenialJump_0` (class XAction_SkylineDenialJump, #32694) names `Leap_Tbar_Intro_{Fwd,L90,R90,L180,R180}_untitled`, `Leap_Tbar_Takeoff_untitled`, `Leap_Tbar_InAir_untitled`, `Leap_Tbar_Recovery_untitled`; those clips exist only in `Handyman_Animations.GenHandyMan_Locomotion_AnimSet` (RigID 231803985). The first-person player skyline clips named by `Arc_SkyLineFX.*` effects (`Zipline_GroundToTbarSprint_Quick_untitled`, `ZipLine_TbarToGroundLanding_Med_untitled`, ...) are hand-rig clips.

How found: `python -I p1a_liz_toss\refs.py DLCA_HUB_P.xxx '(?i)tbar|GenMale_UA_SkyLine|Falling_|Land(Hard|Medium|Light)|Leap_' '(?i)AnimSequence_|\.(GenMale|GenFemale|GenChild|GenLiz)[A-Za-z_]*Anim[sS]et$'`; `pkg.py props DLCA_HUB_P.xxx 'XAI_BetaBase_JumpSelector$' --depth 4`; `pkg.py props DLCA_HUB_P.xxx 'GenCharacters_Network\.GenCharacters_Network\.XMorphemeSharedNetwork_3$' --depth 3` (slot table saved as `verify_p1d_clips\v2\netnames.txt`, request list as `verify_p1d_clips\v2\requests.txt`); lookups of the missing names in `p1d_clips\sets_data.json`; `pkg.py props DLCA_BW_P.xxx 'GenHandyMan_Locomotion_AnimSet(\.MorphemeAnimSequence.*)?$' --depth 1`.

### 5. Ranked picks

All picks: class MorphemeAnimSet, RigID -932567970, TrackBoneNames identical; loaded in the hub and exported by all four arena `_P` packages unless noted.

| Use | Rank | Set path | SequenceName | Length s | Where loaded |
|---|---|---|---|---|---|
| Riding a skyline | 1 | GenMale_Unarmed_Animations.GenMale_UA_SkyLine_AnimSet | Tbar_StoppedIdle_untitled | 2.667 | hub + all arenas |
| | 2 | same | TBarToTBar_Fall_Controlled_Base_untitled (air pose between rails, inferred from name; fallback if the idle looks wrong) | 3.333 | hub + all arenas |
| | (layer) | same | TBar_AdditiveFastRidingIdle_untitled / TBar_AdditiveSlowRidingIdle_untitled - additive only, on top of rank 1 | 4.033 / 4.333 | hub + all arenas |
| Getting on the rail | 1 | same | TBar_LatchAndSwing_Light_untitled | 1.067 | hub + all arenas |
| | 2 | same | TBar_JumpToMount_Close_untitled / TBar_MountClose_Fwd_untitled | 0.833 / 0.733 | hub + all arenas |
| Leaving the rail | 1 | same | TBar_DismountBase_untitled | 0.467 | hub + all arenas |
| Hanging from a hook | 1 | same | Tbar_StoppedIdle_untitled (no dedicated hook-hang clip exists for this rig) | 2.667 | hub + all arenas |
| Jump (take-off) | 1 | GenMale_Unarmed_Animations.GenMale_UA_Locomotion_AnimSet | Leap_Takeoff_Fwd_untitled, then Leap_untitled (the game's own AI jump order is intro -> takeoff -> Leap -> recovery, read from `Arc_XAIBase.XAI_BetaBase_JumpSelector`, 4.3) | 0.167, 0.467 | hub + all arenas |
| | 2 | same | Leap_Intro_Fwd_untitled (intro before take-off; L90 / R90 / L180 / R180 variants by turn) | 0.267 | hub + all arenas |
| Jump recovery | 1 | same | Leap_Recovery_Fwd_untitled (the AI jump selector uses it for all three directions) | 0.300 | hub + all arenas |
| Jump towards a rail / hook | 1 | GenMale_Unarmed_Animations.GenMale_UA_SkyLine_AnimSet | GroundToTBar_Fall_Controlled_Base_untitled (Up45 / Up90 / Down45 / Down90 variants by pitch) | 3.000 | hub + all arenas |
| Fall loop | 1 | GenMale_Unarmed_Animations.GenMale_UA_Locomotion_AnimSet | Falling_Controlled_Base_untitled | 3.000 | hub + all arenas |
| | 2 | same | Falling_untitled (flailing, inferred) | 2.667 | hub + all arenas |
| Land | 1 | same | LandMedium_untitled | 0.267 | hub + all arenas |
| | 2 | same | LandHard_untitled | 0.267 | hub + all arenas |
| | 3 | GenMale_Melee_Animations.GenMale_ME_Locomotion_AnimSet | LandHard_untitled (1.000) / LandMedium_untitled (0.667) - longer, melee stance | | hub, ZEP_P, BW_P; EMP / TWN only with DLCA_EMP_Game / DLCA_TWN_Game |
| | never | GenMale_UA_Locomotion_AnimSet | LandLight_untitled | 0.400 | additive |

Which clip the game itself uses for each skyline state is decided inside the Morpheme network `GenCharacters_Network.GenCharacters_Network` (compiled): not readable statically; the "use" column for skyline / fall / land is by clip name (inferred). Read directly: the jump clips (XJumpSelector) and the list of T-bar clips the network can play (4.3: all 34 skyline clips are network node clips; `Leap_*` / `Land*` / `Falling_untitled` are not).

### 6. Do not use (other rig or additive)

- Other rig, loaded in the hub: `Chump_FaceAnimation.Face_Animation_AS` (MorphemeAnimSet, no RigID, 79 bones), `Chump_FaceAnimation.GenMale_FaceEmote_unreal_AS` / `GenFemale_FaceEmote_unreal_AS` (AnimSet), all `Elizabeth_Animations.*` incl. `GenLiz_SkyLine_AnimSet` (RigID -1846656293), all `*_Hand_*` sets incl. `Player_Hand_ANIMS.Player_Hand_Zipline_AnimSet` (RigID -1780269522), `SkyHook_AnimSets.SkyLineHook_AnimSet` / `Skyhook_Finishers_AnimSet` (RigID -1246745515, the hook tool), `Patriot_Unarmed_Animations.*` (RigID 770183515), `SP_TownCenter_Animations.LotteryClumpStanding_A_Anims` (68 bones).
- Other rig, not in hub but GenMale-like names or the same bone count: `GenMale_Unarmed_ST_Animations.GenMale_UA_ST_Exercise_AnimSet` (RigID 1723907855, 67 bones), `GenMale_Unarmed_ST_Animations.GenMale_UA_EatCottonCandy_MALECHUMPONLY` / `GenMale_UA_Smoking_MALECHUMPONLY` / `GenMale_UA_EatPopcorn_MALECHUMPONLY` (no RigID, 79 bones), Handyman sets (RigID 231803985, 69 bones), `Silence_Animations.Silence_ChumpTurret_AS` (no RigID, 69 bones). A bone-count check alone would pass the last two: compare the names.
- Additive clips inside good sets (bIsAdditive = True; play only as an additive layer): `TBar_AdditiveFastRidingIdle_untitled`, `TBar_AdditiveSlowRidingIdle_untitled`, `LandLight_untitled`, `LeanL_untitled`, `LeanR_untitled`, `xx_OneFrameAdditive_xx_untitled`, `_PLACEHOLDER_PLEASE_DELETE_WHEN_NOT_ALIASED_Additive__untitled`, `ZeroAdditive_untitled` (GenMale_Base_AnimSet), `HitB/F/L/R_ChestLight_untitled` (GenMale_UA_HitEffects_AnimSet), `ShockLoop_Additive_untitled` (GenMale_UA_States_AnimSet), `TBar_Fire_untitled` (GenMale_MG_Weapon_AnimSet).
- Placeholder clips: `_PLACEHOLDER_PLEASE_DELETE_WHEN_NOT_ALIASED__untitled` (alias target for missing clips; 1.000 s).
- Pose strips, not loops (inferred): `Tbar_Lean_Poses_untitled`, `Tbar_Aim_Poses_untitled` (0.267 s, 9 frames).

### 7. Verification notes (second pass)

- Re-read from the packages with `pkg.py props` (DLCA_HUB_P): both key sets, all 34 + 76 clip names / lengths / frames / additive flags, the SA set, the ME land clips, the pawn component's `AnimSets`. The skyline set in base `S_BW_P.xxx` (#6451) and the locomotion set in `DLCA_TWN_P.xxx` are property-identical to the hub copies. ClassDump offsets, ObjectDump presence (34 skyline sequences, 165 set objects incl. 2 class defaults) and export-index package lists re-checked.
- The 403-set / rig-group statistics were recomputed from the first pass's cached read of all 1,039 sets (`p1d_clips\sets_data.json`), not from a second full package scan.
- `RateScale` is serialized in none of the 4,367 clips (class default applies).
- Not found statically: which package first brings `GenMale_ME_Locomotion_AnimSet` into memory in the EMP / TWN arenas (only `DLCA_EMP_Game` / `DLCA_TWN_Game` export it); whether those sub-levels are always streamed in is a run-time fact.

### 8. Verification notes (third pass, adversarial)

- Re-ran the tools for: ClassDump offsets of every field in section 1 (all correct), parent chains (`pkg.py class`), locomotion / skyline / SA set props and all 76 + 34 + 2 clips from DLCA_HUB_P (names, lengths, frames, additive flags, notifies, root motion: all correct), skyline clips in base `S_BW_P.xxx` (identical), all export-index rows and package counts of the section 4 table (all correct), hub ObjectDump presence of every set named in sections 4 and 6 (correct), the pawn component's `AnimSets` (correct), the clips of the ME / MG / DK / Deaths / Flinches / Finishers / Reactions sets from DLCA_ZEP_P (correct), `Engine.Default__MorphemeAnimSet` from `Engine.xxx` (correct), the rig-group table counts and hub counts (recomputed from the cache plus the hub ObjectDump: correct), the Booker / player-named sets (correct).
- Fixed: the alias breakdown (14 mirror `*ToIdle*_Turn*` aliases plus 4 `TurnInPlace*_3Step` aliases, not 18 mirror aliases); the "first seven sets" explanation (only 5 of them are on the pawn mesh component; SkyLine_Deaths / Deaths come through `XHitAnimationSelection` archetypes) and the claim that only that component refers to the sets (the jump selector and the melee weapon model refer to them too: the first pass's regex missed non-last array elements); the `_untitled` and "-1 at run time" statements were narrowed.
- Added: 4.3 (AI jump selector clip names, the network's T-bar clip slots and requests, Handyman-only `Leap_Tbar_*`), and the offsets of the referring fields in section 1.
- Not found statically: how the land / fall clips are chosen by the game (no archetype found that names `Land*` or `Falling_untitled`; they are not network node clips).

---

## Appendix: functions the 0.10.0 source calls by name

Every `"Pkg.Class.Function"` string in `src/` of 0.10.0 (3669369), looked up in the script packages. Native index 0 means callable through ProcessEvent (`call::Invoke`); a numbered native is refused by `call.cpp` (it reads its parameters from the bytecode stream). How found: `python -I tools/recon/pkg.py func <Class.Function>`.

| Function | Native index | Flags | Kind |
|---|---|---|---|
| `Float Object.Abs(Float A)` | 186 | Final, Native, Static, Public | numbered native: NOT callable via ProcessEvent |
| `Bool Actor.Destroy()` | 279 | Final, Native, Public | numbered native: NOT callable via ProcessEvent |
| `Bool Actor.IsBasedOn(Object<Actor> TestActor)` | 0 | Final, Native, Public | unnumbered native |
| `Actor.SetCollisionType(Byte<ECollisionType> NewCollisionType)` | 0 | Final, Native, Public | unnumbered native |
| `Actor.SetHidden(Bool bNewHidden)` | 0 | Native, Public | unnumbered native |
| `Actor.SetTickIsDisabled(Bool bInDisabled)` | 0 | Final, Native, Public | unnumbered native |
| `Object<Actor> Actor.Spawn(Class<Class> SpawnClass, optional Object<Actor> SpawnOwner, optional Name SpawnTag, optional Struct<Vector> SpawnLocation, optional Struct<Rotator> SpawnRotation, optional Object<Actor> ActorTemplate, optional Bool bNoCollisionFail, optional Int FloatingSectionIndex)` | 0 | Final, Native, HasOptionalParms, Public | unnumbered native |
| `Struct<XFloatingPosition> Actor.XGetFloatingLocation()` | 0 | Final, Native, Public | unnumbered native |
| `Struct<XFloatingRotator> Actor.XGetFloatingRotation()` | 0 | Final, Native, Public | unnumbered native |
| `Struct<Vector> Actor.XGetLocalLocation()` | 0 | Final, Simulated, Native, Public | unnumbered native |
| `Struct<Vector> Actor.XGetWorldLocation()` | 0 | Final, Native, Public | unnumbered native |
| `Bool Actor.XSetFloatingLocationAndMoveActor(Struct<XFloatingPosition> NewLocation)` | 0 | Final, Native, Public | unnumbered native |
| `Bool Actor.XSetFloatingRotationAndMoveActor(Struct<XFloatingRotator> NewRotation)` | 0 | Final, Native, Public | unnumbered native |
| `AnimNodeSequence.PlayAnim(optional Bool bLoop, optional Float InRate, optional Float StartTime)` | 0 | Native, HasOptionalParms, Public | unnumbered native |
| `AnimNodeSequence.SetAnim(Name Sequence)` | 0 | Native, Public | unnumbered native |
| `AnimNodeSequence.SetRootBoneAxisOption(optional Byte<ERootBoneAxis> AxisX, optional Byte<ERootBoneAxis> AxisY, optional Byte<ERootBoneAxis> AxisZ)` | 0 | Final, Native, HasOptionalParms, Public | unnumbered native |
| `EmitterSpawnable.SetTemplate(Object<ParticleSystem> NewTemplate, optional Bool bDestroyOnFinish)` | 0 | Simulated, Native, Event, HasOptionalParms, Public | unnumbered native |
| `Str PlayerController.ConsoleCommand(Str Command, optional Bool bWriteToLog)` | 0 | Native, HasOptionalParms, Public | unnumbered native |
| `Bool PlayerController.IsLocalPlayerController()` | 0 | Native, Public | unnumbered native |
| `PrimitiveComponent.SetTraceBlocking(Bool NewBlockZeroExtent, Bool NewBlockNonZeroExtent)` | 0 | Final, Native, Public | unnumbered native |
| `SequenceOp.ForceActivateInput(Int InputIdx)` | 0 | Final, Native, Public | unnumbered native |
| `Object<AnimNode> SkeletalMeshComponent.FindAnimNode(Name InNodeName)` | 0 | Final, Native, Public | unnumbered native |
| `Struct<Vector> SkeletalMeshComponent.GetBoneLocation(Name BoneName, optional Int Space)` | 0 | Final, Native, HasOptionalParms, Public | unnumbered native |
| `Name SkeletalMeshComponent.GetBoneName(Int BoneIndex)` | 0 | Final, Native, Public | unnumbered native |
| `Struct<Quat> SkeletalMeshComponent.GetBoneQuaternion(Name BoneName, optional Int Space)` | 0 | Final, Native, HasOptionalParms, Public | unnumbered native |
| `Object<SkeletalMeshSocket> SkeletalMeshComponent.GetSocketByName(Name InSocketName)` | 0 | Final, Native, Public | unnumbered native |
| `SkeletalMeshComponent.SetSkeletalMesh(Object<SkeletalMesh> NewMesh, optional Bool bKeepSpaceBases)` | 0 | Final, Simulated, Native, HasOptionalParms, Public | unnumbered native |
| `XGameInfo.Killed(Object<Controller> Killer, Object<Controller> KilledPlayer, Object<Pawn> KilledPawn, Object<DamageType> DamageType)` | 0 | Defined, Public | script, 130 bytes |
| `XPawn.FreezePawn(Bool bEnabled)` | 0 | Final, Native, Public | unnumbered native |
| `XPawn.XKilledBy(Object<Pawn> EventInstigator)` | 0 | Native, Public | unnumbered native |
| `XPlayerController.StartUsingButtonUseTarget()` | 0 | Final, Exec, Native, Public | unnumbered native |
| `XPlayerController.StopUsingButtonUseTarget()` | 0 | Final, Exec, Native, Public | unnumbered native |

Notes: `Actor.SetHidden` (used by the 0.9.3 stand-in) is an unnumbered native and not Final, so it is callable (one of the open points of docs/verify_0.9.3.md, answered statically) and may be overridden by subclasses. `XGameInfo.Killed` is a script function, so the ProcessEvent hook on it sees every call made through script. `Object.Abs` and `Actor.Destroy` are numbered natives (186, 279): the mod uses them only to test that `call.cpp` refuses numbered natives. `XPlayerController.Start/StopUsingButtonUseTarget` are Exec unnumbered natives.

---

## Open points

Everything the parts and their verifiers left unresolved, one line each. Most need one live read with `tools/recon/live.py` or one ProcessEvent log.

**1a Elizabeth**
- Which archetype `XHuman_1.ObjectArchetype` names at run time (inferred `Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia`; only the Base, Adult and Adult_6Emporia pawn archetypes are loaded in the hub).
- Whether `XWorldInfo.ActiveElizabethPawn` / `ActiveElizabethController` (+0x0778 / +0x077C) are filled at run time (Transient, set natively).
- Run-time values of her `XPawn.XHealth` / `XHealthMax`, `InvulnerableState` and of `XWorldInfo.CurrentElizabethAbilities`.
- Whether `XPawn.InvulnerableState` is a `1 << EInvulnerableFlag` bit mask (native code).
- Whether `SeqAct_ToggleGodMode` on `XSeqVar_Elizabeth` also reaches `Controller.OnToggleGodMode` (`Controller.bGodMode`, +0x020C) on her controller.
- What the native `XPatternUObjectSet_ElizabethPawns`, `XPatternPredicateObj_IsAnElizabeth`, `XSeqVar_Elizabeth` and `XSeqVar_ElizabethIsActive` test.
- Member offsets inside the `AISpawnInfo` struct (`XWorldInfo.ActiveElizabethSpawnInfo`, +0x0690); not in ClassDump.
- That one Elizabeth pawn persists across hub-to-arena transitions (inferred, not observed).
- Which copy of `Elizabeth_{Base,AdultLiz,Awareness}.xxx` the game loads (XGame or DLC\DLCA; they differ in bytes; both AdultLiz copies spawn the same archetype).

**1a tosses**
- Order and timing of the native `ItemTossState` / `CurrentActiveCatchItemMode` transitions, and which state matches the on-screen prompt.
- Which HUD prompt type goes with which toss type (4 / 5 / 6 / 8; read from enum names only).
- Bit masks of `AutomaticTossTriggersActive`, `ItemTossParamsValid`, `LizTossHasBeenForced` and of the `XAIElizabethAbilities` members; inner offsets of the `XCatch*Params` structs (inferred from sizes).
- Whether the rule-set amount or the loot definition's `MinAmount` / `MaxAmount` is granted (salts 75 vs 100).
- Whether the native catch calls an Event UFunction a ProcessEvent hook would see (`ClientAdjustCurrency`, `ClientAcquireLootItem`, `ServerTransactLootItem`, `XWeapon.ClientStartGivenTo`).
- The key bound to the input alias `CatchFromLiz` (coalesced ini, not decoded).
- Who binds `XPatternMatcher.__OnPatternMatched__Delegate`, and which object loads the three toss pattern containers.
- Live `XWorldInfo.CurrentElizabethAbilities` (+0x0688) in EMP and TWN (inferred: the hub's state, CoinToss off).

**1b skylines**
- Whether a ProcessEvent hook sees the K2Override input handlers, the `Server*TBar*` RPCs, the XPawn timer callbacks and the pawn-status / physics delegate listeners (e.g. `HandleAIStatusChanged(..., 48)`).
- Member offsets inside `XTBarPathInfo`, `XTBarToGroundData` and the other structs (computed from member sizes; resolve by reflection).
- Who fires the ZEP remote event `UpdateSkylinesEnabled` (not in ZEP_P, ZEP_Game, DCLA_ZEP_Wave1-15 or DLCA_Master_P Kismet).
- Whether a hidden `DLCA_ZEP_Skyline` level makes its rails unusable (inferred), and that TWN rails are always on (inferred).
- Whether barge hooks ride a moving floating section at run time (no `XFloatingSectionIndex` or `Base` tagged on the 58 placed actors).
- One live check of the `PawnStateFlags` bit for `EPS_OnTBar` (bit 25 by 1c's native decode of the "in state" function).

**1c friend or foe**
- The game's own hostility test (the ally / enemy rule here is derived from the faction table data).
- The faction of pawns from the 15 `XAIGroupSpawner`s in DLCA_TWN_Game that set no `Faction`.
- The native path by which a spawner writes `SpawnInfo.Faction` / `XAIGroupSpawner.Faction` into the pawn (presumably `IXFactionMember` slot +0x10).
- How `XObjectInclusionExclusionRules` (`Enrage.PermanentMesmerizeRules`) is evaluated, and whether `DLCA_Arc_Turret.DLCA_Turret_BombardmentBW2Gunship` inherits the exclusion of `BombardmentTurretAWide_BW2Gunship`.
- What "spawn as hacked" turrets run (assumed `TurretStateInfo.Faction = FactionToSetOnHacked`): read `XTurret.FactionID` of an opened 'ROCKET AUTOMATON'.
- Whether `XPawn.InPawnState(22)` (`EPS_MesmerizedAny`) is special-cased in native code or only tests bit 21.
- Whether `MesmerizeStateStartTime` uses the same clock as `WorldInfo.TimeSeconds`, and the values of `CurrentMesmerizedLevel` during the begin / end transitions.
- Whether `XPawn.ReplicatedPlayerPawnAggroStatus` is filled in single player.
- Bit meanings of `XReactiveActor.StateFlags` for turrets.
- Whether a ProcessEvent hook sees `XAIPerceptionModel.OnOtherPawnStatusChanged(pawn, 40/41)` at possession start and end.

**1d clips**
- Which Morpheme network node or state plays which T-bar clip (riding, hook hang, dismount); compiled data.
- Where the T-bar clips put the root relative to the rail or hook (needs an in-game look).
- How the game picks the land and fall clips (`LandMedium_untitled`, `LandHard_untitled`, `Falling_untitled`): no archetype names them and they are not network node clips.
- What the GenMale network does with the clip names it asks for but no generic-human set has (`TBar_Equip_untitled`, `InstantiateTBar_Base_untitled`, `Falling_Controlled_Up90_untitled`, `Falling_Controlled_Down90_untitled`).
- Whether `DLCA_EMP_Game` / `DLCA_TWN_Game` (the only EMP / TWN carriers of `GenMale_ME_Locomotion_AnimSet`) are always streamed in.
- Which of the 5 `NodeAnimSequenceNameSets` a GenMale pawn uses (does not matter for the T-bar slots, which are identical in all 5).
- What "SA" means in `GenMale_Skyline_SA_AnimSet`.

**Tool note**
- `GuidCache_dlca.xxx` is empty, so `pkg.Package` fails on it; the name-table scans skipped it (`tools/recon/pkg.py` was not changed).
