# Clash in the Clouds arenas for 0.11.0 (static recon, 2026-12-14) — INTERIM

**Interim version.** Two of the six Part 2 sections are here: the package map with hub streaming and the four paintings (2a, 2b), and the global enemy archetype table (2c). They have not been through the second-agent check yet. Still to come: one section per arena (ZEP, BW, EMP, TWN: levels, waves 1 to 15, floating sections, skylines, tears, Elizabeth, "Prepare for battle" and the armory door), then a verified and merged version of this file.

- Game build: Steam build 26635214, CL 29795. Sources: the DLC\DLCA and base cooked packages, read with `tools/recon/pkg.py`, and the hub's ObjectDump.txt of 2026-12-11. Nothing here was seen in the running game; it is all static unless marked.
- Positions are `XPrivateLocalLocation`, local to the actor's floating section.

## Package map, hub streaming and the four arena paintings

**Key answers**

- `DLCA_Master_P` has **no LevelStreaming objects at all**. It swaps one "sub-persistent" map at a time with `SeqAct_PrepareMapChange` (MainLevelName) -> `SeqAct_CommitMapChange`: `DLCA_HUB_P`, `DLCA_Zep_p`, `DLCA_Bw_p`, `DLCA_Twn_p`, `DLCA_Emp_p`, `DLCA_RESET_LEVEL_P`. Each is started by a remote event: `'Load DLCA Hub'`, `'load DLCA_ZEP_P'`, `'Load DLCA_BW_P'`, `'load DLCA_twn_p'`, `'Load DLCA_EMP_P'`, `'load DLCA_Reset_Level_P'`. The streaming lists live in each `DLCA_<X>_P.TheWorld` (XWorldInfo.StreamingLevelsWrapper).
- Hub = 24 loaded levels: `DLCA_Master_P`, `DLCA_HUB_P` + 22 `LevelStreamingAlwaysLoaded` (list in 2a-ii). Confirmed against the run-time ObjectDump. At run time the loaded sub-persistent shows up as `Transient.LevelStreamingPersistent_DLCA_HUB_P`.
- BW, EMP and TWN each have **two** invisible buttons in their Transition level, 16-36 units apart: an **UNLOCK** button (enabled by default) and a **GO TO** button (`bUseDisabled=True` by default). ZEP has only a GO TO button. All are `XReactiveStaticMeshActor`, archetype `Arc_XReactiveActors.Button` (hidden mesh `Horse_Carriage.Meshes.Horse_Carriage_Lamp`, no scale set, max use distance about 570).
- Unlock prices: **BW $250, TWN $500, EMP $1000** (TWN is 500 in the data, not 250/1000). No modal dialog: Use on the UNLOCK button -> `XSeqAct_GetCurrency` -> `SeqCond_CompareInt` (>= price) -> `XSeqAct_AdjustCurrency` (-price) -> `XSeqAct_ToggleReactiveActorUse` DisableUse on the UNLOCK button, EnableUse on the GO TO button -> remote event `TurnOn<X>Light`. Too poor: banner 'Insufficient Funds' (`HMC_DLCA_InsufficientFunds`).
- **Run-time lock test: read `bUseDisabled` of the GO TO button** (False = arena open). Cross-check: the UNLOCK button's `bUseDisabled` is True once bought. There is no Kismet variable, quest or stat for "arena unlocked"; the state is only these two actors' flags, kept by the checkpoint save (the four Transition levels are on the saved-levels whitelist) (inferred: persistence itself is native).
- ZEP starter gate: `EnableZepButton` is sent by `DLCA_Hub_Game` `SeqAct_AndGate_1`, fed by **two** `SeqEvent_Destroyed`: `XLootContainerKAsset_0` (pistol, at 52038.0, -17925.9, 5380.0) **and** `XLootContainerKActor_2` (shield tonic, at 52009.5, -17898.0, 5377.2). Both must be taken (inferred from AndGate semantics). `XLootContainerKActor_0` (the vigor) is not part of the gate.
- Main menu entry: `DLCA__XEngine.ini` `[XCore.XGameEngine] +DLCBundleData=(DLCName="DLCA", UniqueDLCID=1, FirstMapName="DLCA_Master_P", NumBookmarks=0, CheckpointDisplayInfoPath="DLCA_CheckpointInfo.DLCACheckpointDisplayInfo", AutoLoadLastCheckpointIfExists=true)`. Checkpoint lookup names: `DLCA` (new game), `DLCA_Save`, `DLCA_01` TWN, `DLCA_02` BW, `DLCA_03` EMP, `DLCA_04` ZEP, `ReturnToMain`. No `XSeqAct_LoadGameFromMainMenu` exists in any DLCA package.
- Each arena's `DLCA_<X>_P` also streams its own `DLCA_<X>_Transition` (always loaded), so the painting buttons and the "back to hub" Kismet exist inside the arena too.

---

### 2a-i. Package list (DLC\DLCA\CookedPCConsole_FR)

195 `.xxx` (471,814,728 bytes), 79 `.tfc` (8,417,790,375 bytes), `ContentVersion.txt` (19 bytes, "2026-11-12 19:14:16"). Sizes in bytes after each name.

**Hub (15 files, 84,192,818)**
DLCA_Master_P 12736151, DLCA_HUB_P 69416477, DLCA_HUB_P_PLV_SF 7893, DLCA_Hub_Game 56869, DLCA_HUB_Gallery_Game 157554, DLCA_Hub_Kyn 107032, DLCA_Hub_Liz 16131, DLCA_Hub_LutLab_Game 10918, DLCA_Hub_LutLab_Liz 8884, DLCA_HUB_LutLab_Geo 320464, DLCA_EMP_LutLab_Sound 7641 (hub level despite the name), DLCA_Hub_Sound 9540, DLCA_Hub_SoundProp 9318, DLCA_Museum_Geo 509391, DLCA_Office_Geo 818555

**Shared / common (20 files, 30,857,548)**
AIVO 5761, DLCA_Achievements 16120 (Kismet: quest/loot awards on wave patterns; the achievement side is online/achievements, skipped), DLCA_Armory_Geo 344675, DLCA_Armory_Res 15007, DLCA_Armory_Weapons 6054, DLCA_CashAwards 67707, DLCA_CheckpointInfo_SF 6103, DLCA_Critical 19354, DLCA_CriticalVolumes 15196, DLCA_GlobalXItemDatabase_SF 1110356, DLCA_Loading_SF 567024, DLCA_Reset_Level_P 13170015, DLCA_Reset_Level_Kyn 6780, DLCA_Sound_Global 24740, DLCA_VO_Patriot 4815, Elizabeth_AdultLiz 5264, Elizabeth_Awareness 24923, Elizabeth_Base 21725, GuidCache_dlca 76005, dlca_CoalescedItems 15349924

**ZEP (38 files, 68,817,662)**
DLCA_ZEP_P 66083993, DLCA_ZEP_P_FWIT_SF 2991, DLCA_ZEP_P_PLV_SF 150029, DLCA_ZEP_Game 89196, DLCA_ZEP_Geo 555994, DLCA_ZEP_Kyn 252847, DLCA_ZEP_Transition 7883, DLCA_ZEP_Tear_Ext 69259, DCLA_ZEP_Tear_Ship 52516, DLCA_ZEP_Armory_Game 23596, DLCA_ZEP_Armory_Item 21227, DLCA_ZEP_Armory_Kyn 15794, DLCA_ZEP_DockingStation 303030, DLCA_ZEP_IntroBarge 28463, DLCA_ZEP_IntroCam_Geo_Nar 873996, DLCA_ZEP_IntroCam_Nar 18023, DLCA_ZEP_KToken 3213, DLCA_ZEP_Sky 28153, DLCA_ZEP_SkyBx 9873, DLCA_ZEP_Skyline 71356, DLCA_ZEP_SoundProp 15278, DLCA_Zep_Barge01 47144, DLCA_Zep_Sound 12261, DCLA_ZEP_Wave1 5521, Wave2 5573, Wave3 5526, Wave4 5619, Wave5 5217, Wave6 5879, Wave7 5578, Wave8 5604, Wave9 5484, Wave10 3222, Wave11 5821, Wave12 5707, Wave13 5760, Wave14 5428, Wave15 5608

**BW (36 files, 78,561,997)**
DLCA_BW_P 59869555, DLCA_BW_P_FWIT_SF 3433, DLCA_BW_P_PLV_SF 34397, DLCA_BW_Game 220203, DLCA_BW_Game2 46454, DLCA_BW_Game3 11061, DLCA_BW_Geo 4484235, DLCA_BW_Geo2 1627893, DLCA_BW_Geo3 3217, DLCA_BW_Kyn 428045, DLCA_BW_Transition 9945, DLCA_BW_Armory_Game 53891, DLCA_BW_Armory_Item 21157, DLCA_BW_Armory_Kyn 15855, DLCA_BW_Balloon_A 7693, DLCA_BW_Balloon_B 3288, DLCA_BW_Barge_1 648599, Barge_2 578275, Barge_3 668967, Barge_4 694539, Barge_5 690236, Barge_A 473858, Barge_B 578798, Barge_C 582310, DLCA_BW_Float 5231, DLCA_BW_IntroBarge 3287, DLCA_BW_IntroCam_Geo_Nar 525652, DLCA_BW_IntroCam_Nar 32775, DLCA_BW_Liz_Tears 9583, DLCA_BW_SL 17451, DLCA_BW_Sky 8993, DLCA_BW_Sound 10962, DLCA_BW_TurretBall_1 6815, DLCA_BW_Vista 2750549, DLCA_BW_Zep 3421212, DLCA_BW_Zep_Sound 13583

**EMP (38 files, 114,028,520)**
DLCA_EMP_P 40746758, DLCA_EMP_P_FWIT_SF 3771, DLCA_EMP_P_PLV_SF 373191, DLCA_EMP_Game 20402455, DLCA_EMP_GameB 1868426, DLCA_EMP_GeoA 3426314, DLCA_EMP_GeoB 8099652, DLCA_EMP_Kyn 983039, DLCA_EMP_Transition 9899, DLCA_EMP_Armory_Game 23236, DLCA_EMP_Armory_Item 21018, DLCA_EMP_Armory_Kyn 15787, DLCA_EMP_Brg1 481319, Brg2 561145, Brg3 589914, Brg4 586973, Brg5 779816, Brg6 778129, Brg7 1497885, Brg8Corpse 4037297, Brg9Corpse 4711583, Brg10Corpse 3994055, Brg11 5096766, Brg12 1789308, Brg13 1496961, Brg14 781565, Brg15 478256, DLCA_EMP_IntroCam_Geo_Nar 526080, DLCA_EMP_IntroCam_Nar 13205, DLCA_EMP_SL 74221, DLCA_EMP_Sky 1876847, DLCA_EMP_Sound 11505, DLCA_EMP_SoundProp 17957, DLCA_EMP_Turret1 1072887, Turret2 1067892, Turret3 1072053, DLCA_EMP_Zep 4647379, DLCA_EMP_Zep_Sound 13976

**TWN (48 files, 95,356,183)**
DLCA_TWN_P 41112874, DLCA_TWN_PPrm_SF 2647, DLCA_TWN_P_FWIT_SF 4015, DLCA_TWN_P_PLV_SF 181774, DLCA_TWN_Game 13054285, DLCA_TWN_FloatControl 67926, DLCA_TWN_Geo 1518332, DLCA_TWN_Geo_Atrium 7292900, DLCA_TWN_Geo_Hotel 6268929, DLCA_TWN_Geo_Rooftops 4668229, DLCA_TWN_Geo_Skyline 85985, DLCA_TWN_Geo_Sound 13356, DLCA_TWN_geo_bg1 508754, DLCA_TWN_geo_bg2 807827, DLCA_TWN_Kyn 434020, DLCA_TWN_Transition 9912, DLCA_TWN_Armory_Game 25610, DLCA_TWN_Armory_Item 21206, DLCA_TWN_Armory_Kyn 15912, DLCA_TWN_BHook_A 483410, BHook_B 483298, BHook_C 483379, DLCA_TWN_Balloon_A 720590, Balloon_B 720573, Balloon_C 720579, Balloon_D 720579, DLCA_TWN_Barge_A 477928, Barge_A_Nar 3519417, Barge_B 478244, Barge_B_Nar 476734, Barge_C 478155, Barge_D 657033, Barge_E 657080, Barge_F 602913, Barge_G 656934, Barge_H 478317, Barge_I 475982, Barge_J 475984, DLCA_TWN_Barge_Sound 3223, DLCA_TWN_Bloon_Tear_1 1070322, Bloon_Tear_2 1067492, Bloon_Tear_3 1070783, Bloon_Tear_4 1070350, DLCA_TWN_IntroCam_Geo_Nar 526106, DLCA_TWN_IntroCam_Nar 15683, DLCA_TWN_Sky 636917, DLCA_TWN_SoundProp 9483, DLCA_TWN_Sound_Global 24202

Every level package on disk is named by some `DLCA_<X>_P` streaming list; the only non-streamed ones are the `_P` maps themselves, the `_SF` seek-free packages, `GuidCache_dlca` and `dlca_CoalescedItems`.

How found: `ls -l` of the folder; grouping script in the scratch dir (`group.py`); cross-check of names against all `PackageName =` values from `pkg.py dump DLCA_<X>_P.xxx 'LevelStreaming|^XWorldInfo$'`.

### 2a-ii. Streaming

**DLCA_Master_P** (XWorldInfo_0: GameInfoArchetype `DLCA_Arc_General.DLCAGameInfo_Base` (ChallengeMapType ECMT_Master), GameConfigArchetype `DLCA_Arc_General.DLCA_GameConfig`; PlayerStart_0 at 0, 0, 2.5). World contents: one BlockingVolume, PlayerStart, Main_Sequence. Zero LevelStreaming exports.

Main_Sequence (`DLCA_Master_P.TheWorld.PersistentLevel.Main_Sequence`):

| Remote event (XSeqEvent_RemoteEvent) | -> SeqAct_PrepareMapChange (MainLevelName) | 'Finished' -> | also fires |
|---|---|---|---|
| `'Load DLCA Hub'` (_0); also `SeqEvent_LevelLoaded_0` directly | _1 `DLCA_HUB_P` | SeqAct_CommitMapChange_0 -> XSeqAct_SpawnPlayer_1 | `SetQuickPlayVar` |
| `'load DLCA_ZEP_P'` (_6) | _4 `DLCA_Zep_p` | CommitMapChange_2 | `SetQuickPlayVar` |
| `'Load DLCA_BW_P'` (_15) | _2 `DLCA_Bw_p` | CommitMapChange_4 | `SetQuickPlayVar` |
| `'load DLCA_twn_p'` (_4) | _0 `DLCA_Twn_p` | CommitMapChange_3 | `SetQuickPlayVar` |
| `'Load DLCA_EMP_P'` (_10) | _3 `DLCA_Emp_p` | CommitMapChange_5 | `SetQuickPlayVar` |
| `'load DLCA_Reset_Level_P'` (_8) | _35 `DLCA_RESET_LEVEL_P` | CommitMapChange_1 | `SetQuickPlayVar` |

- All CommitMapChange ops have `bHACKAutoSpawnThePlayer=False`; no `InitiallyLoadedSecondaryLevelNames` set on any PrepareMapChange.
- Only the hub commit continues: `XSeqAct_SpawnPlayer_1` (PawnArchetype `DLCA_Arc_General.DLCA_XPlayerPawn`) -> `XSeqAct_AwardLoot_14` (Arc_XLoot.Loot_LoadoutSlot_Gear_SP_Brain/Arms/Heart/Lungs) -> `SeqAct_WaitForLevelsVisible_0` [DLCA_Achievements] -> remote event `AwardInitialAchievementQuests`.
- `SetQuickPlayVar` -> `SeqAct_SetBool_0` sets named var `bLoadoutDebugSet` = True.
- `XSeqEvent_LoadingScreenClosed_0` [DLCA] -> `XSeqAct_ShowLoadingScreen_0` input 1 (Close), lookup `DLCA`.
- Named Kismet variables that live in Master_P's Main_Sequence (reachable from any level through SeqVar_Named): Bool `ZEP_BRC01..15`, `BW_BRC01`, `BW_BRC02`, `Room2_BRC03` (sic), `BW_BRC04..15`, `TWN_BRC01..15`, `EMP_BRC01..15`, `ZEP_AllWavesComplete`, `BW_AllWavesComplete`, `TWN_AllWavesComplete`, `EMP_AllWavesComplete`, `PlayerFailedMap`, `bLoadoutDebugSet`; Int `'Tier 1-4'` (SeqVar_Int_0); Object `current_wave_teleport_marker` (SeqVar_Object_0). Path form: `DLCA_Master_P.TheWorld.PersistentLevel.Main_Sequence.SeqVar_Bool_67` = ZEP_AllWavesComplete (65 BW, 66 EMP, 68 TWN, 60 PlayerFailedMap, 64 bLoadoutDebugSet).

**DLCA_Reset_Level_P** (arena restart hop; GameInfo `DLCAGameInfo_Hub`): streams DLCA_Reset_Level_Kyn, Elizabeth_Awareness, Elizabeth_Base (all AlwaysLoaded). Kismet: LevelLoaded -> teleport player to XMarker_1 (0, 0, 136.4) -> (Elizabeth to XMarker_0 if active) -> ForceGarbageCollection -> `SeqAct_Switch_0` on named Int `'Tier 1-4'`: 1 -> `'load DLCA_ZEP_P'`, 2 -> `'Load DLCA_BW_P'`, 3 -> `'load DLCA_twn_p'`, 4 -> `'Load DLCA_EMP_P'`. Who sets `'Tier 1-4'` and who sends `'load DLCA_Reset_Level_P'`: arena side (not in the hub levels).

**DLCA_HUB_P** (XWorldInfo_0: GameInfoArchetype `DLCA_Arc_General.DLCAGameInfo_Hub` (ECMT_Hub), GameConfigArchetype `Arc_XGameConfig.SPGameConfig`; PlayerStart_0 at 52405.6, -18128.6, 5374.5 yaw 24576). 22 streaming levels, **all class `LevelStreamingAlwaysLoaded`**, no Kismet-streamed levels, no bShouldBeLoaded/bShouldBeVisible/bLocked set (they are transient; AlwaysLoaded levels are loaded and visible with their persistent map). Object paths are `DLCA_HUB_P.TheWorld.LevelStreamingAlwaysLoaded_<n>`:

| n | PackageName | XLevelStreamingGroup |
|---|---|---|
| 0 | AIVO | 'ALWAYS LOADED' |
| 1 | Elizabeth_AdultLiz | 'ALWAYS LOADED' |
| 2 | Elizabeth_Awareness | 'ALWAYS LOADED' |
| 3 | Elizabeth_Base | 'ALWAYS LOADED' |
| 4 | DLCA_CashAwards | 'ALWAYS LOADED' |
| 20 | DLCA_Achievements | 'ALWAYS LOADED', Museum |
| 7 | DLCA_Hub_Game | Office |
| 8 | DLCA_Hub_Kyn | Office |
| 16 | DLCA_Hub_SoundProp | Office |
| 18 | DLCA_Office_Geo | Office |
| 15 | DLCA_Hub_Sound | Office |
| 5 | DLCA_Hub_Liz | Office |
| 12 | DLCA_TWN_Transition | 'Transition Levels' |
| 11 | DLCA_BW_Transition | 'Transition Levels' |
| 13 | DLCA_EMP_Transition | 'Transition Levels' |
| 14 | DLCA_ZEP_Transition | 'Transition Levels' |
| 17 | DLCA_Museum_Geo | Museum |
| 10 | DLCA_HUB_Gallery_Game | Museum |
| 6 | DLCA_HUB_LutLab_Geo | LuteceLabs |
| 19 | DLCA_Hub_LutLab_Game | LuteceLabs |
| 9 | DLCA_EMP_LutLab_Sound | LuteceLabs |
| 21 | DLCA_Hub_LutLab_Liz | LuteceLabs |

(Group `NotInShipping` is empty.) Not loaded in the hub: `DLCA_Critical`, `DLCA_CriticalVolumes`, `DLCA_Sound_Global`, `DLCA_Armory_*`. Run-time check (ObjectDump.txt, hub): exactly these 22 + DLCA_Master_P + DLCA_HUB_P have a `Level ...TheWorld.PersistentLevel`; the sub-persistent appears as `LevelStreamingPersistent Transient.LevelStreamingPersistent_DLCA_HUB_P`; active game info `DLCA_Master_P.TheWorld.PersistentLevel.XGameInfoSPChallenge_1`; controller `DLCA_Master_P.TheWorld.PersistentLevel.XPlayerControllerSPChallenge_0`.

HUB_P Main_Sequence (hub entry):
- `SeqEvent_LevelLoaded_0` -> `XSeqAct_ModifySavedLevels_0` AddToWhiteList = DLCA_Hub_Game, DLCA_TWN_Transition, DLCA_BW_Transition, DLCA_EMP_Transition, DLCA_ZEP_Transition, DLCA_HUB_P, DLCA_HUB_Gallery_Game, DLCA_BW_IntroCam_Nar, DLCA_EMP_IntroCam_Nar, DLCA_TWN_IntroCam_Nar, DLCA_ZEP_IntroCam_Nar, DLCA_BW_Armory_Item, DLCA_EMP_Armory_Item, DLCA_ZEP_Armory_Item, DLCA_TWN_Armory_Item, DLCA_Office_Geo (the levels whose state goes into the checkpoint).
- `SeqEvent_LevelLoaded_4` (once) -> teleport player to PlayerStart_0; wait for Elizabeth_Base/Awareness/AdultLiz -> remote event `ActivateElizabeth`. `LizInitComplete` -> `TeleportLiztoMarker` (XMarker_0 at 51202.4, -18263.6, 5321.1).
- `SeqEvent_LevelLoaded_3` (every load) -> ability filter off -> PHYS_Flying -> teleport to PlayerStart_0 -> Delay -> filter on -> PHYS_Walking -> health 100 % (`XSeqAct_SetAIHealthPercentage_0`), `XSeqAct_AdjustCurrency_0` CT_VigorEnergy +999, `XSeqAct_GiveAmmo_0`; first time: adaptive training `DLCA_Arc_AdaptiveTraining.Messages.DLCA_ModeIntro`.
- `SeqEvent_LevelLoaded_2` (once) -> `XSeqAct_AddRemoveSwapWeapons_1` (13 PreCoalescedItemAssets.*Founder weapons) -> `XSeqAct_AwardLoot_55`.
- `SeqEvent_LevelLoaded_6` -> `XSeqAct_ModifyQuest_0` input 3 over 60 quests `DLCA_Arc_GenQuests.Quest_DLCA_{BW,EMP,TC,ZEP}_Ribbon01..15` (TC = TWN).
- Loading screen close: `XSeqEvent_LoadingScreenClosed_0/1/2` (any / [DLCA] / [DLCA_Save]) -> `XSeqAct_ShowLoadingScreen_0/2/3` Close -> 'FullyClosed' -> `SeqAct_CameraFade_1` -> `XSeqAct_PlayerAbilityFilter_3` -> PHYS_Walking -> **`XSeqAct_Checkpoint_0` (lookup `DLCA_Save`)**: the hub autosaves each time its loading screen closes.

**Arena persistent maps** (detail belongs to the arena sections; totals and the class split only):

| Map | GameInfoArchetype | AlwaysLoaded | Kismet-streamed (LevelStreamingKismet) |
|---|---|---|---|
| DLCA_ZEP_P | DLCA_Arc_General.DLCAGameInfo_Room01 | 43 (incl. DLCA_ZEP_Game, all DCLA_ZEP_Wave1..15, DLCA_ZEP_Transition, DLCA_ZEP_Tear_Ext, DCLA_ZEP_Tear_Ship, DLCA_ZEP_IntroCam_Nar, DLCA_Zep_Barge01, DLCA_Critical, DLCA_CriticalVolumes, DLCA_CashAwards, DLCA_Achievements, DLCA_Sound_Global, DLCA_Armory_Geo/Res, DLCA_ZEP_Armory_Game/Item/Kyn) | 4: DLCA_ZEP_Skyline, DLCA_Armory_Weapons, DLCA_ZEP_IntroCam_Geo_Nar, DLCA_ZEP_IntroBarge |
| DLCA_BW_P | ...DLCAGameInfo_Room02 | 30 (incl. DLCA_BW_Game, Game2, Game3, DLCA_BW_Transition, DLCA_BW_IntroCam_Nar, DLCA_BW_Float, DLCA_BW_Balloon_B, DLCA_BW_TurretBall_1, DLCA_BW_IntroBarge, DLCA_VO_Patriot) | 16: DLCA_BW_Barge_1..5, Barge_A..C, DLCA_BW_Balloon_A, DLCA_BW_Geo, Geo2, Geo3, DLCA_BW_Zep, DLCA_BW_Vista, DLCA_BW_IntroCam_Geo_Nar, DLCA_Armory_Weapons |
| DLCA_EMP_P | ...DLCAGameInfo_Room04 | 18 (incl. DLCA_EMP_Transition, Armory_*, Critical, sounds; **not** DLCA_EMP_Game) | 29: DLCA_EMP_Game, DLCA_EMP_GameB, DLCA_EMP_GeoA, GeoB, DLCA_EMP_Kyn, DLCA_EMP_SL, DLCA_EMP_Sky, DLCA_EMP_Zep, DLCA_EMP_Brg1..7, Brg8Corpse, Brg9Corpse, Brg10Corpse, Brg11..15, DLCA_EMP_Turret1..3, DLCA_EMP_IntroCam_Nar, DLCA_EMP_IntroCam_Geo_Nar, DLCA_Armory_Weapons |
| DLCA_TWN_P | ...DLCAGameInfo_Room03 | 17 (incl. DLCA_TWN_Transition, Armory_*, Critical, DLCA_TWN_Sound_Global; **not** DLCA_TWN_Game) | 38: DLCA_TWN_Game, DLCA_TWN_FloatControl, DLCA_TWN_Kyn, DLCA_TWN_Geo, Geo_Atrium, Geo_Hotel, Geo_Rooftops, Geo_Skyline, geo_bg1, geo_bg2, DLCA_TWN_Sky, DLCA_TWN_Barge_A..J, Barge_A_Nar, Barge_B_Nar, Barge_Sound, DLCA_TWN_Balloon_A..D, DLCA_TWN_BHook_A..C, DLCA_TWN_Bloon_Tear_1..4, DLCA_TWN_IntroCam_Nar, DLCA_TWN_IntroCam_Geo_Nar, DLCA_Armory_Weapons |

Room numbering: Room01 = ZEP, Room02 = BW, Room03 = TWN, Room04 = EMP (GameInfo archetypes); leaderboard ini mapping is different (ELT_Room1 = DLCA_Twn_p ... ELT_Room4 = DLCA_Zep_p; online, skipped). Checkpoint lookup names: DLCA_01 TWN, DLCA_02 BW, DLCA_03 EMP, DLCA_04 ZEP. Because `DLCA_EMP_Game` and `DLCA_TWN_Game` are Kismet-streamed, "level `DLCA_<X>_Game` is loaded" becomes true later than the map change for EMP and TWN; `Transient.LevelStreamingPersistent_<MainLevelName>` is the earlier signal (name for arenas inferred from the hub's).

How found: `pkg.py exports DLCA_Master_P.xxx` (grep TheWorld), `pkg.py kismet DLCA_Master_P.xxx Main_Sequence`, `pkg.py props DLCA_Master_P.xxx 'Main_Sequence\.SeqVar_'`, `pkg.py dump DLCA_<X>_P.xxx 'LevelStreaming|^XWorldInfo$'` for HUB, Reset_Level, ZEP, BW, EMP, TWN, `pkg.py kismet DLCA_HUB_P.xxx TheWorld`, `pkg.py kismet DLCA_Reset_Level_P.xxx TheWorld`, `pkg.py props DLCA_HUB_P.xxx '...XSeqAct_ModifySavedLevels_0'`, grep of ObjectDump.txt for ` Level ` and `LevelStreaming`.

### 2b. The four paintings

Common to all seven buttons: class `XReactiveStaticMeshActor`, archetype `Arc_XReactiveActors.Button`; `bCollideActors=False`, `bBlockAIVision=False`; no DrawScale / DrawScale3D on the actor and no Scale / Scale3D on its StaticMeshComponent (defaults, 1.0). Component archetype `Arc_XReactiveActors.Button.StaticMeshComponent0`: `StaticMesh = Horse_Carriage.Meshes.Horse_Carriage_Lamp`, `HiddenGame=True`, CastShadow False; instances add `CollideActors=False`, `BlockRigidBody=False`. Archetype values: `FailedUseDisplayString='CANNOT INTERACT'`, UsedReactions[0].Reaction = `XCore.XReactionTriggerKismetEvent`, MaxUseDistanceCurve lookup about 570, LocalPlayerUseEffect.AudioEffect `arc_ui_sfx.General.NON_Timed_HUD_Activated_Effect`. The visible painting is separate geometry; the button is invisible. Positions are XPrivateLocalLocation; the hub has no floating section, so local = world (matches the run-time ZEP value in PLAN.md).

| Arena | Role | Full path | Location | Yaw | UseDisplayString | bUseDisabled (default) | StaticMeshComponent | XSeqEvent_Used (Originator) |
|---|---|---|---|---|---|---|---|---|
| ZEP | GO | DLCA_ZEP_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_3 | 49652.0, -16720.8, 5532.0 | -16384 | 'GO TO THE OPS ZEAL' | True | ...XReactiveStaticMeshActor_3.StaticMeshComponent_11 | Main_Sequence.XSeqEvent_Used_0 |
| BW | GO | DLCA_BW_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_0 | 49660.0, -17020.9, 5532.0 | 16384 | 'GO TO DUKE AND DIMWIT THEATER' | True | ...XReactiveStaticMeshActor_0.StaticMeshComponent_16 | Main_Sequence.XSeqEvent_Used_2 |
| BW | UNLOCK | DLCA_BW_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_3 | 49644.0, -17020.9, 5532.0 | 16384 | 'UNLOCK DUKE AND DIMWIT THEATER - $250' | not set (False) | ...XReactiveStaticMeshActor_3.StaticMeshComponent_17 | Main_Sequence.XSeqEvent_Used_0 |
| EMP | GO | DLCA_EMP_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_2 | 49676.1, -18261.7, 5544.0 | -16384 | 'GO TO EMPORIA ARCADE' | True | ...XReactiveStaticMeshActor_2.StaticMeshComponent_13 | Main_Sequence.XSeqEvent_Used_3 |
| EMP | UNLOCK | DLCA_EMP_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_1 | 49656.1, -18261.7, 5544.0 | -16384 | 'UNLOCK EMPORIA ARCADE - $1000' | not set (False) | ...XReactiveStaticMeshActor_1.StaticMeshComponent_12 | Main_Sequence.XSeqEvent_Used_1 |
| TWN | GO | DLCA_TWN_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_0 | 49662.0, -17991.9, 5548.0 | 49152 | "GO TO RAVEN'S DOME" | True | ...XReactiveStaticMeshActor_0.StaticMeshComponent_15 | Main_Sequence.XSeqEvent_Used_61 |
| TWN | UNLOCK | DLCA_TWN_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_2 | 49626.0, -17991.9, 5544.0 | 49152 | "UNLOCK RAVEN'S DOME - $500" | not set (False) | ...XReactiveStaticMeshActor_2.StaticMeshComponent_15 | Main_Sequence.XSeqEvent_Used_1 |

Other per-actor differences: UNLOCK buttons set `LocalPlayerUseEffect.AudioEffect = None`; ZEP, BW and EMP buttons set `bShouldBlockUseAndFocusTraces=False` (TWN's do not). Pitch and Roll are 0 everywhere. All seven exist at run time in the hub ObjectDump under exactly these paths.

What marks the GO button: it is the Originator of the `XSeqEvent_Used` whose 'Use Completed' leads to `hubMusic_stop` and the ability filter / fade / loading screen chain; its string starts with 'GO TO'; default `bUseDisabled=True`. The UNLOCK button's Used event leads to `XSeqAct_GetCurrency_0`. `XSeqEvent_Used` defaults: MaxTriggerCount 0 (unlimited), bPlayerOnly False; outputs 'Use Completed', 'Use Started', 'Any Use Interrupted', 'All Use Interrupted'.

`XSeqAct_ToggleReactiveActorUse` input indices: 0 = EnableUse, 1 = DisableUse, 2 = Toggle. `XSeqAct_ShowLoadingScreen` inputs: 0 = Show, 1 = Close; outputs Out, FullyOpened, FullyClosed. `SeqAct_Gate` inputs: 0 In, 1 Open, 2 Close, 3 Toggle.

**Transition Kismet** (`DLCA_<X>_Transition.TheWorld.PersistentLevel.Main_Sequence`, op names relative to it)

Go to the arena (Use Completed on the GO button):

| | ZEP | BW | EMP | TWN |
|---|---|---|---|---|
| Used event | XSeqEvent_Used_0 | XSeqEvent_Used_2 | XSeqEvent_Used_3 | XSeqEvent_Used_61 |
| Remote events fired at once | `hubMusic_stop`, `HideDoors` | `hubMusic_stop` | `hubMusic_stop` | `hubMusic_stop`, `HideDoors` |
| Chain | XSeqAct_PlayerAbilityFilter_3 (all abilities off) -> SeqAct_CameraFade_3 'Finished' -> SeqAct_SetPhysics_3 PHYS_Flying -> XSeqAct_ShowLoadingScreen_3 Show | PlayerAbilityFilter_2 -> CameraFade_2 -> SetPhysics_2 Flying -> ShowLoadingScreen_2 Show | PlayerAbilityFilter_2 -> CameraFade_2 -> SetPhysics_2 Flying -> ShowLoadingScreen_2 Show | PlayerAbilityFilter_2 -> CameraFade_2 -> SetPhysics_2 Flying -> ShowLoadingScreen_2 Show |
| Loading screen lookup | `DLCA_04` | `DLCA_02` | `DLCA_03` | `DLCA_01` |
| 'FullyOpened' -> teleport | SeqAct_Teleport_2 -> XMarker_1 | SeqAct_Teleport_1 -> XMarker_1 | SeqAct_Teleport_2 -> XMarker_3 | SeqAct_Teleport_1 -> XMarker_0 |
| Marker location (in the Transition level; arena coordinates) | -1008.0, -3456.0, 10313.0 yaw -32288 | 12072.0, 7960.0, 6362.5 yaw 11264 | 29296.8, -3709.5, -6631.6 pitch -1408 yaw -4312384 | 2461.2, 1706.7, -3275.0 yaw 55564 |
| Then remote event | `'load DLCA_ZEP_P'` (XSeqAct_ActivateRemoteEvent_6) | `'Load DLCA_BW_P'` (_1) | `'Load DLCA_EMP_P'` (_2) | `'load DLCA_twn_p'` (_2) |
| After the load | (ZEP side sends) `ZEP_Intro_Cam_Loaded_Start_Cin` -> remote `ZEP_Loading_Screen_Closed` -> CameraFade_4 (FadeOpacity 0) -> PlayerAbilityFilter_4 (bNavPulse False) -> SetPhysics_4 Walking -> ShowLoadingScreen_4 Close | SeqAct_WaitForLevelsVisible_0 [DLCA_BW_IntroCam_Nar] -> remote `Intro_Cam_Loaded_Start_Cin`. Close: `XSeqEvent_LoadingScreenClosed_0` [DLCA_02] or remote `CloseBWLoadScreen` -> ShowLoadingScreen_0 Close -> 'FullyClosed' -> remote `BW_Loading_Screen_Closed` -> CameraFade_1 -> PlayerAbilityFilter_1 -> SetPhysics_0 Walking | WaitForLevelsVisible_0 [DLCA_EMP_IntroCam_Nar] -> remote `EMP_Intro_Cam_Loaded_Start_Cin`. Close: LoadingScreenClosed_0 [DLCA_03] or remote `Nar_Levels_Loaded_EMP` -> SeqAct_Gate_0 (AutoCloseCount 1; reopened by `ReOpenLoadScreenGate_EMP`) -> ShowLoadingScreen_0 Close -> remote `EMP_Loading_Screen_Closed` -> SeqAct_Teleport_1 (XMarker_3 again) -> PlayerAbilityFilter_1 -> SetPhysics_0 Walking -> remote `'Start the map'` -> `ActivateElizabeth` -> `ReOpenLoadScreenGate_EMP` | WaitForLevelsVisible_0 [Elizabeth_Base, Elizabeth_AdultLiz, DLCA_TWN_Game, DLCA_TWN_Kyn, DLCA_TWN_Geo_Atrium, DLCA_TWN_Geo_Rooftops, DLCA_TWN_Geo_Hotel, DLCA_TWN_Transition, DLCA_TWN_IntroCam_Nar] (also entered from LoadingScreenClosed_0 [DLCA_01] and remote `CloseLoadScreen_TWN`) -> SeqAct_CameraFade_7 (FadeTime 2) -> ShowLoadingScreen_3 Close -> 'FullyClosed' -> remote `TWN_Loading_Screen_Closed` |

Back to the hub (same in all four): remote event `Transition_hub` (XSeqEvent_RemoteEvent_0) or console event `Hub` (SeqEvent_Console_0) -> XSeqAct_PlayerAbilityFilter_0 -> SeqAct_CameraFade_0 -> SeqAct_SetPhysics_1 PHYS_Flying -> XSeqAct_ShowLoadingScreen_1 Show (lookup `DLCA`) -> 'FullyOpened' -> SeqAct_Teleport_0 -> remote event `'Load DLCA Hub'`. Teleport_0 destination: ZEP XMarker_0 (52413.0, -18131.7, 5337.0 yaw 28672), BW XMarker_0 (52401.9, -18127.1, 5337.0 yaw 28672), EMP XMarker_0 (52414.0, -18120.1, 5365.4 yaw 25600), TWN XMarker_2 (2460.1, 1682.1, -3310.0 yaw -10304; not a hub position, as read). No hub level sends `Transition_hub`; the sender is arena side. In the hub all four Transition levels are loaded, so a `Transition_hub` there would run all four chains.

What enables Use:

| Arena | GO button enabled by |
|---|---|
| ZEP | remote event `EnableZepButton` (XSeqEvent_RemoteEvent_5) -> XSeqAct_ToggleReactiveActorUse_0 input 0 (EnableUse), target XReactiveStaticMeshActor_3 |
| BW | Use Completed on UNLOCK (XSeqEvent_Used_0) -> XSeqAct_GetCurrency_0 (CT_Money, writes SeqVar_Int_0) -> SeqCond_CompareInt_0 (A = SeqVar_Int_0, B = SeqVar_Int_1 = 250). 'A >= B' -> XSeqAct_AdjustCurrency_0 (AmountToAdjust -250) + sounds -> XSeqAct_ToggleReactiveActorUse_0 input 1 (DisableUse) on XReactiveStaticMeshActor_3 -> XSeqAct_ToggleReactiveActorUse_1 input 0 (EnableUse) on XReactiveStaticMeshActor_0 -> remote `TurnOnBWLight`. 'A < B' -> XSeqAct_PlaySound_0 + XSeqAct_DLCA_UIShowText_0 ('Insufficient Funds', HMC_DLCA_InsufficientFunds) |
| EMP | same shape, Used_1, price 1000 (AmountToAdjust -1000); DisableUse on XReactiveStaticMeshActor_1, EnableUse on XReactiveStaticMeshActor_2 -> remote `TurnOnEMPLight` |
| TWN | same shape, Used_1, price 500 (AmountToAdjust -500); DisableUse on XReactiveStaticMeshActor_2, EnableUse on XReactiveStaticMeshActor_0 -> remote `TurnOnTWNLight` |

`TurnOn<X>Light` listeners: `DLCA_Office_Geo` (SeqAct_Interp on a SpotLightToggleable + `Arc_QuestOverlay_FX.QuestOverlay_FX` on an XReactiveInterpActor) and `DLCA_Hub_Sound`. `EnableZepButton` also reaches `DLCA_Office_Geo` XSeqEvent_RemoteEvent_5 -> SeqAct_Toggle_4 (turns on SeqEvent_Touch_0 / XSeqEvent_LOS_0 -> SeqAct_Interp_3 -> remote `GodShaderZepPainting`: the glow on the ZEP painting).

How found: `pkg.py exports`, `pkg.py kismet DLCA_<X>_Transition.xxx Main_Sequence`, `pkg.py props DLCA_<X>_Transition.xxx 'PersistentLevel\.(...)'  --depth 6`, `pkg.py props DLCA_HUB_P.xxx '^Arc_XReactiveActors\.Button(\.StaticMeshComponent0)?$'`, `pkg.py props XCore.xxx 'Default__(XSeqAct_ToggleReactiveActorUse|XSeqAct_ShowLoadingScreen|XSeqEvent_Used|...)$'` and `Engine.xxx Default__SeqAct_Gate` for link names, `pkg.py kismet DLCA_Office_Geo.xxx TheWorld`.

### The lock: how "arena unlocked" is stored

- There is **no** XSeqAct_DisplayModalDialog, no DLCA_Arc_GFxMovies archetype, no persistent variable, quest or stat for the unlock in any hub level (searched Kismet of DLCA_Hub_Game, DLCA_HUB_Gallery_Game, DLCA_HUB_P, DLCA_Master_P, DLCA_Hub_LutLab_Game, DLCA_Critical, DLCA_CriticalVolumes, DLCA_CashAwards, DLCA_Achievements, DLCA_Office_Geo, DLCA_Hub_Sound, DLCA_Hub_Liz, DLCA_Sound_Global, DLCA_Reset_Level_P, the four Transition levels). Script DB has no SeqAct/SeqCond for purchases or persistent flags beyond `XSeqAct_AdjustCurrency`, `XSeqAct_GetCurrency` (CurrencyType CT_Money = 1), `XSeqAct_ModifySavedLevels`, `XSeqAct_Checkpoint`, `XSeqEvent_CheckpointLoaded`; `XGameInfoSPChallenge` and `XPlayerControllerSPChallenge` have no Unlocked*/Arena* field (`XPlayerControllerSPChallenge.CompletedBRCMap` is a native map of blue ribbons only).
- The only state is the pair of `bUseDisabled` flags. `XReactiveActor` carries `VfTable_IXSaveForCheckpoint` (native checkpoint save) and the four Transition levels are in HUB_P's `XSeqAct_ModifySavedLevels_0` whitelist, and nothing in Kismet re-enables a GO button on load; so the flags come back from the checkpoint (inferred; the save format is native and was not read).
- Run-time read: `XReactiveActor.bUseDisabled` (bitfield; ClassDump.txt shows the group at +0x0250 for this build, resolve the bit by reflection) and `UseDisplayString` (StrProperty, +0x03C0 in ClassDump.txt).

| Arena | Open when | Locked when |
|---|---|---|
| ZEP | `DLCA_ZEP_Transition...XReactiveStaticMeshActor_3.bUseDisabled == False` | True (starter items not taken yet) |
| BW | `DLCA_BW_Transition...XReactiveStaticMeshActor_0.bUseDisabled == False` (and `..._3.bUseDisabled == True`) | `_0` True, `_3` False ('UNLOCK ... - $250' prompt) |
| EMP | `DLCA_EMP_Transition...XReactiveStaticMeshActor_2.bUseDisabled == False` (and `..._1` True) | `_2` True, `_1` False ('- $1000') |
| TWN | `DLCA_TWN_Transition...XReactiveStaticMeshActor_0.bUseDisabled == False` (and `..._2` True) | `_0` True, `_2` False ('- $500') |

- To unlock from the mod without the price check, the game's own op is `XSeqAct_ToggleReactiveActorUse_1` (input 0) in each of BW/EMP/TWN Main_Sequence; the native handler is `XReactiveActor.OnToggleReactiveActorUse(XSeqAct_ToggleReactiveActorUse Action)` (iNative 0, Native: callable unnumbered native).
- The museum items use the same pattern 35 times (`DLCA_HUB_Gallery_Game` prefabs `DLCA_ModelViewer_PFB_Seq*`: GetCurrency -> CompareInt -> AdjustCurrency -> ToggleReactiveActorUse -> remote `'Gallery Item Unlocked'`).

**ZEP starter-item gate** (`DLCA_Hub_Game.TheWorld.PersistentLevel.Main_Sequence`):

`SeqEvent_Destroyed_3` (Originator `XLootContainerKAsset_0`) -> `SeqAct_AndGate_1` input 0; `SeqEvent_Destroyed_4` (Originator `XLootContainerKActor_2`) -> `SeqAct_AndGate_1` input 0; `SeqAct_AndGate_1` 'Out' -> `XSeqAct_ActivateRemoteEvent_3` EventName `EnableZepButton`. (An AndGate fires after every linked source has fired: inferred from the engine class, not readable here.)

| Actor (DLCA_Hub_Game.TheWorld.PersistentLevel.) | Class | Archetype | Location | In the gate | Other Kismet |
|---|---|---|---|---|---|
| XLootContainerKAsset_0 | XLootContainerKAsset | PreCoalescedItemAssets.Pickup_Weapon_Pistol_Founder_MaxAmmo | 52038.0, -17925.9, 5380.0 | yes | |
| XLootContainerKActor_2 | XLootContainerKActor | PreCoalescedItemAssets.Pickup_StableTonic_Shield_Bonus_Initial | 52009.5, -17898.0, 5377.2 (DrawScale3D 0.5036) | yes | XSeqEvent_Used_2 -> sound |
| XLootContainerKActor_0 | XLootContainerKActor | PreCoalescedItemAssets.Pickup_Plasmid_Enrage_Founder_MaxAmmo | 52106.8, -16945.8, 5436.0 | no | SeqEvent_Destroyed_2 -> XSeqAct_AwardLoot_1 (arc_Stabletonic_loot.Loot_StableTonic_Mesmerize_MezHumans) |
| XLootContainerKActor_5 / _6 / _7 | XLootContainerKActor | Pickup_Plasmid_Incinerate / Undertow / RollingThunder_Founder_MaxAmmo | 52019.9, -16948.6, 5438 / 52183.5, -16894.0, 5438 / 51936.0, -16901.6, 5438 | no | |

This differs from the PLAN.md note (vigor stand `XLootContainerKActor_0` near 52248, -17293, 5380 "or" the shield upgrade): in the data the gate is the pistol **and** the shield tonic, both on the desk near (52020, -17910, 5380); no actor sits at the PLAN.md coordinates.

Other DLCA_Hub_Game facts:
- Save point: `XReactiveInterpActor_1` at 50830.7, -15883.1, 5398.0, mesh `Books.Meshes.Book_Bible_Open`, UseDisplayString 'SAVE PROGRESS'. XSeqEvent_Used_3 -> ToggleReactiveActorUse_0 DisableUse -> `XSeqAct_Checkpoint_0` (lookup `DLCA_Save`) 'Finished' -> ToggleReactiveActorUse_1 EnableUse; `XSeqEvent_CheckpointLoaded_0` [DLCA_Save] -> EnableUse.
- `HideDoors` (sent by the ZEP and TWN GO buttons) -> SeqAct_ToggleHidden_62 on XReactiveInterpActor_7 and XReactiveInterpActor_5.
- Five leaderboard buttons (XReactiveStaticMeshActor_3.._7, 'VIEW ... LEADERBOARDS', bUseDisabled True, FailedUseDisplayString 'LEADERBOARDS HAVE BEEN RETIRED'): online, skipped.
- Vending machines: XVendingMachine_4 (`DLCA_Arc_XVendingMachines.DLCA_Vending_Vigors`, 51264.7, -14908.7, 5290) and XVendingMachine_5 (`...DLCA_Vending_Weapons`, 51266.4, -14618.2, 5290).
- Ribbons on the walls: 4 x `SeqEvent_LevelLoaded` -> 60 `XSeqAct_GetQuestInfo` (Quest_DLCA_*_Ribbon01..15) 'Yes' -> `SeqAct_ToggleHidden` on XReactiveInterpActors (first one at 49647.0, -17020.9, 5415: beside the BW painting).
- Console (cheat) events present: `cash`, `BW`, `Emp`, `twn` (award loot + $10000); Transition levels: `Hub`; Gallery: `zepcomplete`, `bwcomplete`, `empcomplete`, `twncomplete`.
- Sub-sequence `Sequence_0`: remote events `ZEP_SetModifiers`, `BW_SetModifiers`, `TWN_SetModifiers`, `EMP_SetModifiers` -> SeqAct_Switch on named Int `CurrentWave` (15 links) -> `XSeqAct_ModifyWorldAILevel` (WorldAILevelToSet) -> `XSeqAct_ChangeIntensity` (IntensityLevel `Challenge_Wave01`..`Challenge_Wave15`). DLCA_Hub_Game is not in any arena's streaming list, so the arenas must carry their own copy (not checked here).

| Wave | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| ZEP WorldAILevel | 1 | 6 | 11 | 16 | 21 | 26 | 31 | 36 | 41 | 46 | 51 | 56 | 61 | 66 | 73 |
| BW | 47 | 52 | 57 | 62 | 67 | 72 | 77 | 82 | 87 | 92 | 97 | 102 | 107 | 112 | 119 |
| TWN | 64 | 69 | 74 | 79 | 84 | 89 | 94 | 99 | 104 | 109 | 114 | 119 | 124 | 129 | 135 |
| EMP | 109 | 112 | 115 | 118 | 121 | 123 | 125 | 127 | 129 | 131 | 133 | 135 | 137 | 139 | 141 |

- Sub-sequence `PatriotVO`: reads named Bools `BW_AllWavesComplete`, `TWN_AllWavesComplete`, `EMP_AllWavesComplete`, `ZEP_AllWavesComplete`, `PlayerFailedMap` (all defined in Master_P) after `XSeqAct_ALoadingScreenHasJustClosed_1` [DLCA_01, DLCA_02, DLCA_03, DLCA_04, DLCA] to pick the hub greeting. These are readable "arena finished / last run failed" flags.

How found: `pkg.py kismet DLCA_Hub_Game.xxx TheWorld`, `pkg.py actors DLCA_Hub_Game.xxx`, `pkg.py kismet` on each hub level (raw in the scratch dir as `k_<level>.txt`), `pkg.py search 'Unlock|Purchase|Persist|GameFlag|Challenge|Arena|DLCA|Checkpoint|MainMenu|Currency|Money|SavedLevel'`, `pkg.py class XReactiveActor 'Use|Save|Persist|Checkpoint'`, `pkg.py class XPlayerControllerSPChallenge`, `XGameInfoSPChallenge`, grep of ClassDump.txt for bUseDisabled / UseDisplayString.

### Hub side of 2e: starting Clash in the Clouds, checkpoints

- DLC registration (`DLC\DLCA\DLCA__XEngine.ini`, `[XCore.XGameEngine]`): `+DLCBundleData=(DLCName="DLCA",DLCDirName="DLCA",UniqueDLCID=1,FirstMapName="DLCA_Master_P",SteamAppID=214930,AugmentingProductID=1,NumBookmarks=0,CheckpointDisplayInfoPath="DLCA_CheckpointInfo.DLCACheckpointDisplayInfo",HasItemDatabase=true,AutoLoadLastCheckpointIfExists=true,HasXSubtitles=true)`. So the menu entry opens map `DLCA_Master_P` and auto-loads the last checkpoint when one exists; there are no bookmarks (chapter select). Run-time fields: `XGameEngine.DLCBundleData`, `XGameEngine.CurrentDLCUniqueDLCID` (Int; 1 = DLCA), `XGameEngine.LastCheckpointLookupName` (Name), `XGameEngine.CurrentCheckpoint`; engine object at run time `Transient.XGameEngine_0`.
- `DLCA_CheckpointInfo.DLCACheckpointDisplayInfo` (XCheckpointDisplayInfo; cooked in DLCA_CheckpointInfo_SF and every `_P`): `NewGameCheckpointInfoStructName = DLCA`; CheckpointDisplayInfoStructArray:

| CheckpointLookupName | CheckpointDisplayString | Picture |
|---|---|---|
| DLCA | 'COLUMBIAN ARCHEOLOGICAL SOCIETY' | DLCA_Loading.ColumbianArchaeologicalSociety |
| DLCA_Save | 'COLUMBIAN ARCHEOLOGICAL SOCIETY' | DLCA_Loading.ColumbianArchaeologicalSociety |
| DLCA_01 | "RAVEN'S DOME" | DLCA_Loading.RavensDome |
| DLCA_02 | 'DUKE AND DIMWIT THEATER' | DLCA_Loading.DukeAndDimwitTheater |
| DLCA_03 | 'EMPORIA ARCADE' | DLCA_Loading.EmporiaArcade |
| DLCA_04 | 'THE OPS ZEAL' | DLCA_Loading.TheOPSZeal |
| ReturnToMain | 'BIOSHOCK INFINITE' | S_ReturnToMain_Loading.0-Default |

- The only checkpoint ever written in the hub levels is `DLCA_Save` (HUB_P `XSeqAct_Checkpoint_0` after each hub loading screen closes; Hub_Game `XSeqAct_Checkpoint_0` at the 'SAVE PROGRESS' book). `XSeqAct_Checkpoint` props: CheckpointDisplayInfoStructLookupName, bKeepInMemory, bIsBookMark.
- `XSeqAct_LoadGameFromMainMenu`: no instance in any DLCA package (the only two are in the base game's `S_UI_MenuTest`). Menu classes in the script DB: `XMainMenu` (HasAtLeastOneDLCMap, native), `XDLCMissionsScreen` (UniqueDLCIDs, DLCPlayGameScreenArchetype, DLCLoadGameArchetype), `XDLC2SinglePlayerMenu`; `Arc_XGameInfo.SPCheckpointDisplayInfo.AdditionalDLCMenuItems` is not set. How the menu item turns into the map open is native: not readable statically.
- Starting an arena from the hub needs no menu: fire the GO button's Use (or its chain), which ends in the Master_P remote event `'load DLCA_ZEP_P'` / `'Load DLCA_BW_P'` / `'load DLCA_twn_p'` / `'Load DLCA_EMP_P'`. Those four listeners in Master_P only do PrepareMapChange -> CommitMapChange (+ SetQuickPlayVar); the teleport to the arena marker, loading screen and ability filter are done by the Transition level before the event.
- Game mode config (`DLCA__XGame.ini`): `[XCore.XGameInfo] +IntensityLevels=Challenge_Wave01..15`; `[XCore.XItemSupport] +SupportedItemPackages=DLCA_PreCoalescedItemAssets, DLCA_Arc_GenQuests`; `[XCore.XGameInfoSPChallenge] LevelToLeaderboardMapping` (online, skipped).

How found: read `DLCA__XEngine.ini` and `DLCA__XGame.ini`; `pkg.py dump DLCA_CheckpointInfo_SF.xxx XCheckpointDisplayInfo`; `pkg.py class XGameEngine 'DLC|Checkpoint|...'`, `XMainMenu`, `XDLCMissionsScreen`, `XSeqAct_Checkpoint`; grep of exports_index.tsv for `LoadGameFromMainMenu`, `XCheckpointDisplayInfo`; `pkg.py props Master_P.xxx '^Arc_XGameInfo\.SPCheckpointDisplayInfo$'`; `pkg.py props DLCA_HUB_P.xxx / DLCA_ZEP_P.xxx '^DLCA_Arc_General\.DLCAGameInfo_...'`.

### Not readable statically

- Whether the checkpoint really restores `bUseDisabled` of the Transition buttons (native save code): check in-game.
- Which bit of the +0x0250 bitfield is `bUseDisabled`: resolve through reflection at run time.
- `bShouldBeLoaded` / `bShouldBeVisible` are transient and never cooked.


## Every Clash in the Clouds enemy archetype

### Key answers

- **Every enemy pawn in CitC is class `XHuman`** (chain `XHuman > XHumanoid > XPawn > Pawn > Actor`), driven by a controller of class **`XAIController`** (run-time instance `XAIController_N`). This includes Handyman, Patriot, Siren, Fireman and Crow: there is no separate pawn class for any of them. No `XDLC2Pawn`/`XDLCCPawn` export exists in any DLCA package.
- There are exactly **15 enemy pawn archetypes**, all `DLCA_Arc_<X>.DLCA_<X>_Pawn` (table 1). Each is a thin child of a base-game `Arc_XAI*` archetype that overrides `BaseHealthMax`, `HealthGrowth = 1`, `DefaultControllerArchetype` and loot. Tell kinds apart by **ObjectArchetype path** (or `CharacterType`), never by class.
- There are **16 spawn groups** `DLCA_Arc_XAISpawnGroups.*` (class `XAISpawnGroup`), each with exactly **one** member archetype in `GroupAIs` (no weights, no limits). `DLCA_F_HomingRPG_Group` = same archetype as `DLCA_F_RPG_Group`; `DLCA_F_ShotgunArmored_Group` = same as `DLCA_F_Shotgun_Group`.
- Wave composition is data: **78 `XAISpawnDirectory` archetypes** (`DLCA_Arc_{ZEP,BW,EMP,TWN}_SpawnDirectories.*`), each a list of spawn groups in one tier `SinglePlayerTier`; a Kismet `XSeqAct_SpawnAI` names one directory plus a `SpawnerCollection` name. ZEP wave 1 = 3x Pistol + 2x Melee, which matches the run-time observation.
- **Faction is not constant**: spawners set `'Founders - Assasins'` (all ZEP), `'Vox Populi'` (BW, except wave 14 pistols = `Founders`), `Founders` (EMP, TWN scripted), unset (TWN group spawners; archetype default `Founders`). The enemy scan must not filter on one faction name.
- **Not enemies but same classes**: the player (`DLCA_Arc_General.DLCA_XPlayerPawn`, XHuman), Elizabeth (`Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia`, XHuman, controller class `XAIElizabethController`), the friendly tear Patriot (`DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear`, spawner faction `Mesmerized`), friendly tear turrets and decoys (`Arc_TearPrefabs.*`), and 14 `Arc_XWeaponSlave.Turrets.WeaponSlaveTurret_*` XTurret archetypes (weapon helpers, not actors to count).
- **Enemy turrets are class `XTurret`** (not pawns, no controller; health is `MaxHealth`/`CurrentHealth` of `XReactiveActor`, faction is `TurretStateInfo.Faction`). Placed hostile ones: BW gun balloon + BW gunship bombardment turret, EMP zeppelin bombardment turret (`MaxHealth = 180000`), TWN 4 gun balloons (table 4).
- **The hub can hold one hostile pawn**: `DLCA_HUB_Gallery_Game` spawns `DLCA_Arc_Melee.DLCA_Melee_Pawn` with label `Toasty` (table 5). `DLCA_Melee_Pawn` is therefore the only enemy archetype loaded in the hub ObjectDump.
- Health on the archetype is `BaseHealthMax` (run-time `XHealthMax` was 294 for 292 and 540 for 536, so about +0.7 %; the source of that factor is not readable statically). All 15 enemy archetypes set `HealthGrowth = 1`.
- Appearance overrides (`Arc_XAIAppearanceOverrides.*`, class `XAIAppearanceOverride`) are cosmetic only: body mesh, head attachment set, voice collection, subtitle speaker, optional weapon mesh. They do not change archetype, class, health or weapon.

### 1. Master table: enemy pawn archetypes (sorted by kind)

All rows: pawn class `XHuman`; controller class `XAIController`; `BaseShieldCapacity = 0` (from `Arc_XBasePawns.XBaseHuman`); archetype default `Faction = Founders` (from `Arc_XAIBase.XAI_HumanBase_Pawn`, spawners override it); `HealthGrowth = 1`. Archetype chain for every row: `<DLCA archetype> <- <parent> <- Arc_XAIBase.XAI_HumanBase_Pawn <- Arc_XBasePawns.XBaseHuman` (HandCannon goes through `Arc_XAIPistol.XAI_PistolBeta_Pawn`, Sniper through `Arc_XAIMachineGunner.XAI_GunnerBeta_Pawn`).

| Kind | Archetype (run-time ObjectArchetype path) | Parent archetype | CharacterType | BaseHealthMax (parent's) | DefaultControllerArchetype | Weapon (`DefaultInventoryArchetypes`) |
|---|---|---|---|---|---|---|
| melee | `DLCA_Arc_Melee.DLCA_Melee_Pawn` | `Arc_XAIMelee.XAI_MeleeBeta_Pawn` | XCT_CombatAI | 536 (417) | `DLCA_Arc_Melee.DLCA_MeleeBeta_Controller` | `Arc_XAIMelee.Weapons.XAI_MeleeBeta_Weapon_BillyClub` |
| gun | `DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn` | `Arc_XAIPistol.XAI_PistolBeta_Pawn` | XCT_CombatAI | 292 (227) | `DLCA_Arc_Pistol.DLCA_PistolBeta_Controller` | `Arc_XAIPistol.Weapons.XAI_PistolBeta_Pistol` |
| gun | `DLCA_Arc_HandCannon.DLCA_HandCannonBeta_Pawn` | `Arc_XAIHandCannon.XAI_HandCannonBeta_Pawn` | XCT_CombatAI | 292 (227) | `DLCA_Arc_HandCannon.DLCA_HandCannonBeta_Controller` | `DLCA_Arc_HandCannon.DLCA_HandCannonBeta_Weapon` |
| gun | `DLCA_Arc_MachineGunner.DLCA_MachineGunner_Pawn` | `Arc_XAIMachineGunner.XAI_GunnerBeta_Pawn` | XCT_CombatAI | 350 (272) | `DLCA_Arc_MachineGunner.DLCA_MachineGunner_Controller` | `Arc_XAIMachineGunner.XAI_GunnerBeta_MachineGun` |
| gun | `DLCA_Arc_CarbineBeta.DLCA_CarbineBeta_Pawn` | `Arc_XAIThreeShotCarbine.XAI_CarbineBeta_Pawn` | XCT_CombatAI | 350 (272) | `DLCA_Arc_CarbineBeta.DLCA_CarbineBeta_Controller` | `Arc_XAIThreeShotCarbine.Weapons.XAI_CarbineBeta_Carbine` |
| gun | `DLCA_Arc_Shotgun.DLCA_ShotgunBeta_Pawn` | `Arc_XAIShotgun.XAI_ShotgunBeta_Pawn` | XCT_CombatAI | 489 (380) | `DLCA_Arc_Shotgun.DLCA_ShotgunBeta_Controller` | `Arc_XAIShotgun.Weapons.XAI_ShotgunBeta_Weapon` |
| gun (sniper) | `DLCA_Arc_Sniper.DLCA_Sniper_Pawn` | `Arc_XAISniper.XAI_Sniper_Pawn` | XCT_CombatAI | 350 (272) | `DLCA_Arc_Sniper.DLCA_Sniper_Controller` | `Arc_XAISniper.XAI_Sniper_Weapon` |
| heavy (RPG) | `DLCA_Arc_RPG.DLCA_RPGBeta_Pawn` | `Arc_XAIRPG.Pawns.XAI_RPGBeta_Pawn` | XCT_CombatAI | 1724 (1341) | `DLCA_Arc_RPG.DLCA_RPGBeta_Controller` | `Arc_XAIRPG.Weapons.XAI_RPGBeta_RPG` |
| heavy (flak / volley gun; "Beast" (inferred)) | `DLCA_Arc_Flakman.DLCA_Flakman_Pawn` | `Arc_XAIFlakman.Flakman_Pawn` | XCT_CombatAI | 1724 (1341) | `DLCA_Arc_Flakman.DLCA_Flakman_Controller` | `Arc_XAIFlakman.Weapons.Flakman_Weapon_Far`; `VariantShield = Arc_XAIFlakman.Shields.Flakman_RechargeShield` |
| special (Devil's Kiss; "Fireman" (inferred)) | `DLCA_Arc_DKBeta.DLCA_DKBeta_Pawn` | `Arc_XAIDKBeta.DKBeta_Pawn` | XCT_DKBeta | 2829 (2200) | `DLCA_Arc_DKBeta.DLCA_DKBeta_Controller` | `Arc_XAIDKBeta.Weapons.DKBeta_FakeWeapon_GrenadeThrow`, `...DKBeta_IncinerateWeapon_GrenadeThrow`, `...DKBeta_FakeWeapon_Trap` |
| special (Murder of Crows; "Crow/Zealot" (inferred)) | `DLCA_Arc_MoCMan.DLCA_MoCMan_Pawn` | `Arc_XAIMoCMan.MoCMan_Pawn` | XCT_MoCBeta | 2330 (1812) | `DLCA_Arc_MoCMan.DLCA_MoCMan_Controller` | `Arc_XAIMoCMan.MocMan_Weapon_Melee` |
| heavy (Motorized Patriot) | `DLCA_Arc_Patriot.DLCA_Patriot_Pawn` | `Arc_XAIPatriot.Patriot_Pawn` | XCT_Patriot | 3845 (2990) | `DLCA_Arc_Patriot.DLCA_Patriot_Controller` | `Arc_XAIPatriot.Weapons.XAI_Patriot_Weapon` |
| boss (Handyman) | `DLCA_Arc_Handyman.DLCA_Handyman_Pawn` | `Arc_XAIHandyman.CoreParts.Handyman_Pawn` | XCT_Handyman | 8744 (6800) | `DLCA_Arc_Handyman.DLCA_Handyman_Controller` | `Arc_XAIHandyman.CoreParts.Handyman_Weapon_LightningThrow`, `Arc_XAIHandyman.CoreParts.Handyman_Weapon` |
| boss (Siren) | `DLCA_Arc_Siren.DLCA_Siren_Pawn` | `Arc_XAISiren.Siren_Pawn` | XCT_Siren | 9000 (7000) | `DLCA_Arc_Siren.DLCA_Siren_Controller` | `Arc_XAISiren.XAISiren_Weapon` |
| ally (tear Patriot, NOT an enemy) | `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear` | `Arc_XAIPatriot.Patriot_Pawn_Tear` | XCT_Patriot | 2990 (inherited); `HealthGrowth = 1.003` | `Arc_XAIPatriot.Controllers.XAI_Patriot_Controller` (inherited) | `Arc_XAIPatriot.Weapons.XAI_Patriot_Tear_Weapon` |

Controller archetype parents (all class `XAIController`): `DLCA_*_Controller <- Arc_XAI<X>.*_Controller <- Arc_XAIBase.XAI_HumanBase_Controller`; four DLCA controllers parent directly to `Arc_XAIBase.XAI_HumanBase_Controller`: `DLCA_Handyman_Controller`, `DLCA_MeleeBeta_Controller`, `DLCA_MoCMan_Controller`, `DLCA_Shotgun​Beta_Controller`, `DLCA_Siren_Controller` (five; note the Melee one is named `DLCA_MeleeBeta_Controller`, not `DLCA_Melee_Controller`). `Arc_XAIDKBeta.DKBeta_Controller <- Arc_XAIMelee.XAI_MeleeBeta_Controller`.

Cooked packages that contain each archetype as a forced export (the archetype is only loaded while one of these is loaded):

| Archetype | Packages |
|---|---|
| Melee | `DLCA_ZEP_P`, `DLCA_BW_P`, `DLCA_EMP_Game`, `DLCA_TWN_Game`, `DLCA_HUB_P` |
| Pistol, HandCannon, DKBeta, MoCMan, Patriot, Handyman, RPG, Sniper | `DLCA_ZEP_P`, `DLCA_BW_P`, `DLCA_EMP_Game`, `DLCA_TWN_Game` |
| MachineGunner | the four above + `DLCA_EMP_Brg8Corpse`, `DLCA_EMP_Brg9Corpse`, `DLCA_EMP_Brg10Corpse`, `DLCA_TWN_Barge_A_Nar` |
| Shotgun | the four above + `DLCA_EMP_Brg8Corpse`, `DLCA_EMP_Brg9Corpse` |
| Flakman | the four above + `DLCA_EMP_Brg9Corpse`, `DLCA_EMP_Brg10Corpse` |
| CarbineBeta | `DLCA_ZEP_P`, `DLCA_EMP_Game`, `DLCA_TWN_Game` (not in BW) |
| Siren | `DLCA_ZEP_P`, `DLCA_EMP_Game` only |
| Patriot_Pawn_Tear (ally) | `DLCA_ZEP_P`, `DLCA_EMP_Game`, `DLCA_EMP_Brg11` |

Note: for EMP and TWN the enemy archetypes live in `DLCA_EMP_Game` / `DLCA_TWN_Game`, not in `DLCA_EMP_P` / `DLCA_TWN_P` (those hold only the player, Elizabeth and base archetypes).

Possession / mesmerize / hack defaults (effective values through the archetype chain):

| Property | Value | Where set | Applies to |
|---|---|---|---|
| `MesmerizerDamageScalar` | 0.3333 | `Arc_XAIBase.XAI_HumanBase_Pawn` | all 15 |
| `MesmerizeEndTime` | 2.25 | `Arc_XAIBase.XAI_HumanBase_Pawn` | all 15 |
| `bKillSelfAfterMesmerize` | True | each base `Arc_XAI*` pawn | Melee, Pistol, HandCannon, MachineGunner, Carbine, Shotgun, Sniper, RPG, Flakman. Not set (default) on DKBeta, MoCMan, Patriot, Handyman, Siren |
| `bCanBeMeleeExecuted` | False | base pawn | DKBeta, Patriot, Handyman, Siren |
| `bMesmerizeOnHacked` / `bChangeFactionOnHacked` / `FactionToSetOnHacked` / `HackMesmerizeLevel` | True / True / `Mesmerized` / 1 | `Arc_XAIPatriot.Patriot_Pawn` | Patriot (both) |
| `bCanBeLiftedByRollingThunder` | False | `Arc_XAIPatriot.Patriot_Pawn` | Patriot (both) |
| `AggroToAddWhenMesmerizeWearsOff` | 1000 | `Arc_XAIHandyman.CoreParts.Handyman_Pawn` | Handyman |

A possessed pawn keeps its archetype and class; only its faction changes (run-time `FactionID` / `MesmerizedFactionID`, both non-Edit bytes on `XPawn`), so "is this an enemy" needs a faction check or the game's own count, not the archetype alone.

How found: `LC_ALL=C grep '^DLC.DLCA' exports_index.tsv`, then `awk` on class column for `XHuman|XPawn|XHumanoid|XTurret|XDLC2Pawn|XDLCCPawn|XElizabethAggroDecoy|XSubstantiatableAISpawner`; `pkg.py props <pkg> '^<archetype>$' --depth 3` for each of the 76 distinct archetypes (raw in `p2_enemies/arch/`), chain resolved by `p2_enemies/table.py` (raw result `master_raw.txt`); class chains from `pkg.py class XHuman` and `pkg.py search`.

### 2. Spawn groups (class `XAISpawnGroup`, single property `GroupAIs`)

| Group | `GroupAIs` | Packages |
|---|---|---|
| `DLCA_Arc_XAISpawnGroups.DLCA_F_Melee_Group` | `DLCA_Arc_Melee.DLCA_Melee_Pawn` | ZEP_P, BW_P, EMP_Game, TWN_Game |
| `DLCA_Arc_XAISpawnGroups.DLCA_F_Pistol_Group` | `DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn` | same four |
| `DLCA_Arc_XAISpawnGroups.DLCA_F_HandCannon_Group` | `DLCA_Arc_HandCannon.DLCA_HandCannonBeta_Pawn` | same four |
| `DLCA_Arc_XAISpawnGroups.DLCA_F_MachineGunner_Group` | `DLCA_Arc_MachineGunner.DLCA_MachineGunner_Pawn` | same four |
| `DLCA_Arc_XAISpawnGroups.DLCA_F_Carbine_Group` | `DLCA_Arc_CarbineBeta.DLCA_CarbineBeta_Pawn` | ZEP_P, EMP_Game, TWN_Game |
| `DLCA_Arc_XAISpawnGroups.DLCA_F_Shotgun_Group` | `DLCA_Arc_Shotgun.DLCA_ShotgunBeta_Pawn` | same four |
| `DLCA_Arc_XAISpawnGroups.DLCA_F_ShotgunArmored_Group` | `DLCA_Arc_Shotgun.DLCA_ShotgunBeta_Pawn` | TWN_Game only |
| `DLCA_Arc_XAISpawnGroups.DLCA_F_Sniper_Group` | `DLCA_Arc_Sniper.DLCA_Sniper_Pawn` | same four |
| `DLCA_Arc_XAISpawnGroups.DLCA_F_RPG_Group` | `DLCA_Arc_RPG.DLCA_RPGBeta_Pawn` | same four |
| `DLCA_Arc_XAISpawnGroups.DLCA_F_HomingRPG_Group` | `DLCA_Arc_RPG.DLCA_RPGBeta_Pawn` | EMP_Game, TWN_Game |
| `DLCA_Arc_XAISpawnGroups.DLCA_F_Flak_Group` | `DLCA_Arc_Flakman.DLCA_Flakman_Pawn` | same four |
| `DLCA_Arc_XAISpawnGroups.DLCA_F_DevilsKiss_Group` | `DLCA_Arc_DKBeta.DLCA_DKBeta_Pawn` | same four |
| `DLCA_Arc_XAISpawnGroups.DLCA_F_MOC_Group` | `DLCA_Arc_MoCMan.DLCA_MoCMan_Pawn` | same four |
| `DLCA_Arc_XAISpawnGroups.DLCA_F_Patriot_Group` | `DLCA_Arc_Patriot.DLCA_Patriot_Pawn` | same four |
| `DLCA_Arc_XAISpawnGroups.DLCA_F_Handyman_Group` | `DLCA_Arc_Handyman.DLCA_Handyman_Pawn` | same four |
| `DLCA_Arc_XAISpawnGroups.DLCA_Siren_Group` | `DLCA_Arc_Siren.DLCA_Siren_Pawn` | EMP_Game only |

No weights or limits exist: `XAISpawnGroup` has only `GroupAIs`, and every group has one entry. These 16 are the only `XAISpawnGroup` exports in the DLC (55 exports = these 16 repeated per package).

How found: `pkg.py dump <DLCA_EMP_Game|DLCA_TWN_Game|DLCA_ZEP_P|DLCA_BW_P>.xxx '^XAISpawnGroup$'` (raw `groups_*.txt`); `pkg.py class XAISpawnGroup`.

### 3. Spawn directories (class `XAISpawnDirectory`): what each spawn op creates

`XAISpawnDirectory.TierSpawnGroups[0]` = `{SpawnGroups = [...], TierName = SinglePlayerTier}` (one tier in all 78). A Kismet `XSeqAct_SpawnAI` has `SpawnDirectory` + `SpawnerCollection` (a name matched against `XAIGroupSpawner.SpawnerCollections`); each directory entry is placed on a group spawner of that collection whose `SpawnGroupFilters` holds that group. Group names below omit the `DLCA_Arc_XAISpawnGroups.DLCA_F_` prefix and `_Group` suffix (Siren is `DLCA_Arc_XAISpawnGroups.DLCA_Siren_Group`).

**ZEP** (`DLCA_Arc_ZEP_SpawnDirectories.DLCA_ZEP_WaveNN`, in `DLCA_ZEP_P`; used by `DLCA_ZEP_Game...Main_Sequence.WaveNN.XSeqAct_SpawnAI_*` with collection `ZepCollection<N>`; spawners are the `XAIRandomAppearanceGroupSpawner` actors in `DCLA_ZEP_Wave<N>`):

| Directory | Contents | Total |
|---|---|---|
| DLCA_ZEP_Wave01 | 3 Pistol, 2 Melee | 5 |
| DLCA_ZEP_Wave02 | 4 MachineGunner, 2 Melee | 6 |
| DLCA_ZEP_Wave03 | 3 Carbine, 2 Shotgun | 5 |
| DLCA_ZEP_Wave04 | 3 Carbine, 1 Flak, 2 Shotgun | 6 |
| DLCA_ZEP_Wave05 | 1 Handyman | 1 |
| DLCA_ZEP_Wave06 | 2 RPG, 2 Carbine, 2 Melee | 6 |
| DLCA_ZEP_Wave07 | 2 Sniper, 1 MOC, 3 Shotgun | 6 |
| DLCA_ZEP_Wave08 | 2 MOC, 2 Flak | 4 |
| DLCA_ZEP_Wave09 | 1 Handyman, 3 Carbine, 2 HandCannon | 6 |
| (no DLCA_ZEP_Wave10) | Wave10's two `XSeqAct_SpawnAI` ops have no directory; `DLCA_ZEP_Game` holds 5 `XAIScriptedSpawner` (1 `DLCA_Siren_Pawn` label `ZepCenter`, 2 Carbine, 2 MachineGunner) and 3 `XAIDeadSpawner` (`DLCA_Melee_Pawn` corpses for the Siren to raise); that these are wave 10 is (inferred) | 5 + 3 corpses |
| DLCA_ZEP_Wave11 | 1 Patriot, 2 Carbine, 1 DevilsKiss | 4 |
| DLCA_ZEP_Wave12 | 2 DevilsKiss, 2 MOC | 4 |
| DLCA_ZEP_Wave13 | 1 Handyman, 2 DevilsKiss | 3 |
| DLCA_ZEP_Wave14 | 1 MOC, 2 Sniper, 2 Shotgun | 5 |
| DLCA_ZEP_Wave15 | 2 Handyman, 1 Patriot | 3 |

**BW** (`DLCA_Arc_BW_SpawnDirectories.*`, in `DLCA_BW_P`; all 23 `XSeqAct_SpawnAI` are in `DLCA_BW_Game...Main_Sequence`; collection in brackets; spawners are `XAIGroupSpawner` actors in `DLCA_BW_Game`, 3 more in `DLCA_BW_Zep` for `Wave_15_c`):

| Directory [SpawnerCollection] | Contents | Total |
|---|---|---|
| DLCA_BW_Wave01 [Wave_01] | 3 MachineGunner, 2 RPG, 2 Shotgun | 7 |
| DLCA_BW_Wave02 [Wave_02] | 3 MachineGunner, 1 Patriot, 1 DevilsKiss | 5 |
| DLCA_BW_Wave02B [Wave_02B] | 3 MachineGunner, 1 MOC | 4 |
| DLCA_BW_Wave03 [Wave_03] | 4 DevilsKiss | 4 |
| DLCA_BW_Wave03B [Wave_03B] | 2 DevilsKiss | 2 |
| DLCA_BW_Wave04 [Wave_04] | 3 MachineGunner, 2 Flak, 2 HandCannon | 7 |
| DLCA_BW_Wave04B [Wave_04B] | 2 MachineGunner, 2 Melee | 4 |
| DLCA_BW_Wave05 [Wave_05] | 3 Sniper | 3 |
| DLCA_BW_Wave05B [Wave_05B] | 3 Melee | 3 |
| DLCA_BW_Wave05C [Wave_05C] | 3 Melee | 3 |
| DLCA_BW_Wave06 [Wave_06] | 1 Handyman | 1 |
| DLCA_BW_Wave07 [Wave_07] | 1 RPG, 2 MachineGunner, 2 Melee | 5 |
| DLCA_BW_Wave07B [Wave_07B] | 1 Patriot, 3 MachineGunner, 2 Melee | 6 |
| DLCA_BW_Wave08 [Wave_08] | 1 Flak, 3 Shotgun, 2 MachineGunner | 6 |
| DLCA_BW_Wave09 [Wave_09] | 2 Patriot, 5 MachineGunner, 1 MOC | 8 |
| DLCA_BW_Wave10 [Wave10] | 2 Flak, 3 Shotgun, 3 MachineGunner | 8 |
| DLCA_BW_Wave11 [Wave_11_a] | 5 MachineGunner, 2 Shotgun, 1 Patriot | 8 |
| DLCA_BW_Wave12 [Wave_12_a] | 5 MachineGunner, 2 Shotgun, 1 Sniper | 8 |
| DLCA_BW_Wave13 [Wave_13_a] | 4 MachineGunner, 1 Flak, 2 Melee | 7 |
| DLCA_BW_Wave14 [Wave_14_a] | 4 Pistol, 1 Handyman | 5 |
| DLCA_BW_Wave15 [Wave_15_a] | 3 MachineGunner, 1 HandCannon, 1 RPG | 5 |
| DLCA_BW_Wave15B [Wave_15_b] | 1 MachineGunner, 1 HandCannon, 1 RPG | 3 |
| DLCA_BW_Wave15C [Wave_15_c] | 1 MachineGunner, 2 HandCannon, 1 Shotgun | 4 |

**EMP** (`DLCA_Arc_EMP_SpawnDirectories.*`, in `DLCA_EMP_Game`; note the one misnamed `DLC_EMP_Wave09B`; 28 `XSeqAct_SpawnAI` in `DLCA_EMP_Game...Main_Sequence`, one of them (`XSeqAct_SpawnAI_20`) without a directory; spawners are 119 `XAIGroupSpawner` in `DLCA_EMP_Game`):

| Directory [SpawnerCollection] | Contents | Total |
|---|---|---|
| DLCA_EMP_Wave01 [Emp_Wave01] | 3 MachineGunner, 2 Patriot | 5 |
| DLCA_EMP_Wave01B [Emp_Wave01B] | 4 Shotgun | 4 |
| DLCA_EMP_Wave02 [Emp_Wave02] | 2 MachineGunner, 4 Shotgun, 2 RPG | 8 |
| DLCA_EMP_Wave03 [Emp_Wave03] | 1 Carbine, 3 MachineGunner, 3 Flak | 7 |
| DLCA_EMP_Wave03B [Emp_Wave03B] | 2 MachineGunner, 2 HandCannon | 4 |
| DLCA_EMP_Wave04 [Emp_Wave04] | 4 MachineGunner, 2 HomingRPG, 2 HandCannon | 8 |
| DLCA_EMP_Wave05 [Emp_Wave05] | 2 Handyman | 2 |
| DLCA_EMP_Wave06 [Emp_Wave06] | 4 Sniper | 4 |
| DLCA_EMP_Wave06B [Emp_Wave06B and Emp_Wave06C, two ops] | 1 Sniper, 2 MachineGunner | 3 (each) |
| DLCA_EMP_Wave07 [Emp_Wave07] | 3 DevilsKiss, 2 HandCannon, 3 MachineGunner | 8 |
| DLCA_EMP_Wave08 [Emp_Wave08] | 2 Patriot, 1 RPG, 1 HandCannon, 3 MachineGunner | 7 |
| DLCA_EMP_Wave09_Start [Emp_Wave09] | 2 RPG | 2 |
| DLC_EMP_Wave09B [Emp_Wave09] | 4 MachineGunner | 4 |
| DLCA_EMP_Wave09_C [Emp_Wave09C] | 1 Patriot, 1 MachineGunner | 2 |
| DLCA_EMP_Wave09_D [Emp_Wave09D] | 2 MachineGunner, 1 Siren | 3 |
| DLCA_EMP_Wave10 [Emp_Wave10] | 5 Melee, 2 MachineGunner | 7 |
| DLCA_EMP_Wave10B [Emp_Wave10B] | 4 Melee | 4 |
| DLCA_EMP_Wave10C [Emp_Wave10C] | 4 Melee | 4 |
| DLCA_EMP_Wave11 [Emp_Wave11] | 2 Handyman | 2 |
| DLCA_EMP_Wave12 [Emp_Wave12] | 2 Patriot, 5 MachineGunner, 1 MOC | 8 |
| DLCA_EMP_Wave12B [Emp_Wave12B] | 1 MOC | 1 |
| DLCA_EMP_Wave13 [Emp_Wave13] | 2 Pistol, 1 Shotgun, 2 MachineGunner | 5 |
| DLCA_EMP_Wave13B [Emp_Wave13B] | 4 Shotgun, 2 MachineGunner | 6 |
| DLCA_EMP_Wave13C [Emp_Wave13C] | 1 Shotgun, 2 HandCannon, 1 MachineGunner | 4 |
| DLCA_EMP_Wave14 [Emp_Wave14] | 1 Handyman | 1 |
| DLCA_EMP_Wave15 [Emp_Wave15] | 1 Siren | 1 |

EMP also has `XAIDeadSpawner` corpses for the Siren (class `XAIDeadSpawner : XAIScriptedSpawner`; `SpawnInfo.bGiveDefaultInventory = False` on the ZEP ones): 6 in `DLCA_EMP_Game` (MachineGunner), 4 in `DLCA_EMP_Brg8Corpse` (3 MachineGunner, 1 Shotgun), 4 in `DLCA_EMP_Brg9Corpse` (2 MachineGunner, 1 Shotgun, 1 Flakman), 3 in `DLCA_EMP_Brg10Corpse` (2 MachineGunner, 1 Flakman), all `Faction = Founders`. These spawn dead pawns of the normal enemy archetypes: the enemy scan must skip dead pawns or it will count corpses.

**TWN** (`DLCA_Arc_TWN_SpawnDirectories.DLCA_TWN_Wave_01..15`, in `DLCA_TWN_Game`): each directory holds exactly ONE group, used with collection `Wave<N>` and one `XAIGroupSpawner` per collection; the bulk of TWN enemies come from **111 `XAIScriptedSpawner`** actors in `DLCA_TWN_Game` that name the archetype directly in `SpawnInfo.PawnArch` (fed to the 21 `XSeqAct_SpawnAI` ops that have no directory; three of those use `SpawnerCollection = Room1Wave10Thru20`).

| Directory [collection] | Group | Directory [collection] | Group |
|---|---|---|---|
| DLCA_TWN_Wave_01 [Wave1] | Melee | DLCA_TWN_Wave_09 [Wave9] | Carbine |
| DLCA_TWN_Wave_02 [Wave2] | Pistol | DLCA_TWN_Wave_10 [Wave10] | Patriot |
| DLCA_TWN_Wave_03 [Wave3] | MachineGunner | DLCA_TWN_Wave_11 [Wave11] | RPG |
| DLCA_TWN_Wave_04 [Wave4] | Shotgun | DLCA_TWN_Wave_12 [Wave12] | DevilsKiss |
| DLCA_TWN_Wave_05 [Wave5] | Handyman | DLCA_TWN_Wave_13 [Wave13] | HomingRPG |
| DLCA_TWN_Wave_06 [Wave6] | Sniper | DLCA_TWN_Wave_14 [Wave14] | MOC |
| DLCA_TWN_Wave_07 [Wave7] | HandCannon | DLCA_TWN_Wave_15 [Wave15] | ShotgunArmored |
| DLCA_TWN_Wave_08 [Wave8] | Flak | | |

TWN scripted spawner totals by `SpawnInfo.PawnArch` (all `Faction = Founders`): MachineGunner 28, Pistol 17, DKBeta 11, RPG 10, Carbine 6, Flakman 7, Melee 6, Shotgun 6, Sniper 7, Patriot 4, HandCannon 3, MoCMan 3, Handyman 3. Plus `DLCA_TWN_Barge_A_Nar`: 2 `XAIScriptedSpawner` (MachineGunner) driven by an `XSeqAct_SpawnScriptedAI`.

How found: `pkg.py dump <pkg> '^XAISpawnDirectory$'` (raw `dirs_*.txt`, summary `dirs_summary.txt` by `sumdirs.py`); `pkg.py dump <pkg> '^XSeqAct_SpawnAI$'` (table `spawnai_table.txt`); `pkg.py dump <pkg> '^(XAIGroupSpawner|XAIRandomAppearanceGroupSpawner)$'` and `'^(XAIScriptedSpawner|XAIDeadSpawner|XSubstantiatableAISpawner|XSeqAct_SpawnScriptedAI)$'` (raw `spawners/*.txt`, summaries `spawners_summary.txt`, `agg.txt`).

### 4. Turrets and other enemy-like actors (class `XTurret : XReactiveSkeletalMeshActor`; not pawns)

`XTurret` has no controller and no `XHealth`; health is `XReactiveActor.MaxHealth` / `CurrentHealth`; faction is `TurretStateInfo.Faction` (name) and run-time `FactionID` / `DefaultFaction`; `FactionToSetOnHacked = Mesmerized` when possessed.

Hostile placed turrets (not `Arc_TearPrefabs`):

| Placed actor (run-time path) | Archetype | Parent chain | MaxHealth / CurrentHealth | Faction | Weapon | Location (level-local) | Yaw |
|---|---|---|---|---|---|---|---|
| `DLCA_BW_Balloon_A.TheWorld.PersistentLevel.XTurret_0` | `DLCA_Arc_Turret.DLCA_Turret_Balloon` | `<- Arc_XTurret.Turret_GunBalloon_Base` | 670 / 278 | instance sets `'Vox Populi'` | `Arc_XTurret.DamageTypes.Turret_MachineGun_Damage`, MaxTargetDistance 7500 | (11616.0, 5840.0, 3648.0) | -8192 |
| `DLCA_BW_Barge_3.TheWorld.PersistentLevel.XTurret_1` | `DLCA_Arc_Turret.DLCA_Turret_BombardmentBW2Gunship` | `<- Arc_XZeppelins.BombardmentTurretAWide_BW2Gunship <- Arc_XZeppelins.BombardmentTurretANarrow` | 1800 / 1800 | Founders | projectile `Arc_XZeppelins.BombardmentTurretA_Projectile`, range 20000 | (16788.0, 9672.0, 3511.0) | -15360 |
| `DLCA_EMP_Zep.TheWorld.PersistentLevel.XTurret_1` | `Arc_XZeppelins.BombardmentTurretAWide_BW2Gunship` | `<- Arc_XZeppelins.BombardmentTurretANarrow` | instance `MaxHealth = 180000` (archetype 1800 / 1800) | Founders | same projectile | (30282.0, -16440.5, -2692.0) | -30720 |
| `DLCA_TWN_Balloon_A.TheWorld.PersistentLevel.XTurret_1` | `Arc_XTurret.Turret_GunBalloon_Base` | (root) | 670 / 278 | Founders | machine gun, range 7500 | (6976.0, -288.0, -2928.0) | -16384 |
| `DLCA_TWN_Balloon_B.TheWorld.PersistentLevel.XTurret_2` | `Arc_XTurret.Turret_GunBalloon_Base` | (root) | 670 / 278 | Founders | same | (-2176.0, 1936.0, -3424.0) | -16384 |
| `DLCA_TWN_Balloon_C.TheWorld.PersistentLevel.XTurret_3` | `Arc_XTurret.Turret_GunBalloon_Base` | (root) | 670 / 278 | Founders | same | (4272.0, -4912.0, -5600.0) | -22528 |
| `DLCA_TWN_Balloon_D.TheWorld.PersistentLevel.XTurret_4` | `Arc_XTurret.Turret_GunBalloon_Base` | (root) | 670 / 278 | Founders | same | (-520.5, -5022.1, -5376.0) | -11264 |

Gun balloon = "Mosquito" (inferred from `UseDisplayString = TURRET` + balloon archetype name; the word Mosquito is not in the data). Whether these turrets count toward `NumberOfEnemiesLeft` is not readable from the archetypes; they are not `XPawn`, so a pawn scan will never see them.

Friendly Elizabeth tears (substantiatable; listed so the scan can exclude them). Archetype chain `Arc_TearPrefabs.* <- Arc_XSubstantiatableActors.Instantiable_* <- Arc_XTurret.*`:

| Tear archetype | Class | Archetype `TurretStateInfo.Faction` | MaxHealth / Current | Placed in (count) |
|---|---|---|---|---|
| `Arc_TearPrefabs.Turret_Sandbags_MachineGun.Turret_Statue_MachineGun_Arc1` | XTurret | `PlayerAllies` (from `Arc_XSubstantiatableActors.Instantiable_MGTurret`) | 670 / 370 | `DCLA_ZEP_Tear_Ship` 1, `DLCA_BW_Barge_1` 2, `DLCA_BW_Game` 2, `DLCA_BW_Zep` 1, `DLCA_EMP_Game` 2, `DLCA_TWN_Geo_Atrium` 1, `DLCA_TWN_Geo_Rooftops` 1 |
| `Arc_TearPrefabs.Turret_Sandbags_RPG.Turret_Sandbags_RPG_7Arc0` | XTurret | `Founders` on the archetype (no ally faction set statically; run-time value unknown) | 670 / 370 | `DCLA_ZEP_Tear_Ship` 1, `DLCA_BW_Barge_1` 1, `DLCA_BW_Game` 1, `DLCA_EMP_Game` 2 |
| `Arc_TearPrefabs.Turret_Statue_RPG.Turret_Statue_RPG_3Arc0` | XTurret | `Founders` (same remark) | 670 / 370 | `DLCA_TWN_Geo_Rooftops` 1 |
| `Arc_TearPrefabs.Turret_GunBalloon.Turret_GunBalloon_Arc1` | XTurret | `Mesmerized` | 670 / 278 | `DLCA_BW_TurretBall_1` 1, `DLCA_EMP_Turret1`/`2`/`3` 1 each, `DLCA_TWN_Bloon_Tear_1`..`4` 1 each |
| `Arc_TearPrefabs.Turret_Airship_Bombardment.Turret_Airship_Bombardment_Arc1` | XTurret | `Founders` (same remark) | 3000 / 2000 | `DLCA_EMP_Game` 1 |
| `Arc_TearPrefabs.Decoy_Booker.Decoy_LizRoom_21Arc0` | XElizabethAggroDecoy (`: XTurret`) | `Players` | 1000 | `DCLA_ZEP_Tear_Ship` 1, `DLCA_BW_Game` 1, `DLCA_EMP_Brg12` 1, `DLCA_EMP_Game` 2, `DLCA_EMP_Zep` 1, `DLCA_TWN_Geo_Atrium` 1, `DLCA_TWN_Geo_Rooftops` 1 |
| `DLCA_Arc_TearPrefabs.DLCA_Patriot.Patriot_Arc0` | XSubstantiatableAISpawner | spawns `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear`, `SpawnInfo.Faction = Mesmerized` (inherited from `Arc_XSubstantiatableActors.AIs.Substantiable_AI_Friendly_Patriot`), override `Arc_XAIAppearanceOverrides.AIAppearance_Patriot_Tear` | - | `DLCA_ZEP_Tear_Ext` 1, `DLCA_EMP_Game` 1, `DLCA_EMP_Brg11` 1 |

The tear Patriot is an `XHuman` with an `XAIController` (archetype `Arc_XAIPatriot.Controllers.XAI_Patriot_Controller`): it passes a class-only enemy test. Exclude by ObjectArchetype `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear`.

Also `XTurret` but irrelevant: `Arc_XWeaponSlave.Turrets.WeaponSlaveTurret_{Base,Carbine,Flak,Gatling,HandCannon,MG,Pistol,RPG,Shotgun,Sniper,VP_Carbine,VP_Flak,VP_MG,VP_Shotgun}` (archetypes in every `DLCA_*_P`, `dlca_CoalescedItems`; 13 of them loaded in the hub ObjectDump).

Full placed list with coordinates: `p2_enemies/placed_table.txt`.

How found: `pkg.py dump <pkg> '^(XTurret|XElizabethAggroDecoy)$'` for the 26 packages with placed instances (raw `placed/*.txt`, table by `placedtab.py`); effective archetype values by `tinfo.py` / `table.py`.

### 5. Appearance overrides, factions and levels set by spawners

`XAIAppearanceOverride` properties actually set in the DLC (64 exports checked): `PawnAttachmentSetOverride`, `CompatibleBodyMeshes`, `BodyMeshOverrides[].SkeletalMesh`, `VoiceTypeCollectionOverride`, `SubtitledSpeaker`, and `ThirdPersonRHWeaponModelMeshOverrides` (4 exports). Nothing gameplay-related. Naming: `AIAppearance_Combat_<Pistol|Short|Med|Long|Exp|HC>_<F|VP>[_T1|_T2|_T3]` (F = Founder look, VP = Vox look, T = tier of armour look), `AIAppearance_DevilsKissBeta_<F|VP>`, `AIAppearance_Handyman_VP`, `AIAppearance_MoC`, `AIAppearance_MoC_VP`, `AIAppearance_Patriot`, `AIAppearance_Patriot_Lincoln`, `AIAppearance_Patriot_Tear`, and the DLC's own `DLCA_Arc_XAIAppearanceOverride.DLCA_AIAppearance_Toasty`.

Overrides used per archetype over all spawners (count of spawner actors):

| Archetype | Overrides (package prefix `Arc_XAIAppearanceOverrides.` omitted) | Spawner factions |
|---|---|---|
| Melee | Combat_Short_F 18, Combat_Short_F_T2 4, Combat_Short_F_T3 6, Combat_Short_VP_T3 15, DLCA Toasty 1 | 'Founders - Assasins' 9, 'Vox Populi' 14, Founders 20, unset 1 |
| Pistol | Combat_Pistol_F 10, Combat_Pistol_F_T2 10, Combat_Pistol_F_T3 4, Combat_Pistol_VP 2, Combat_Med_F_T1 1 | 'Founders - Assasins' 3, Founders 23, unset 1 |
| HandCannon | Combat_HC_F 2, Combat_HC_F_T3 4, Combat_HC_VP_T3 9, Combat_Pistol_F 3, Combat_Pistol_F_T2 1, Combat_Pistol_F_T3 1 | 'Founders - Assasins' 2, 'Vox Populi' 6, Founders 12 |
| MachineGunner | Combat_Med_F_T1 29, _F_T2 20, _F_T3 36, Combat_Med_VP 13, _VP_T2 20, _VP_T3 34, Combat_Pistol_F 1 | 'Founders - Assasins' 8, 'Vox Populi' 48, Founders 87, unset 10 |
| Carbine | Combat_Med_F_T1 20, _T2 1, _T3 2, Combat_Long_F 2 | 'Founders - Assasins' 18, Founders 7 |
| Shotgun | Combat_Short_F 6, _F_T2 9, _F_T3 8, Combat_Short_VP_T3 20, Combat_Exp_F_T1 1, Combat_Exp_F_T2 2 | 'Founders - Assasins' 9, 'Vox Populi' 13, Founders 23, unset 1 |
| Sniper | Combat_Long_F 9, _F_T2 2, _F_T3 10, Combat_Long_VP_T3 1 | 'Founders - Assasins' 4, 'Vox Populi' 4, Founders 13, unset 1 |
| RPG | Combat_Exp_F_T1 5, _T2 9, _T3 5, Combat_Exp_VP_T3 5 | 'Founders - Assasins' 2, 'Vox Populi' 5, Founders 17 |
| Flakman | Combat_Exp_F_T1 8, _T2 1, _T3 6, Combat_Exp_VP_T3 6 | 'Founders - Assasins' 3, 'Vox Populi' 6, Founders 12 |
| DKBeta | DevilsKissBeta_F 18, DevilsKissBeta_VP 3, Combat_Exp_F_T1 2, Combat_Med_F_T1 1, none 2 | 'Founders - Assasins' 5, 'Vox Populi' 7, Founders 14 |
| MoCMan | MoC 4, MoC_VP 3, Combat_Med_F_T1 3, Combat_Short_F 1, none 2 | 'Founders - Assasins' 6, 'Vox Populi' 2, Founders 5 |
| Patriot | Patriot 10, Patriot_Lincoln 8 | 'Founders - Assasins' 2, 'Vox Populi' 5, Founders 11 |
| Handyman | none 12, Handyman_VP 4 | 'Founders - Assasins' 5, 'Vox Populi' 2, Founders 8, unset 1 |
| Siren | none 3 | 'Founders - Assasins' 1, Founders 2 |

The faction name `'Founders - Assasins'` is spelled exactly so (one "s" in the middle). ZEP wave spawners are `XAIRandomAppearanceGroupSpawner` (array `PawnAppearanceOverrides`); BW/EMP/TWN use `XAIGroupSpawner` (single `PawnAppearanceOverride`); scripted, dead and tear spawners use `SpawnInfo.PawnAppearanceOverride` (struct `AISpawnInfo`: `PawnArch`, `PawnLabels`, `PawnAppearanceOverride`, `Faction`, `MinAILevel`, `MaxAILevel`, `bGiveDefaultLoot`, `bGiveDefaultInventory`, `bSpawnWithWeaponEquipped`, `bGainsFactionMemberKnowledge`, `bCanBeReapedByCorpseManager`, `SirenResurrectionAnimSet`).

AI level: no arena spawner sets `MinAILevel`/`MaxAILevel`; the level comes from `XSeqAct_ModifyWorldAILevel.WorldAILevelToSet` ops (60 per arena in `DLCA_ZEP_Game`, `DLCA_BW_Game`; 120 in `DLCA_EMP_Game`, `DLCA_TWN_Game`; values in ZEP range 1..141). With `HealthGrowth = 1` on all 15 enemy archetypes the level does not grow their health if growth is exponential in level (inferred); the tear Patriot has `HealthGrowth = 1.003`.

Hub enemy ("Toasty"):

| Item | Value |
|---|---|
| Spawner | `DLCA_HUB_Gallery_Game.TheWorld.PersistentLevel.XAIScriptedSpawner_0`, `bForceSpawn = True` |
| `SpawnInfo` | `PawnArch = DLCA_Arc_Melee.DLCA_Melee_Pawn`, `PawnLabels = [Toasty]`, `PawnAppearanceOverride = DLCA_Arc_XAIAppearanceOverride.DLCA_AIAppearance_Toasty`, `Faction = Founders`, `MinAILevel = MaxAILevel = 161`, `bGiveDefaultLoot = False`, `bSpawnWithWeaponEquipped = True` |
| Location (level-local) | (50970.8, -17855.2, 5328.5), yaw -448 |
| Kismet | `DLCA_HUB_Gallery_Game.TheWorld.PersistentLevel.Main_Sequence.Prefabs.Splicer.XSeqAct_SpawnScriptedAI_0` (output `Finished` -> `...Splicer.XSeqAct_SubstantiateObject_1`; event link `...Splicer.XSeqEvent_TakeDamage_0`) |

Loaded in the hub ObjectDump (2026-12-11): `DLCA_Arc_Melee.DLCA_Melee_Pawn`, `Arc_XAIMelee.XAI_MeleeBeta_Pawn`, `Arc_XAIBase.XAI_HumanBase_Pawn`, `Arc_XBasePawns.XBaseHuman`, `DLCA_Arc_General.DLCA_XPlayerPawn`, `Arc_XPlayer.XPlayerPawn`, `Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia` (+ `XAI_ElizabethAdult_Pawn`, `XAI_ElizabethBase_Pawn`); controllers `DLCA_Arc_Melee.DLCA_MeleeBeta_Controller`, `Arc_XAIMelee.XAI_MeleeBeta_Controller`, `Arc_XAIBase.XAI_HumanBase_Controller`, `Arc_XAIElizabeth.XAIElizabethController_Controller`; `DLCA_Arc_XAIAppearanceOverride.DLCA_AIAppearance_Toasty`. Live pawns there: `DLCA_Master_P.TheWorld.PersistentLevel.XHuman_0` (player) and `XHuman_1`, with `XPlayerControllerSPChallenge_0` and `XAIElizabethController_0`. No other enemy archetype, spawn group or spawn directory is loaded in the hub. Spawned pawns are named in the persistent level (`DLCA_Master_P.TheWorld.PersistentLevel.XHuman_N`), not in the level of their spawner.

Elizabeth: `Elizabeth_AdultLiz.TheWorld.PersistentLevel.Main_Sequence.XSeqAct_SpawnRadialAI_1` spawns `PawnArch = Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia`, `Faction = Elizabeth` (`CharacterType = XCT_Elizabeth`, controller archetype `Arc_XAIElizabeth.XAIElizabethController_Controller`, class `XAIElizabethController : XAIController`).

How found: `pkg.py dump <pkg> '^XAIAppearanceOverride$'` (raw `appear_*.txt`); `agg.py` over `spawners_summary.txt`; `pkg.py dump DLCA_ZEP_Game.xxx '^XSeqAct_ModifyWorldAILevel$'`; `grep` on `ObjectDump.txt` for classes `XHuman|XTurret|XAIController|XAISpawnGroup|XAISpawnDirectory|XAIAppearanceOverride|XAIElizabethController|XPlayerControllerSPChallenge` (`hub_objdump.txt`); `pkg.py dump Elizabeth_AdultLiz.xxx '^XSeqAct_SpawnRadialAI$'`.

### 6. What the mod's enemy scan must accept

Pawn class -> controller class pairs:

| Pawn class | Controller class | Accept as enemy when |
|---|---|---|
| `XHuman` | `XAIController` (exact class; instance names `XAIController_N`) | ObjectArchetype is one of the 14 enemy paths in table 1 (not `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear`), pawn alive, not possessed |
| `XHuman` | `XAIElizabethController` | never (Elizabeth) |
| `XHuman` | `XPlayerControllerSPChallenge` | never (player, archetype `DLCA_Arc_General.DLCA_XPlayerPawn`) |

That is the complete list: no other `XPawn` subclass is exported by any DLCA package (script DB subclasses are only `XHumanoid`, `XHuman`, `XDLC2Pawn`, `XDLCCPawn`; the last two are unused here), and there is no other AI controller class (`XDLC2AIController` unused).

Enemy archetype allow-list (14): `DLCA_Arc_Melee.DLCA_Melee_Pawn`, `DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn`, `DLCA_Arc_HandCannon.DLCA_HandCannonBeta_Pawn`, `DLCA_Arc_MachineGunner.DLCA_MachineGunner_Pawn`, `DLCA_Arc_CarbineBeta.DLCA_CarbineBeta_Pawn`, `DLCA_Arc_Shotgun.DLCA_ShotgunBeta_Pawn`, `DLCA_Arc_Sniper.DLCA_Sniper_Pawn`, `DLCA_Arc_RPG.DLCA_RPGBeta_Pawn`, `DLCA_Arc_Flakman.DLCA_Flakman_Pawn`, `DLCA_Arc_DKBeta.DLCA_DKBeta_Pawn`, `DLCA_Arc_MoCMan.DLCA_MoCMan_Pawn`, `DLCA_Arc_Patriot.DLCA_Patriot_Pawn`, `DLCA_Arc_Handyman.DLCA_Handyman_Pawn`, `DLCA_Arc_Siren.DLCA_Siren_Pawn`.

Traps for the scan:
- Corpses: `XAIDeadSpawner` creates dead `XHuman` pawns of enemy archetypes (ZEP 3, EMP 17) for the Siren; a Siren can raise them, so the same pawn may become live later.
- Possessed enemies keep class and archetype; possessed Patriots change faction to `Mesmerized`.
- Base-game parents (`Arc_XAI*.…_Pawn`) are loaded as archetypes only; the one base-game archetype spawned directly is `Arc_XAIPatriot.Patriot_Pawn` / `Arc_XAIMachineGunner.XAI_GunnerBeta_Pawn` named by the base tear archetypes `Arc_XSubstantiatableActors.AIs.Substantiable_AI_Friendly_Patriot` (`Faction = Mesmerized`) and `...Substantiatable_AI_Friendly_MG_Beta` (`Faction = PlayerAllies`); no placed actor uses those two directly (every placed one is `DLCA_Arc_TearPrefabs.DLCA_Patriot.Patriot_Arc0`).
- Turrets are `XTurret` actors, outside any pawn scan (table 4).

### Not readable statically

- Why run-time `XHealthMax` is 294 / 540 for `BaseHealthMax` 292 / 536 (a +0.7 % modifier applied in native code or by an attribute).
- Run-time faction of the RPG / bombardment tear turrets after Elizabeth opens them (archetype says `Founders`).
- Whether `NumberOfEnemiesLeft` counts turrets, corpses or raised corpses.


