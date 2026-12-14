# Script classes for 0.11.0 (static recon, 2026-12-14) — INTERIM

**Interim version.** Three of the five Part 1 sections are done; they have not been through the second-agent check yet. Still to come: 1a Elizabeth's pawn/controller/archetypes, 1b skylines and hooks, then a verified and merged version of this file. The facts below were read statically; nothing here was seen in the running game.

- Game build: Steam build 26635214, CL 29795, exe SHA-256 `BFE69D104A1D83CB25EEE33155D31F57321D0CDDFB6E6DEFCDC533488CA876C4`.
- Sources: the script packages Core/Engine/GFxUI/KynapseEngine/XCore (read with `tools/recon/pkg.py`; the online packages were skipped on purpose), the DLC\DLCA and base content packages, and the mod's dumps from the CitC hub: ClassDump.txt (2026-12-11 12:32), ObjectDump.txt (2026-12-11 16:41), NameDump.txt (2026-12-11 12:32).
- Offsets are documentation only: the mod resolves every name by reflection.

Sections in this interim file: 1a tossing supplies, 1c friend or foe, 1d animation clips, and an appendix (callability of every function the 0.10.0 source calls by name).

## Elizabeth tossing supplies to the player

### Key answers
- **The whole toss system is native C++.** No script function anywhere starts a toss, catches an item or gives it to the player (`callers 'Toss|CatchItem|ItemToCatch|LizCoin|GetItemFromLiz|ElizabethAbilit|EXLizItem'` = no hits; `XAIElizabethController` declares only 3 functions, none about tossing). A ProcessEvent hook sees **nothing** of offer / throw / catch. The only route is **reading memory** (fields below).
- **State lives in two places:** `XAIElizabethController.ItemTossState` (+0x16AB, `EXLizItemTossState` 0..9) + `ItemToTossType` (+0x16AC, `EXLizItemToTossType`: 1 Weapon, 2 VigorAmmo, 3 Health, 4 Coin) on Elizabeth's controller, and `XPlayerController.CurrentActiveCatchItemMode` (+0x14AA, `EXItemCatchMode` 0..3), `TypeOfSpawnedItemToCatch` (+0x14A9), `SpawnedItemToCatch` (+0x14DC) on the player's controller. The prompt is in the HUD widget: `XClikHUDButtonActionFeedback.CurrentlyDisplayedButtonActionHUDPromptType` (+0x0195, `EHUDPromptType`: 4 LizCatchAmmo, 5 LizCatchEveAmmo, 6 LizCatchHealth, 8 LizCoin).
- **There is no "armor" toss type.** The enum has only Weapon / VigorAmmo / Health / Coin. The pattern events named `...Armor...` are the **health** toss (pattern `OfferItemHealth` uses `XPatternEvent_AIElizabethArmorTossAvailable`).
- **Amounts come from the active `XDifficultyRuleSet`**, and CitC always uses `DLCA_Arc_DifficultyRuleSets.Difficulty_DLCA` (archetype `Arc_DifficultyRuleSets.Difficulty_Hard`) for all 5 difficulty slots: salts `LizVigorAmmoTossAmount` = 75, health `LizHealthBatteryTossAmount` = 1, weapon ammo `PercentMaxWeaponAmmoForTossedWeapon` = 0.4, **coins `LizCoinTossAmountRange` = 0..0, `MaxIdealCashAmount` = 0, `ChanceToThrowCoinsWhenNoIdealValue` = 0** (coin tosses are zeroed in CitC).
- **Cooldowns:** rule-set values `WeaponTossCooldown` 30, `HealthTossCooldown` 40, `VigorAmmoTossCooldown` 30, `CoinTossCooldown` 60 (class default), `LizPostItemTossAdditionalCooldownTime` 60; live countdowns are `XPlayerController.CurCatchWeaponCooldownTime` (+0x116C), `CurCatchHealthCooldownTime` (+0x1370), `CurCatchCoinCooldownTime` (+0x1374), `CurCatchVigorAmmoCooldownTime` (+0x1468).
- **What starts a toss:** the pattern command `XPatternCommand_TriggerLizTossOpportunity` (fields `Type`, `ProbabilityModifier`, `TriggerRejectionPattern`) in container `Arc_XPattern_Elizabeth.Containers.PatternContainer_LizTossTriggers` (6 patterns: Player Low Health / Low Salt / Low Ammo / Engaged Alpha / Left Vending / Gained Cash From Container), or Kismet `XSeqAct_ForceLizToss` (not used in any DLCA package). The archetype `Arc_XAIElizabeth.XAIElizabethController_Controller` sets `AutomaticTossTriggersActive = False`.
- **Enable / disable:** Kismet `XSeqAct_SetElizabethAbilities` (inputs `Enable` = 0, `Disable` = 1; struct `XAIElizabethAbilities`: `WeaponToss`, `VigorAmmoToss`, `HealthToss`, `CoinToss`, ...) writes `XWorldInfo.CurrentElizabethAbilities` (+0x0688). CitC: hub disables `CoinToss`; DLCA_BW_Game disables `CoinToss` + `LizRes`; DLCA_ZEP_P enables all four tosses; EMP and TWN have no such action (defaults = all True).
- **Pattern events** (`XPatternEvent_AIElizabeth*`, `XPatternEvent_PlayerCaught*FromLiz`) are raised and matched natively inside `XPatternMatcher`; the only script-visible exit is the delegate `XPatternMatcher.OnPatternMatched(Name PatternName, Name FilterName, out Array Parameters)` and Kismet `XSeqEvent_PatternMatched`; no DLCA Kismet listens to a toss pattern.

---

### 1. Classes

| Class | Parent chain | In ClassDump | Script functions |
|---|---|---|---|
| `XCore.XAIElizabethController` | XAIElizabethController > XAIController > AIController > Controller > Actor > Object | yes | `OnAIPerceptionStateChanged(XPawn ThePawn, EAIPerceptionStateType Old, EAIPerceptionStateType New)`, `UnPossess()`, `XPossess(Pawn inPawn)`; all iNative 0, Native (unnumbered). None about tossing |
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
| `XCore.XPatternEvent_AIElizabethItemToss` (base) | > XPatternEvent > XPatternElement > XPatternSubobject > XPatternAtom > Object | - | none |
| `XCore.XPatternEvent_AIElizabethRejectedItemTossOpportunity` | > XPatternEvent > ... | yes | none |
| `XCore.XDifficultyRuleSet`, `XCore.XIntensityRuleSet` | > Object | yes | - |
| `XCore.XLootDropItemDefinition` | > XLootDropDefinition > Object | - | - |
| `XCore.XClikHUDButtonActionFeedback`, `XCore.XClikHUDLizPromptImages` | > XClikWidgetWithPathBinding > XClikWidget > XGFxObject > GFxObject > Object | yes | `CompletedButtonUse()`, `OnButtonActionAliasUpdateRequired()` (iNative 0, Native) |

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

Consts: `XAIElizabethController.TIME_TO_DISPLAY_TOSS_RECORDS` = '60.0f'. `XGameplayEventsWriter.GAMEEVENT_LIZ_TOSSED_ITEM` 1327, `GAMEEVENT_LIZ_TOSS_OFFERED` 1331, `GAMEEVENT_LIZ_TOSS_ACCEPTED` 1332 (telemetry writer: skipped).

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
| +0x1708 | `ItemTossAnimSequence` | Object<MorphemeAnimSequence> | Transient | |
| +0x170C | `ItemHandOffAnimSequence` | Object<MorphemeAnimSequence> | Transient | hand-off (grab) variant |
| +0x1710 / +0x1714 | `CoverStandingWithItemAnimSequence` / `CoverCrouchingWithItemAnimSequence` | Object<MorphemeAnimSequence> | Transient | |
| +0x1718 | `ItemToTossAttachPoint` | Name | Transient | |
| +0x17D0 | `MinDurationNoVisibleToPlayerToCreateItemToToss` | Float | Edit | default 1 |
| +0x17D4 | `VisibleEnoughForItemToTossStartTime` | Float | | default -1 |
| +0x17D8 | `DefaultAttachPointForHoldingItemToToss` | Name | Edit | default `R_Grip` |
| +0x17E0 | `AnimSetForLizToTossItems` | Object<MorphemeAnimSet> | Edit | archetype: `Elizabeth_Animations.GenLiz_PlayerPickups_AnimSet` |
| +0x17E4 | `DeterminedWeaponTossParams` | Struct<`XCatchWeaponParams`> (260) | Transient | chosen weapon params |
| +0x18E8 | `DeterminedWeaponTossParamsArchetype` | Object<XWeapon> | Transient | **weapon archetype being tossed** |
| +0x18EC | `DeterminedHealthTossParams` | Struct<`XCatchHealthParams`> (236) | Transient | |
| +0x19D8 | `DeterminedCoinTossParams` | Struct<`XCatchCoinParams`> (236) | Transient | |
| +0x1AC4 | `DeterminedVigorAmmoTossParams` | Struct<`XCatchVigorAmmoParams`> (236) | Transient | |
| +0x1BB0 | `WeaponTossChanceBonus` | Float | Transient | grows on rejection (see `*TossRejectionBonus`) (inferred) |
| +0x1BB4 | `VigorAmmoTossChanceBonus` | Float | Transient | |
| +0x1BB8 | `HealthTossChanceBonus` | Float | Transient | |
| +0x1BBC | `CoinTossChanceBonus` | Float | Transient | |
| +0x1BC0 | `CurrentTossedItemEffectSetup` | Struct<`XCatchItemEffects`> (96) | Transient | |
| +0x1C20 | `SpawnedItemToThrow` | Object<Actor> | Transient | **the item actor in her hand (non-null = she holds an item)** |
| +0x1C24 | `TimeRemainingForNonCombatItemToss` | Float | Transient | coin offer countdown (starts from `XPlayerController.MaxTimeLizWillWaitForNonCombatItemToss` = 30) (inferred) |

Struct `XAIElizabethController.XLizTossRecord` (debug record): `Type` Byte<`EXLizItemToTossType`>, `Reason` Byte<`EXLizItemTossRejectionReason`>, `Time` Float, `Silent` Bool. No property of this struct type is exposed.

`XCore.XDLCBAIElizabethController` (Burial at Sea only): +0x31A0 `LizWillTossItemsWhenPlayerThreatened` Bool, +0x31A0 `bShouldBreakChameleonWhenTossing` Bool (default True).

How found: `pkg.py class XAIElizabethController --refs`; ClassDump `class XCore.XAIElizabethController`; defaults: `pkg.py props XCore.xxx '^(XCore\.)?Default__XAIElizabethController$'`; archetype: `pkg.py props DLCA_HUB_P.xxx '^Arc_XAIElizabeth\.XAIElizabethController_Controller$'`.

### 4. Fields: player side (`XCore.XPlayerController`; CitC instance class `XPlayerControllerSPChallenge`)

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
| +0x1168 | `LastSelectedCatchWeaponArchetype` | Object<XWeapon> | **last weapon archetype caught / selected** |
| +0x116C | `CurCatchWeaponCooldownTime` | Float | live weapon-toss cooldown |
| +0x1170 | `CatchHealthParams` | Struct<`XCatchHealthParams`> | |
| +0x125C | `CatchCoinParams` | Struct<`XCatchCoinParams`> | |
| +0x1360 | `CachedCoinTossMaterialsReferencedByEffects` | Array<XWeakReference<MaterialInterface>> | DLCA: `[weak:PU_Coins.HERO_PU_LargeCoin_MAT]` |
| +0x1370 | `CurCatchHealthCooldownTime` | Float | live health-toss cooldown |
| +0x1374 | `CurCatchCoinCooldownTime` | Float | live coin-toss cooldown |
| +0x1378 | `MaxTimeLizWillWaitForNonCombatItemToss` | Float | 30 |
| +0x137C | `CatchVigorAmmoParams` | Struct<`XCatchVigorAmmoParams`> | |
| +0x1468 | `CurCatchVigorAmmoCooldownTime` | Float | live salts-toss cooldown |
| +0x1474 | `CountAsHoldingCoinCooldownTime` | Float | |
| +0x1484 | `DefaultCatchItemCameraModeArchetype` | Object<XCamMode_CatchItem> | `Arc_XPlayer.XPlayer_CamMode_CatchItem` |
| +0x1498 | `CatchItemMinYawRotationRate` | Float | 360 |
| +0x149C | `CatchItemMinYawRotationRateWhenReturning` | Float | |
| +0x14A0 | `CatchItemMinRotationDuration` | Float | |
| +0x14A4 | `CatchItemEaseInEaseOutStrength` | Int | |
| +0x14A8 | `GetItemFromLizMode` | Byte<`XGetItemFromLizMode`> | 1 = thrown catch, 2 = close hand-off grab |
| +0x14A9 | `TypeOfSpawnedItemToCatch` | Byte<`EXLizItemToTossType`> | **type of the item in flight** |
| +0x14AA | `CurrentActiveCatchItemMode` | Byte<`EXItemCatchMode`> | **catch state machine** |
| +0x14B4 | `CatchItemCameraMode` | Object<XCamMode_CatchItem> | live camera mode |
| +0x14DC | `SpawnedItemToCatch` | Object<Actor> | **the item actor flying to the player** |
| +0x14E0 / +0x14F0 | `ItemToCatchStartLocation` / `ItemToCatchStartRotation` | Struct<XFloatingPosition> / <XFloatingRotator> (16) | |
| +0x1500 / +0x1510 | `ItemToCatchEndLocation` / `ItemToCatchEndRotation` | same | |
| +0x1520 / +0x1530 | `CatchItemCameraStartRotation` / `CatchItemCameraEndRotation` | Struct<XFloatingRotator> | |
| +0x1540 | `CatchItemTime` | Float | time into the catch |
| +0x1544 | `TimeToFinishCatchItemRotation` | Float | |
| +0x1548 | `TimeToRotateBackAfterCatchingItem` | Float | |
| +0x154C | `TimeTookControlOfCatchItem` | Float | |
| +0x1550 | `GravityForCatchItem` | Float | |
| +0x1554 | `InitialLocalVelocityOfCatchItem` | Struct<Vector> | |

Structs (owner `XPlayerController`):
- `XCatchItemParamsBase`: `PlayerCatchWeaponEffect` Struct<XEffectContainer>, `TimeInAnimToCatchItem` Float, `TimeInAnimToGrabItem` Float, `CatchItemAnimTotalTime` Float, `GrabItemAnimTotalTime` Float, `BoneToAttachItemToCatch` Name, `BoneToAttachItemToTossOverride` Name, `AttachBoneOffsetAtItemCatch` Vector, `AttachBoneRotationAtItemCatch` Rotator, `LizItemTossAnimSequence` Name, `LizItemHandOffAnimSequence` Name, `LizStandingCoverWithItemAnimSequence` Name, `LizCrouchingCoverWithItemAnimSequence` Name, `ItemScaleWhenHeldByLiz` Float, `ItemScaleWhenHeldByPlayer` Float, `MinDistanceToLizForToss` Float, `EffectsPlayedOnTossedItem` Struct<`XCatchItemEffects`>, `AnimSetForLizToTossItem` Object<MorphemeAnimSet>, `bCatchParamsAreValid` Bool.
- `XCatchWeaponParams` : XCatchItemParamsBase + `WeaponArchetypeToCatchWeakRef` XWeakReference<XWeapon>.
- `XCatchHealthParams` : base + `HealthItemActorArchetype` Object<XActorAttachment>, `HealthItemDefinition` Object<XLootDropItemDefinition>.
- `XCatchCoinParams` : base + `CoinItemActorArchetype` Object<XActorAttachment>, `CoinItemDefinition` Object<XLootDropItemDefinition>.
- `XCatchVigorAmmoParams` : base + `VigorItemActorArchetype` Object<XActorAttachment>, `VigorAmmoItemDefinition` Object<XLootDropItemDefinition>.
- `XCatchItemEffects`: `LizHoldingItemEffect`, `LizTossingItemEffect`, `ItemInAirEffect`, `PlayerCatchingItemEffect` (each Struct<XEffectContainer>).
- Sizes from ClassDump: weapon 260, the other three 236, so the base is 228 and the two object pointers of health / coin / vigor sit at struct +0xE4 and +0xE8 (inferred from sizes).

Burial at Sea only (no DLCA instance): `XDLC2PlayerController` +0x1C00 `UpgradedRightHandWeaponCatchParams` Array<`XUpgradedCatchWeaponParams`>, +0x1C0C `UpgradedCatchVigorAmmoParams`, +0x1D04 `UpgradedCatchHealthParams`, +0x1DFC `UpgradedCatchCoinParams` (each adds `AdditionalItemDefinitions` Array<XLootDropItemDefinition>; weapon also `RequestedWeaponArchetypeWeakRef`); `XDLC2Pawn` +0x5920 `UpgradeWeaponTossAttrib`, +0x5944 `UpgradeVigorAmmoTossAttrib`, +0x5968 `UpgradeHealthTossAttrib`, +0x598C `UpgradeCoinTossAttrib` (Struct<XDynamicGameplayAttribute>).

Other holders:

| Class | Offset | Name | Type | Notes |
|---|---|---|---|---|
| `XWorldInfo` (> WorldInfo > Info > Actor > Object) | +0x066C | `DefaultElizabethAbilities` | Struct<`XAIElizabethAbilities`> (4) | class default all True; no DLCA level overrides it |
| | +0x0688 | `CurrentElizabethAbilities` | Struct<`XAIElizabethAbilities`> | **live enable bits** |
| | +0x0670 | `LizCoinBudgetMax` | Int | Edit; not set in DLCA levels (0) |
| | +0x0674 | `DefaultLizCoinBudgetUsed` | Int | Edit |
| | +0x0678 | `LizCoinBudgetUsed` | Int | Transient; coins given so far in the level |
| | +0x0594 | `LizCoinBudgetUsedInitialized` | Bool | |
| | +0x067C | `LizTossedCoinKismetEventList` | Array<Object<XSeqEvent_LizTossedCoin>> | Transient |
| | +0x0778 / +0x077C | `ActiveElizabethPawn` / `ActiveElizabethController` | Object<XPawn> / Object<XAIElizabethController> | **how to find her controller** |
| `XGameHUD` (> XGFXMovie) | +0x0384 / +0x038C / +0x0394 / +0x039C | `CatchWeaponInputAlias` / `CatchVigorAmmoInputAlias` / `CatchHealthInputAlias` / `CatchCoinInputAlias` | Name | all `CatchFromLiz` in `Arc_GFxHUDMovies.HUD.SinglePlayerHUD` (inherited by `DLCA_Arc_GFxMovies.DLCA_SinglePlayerHUD`) |
| `XClikHUDButtonActionFeedback` | +0x0194 | `LastButtonActionHUDPromptType` | Byte<`EHUDPromptType`> | Transient |
| | +0x0195 | `CurrentlyDisplayedButtonActionHUDPromptType` | Byte<`EHUDPromptType`> | **prompt on screen now** |
| | +0x00B8 | `LizHUDPromptButtonHintsArchetype` | Object<XClikButtonHintsContainer> | |
| `XClikHUDLizPromptImages` | +0x00B4 | `CurrentHUDPromptType` | Byte<`EHUDPromptType`> | Liz portrait prompt |
| `XPawn` | - | `NeedsWeaponAmmoIconThresholdPercent`, `NeedsVigorAmmoIconThresholdPercent` | Float (Edit) | HUD "needs" icons |
| `XSeqEvent_LizTossedCoin` | +0x008C / +0x0090 | `LizCashAmountGiven` / `LizCashBudgetRemaining` | Int | Kismet event output vars (same link names); no instance placed in any package |

`XGameUtils.XAIElizabethAbilities` members in order: `WeaponToss`, `VigorAmmoToss`, `HealthToss`, `CoinToss`, `SystemicSmartTerrain`, `LizAggroDecoy`, `LizRes`, `LockPicking` (8 Bools in one 4-byte struct; masks 0x01..0x80 in that order (inferred)).

Live objects in the hub ObjectDump: `XPlayerControllerSPChallenge DLCA_Master_P.TheWorld.PersistentLevel.XPlayerControllerSPChallenge_0`, `XClikHUDButtonActionFeedback Transient.XDLCA_SinglePlayerGFxHUD_1.XClikHUDButtonActionFeedback_1`, `XClikHUDLizPromptImages Transient.XDLCA_SinglePlayerGFxHUD_1.XClikHUDLizPromptImages_1`, `XWorldInfo DLCA_Master_P.TheWorld.PersistentLevel.XWorldInfo_0`, `XPatternMatcher DLCA_Master_P.TheWorld.PersistentLevel.XWorldInfo_0.XPatternMatcher_1`. No live `XAIElizabethController` instance was in that dump (archetype only).

How found: `pkg.py class XPlayerController` / `XWorldInfo 'Liz|Elizabeth'` / `XClikHUDButtonActionFeedback` / `XClikHUDLizPromptImages`; helper q2.py (struct dump from scriptdb.json); ClassDump; ObjectDump grep.

### 5. Functions (what exists, what a ProcessEvent hook can see)

| Owner | Function | iNative | Flags | Callable via ProcessEvent | Seen by a ProcessEvent hook |
|---|---|---|---|---|---|
| `XAIElizabethController` | `OnAIPerceptionStateChanged(XPawn ThePawn, Byte<EAIPerceptionStateType> OldPerceptionState, Byte<EAIPerceptionStateType> NewPerceptionState)` | 0 | Final, Native | yes | only if bound as a delegate target and invoked through script (not toss related) |
| `XPlayerController` | `ClientAdjustCurrency(Byte<ECurrencyType> CurrencyType, Int Cost)` | 0 | Net, NetReliable, Simulated, Native, Event, NetClient | yes | possibly (it is an Event; whether the native catch code routes money / salts through it cannot be read statically) |
| `XPlayerController` | `AcceptNextItemFromContainer()` | 0 | Final, Native | yes | loot-container flow, not the toss |
| `XPlayerController` | `XAllUseButtonPress()`, `XUseAnyObject()`, `XUseNonWeaponObject()` ... (return Bool) | 0 | Final, Native, K2Override | yes | input handlers; none is named for the catch. The catch key is the input alias `CatchFromLiz` (binding lives in the coalesced ini: not readable as loose config) |
| `XWorldInfo` | `GetActiveElizabethPawn()` returns Object<XPawn> | 0 | Final, Native | yes | - |
| `XWorldInfo` | `OnElizabethPawnDestroyed(Actor InActor)` | 0 | Final, Native, Private | yes | - |
| `XPatternMatcher` | `OnPatternMatched(Name PatternName, Name FilterName, out Array<Object<XPatternPassedOutParameter>> Parameters)` | 0 | Public, Delegate, HasOutParms (script, 3 bytes) | yes | **yes, if the delegate `__OnPatternMatched__Delegate` (+0x029C) is bound and the engine fires it through ProcessEvent (inferred)** |
| `XClikHUDButtonActionFeedback` | `CompletedButtonUse()`, `OnButtonActionAliasUpdateRequired()` | 0 | Native | yes | - |

- **Start of a toss:** native handler of `XPatternCommand_TriggerLizTossOpportunity` (no function object exists), or native `XSeqAct_ForceLizToss` (`bCallHandler = False`, latent: no `On...` script handler).
- **Giving the item:** native, inside the catch (`CurrentActiveCatchItemMode` = `EXItemCatchMode_PerformCatch`). No script function `Give*` / `Catch*` / `Award*` exists for it. The item definition is an `XLootDropItemDefinition` (`ItemLookupID` Qword, `MinAmount` Int, `MaxAmount` Int, `Validator`, `bAwardAsAGift`, `bWeaponConsumablesAutomaticallyApplyAmmo`).
- Numbered natives involved: none (there is no script entry point at all).

How found: `pkg.py class XAIElizabethController --refs`, `pkg.py callers '<regex above>'` (only hit: `ClientAdjustCurrency` referencing its own params), helper q1.py / q3.py over scriptdb.json (functions named `Toss|Catch|Coin|Liz|Elizabeth|Caught|Currency|Money|Cash|Prompt`).

### 6. How an observer reads the state (answers 1 and 2)

State meanings below follow the enum value names; the transitions themselves are native, so the order is **(inferred)**.

| Phase | Read |
|---|---|
| Opportunity triggered, she is preparing | `ItemTossState` 1 `_InitialCovering` -> 2 `_CoveringItemDataSelected` -> 6 `_CoveringItemCreationSuccess` (or 5 `_CoveringItemCreationFailed`); `ItemToTossType` != 0; `ItemTossParamsValid` set |
| **OFFERED (prompt shown)** | combat: `ItemTossState` = 7 `_CoveringWithItem`; coin: 3 `_NonCombatHoldingItem`; `SpawnedItemToThrow` != null; HUD `CurrentlyDisplayedButtonActionHUDPromptType` = 4 (weapon / ammo), 5 (salts), 6 (health), 8 (coin); `XClikHUDLizPromptImages.CurrentHUDPromptType` same; pattern events `XPatternEvent_AIElizabeth{Weapon,VigorAmmo,Armor,Coin}TossAvailable` |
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

| Offset | Field | Type | Class default | Easy | Medium | Hard | Hardcore (1999) | SuperEasy | **Difficulty_DLCA** |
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
| +0x00B0 | `LizCoinTossAmountRange` | Struct<XIntRange> (`Value1`, `Value2`) | 1..100 | 5..25 | 5..25 | 5..25 | 5..25 | 25..45 | **0..0** |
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
- `XAction_TossItem` defaults (`Gen_ActionGraph.Gen_Human_FullBody.XAction_TossItem_0`, `...XAction_NonCombatTossItem_0`): `CustomAnimationActionName` = `CustomAnimationStart`, `CustomAnimationHookName` = `CustomAnim`, `OnePartNotLoopedTypeAttributeName` = `Type_OnePart_NotLooped`, `TossAnimName` = `GiveAmmo_Toss_untitled`, `AttachPointName` = `R_Grip` (offsets +0x0090, +0x0098, +0x00A0, +0x00A8, +0x00B0). Struct `XActionModel.XActionContext_TossItemParams`: `TargetWorldLocation` Vector, `OptionalObjectToAttach` Object<Actor>, `OptionalAttachPointOverride` Name, `ShouldDetachObject` Bool, `OptionalSocketBoneName` Name, `TossItemAnimSequence` Object<MorphemeAnimSequence>.
- `XCamMode_CatchItem`: +0x0054 `ThrowZOffsetForCameraTargetPoint` (default 90), +0x0058 `GrabZOffsetForCameraTargetPoint`; archetype `Arc_XPlayer.XPlayer_CamMode_CatchItem` (`FOVSpeed` 25).
- Opportunity archetypes (`Arc_XAIElizabeth_Opportunities.CatchItem.*`): `Combat_OfferWeapon_Liz`, `Combat_OfferEve_Liz`, `Combat_OfferArmor_Liz`, `NonCombat_OfferMoney_Liz` (class `XAIOpportunityObserve`); `Combat_RejectGenericTossCooldown_Liz`, `Combat_RejectGenericTossDDA_Liz` (class `XAIOpportunityMultiPhase`, `PostExecutionCooldown` 120, `OpportunityExecutionTimeModification` 15); `NonCombat_ReceiveMoney_Booker` (`XAIOpportunityMultiPhase`, `PostExecutionCooldown` 1). These are her voice / gesture, not the toss itself.

How found: `pkg.py props XCore.xxx '^(XCore\.)?Default__(XDifficultyRuleSet|XIntensityRuleSet|XAction_TossItem|XCamMode_CatchItem|...)$'`; `pkg.py props DefaultPCBenchmarkMap.xxx '^Arc_DifficultyRuleSets\.Difficulty_'`; `pkg.py props DLCA_BW_P.xxx '^(DLCA_)?Arc_DifficultyRuleSets\.(Difficulty_|DLCA_Intensity_Base$|Intensity_Base$)'`; `pkg.py props DLCA_HUB_P.xxx '^Arc_XPlayer\.(XSinglePlayerPlayerController|XPlayerController|XPlayer_CamMode_CatchItem)$'`, `'^DLCA_Arc_General\.PlayerController_DLCA$'`, `'^DLCA_Arc_General\.DLCAGameInfo_(Base|Hub|Room0[1-4])$'`, `'^Arc_Consumable_Loot\.(Loot_Consumable_Health_LargeBattery|Loot_Currency_Money_25to49|Loot_Currency_VigorEnergy_100)$'`, `'^Arc_XAIElizabeth_Opportunities\.CatchItem\.[A-Za-z_]+$'`.

### 8. Pattern system (answers 4, 5 and the hook question)

`XPatternCommand_TriggerLizTossOpportunity` fields: +0x0054 `TriggerRejectionPattern` Bool (default True), +0x0058 `Type` Byte<`EXLizItemToTossType`> (default `EXLizItemToTossType_Coin`), +0x005C `ProbabilityModifier` Float (default 1).
`XPatternContext_AIElizabethItemTossAvailable`: +0x0064 `ItemType` Byte<`EXLizItemToTossType`>.
`XPatternEvent_AIElizabethRejectedItemTossOpportunity`: +0x007C `PredicateItemType`, +0x0080 `PredicateRejectionReason` (Object<XPatternPredicateEnum>).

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

**CitC specifics:** the same three containers (same paths, same values: identical dump hash for DLCA_BW_P, DLCA_HUB_P, DLCA_ZEP_P, DLCA_EMP_P, DLCA_TWN_P) are cooked into every CitC persistent level and were loaded in the hub (ObjectDump: `XPatternContainer Arc_XPattern_Elizabeth.Containers.PatternContainer_LizTossTriggers` etc. with all their `XPattern_AutomaticallyRun_*`). There is **no DLCA-only toss pattern, toss archetype or catch-params override**: no `DLCA_Arc_XPatterns.*` container contains a toss event or `TriggerLizTossOpportunity`; `DLCA_Arc_General.PlayerController_DLCA` (archetype `Arc_XPlayer.XSinglePlayerPlayerController` -> `Arc_XPlayer.XPlayerController`) only adds `CachedCoinTossMaterialsReferencedByEffects`, `HUDMovie` and challenge screens; Elizabeth uses the base `Arc_XAIElizabeth.XAIElizabethController_Controller` (via `Arc_XAIElizabeth.XAI_ElizabethBase_Pawn.DefaultControllerArchetype`; DLCA also carries `XAI_ElizabethAdult_Pawn`, `XAI_ElizabethAdult_Pawn_6Emporia`). The only CitC-specific toss setting is `Difficulty_DLCA` (coins zeroed). Which export references the three containers could not be found by tagged property in DLCA_HUB_P (not read statically).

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
| `DLCA_ZEP_P.xxx` | `Main_Sequence.XSeqAct_SetElizabethAbilities_3` | 0 `Enable` | `WeaponToss`, `VigorAmmoToss`, `HealthToss`, `CoinToss` | `XSeqEvent_RemoteEvent_13` (`LizInitComplete`, `MaxTriggerCount` 1, `bEnabled` False) -> `Sequence_21` 'Done' -> `XSeqAct_EndScriptBehavior_0` -> this |
| `Elizabeth_Base.xxx` (DLCA copy) | `XSeqAct_SetElizabethAbilities_0` / `_1` | 0 `Enable` / 1 `Disable` | `LockPicking` (`ShouldCancelTossOnTossDisable` False) | `XSeqAct_PatternMatcherSetGlobalFlag_0` / `_2` (`FlagNames` = [`LockpickingDisabled`]) |
| DLCA_EMP_*, DLCA_TWN_* | none | - | - | abilities stay at `XWorldInfo.DefaultElizabethAbilities` (all True) |

`XSeqAct_ForceLizToss`: +0x0094 `ItemType` Byte<`EXLizItemToTossType`> (default `EXLizItemToTossType_Coin`), +0x0098 `WeaponOverride` Object<XWeapon>; inputs 0 `Throw`, 1 `Catch`, 2 `Cancel`; outputs 0 `Out`, 1 `Failed`, 2 `Caught`, 3 `Cancelled`; variable link `Elizabeth` (`PropertyName` `Targets`). **Not placed in any DLCA package**; only 4 placed in the base game (`S_BW_Madison_A_Liz.xxx` `XSeqAct_ForceLizToss_0`, `_1`; `S_BW_Sherman_Liz.xxx` `XSeqAct_ForceLizToss_0`, `_2`).

`XSeqEvent_LizTossedCoin`: output `Activated`; variable links `LizCashAmountGiven`, `LizCashBudgetRemaining` (Int, writeable); `MaxTriggerCount` 0. No instance placed in any package (only `Default__`).

Other Elizabeth Kismet in DLCA (not toss): `XSeqAct_ElizabethForcePerceptionState` x16, `XSeqAct_SetPlayerLizNavDestination` x23, `XSeqAct_TeleportElizabethToPlayer` x1.

How found: `exports_index.tsv` grep for `XSeqAct_SetElizabethAbilities|XSeqAct_ForceLizToss|XSeqEvent_LizTossedCoin|XSeq*Liz*|XSeq*Elizabeth*` in DLCA rows; `pkg.py kismet <file> '.' 'SetElizabethAbilities'`; full `pkg.py kismet` of DLCA_HUB_P / DLCA_BW_Game / DLCA_ZEP_P / Elizabeth_Base and awk for links into the op; `pkg.py props XCore.xxx 'Default__XSeqAct_ForceLizToss'` (link names); `pkg.py props <DLCA *_P.xxx> 'PersistentLevel\.XWorldInfo_\d+$'` (no Liz overrides; `GameInfoArchetype` = `DLCA_Arc_General.DLCAGameInfo_Hub` / `_Room01`..`_Room04` / `_Base`).

### 10. Not readable statically
- Exact order and timing of `ItemTossState` transitions, and which state coincides with the prompt (native state machine).
- Bit masks of the Bool fields and inner offsets of the catch-param structs (take them from reflection at run time).
- Whether the granted amount comes from the rule set or the loot definition when both exist, and whether the native catch calls `ClientAdjustCurrency` through ProcessEvent.
- The key bound to input alias `CatchFromLiz` (coalesced ini).
- Who binds `XPatternMatcher.__OnPatternMatched__Delegate`, and which object references the three toss pattern containers.


## Friend or foe: factions, allies, possessed enemies

### Key answers

- **Rule (pawns, all `XPawn` subclasses):** `E = (XPawn.CurrentMesmerizedLevel > 0.0 || PawnStateFlags bit 55 (EPS_Suiciding) set) ? XPawn.MesmerizedFactionID : XPawn.FactionID`. With `P` = the local player pawn's `FactionID` (0 = `Players`) and `T` = `XWorldInfo.GameConfig.CurrentFactionTable.Factions`: **ally** if `E == P` or `E` is in `T[P].FriendlyFactionIDs`; **enemy** if `T[E].OtherFactionAggroTable` has an entry with `OtherFactionID == P` and `Aggro > 0`; otherwise neutral. This is the game's own getter (`IXFactionMember` vtable slot +0x18 of XPawn, disassembled, see "Native code").
- With the only table CitC uses (`Arc_XAIFactionTables.SPFactionTable_Default`, identical in Master/HUB/BW/EMP): **ally IDs = 0 Players, 1 Mesmerized, 2 Elizabeth, 5 'Founders - PlayerAllied', 9 'Vox Populi - PlayerAllied', 15 PlayerAllies; enemy IDs = 3 Founders, 6 'Founders - Assasins', 7 'Vox Populi', 10 'Vox Populi - Assassins', 13 'Neutral Assassins'**; neutral = 4, 8, 11, 12, 14. `FactionID` is the index into `Factions` (255 = `FACTION_INVALID`).
- **Possession does not change `FactionID` / `Faction`.** It sets `CurrentMesmerizedLevel` (>0), `MesmerizedFaction` + `MesmerizedFactionID` (= `Mesmerized`, 1, from `XDamageType.MesmerizedFaction`), `MesmerizePermanent`, and the timers `MesmerizeStateStartTime` / `MesmerizeDuration` / `TimePawnWillUnMesmerize`. So a reader must look at the mesmerize fields, not only at `FactionID`.
- **Turrets are not pawns:** class `XTurret` (XTurret > XReactiveSkeletalMeshActor > XReactiveActor > Actor), no controller, health in `XReactiveActor.CurrentHealth` / `MaxHealth` (not XHealth/XShield). Their current faction is the single byte `XTurret.FactionID` (+0x177D) (name: `XTurret.TurretStateInfo.Faction`); rule for a turret: same table test with `E = XTurret.FactionID`.
- **Tear allies:** "MOSQUITO" = `XTurret` archetype `Arc_TearPrefabs.Turret_GunBalloon.Turret_GunBalloon_Arc1` (Faction `Mesmerized`); "GUN AUTOMATON" / "ROCKET AUTOMATON" = `XTurret` (`PlayerAllies` / hacked -> `Mesmerized`); the Motorized Patriot ally = an `XHuman` pawn `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear` spawned by an `XSubstantiatableAISpawner` (`SpawnInfo.Faction = Mesmerized`, `SpawnedAIsShouldBeMesmerized = True`).
- **Every CitC enemy (soldier, Fireman, Crow, Handyman, Patriot, Siren, Flakman...) is class `XHuman` with an `XAIController`**; they differ only by archetype and `XPawn.CharacterType`. All have `XPawn.XHealth` / `XShield`. Wave enemies get their faction from the spawner (`'Founders - Assasins'` on the Zeal, `'Vox Populi'` / `Founders` elsewhere), not from the pawn archetype (`Founders`).
- No script function sets or reads factions (all native, no UFunction); the mod must read fields. `XPawn.InPawnState(EXGameplayState)` (unnumbered native, callable) is the only script-visible test: `EPS_MesmerizedAny` = 22.
- `XProtectionObjectiveActor`: not placed anywhere in DLCA; one in the base game. It is an `XReactiveSkeletalMeshActor` with its own `Faction` / `FactionID` / `bTargetableForAI`; AI will only attack it if its faction is hostile to theirs (so a stand-in for the other player would need `Faction = Players`).

---

### 1. Faction table (where factions are defined)

Chain at run time: `Actor.WorldInfo` (+0x00A4) -> `XWorldInfo.GameConfig` (+0x0574, `XGameplayConfigurationData`, transient instance; in the hub dump: `DLCA_Master_P.TheWorld.PersistentLevel.XWorldInfo_0.XGameplayConfigurationData_1`) -> `CurrentFactionTable` (+0x0070, `XFactionTable`) -> `Factions` (+0x0028).
Config archetypes: `DLCA_Arc_General.DLCA_GameConfig` <- `Arc_XGameConfig.SPGameConfig` <- `Arc_XGameConfig.XGameConfigBase` (`CurrentFactionTable = Arc_XAIFactionTables.SPFactionTable_Default`). Only one `XFactionTable` object exists in the whole game: `Arc_XAIFactionTables.SPFactionTable_Default` (29 package copies).

| Class (chain) | Field | Type | ClassDump | Meaning |
|---|---|---|---|---|
| XWorldInfo > WorldInfo > Info > Actor > Object | GameConfigArchetype | Object<XGameplayConfigurationData> | +0x0570 | archetype |
| XWorldInfo | GameConfig | Object<XGameplayConfigurationData> (Transient) | +0x0574 | live config (the one native code reads) |
| XWorldInfo | RegisteredFactionMembers | Struct<Array_Mirror> (native) | +0x087C | native array of every registered faction member (pawns, turrets, ...) |
| XWorldInfo | FactionMemberVisibilityHandles | Array<Int> | +0x0888 | |
| XGameplayConfigurationData > Object | CurrentFactionTable | Object<XFactionTable> | +0x0070 | |
| XGameplayConfigurationData | FactionDamageModifiers | Array<Struct<XFactionDamageModifier>> {DamageScalar Float, DamageeFactionName Name, DamagerFactionName Name} | +0x0074 | |
| XFactionTable > Object | Factions | Array<Struct<XFactionInfo>> | +0x0028 | index = FactionID |
| XFactionTable | const FACTION_INVALID | '255' | | |

Struct `XFactionTable.XFactionInfo` (element size 0x24, from the native lookup loop): `FactionName` Name (+0x00), `FriendlyFactionIDs` Array<Byte> (+0x08, inferred from sizes), `OtherFactionAggroTable` Array<Struct<XOtherFactionAggroInformation>> (+0x14, confirmed in native code), `LoneWolf` Bool, `ShowGreenCrosshairWhenAggroNegative` Bool (+0x20, inferred).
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

**XPawn** (XPawn > Pawn > Actor > Object; XHumanoid, XHuman, XDLC2Pawn, XDLCCPawn add no faction fields):

| Field | Type (flags) | ClassDump | Meaning |
|---|---|---|---|
| VfTable_IXFactionMember | Struct<Pointer> | +0x03D8 | interface vtable |
| Faction | Name (Edit) | +0x5418 | base faction name. Class default None; archetypes: `Arc_XBasePawns.XBaseHuman` 'True Neutral', `Arc_XAIBase.XAI_HumanBase_Pawn` Founders, `Arc_XPlayer.XPlayerPawn` Players, `Arc_XAIElizabeth.XAI_ElizabethBase_Pawn` Elizabeth. Spawners override it. |
| FactionID | Byte | +0x12BD | index of `Faction` in the table (default 255). Recomputed natively from `Faction`; NOT changed by possession. |
| MesmerizedFaction | Name | +0x5420 | faction used while mesmerized (copy of `Faction` if the damage type names none) |
| MesmerizedFactionID | Byte | +0x12BE | its index (default 255) |
| CurrentMesmerizedLevel | Float (Transient) | +0x4CB8 | > 0 = mesmerized (this is the native "is mesmerized" test) |
| MesmerizeStateStartTime | Float (Transient) | +0x4CBC | |
| MesmerizeDuration | Float (Transient) | +0x4CC0 | |
| MesmerizeBeginTime / MesmerizeEndTime | Float (Edit) | +0x4CC4 / +0x4CC8 | transition lengths (EndTime 2.25 on AI archetypes) |
| TimePawnWillUnMesmerize | Float (Transient) | +0x4CD0 | |
| KilledWhileMesmerizedByPawn | Object<XPawn> (Transient) | +0x4CCC | |
| MesmerizePermanent | Bool (Transient) | +0x06E4 (mask 0x02000000, from native code) | permanent possession (tear allies / hacked machines) |
| RegenerateWhileMesmerized, bKillSelfAfterMesmerize (Edit), bIsPerformingMesmerizeSuicide (Transient) | Bool | +0x06E4 | bKillSelfAfterMesmerize = True on all the human soldier archetypes (they shoot themselves when possession ends) |
| bChangeFactionOnHacked, bMesmerizeOnHacked (Edit) | Bool | +0x06E4 | True only on `Arc_XAIPatriot.Patriot_Pawn` (+ children) |
| FactionToSetOnHacked | Name (Edit) | +0x312C | Patriot: Mesmerized |
| HackMesmerizeLevel | Float (Edit) | +0x3128 | Patriot: 1 |
| bRegisteredAsFactionMember | Bool (Transient) | +0x06E8 | |
| bIsOrganic (Edit) | Bool | +0x06E8 | default True; Patriot False |
| bIsHighValueTarget, bIsDontShootMeTarget (Edit) | Bool | +0x06E8 | Handyman: bIsHighValueTarget True |
| CharacterType | Byte<EXCharacterType> (Edit) | +0x12B8 | see table in section 4 |
| ActivePerceptionStateEffect | Byte<EAIPerceptionStateType> (Transient) | +0x12B7 | 0 EAIPST_None, 1 Idle, 2 Searching, 3 Attacking, 4 EAIPST_Enraged, 5 Suspicious |
| PawnStateFlags | Qword (Transient) | +0x0824 | bit (EXGameplayState - 1), confirmed in native code |
| PawnStateFlagsWhenDied / ReplicatedPawnStateFlags | Qword (Transient) | +0x082C / +0x0840 | |
| ReplicatedPlayerPawnAggroStatus | Struct<XAggroStatusTowardsPlayerPawn> {PlayerID Int, PlayerAggroStatus Byte<EXPlayerAggroStatus>} (Transient) | +0x20EC | EXPlayerAggroStatus: 0 EPAS_None, 1 EPAS_Hostile, 2 EPAS_Neutral, 3 EPAS_Friendly. Whether it is filled in single player was not readable statically. |
| PawnEnragedState | Struct<PawnStateConfiguration> (Edit) | +0x0D58 | effects only |
| AggroToAddWhenMesmerizeWearsOff, MesmerizerDamageScalar, PercentHealthRegeneratedPerSecondWhileMesmerized | Float (Edit) | +0x4D1C, +0x4CF8, +0x4D18 | defaults 100, 0.1, 0.1 |
| EnemyHealthBarFriendlyFrameName | Name (Config) | +0x2088 | HUD |
| DefaultControllerArchetype | Object | +0x132C | controller archetype of the pawn archetype |
| XHealth / XHealthMax / XShield / XShieldMax | Float | +0x25FC / +0x2600 / +0x2604 / +0x2608 | every XPawn |

`XMiscUtils.EXGameplayState` values that matter (bit = value - 1 in `PawnStateFlags`): 1 EPS_Dead (bit 0), 19 EPS_Mesmerizing (bit 18), 20 EPS_Mesmerized (bit 19), 21 EPS_UnMesmerizing (bit 20), 22 EPS_MesmerizedAny (bit 21; may be a query-only value), 46 EPS_Substantiated (bit 45), 45 EPS_PhasingOut (bit 44), 56 EPS_Suiciding (bit 55), 63 EPS_Aggroed (bit 62).

**XAIController** (XAIController > AIController > Controller > Actor > Object) has no faction field of its own:

| Field | Type | ClassDump | Meaning |
|---|---|---|---|
| CachedFactionAggroTable | Array<Struct<XOtherFactionAggroInformation>> | +0x02A4 | native copy of `Factions[pawn.FactionID].OtherFactionAggroTable` |
| CachedEnragedFactionAggroTable | Array<Struct<XOtherFactionAggroInformation>> | +0x02B0 | native copy of `Factions[pawn.MesmerizedFactionID].OtherFactionAggroTable` (empty until mesmerized) |
| InstancedPerception | Object<XAIPerceptionModel> (Transient) | +0x025C | |
| bIsSuspended | Bool (Transient) | +0x0254 | |
| Controller.Pawn | Object<Pawn> | +0x01FC | |

**XAIPerceptionModel** (> Object): `CurrentPerceptionState` Object<XAIPerceptionState> +0x0220 (equals `EnragedState` +0x017C, class `XAIEnragedPerceptionState`, while possessed (inferred from names)), `PrimaryTarget` Object<Actor> +0x0464, `PrimaryTargetFactionMember` Interface<XFactionMember> +0x0468, `FriendlyTarget` Object<XPawn>.

**Controller, PlayerController, XPlayerController, PlayerReplicationInfo:** no faction/team field is used. XPlayerController only has `bIsSafeFromHostiles` (Bool), `AIsAttackingFriendlyTargetsCauseCombat` (Bool). The player's faction is its pawn's `Faction = Players`.

**XTurret** (XTurret > XReactiveSkeletalMeshActor > XReactiveActor > Actor > Object):

| Field | Type | ClassDump | Meaning |
|---|---|---|---|
| VfTable_IXFactionMember | Struct<Pointer> | +0x1400 | |
| TurretStateInfo | Struct<TurretStateInfo> {TracerSocketIndex, AsyncHitTestHandle, TurretState Byte<EXTurretState>, TargetInfo, ConicCheck, TraceCheck, **Faction Name**} (Edit) | +0x1618 (Faction at +0x1660, from native code) | current faction name |
| FactionID | Byte (Transient) | +0x177D | current faction index (the getter returns this byte directly) |
| DefaultFaction | Name (Transient) | +0x179C | original faction (inferred: restored when a timed possession ends) |
| FactionToSetOnHacked | Name (Edit) | +0x17A4 | `Mesmerized` on all turret base archetypes |
| MesmerizePermanent | Bool (Transient) | +0x16E4 | |
| MesmerizeBeginTime / MesmerizeEndTime | Float (Edit) | +0x17C8 / +0x17CC | |
| KilledWhileMesmerizedByPawn | Object<XPawn> | +0x1820 | |
| bTargetableForAI | Bool (Edit) | +0x16E4 | class default True |
| TurretCreatorPlayer | Object<XPlayerController> (Transient) | +0x16F4 | |
| ReplicatedTurretState | Byte<EXTurretState> | +0x177C | 0 Invalid, 1 Deactivated, 2 Idle, 3 SpinningUp, 4 Active, 5 Suppressing, 6 Dead, 7 TrackingNeutral, 8 Disabled |
| TargetToFireAt | Object<Actor> (Transient) | +0x1784 | |
| XReactiveActor.MesmerizedByPawn | Object<XPawn> (Transient) | +0x0260 | who possessed it |
| XReactiveActor.bEnemyHealthBarDisplayingFriendly | Bool | +0x0254 | HUD shows it as friendly |
| XReactiveActor.StateFlags / ReplicatedStateFlags | Qword | +0x0E8C / +0x0E94 | state bits (bit meaning not read) |
| XReactiveActor.MaxHealth / CurrentHealth | Float | +0x04AC / +0x04B0 | turret health |
| XReactiveActor.HackingData | Struct<XHackData> {bIsHackable, bSpawnAsHacked, bHacked (Transient)} | +0x103C | |
| XReactiveActor.ReplicatedSubstantiationState | Byte<ESubstantiationState> | +0x047F | 0 None, 1 Exhausted, 2 Substantiated, 3 Focused, 4 Unsubstantiated, 5 SubTransition, 6 UnsubTransition, 7 FocusTransition, 8 UnfocusTransition |
| XReactiveActor.SubstantiateTearStateInfo | Struct {Substantiator Object<XPawn>, SubstantiationCount Int, SubstantiationState Byte, ...} | +0x0B44 | who opened the tear |

**XProtectionObjectiveActor** (> XReactiveSkeletalMeshActor > XReactiveActor > Actor > Object): `VfTable_IXFactionMember` +0x13FC, `Faction` Name (Edit) +0x1400, `bTargetableForAI` Bool (Edit, default True) +0x1408, `FactionID` Byte (Transient) +0x140C. No functions. Health = `XReactiveActor.CurrentHealth`. Placed instances: none in DLC\DLCA; one in the base game (`S_CHU_Zep_Top_Gam.TheWorld.PersistentLevel.XProtectionObjectiveActor_2`: Faction Founders, MaxHealth 30000, ImmuneToDamageByPlayers True).

**XSecurityCamera** (not in CitC): `FactionID` Byte +0x1732, `FactionName` Name +0x17CC. **XTrapBoltProjectile:** `Faction` Name +0x05B8, `FactionID` Byte +0x05C0.

**Spawners (who sets the faction of a spawned pawn):** `XAISpawner.SpawnInfo` Struct<AISpawnInfo> (+0x01FC; has `PawnArch` Object<XPawn>, `Faction` Name, `bGainsFactionMemberKnowledge`, `bGainsFactionMemberAggro`, `bIsDontShootMeTarget`, `Spawner`, ...); `XAIGroupSpawner.Faction` Name (+0x032C; `XAIRandomAppearanceGroupSpawner` inherits it); `XAIGammaPack.Faction` Name (+0x0048). Values found in every DLCA spawner:

| Package | Spawner class | Faction | Count |
|---|---|---|---|
| DCLA_ZEP_Wave1..15 (The O.P.S. Zeal) | XAIRandomAppearanceGroupSpawner | 'Founders - Assasins' | 69 |
| DLCA_ZEP_Game | XAIScriptedSpawner / XAIDeadSpawner | 'Founders - Assasins' | 5 / 3 |
| DLCA_BW_Game, DLCA_BW_Zep | XAIGroupSpawner | 'Vox Populi' (112), Founders (4) | |
| DLCA_EMP_Game | XAIGroupSpawner / XAIDeadSpawner | Founders | 119 / 6 |
| DLCA_TWN_Game, DLCA_TWN_Barge_A_Nar, DLCA_HUB_Gallery_Game | XAIScriptedSpawner | Founders | 111 / 2 / 1 |
| DLCA_EMP_Game (tear) | XSubstantiatableAISpawner | Mesmerized, PlayerAllies | 1 / 1 |

Kismet: `XSeqAct_ActorSetFaction` (FactionToSet Name; native) is used only in DLCA_ZEP_IntroCam_Nar (FactionToSet Founders / Catatonic on intro actors). `XSeqAct_AIAggroModify`, `XSeqAct_ChangeFactionTable`, `XSeqAct_ChangeFactionDamageModifiers` are not used in DLCA; `XSeqAct_AIAggroDefaultsModify` only in Elizabeth_Base.

How found: `pkg.py search 'Faction|Mesmer|Hostile|Enrage|Hacked|Allied|Friendl|Aggro|Betray|Charm|Convert|Team'`; `pkg.py class XPawn 'Faction|Mesmer|Aggro|PawnState|...'`; `pkg.py class XTurret`, `XReactiveActor`, `XAIController`, `XAIPerceptionModel`, `XProtectionObjectiveActor`; `pkg.py enum 'EXGameplayState|EXCharacterType|EXPlayerAggroStatus|EXTurretState|ESubstantiationState'`; awk over ClassDump.txt for the field names; `pkg.py props XCore.xxx 'Default__(XPawn|XTurret|XProtectionObjectiveActor|XSubstantiatableAISpawner)$'`; `pkg.py dump <pkg> 'Spawner$'` over the 22 DLCA spawner packages (script in scratch); `pkg.py kismet DLCA_ZEP_IntroCam_Nar.xxx '' ActorSetFaction`.

### 3. Native code (what possession really changes)

There is no script function for factions. These facts come from disassembling the exe on disk (read-only, `dumpbin /disasm /range`, exe SHA-256 BFE69D10...C4; addresses are image addresses at base 0x400000 and are given only as derivation notes, do not hardcode them):

| What | Where | Decoded behaviour |
|---|---|---|
| XPawn `IXFactionMember` vtable | 0x013BA69C (set in the XPawn constructor at +0x3D8) | slot +0x14 = get faction name, +0x18 = get faction ID, +0x1C = push aggro tables to the controller, +0x20 = recompute FactionID |
| Get faction ID (slot +0x18) | 0x00AAC820 | `if (CurrentMesmerizedLevel (+0x4CB8) > 0.0f || PawnStateFlags (+0x824) has bit 55 (state 0x38 = EPS_Suiciding)) return MesmerizedFactionID (+0x12BE); else return FactionID (+0x12BD);` |
| Get faction name (slot +0x14) | 0x00AAC7F0 | same test, returns `&MesmerizedFaction` (+0x5420) or `&Faction` (+0x5418) |
| "Is mesmerized" (`IXModifiedDamagee` slot +0x84) | 0x00AB5D60 | `return CurrentMesmerizedLevel > 0.0f` (constant at 0x01512B14 = 0.0) |
| "In state" (`IXDamagee` slot +0x34) | 0x00AB3590 | `state == 0 ? flags == 0 : (PawnStateFlags >> (state - 1)) & 1` |
| Recompute ID (slot +0x20) | 0x00AC3770 | `FactionID = WorldInfo(+0xA4).GameConfig(+0x574).CurrentFactionTable(+0x70).IndexOf(Faction)` |
| Table lookup | 0x00A91E00 -> 0x00A88430 | linear search of `Factions` (data +0x28, count +0x2C, stride 0x24) by FName; returns the index, 0xFF if none or no table |
| Start mesmerize (inside a larger XPawn function) | around 0x00ABE5F8-0x00ABE6F7 | sets `MesmerizePermanent` (mask 0x02000000 at +0x6E4), `CurrentMesmerizedLevel` (+0x4CB8); if no faction name is passed: `MesmerizedFaction = Faction; MesmerizedFactionID = FactionID`; else `MesmerizedFaction = <name>; MesmerizedFactionID = IndexOf(name)`; then calls slot +0x1C |
| Push aggro tables (slot +0x1C -> XAIController) | 0x00ABA330 -> 0x00B6DA00 | if `Pawn.Controller` (+0x218) is an AI controller: `CachedFactionAggroTable = Factions[FactionID].OtherFactionAggroTable; CachedEnragedFactionAggroTable = Factions[MesmerizedFactionID].OtherFactionAggroTable` |
| XTurret `IXFactionMember` | vtable 0x01406A94 (at +0x1400) | get name = `&TurretStateInfo.Faction` (+0x1660); get ID = `FactionID` (+0x177D), no mesmerize branch; recompute (0x00DC8430) = `FactionID = IndexOf(TurretStateInfo.Faction)` |

Consequences:
- A possessed pawn keeps its controller object (no re-possess; `XAIController.Possess/XPossess/UnPossess` are not involved (inferred: the mesmerize code only touches the fields above)).
- A possessed turret has its `TurretStateInfo.Faction` / `FactionID` rewritten (inferred from the single ID getter and the `DefaultFaction` backup field), so `XTurret.FactionID` alone is enough for turrets.
- Damage types that possess: `Arc_XMesmerize.DamageTypes.Enrage` (the Possession vigor projectile `Arc_XMesmerize.Projectiles.Plasmid_Enrage_Projectile`, weapon `Arc_XMesmerize.Weapons.Plasmid_EnrageBase`) and `Arc_XMesmerize.DamageTypes.Plasmid_MesmerizeTrap_Damage` (trap, `Arc_XMesmerize.Projectiles.Mesmerize_Trap_Projectile`), both: `bUsesSpecificMesmerizedFaction = True`, `MesmerizedFaction = Mesmerized`, `CanMesmerizeOrganicTargetsIfConditionExists = DTC_UpgradeTwo`, `DamageStimuli[0].StimulusType = DST_Enraging` (7). Also `Arc_XDamageTypes.Proc_Mesmerize` (gear proc; DST_Enraging, no specific faction -> the pawn keeps its own faction ID as mesmerized ID). XDamageType fields: `bUsesSpecificMesmerizedFaction` Bool +0x009C, `bDontHurtFriendlyFactionMembers` Bool +0x009C, `MesmerizedFaction` Name +0x0100, `CanMesmerizeOrganicTargetsIfConditionExists` / `CanMesmerizeMechanicalTargetsIfConditionExists` Byte<DamageTypeCondition> +0x010A / +0x010B, `PermanentMesmerizeRules` +0x010C.

Script-visible functions (all unnumbered natives, iNative 0; none is called through script by the game, so a ProcessEvent hook will not see them):

| Owner | Function | Flags | Use |
|---|---|---|---|
| XPawn | `Bool InPawnState(Byte<EXGameplayState> PawnState)` | Final, Native, Public | callable via ProcessEvent on the game thread; `InPawnState(22 /*EPS_MesmerizedAny*/)` |
| XPawn | `OnMesmerizeSuicideRequestFailed()` | Final, Native, Public | timer callback |
| XPawn | `ClientSetPawnState(Byte NewPawnState)` | Final, Net, NetReliable, Simulated, Native, Event, NetClient | not for the mod |
| XTurret | `OnMesmerizeBeginComplete()`, `OnMesmerizeTimeComplete()`, `OnMesmerizeStateEnd()` | Final, Native, Private | timer callbacks |
| XTurret | `EnableTurret()` | Final, Native, Public | |
| XAIPerceptionModel | `OnOtherFactionMemberDestroyed(Object<Actor> OtherActor)` | Final, Native, Private | |
| XSubstantiatableAISpawner | `OnAISpawned(Object<XPawn> SpawnedPawn)` | Native, Public | delegate target when the tear pawn spawns |
| XPawn | `OnPawnStatusChanged(Object<XPawn> Pawn, Byte<EPawnStatusChange> StatusChange)` | Public, Delegate (script) | status delegate; EPawnStatusChange 40 EPSC_EnteredMesmerizedState, 41 EPSC_LeftMesmerizedState. Registered with native `AddPawnStatusChangedDelegate(Delegate)`. Not seen by a ProcessEvent hook unless something binds a script delegate. |

How found: `pkg.py` helper over scriptdb.json (all functions whose name/params match `Faction|Mesmer|Enrage|Hostile|Friendly|Aggro|Hack|...`: only the ones above exist); byte scan of `.text` for the field displacements 0x12BD / 0x12BE / 0xEE5 / 0xEE6 / 0x37D (scratch `scan.py`), constructor vtable stores (scratch `vt.py`), then `dumpbin /nologo /disasm:nobytes /range:<a>,<b> BioShockInfinite.exe`; `pkg.py dump DLCA_ZEP_P.xxx '^XDamageType$'` + grep `MesmerizedFaction|DST_Enraging`.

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
| Crow / Zealot of the Lady ("MoCMan" = Murder of Crows) | `DLCA_Arc_MoCMan.DLCA_MoCMan_Pawn` <- `Arc_XAIMoCMan.MoCMan_Pawn` | XCT_MoCBeta | `DLCA_Arc_MoCMan.DLCA_MoCMan_Controller` | Founders | uses state EPS_MoCTeleporting (54) |
| Handyman | `DLCA_Arc_Handyman.DLCA_Handyman_Pawn` <- `Arc_XAIHandyman.CoreParts.Handyman_Pawn` | XCT_Handyman | `DLCA_Arc_Handyman.DLCA_Handyman_Controller` | Founders | bIsHighValueTarget True; AggroToAddWhenMesmerizeWearsOff 1000 |
| Motorized Patriot (enemy) | `DLCA_Arc_Patriot.DLCA_Patriot_Pawn` <- `Arc_XAIPatriot.Patriot_Pawn` | XCT_Patriot | `DLCA_Arc_Patriot.DLCA_Patriot_Controller` | Founders | bIsOrganic False; bChangeFactionOnHacked True; bMesmerizeOnHacked True; FactionToSetOnHacked Mesmerized; HackMesmerizeLevel 1 |
| Motorized Patriot (tear ally) | `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear` <- `Arc_XAIPatriot.Patriot_Pawn_Tear` <- `Arc_XAIPatriot.Patriot_Pawn` | XCT_Patriot | `Arc_XAIPatriot.Controllers.XAI_Patriot_Controller` | archetype Founders; spawner sets Mesmerized | see section 5 |
| Siren | `DLCA_Arc_Siren.DLCA_Siren_Pawn` <- `Arc_XAISiren.Siren_Pawn` | XCT_Siren | `DLCA_Arc_Siren.DLCA_Siren_Controller` | Founders | only in DLCA_EMP_Game and DLCA_ZEP_P; raised corpses: states EPS_Raising 42 / EPS_Undead 43 |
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
| `Arc_TearPrefabs.Turret_Sandbags_RPG.Turret_Sandbags_RPG_7Arc0`, `Arc_TearPrefabs.Turret_Statue_RPG.Turret_Statue_RPG_3Arc0` | -> Instantiable_RocketTurrret | archetype Founders; bSpawnAsHacked True -> becomes FactionToSetOnHacked = Mesmerized at spawn (inferred) | SubstantiateDisplayString 'ROCKET AUTOMATON' | tear ally (ZEP_Tear_Ship, BW_Barge_1, BW_Game, EMP_Game, TWN_Geo_Rooftops) |
| `Arc_XZeppelins.BombardmentTurretANarrow` / `..._BombardmentTurretAWide_BW2Gunship` / `DLCA_Arc_Turret.DLCA_Turret_BombardmentBW2Gunship` | chain | Founders | MaxHealth 1800; excluded from permanent possession by the Enrage damage type | enemy gunship turret (DLCA_BW_Barge_3, DLCA_EMP_Zep) |
| `Arc_TearPrefabs.Turret_Airship_Bombardment.Turret_Airship_Bombardment_Arc1` | -> `Arc_XSubstantiatableActors.Instantiable_BombardmentTurret` -> ... -> `Arc_XZeppelins.BombardmentTurretA_Shanty` | archetype Founders; bSpawnAsHacked True (-> Mesmerized, inferred) | 'BOMBARDMENT TURRET' | tear ally (DLCA_EMP_Game) |
| `Arc_XWeaponSlave.Turrets.WeaponSlaveTurret_Base` + `_Carbine/_Flak/_Gatling/_HandCannon/_MG/_Pistol/_RPG/_Shotgun/_Sniper/_VP_*` | root | **Players** | bTargetableForAI False; MaxHealth 0 | the player's own floating guns (a vigor/gear effect) - always ally |

Because several tear turrets rely on "spawn as hacked", **read `XTurret.FactionID` at run time, never the archetype name**.

How found: `awk` on exports_index.tsv (DLC\DLCA rows) for classes XPawn/XHumanoid/XHuman/XDLC2Pawn/XDLCCPawn, `*Controller`, XTurret, XSubstantiatableAISpawner, XProtectionObjectiveActor; `pkg.py dump DLCA_ZEP_P.xxx '^XHuman$'` (effective values resolved through the archetype chain by a scratch script); `pkg.py dump <pkg> '^XTurret$'` for DLCA_BW_P, DLCA_BW_Balloon_A, DLCA_BW_Barge_3, DLCA_EMP_Game, DLCA_TWN_Geo_Rooftops, DLCA_TWN_Balloon_A; q.py `subs Pawn` / `subs Controller` over scriptdb.json.

### 5. Tear-spawned allies

Tears = "substantiation". Interface `XCanSubstantiateTear` on `XReactiveActor` (so on XTurret and XSubstantiatableAISpawner). Player side: `XPlayerController.SubstantiatedObjectsList` Array<XWeakReference<XSubstantiatableActorGroup>>, `XPlayerController.XPerformSubstantiateObject()` (Bool, Final|Native|Public|K2Override, iNative 0), `ClientOnSubstantiationRequested(Object<Actor> SubstantiatedTearActor, Bool bWasSuccessful, Int ResourceCost, Float CooldownCaused)` (native net event). Kismet: `XSeqAct_SubstantiateObject` (ActorToSubstantiate, ActorsToSubstantiate, ShouldUnsubstantiate), events `XSeqEvent_ActorSubstantiated`, `XSeqEvent_ActorUnsubstantiated`, `XSeqEvent_SubstantiationRequested`.

**Turret allies** are the placed `XTurret` actor itself: it exists unsubstantiated (`ReplicatedSubstantiationState` = 4 ESS_Unsubstantiated) and becomes active when the tear is opened (2 ESS_Substantiated). Difference from an enemy turret: only `XTurret.FactionID` (1 Mesmerized or 15 PlayerAllies instead of 3/7), `HackingData.bHacked` (inferred), `bShowEnemyHealthBar False`.

**Patriot ally** = `XSubstantiatableAISpawner` (XSubstantiatableAISpawner > XReactiveSkeletalMeshActor > XReactiveActor > Actor > Object):

| Field | Type | ClassDump | Meaning |
|---|---|---|---|
| SpawnInfo | Struct<AISpawnInfo> (Edit) | +0x13FC | PawnArch, Faction, ... |
| SpawnFloatingSectionGuid | Struct<Guid> | +0x14E4 | |
| bShouldSnapToFloor | Bool (Edit) | +0x14F4 | |
| SpawnedAIsShouldBeMesmerized | Bool (Edit) | +0x14F4 | class default **True**, not overridden in DLCA |
| SpawnedPawnAttachmentSetSeed | Int (Transient) | +0x14F8 | |
| CurrentSpawnedPawn | Object<XPawn> (Transient) | +0x14FC | the ally pawn while it lives |
| SpawnedPawnInfo | Struct<XSpawnedPawnInfo> {Valid, Location, Rotation, FloatingSectionGuid, SpawnedActorGuid, Health} (Transient) | +0x1500 | |

Archetypes: `DLCA_Arc_TearPrefabs.DLCA_Patriot.Patriot_Arc0` (PawnArch `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear`, PawnAppearanceOverride `Arc_XAIAppearanceOverrides.AIAppearance_Patriot_Tear`) <- `Arc_XSubstantiatableActors.AIs.Substantiable_AI_Friendly_Patriot` (PawnArch `Arc_XAIPatriot.Patriot_Pawn`, **Faction Mesmerized**, 'HACKED MOTORIZED PATRIOT') <- `Arc_XSubstantiatableActors.AIs.Substantiatable_AI_Friendly_MG_Beta` (PawnArch `Arc_XAIMachineGunner.XAI_GunnerBeta_Pawn`, Faction PlayerAllies). Placed: `DLCA_EMP_Game...XSubstantiatableAISpawner_1`, `DLCA_EMP_Brg11...XSubstantiatableAISpawner_2`, one in DLCA_ZEP_Tear_Ext.

So a tear Patriot differs from an enemy Patriot by: `XPawn.Faction` = Mesmerized / `FactionID` = 1 (from `SpawnInfo.Faction`; inferred that the spawner applies it like the wave spawners do), `CurrentMesmerizedLevel > 0` + `MesmerizePermanent` (from `SpawnedAIsShouldBeMesmerized`; inferred), pawn archetype `..._Pawn_Tear` (ObjectArchetype), and it is referenced by a spawner's `CurrentSpawnedPawn`. When the tear closes it phases out: `PawnStateFlags` bit 44 (EPS_PhasingOut), `XPawn.TimeAfterPhaseOutToDespawn` 0.5.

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
- "Temporarily ally" (possessed enemy that will turn back or shoot itself) = `mesmerized && !MesmerizePermanent`; time left = `TimePawnWillUnMesmerize - WorldInfo.TimeSeconds` (inferred from the field names; check live once).
- Co-op consequence: the host's possession only shows up on the client if the mod sends it: at least `CurrentMesmerizedLevel`, `MesmerizedFactionID` (and `MesmerizedFaction`), `MesmerizePermanent`. Writing those three on a copy makes the copy's own faction getter answer "Mesmerized", but the AI aggro caches (`CachedEnragedFactionAggroTable`) and effects are only refreshed by the native mesmerize path, i.e. by really applying the damage type `Arc_XMesmerize.DamageTypes.Enrage` (not verified live).

### Not readable statically

- Whether `XPawn.ReplicatedPlayerPawnAggroStatus` is filled in single player, and the exact values of `CurrentMesmerizedLevel` during begin/end transitions: needs one live look (`tools/recon/live.py`) at a possessed enemy.
- Which code runs for "spawn as hacked" turrets (assumed to set `TurretStateInfo.Faction = FactionToSetOnHacked`): confirm live by reading `XTurret.FactionID` of an opened 'ROCKET AUTOMATON'.
- Bit meanings of `XReactiveActor.StateFlags` for turrets.


## Animation clips for the other player's stand-in (skyline, hang, jump, fall, land)

### Key answers
- The reference set `GenMale_Unarmed_Animations.GenMale_UA_Locomotion_AnimSet` (MorphemeAnimSet) has `RigID = -932567970`, `ReferenceRigIndex = 0`, 69 `TrackBoneNames`, 76 sequences. It already holds the jump / fall / land clips: `Leap_*`, `Falling_untitled`, `Falling_Controlled_*`, `LandMedium_untitled`, `LandHard_untitled`.
- Skyline riding clips for the same rig are in `GenMale_Unarmed_Animations.GenMale_UA_SkyLine_AnimSet` (MorphemeAnimSet, same RigID, identical 69-name TrackBoneNames list, 34 clips: `Tbar_StoppedIdle_untitled`, `TBar_*Mount*`, `TBar_Dismount*`, `TBarToTBar_Fall_Controlled_*`, `GroundToTBar_Fall_Controlled_*`, `TBar_LatchAndSwing_*`, `Tbar_Immelman_*`).
- Both sets are loaded in the CitC hub (in ObjectDump.txt, all 34 skyline sequences too) and are exported by every arena persistent package (`DLCA_ZEP_P`, `DLCA_BW_P`, `DLCA_EMP_P`, `DLCA_TWN_P`) and `DLCA_HUB_P`. They are `AnimSets[5]` (locomotion) and `AnimSets[3]` (skyline) on `Arc_XAIBase.XAI_HumanBase_Pawn.SkeletalMeshComponent0`, so they are present wherever a human AI archetype is.
- The lead `GenMale_Base_Animations.GenMale_Skyline_SA_AnimSet` is NOT a riding set: it has only 2 clips, `SA_SkylineMeleeGrab_untitled` and `Skyline_LLMelee_NeckSnap_untitled` (victim side of skyline melee). Same rig, loaded everywhere, but not useful for riding.
- There is no dedicated "hang from a hook" clip and no full-body "riding idle" loop for the GenMale rig anywhere in the game. The only full-body loop on the T-bar is `Tbar_StoppedIdle_untitled` (2.667 s); the two riding idles (`TBar_AdditiveFastRidingIdle_untitled`, `TBar_AdditiveSlowRidingIdle_untitled`) are additive (`bIsAdditive = True`) and must not be played as a base pose.
- Skyline clips need no weapon state: the unarmed (`_UA_`) set is the only one with T-bar body clips. Weapon sets only add `TBar_Fire_untitled` (additive, in `GenMale_MG_Weapon_AnimSet`) or alias it. `_SA_` in the set name stands with `SA_SkylineMeleeGrab` (a paired melee clip), not a weapon state (meaning of "SA" not readable statically).
- RigID and TrackBoneNames agree perfectly as a filter: all 403 sets with RigID -932567970 have the identical 69-name list, and no set with another RigID has it. Dangerous look-alikes: Handyman sets (RigID 231803985, also 69 bones, other names), `Silence_Animations.Silence_ChumpTurret_AS` (no RigID, also 69 bones, other names), `Chump_FaceAnimation.Face_Animation_AS` (79 bones, no RigID, loaded in hub), GenMale-named `*_MALECHUMPONLY` sets (no RigID, 79 bones), `GenMale_UA_ST_Exercise_AnimSet` (RigID 1723907855, 67 bones). "No RigID" = property not serialized; the class default (`Engine.Default__MorphemeAnimSet`) is `RigID = -1`, `ReferenceRigIndex = -1`, so such a set reads -1 at run time (inferred).
- Clip names all carry the suffix `_untitled` in `SequenceName`; sets also have `XSequenceAliasArray` (QuerySequence -> ActualSequence), so a lookup by name should check aliases too.

### 1. Classes and fields used

Parent chains: `MorphemeAnimSet > AnimSet > Object`; `MorphemeAnimSequence > AnimSequence > Object` (all package Engine).

| Owner class | Field | Type | ClassDump offset | Meaning |
|---|---|---|---|---|
| AnimSet | bAnimRotationOnly | Bool | +0x0028 | |
| AnimSet | TrackBoneNames | Array<Name> | +0x002C | bone track names (compare whole list) |
| AnimSet | Sequences | Array<Object<AnimSequence>> | +0x0038 | the clips (equals the child MorphemeAnimSequence exports) |
| AnimSet | UseTranslationBoneNames | Array<Name> | +0x008C | |
| AnimSet | ForceMeshTranslationBoneNames | Array<Name> | +0x0098 | |
| AnimSet | XSequenceAliasArray | Array<Struct<XAnimSequenceAlias>> | +0x00A4 | members `QuerySequence`, `ActualSequence` (Names) |
| AnimSet | XSequenceAliasMap | Map (Native, Transient) | +0x00B0 | runtime form of the alias array |
| MorphemeAnimSet | ReferenceRigIndex | Int | +0x029C | |
| MorphemeAnimSet | RigID | Int | +0x02A0 | |
| MorphemeAnimSet | Version | Int | +0x02A4 | 50333769 in the reference set |
| AnimSequence | SequenceName | Name | +0x0028 | clip name |
| AnimSequence | Notifies | Array<Struct<AnimNotifyEvent>> | +0x0030 | |
| AnimSequence | SequenceLength | Float | +0x0048 | seconds |
| AnimSequence | NumFrames | Int | +0x004C | |
| AnimSequence | RateScale | Float | +0x0050 | not serialized in any clip below (class default) |
| AnimSequence | bNoLoopingInterpolation | Bool | +0x0054 | |
| AnimSequence | bIsAdditive | Bool (Const) | +0x0054 (same dword; declared right after bNoLoopingInterpolation, so second bit, inferred) | additive clip: never play as base pose |
| AnimSequence | ExtractedMotion | Struct<XAnimMotion> | +0x0088 (56 bytes) | AnimLength, TranslationTotal, RotationTotal etc. (root motion summary; struct has 10 members) |

How found: `pkg.py class MorphemeAnimSet`, `class AnimSet`, `class AnimSequence`, `class MorphemeAnimSequence`; `grep -n -A12 '^class Engine\.\(MorphemeAnimSet\|AnimSet\|AnimSequence\) ' ClassDump.txt`.

### 2. The reference set

`GenMale_Unarmed_Animations.GenMale_UA_Locomotion_AnimSet` (class MorphemeAnimSet; export 9577 of `DLC\DLCA\CookedPCConsole_FR\DLCA_HUB_P.xxx`)

- `ReferenceRigIndex = 0`, `RigID = -932567970`, `Version = 50333769`, `bOverrideClothMaxDistanceScale = True`
- `UseTranslationBoneNames = [TrajectoryBone, GenericHumanPelvis, R_Grip, L_Grip]`
- `Sequences`: 76 (= its 76 child MorphemeAnimSequence exports); `XSequenceAliasArray`: 54 entries
- `TrackBoneNames` (69, in order): Scene_Root, GenMaleRoot, TrajectoryBone, GenericHumanLFoot_IkTarget, GenericHumanRFoot_IkTarget, GenericHumanLPalm_IKTarget, GenericHumanRPalm_IKTarget, GenericHumanPelvis_offset, GenericHumanPelvis, GenericHumanLThigh, GenericHumanLCalf, GenericHumanLFoot, GenericHumanLToe1, GenericHumanRThigh, GenericHumanRCalf, GenericHumanRFoot, GenericHumanRToe1, GenericHumanSpine1, GenericHumanSpine2, GenericHumanSpine3, GenericHumanRibcage, Back_Grip, GenericHumanLCollarbone, GenericHumanLUpperarm, GenericHumanLUpperarm2, GenericHumanLForearm1, GenericHumanLForearm2, GenericHumanLPalm, L_Grip, GenericHumanLDigit11..13, 21..23, 31..33, 41..43, 51..53 (15), GenericHumanRCollarbone, GenericHumanRUpperarm, GenericHumanRUpperarm2, GenericHumanRForearm1, GenericHumanRForearm2, GenericHumanRPalm, R_Grip, GenericHumanLPalm_WpnIKTarget, GenericHumanRDigit11..13, 21..23, 31..33, 41..43, 51..53 (15), GenericHumanNeck, GenericHumanHead.

All 76 `SequenceName` values (length s / NumFrames; ADD = bIsAdditive):
Falling_Controlled_Base_untitled 3.000/45, Falling_Controlled_Up45_untitled 3.000/45, Falling_untitled 2.667/40, GetUpBack_untitled 1.333/41, GetUpStomach_untitled 0.867/13, IdleBase_untitled 3.000/45, IdleToRun{,L,R,L90,R90,L180,R180}_untitled 0.567/8, IdleToWalk{,L,R,L90,R90,L180,R180}_untitled 0.567/18, LandHard_untitled 0.267/9, LandLight_untitled 0.400/6 ADD, LandMedium_untitled 0.267/9, LeanL_untitled 0.033/1 ADD, LeanR_untitled 0.033/1 ADD, Leap_Intro_Fwd_untitled 0.267/9, Leap_Intro_L180_untitled 0.400/12, Leap_Intro_L90_untitled 0.267/9, Leap_Intro_R180_untitled 0.400/12, Leap_Intro_R90_untitled 0.267/9, Leap_Recovery_Fwd_untitled 0.300/10, Leap_Recovery_L90_untitled 0.933/14, Leap_Recovery_R90_untitled 0.933/14, Leap_Takeoff_Fwd_untitled 0.167/6, Leap_untitled 0.467/15, RunFwdToIdleL_TurnL180 / L90 0.567/8, RunFwdToIdleL_TurnLBase 0.933/14, RunFwdToIdleR_TurnR180 / R90 0.567/8, RunFwdToIdleR_TurnRBase 0.933/29, RunFwd_untitled 0.600/9, RunToIdle_untitled 0.533/8, SprintFwdToIdleL_Turn{L180,L90,LBase} 0.933/14, SprintFwdToIdleR_Turn{R180,R90,RBase} 0.933/14, SprintFwd_untitled 0.600/9, TurnInPlaceL180 1.667/25, TurnInPlaceL90 1.333/20, TurnInPlaceR180 1.067/16, TurnInPlaceR90 1.333/20, WalkFWD_BankL / BankR 1.133/35, WalkFwdToIdleL_Turn{L180,L90,LBase,R180,R90} 0.700/22, WalkFwdToIdleR_Turn{L180,L90,R180,R90,RBase} 0.700/22, WalkFwd_InclineDOWN / InclineUP 1.133/35, WalkFwd_untitled 1.133/17, WalkToIdleL_untitled 0.533/8, WalkToIdle_untitled 0.533/8, runFWD_BankL / BankR 0.600/19, runFWD_InclineDOWN / InclineUP 0.600/19, xx_OneFrameAdditive_xx_untitled 0.033/1 ADD, _PLACEHOLDER_PLEASE_DELETE_WHEN_NOT_ALIASED__untitled 1.000/15, _PLACEHOLDER_PLEASE_DELETE_WHEN_NOT_ALIASED_Additive__untitled 1.000/15 ADD. (Every name ends in `_untitled`; shortened above only inside the brace groups.)

Relevant alias: `Falling_Controlled_Down45_untitled -> Falling_Controlled_Base_untitled`. The other 53 aliases: 18 mirror left/right `*ToIdle*_Turn*` clips; the rest map variants onto base clips (`WalkFwdB/C/D`, `WalkFwd_Initial`, `RunToWalkTransition` -> `WalkFwd_untitled`; `RunFwd_B/_C/_Aggressive/_Evasive/_Scared/_Initial` -> `RunFwd_untitled`; `SprintFwdB`, `SprintFwd_Initial/_BankL/_BankR` -> `SprintFwd_untitled`; `RunToIdleL`, `SprintToIdle`, `SprintToIdleL` -> `RunToIdle_untitled`; `IdleToSprint*` -> `IdleToRun*`; `SprintBwd`, `RunBwd`, `WalkBwd` -> `IdleBase_untitled`; `LookUp/Down/Left/Right` -> `_PLACEHOLDER_PLEASE_DELETE_WHEN_NOT_ALIASED_Additive__untitled`; `RunFwd_/WalkFwd_RandomAdditiveAnim_A/_B` -> `xx_OneFrameAdditive_xx_untitled`; all names end in `_untitled`). Note: there is no backwards walk/run clip (aliased to the idle), and no `Falling_Controlled_Up90/Down90` in this set.

NumFrames is not a constant frame rate (e.g. 3.000 s / 45 and 0.267 s / 9): use `SequenceLength` for timing.

How found: `grep 'GenMale_UA_Locomotion_AnimSet' exports_index.tsv`; `pkg.py props DLCA_HUB_P.xxx 'GenMale_UA_Locomotion_AnimSet$' --depth 2`; `pkg.py props DLCA_HUB_P.xxx 'GenMale_UA_Locomotion_AnimSet\.MorphemeAnimSequence' --depth 1`.

### 3. Survey method and rig groups

Every AnimSet / MorphemeAnimSet export in the export index was read once (1,039 unique set paths: 967 MorphemeAnimSet, 72 AnimSet; 4,367 unique clips; 0 read errors). The clip count of a set is the same in every package that exports it (no per-package stripping), so one read per set is valid. `Sequences` always equals the set's child sequence exports.

| RigID | Bones | Sets | In hub | What (first bones) |
|---|---|---|---|---|
| -932567970 | 69 | 403 | 52 | generic human: GenMale*, GenFemale*, GenChild*, scene sets (Scene_Root, GenMaleRoot, TrajectoryBone) - all 403 have the identical TrackBoneNames list |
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

Why the first seven sets are everywhere: `Arc_XAIBase.XAI_HumanBase_Pawn.SkeletalMeshComponent0` (class XSkeletalMeshComponent, archetype `Arc_XBasePawns.XBaseHuman.SkeletalMeshComponent0`; DLCA_HUB_P#128) has `StartingMorphemeAnimSetName = GenMale`, `AnimTreeTemplate = GenCharacters_Network.GenCharacters_Network`, `PhysicsAsset = Gen_PhysicsAssets.GenMale_PhysicsAsset`, `Translation = (X=0, Y=0, Z=-138)` and
`AnimSets = [0] GenMale_Base_Animations.GenMale_Base_AnimSet, [1] GenMale_Unarmed_Animations.GenMale_UA_Crouch_AnimSet, [2] ...GenMale_UA_HitEffects_AnimSet, [3] ...GenMale_UA_SkyLine_AnimSet, [4] ...GenMale_UA_States_AnimSet, [5] ...GenMale_UA_Locomotion_AnimSet, [6] ...GenMale_UA_Flinches_AnimSet, [7] GenMale_Base_Animations.GenMale_Skyline_SA_AnimSet, [8] GenMale_Base_Animations.GenMale_Skyhook_Finishers_AnimSet`.

How found: `p1d_clips\an4.py`; `pkg.py props DLCA_HUB_P.xxx 'Arc_XAIBase\.XAI_HumanBase_Pawn\.SkeletalMeshComponent0$' --depth 3`; `p1d_clips\refs.py` (scans all DLCA_HUB_P exports for references to the set paths: only that component refers to them).

#### 4.1 `GenMale_Unarmed_Animations.GenMale_UA_SkyLine_AnimSet` (all 34 clips)

`UseTranslationBoneNames = [GenericHumanPelvis, TrajectoryBone, L_Grip, R_Grip]`. One alias: `TBar_Mount_Jump_untitled -> TBar_JumpToMount_Far_untitled`. Object = export name under the set (same in every package).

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
| GenMale_Reactions_Animset | Reaction_*_Fall_* (14 clips) | 1.3-3.0 | | knock-down falls on the ground, with root motion: not air falls |
| TownCenter_Fair_SkyHookCop.SkyHook_Cop | SkyHook_Cop_Idle_untitled; SkyHook_Cop_Loop_A / _B / _C_untitled | 3.000; 5.000 / 5.000 / 4.000 | 91; 151 / 151 / 121 | cop showing the hook; campaign only (S_TWN_FairStreet_Nar) |
| LuteceTower_Exchange_GenMale | Male_JumpAcross_untitled | 2.667 | 81 | scene clip; campaign only |

Sets that matched by name only and contain nothing useful: `Fink_DockWorkers.Fink_DockWorkers_DirectingCargo` (GivingDirections_SkylineCargo_*), `GenMale_UA_RailLean*_AnimSet`, `GenMale_UA_ST_BeachRail_AnimSet`, `GenMale_UA_StatueFalling*`, `GenMale_UA_PointingAtSky` (leaning on railings / watching; all campaign only except `GenMale_UA_RailLean_AnimSet` in the hub).

How found: `p1d_clips\an4.py` (output in `p1d_clips\an4.out`), `p1d_clips\an3.py <set path>...` for full clip lists.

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
| Jump (take-off) | 1 | GenMale_Unarmed_Animations.GenMale_UA_Locomotion_AnimSet | Leap_Takeoff_Fwd_untitled, then Leap_untitled | 0.167, 0.467 | hub + all arenas |
| | 2 | same | Leap_Intro_Fwd_untitled | 0.267 | hub + all arenas |
| Jump towards a rail / hook | 1 | GenMale_Unarmed_Animations.GenMale_UA_SkyLine_AnimSet | GroundToTBar_Fall_Controlled_Base_untitled (Up45 / Up90 / Down45 / Down90 variants by pitch) | 3.000 | hub + all arenas |
| Fall loop | 1 | GenMale_Unarmed_Animations.GenMale_UA_Locomotion_AnimSet | Falling_Controlled_Base_untitled | 3.000 | hub + all arenas |
| | 2 | same | Falling_untitled (flailing) | 2.667 | hub + all arenas |
| Land | 1 | same | LandMedium_untitled | 0.267 | hub + all arenas |
| | 2 | same | LandHard_untitled | 0.267 | hub + all arenas |
| | 3 | GenMale_Melee_Animations.GenMale_ME_Locomotion_AnimSet | LandHard_untitled (1.000) / LandMedium_untitled (0.667) - longer, melee stance | | hub, ZEP_P, BW_P; EMP / TWN only with DLCA_EMP_Game / DLCA_TWN_Game |
| | never | GenMale_UA_Locomotion_AnimSet | LandLight_untitled | 0.400 | additive |

Which clip the game itself uses for each skyline state is decided inside the Morpheme network `GenCharacters_Network.GenCharacters_Network` (compiled): not readable statically; the "use" column is by clip name (inferred).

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


