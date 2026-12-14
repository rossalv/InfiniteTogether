# Clash in the Clouds arenas for 0.11.0 (static recon, 2026-12-14)

- **Game build:** BioShock Infinite: Legacy Edition, Steam build 26635214, CL 29795.
- **Sources:** the cooked packages in `DLC\DLCA\CookedPCConsole_FR` and the base-game packages, read with `tools/recon/pkg.py` (`exports`, `props`, `dump`, `kismet`, `actors`, and `class` / `func` / `enum` / `search` on the script DB); the export index `exports_index.tsv`; the `DLC\DLCA` ini and `Localization\INT` files; the hub's run-time `ObjectDump.txt` and `ClassDump.txt` of 2026-12-11.
- **Nothing here was seen in the running game; it is all static unless marked (seen at run time).** Facts that PLAN.md recorded at run time are named as such.
- **Positions** are `XPrivateLocalLocation`, local to the actor's floating section (the section is named next to the position when known; "sec 0" or "no Guid" = world, inferred). Rotations: 65536 = 360 deg. Coordinates are rounded to 0.1.
- **Marks:** "(inferred)", "(unverified)", "Not found statically" and "[verifier ...]" are kept from the section files. Every section was re-checked by a second agent (see "Appendix: verification notes"). Editor's notes added while merging are marked "(editor)" and only point at facts stated elsewhere in this document.
- **How this file is built:** six section files (packages and hub, ZEP, BW, EMP, TWN, enemy archetypes) merged by topic. Inside an arena subsection, "2a" .. "2e" and "§2x" mean that arena's subsection in the matching part of this document (2a "Packages and levels", 2b "The paintings", 2c "Waves", 2d "Floating sections ...", 2e "Starting a wave"); "Key answer N" means item N of that arena's list under "Arena summaries"; in the enemy part, "table N" and "section N" mean its numbered subsections. Relative scratch paths in "How found" lines are under `dist\recon-0.11.0\`.
- **Arena codes:** ZEP = The O.P.S. Zeal, BW = Duke and Dimwit Theater, EMP = Emporia Arcade, TWN = Raven's Dome. Common abbreviations: `ARE_n` = `XSeqAct_ActivateRemoteEvent_n`, `RE_n` = `XSeqEvent_RemoteEvent_n`, `MLS_n` = `XSeqAct_MultiLevelStreaming_n`, FS / sec = floating section, FWIT = the `DLCA_<X>_P_FWIT` floating-section index table.
- **Armory prefab prefix:** every arena's interstitial room is `DLCA_<X>_Armory_Game.TheWorld.PersistentLevel.Main_Sequence.Prefabs.DLCA_InterstitialRoom_PFB_Seq`. The arena sections abbreviate it differently: ZEP `IR`, BW `IAP`, EMP `PFB.`, TWN `P.` The op names after the prefix follow the same pattern in all four (for example `XSeqAct_ActivateRemoteEvent_51` 'StartNextWave').

**Contents**

- [Key answers](#key-answers)
- [Arena summaries](#arena-summaries)
  - [Hub, map switching and paintings](#hub-map-switching-and-paintings)
  - [ZEP: The O.P.S. Zeal](#zep-the-ops-zeal)
  - [BW: Duke and Dimwit Theater](#bw-duke-and-dimwit-theater)
  - [EMP: Emporia Arcade](#emp-emporia-arcade)
  - [TWN: Raven's Dome](#twn-ravens-dome)
  - [Enemies (all arenas)](#enemies-all-arenas)
- [Packages and levels (2a)](#packages-and-levels-2a)
  - [All DLCA packages (2a-i, DLC\DLCA\CookedPCConsole_FR)](#all-dlca-packages-2a-i-dlcdlcacookedpcconsole_fr)
  - [Hub streaming and map switching (2a-ii)](#hub-streaming-and-map-switching-2a-ii)
  - [ZEP levels (2a)](#zep-levels-2a)
  - [BW levels (2a)](#bw-levels-2a)
  - [EMP levels (2a)](#emp-levels-2a)
  - [TWN levels (2a)](#twn-levels-2a)
- [The paintings and the arena locks (2b)](#the-paintings-and-the-arena-locks-2b)
  - [The four paintings (2b)](#the-four-paintings-2b)
  - [The lock: how "arena unlocked" is stored](#the-lock-how-arena-unlocked-is-stored)
  - [Starting Clash in the Clouds from the menu; checkpoints (hub side of 2e)](#starting-clash-in-the-clouds-from-the-menu-checkpoints-hub-side-of-2e)
- [Waves (2c)](#waves-2c)
  - [ZEP waves (2c)](#zep-waves-2c)
  - [BW waves (2c)](#bw-waves-2c)
  - [EMP waves (2c)](#emp-waves-2c)
  - [TWN waves (2c)](#twn-waves-2c)
  - [Enemy archetypes, spawn groups and directories (all arenas)](#enemy-archetypes-spawn-groups-and-directories-all-arenas)
- [Floating sections, skylines, hooks, tears, Elizabeth (2d)](#floating-sections-skylines-hooks-tears-elizabeth-2d)
  - [ZEP floating sections, skylines, tears, Elizabeth (2d)](#zep-floating-sections-skylines-tears-elizabeth-2d)
  - [BW floating sections, skylines, tears, Elizabeth (2d)](#bw-floating-sections-skylines-tears-elizabeth-2d)
  - [EMP floating sections, skylines, tears, Elizabeth (2d)](#emp-floating-sections-skylines-tears-elizabeth-2d)
  - [TWN floating sections, skylines, tears, Elizabeth (2d)](#twn-floating-sections-skylines-tears-elizabeth-2d)
- [Starting a wave: Prepare for battle and the armory door (2e)](#starting-a-wave-prepare-for-battle-and-the-armory-door-2e)
  - [ZEP wave start (2e)](#zep-wave-start-2e)
  - [BW wave start (2e)](#bw-wave-start-2e)
  - [EMP wave start (2e)](#emp-wave-start-2e)
  - [TWN wave start (2e)](#twn-wave-start-2e)
- [Open points](#open-points)
- [Appendix: verification notes](#appendix-verification-notes)
  - [Hub and packages](#hub-and-packages)
  - [ZEP](#zep)
  - [BW](#bw)
  - [EMP](#emp)
  - [TWN](#twn)
  - [Enemies](#enemies)
  - [Editor (merge of 2026-12-14)](#editor-merge-of-2026-12-14)

## Key answers

**Levels: how the mod tells where the player is**

- **One persistent map for everything: `DLCA_Master_P`.** It has no LevelStreaming objects of its own. It swaps one sub-persistent map at a time with `SeqAct_PrepareMapChange` (MainLevelName) → `SeqAct_CommitMapChange`, on its own remote events: `'Load DLCA Hub'` → `DLCA_HUB_P`, `'load DLCA_ZEP_P'` → `DLCA_Zep_p`, `'Load DLCA_BW_P'` → `DLCA_Bw_p`, `'load DLCA_twn_p'` → `DLCA_Twn_p`, `'Load DLCA_EMP_P'` → `DLCA_Emp_p`, and `'load DLCA_Reset_Level_P'` → `DLCA_RESET_LEVEL_P` (the restart hop). Kismet spells the names in mixed case while the files are `DLCA_<X>_P.xxx`, so compare level and package names case-insensitively.
- **Arena marker level = `DLCA_<X>_Game`.** `DLCA_ZEP_Game` and `DLCA_BW_Game` are LevelStreamingAlwaysLoaded. `DLCA_EMP_Game` (made visible by `DLCA_EMP_P.TheWorld.PersistentLevel.XLevelStreamingVolume_0`) and `DLCA_TWN_Game` (loaded on the map's LevelLoaded) are LevelStreamingKismet, so for EMP and TWN they appear later than the map change. Earlier signals: `Transient.LevelStreamingPersistent_<MainLevelName>` (name inferred from the hub's `Transient.LevelStreamingPersistent_DLCA_HUB_P`), and the named Kismet Int **`'Tier 1-4'`** (`DLCA_Master_P.TheWorld.PersistentLevel.Main_Sequence.SeqVar_Int_0`) = **1 ZEP, 2 BW, 3 TWN, 4 EMP**, set by each `DLCA_<X>_P...Main_Sequence.SeqEvent_LevelLoaded_3 → SeqAct_SetInt_0` when the arena map has loaded. The hub never resets it (0 before the first arena).
- **Streaming per arena** (objects in `DLCA_<X>_P.TheWorld`):
  - ZEP: 43 AlwaysLoaded + 4 Kismet. Nothing streams per wave.
  - BW: 30 AlwaysLoaded + 16 Kismet. Barges, the zeppelin and geometry stream per wave through `DLCA_BW_Game...Main_Sequence.SeqAct_Switch_2` on remote event 'Wave Loading Event'.
  - EMP: 18 AlwaysLoaded + 29 Kismet. Barges stream per wave through `DLCA_EMP_Game` `XSeqAct_MultiLevelStreaming_*` ops on 'StartWaveNN' (one on 'TeleportAfterWave3'). The streaming volume already holds later barges loaded but hidden, so "level present" does not mean "wave active".
  - TWN: 17 AlwaysLoaded + 38 Kismet. Barges `DLCA_TWN_Barge_B..H`, the freight hooks and the skyline stream per wave through `DLCA_TWN_Game` `SeqAct_Switch_2` on 'Wave Loading Event'.
  - In every arena `DLCA_Armory_Weapons` is loaded only while the player is in the armory.
- **Only ZEP has wave packages:** `DCLA_ZEP_Wave1..15` (sic, "DCLA"), all AlwaysLoaded (group `DLCA_ZEP_Waves`), each holding only `XAIRandomAppearanceGroupSpawner` actors (`DCLA_ZEP_Wave10` holds none). BW, EMP and TWN have no wave packages; their 15 waves are Kismet in `DLCA_<X>_Game`. The candidate names are other things: `DLCA_BW_Barge_1..5` / `Barge_A..C` and `DLCA_EMP_Brg1..15` (including `Brg8Corpse`, `Brg9Corpse`, `Brg10Corpse`) are flying barges (floating sections); `DLCA_TWN_Barge_A..J` are barges (A, I and J are never loaded, inferred), `DLCA_TWN_BHook_A..C` freight hooks, `DLCA_TWN_Bloon_Tear_1..4` balloon-turret tears, and `DLCA_TWN_Balloon_A..D` gun balloons (unused, inferred).

**The paintings and the locks**

- **Each painting is an invisible GO button** (`XReactiveStaticMeshActor`, archetype `Arc_XReactiveActors.Button`) in the level `DLCA_<X>_Transition`, which is loaded in the hub and in its own arena. Hub positions are world positions.

| Arena | GO button (full path) | Location | Yaw | UseDisplayString (English) | UNLOCK button, price |
|---|---|---|---|---|---|
| ZEP | `DLCA_ZEP_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_3` | 49652.0, -16720.8, 5532.0 | -16384 | 'GO TO THE OPS ZEAL' | none (starter-item gate) |
| BW | `DLCA_BW_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_0` | 49660.0, -17020.9, 5532.0 | 16384 | 'GO TO DUKE AND DIMWIT THEATER' | `..._3`, $250 |
| EMP | `DLCA_EMP_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_2` | 49676.1, -18261.7, 5544.0 | -16384 | 'GO TO EMPORIA ARCADE' | `..._1`, $1000 |
| TWN | `DLCA_TWN_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_0` | 49662.0, -17991.9, 5548.0 | 49152 | "GO TO RAVEN'S DOME" | `..._2`, $500 |

- **Locked or open: read the GO button's `bUseDisabled`** (True by default, False = open). The UNLOCK button starts enabled and is disabled once bought. Buying: UNLOCK 'Use Completed' → `XSeqAct_GetCurrency_0` → `SeqCond_CompareInt_0` (>= price) → `XSeqAct_AdjustCurrency_0` (-price) → `XSeqAct_ToggleReactiveActorUse_0` DisableUse on UNLOCK → `XSeqAct_ToggleReactiveActorUse_1` EnableUse on GO → remote event `TurnOn<X>Light`. No variable, quest or stat stores the unlock; the two flags come back from the checkpoint (inferred: the save is native). Look the buttons up by full path (`DLCA_Hub_Game.TheWorld.PersistentLevel.XReactiveStaticMeshActor_3` is a leaderboard button with the ZEP button's object name) and never by `UseDisplayString` (a Localized property). The native handler behind the toggle is `XReactiveActor.OnToggleReactiveActorUse(XSeqAct_ToggleReactiveActorUse Action)` (iNative 0, callable).
- **ZEP's GO button** is enabled by remote event `EnableZepButton`, sent by `DLCA_Hub_Game.TheWorld.PersistentLevel.Main_Sequence.SeqAct_AndGate_1` once both starter pickups are gone: `XLootContainerKAsset_0` (pistol, 52038.0, -17925.9, 5380.0) and `XLootContainerKActor_2` (shield tonic, 52009.5, -17898.0, 5377.2) (AndGate semantics inferred). The vigor stand `XLootContainerKActor_0` is not part of the gate.
- **Into an arena:** GO 'Use Completed' → `hubMusic_stop` (ZEP and TWN also `HideDoors`) → ability filter → camera fade → PHYS_Flying → loading screen (lookup `DLCA_04` ZEP, `DLCA_02` BW, `DLCA_03` EMP, `DLCA_01` TWN) 'FullyOpened' → teleport to an `XMarker` of the Transition level → the Master_P load event. **Out of an arena:** `Transition_hub` (or console event `Hub`) → loading screen `DLCA` → `'Load DLCA Hub'`. The arena exits are sent by `Main_Sequence.Prefabs.DLCA_PurchaseRes_Seq` in the death-dialog level (next bullets): `XSeqAct_ActivateRemoteEvent_14` 'load DLCA_Reset_Level_P' (restart; `DLCA_Reset_Level_P` then reloads the same arena by `'Tier 1-4'`) and `XSeqAct_ActivateRemoteEvent_1` / `_3` / `_28` `Transition_hub`. PLAN.md recorded at run time that leaving is a full reload through `XEntry_P`; that part is native.
- **Menu entry:** `DLC\DLCA\DLCA__XEngine.ini` `+DLCBundleData=(DLCName="DLCA", ..., FirstMapName="DLCA_Master_P", NumBookmarks=0, ..., AutoLoadLastCheckpointIfExists=true, ...)`: the menu opens `DLCA_Master_P` and loads the last checkpoint. The only checkpoint written in the hub is `DLCA_Save` (each time the hub loading screen closes, and at the 'SAVE PROGRESS' book).

**How waves spawn**

- **Every enemy comes from a Kismet `XSeqAct_SpawnAI` op** (a SpawnDirectory + SpawnerCollection name, or spawner actors linked directly). One spawner gives one pawn (inferred). Enemies simply appear at their spawners: no spawn effects, no skyline or ship arrival. Spawners on barges ride them, because their positions are local to the barge's floating section (`SpawnFloatingSectionGuid`).

| Arena | Spawn ops | Spawners |
|---|---|---|
| ZEP | 16 `XSeqAct_SpawnAI` in `DLCA_ZEP_Game.TheWorld.PersistentLevel.Main_Sequence.WaveNN` (14 with directory `DLCA_Arc_ZEP_SpawnDirectories.DLCA_ZEP_WaveNN` + collection `ZepCollectionN`, 2 in Wave10); scenario `XAIScenarioActor_0` | 69 `XAIRandomAppearanceGroupSpawner` in `DCLA_ZEP_WaveN`; wave 10: 5 `XAIScriptedSpawner` + 3 `XAIDeadSpawner` in `DLCA_ZEP_Game` |
| BW | 23 `DLCA_BW_Game.TheWorld.PersistentLevel.Main_Sequence.XSeqAct_SpawnAI_N`, directories `DLCA_Arc_BW_SpawnDirectories.DLCA_BW_WaveNN[B/C]`; scenario `DLCA_BW_Game...XAIScenarioActor_1` | 116 `XAIGroupSpawner`: 113 in `DLCA_BW_Game`, 3 (wave 15C) in the Kismet-streamed `DLCA_BW_Zep` |
| EMP | 28 `DLCA_EMP_Game.TheWorld.PersistentLevel.Main_Sequence.XSeqAct_SpawnAI_0.._27`, directories `DLCA_Arc_EMP_SpawnDirectories.*`; scenario `XAIScenarioActor_0` | 119 `XAIGroupSpawner` in `DLCA_EMP_Game`; `SpawnAI_20` spawns the corpses `XAIDeadSpawner_0.._5`; the corpse barges `Brg8Corpse..Brg10Corpse` have their own `XSeqAct_SpawnAI_0` and dead spawners |
| TWN | 18 live `DLCA_TWN_Game.TheWorld.PersistentLevel.Main_Sequence.XSeqAct_SpawnAI_*` with linked spawners; one `XAIScenarioActor_Wave_N` per wave | 111 `XAIScriptedSpawner` in `DLCA_TWN_Game`, 95 used live |

- **Enemies per wave** (waves 1 .. 15):

| Arena | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| ZEP | 5 | 6 | 5 | 6 | 1 | 6 | 6 | 4 | 6 | 5 + 3 raised corpses | 4 | 4 | 3 (inferred; 8 spawners) | 5 | 3 |
| BW (`iNumOfWaveGoons`) | 7 | 9 | 6 | 11 | 6 | 1 | 11 | 6 | 8 | 8 | 8 | 8 | 7 | 5 | 12 |
| EMP | 9 | 8 | 11 | 8 | 2 | 7 | 8 | 7 | dynamic (directories 11, + 6 revivable corpses) | 15 | 2 | 9 | 15 | 1 | 1 |
| TWN | 6 | 7 | 7 | 8 | 4 | 7 | 6 | 7 | 6 | 8 | 6 | 8 | 4 | 8 | 3 |

  Several BW, EMP and TWN waves spawn in two or more steps (a second op at "N left", on a touch trigger or on an event), so fewer pawns are present at once than the total. Wave 1: ZEP 3 PistolBeta + 2 Melee (matches the run-time count; the run-time "4 present, 5th after the first death" has no static trace), BW MG x3 + RPG x2 + Shotgun x2, TWN 3 PistolBeta + 2 MachineGunner + 1 Melee.

**What the enemies are**

- **Every enemy is class `XHuman` with controller class `XAIController`** (instances `XAIController_N`), Handyman, Patriot and Siren included. Tell kinds apart by ObjectArchetype path, never by class. The 14 enemy archetypes: `DLCA_Arc_Melee.DLCA_Melee_Pawn`, `DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn`, `DLCA_Arc_HandCannon.DLCA_HandCannonBeta_Pawn`, `DLCA_Arc_MachineGunner.DLCA_MachineGunner_Pawn`, `DLCA_Arc_CarbineBeta.DLCA_CarbineBeta_Pawn`, `DLCA_Arc_Shotgun.DLCA_ShotgunBeta_Pawn`, `DLCA_Arc_Sniper.DLCA_Sniper_Pawn`, `DLCA_Arc_RPG.DLCA_RPGBeta_Pawn`, `DLCA_Arc_Flakman.DLCA_Flakman_Pawn`, `DLCA_Arc_DKBeta.DLCA_DKBeta_Pawn`, `DLCA_Arc_MoCMan.DLCA_MoCMan_Pawn`, `DLCA_Arc_Patriot.DLCA_Patriot_Pawn`, `DLCA_Arc_Handyman.DLCA_Handyman_Pawn`, `DLCA_Arc_Siren.DLCA_Siren_Pawn`. All set `HealthGrowth = 1`; archetype `BaseHealthMax` 292 (Pistol) and 536 (Melee) became `XHealthMax` 294 and 540 at run time.
- **Same classes, not enemies:** the player `DLCA_Arc_General.DLCA_XPlayerPawn` (controller `XPlayerControllerSPChallenge`), Elizabeth `Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia` (controller class `XAIElizabethController`), and the ally tear Patriot `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear` (spawner faction `Mesmerized`). The game's own filter agrees: each arena's `XSeqVar_AIs` named `FinalAI` excludes exactly the tear Patriot. The faction set by spawners varies (`'Founders - Assasins'` in ZEP, `'Vox Populi'` in BW except the wave-14 pistols (`Founders`), `Founders` in EMP and TWN), so do not filter on one faction name. A possessed enemy keeps class and archetype and changes faction.
- **Not pawns:** hostile turrets are `XTurret` actors (health `MaxHealth` / `CurrentHealth`, faction `TurretStateInfo.Faction`): the BW gun balloon (`DLCA_BW_Balloon_A`) and gunship bombardment turret (`DLCA_BW_Barge_3.TheWorld.PersistentLevel.XTurret_1`; wave 8 also needs it destroyed, inferred), the EMP zeppelin bombardment turret (`MaxHealth = 180000`), and 4 TWN gun balloons in `DLCA_TWN_Balloon_A..D`, which no TWN op loads (editor: probably never present). `XAIDeadSpawner` corpses (ZEP 3, EMP 17) are dead enemy pawns that a Siren can raise (inferred). The hub can hold one hostile pawn: `DLCA_HUB_Gallery_Game` spawns a `DLCA_Arc_Melee.DLCA_Melee_Pawn` labelled `Toasty`.

**Floating sections, tears, Elizabeth**

- **Floating sections.** A spawner's `SpawnFloatingSectionGuid` equals the section actor's `FloatingSectionGuid` (FWIT calls it `ActorGuid`).
  - ZEP: 3 sections. The deck `DLCA_Zep_p.TheWorld.PersistentLevel.XFloatingSection_0` (section 1 at run time) moves only in z: `DLCA_ZEP_P` `Main_Sequence.SeqAct_Interp_0`, a looping Z track 0 → -151.0 → -0.06 over 7.98 s, started by remote event `StartShipWobbleDucky`. Armory `DLCA_ZEP_Armory_Game` `XFloatingSection_1` (section 2) is moved only by `Prefabs.SeqAct_Interp_7` ('Duck' group, on remote event `UD_Machine_ON`); intro `DLCA_ZEP_IntroCam_Nar` `XFloatingSection_0` (section 3) only by the intro `SeqAct_Interp_1` ('Barge' group). The indexes 1/2/3 are the run-time order from PLAN.md; no static index is stored, so match sections by Guid. 54 of the 69 wave spawners ride the deck; the other 15 have no Guid (world).
  - BW: index table `DLCA_BW_P_FWIT.XWorldFloatingSectionIndexTable` (14 entries); section actors `DLCA_BW_Game.TheWorld.PersistentLevel.XFloatingSection_N`. Barges arrive by `SeqAct_Interp` matinees (IMF_RelativeToInitial) and then loop a 7.806 s bob (z -152.7 .. +105.0; Barge_5's bob plays at PlayRate 0.7). Waves 15B and 15C spawn on the zeppelin (`DLCA_BW_Zep`, section 12).
  - EMP: index table `DLCA_EMP_P_FWIT.XWorldFloatingSectionIndexTable` (22 entries); 30 sections in `DLCA_EMP_Game`, plus `XFloatingSection_0` in `DLCA_EMP_P` and in `DLCA_EMP_Armory_Game`. Inner sections carry the actors; outer "mover" sections are moved by `SeqAct_Interp`. Bob 7.81 s (Brg6/7: 9.0 s). The ground sections GeoB (sec 20) and GameB/GeoA (sec 4) also move in some waves.
  - TWN: 33 `DLCA_TWN_FloatControl.TheWorld.PersistentLevel.XFloatingSection_0..32`, all moved by Matinee in `DLCA_TWN_FloatControl`: the islands FS1 Hotel, FS2 Rooftop, FS3 Atrium, and one section per barge. Bob 7.8056 s, z -153 .. +105.
- **Tears** are per-wave sets of `XSubstantiatableActorGroup`, switched by `XSeqAct_SubstantiateObject` ops on 'StartNextWave' / 'StartWaveNN' (ZEP: `DCLA_ZEP_Tear_Ship` 20 groups and `DLCA_ZEP_Tear_Ext` 13 groups). The ally tear Patriot spawners are `DLCA_ZEP_Tear_Ext...XSubstantiatableAISpawner_0` (waves 5, 9, 15), `DLCA_EMP_Game...XSubstantiatableAISpawner_1` and `DLCA_EMP_Brg11...XSubstantiatableAISpawner_2`.
- **Elizabeth is spawned, not placed, in every arena:** `Elizabeth_AdultLiz.TheWorld.PersistentLevel.Main_Sequence.XSeqAct_SpawnRadialAI_1` on remote event 'SpawnLiz' (sent by `Elizabeth_Base` `XSeqAct_ActivateRemoteEvent_21` after 'ActivateElizabeth'), PawnArch `Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia` (XHuman), Faction Elizabeth, around `XMarker_ElizabethInitialSpawnLocation` (radius 200-1000). She is moved by 'TeleportLiztoMarker' and by 'TeleportElizabethToPlayer' on each armory teleport.

**Starting and ending a wave**

- **Wave 1 starts from the intro, not from the door:**
  - ZEP: `ZEP_Loading_Screen_Closed` → `DLCA_ZEP_IntroCam_Nar` `XSeqAct_ActivateRemoteEvent_5` **`StartWave1`** (first-time and repeat paths) → `DLCA_ZEP_Game` 'LaunchFirstTimeWave' → `SeqAct_SetInt_0` (CurrentWave = 1) → 'ZEP_SetModifiers' → 'StartZEPWave1' → `PrefabSequence_0` 'Activate_Scenario' → 'scenario activated' → sub-sequence `Wave01`. So wave 1 spawns during the intro fly-by. ZEP's `StartWave01` is a different, later event that feeds the Blue Ribbon modal.
  - BW: `DLCA_BW_IntroCam_Nar...XSeqAct_ActivateRemoteEvent_5` 'StartWave01' after the intro camera.
  - EMP: `DLCA_EMP_Game...Main_Sequence.SeqEvent_LevelLoaded_8` → `SeqAct_Teleport_0` → `XSeqAct_ActivateRemoteEvent_1` 'StartWave01', as soon as the Game level is visible.
  - TWN: 'Start Waves' (`DLCA_TWN_IntroCam_Nar` `XSeqAct_ActivateRemoteEvent_0`) → `DLCA_TWN_Game` `SeqAct_SetInt_0` (CurrentWave = 1) → `XSeqAct_ActivateRemoteEvent_177` 'StartWave01'.
- **Waves 2-15 start at the armory door.** Door: `DLCA_<X>_Armory_Game.TheWorld.PersistentLevel.XReactiveInterpActor_0` (BW: `XReactiveInterpActor_8`). In the armory prefab: `Entrance.XSeqEvent_Used_2` 'Use Completed' → tear animation → `XSeqAct_ToggleReactiveActorUse_3` input 1 (door unusable) → fade, ability filter → **`XSeqAct_ActivateRemoteEvent_51` 'StartNextWave'** → `XSeqEvent_RemoteEvent_10` → `SeqAct_Switch_7` (Index = named var `CurrentWave`) → a `SeqAct_Gate` → `StartWave02` .. `StartWave15` → teleport to the wave-start marker and the wave UI.
- **Wave end:** each kill fires an `XSeqAct_AITacticPattern` 'AI Killed by anything' → `XSeqAct_CountObjects` over the wave scenario's AIs → `SeqCond_CompareInt` (0 left) → remote event **'WaveComplete'** → CurrentWave += 1 and the trip to the armory (ZEP 'SetWave' → `DLCA_ZEP_Game` `SeqAct_AddInt_0`; BW `DLCA_BW_Armory_Game...Prefabs.SeqAct_AddInt_1`; TWN `DLCA_TWN_Armory_Game...Prefabs.SeqAct_AddInt_0` on 'Send_To_Room'; EMP `SeqAct_SetInt` CurrentWave = N+1 after 'TeleportAfterWaveN'). Arena details:
  - ZEP: 'UpdateEnemyCount' → `XSeqAct_CountObjects_1` → `XSeqAct_DLCA_UpdateEnemiesLeft_0` → 'CountedAndRefreshed' → `SeqCond_CompareInt_2` == 0 → `XSeqAct_ActivateRemoteEvent_23` 'WaveComplete'. Wave 15 ends with `DLCA_ZEP_Armory_Item` `SeqAct_Switch_1` Link 15 → 'Achievement - ZEP Waves Complete' → win screen → 'Last Wave Complete'.
  - BW: CountObjects → CompareInt 'ValueA <= ValueB' (0) → a second gate → 0.1 s → 'WaveComplete'. The end gate opens only when the wave's last spawn op has finished. Wave 8 also needs Barge_3's turret destroyed (`SeqAct_Switch_3`), wave 15 needs 'Wave15Wiped' and 'PlayerLeftZep' (`SeqAct_Switch_4`) (inferred from Switch auto-increment).
  - EMP: <= 0 → 0.1 s 'WaveComplete', 2 s 'TeleportAfterWaveN'. Wave 9 also needs 'PlayerLeftZep'; wave 15 ends 2 s after 'SirenDead'.
  - TWN: `XSeqAct_AITacticPattern_16..30` → CountObjects → CompareInt == 0 → per-wave gate → `SeqAct_Gate_75` → `SeqAct_Switch_5` → 'Scenario WN DEACTIVATE' → `SeqAct_Gate_90` → `SeqAct_Delay_7` → `XSeqAct_ActivateRemoteEvent_82` 'WaveComplete'.
- **Counters the mod can read:** the named Kismet Int `CurrentWave` (BW `DLCA_BW_P...SeqVar_Int_21`, TWN `DLCA_TWN_P.TheWorld.PersistentLevel.Main_Sequence.SeqVar_Int_7`, reached through SeqVar_Named); the enemies-left value pushed into `XSeqAct_DLCA_UpdateEnemiesLeft` (ZEP `iAliveScenarioGoons`, BW and EMP `iNumOfWaveGoons`; in EMP it drops per kill through `Main_Sequence.XSeqEvent_PatternMatched_5` (`DLCA_Arc_XPatterns.DLCA_AIDied`) → `SeqAct_SubtractInt_1`); and the transient `XPlayerControllerSPChallenge.CurrentWaveNumber` / `MaxWaveNumber` / `NumberOfEnemiesLeft` / `bWaveIsActive` / `CurrentScore` (whether the UI ops write these is native, not readable statically).
- **"PREPARE FOR BATTLE" is most likely the Blue Ribbon modal** (inferred in all four arenas: the archetype's title key is `NextBlueRibbon` ('BLUE RIBBON CHALLENGE'); `NextWaveInfo` = "PREPARE FOR BATTLE" is a key of the same `[XDLCA_SPChallengeModalScreen]` loc section and is not referenced by the archetype). Archetype `DLCA_Arc_GFxMovies.DLCA_BlueRibbonModal` (class `XDLCA_SPChallengeModalScreen`, type `XDLCA_MST_BlueRibbonDisplay`). Ops: ZEP `DLCA_ZEP_Game...Main_Sequence.Sequence_6.XSeqAct_DisplayModalDialog_1`, BW `DLCA_BW_Game2.TheWorld.PersistentLevel.Main_Sequence.Sequence_0.XSeqAct_DisplayModalDialog_1`, EMP `DLCA_EMP_Game.TheWorld.PersistentLevel.Main_Sequence.Sequence_20.XSeqAct_DisplayModalDialog_1`, TWN `DLCA_TWN_Game` `BlueRibbonChallenge.Sequence_0.XSeqAct_DisplayModalDialog_1`. It opens on 'Interstitial_Reward_NEXT_BR' → 'GiveChallenge': for wave 1 from the armory prefab's `XSeqAct_ActivateRemoteEvent_21` after 'Start Waves', while wave 1 is already running; for waves 2-15 from `XSeqAct_ActivateRemoteEvent_112` on arrival in the armory, before the door is used. Its only linked output 'OK/Confirm' → `XSeqAct_AwardLoot_0`. **It never starts a wave.**
- **Death / restart dialog:** `<level>.TheWorld.PersistentLevel.Main_Sequence.Prefabs.DLCA_PurchaseRes_Seq.XSeqAct_DisplayModalDialog_0`, archetype `DLCA_Arc_GFxMovies.DLCA_SelectionModal`, with `<level>` = `DLCA_ZEP_Tear_Ext`, `DLCA_BW_Armory_Game`, `DLCA_EMP_GameB`, `DLCA_TWN_Geo_Rooftops`. 'RestartRoom' → 'load DLCA_Reset_Level_P' (full map change back into the same arena); 'ClearScoreAndContinue' continues in place (ZEP; it also sends 'ChallengeFailed'); 'ReturnToOffice' → `SeqAct_Gate_0` in all four (ZEP: then `Transition_hub` or `Challenge_UI_Unhide`).
- **Difficulty per wave:** remote event `<X>_SetModifiers` → a `SeqAct_Switch` on `CurrentWave` → `XSeqAct_ModifyWorldAILevel` + `XSeqAct_ChangeIntensity` (`Challenge_Wave01..15`). WorldAILevel from wave 1 to 15: ZEP 1 → 73, BW 47 → 119, TWN 64 → 135, EMP 109 → 141.

**ProcessEvent and callable functions**

- The Kismet ops that drive waves (remote events, `XSeqEvent_Used`, `XSeqAct_SpawnAI` activation, `XSeqAct_CountObjects`, the challenge UI ops) declare no script functions, so a ProcessEvent hook does not see wave starts or ends (inferred). Latent ops inherit the script event `SeqAct_Latent.Update(Float DeltaTime)` (inferred visible).
- Callable unnumbered natives (iNative 0): `SequenceOp.ForceActivateInput(Int)`, `SequenceOp.ActivateOutputLink(Int)`, `SequenceOp.ActivateNamedOutputLink(Name)`, `SequenceEvent.CheckActivate(...)`, `XSeqAct_DisplayModalDialog.ModalDialogCallback(Int ModalID, Byte CallbackAction, Int SelectionIndex)`, `XSeqAct_SpawnAI.OnAISpawned(XPawn)`, `XReactiveActor.OnToggleReactiveActorUse(...)`.
- To start wave N on a peer: `ForceActivateInput(0)` on the armory prefab's `XSeqAct_ActivateRemoteEvent_51` ('StartNextWave'), with `CurrentWave` already = N (inferred, untested). It skips `XSeqAct_ToggleReactiveActorUse_3`, so the door stays usable. TWN wave 1's `XSeqAct_SpawnAI_19` gives its AI perfect knowledge of `XSeqVar_SinglePlayerController` only (co-op relevance, inferred).

## Arena summaries

The six sections' own key answers, unchanged except for "(editor)" notes. The detail behind each item is in the topic parts that follow.

### Hub, map switching and paintings

- `DLCA_Master_P` has **no LevelStreaming objects at all**. It swaps one "sub-persistent" map at a time with `SeqAct_PrepareMapChange` (MainLevelName) -> `SeqAct_CommitMapChange`: `DLCA_HUB_P`, `DLCA_Zep_p`, `DLCA_Bw_p`, `DLCA_Twn_p`, `DLCA_Emp_p`, `DLCA_RESET_LEVEL_P`. Each is started by a remote event: `'Load DLCA Hub'`, `'load DLCA_ZEP_P'`, `'Load DLCA_BW_P'`, `'load DLCA_twn_p'`, `'Load DLCA_EMP_P'`, `'load DLCA_Reset_Level_P'`. The streaming lists live in each `DLCA_<X>_P.TheWorld` (XWorldInfo.StreamingLevelsWrapper).
- Hub = 24 loaded levels: `DLCA_Master_P`, `DLCA_HUB_P` + 22 `LevelStreamingAlwaysLoaded` (list in 2a-ii). Confirmed against the run-time ObjectDump. At run time the loaded sub-persistent shows up as `Transient.LevelStreamingPersistent_DLCA_HUB_P`.
- BW, EMP and TWN each have **two** invisible buttons in their Transition level, 16-36 units apart: an **UNLOCK** button (enabled by default) and a **GO TO** button (`bUseDisabled=True` by default). ZEP has only a GO TO button. All are `XReactiveStaticMeshActor`, archetype `Arc_XReactiveActors.Button` (hidden mesh `Horse_Carriage.Meshes.Horse_Carriage_Lamp`, no scale set, max use distance about 570).
- Unlock prices: **BW $250, TWN $500, EMP $1000** (TWN is 500 in the data, not 250/1000). No modal dialog: Use on the UNLOCK button -> `XSeqAct_GetCurrency` -> `SeqCond_CompareInt` (>= price) -> `XSeqAct_AdjustCurrency` (-price) -> `XSeqAct_ToggleReactiveActorUse` DisableUse on the UNLOCK button, EnableUse on the GO TO button -> remote event `TurnOn<X>Light`. Too poor: banner 'Insufficient Funds' (`HMC_DLCA_InsufficientFunds`).
- **Run-time lock test: read `bUseDisabled` of the GO TO button** (False = arena open). Cross-check: the UNLOCK button's `bUseDisabled` is True once bought. There is no Kismet variable, quest or stat for "arena unlocked"; the state is only these two actors' flags, kept by the checkpoint save (the four Transition levels are on the saved-levels whitelist) (inferred: persistence itself is native). Match the button by full path (`DLCA_Hub_Game` has its own `XReactiveStaticMeshActor_3`, a leaderboard button), and do not test `UseDisplayString`: it is a `Localized` property (English text in `DLC\DLCA\Localization\INT\DLCA_<X>_Transition.INT`, other languages differ).
- Arena id: the named Kismet Int `'Tier 1-4'` (`DLCA_Master_P.TheWorld.PersistentLevel.Main_Sequence.SeqVar_Int_0`) is set on every arena load by `DLCA_<X>_P...Main_Sequence.SeqEvent_LevelLoaded_3 -> SeqAct_SetInt_0`: **1 ZEP, 2 BW, 3 TWN, 4 EMP**; the hub never resets it (0 before the first arena). `DLCA_Reset_Level_P` switches on it to reload the same arena.
- ZEP starter gate: `EnableZepButton` is sent by `DLCA_Hub_Game` `SeqAct_AndGate_1`, fed by **two** `SeqEvent_Destroyed`: `XLootContainerKAsset_0` (pistol, at 52038.0, -17925.9, 5380.0) **and** `XLootContainerKActor_2` (shield tonic, at 52009.5, -17898.0, 5377.2). Both must be taken (inferred from AndGate semantics). `XLootContainerKActor_0` (the vigor) is not part of the gate.
- Main menu entry: `DLCA__XEngine.ini` `[XCore.XGameEngine] +DLCBundleData=(DLCName="DLCA", UniqueDLCID=1, FirstMapName="DLCA_Master_P", NumBookmarks=0, CheckpointDisplayInfoPath="DLCA_CheckpointInfo.DLCACheckpointDisplayInfo", AutoLoadLastCheckpointIfExists=true)`. Checkpoint lookup names: `DLCA` (new game), `DLCA_Save`, `DLCA_01` TWN, `DLCA_02` BW, `DLCA_03` EMP, `DLCA_04` ZEP, `ReturnToMain`. No `XSeqAct_LoadGameFromMainMenu` exists in any DLCA package.
- Each arena's `DLCA_<X>_P` also streams its own `DLCA_<X>_Transition` (always loaded), so the painting buttons and the "back to hub" Kismet exist inside the arena too.

### ZEP: The O.P.S. Zeal

1. **Loading.** The hub sends remote event `'load DLCA_ZEP_P'`. In `DLCA_Master_P` it reaches `SeqAct_PrepareMapChange_4` (MainLevelName `DLCA_Zep_p`) and then `SeqAct_CommitMapChange_2`, so the arena's persistent sub-level is named **`DLCA_Zep_p`** in Kismet (the run-time display casing is unverified; FNames compare case-insensitively, so match `DLCA_ZEP_P` case-insensitively).
   - `DLCA_ZEP_P` streams **43 LevelStreamingAlwaysLoaded** levels, among them `DLCA_ZEP_Game`, `DLCA_ZEP_Armory_Game` and **all 15 wave packages `DCLA_ZEP_Wave1..15`** (group `DLCA_ZEP_Waves`).
   - Only **4 LevelStreamingKismet** levels exist: `DLCA_ZEP_Skyline`, `DLCA_Armory_Weapons`, `DLCA_ZEP_IntroCam_Geo_Nar` and `DLCA_ZEP_IntroBarge`. Nothing is streamed per wave.
2. **Spawning.** Every wave spawns from `DLCA_ZEP_Game.TheWorld.PersistentLevel.Main_Sequence.WaveNN.XSeqAct_SpawnAI_*`.
   - Each op takes SpawnDirectory `DLCA_Arc_ZEP_SpawnDirectories.DLCA_ZEP_WaveNN`, SpawnerCollection `ZepCollectionN` and Scenario `ZEPScenario`, which is `XAIScenarioActor_0`.
   - The op uses the `XAIRandomAppearanceGroupSpawner` actors of `DCLA_ZEP_WaveN`.
   - Wave 10 differs: it has no directory and uses `XAIScriptedSpawner` (Siren + 4) plus 3 `XAIDeadSpawner` corpses that the Siren raises.
   - Every enemy archetype is class **XHuman**.
3. **Enemy counts per wave, from the spawn directories:**

   | Wave | Count | Wave | Count | Wave | Count |
   |---|---|---|---|---|---|
   | 1 | 5 | 6 | 6 | 11 | 4 |
   | 2 | 6 | 7 | 6 | 12 | 4 |
   | 3 | 5 | 8 | 4 | 13 | 3 (inferred; 8 spawners exist) |
   | 4 | 6 | 9 | 6 | 14 | 5 |
   | 5 | 1 | 10 | 5 + 3 resurrected | 15 | 3 |

   Enemies simply appear at spawner points: no skyline, ship or tear arrival, and no SpawnEffectsList.
4. **Wave life cycle**, by remote events:

   `StartWaveNN` → `WaveNN:'AutoIn0'` → `SpawnAI` → `UpdateEnemyCount` → `CountObjects_1` / `UpdateEnemiesLeft_0` → `CountedAndRefreshed` → `CompareInt_2 == 0` → **`WaveComplete`** → `SetWave` (`CurrentWave += 1`) → `InterstitialRoom` (teleport to the armory) → armory door Use → **`StartNextWave`** → `Switch_7(CurrentWave)` → `StartWaveNN`.
5. **The armory door** is `DLCA_ZEP_Armory_Game.TheWorld.PersistentLevel.XReactiveInterpActor_0`.
   - Its `...Prefabs.DLCA_InterstitialRoom_PFB_Seq.Entrance.XSeqEvent_Used_2` "Use Completed" leads to the tear animation, then `IR.XSeqAct_ToggleReactiveActorUse_3:1`, then **`IR.XSeqAct_ActivateRemoteEvent_51` (`StartNextWave`)**, then a teleport to the wave start marker and `XSeqAct_UpdateChallengeUI_WaveDisplay_1:1` (WaveStarted).
   - The prefab input `Debug_Skip_Wait` takes the same path. The debug console event `skip_room` only sets a bool; the next 'WaveOver' then skips the armory wait and takes the same path.
6. **"PREPARE FOR BATTLE"** is the Blue Ribbon modal `DLCA_ZEP_Game...Main_Sequence.Sequence_6.XSeqAct_DisplayModalDialog_1`.
   - Archetype `DLCA_Arc_GFxMovies.DLCA_BlueRibbonModal` (class XDLCA_SPChallengeModalScreen, type `XDLCA_MST_BlueRibbonDisplay`). Its loc section holds NextWaveInfo = "PREPARE FOR BATTLE" (inferred match: the other arena sections note that the archetype's title key is NextBlueRibbon and that NextWaveInfo is not referenced by the archetype).
   - It opens on remote event `GiveChallenge`. For wave 1 that comes from `XSeqAct_MemoryGate_0` → `XSeqAct_ActivateRemoteEvent_0`, at wave start. For waves 2+ it comes from `Interstitial_Reward_NEXT_BR` (`IR.XSeqAct_ActivateRemoteEvent_112`, right after the teleport into the armory), i.e. on arrival in the armory, before the door (static chain; not checked at run time).
   - It does **not** start the wave. Its only linked output, `OK/Confirm`, leads to `XSeqAct_AwardLoot_0` (accepting the challenge).
7. **Floating sections.**
   - Deck = `DLCA_Zep_p.TheWorld.PersistentLevel.XFloatingSection_0`, Guid (A=749491792, B=1093259646, C=1774381194, D=3263865180). It is moved by `DLCA_ZEP_P` `Main_Sequence.SeqAct_Interp_0`: a looping Z track 0 → -151.0 → -0.06 over 7.98 s, started by remote event `StartShipWobbleDucky`.
   - The other two sections are `DLCA_ZEP_Armory_Game` `XFloatingSection_1` and `DLCA_ZEP_IntroCam_Nar` `XFloatingSection_0`.
   - 54 of the 69 wave spawners are local to the deck section. The other 15 have no Guid (section 0).
8. **Elizabeth** is spawned, not placed.
   - Op: `Elizabeth_AdultLiz.TheWorld.PersistentLevel.Main_Sequence.XSeqAct_SpawnRadialAI_1`, run on remote event `SpawnLiz`.
   - PawnArch `Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia` (XHuman), Faction Elizabeth.
   - `DLCA_ZEP_P` then teleports her to `XMarker_2` and enables WeaponToss/VigorAmmoToss/HealthToss/CoinToss.
9. **Tears.** `DCLA_ZEP_Tear_Ship` (20 groups; its 'Ship Tears' list has 21 entries) and `DLCA_ZEP_Tear_Ext` (13 groups + 1 ally Patriot spawner) are re-chosen each wave.
   - The chain: `StartNextWave` → unsubstantiate all → `UnsubstantiateExtTears` → `Switch(CurrentWave)` → `WaveNN_Tear` → unhide that wave's set.
   - The ally Patriot is `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear`, available in waves 5, 9 and 15.
10. **Death.** Remote event `PlayerDied` is sent by `DLCA_ZEP_Tear_Ext...Prefabs.DLCA_PurchaseRes_Seq.XSeqEvent_PlayerTeleportedToResurrectionStation_3` (Originator `XResurrectionStation_5`) → `...DLCA_PurchaseRes_Seq.XSeqAct_ActivateRemoteEvent_17`. (The `PlayerDied` senders `DLCA_Armory_Res` `XSeqAct_ActivateRemoteEvent_5` and `DLCA_PurchaseRes_Seq.XSeqAct_ActivateRemoteEvent_5` have no incoming link.) It reaches `DLCA_ZEP_Tear_Ext...Prefabs.DLCA_PurchaseRes_Seq.XSeqEvent_RemoteEvent_20`. That shows `XSeqAct_DisplayModalDialog_3` (WaveSummary), then `XSeqAct_DisplayModalDialog_0` (SelectionModal).
    - `RestartRoom` → `'load DLCA_Reset_Level_P'`, a full map change.
    - `ClearScoreAndContinue` → in-place continue. Both outputs reach `SeqCond_CompareBool_3` (`SeqVar_Bool_5`, initially True) → `XSeqAct_ActivateRemoteEvent_113` `ChallengeFailed`.
11. **Wave 15 end.** `WaveComplete` in wave 15 does not send `SetWave`. `DLCA_ZEP_Armory_Item` `SeqAct_Switch_1` Link 15 sends `'Achievement - ZEP Waves Complete'` → `DLCA_ZEP_Game` `XSeqEvent_RemoteEvent_1` → `SeqAct_CameraFade_50` → `SeqAct_Interp_1` (win screen) 'screen' → `XSeqAct_ActivateRemoteEvent_95` `'Last Wave Complete'`.

### BW: Duke and Dimwit Theater

Static recon of DLC\DLCA\CookedPCConsole_FR (Steam build 26635214, CL 29795). Only the pkg.py tools and the export index were used; nothing was run. Every name below comes from tool output. Positions are XPrivateLocalLocation, local to the floating section named next to them (section 0 = world, inferred).

1. **In-game name: "Duke and Dimwit Theater".**
   - Painting: `DLCA_BW_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_0` at (49660.0, -17020.9, 5532), yaw 16384, archetype Arc_XReactiveActors.Button, bUseDisabled True, UseDisplayString 'GO TO DUKE AND DIMWIT THEATER'.
   - Unlock button: `XReactiveStaticMeshActor_3` at (49644.0, -17020.9, 5532), 'UNLOCK DUKE AND DIMWIT THEATER - $250'. GetCurrency ≥ 250 → XSeqAct_AdjustCurrency -250 → toggles use on _3, then _0 → remote event 'TurnOnBWLight'.
   - Its Use (`XSeqEvent_Used_2` 'Use Completed') → ARE_4 'hubMusic_stop' + `XSeqAct_PlayerAbilityFilter_2` → `SeqAct_CameraFade_2` → `SeqAct_SetPhysics_2` (PHYS_Flying) → `XSeqAct_ShowLoadingScreen_2` (DLCA_02) 'FullyOpened' → `SeqAct_Teleport_1` (to DLCA_BW_Transition XMarker_1) → ARE_1 'Load DLCA_BW_P' → `SeqAct_WaitForLevelsVisible_0` [DLCA_BW_IntroCam_Nar] → ARE_23 'Intro_Cam_Loaded_Start_Cin'. (No 'HideDoors' event here, unlike ZEP.)
   - "Blue Ribbon" is the name of the per-wave challenges (DLCA_BW_Game2), not of the arena.
2. **BW has NO wave packages.** No DCLA_BW_Wave* or DLCA_BW_Wave* exists; only ZEP has DCLA_ZEP_Wave1..15.
   - 116 `XAIGroupSpawner` in total. 113 are in DLCA_BW_Game, which is always loaded. The other 3 (`XAIGroupSpawner_110/114/115`, wave 15C) are in DLCA_BW_Zep. That level is Kismet-streamed (LevelStreamingKismet_8) and loads only at `SeqAct_Switch_2` Link 14, before wave 15. [verifier fix: the earlier text said "all 116 always loaded"]
   - No other spawner kinds exist in any DLCA_BW package: there is no XAIRandomAppearanceGroupSpawner, XSeqAct_SpawnRadialAI or XSeqAct_SpawnScriptedAI (exports_index).
   - Enemies are spawned by 23 `XSeqAct_SpawnAI` ops in `DLCA_BW_Game.TheWorld.PersistentLevel.Main_Sequence`. Each names a SpawnDirectory `DLCA_Arc_BW_SpawnDirectories.DLCA_BW_WaveNN[B|C]` and a SpawnerCollection.
   - Only barge, zeppelin and geometry levels stream per wave, through `DLCA_BW_Game...Main_Sequence.SeqAct_Switch_2` driven by remote event 'Wave Loading Event'.
3. **Level names the mod sees in BW:**
   - 30 always-loaded levels, including DLCA_BW_Game, DLCA_BW_Game2, DLCA_BW_Game3, DLCA_BW_Armory_Game, DLCA_BW_Armory_Item, DLCA_BW_IntroCam_Nar, DLCA_BW_Transition, DLCA_BW_SL and DLCA_BW_Liz_Tears.
   - 16 Kismet-streamed levels: DLCA_BW_Geo, Geo2, Geo3, Vista, IntroCam_Geo_Nar, Barge_1..5, Barge_A..C, Balloon_A, Zep, plus DLCA_Armory_Weapons.
   - The level that tells the mod it is in BW is **DLCA_BW_Game**.
4. **Enemies per wave.** The game's counter `iNumOfWaveGoons` is set on each StartWaveNN:

   | Wave | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
   |---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
   | iNumOfWaveGoons | 7 | 9 | 6 | 11 | 6 | 1 | 11 | 6 | 8 | 8 | 8 | 8 | 7 | 5 | 12 |

   Each total equals the sum of that wave's spawn directories: 1 spawner = 1 pawn.
   - All 12 enemy archetypes are class **XHuman**.
   - Faction 'Vox Populi' on 112 spawners; 'Founders' only on the 4 wave-14 pistol spawners.
5. **Wave life cycle.**
   - Start: remote event **StartWave01..StartWave15**.
     - Wave 1 is sent by `DLCA_BW_IntroCam_Nar...XSeqAct_ActivateRemoteEvent_5` after the intro camera.
     - Waves 2-15 are sent by `DLCA_BW_Armory_Game...Prefabs.DLCA_InterstitialRoom_PFB_Seq.SeqAct_Switch_7` (Index = named var CurrentWave). It fires on remote event 'StartNextWave', which follows Use of the armory door `DLCA_BW_Armory_Game.TheWorld.PersistentLevel.XReactiveInterpActor_8`.
   - End: each kill fires `XSeqAct_AITacticPattern` 'AI Killed by anything' into the wave's end `SeqAct_Gate`. Then `XSeqAct_CountObjects` (ScenarioAIs of `XAIScenarioActor_1`) → `SeqCond_CompareInt` output 'ValueA <= ValueB' (ValueB = 0) → a second Gate → `SeqAct_Delay` 0.1 s → remote event **'WaveComplete'**.
   - The end gate opens (input 1, stock Open) only when the wave's **last** spawn op has finished. Most gates are opened by that `XSeqAct_SpawnAI` 'Finished'. Others are opened by an event sent after the spawn: 'Wave2BSpawned', 'Wave5BSpawned', 'Wave12Ready' or 'Wave15CSpawned'. Only waves 1 (RE_4 StartWave01), 13 (RE_115 StartWave13) and 11 ('Wave11Ready', sent right after StartWave11) open the gate at wave start. Per-wave table in 2c. [verifier fix: the earlier text said "opened by StartWaveNN" for every wave]
   - Two waves need more than "all dead":
     - Wave 8 completes through `SeqAct_Switch_3` (LinkCount 2; only Link 2 is wired). Both the all-dead check and 'Brg3Destroyed' feed it. 'Brg3Destroyed' is sent when DLCA_BW_Barge_3's `XTurret_1` is destroyed (`SeqEvent_Destroyed_1`). So both must happen (inferred from stock Switch auto-increment).
     - Wave 15 completes through `SeqAct_Switch_4`, fed by 'Wave15Wiped' and 'PlayerLeftZep'. It works the same way.
6. **"PREPARE FOR BATTLE"** is localized key `NextWaveInfo` of class XDLCA_SPChallengeModalScreen (DLC\DLCA\Localization\INT\UserInterface.INT).
   - The only such modal on the wave-start path is `DLCA_BW_Game2.TheWorld.PersistentLevel.Main_Sequence.Sequence_0.XSeqAct_DisplayModalDialog_1`, archetype `DLCA_Arc_GFxMovies.DLCA_BlueRibbonModal` (inferred match).
   - It opens on 'GiveChallenge', which comes from 'Interstitial_Reward_NEXT_BR'. That event is sent after the wave-display "WaveStarted" UI step, so StartWaveNN and SpawnAI have already fired. (editor: this is the wave-1 path, `IAP.XSeqAct_ActivateRemoteEvent_21` after 'Start Waves'; for waves 2-15 'Interstitial_Reward_NEXT_BR' is `ARE_112` on arrival in the armory, before the door, see BW 2e "Wave end → armory" step 4.6.)
   - Its 'OK/Confirm' only awards the Blue Ribbon quest. It does **not** start the wave.
7. **Floating sections.** DLCA_BW_P_FWIT lists 14 indexed sections.
   - Barges arrive by `SeqAct_Interp` matinees that move `XFloatingSection` actors in DLCA_BW_Game.
   - "Bob" loops: length 7.806 s, z from -152.7 to +105.0 at the keys (IMF_RelativeToInitial). Barge_5's bob (`SeqAct_Interp_8`) plays at PlayRate 0.7.
   - Enemies spawn on the barges (local coordinates + SpawnFloatingSectionGuid). Wave 2B pawns are also attached explicitly: `SeqAct_JoinFloatingSection_0` (FloatingSectionActor weak:XFloatingSection_6) runs on `XSeqAct_SpawnAI_3` 'Finished'.
   - Wave 1 skyline shotgunners ride the `DLCA_BW_SL` skyline.
   - Wave 15: 15A spawns on Barge_4/Barge_5 (sections 10/11). 15B and 15C spawn on the zeppelin (DLCA_BW_Zep, section 12).
8. **Death / restart dialog:** `DLCA_BW_Armory_Game.TheWorld.PersistentLevel.Main_Sequence.Prefabs.DLCA_PurchaseRes_Seq.XSeqAct_DisplayModalDialog_0` (archetype DLCA_Arc_GFxMovies.DLCA_SelectionModal). This matches PLAN.md.
9. **Elizabeth is spawned, not placed.**
   - Op: `Elizabeth_AdultLiz.TheWorld.PersistentLevel.Main_Sequence.XSeqAct_SpawnRadialAI_1`, on remote event 'SpawnLiz'.
   - PawnArch `Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia` (class XHuman), Faction Elizabeth.
   - She is then moved by remote event 'TeleportElizabethToPlayer'.

### EMP: Emporia Arcade

Static recon. Files: Steam build 26635214 / CL 29795, `DLC\DLCA\CookedPCConsole_FR`. Paths are as GObjects names them. "Sec N" is the floating-section index from `DLCA_EMP_P_FWIT` (§2d). Every location is `XPrivateLocalLocation`, local to that section. Rotations: 65536 = 360°.

1. **Name and marker levels.** The in-game name is **"Emporia Arcade"**. The painting is `DLCA_EMP_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_2`: UseDisplayString 'GO TO EMPORIA ARCADE', bUseDisabled True. The unlock button is `..._1`: 'UNLOCK EMPORIA ARCADE - $1000'. For the mod, the arena's marker level is **`DLCA_EMP_Game`**, which is visible during the whole arena (from the XLevelStreamingVolume_0 Visible list; no op unloads it). `DLCA_EMP_GameB` is visible during the whole arena too.
2. **No wave packages.** EMP has no DCLA/DLCA_EMP_WaveNN packages. All 15 waves live in **`DLCA_EMP_Game`**. All 28 SpawnAI ops sit directly in Main_Sequence. Its sub-sequences are only the generic Sequence_1..16, Sequence_20, Sequence_21 and Audio_For_Floating_Worlds[_0/_1]; none is named WaveNN:
   - 28 `XSeqAct_SpawnAI` ops (_0.._27). 27 of them use `SpawnDirectory=DLCA_Arc_EMP_SpawnDirectories.DLCA_EMP_WaveNN[B/C]` plus `SpawnerCollection=Emp_WaveNN[B/C/D]`. Exceptions in the directory names (exact): `DLC_EMP_Wave09B` (sic, "DLC_"), `DLCA_EMP_Wave09_Start`, `DLCA_EMP_Wave09_C`, `DLCA_EMP_Wave09_D`; `SpawnAI_8` uses directory `DLCA_EMP_Wave06B` with collection `Emp_Wave06C`; `SpawnAI_12` (DLC_EMP_Wave09B) and `SpawnAI_14` (Wave09_Start) both use collection `Emp_Wave09`. The 28th op, `SpawnAI_20`, has no directory and spawns `XAIDeadSpawner_0.._5` directly.
   - Those ops select from **119 placed `XAIGroupSpawner`** actors (Faction Founders, bForceSpawn True).
   - The `DLCA_EMP_Brg*` levels are flying **barges** (floating sections) that are streamed in and out per wave.
3. **Enemies per wave** (directory counts). These equal the game's own Kismet counter `iNumOfWaveGoons` for every wave except wave 9: **9, 8, 11, 8, 2, 7, 8, 7, (dynamic), 15, 2, 9, 15, 1, 1**.
   - Wave 9 has no fixed value. `SetInt_29` copies `XSeqAct_CountObjects_3` (scenario AIs) into iNumOfWaveGoons several times during the wave.
   - Wave 9's directories add up to 11: RPG 2 (start), MG 4 (zeppelin), Patriot 1 + MG 1 (9C, touch-triggered), MG 2 + Siren 1 (9D, touch-triggered). There are also 6 dead ZepCorpse MG bodies that the Siren can revive (§2c table).
   - Every pawn archetype is class `XHuman`.
4. **Wave start, waves 2-15.**
   1. The armory door is `DLCA_EMP_Armory_Game...DLCA_InterstitialRoom_PFB_Seq.Entrance.XSeqEvent_Used_2`, on `XReactiveInterpActor_0`.
   2. It leads through a tear animation, then a fade, then `...PFB_Seq.XSeqAct_ActivateRemoteEvent_51` **'StartNextWave'**.
   3. That fires `SeqAct_Switch_7` (Index = named var `CurrentWave`), whose Gate fires the remote event **'StartWave02'..'StartWave15'**.
   - Wave 1 has no door: `DLCA_EMP_Game.TheWorld.PersistentLevel.Main_Sequence.SeqEvent_LevelLoaded_8` (Game level visible) leads to `SeqAct_Teleport_0`, then `XSeqAct_ActivateRemoteEvent_1` **'StartWave01'**.
5. **Wave end, per wave.**
   1. A `SeqAct_Gate` is opened by StartWaveNN.
   2. Each `XSeqAct_AITacticPattern` 'AI Killed by anything' runs an `XSeqAct_CountObjects` over `XSeqVar_ScenarioAIs(XAIScenarioActor_0)`.
   3. When `SeqCond_CompareInt` is ≤ 0: after 0.1 s, **'WaveComplete'**; after 2 s, **'TeleportAfterWaveN'**, followed by `SeqAct_SetInt CurrentWave=N+1` and the trip to the armory. Exceptions: wave 9 also needs 'PlayerLeftZep' (§2c row 9); wave 15 has no TeleportAfterWave15 and ends 2 s after 'SirenDead' with 'Last Wave Complete' (§2c life cycle step 5).
   - The "enemies left" HUD is driven **per kill** by `Main_Sequence.XSeqEvent_PatternMatched_5` (pattern `DLCA_Arc_XPatterns.DLCA_AIDied`) 'Matched' → `SeqAct_Gate_68` in 0 → `SeqAct_SubtractInt_1` (iNumOfWaveGoons −1) → `SeqCond_CompareInt_25` (≥ 0) → `XSeqAct_DLCA_UpdateEnemiesLeft_1` in 0 ('Set Enemies Left'); `SeqCond_CompareInt_14` (== 1) → 'StartFinalAICallout'. 'WaveComplete' does **not** subtract: it only re-opens Gate_68 (in 1); 'SpawnWave9' closes it (in 2). Each wave's SetInt of iNumOfWaveGoons fires 'ResetTheKillCounter' → `XSeqEvent_RemoteEvent_50` → CompareInt_25 → UpdateEnemiesLeft_1.
6. **Blue Ribbon modal, once per wave.** Timing (from the links): wave 1, after 'Start Waves', while wave 1 is already running; waves 2-15, in the armory at the end of the after-wave chain (10 s countdown → teleport → `PFB.XSeqAct_ActivateRemoteEvent_112`), i.e. **before** the door is used, with CurrentWave already = N+1. The modal is `DLCA_EMP_Game.TheWorld.PersistentLevel.Main_Sequence.Sequence_20.XSeqAct_DisplayModalDialog_1`, archetype `DLCA_Arc_GFxMovies.DLCA_BlueRibbonModal`.
   - It is opened by 'Interstitial_Reward_NEXT_BR' (fired by the armory after 'Start Waves' for wave 1, and in the after-wave chain) and then 'GiveChallenge'.
   - Its only linked output is 'OK/Confirm', which goes to `XSeqAct_AwardLoot_0`. **It does not start a wave** (no link leads to a StartWaveNN): for wave 1 the wave is already running; for waves 2-15 the wave starts only at the door (inferred from the links).
   - The archetype's title key is `ScreenTitleLocKey = NextBlueRibbon` ('BLUE RIBBON CHALLENGE'). 'PREPARE FOR BATTLE' is the key `NextWaveInfo` of the same localization section, not referenced in the archetype's props; that this box is the "Prepare for battle" box is (inferred) and needs a run-time check.
7. **Barges and zeppelin.** Barges and the zeppelin arrive by `SeqAct_Interp` on an `XFloatingSection`: the outer "mover" where one exists (Brg2, Brg5, Brg11-15, Zep), otherwise the indexed section itself (Brg1 = Game._0, Brg3/4 = _7/_8, Brg6/7 = _16/_17, corpse barges = _19/_20/_21). Most then loop a 7.81 s 'bob' interp (Brg6/7: 9.0 s, InterpData_16).
   - The waves using them are 1 (Brg1), 3 (Brg2, Brg15), 7 (Brg3/4/5), 9 (Zep, Brg6/7), 13-14 (Brg11-14) and 15 (Brg8/9/10Corpse).
   - The ground sections GeoB (sec 20) and GameB/GeoA (sec 4) also move in some waves.
8. **Elizabeth** is spawned by `Elizabeth_AdultLiz.TheWorld.PersistentLevel.Main_Sequence.XSeqAct_SpawnRadialAI_1` (on remote event 'SpawnLiz'). Its PawnArch is **`Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia`** (XHuman, Faction Elizabeth).
9. **Callable functions** (all unnumbered natives, so callable through ProcessEvent):
   - `SequenceOp.ForceActivateInput(Int)`, `SequenceOp.ActivateOutputLink(Int)` and `SequenceOp.ActivateNamedOutputLink(Name)`
   - `XSeqAct_DisplayModalDialog.ModalDialogCallback(Int ModalID, Byte CallbackAction, Int SelectionIndex)`
   - `XSeqAct_SpawnAI.OnAISpawned(XPawn)`
   - The wave UI ops (`XSeqAct_UpdateChallengeUI_WaveDisplay`, `XSeqAct_DLCA_UpdateEnemiesLeft`, `XSeqAct_CountObjects`) have **no** script functions. Their activation is native and is not seen by a ProcessEvent hook (inferred).

### TWN: Raven's Dome

1. **In-game name: "Raven's Dome".** Painting: `DLCA_TWN_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_0` at (49662.0, -17991.9, 5548.0) yaw 49152, archetype `Arc_XReactiveActors.Button`, UseDisplayString `GO TO RAVEN'S DOME`, bUseDisabled True. Unlock button: `XReactiveStaticMeshActor_2` at (49626.0, -17991.9, 5544.0), `UNLOCK RAVEN'S DOME - $500`. Arena identifier for the mod: the loaded level `DLCA_TWN_Game`.
2. **TWN has no wave packages.** Only ZEP has `DCLA_ZEP_Wave1..15`. All 15 waves live in `DLCA_TWN_Game.TheWorld.PersistentLevel.Main_Sequence`, at top level (there are no Wave01..15 sub-sequences). Each wave has:
   - one `XAIScenarioActor_Wave_N`;
   - 1-2 `XSeqAct_SpawnAI` ops that each spawn a fixed list of `XAIScriptedSpawner_*` (one pawn per spawner).
3. **Enemy counts per wave 1..15:** 6, 7, 7, 8, 4, 7, 6, 7, 6, 8, 6, 8, 4, 8, 3 (total 95).
   - All 13 archetypes are class `XHuman`, including Handyman and Patriot.
   - Wave 1: 3 PistolBeta + 2 MachineGunner + 1 Melee.
   - Each SpawnAI op spawns its whole spawner list at once (inferred). Waves 3, 4 and 11 use two SpawnAI ops: wave 3's second op fires later on `'Wave3_SpawnBargeE'`, wave 11's on SpawnAI_10 'Finished'; wave 4's two ops (SpawnAI_33, SpawnAI_27) fire together from `XSeqAct_ActivateScenario_4`.
4. **Enemies spawn on floating barges** (`DLCA_TWN_Barge_A..J` levels, moved by Matinee in `DLCA_TWN_FloatControl`) or on the 3 floating islands (FS1 Hotel, FS2 Rooftop, FS3 Atrium). Spawn positions are local to `DLCA_TWN_FloatControl` `XFloatingSection_N`.
   - Unlike ZEP, the sections move by `SeqAct_Interp` (Matinee), not by a built-in sine.
   - The barge "bob" loop is 7.8056 s, z -153..+105.
5. **Wave start:**
   - Wave 1: `'Start Waves'` (sent by `DLCA_TWN_IntroCam_Nar` `XSeqAct_ActivateRemoteEvent_0`) → `DLCA_TWN_Game` `SeqAct_SetInt_0` (CurrentWave = 1) → `'StartWave01'`.
   - Waves 2-15: the armory door's Used chain → `'StartNextWave'` → `...DLCA_InterstitialRoom_PFB_Seq.SeqAct_Switch_7[CurrentWave]` → `'StartWave02'..'StartWave15'`.
   - Every wave starts on the remote event `StartWaveNN` (no space; listeners are in `DLCA_TWN_Game`).
6. **Wave end:** per-wave `XSeqAct_AITacticPattern_16..30` 'AI Killed by anything' → `XSeqAct_CountObjects` over `XSeqVar_ScenarioAIs` → `SeqCond_CompareInt` == 0 → per-wave gate → `SeqAct_Gate_75` → counter `SeqAct_Switch_5` → `'Scenario WN DEACTIVATE'` → `SeqAct_Gate_90` → `SeqAct_Delay_7` → `XSeqAct_ActivateRemoteEvent_82` `'WaveComplete'`.
7. **Streaming:** `DLCA_Master_P` loads the arena with `SeqAct_PrepareMapChange_0` (MainLevelName=`DLCA_Twn_p`) + `SeqAct_CommitMapChange_3`.
   - `DLCA_TWN_P` then has 17 `LevelStreamingAlwaysLoaded` + 38 `LevelStreamingKismet` objects.
   - 17 Kismet levels load once on LevelLoaded (Game, Geo*, Kyn, Sky, FloatControl, ...).
   - The **barge levels** `DLCA_TWN_Barge_B..H` and the hook/skyline levels stream in and out between waves (`'Wave Loading Event'` → `DLCA_TWN_Game` `SeqAct_Switch_2`). `Barge_A`, `Barge_I` and `Barge_J` appear only in the unload-all ops `DLCA_TWN_Game` `XSeqAct_MultiLevelStreaming_20` and `_44` (input 1 = Unload), so they are never loaded (inferred unused; `Barge_A_Nar` is a different level, loaded for the intro).
8. **Armory and death:**
   - Armory = `DLCA_TWN_Armory_Game` (prefab `DLCA_InterstitialRoom_PFB_Seq`). Door: `XReactiveInterpActor_0`. Wave-start markers: `XMarker_WaveStart_2..15`.
   - Death dialog: `DLCA_TWN_Geo_Rooftops.TheWorld.PersistentLevel.Main_Sequence.Prefabs.DLCA_PurchaseRes_Seq.XSeqAct_DisplayModalDialog_0`, archetype `DLCA_Arc_GFxMovies.DLCA_SelectionModal`.
9. **ProcessEvent:** Kismet ops here have no script `Activated` event, so a ProcessEvent watcher cannot see them.
   - Callable unnumbered natives: `SequenceOp.ForceActivateInput(Int)`, `SequenceOp.ActivateOutputLink(Int)` / `ActivateNamedOutputLink(Name)`, `SequenceEvent.CheckActivate(...)`, `XSeqAct_SpawnAI.OnAISpawned(XPawn)`.
   - Latent ops (SeqAct_Latent subclasses such as SeqAct_Delay and XSeqAct_MultiLevelStreaming) inherit the script event `SeqAct_Latent.Update(Float DeltaTime)` (7 bytes); a ProcessEvent hook may see it while such an op runs (inferred).
   - To start wave N for both players, fire `StartWaveNN` on the host (inferred).
10. **AI awareness:** only wave 1's `XSeqAct_SpawnAI_19` links `'Pawn(s) to have Perfect Knowledge of Until Engaged'` = `XSeqVar_SinglePlayerController`; the other 17 live SpawnAI ops leave that link empty (the dead SpawnDirectory ops also link it). So wave 1's AI knows only player 1 at spawn (co-op relevance, inferred).

### Enemies (all arenas)

- **Every enemy pawn in CitC is class `XHuman`** (chain `XHuman > XHumanoid > XPawn > Pawn > Actor`), driven by a controller of class **`XAIController`** (run-time instance `XAIController_N`). This includes Handyman, Patriot, Siren, Fireman and Crow: there is no separate pawn class for any of them. No `XDLC2Pawn`/`XDLCCPawn` export exists in any DLCA package.
- There are exactly **15 enemy pawn archetypes**, all `DLCA_Arc_<X>.DLCA_<X>_Pawn` (table 1). Each is a thin child of a base-game `Arc_XAI*` archetype that overrides `BaseHealthMax`, `HealthGrowth = 1` (base `Arc_XAIBase.XAI_HumanBase_Pawn` has 1.3), `OutgoingDamageGrowth = 1`, `DefaultControllerArchetype` and loot (HandCannon also overrides its weapon; Sniper also sets `OutgoingDamageBonusAttrib.BaseValue = -0.25`). Tell kinds apart by **ObjectArchetype path** (or `CharacterType`), never by class.
- There are **16 spawn groups** `DLCA_Arc_XAISpawnGroups.*` (class `XAISpawnGroup`), each with exactly **one** member archetype in `GroupAIs` (no weights, no limits). `DLCA_F_HomingRPG_Group` = same archetype as `DLCA_F_RPG_Group`; `DLCA_F_ShotgunArmored_Group` = same as `DLCA_F_Shotgun_Group`.
- Wave composition is data: **78 `XAISpawnDirectory` archetypes** (`DLCA_Arc_{ZEP,BW,EMP,TWN}_SpawnDirectories.*`), each a list of spawn groups in one tier `SinglePlayerTier`; a Kismet `XSeqAct_SpawnAI` names one directory plus a `SpawnerCollection` name, or links `XAIScriptedSpawner`/`XAIDeadSpawner` actors directly (ZEP wave 10, EMP corpses, most of TWN). ZEP wave 1 = 3x Pistol + 2x Melee, which matches the run-time observation. TWN directories `Wave_07..15` name groups that their single spawner's filter (MachineGunner) does not hold: what spawns there is not readable statically.
- **Faction is not constant**: spawners set `'Founders - Assasins'` (all ZEP), `'Vox Populi'` (BW, except wave 14 pistols = `Founders`), `Founders` (EMP, TWN scripted), unset (TWN group spawners; archetype default `Founders`). The enemy scan must not filter on one faction name.
- **Not enemies but same classes**: the player (`DLCA_Arc_General.DLCA_XPlayerPawn`, XHuman), Elizabeth (`Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia`, XHuman, controller class `XAIElizabethController`), the friendly tear Patriot (`DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear`, spawner faction `Mesmerized`), friendly tear turrets and decoys (`Arc_TearPrefabs.*`), and 14 `Arc_XWeaponSlave.Turrets.WeaponSlaveTurret_*` XTurret archetypes (weapon helpers, not actors to count). The game's own filter agrees: each arena's `XSeqVar_AIs` named `FinalAI` excludes exactly `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear` (section 6).
- **Enemy turrets are class `XTurret`** (not pawns, no controller; health is `MaxHealth`/`CurrentHealth` of `XReactiveActor`, faction is `TurretStateInfo.Faction`). Placed hostile ones: BW gun balloon + BW gunship bombardment turret, EMP zeppelin bombardment turret (`MaxHealth = 180000`), TWN 4 gun balloons (table 4; editor: they sit in `DLCA_TWN_Balloon_A..D`, which no TWN streaming, visibility or wait op names, see TWN 2a, so they are probably never present).
- **The hub can hold one hostile pawn**: `DLCA_HUB_Gallery_Game` spawns `DLCA_Arc_Melee.DLCA_Melee_Pawn` with label `Toasty` (table 5). `DLCA_Melee_Pawn` is therefore the only enemy archetype loaded in the hub ObjectDump.
- Health on the archetype is `BaseHealthMax` (run-time `XHealthMax` was 294 for 292 and 540 for 536, so about +0.7 %; the source of that factor is not readable statically). All 15 enemy archetypes set `HealthGrowth = 1`.
- Appearance overrides (`Arc_XAIAppearanceOverrides.*`, class `XAIAppearanceOverride`) are cosmetic only: body mesh, head attachment set, voice collection, subtitle speaker, optional weapon mesh. They do not change archetype, class, health or weapon.

## Packages and levels (2a)

### All DLCA packages (2a-i, DLC\DLCA\CookedPCConsole_FR)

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

### Hub streaming and map switching (2a-ii)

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
- Master_P also holds six **unlinked** senders (no input link points at them): `XSeqAct_ActivateRemoteEvent_0` 'Load DLCA Hub', `_12` 'load DLCA_ZEP_P', `_7` 'Load DLCA_BW_P', `_4` 'load DLCA_twn_p', `_10` 'Load DLCA_EMP_P', `_14` 'load DLCA_Reset_Level_P'. Each Transition level likewise holds an unlinked `Transition_hub` sender (ZEP `_4`, BW/EMP/TWN `_3`; BW also an unlinked `_2` CloseBWLoadScreen). (They're leftovers. A mod could fire them on the game thread, but that's not tested.)
- Only the hub commit continues: `XSeqAct_SpawnPlayer_1` (PawnArchetype `DLCA_Arc_General.DLCA_XPlayerPawn`) -> `XSeqAct_AwardLoot_14` (Arc_XLoot.Loot_LoadoutSlot_Gear_SP_Brain/Arms/Heart/Lungs) -> `SeqAct_WaitForLevelsVisible_0` [DLCA_Achievements] -> remote event `AwardInitialAchievementQuests`.
- `SetQuickPlayVar` -> `SeqAct_SetBool_0` sets named var `bLoadoutDebugSet` = True.
- `XSeqEvent_LoadingScreenClosed_0` [DLCA] -> `XSeqAct_ShowLoadingScreen_0` input 1 (Close), lookup `DLCA`.
- Named Kismet variables that live in Master_P's Main_Sequence (reachable from any level through SeqVar_Named): Bool `ZEP_BRC01..15`, `BW_BRC01`, `BW_BRC02`, `Room2_BRC03` (sic), `BW_BRC04..15`, `TWN_BRC01..15`, `EMP_BRC01..15`, `ZEP_AllWavesComplete`, `BW_AllWavesComplete`, `TWN_AllWavesComplete`, `EMP_AllWavesComplete`, `PlayerFailedMap`, `bLoadoutDebugSet`; Int `'Tier 1-4'` (SeqVar_Int_0); Object `current_wave_teleport_marker` (SeqVar_Object_0). Path form: `DLCA_Master_P.TheWorld.PersistentLevel.Main_Sequence.SeqVar_Bool_67` = ZEP_AllWavesComplete (65 BW, 66 EMP, 68 TWN, 60 PlayerFailedMap, 64 bLoadoutDebugSet).

**DLCA_Reset_Level_P** (arena restart hop; GameInfo `DLCAGameInfo_Hub`): streams DLCA_Reset_Level_Kyn, Elizabeth_Awareness, Elizabeth_Base (all AlwaysLoaded). Kismet: LevelLoaded -> teleport player to XMarker_1 (0, 0, 136.4) -> (Elizabeth to XMarker_0 if active) -> ForceGarbageCollection -> `SeqAct_Switch_0` on named Int `'Tier 1-4'`: 1 -> `'load DLCA_ZEP_P'`, 2 -> `'Load DLCA_BW_P'`, 3 -> `'load DLCA_twn_p'`, 4 -> `'Load DLCA_EMP_P'`. Who sets `'Tier 1-4'`: each arena map's own Main_Sequence, `DLCA_<X>_P.TheWorld.PersistentLevel.Main_Sequence.SeqEvent_LevelLoaded_3 -> SeqAct_SetInt_0` (Target named `'Tier 1-4'`, Value `SeqVar_Int_1` = 1 in DLCA_ZEP_P, 2 in DLCA_BW_P, 3 in DLCA_TWN_P, 4 in DLCA_EMP_P); no hub level touches it. Who sends `'load DLCA_Reset_Level_P'` and `Transition_hub` (the arena exits): the death/restart prefab `Main_Sequence.Prefabs.DLCA_PurchaseRes_Seq` in DLCA_ZEP_Tear_Ext / DLCA_BW_Armory_Game / DLCA_EMP_GameB / DLCA_TWN_Geo_Rooftops: `XSeqAct_ActivateRemoteEvent_14` 'load DLCA_Reset_Level_P' (after `XSeqAct_ShowLoadingScreen_0..3` 'FullyOpened', picked by `SeqAct_Switch_9` on `'Tier 1-4'`), and `XSeqAct_ActivateRemoteEvent_1`, `_3`, `_28` `Transition_hub` (reached from `XSeqAct_DisplayModalDialog_0/1/2/3` 'Closed-No Button Pressed' chains). `DLCA_Sound_Global` also listens to 'load DLCA_Reset_Level_P' (no output).

**DLCA_HUB_P** (XWorldInfo_0: GameInfoArchetype `DLCA_Arc_General.DLCAGameInfo_Hub` (ECMT_Hub), GameConfigArchetype `Arc_XGameConfig.SPGameConfig`; PlayerStart_0 at 52405.6, -18128.6, 5374.5 yaw 24576). 22 streaming levels, **all class `LevelStreamingAlwaysLoaded`**, no Kismet-streamed levels. `bShouldBeLoaded` / `bShouldBeVisible` are `Const|Transient` in the script DB (never cooked); `bLocked` (Edit) is not set on any of them. AlwaysLoaded levels are loaded and visible with their persistent map. Object paths are `DLCA_HUB_P.TheWorld.LevelStreamingAlwaysLoaded_<n>`:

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
- `SeqEvent_LevelLoaded_2` (once) -> `XSeqAct_AddRemoveSwapWeapons_1` input 2 ('Unlock Weapon') over 13 PreCoalescedItemAssets weapons (PistolFounder, SniperRifleFounder, MachineGunFounder, RPGFounder, CarbineFounder, ShotgunFounder, GatlingGun, FlakCannonFounder, CarbineVP, MachineGunVP, HandCannonFounder, FlakCannonVP, ShotgunVP; RefillWeaponAmmo True) -> `XSeqAct_AwardLoot_55`.
- `SeqEvent_LevelLoaded_6` (every load) -> `XSeqAct_ModifyQuest_0` input 3 (= 'Mark Quest as Failed' in `XCore.Default__XSeqAct_ModifyQuest`) over 60 quests `DLCA_Arc_GenQuests.Quest_DLCA_{BW,EMP,TC,ZEP}_Ribbon01..15` (TC = TWN).
- Loading screen close: `XSeqEvent_LoadingScreenClosed_0/1/2` (any / [DLCA] / [DLCA_Save]) -> `XSeqAct_ShowLoadingScreen_0/2/3` Close -> 'FullyClosed' -> `SeqAct_CameraFade_1` -> `XSeqAct_PlayerAbilityFilter_3` -> PHYS_Walking -> **`XSeqAct_Checkpoint_0` (lookup `DLCA_Save`)**: the hub autosaves each time its loading screen closes.

**Arena persistent maps** (detail belongs to the arena sections; totals and the class split only):

| Map | GameInfoArchetype | AlwaysLoaded | Kismet-streamed (LevelStreamingKismet) |
|---|---|---|---|
| DLCA_ZEP_P | DLCA_Arc_General.DLCAGameInfo_Room01 | 43 (incl. DLCA_ZEP_Game, all DCLA_ZEP_Wave1..15, DLCA_ZEP_Transition, DLCA_ZEP_Tear_Ext, DCLA_ZEP_Tear_Ship, DLCA_ZEP_IntroCam_Nar, DLCA_Zep_Barge01, DLCA_Critical, DLCA_CriticalVolumes, DLCA_CashAwards, DLCA_Achievements, DLCA_Sound_Global, DLCA_Armory_Geo/Res, DLCA_ZEP_Armory_Game/Item/Kyn) | 4: DLCA_ZEP_Skyline, DLCA_Armory_Weapons, DLCA_ZEP_IntroCam_Geo_Nar, DLCA_ZEP_IntroBarge |
| DLCA_BW_P | ...DLCAGameInfo_Room02 | 30 (incl. DLCA_BW_Game, Game2, Game3, DLCA_BW_Transition, DLCA_BW_IntroCam_Nar, DLCA_BW_Float, DLCA_BW_Balloon_B, DLCA_BW_TurretBall_1, DLCA_BW_IntroBarge, DLCA_VO_Patriot) | 16: DLCA_BW_Barge_1..5, Barge_A..C, DLCA_BW_Balloon_A, DLCA_BW_Geo, Geo2, Geo3, DLCA_BW_Zep, DLCA_BW_Vista, DLCA_BW_IntroCam_Geo_Nar, DLCA_Armory_Weapons |
| DLCA_EMP_P | ...DLCAGameInfo_Room04 | 18 (incl. DLCA_EMP_Transition, Armory_*, Critical, sounds; **not** DLCA_EMP_Game) | 29: DLCA_EMP_Game, DLCA_EMP_GameB, DLCA_EMP_GeoA, GeoB, DLCA_EMP_Kyn, DLCA_EMP_SL, DLCA_EMP_Sky, DLCA_EMP_Zep, DLCA_EMP_Brg1..7, Brg8Corpse, Brg9Corpse, Brg10Corpse, Brg11..15, DLCA_EMP_Turret1..3, DLCA_EMP_IntroCam_Nar, DLCA_EMP_IntroCam_Geo_Nar, DLCA_Armory_Weapons |
| DLCA_TWN_P | ...DLCAGameInfo_Room03 | 17 (incl. DLCA_TWN_Transition, Armory_*, Critical, DLCA_TWN_Sound_Global; **not** DLCA_TWN_Game) | 38: DLCA_TWN_Game, DLCA_TWN_FloatControl, DLCA_TWN_Kyn, DLCA_TWN_Geo, Geo_Atrium, Geo_Hotel, Geo_Rooftops, Geo_Skyline, geo_bg1, geo_bg2, DLCA_TWN_Sky, DLCA_TWN_Barge_A..J, Barge_A_Nar, Barge_B_Nar, Barge_Sound, DLCA_TWN_Balloon_A..D, DLCA_TWN_BHook_A..C, DLCA_TWN_Bloon_Tear_1..4, DLCA_TWN_IntroCam_Nar, DLCA_TWN_IntroCam_Geo_Nar, DLCA_Armory_Weapons |

Room numbering: Room01 = ZEP, Room02 = BW, Room03 = TWN, Room04 = EMP (GameInfo archetypes); leaderboard ini mapping is different (ELT_Room1 = DLCA_Twn_p ... ELT_Room4 = DLCA_Zep_p; online, skipped). Checkpoint lookup names: DLCA_01 TWN, DLCA_02 BW, DLCA_03 EMP, DLCA_04 ZEP. Because `DLCA_EMP_Game` and `DLCA_TWN_Game` are Kismet-streamed, "level `DLCA_<X>_Game` is loaded" becomes true later than the map change for EMP and TWN; `Transient.LevelStreamingPersistent_<MainLevelName>` is the earlier signal (name for arenas inferred from the hub's; MainLevelName is spelled `DLCA_Zep_p`/`DLCA_Bw_p`/`DLCA_Twn_p`/`DLCA_Emp_p`, so compare FNames case-insensitively). `'Tier 1-4'` (1 ZEP, 2 BW, 3 TWN, 4 EMP) is a third signal, set when the arena `_P` finishes loading.
- (inferred) The run-time game info is `DLCA_Master_P...XGameInfoSPChallenge_1`, spawned for Master_P whose archetype `DLCAGameInfo_Base` has `ChallengeMapType = ECMT_Master` (`DLCAGameInfo_Hub` = ECMT_Hub, `DLCAGameInfo_Room` and Room01..04 = ECMT_Challenge). So `ChallengeMapType` probably does not tell the hub from an arena. Check at run time.
- (unverified statically) PLAN.md records that, at run time, leaving an arena is a full reload through `XEntry_P`. The Kismet above only shows `'Load DLCA Hub'` -> PrepareMapChange/CommitMapChange, so the reload comes from native map-change code that a static read cannot see.

How found: `pkg.py exports DLCA_Master_P.xxx` (grep TheWorld), `pkg.py kismet DLCA_Master_P.xxx Main_Sequence`, `pkg.py props DLCA_Master_P.xxx 'Main_Sequence\.SeqVar_'`, `pkg.py dump DLCA_<X>_P.xxx 'LevelStreaming|^XWorldInfo$'` for HUB, Reset_Level, ZEP, BW, EMP, TWN, `pkg.py kismet DLCA_HUB_P.xxx TheWorld`, `pkg.py kismet DLCA_Reset_Level_P.xxx TheWorld`, `pkg.py props DLCA_HUB_P.xxx '...XSeqAct_ModifySavedLevels_0'`, grep of ObjectDump.txt for ` Level ` and `LevelStreaming`; verifier additions: `pkg.py kismet DLCA_<X>_P.xxx TheWorld` (grep `'Tier 1-4'`), `pkg.py kismet DLCA_ZEP_Tear_Ext.xxx` / `DLCA_BW_Armory_Game` / `DLCA_EMP_GameB` / `DLCA_TWN_Geo_Rooftops` (grep `Transition_hub`, `'load DLCA_Reset_Level_P'`), `pkg.py kismet DLCA_ZEP_Game.xxx` (Sequence_2), `pkg.py props DLCA_<X>_P.xxx '^DLCA_Arc_General\.DLCAGameInfo_'`, `pkg.py enum EChallengeMapType`.

### ZEP levels (2a)

#### 2a(i) Packages
Folder `DLC\DLCA\CookedPCConsole_FR`. Sizes are in bytes, from `ls -l`.

| Role | Package (bytes) |
|---|---|
| Persistent | `DLCA_ZEP_P.xxx` 66083993; `DLCA_ZEP_P_PLV_SF.xxx` 150029; `DLCA_ZEP_P_FWIT_SF.xxx` 2991; `DLCA_ZEP_P_PLV_pl.tfc` 13974404 |
| Game / Kismet | `DLCA_ZEP_Game.xxx` 89196 (+ `_LS_DLCA.tfc` 14574) |
| Geometry | `DLCA_ZEP_Geo.xxx` 555994 (+ tfc 1507536); `DLCA_ZEP_DockingStation.xxx` 303030 (+ tfc 1810722) |
| Navigation (Kynapse) | `DLCA_ZEP_Kyn.xxx` 252847; `DLCA_ZEP_Armory_Kyn.xxx` 15794 |
| Armory | `DLCA_ZEP_Armory_Game.xxx` 23596; `DLCA_ZEP_Armory_Item.xxx` 21227 |
| Intro camera / barge | `DLCA_ZEP_IntroCam_Nar.xxx` 18023; `DLCA_ZEP_IntroCam_Geo_Nar.xxx` 873996 (+ tfc 294668); `DLCA_ZEP_IntroBarge.xxx` 28463 (+ tfc 215306); `DLCA_Zep_Barge01.xxx` 47144 (+ tfc 159502) |
| Tears | `DLCA_ZEP_Tear_Ext.xxx` 69259; `DCLA_ZEP_Tear_Ship.xxx` 52516 |
| Skylines | `DLCA_ZEP_Skyline.xxx` 71356 |
| Sky | `DLCA_ZEP_Sky.xxx` 28153 (+ tfc 15750); `DLCA_ZEP_SkyBx.xxx` 9873 |
| Sound | `DLCA_Zep_Sound.xxx` 12261; `DLCA_ZEP_SoundProp.xxx` 15278 |
| Hub painting (loaded with ZEP too) | `DLCA_ZEP_Transition.xxx` 7883 |
| Misc | `DLCA_ZEP_KToken.xxx` 3213 |
| Waves | `DCLA_ZEP_Wave1` 5521, `Wave2` 5573, `Wave3` 5526, `Wave4` 5619, `Wave5` 5217, `Wave6` 5879, `Wave7` 5578, `Wave8` 5604, `Wave9` 5484, `Wave10` 3222, `Wave11` 5821, `Wave12` 5707, `Wave13` 5760, `Wave14` 5428, `Wave15` 5608 |
| Shared (also in other arenas) | `Elizabeth_AdultLiz` 5264, `Elizabeth_Base` 21725, `Elizabeth_Awareness` 24923, `AIVO` 5761, `DLCA_Sound_Global` 24740, `DLCA_Achievements` 16120 (not examined), `DLCA_Armory_Res` 15007, `DLCA_Armory_Geo` 344675, `DLCA_Armory_Weapons` 6054, `DLCA_Critical` 19354, `DLCA_CriticalVolumes` 15196, `DLCA_CashAwards` 67707 |

- `DLCA_BW_Zep*` and `DLCA_EMP_Zep*` belong to BW and EMP, not to this arena.
- Related map packages: `DLCA_Master_P.xxx` 12736151 and `DLCA_Reset_Level_P.xxx` 13170015.

How found: `ls -l`, and `pkg.py exports` per package.

#### 2a(ii) Streaming: what loads and when
**Entering the arena.** `DLCA_Master_P` has **no** LevelStreaming objects (checked in the export index). Its Main_Sequence does the switch:
- `XSeqEvent_RemoteEvent_6` `'load DLCA_ZEP_P'` → `SeqAct_PrepareMapChange_4` (MainLevelName=`DLCA_Zep_p`) → 'Finished' → `SeqAct_CommitMapChange_2`. It also fires `XSeqAct_ActivateRemoteEvent_13` `SetQuickPlayVar`.
- The sibling ops `PrepareMapChange_0/1/2/3/35` (TWN, hub, BW, EMP, reset) are in the Master_P table under "Hub streaming and map switching (2a-ii)" above.

- The package file is `DLCA_ZEP_P.xxx`, but Kismet names the level `DLCA_Zep_p`. FNames are case-insensitive, so the mod should compare level and package names case-insensitively (inferred).
- Other ops wait for the arena by the same name: `SeqAct_WaitForLevelsVisible_0` LevelNames=[`DLCA_Zep_p`] in `DLCA_ZEP_Tear_Ext` (PurchaseRes prefab), and the JoinFloatingSection target `weak:DLCA_Zep_p.TheWorld.PersistentLevel.XFloatingSection_0`.

**Streaming objects in `DLCA_ZEP_P.TheWorld`.** LevelStreamingAlwaysLoaded exports are 5413-5455, LevelStreamingKismet 5456-5459, XLevelStreamingGroup 76944-76947. Each AlwaysLoaded level loads with `DLCA_Zep_p` and stays loaded until the map changes.

| `LevelStreamingAlwaysLoaded_N` | PackageName | N | PackageName | N | PackageName |
|---|---|---|---|---|---|
| 0 | Elizabeth_AdultLiz (bLocked) | 15 | DLCA_ZEP_Tear_Ext | 30 | DCLA_ZEP_Wave7 |
| 1 | Elizabeth_Base (bLocked) | 16 | AIVO | 31 | DCLA_ZEP_Wave8 |
| 2 | DLCA_ZEP_Transition | 17 | DLCA_ZEP_SoundProp | 32 | DCLA_ZEP_Wave9 |
| 3 | DLCA_ZEP_DockingStation | 18 | DCLA_ZEP_Wave1 | 33 | DLCA_Achievements |
| 4 | DLCA_ZEP_SkyBx | 19 | DCLA_ZEP_Wave10 | 34 | DLCA_Armory_Res |
| 5 | DLCA_CashAwards | 20 | DCLA_ZEP_Wave11 | 35 | DLCA_ZEP_IntroCam_Nar |
| 6 | DLCA_ZEP_Sky | 21 | DCLA_ZEP_Wave12 | 36 | DLCA_Zep_Barge01 |
| 7 | DLCA_ZEP_Geo | 22 | DCLA_ZEP_Wave13 | 37 | DLCA_Armory_Geo |
| 8 | DLCA_ZEP_Kyn | 23 | DCLA_ZEP_Wave14 | 38 | Elizabeth_Awareness |
| 9 | DLCA_ZEP_Game | 24 | DCLA_ZEP_Wave15 | 39 | DLCA_ZEP_Armory_Game |
| 10 | DLCA_ZEP_KToken | 25 | DCLA_ZEP_Wave2 | 40 | DLCA_Critical |
| 11 | DLCA_ZEP_Armory_Item | 26 | DCLA_ZEP_Wave3 | 41 | DLCA_CriticalVolumes |
| 12 | DLCA_Zep_Sound | 27 | DCLA_ZEP_Wave4 | 42 | DLCA_ZEP_Armory_Kyn |
| 13 | DLCA_Sound_Global | 28 | DCLA_ZEP_Wave5 | | |
| 14 | DCLA_ZEP_Tear_Ship | 29 | DCLA_ZEP_Wave6 | | |

| `LevelStreamingKismet_N` | PackageName | Loaded by |
|---|---|---|
| 0 | DLCA_ZEP_Skyline | `DLCA_ZEP_P` `SeqEvent_LevelLoaded_1` → `XSeqAct_MultiLevelStreaming_1`:0 at arena load. It stays loaded; only its visibility toggles (below). |
| 1 | DLCA_Armory_Weapons | Loaded on armory arrival by `DLCA_ZEP_Armory_Game ...Prefabs.DLCA_InterstitialRoom_PFB_Seq.XSeqAct_MultiLevelStreaming_1`:0. Unloaded on leaving through `...XSeqAct_MultiLevelStreaming_0`:1. Also on `XSeqAct_ModifySavedLevels_0` AddToBlackList. |
| 2 | DLCA_ZEP_IntroCam_Geo_Nar | `DLCA_ZEP_P` `SeqEvent_LevelLoaded_2` → `XSeqAct_MultiLevelStreaming_0`:0. Unloaded when remote event `UnloadFlyByCamGeo` (`XSeqEvent_RemoteEvent_0`) and MLS 'Finished' meet at `SeqAct_AndGate_1` → MLS_0:1 (input 1 = unload, inferred). |
| 3 | DLCA_ZEP_IntroBarge | Same op as index 2 (loaded and unloaded together). |

`XLevelStreamingGroup` objects:
- `_0` "DLCA_ZEP_Waves" = AlwaysLoaded 18, 25-32, 19-24 (all 15 waves)
- `_1` "Liz" = 0, 1, 38
- `_2` "Audio" = 17, 12, 16, 13
- `_3` "Maintenance" = 10, 5, 2, 33

`XWorldInfo_6` has GameInfoArchetype `DLCA_Arc_General.DLCAGameInfo_Room01` and GameConfigArchetype `DLCA_Arc_General.DLCA_GameConfig`.

**Visibility switches (no load/unload).**
- Skylines: remote event `UpdateSkylinesEnabled` (`DLCA_ZEP_P` `XSeqEvent_RemoteEvent_62`) → `SeqCond_CompareInt_1` (CurrentWave vs 12) → `SeqCond_CompareInt_0` (vs 8) → `SeqAct_LevelVisibility_4` (`DLCA_ZEP_Skyline`). Input 1 (Hide, inferred) fires for CurrentWave == 8 or 12; any other wave fires input 0 (Make Visible). **The skylines are hidden in waves 8 and 12.**
  - The sender is `DLCA_ZEP_Armory_Game ...Prefabs.XSeqAct_ActivateRemoteEvent_37`, which runs after `_64` `ZEP_SetModifiers` on the prefab's 'In Room' output.
- Armory geometry: `IR.SeqAct_LevelVisibility_3` (`DLCA_Armory_Geo`, input 0) on arrival; `IR.SeqAct_LevelVisibility_4`:1 on leaving; `IR.SeqAct_LevelVisibility_0`:1 at level load.

**Level gates.**
- `DLCA_ZEP_P` `SeqAct_WaitForLevelsVisible_0` [DLCA_ZEP_IntroCam_Nar, DLCA_ZEP_IntroCam_Geo_Nar, DLCA_ZEP_Geo, DLCA_ZEP_Kyn, DLCA_ZEP_Game, DLCA_ZEP_IntroBarge, DLCA_ZEP_DockingStation] → `ZEP_Intro_Cam_Loaded_Start_Cin`.
- `SeqAct_WaitForLevelsVisible_1` [Elizabeth_AdultLiz, Elizabeth_Base, DLCA_ZEP_Kyn] → `ActivateElizabeth`.

**Levels the mod sees while a player is in ZEP.**
- The persistent `DLCA_Master_P`, plus `DLCA_Zep_p`.
- The 43 AlwaysLoaded levels, among them `DLCA_ZEP_Game` (the arena identifier), `DLCA_ZEP_Armory_Game`, `DLCA_ZEP_Tear_Ext` and `DCLA_ZEP_Wave1..15`.
- `DLCA_ZEP_Skyline` from load on; it is hidden but still loaded in waves 8 and 12.
- `DLCA_ZEP_IntroCam_Geo_Nar` and `DLCA_ZEP_IntroBarge` only until `UnloadFlyByCamGeo`, which is sent right after wave 1 starts.
- `DLCA_Armory_Weapons` only while the player is in the armory.
- `DLCA_ZEP_Game` has no per-wave streaming. Its `UnloadUneededPAckages` → `XSeqAct_PatternContainerLoader_0`:1 unloads pattern containers, not levels.

How found:
- `pkg.py dump DLCA_ZEP_P.xxx 'LevelStreaming|XLevelStreamingGroup'` (saved as `ZEP_P_ls_dump.txt`)
- `pkg.py kismet` on `DLCA_Master_P`, `DLCA_ZEP_P`, `DLCA_ZEP_Armory_Game` and `DLCA_ZEP_Tear_Ext`
- a grep of the export index for LevelStreaming in `DLCA_Master_P`

#### 2a(iii) Wave packages
- `DCLA_ZEP_Wave1` .. `DCLA_ZEP_Wave15` (spelled "DCLA") are all **LevelStreamingAlwaysLoaded** (indices 18-32 above, group `DLCA_ZEP_Waves`). They load with the arena. No Kismet op loads them.
- Each holds only `XAIRandomAppearanceGroupSpawner` actors (plus WorldInfo, Model and Sequence). `DCLA_ZEP_Wave10` holds none. `DCLA_ZEP_Wave6` Main_Sequence holds one unused `SeqVar_ObjectList_10`.
- Spawner counts:

  | Wave | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
  |---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
  | Spawners | 5 | 6 | 5 | 6 | 1 | 6 | 6 | 4 | 6 | 0 | 4 | 4 | 8 | 5 | 3 |

- Each wave's spawners all carry `SpawnerCollections=[ZepCollectionN]`, Faction `'Founders - Assasins'` and `bForceSpawn=True` (all 69).

How found: `pkg.py actors DCLA_ZEP_WaveN.xxx` (saved as `wavesum.txt`).

### BW levels (2a)

#### 2a-i. Packages (DLC\DLCA\CookedPCConsole_FR, sizes in bytes from `ls -l`)

| Role | Package (.xxx bytes; .tfc bytes if any) |
|---|---|
| Persistent map + sub-packages | DLCA_BW_P 59869555; DLCA_BW_P_FWIT_SF 3433 (floating-section index table, below); DLCA_BW_P_PLV_SF 34397 (ObjectReferencer + XWorldPrecomputedLighting); DLCA_BW_P_PLV_pl.tfc 6821635 |
| Game / Kismet | DLCA_BW_Game 220203 (+ DLCA_BW_Game_LS_DLCA.tfc 5242): spawners, waves, matinees, streaming switch. DLCA_BW_Game2 46454: Blue Ribbon challenges. DLCA_BW_Game3 11061: 2 tears, 8 XLootContainerKAsset, 5 XAIContextMarkerSmartTerrain (on floating section 4 with Geo2) |
| Armory (interstitial room) | DLCA_BW_Armory_Game 53891 (door, interstitial and death prefabs); DLCA_BW_Armory_Item 21157 (WaveComplete → Send_To_Room); DLCA_BW_Armory_Kyn 15855 (Kynapse) |
| Intro camera / transition | DLCA_BW_IntroCam_Nar 32775 (Kismet); DLCA_BW_IntroCam_Geo_Nar 525652 (geometry); DLCA_BW_Transition 9945 (hub painting); DLCA_BW_IntroBarge 3287 (empty Main_Sequence) |
| Geometry / sky / vista | DLCA_BW_Geo 4484235 (tfc 1392308); DLCA_BW_Geo2 1627893 (tfc 543482); DLCA_BW_Geo3 3217 (empty); DLCA_BW_Vista 2750549 (tfc 1194514); DLCA_BW_Sky 8993 |
| Kynapse navigation | DLCA_BW_Kyn 428045 (XAIContextMarkerJumpLandingPoint 99, XAIContextMarkerTerrestrialJumpPoint 51, XAIContextMarkerDynamicTerrestrialJumpPoint 41, XAIContextMarkerActualTerrestrialJumpFromLocation 41) |
| Floating pieces (barges, balloons, zeppelin) | DLCA_BW_Barge_1 648599 (tfc 204178); Barge_2 578275 (70504); Barge_3 668967 (80684); Barge_4 694539 (83146); Barge_5 690236 (58428); Barge_A 473858 (68148); Barge_B 578798 (97322); Barge_C 582310 (67616); DLCA_BW_Balloon_A 7693; DLCA_BW_Balloon_B 3288 (empty); DLCA_BW_TurretBall_1 6815; DLCA_BW_Zep 3421212 (tfc 1193822); DLCA_BW_Float 5231 (one matinee driven by 'Tear_Balloon_C_Brought_IN' / '_OUT') |
| Skylines | DLCA_BW_SL 17451 |
| Tears | DLCA_BW_Liz_Tears 9583 (tfc 1244) |
| Sound | DLCA_BW_Sound 10962; DLCA_BW_Zep_Sound 13583 |
| Shared DLCA levels streamed by BW_P | DLCA_CashAwards, DLCA_Critical, DLCA_CriticalVolumes, DLCA_Achievements, DLCA_Armory_Res, DLCA_Armory_Geo, DLCA_Armory_Weapons, DLCA_Sound_Global, DLCA_VO_Patriot, AIVO, Elizabeth_AdultLiz, Elizabeth_Awareness, Elizabeth_Base (sizes not listed: not BW-specific) |
| Wave packages | **none** |

- DLCA_Master_P.xxx is 12736151 bytes.
- Localization has DLCA_BW_SL2.INT, DLCA_BW_SpawnRoom.INT and DLCA_BW_Item_Machine.INT, but there are no matching .xxx files (cut content, inferred).
- How found: `ls -l DLCA_BW_*`; `pkg.py exports`; class counts from exports_index.tsv.

#### 2a-ii. How BW loads and which levels it streams

**Entering BW.** The chain uses `DLCA_Master_P.TheWorld.PersistentLevel.Main_Sequence` (DLCA_Master_P itself has no LevelStreaming objects):
1. `XSeqEvent_RemoteEvent_15` 'Load DLCA_BW_P' (sent by `DLCA_BW_Transition...XSeqAct_ActivateRemoteEvent_1`).
2. → `SeqAct_PrepareMapChange_2` (MainLevelName=DLCA_Bw_p) → `SeqAct_CommitMapChange_4`.
3. In parallel, `XSeqAct_ActivateRemoteEvent_8` SetQuickPlayVar.
- PLAN.md says at run time the persistent name stays DLCA_Master_P. Statically, DLCA_BW_P's LevelStreaming list below is what gets loaded (inferred).

**DLCA_BW_P.TheWorld.LevelStreamingAlwaysLoaded_N** (PackageName; loaded with the arena, never streamed out):

| N | Level | N | Level | N | Level |
|---|---|---|---|---|---|
| 0 | DLCA_CashAwards | 11 | DLCA_BW_TurretBall_1 | 22 | DLCA_BW_Game2 |
| 1 | DLCA_BW_Kyn | 12 | DLCA_BW_Balloon_B | 23 | AIVO |
| 2 | DLCA_BW_Zep_Sound | 13 | DLCA_BW_Game3 | 24 | DLCA_BW_Liz_Tears |
| 3 | DLCA_BW_SL | 14 | DLCA_Armory_Res | 25 | DLCA_BW_Armory_Kyn |
| 4 | **DLCA_BW_Game** | 15 | DLCA_BW_IntroBarge | 26 | DLCA_BW_Sound |
| 5 | Elizabeth_AdultLiz | 16 | DLCA_Sound_Global | 27 | DLCA_BW_IntroCam_Nar |
| 6 | Elizabeth_Awareness | 17 | DLCA_Armory_Geo | 28 | **DLCA_BW_Armory_Game** |
| 7 | Elizabeth_Base | 18 | DLCA_BW_Armory_Item | 29 | DLCA_CriticalVolumes |
| 8 | DLCA_BW_Sky | 20 | DLCA_Critical | 34 | DLCA_Achievements |
| 9 | DLCA_BW_Transition | 21 | DLCA_VO_Patriot | | |
| 10 | DLCA_BW_Float | | | | |

**DLCA_BW_P.TheWorld.LevelStreamingKismet_N:**

| N | Level |
|---|---|
| 0 | DLCA_BW_Balloon_A |
| 1 | DLCA_BW_Barge_C |
| 2 | DLCA_BW_Barge_B |
| 3 | DLCA_BW_Geo3 |
| 4 | DLCA_BW_Barge_A |
| 5 | DLCA_BW_Barge_1 |
| 6 | DLCA_BW_Barge_2 |
| 7 | DLCA_BW_Barge_3 |
| 8 | DLCA_BW_Zep |
| 9 | DLCA_BW_Barge_4 |
| 10 | DLCA_BW_Barge_5 |
| 11 | DLCA_BW_Geo2 |
| 12 | DLCA_BW_Geo |
| 13 | DLCA_BW_IntroCam_Geo_Nar |
| 15 | DLCA_BW_Vista |
| 16 | DLCA_Armory_Weapons |

**XLevelStreamingGroup_0..4** (names as stored):

| Group | Members |
|---|---|
| Elizabeth | AL_5, AL_6, AL_7 |
| Balloons | AL_12, LSK_0 |
| 'Main Game' | AL_15, AL_0, AL_9, AL_34 |
| 'All Sound Levels' | AL_23, AL_21, AL_16, AL_26, AL_2 |
| Barges | LSK_4, LSK_2, LSK_1 |

`XLevelStreamingVolume_0` at (26601, -9272, -17656): SVLS_Visible = Balloon_A, Geo2; SVLS_Loaded = Barge_C, B, A, 1, 2, 3, 4, 5, Zep, Geo, Vista.

**Kismet streaming at load** (`DLCA_BW_P.TheWorld.PersistentLevel.Main_Sequence`):
- `SeqEvent_LevelLoaded_1` → `XSeqAct_MultiLevelStreaming_0` Load [DLCA_BW_Geo, DLCA_BW_Vista].
- `SeqEvent_LevelLoaded_0` → `XSeqAct_MultiLevelStreaming_2` Load [DLCA_BW_IntroCam_Geo_Nar].
  - It unloads (MLS_2 input 1) through `SeqAct_AndGate_1`. The AndGate is fed by MLS_2 'Finished' and by RE_7 'UnloadIntroCamGeo' (sent by IntroCam_Nar ARE_8 at the end of the intro camera).
  - MLS input 0 = Load and 1 = Unload is the stock UE3 order. Cooked input names are stripped and the script DB has no enum for them (inferred).
  - 'Finished' → ARE_70 'InBW_ResSetUp'.
- `SeqEvent_LevelLoaded_4` → `SeqAct_WaitForLevelsVisible_0` [DLCA_BW_Geo, DLCA_BW_Geo2, DLCA_BW_SL, DLCA_BW_Sky, DLCA_BW_Game] → ARE_13 'CloseBWLoadScreen'.
- Debug console events only: set1..set15 (SetInt CurrentWave), skip_to_wave_current, Loadout.

**Per-wave streaming:** `DLCA_BW_Game.TheWorld.PersistentLevel.Main_Sequence.SeqAct_Switch_2` (LinkCount 15, no Index var, IncrementAmount at default).
- Driven by RE_140 'Wave Loading Event'.
- That event is sent by `DLCA_BW_Armory_Game...Prefabs.XSeqAct_ActivateRemoteEvent_18` from the interstitial prefab's output 'In Room', i.e. once per armory visit after wave k.
- So Link k prepares wave k+1 (inferred from stock auto-increment). The levels match the spawners' sections (wave 10 on Barge_B/C, 11 on Barge_4/5, 12 on Barge_A/1, 15 on Zep), which supports this.
- MLS = XSeqAct_MultiLevelStreaming.

| Switch_2 link (after wave) | Op (MLS_) | Action | Levels |
|---|---|---|---|
| 1 | 3 | Load | Barge_C, Barge_B |
| 3 | 0 | Unload | Barge_C, Barge_B |
| 4 | 5 | Load | Barge_A |
| 6 | 9, then 11 | Load / Unload | Load Barge_1, Barge_2; Unload Geo2 |
| 7 | 10, then 8 | Load / Unload | Load Barge_3, Geo2; Unload Barge_A, Barge_1, Barge_2 |
| 8 | 2 | Unload | Barge_3, Geo2 |
| 9 | 12 | Load | Geo2, Barge_B, Barge_C |
| 10 | 17, then 6 | Load / Unload | Load Barge_1, 2, 4, 5, A; Unload Barge_B, C, Geo2 |
| 12 | 15 | Unload | Barge_1, 2, 4, 5, A |
| 13 | 13 | Load | Geo2 |
| 14 | 16, then 14 | Load / Unload | Load Barge_1, 2, 4, 5, A, Zep; Unload Barge_B, C, Geo2, Geo, Vista |

Also in DLCA_BW_Game:
- `MLS_1` unloads Balloon_A on 'wave1complete'.
- `MLS_4` unloads Barge_3 on `SeqAct_Interp_14` 'Completed' (the barge leaving).
- `SeqAct_WaitForLevelsVisible_0` [DLCA_BW_Geo] on StartWave01 → `PrefabSequence_2` (activates the scenario on XAIScenarioActor_1).

In the armory: the WaveOver chain (`DLCA_InterstitialRoom_PFB_Seq`) makes DLCA_Armory_Geo visible (`SeqAct_LevelVisibility_3`) and loads DLCA_Armory_Weapons (`MLS_1`). The door chain hides them again (`LevelVisibility_4`, `MLS_0` unload). `XSeqAct_ModifySavedLevels_0` AddToBlackList [DLCA_Armory_Weapons].

How found: `pkg.py dump DLCA_BW_P.xxx "LevelStreaming"`; `pkg.py kismet` on DLCA_BW_P, DLCA_Master_P, DLCA_BW_Game and DLCA_BW_Armory_Game (scratch: bwp_streaming.txt, master_kismet.txt, kis_*.txt).

#### 2a-iii. Wave packages
None (see Key answer 2). Every wave is spawned by an `XSeqAct_SpawnAI` op in DLCA_BW_Game. The spawners are in the always-loaded DLCA_BW_Game, except the 3 wave-15C spawners in the Kismet-streamed DLCA_BW_Zep. The only per-wave loading is the barge/zeppelin streaming in the table above.

How found: `grep -i "BW.*Wave" exports_index.tsv` (only spawn directories and Kismet names match); `ls DLCA_BW_*`.

### EMP levels (2a)

**(i) Packages.** All are in `DLC\DLCA\CookedPCConsole_FR`. Sizes are from `ls -l`, in bytes.

| Role | Package (.xxx) | Bytes |
|---|---|---|
| Persistent map | DLCA_EMP_P | 40746758 |
| Persistent sub-packages | DLCA_EMP_P_FWIT_SF (floating-section index table) | 3771 |
| | DLCA_EMP_P_PLV_SF | 373191 |
| Game / Kismet (all 15 waves) | DLCA_EMP_Game | 20402455 |
| Game part 2 (death dialog, res stations, waves 2→3 and 4→5) | DLCA_EMP_GameB | 1868426 |
| Geometry | DLCA_EMP_GeoA | 3426314 |
| | DLCA_EMP_GeoB | 8099652 |
| Sky | DLCA_EMP_Sky | 1876847 |
| Kynapse navigation | DLCA_EMP_Kyn | 983039 |
| Skyline | DLCA_EMP_SL | 74221 |
| Sound | DLCA_EMP_Sound | 11505 |
| | DLCA_EMP_SoundProp | 17957 |
| | DLCA_EMP_Zep_Sound | 13976 |
| | DLCA_EMP_LutLab_Sound (not streamed by EMP_P) | 7641 |
| Armory | DLCA_EMP_Armory_Game | 23236 |
| | DLCA_EMP_Armory_Item | 21018 |
| | DLCA_EMP_Armory_Kyn | 15787 |
| Intro camera | DLCA_EMP_IntroCam_Nar | 13205 |
| | DLCA_EMP_IntroCam_Geo_Nar | 526080 |
| Hub painting / transition | DLCA_EMP_Transition | 9899 |
| Barges (floating pieces) | DLCA_EMP_Brg1 | 481319 |
| | DLCA_EMP_Brg2 | 561145 |
| | DLCA_EMP_Brg3 | 589914 |
| | DLCA_EMP_Brg4 | 586973 |
| | DLCA_EMP_Brg5 | 779816 |
| | DLCA_EMP_Brg6 | 778129 |
| | DLCA_EMP_Brg7 | 1497885 |
| | DLCA_EMP_Brg11 | 5096766 |
| | DLCA_EMP_Brg12 | 1789308 |
| | DLCA_EMP_Brg13 | 1496961 |
| | DLCA_EMP_Brg14 | 781565 |
| | DLCA_EMP_Brg15 | 478256 |
| Corpse barges (wave 15, Siren) | DLCA_EMP_Brg8Corpse | 4037297 |
| | DLCA_EMP_Brg9Corpse | 4711583 |
| | DLCA_EMP_Brg10Corpse | 3994055 |
| Zeppelin (wave 9) | DLCA_EMP_Zep | 4647379 |
| Gun-balloon turret tears | DLCA_EMP_Turret1 | 1072887 |
| | DLCA_EMP_Turret2 | 1067892 |
| | DLCA_EMP_Turret3 | 1072053 |

There are also `.tfc` texture caches (for example DLCA_EMP_P_PLV_pl.tfc, 8177675 bytes). There is **no** EMP wave package of any name.

How found: `ls -l DLCA_EMP_*`; `grep -i 'DLCA_EMP_\|DCLA_EMP' exports_index.tsv`.

**(ii) Streaming.**

How EMP is loaded from the hub:
1. The painting's Used event fires 'Load DLCA_EMP_P' (DLCA_EMP_Transition).
2. `DLCA_Master_P.TheWorld.PersistentLevel.Main_Sequence.XSeqEvent_RemoteEvent_10` receives it.
3. `SeqAct_PrepareMapChange_3` runs (MainLevelName = `DLCA_Emp_p`), then `SeqAct_CommitMapChange_5`, plus 'SetQuickPlayVar'.

DLCA_Master_P has **no** LevelStreaming objects.

All streaming objects are in `DLCA_EMP_P.TheWorld`.

| Kind | Levels (all `DLCA_EMP_<x>` unless a full name is given) | When |
|---|---|---|
| LevelStreamingAlwaysLoaded _0.._16, _39 | DLCA_CashAwards, Transition, Elizabeth_AdultLiz, Elizabeth_Awareness, Elizabeth_Base, AIVO, DLCA_Sound_Global, Sound, SoundProp, Zep_Sound, DLCA_Achievements, DLCA_Armory_Res, DLCA_Critical, DLCA_CriticalVolumes, Armory_Game, Armory_Item, Armory_Kyn, DLCA_Armory_Geo | always, with DLCA_EMP_P |
| LevelStreamingKismet _0.._28 | Sky, GeoA, GeoB, Kyn, Game, Brg1, Brg13, Brg2, SL, Brg14, Turret1, Turret2, Brg3, Brg4, Brg5, Zep, GameB, DLCA_Armory_Weapons, Brg6, Brg7, IntroCam_Geo_Nar, Brg8Corpse, Brg9Corpse, Brg10Corpse, Brg11, Brg12, Turret3, Brg15, IntroCam_Nar | by the volume below or by Kismet |
| XLevelStreamingGroup_0 'AlwaysLoaded' | AL_5,4,3,2,6,7,8,9,10, LSK_0 (Sky), AL_0, AL_1 | grouping only |
| XLevelStreamingGroup_1 'Barges' | LSK 9,27,6,25,24,23,22,21,19,18,14,13,12,7,5 | grouping only |
| XLevelStreamingGroup_2 'Turrets' | LSK_26 (Turret3), LSK_11 (Turret2), LSK_10 (Turret1) | grouping only |
| `PersistentLevel.XLevelStreamingVolume_0` at (19711.0, -22293.0, -2154.0) | **Visible:** Sky, GeoA, GeoB, Kyn, Game, Brg1, Brg2, SL, Brg3, Brg4, Brg5, GameB, Turret1. **Loaded but hidden:** Brg6, Brg7, Brg8Corpse, Brg9Corpse, Brg10Corpse, Brg11, Brg12, Brg13, Brg14, Turret3, Brg15 | while the player is in the arena (inferred: it is the arena's volume; its brush bounds were not read, coverage unverified) |

- WorldInfo: GameInfoArchetype `DLCA_Arc_General.DLCAGameInfo_Room04`, KillZ -15143.
- `PlayerStart_0` is at (29341.0, -3760.0, -6629.9), yaw 18432.
- **Turret2** is in no volume and no Kismet streaming op (re-checked over every EMP level's Kismet). Its own Kismet listens to StartWave10. Not found statically: how DLCA_EMP_Turret2 gets loaded (unverified whether it loads at all).

Kismet streaming. Input 0 = Load, input 1 = Unload (verified: `Engine.Default__SeqAct_LevelStreamingBase` InputLinks = [Load, Unload], read with `pkg.py props XGame\...\Engine.xxx`). Ops are `XSeqAct_MultiLevelStreaming_N`.

| Where | Op | Levels | Trigger |
|---|---|---|---|
| DLCA_EMP_P | MLS_0 (bShouldBlockOnLoad) | IntroCam_Nar, IntroCam_Geo_Nar | SeqEvent_LevelLoaded_0; Finished leads to 'Nar_Levels_Loaded_EMP' |
| DLCA_EMP_P | MLS_1 in 1 | unload IntroCam_Geo_Nar | AndGate_0 |
| Game | MLS_3 in 1 | unload Brg1 | StartWave02 |
| Game | MLS_14 in 0 / in 1 | load Brg15 / unload Brg15 | StartWave03 / StartWave04 |
| Game | MLS_9 in 1 | unload Brg3, Brg4 | StartWave08 |
| Game | MLS_1 in 1, then MLS_8 | unload Brg3/4/5, then load Zep, Brg6, Brg7 | StartWave09; Finished leads to Delay 30, then SpawnAI_14 |
| Game | MLS_2 in 1 | unload Zep | SeqAct_Interp_23 (zeppelin) 'Completed' (wave 9) |
| Game | MLS_4 | Zep | console event 'zep' (debug) |
| Game | MLS_5 in 1 | unload Zep, Brg6, Brg7 | StartWave10 → `XSeqAct_ActivateRemoteEvent_3` 'TurnOffSkyline' 'Out' |
| Game | MLS_0 in 1 | unload Brg2 | TeleportAfterWave3, after Delay 13 |
| Game | MLS_12 in 0 | load Brg11, 12, 13, 14, Turret3 | StartWave13 → `XSeqAct_ActivateRemoteEvent_16` 'TurnOffSkyline' 'Out'; Finished → Delay_8 → 'PlayerReadyForWave13' |
| Game | MLS_13, then MLS_11 in 1 | load Brg8Corpse, Brg9Corpse, Brg10Corpse, then unload Brg11-14 and Turret3 | StartWave15 ('TurnOnSkyline' chain) |
| Game | MLS_6 | Brg1-5 | debug/console (not on a wave path) |
| Game | MLS_10 | GeoB | not on a wave path |
| Armory_Game PFB_Seq | MLS_0 in 1 / MLS_1 in 0 | unload / load DLCA_Armory_Weapons | wave start / 'Countdown Reached Zero' |
| Armory_Game PFB_Seq | SeqAct_LevelVisibility_4 / _3 | hide / show DLCA_Armory_Geo | wave start / after the wave |

How the op numbers match the levels: MLS_N ↔ levels are from `game_mls.txt`. The wave paths are from the cross-level walker (`wave.py` in scratch), and the op links were checked with `who.py`.

**Levels the mod sees while a player is in EMP:**
- Always: DLCA_EMP_P, the 18 AlwaysLoaded levels, and Sky, GeoA, GeoB, Kyn, **DLCA_EMP_Game**, DLCA_EMP_GameB, SL, Turret1.
- Per wave: Brg1 (until wave 2), Brg2 (until after wave 3), Brg15 (waves 3-4), Brg3/4/5 (until waves 8-9), Zep + Brg6/7 (waves 9-10), Brg11-14 + Turret3 (waves 13-14), Brg8/9/10Corpse (wave 15).
- Caution for by-name detection: the volume already gives Brg6, Brg7, Brg8Corpse, Brg9Corpse, Brg10Corpse, Brg11-15 and Turret3 the status `SVLS_Loaded` (loaded, hidden) while the player is in it, so these levels can be present (not visible) long before their wave; the Kismet Load ops make them visible (inferred: MultiLevelStreaming Load on an already loaded level).
- In the armory only: DLCA_Armory_Weapons and the DLCA_Armory_Geo visibility.
- Intro: IntroCam_Nar and IntroCam_Geo_Nar are loaded by DLCA_EMP_P `MLS_0`. Only IntroCam_Geo_Nar is unloaded (`MLS_1` in 1, after 'UnloadIntroCamGeo' AND MLS_0 Finished via `SeqAct_AndGate_0`). No op in any EMP level unloads `DLCA_EMP_IntroCam_Nar`, so it stays loaded for the whole arena (inferred).

How found: `pkg.py exports/props DLCA_EMP_P.xxx 'LevelStreaming|XLevelStreaming'`; `pkg.py kismet` on DLCA_Master_P, DLCA_EMP_P, DLCA_EMP_Game and Armory_Game; `kg.py`/`wave.py` traces (scratch).

**(iii) Waves.** There are no wave packages. The "wave" units are the SpawnAI ops in DLCA_EMP_Game (§2c), and the barge levels above are streamed per wave.

**Arrival in the arena** (DLCA_EMP_Transition, then DLCA_EMP_P, then IntroCam_Nar, then Game):
1. The painting's Used_3 'Use Completed' fires 'hubMusic_stop', then the ability filter, a camera fade, SetPhysics Flying, and ShowLoadingScreen_2.
2. Then: Teleport_2 to Transition.XMarker_3, then 'Load DLCA_EMP_P', then WaitForLevelsVisible [DLCA_EMP_IntroCam_Nar], then 'EMP_Intro_Cam_Loaded_Start_Cin'.
3. 'Nar_Levels_Loaded_EMP' opens Gate_0, then the loading screen closes ('EMP_Loading_Screen_Closed'), then Teleport_1, then 'Start the map', 'ActivateElizabeth' and 'ReOpenLoadScreenGate_EMP'.
4. IntroCam_Nar: SeqAct_Interp_1 (XMatineeCameraActor_1), then XSeqAct_PlayScriptedSequence_0, then `XSeqAct_ActivateRemoteEvent_19` **'Start Waves'**, then UIShowText 'Emporia Arcade'.
5. In parallel, DLCA_EMP_Game `SeqEvent_LevelLoaded_8` 'Loaded and Visible' runs CameraFade_1 (2 s), then `SeqAct_Teleport_0` (player to Game.XMarker_3), then 'EMP_SetModifiers', then **'StartWave01'**.

### TWN levels (2a)

#### 2a (i) Packages (DLC\DLCA\CookedPCConsole_FR, sizes from `ls -l`)

| Role | Package (.xxx) | Bytes |
|---|---|---|
| Persistent | DLCA_TWN_P | 41112874 |
| Persistent sub | DLCA_TWN_P_PLV_SF | 181774 |
| Persistent sub | DLCA_TWN_P_FWIT_SF | 4015 |
| Persistent sub | DLCA_TWN_PPrm_SF | 2647 |
| (texture cache) | DLCA_TWN_P_PLV_pl.tfc | 9688607 |
| Game / Kismet (waves) | DLCA_TWN_Game | 13054285 |
| Floating-section driver (Matinee) | DLCA_TWN_FloatControl | 67926 |
| Geometry | DLCA_TWN_Geo | 1518332 |
| Geometry island (FS3) | DLCA_TWN_Geo_Atrium | 7292900 |
| Geometry island (FS1) | DLCA_TWN_Geo_Hotel | 6268929 |
| Geometry island (FS2) + death dialog | DLCA_TWN_Geo_Rooftops | 4668229 |
| Skyline rails | DLCA_TWN_Geo_Skyline | 85985 |
| Geo sound | DLCA_TWN_Geo_Sound | 13356 |
| Background | DLCA_TWN_geo_bg1 / DLCA_TWN_geo_bg2 | 508754 / 807827 |
| Sky | DLCA_TWN_Sky | 636917 |
| Kynapse nav | DLCA_TWN_Kyn | 434020 |
| Sound | DLCA_TWN_Sound_Global / DLCA_TWN_SoundProp | 24202 / 9483 |
| Armory | DLCA_TWN_Armory_Game / _Item / _Kyn | 25610 / 21206 / 15912 |
| Intro camera | DLCA_TWN_IntroCam_Nar / DLCA_TWN_IntroCam_Geo_Nar | 15683 / 526106 |
| Hub transition (painting) | DLCA_TWN_Transition | 9912 |
| Barges | DLCA_TWN_Barge_A, _B, _C | 477928, 478244, 478155 |
| Barges | DLCA_TWN_Barge_D, _E, _F, _G | 657033, 657080, 602913, 656934 |
| Barges | DLCA_TWN_Barge_H, _I, _J | 478317, 475982, 475984 |
| Barge (intro, narrative) | DLCA_TWN_Barge_A_Nar / DLCA_TWN_Barge_B_Nar | 3519417 / 476734 |
| Barge sound | DLCA_TWN_Barge_Sound | 3223 |
| Gun balloons (unused, inferred) | DLCA_TWN_Balloon_A..D | 720590 / 720573 / 720579 / 720579 |
| Freight hooks | DLCA_TWN_BHook_A..C | 483410 / 483298 / 483379 |
| Balloon-turret tears | DLCA_TWN_Bloon_Tear_1..4 | 1070322 / 1067492 / 1070783 / 1070350 |
| Shared persistent map (not streamed) | DLCA_Master_P | 12736151 |
| Shared, always loaded | DLCA_Armory_Geo | 344675 |
| Shared, always loaded | DLCA_Armory_Res | 15007 |
| Shared, Kismet-streamed in the armory only (LevelStreamingKismet_36, see 2a (ii)) | DLCA_Armory_Weapons | 6054 |
| Shared, always loaded | DLCA_Achievements | 16120 |
| Shared, always loaded | DLCA_CashAwards | 67707 |
| Shared, always loaded | DLCA_Critical | 19354 |
| Shared, always loaded | DLCA_CriticalVolumes | 15196 |

- No `DCLA_TWN_*` / `DLCA_TWN_Wave*` package exists.
- How found: `ls -l` on the folder; export index grep.

#### 2a (ii) Streaming

**Load chain:**
1. Hub painting → remote event `'load DLCA_twn_p'` → `DLCA_Master_P.TheWorld.PersistentLevel.Main_Sequence.XSeqEvent_RemoteEvent_4`.
2. → `SeqAct_PrepareMapChange_0` (MainLevelName=`DLCA_Twn_p`) 'Finished' → `SeqAct_CommitMapChange_3`. The event also sends `XSeqAct_ActivateRemoteEvent_6` `SetQuickPlayVar`.
3. `DLCA_Master_P` has no LevelStreaming objects of its own.
4. By analogy with the hub dump (`Transient.LevelStreamingPersistent_DLCA_HUB_P` + `DLCA_HUB_P.TheWorld.LevelStreamingAlwaysLoaded_N`), expect in TWN `Transient.LevelStreamingPersistent_DLCA_TWN_P` (editor: MainLevelName is spelled `DLCA_Twn_p`; compare case-insensitively) + `DLCA_TWN_P.TheWorld.LevelStreaming*_N` (inferred).

**Transition:**
- `DLCA_TWN_Transition` `SeqAct_WaitForLevelsVisible_0` (input from `'load DLCA_twn_p'` sender `XSeqAct_ActivateRemoteEvent_2` and from `'CloseLoadScreen_TWN'` `XSeqEvent_RemoteEvent_1`) waits for 9 levels: Elizabeth_Base, Elizabeth_AdultLiz, DLCA_TWN_Game, DLCA_TWN_Kyn, DLCA_TWN_Geo_Atrium, DLCA_TWN_Geo_Rooftops, DLCA_TWN_Geo_Hotel, DLCA_TWN_Transition, DLCA_TWN_IntroCam_Nar.
- It then raises `TWN_Loading_Screen_Closed`.

**`DLCA_TWN_P.TheWorld.LevelStreamingAlwaysLoaded_*` (17), suffix → PackageName:**
- _0 DLCA_CashAwards · _1 DLCA_TWN_Armory_Item · _2 DLCA_TWN_Transition · _3 AIVO · _4 DLCA_TWN_Sound_Global
- _5 Elizabeth_Awareness · _6 Elizabeth_Base · _7 DLCA_TWN_SoundProp · _8 DLCA_TWN_Geo_Sound · _9 Elizabeth_AdultLiz
- _10 DLCA_Armory_Res · _11 DLCA_TWN_Armory_Kyn · _12 DLCA_Critical · _13 DLCA_CriticalVolumes
- _29 DLCA_TWN_Armory_Game · _35 DLCA_Achievements · _38 DLCA_Armory_Geo

**`DLCA_TWN_P.TheWorld.LevelStreamingKismet_*` (38), suffix → PackageName** (prefix DLCA_TWN_ unless shown):
- _0 Geo · _1 Game · _2 Kyn · _3 FloatControl
- _4 Barge_A · _5 Barge_B · _6 Barge_C · _7 Geo_Atrium · _8 Geo_Hotel · _9 geo_bg1 · _10 Sky · _11 Geo_Rooftops
- _12.._15 Balloon_A..D · _16.._18 BHook_A..C · _19 Geo_Skyline
- _20 Barge_D · _21 Barge_E · _22 Barge_Sound · _23.._26 Bloon_Tear_1..4 · _27 IntroCam_Nar
- _28 Barge_G · _29 Barge_F · _30 Barge_H · _31 Barge_I · _32 Barge_J
- _33 geo_bg2 · _34 IntroCam_Geo_Nar · _35 Barge_A_Nar · _36 DLCA_Armory_Weapons · _37 Barge_B_Nar

**Editor groups** (`XLevelStreamingGroup_0..6,_8`): 'Barge Levels', 'Geo Levels', 'Game Levels', 'Balloon Turret Levels', 'Balloon Hook Levels', Tears, 'ALWAYS LOADED', Armory.

**When each level loads** (op paths are in `<level>.TheWorld.PersistentLevel.Main_Sequence`):

| When | Op | Levels |
|---|---|---|
| Arena load | `DLCA_TWN_P` `SeqEvent_LevelLoaded_1` → `XSeqAct_MultiLevelStreaming_1` (load) | DLCA_TWN_Game, Geo, Kyn, Geo_Atrium, Geo_Hotel, Geo_Rooftops, Sky, BHook_C, Geo_Skyline, FloatControl, BHook_A, Bloon_Tear_1, Bloon_Tear_3, Bloon_Tear_4, IntroCam_Nar, geo_bg1, geo_bg2 |
| Arena load (intro) | `DLCA_TWN_P` `SeqEvent_LevelLoaded_4` → `XSeqAct_MultiLevelStreaming_2` (load) | IntroCam_Geo_Nar, Barge_A_Nar, Barge_B_Nar |
| After intro | `'UnloadIntroCamGeo'` (from `DLCA_TWN_IntroCam_Nar` `XSeqAct_ActivateRemoteEvent_9`) + MLS_2 Finished → `SeqAct_AndGate_0` → MLS_2 input 1 (unload) | the 3 above |
| StartWave01 | `DLCA_TWN_Game` `XSeqAct_MultiLevelStreaming_33` (load); `XSeqAct_MultiLevelStreaming_32` (unload) | load Barge_C, Barge_F; unload BHook_A, BHook_C, Geo_Skyline |
| Between waves | `'Wave Loading Event'` → `DLCA_TWN_Game` `XSeqEvent_RemoteEvent_140` → `SeqAct_Switch_2` (counter, table below) | barges, hooks |
| Island moves | `DLCA_TWN_FloatControl` events 'Geo Cluster N' / 'Reset Geo N' (table below) | Geo_Skyline, BHook_A..C |
| Armory entry | `DLCA_TWN_Armory_Game` `Prefabs.DLCA_InterstitialRoom_PFB_Seq.XSeqAct_MultiLevelStreaming_1` (load), `_0` | DLCA_Armory_Weapons |
| Never streamed by any op found | - | Balloon_A..D, Bloon_Tear_2, Barge_Sound (no MultiLevelStreaming / LevelStreaming / LevelVisibility / WaitForLevelsVisible op in any DLCA_TWN_* level names them; inferred unused). Barge_A, Barge_I, Barge_J are only ever unloaded (MLS_20, MLS_44). |

**`DLCA_TWN_Game` `SeqAct_Switch_2`** (LinkCount 15, no Index var, so it counts up from Link 1 by IncrementAmount 1: class defaults `Engine.Default__SeqAct_Switch` Indices=[1], IncrementAmount=1; Link k fires after wave k ends, inferred). MultiLevelStreaming input 0 = Load, 1 = Unload (verified: `Engine.Default__SeqAct_LevelStreamingBase` InputLinks).

| Link | Op | Unload | Load / other |
|---|---|---|---|
| 1 | XSeqAct_MultiLevelStreaming_14 | Barge_C, Barge_F | Barge_B, G, H, E |
| 2 | XSeqAct_MultiLevelStreaming_15 | Barge_B, G, H, E | Barge_G, E, H |
| 3 | XSeqAct_MultiLevelStreaming_35 | Barge_G, E, H | Barge_C, D, then BHook_A |
| 4 | XSeqAct_ActivateRemoteEvent_78 'Reset Geo 2' | Barge_C, D | Barge_C, F, Geo_Skyline, BHook_B, BHook_C |
| 5 | XSeqAct_ActivateRemoteEvent_152 'Unhide Balloon Tears' | Barge_C, F | Barge_B, C, E |
| 6 | XSeqAct_MultiLevelStreaming_17 | Barge_B, C, E | Barge_C, F, G, B |
| 7 | XSeqAct_MultiLevelStreaming_26 | Barge_C, F, G, B | Barge_G, B, E, F |
| 8 | XSeqAct_MultiLevelStreaming_25 | Barge_G, B, E, F, BHook_B | Barge_D, F, E, B |
| 9 | XSeqAct_MultiLevelStreaming_24 | Barge_D, F, E, B | BHook_B |
| 10 | XSeqAct_ActivateRemoteEvent_142 'Reset Geo 3' | MLS_21 input 1 (no levels) | → MLS_5 (no levels) |
| 11 | XSeqAct_ActivateRemoteEvent_161 'Reset Geo 1' | all Barge_A..J (MLS_44) | → MLS_43 (no levels) → 'Wave12_LOADED' |
| 12 | XSeqAct_ActivateRemoteEvent_143 'Reset Geo 4' | MLS_45 input 1 (no levels) | → MLS_46 load Barge_G, B → 'Wave13_LOADED' |
| 13 | XSeqAct_ActivateRemoteEvent_7 'Reset Geo 3B' | then MLS_29 input 1: Barge_G, B | MLS_1 load Barge_C (bShouldBlockOnLoad) → 'BargeC_StartPosition' (XSeqAct_ActivateRemoteEvent_2) + MLS_29 |
| 14 | XSeqAct_ActivateRemoteEvent_131 'Reset Geo 1' | all Barge_A..J (MLS_20) | → MLS_30 (no levels) → 'BargeB_StartPosition' → 'BargeC_StartPosition2' |
| 15 | XSeqAct_ActivateRemoteEvent_11 'Reset Geo 4' | - | - |

**`DLCA_TWN_FloatControl` streaming events:**

| Event | Op | Action |
|---|---|---|
| 'Geo Cluster 1' | XSeqEvent_RemoteEvent_51 → XSeqAct_MultiLevelStreaming_1 | unload (Geo_Skyline, BHook_B) |
| 'Reset Geo 1' | XSeqEvent_RemoteEvent_53 → XSeqAct_MultiLevelStreaming_0 | load (Geo_Skyline, BHook_B) |
| 'Geo Cluster 2' | XSeqEvent_RemoteEvent_12 → XSeqAct_MultiLevelStreaming_44 | unload (Geo_Skyline, BHook_B) |
| 'Reset Geo 2' | XSeqEvent_RemoteEvent_140 → XSeqAct_MultiLevelStreaming_43 | load (Geo_Skyline, BHook_B) |
| 'Geo Cluster 3' | XSeqEvent_RemoteEvent_61 → XSeqAct_MultiLevelStreaming_39 | unload (Geo_Skyline) |
| 'Reset Geo 3' | XSeqEvent_RemoteEvent_20 → XSeqAct_MultiLevelStreaming_31 | load (Geo_Skyline) |
| 'Geo Cluster 4' | XSeqEvent_RemoteEvent_15 → XSeqAct_MultiLevelStreaming_42 | unload (BHook_A, BHook_B, BHook_C) |
| 'Reset Geo 4' | XSeqEvent_RemoteEvent_16 → XSeqAct_MultiLevelStreaming_41 | load (BHook_A, BHook_B, BHook_C) |

- The StartWaveNN chains send: W03 'Geo Cluster 5'; W04 'Geo Cluster 2'; W10 'Geo Cluster 3'; W11 'Geo Cluster 1'; W12 'Geo Cluster 4'; W13 'Geo Cluster 3'; W14 'Geo Cluster 1'; W15 'Geo Cluster 4'.
- Each 'Geo Cluster' event also plays island Matinees (FloatControl: 'Geo Cluster 1' → SeqAct_Interp_23, 2 → _25, 3 → _35, 4 → _49, 5 (XSeqEvent_RemoteEvent_57) → _36).

**Level names the mod sees in TWN:**
- Always present: DLCA_Master_P (persistent), DLCA_TWN_P, the 17 always-loaded levels, and DLCA_TWN_Game, Geo, Kyn, Geo_Atrium, Geo_Hotel, Geo_Rooftops, Sky, FloatControl, geo_bg1, geo_bg2, IntroCam_Nar, Bloon_Tear_1/3/4.
- Varies per wave: Barge_B..H, BHook_A..C, Geo_Skyline (plus intro-only IntroCam_Geo_Nar, Barge_A_Nar, Barge_B_Nar; DLCA_Armory_Weapons in the armory). Barge_A, Barge_I, Barge_J never load (inferred).

How found: `pkg.py exports/props DLCA_TWN_P.xxx 'LevelStreaming'`, `pkg.py kismet` on DLCA_Master_P, DLCA_TWN_P, Game, FloatControl and Transition; scratch helpers `ktrace.py` (trace/ev) and `back.py`.

#### 2a (iii) Wave packages

- None for TWN. The wave content is spawners and Kismet in `DLCA_TWN_Game`.
- Per-wave streaming covers only the barge, hook and skyline levels above.
- Leftover, dead path: the remote events `'Start Wave N'` (with a space; XSeqEvent_RemoteEvent_36, 2, 33, 5, 6, 8, 9, 94, 95, 12..17) have no senders.
  - Their SpawnAI ops (SpawnAI_0, 2-4, 7, 9, 12-16, 21, 23-25; SpawnAI_12 (DLCA_TWN_Wave_01) is instead fed by PrefabSequence_2 'scenario activated' and XSeqAct_IsScenarioActive_0 'Yes', and IsScenarioActive_0 has no input, so it is dead too) use `SpawnDirectory=DLCA_Arc_TWN_SpawnDirectories.DLCA_TWN_Wave_NN`, `SpawnerCollection=WaveN`.
  - With them go `XAIGroupSpawner_0..14` (SpawnerCollections Wave1..15, SpawnGroupFilters `DLCA_Arc_XAISpawnGroups.DLCA_F_*_Group`) and SpawnAI_6/8/22 (Room1Wave10Thru20, no inputs). All dead (inferred).
- How found: `ls`, export index grep `DCLA_|Wave`, `ktrace.py ev`.

## The paintings and the arena locks (2b)

### The four paintings (2b)

Common to all seven buttons: class `XReactiveStaticMeshActor`, archetype `Arc_XReactiveActors.Button`; `bCollideActors=False`, `bBlockAIVision=False`; no DrawScale / DrawScale3D on the actor and no Scale / Scale3D on its StaticMeshComponent (defaults, 1.0). Component archetype `Arc_XReactiveActors.Button.StaticMeshComponent0`: `StaticMesh = Horse_Carriage.Meshes.Horse_Carriage_Lamp`, `HiddenGame=True`, CastShadow False; instances add `CollideActors=False`, `BlockRigidBody=False`. Archetype values: `FailedUseDisplayString='CANNOT INTERACT'`, UsedReactions[0].Reaction = `XCore.XReactionTriggerKismetEvent`, MaxUseDistanceCurve lookup about 570, LocalPlayerUseEffect.AudioEffect `arc_ui_sfx.General.NON_Timed_HUD_Activated_Effect`. The ZEP, BW and TWN instances repeat the 570 LookupTable. The two EMP instances store `MaxUseDistanceCurve` with `Distribution = None` and no LookupTable (plus an extra `RollingThunderParams` block), so their use distance comes from the archetype (inferred: about 570). The visible painting is separate geometry; the button is invisible. Positions are XPrivateLocalLocation; the hub has no floating section, so local = world (matches the run-time ZEP value in PLAN.md).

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

Back to the hub (same in all four): remote event `Transition_hub` (XSeqEvent_RemoteEvent_0) or console event `Hub` (SeqEvent_Console_0) -> XSeqAct_PlayerAbilityFilter_0 -> SeqAct_CameraFade_0 -> SeqAct_SetPhysics_1 PHYS_Flying -> XSeqAct_ShowLoadingScreen_1 Show (lookup `DLCA`) -> 'FullyOpened' -> SeqAct_Teleport_0 -> remote event `'Load DLCA Hub'`. Teleport_0 destination: ZEP XMarker_0 (52413.0, -18131.7, 5337.0 yaw 28672), BW XMarker_0 (52401.9, -18127.1, 5337.0 yaw 28672), EMP XMarker_0 (52414.0, -18120.1, 5365.4 yaw 25600), TWN XMarker_2 (2460.1, 1682.1, -3310.0 yaw -10304; not a hub position, as read). No hub level has a *linked* `Transition_hub` sender (each Transition level has an unlinked one, see 2a-ii). The real senders are on the arena side: `Prefabs.DLCA_PurchaseRes_Seq.XSeqAct_ActivateRemoteEvent_1/_3/_28` (see the Reset paragraph). In the hub all four Transition levels are loaded, so a `Transition_hub` there would run all four chains. In an arena only its own Transition level is loaded, so only that chain runs.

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

- There is **no** XSeqAct_DisplayModalDialog, no DLCA_Arc_GFxMovies archetype, no persistent variable, quest or stat for the unlock in any hub level (searched Kismet of DLCA_Hub_Game, DLCA_HUB_Gallery_Game, DLCA_HUB_P, DLCA_Master_P, DLCA_Hub_LutLab_Game, DLCA_Critical, DLCA_CriticalVolumes, DLCA_CashAwards, DLCA_Achievements, DLCA_Office_Geo, DLCA_Hub_Sound, DLCA_Hub_Liz, DLCA_Sound_Global, DLCA_Reset_Level_P, the four Transition levels). Script DB has no SeqAct/SeqCond for purchases or persistent flags used here beyond `XSeqAct_AdjustCurrency`, `XSeqAct_GetCurrency` (CurrencyType default CT_Money = 1 in `XItem.ECurrencyType`), `XSeqAct_ModifySavedLevels`, `XSeqAct_Checkpoint`, `XSeqEvent_CheckpointLoaded`. Other candidates exist in XCore but are not used in any hub level: `XSeqAct_GetGameplayStat` (no instance in any DLCA package), `XSeqAct_PatternMatcherSetGlobalFlag` (DLCA instances only in Elizabeth_Base), `XSeqAct_HasScenarioBeenSaved`, `XSeqAct_Unlock1999Mode` / `XSeqCond_Is1999ModeUnlocked` (base game). `XGameInfoSPChallenge` (fields: bGameStarted, ChallengeMapType, LevelToLeaderboardMapping) and `XPlayerControllerSPChallenge` have no Unlocked*/Arena* field. `XPlayerControllerSPChallenge.CompletedBRCMap` is a `[Native]` `MultiMap_Mirror` (blue-ribbon completions, inferred from the name).
- The only state is the pair of `bUseDisabled` flags. `XReactiveActor` carries `VfTable_IXSaveForCheckpoint` (native checkpoint save) and the four Transition levels are in HUB_P's `XSeqAct_ModifySavedLevels_0` whitelist, and nothing in Kismet re-enables a GO button on load; so the flags come back from the checkpoint (inferred; the save format is native and was not read).
- Run-time read: `XReactiveActor.bUseDisabled` (bitfield; ClassDump.txt shows the group at +0x0250 for this build, resolve the bit by reflection) and `UseDisplayString` (StrProperty, +0x03C0 in ClassDump.txt; script DB flags `Edit|Const|Localized`, so the text depends on the game language: English strings in `DLC\DLCA\Localization\INT\DLCA_<X>_Transition.INT` match the table above. Use bUseDisabled, not the text).
- Name clash: `DLCA_Hub_Game.TheWorld.PersistentLevel.XReactiveStaticMeshActor_3` ('VIEW EMPORIA ARCADE LEADERBOARDS') has the same object name as the ZEP GO button. Look up by full path (or by the outer level), never by object name alone.

| Arena | Open when | Locked when |
|---|---|---|
| ZEP | `DLCA_ZEP_Transition...XReactiveStaticMeshActor_3.bUseDisabled == False` | True (starter items not taken yet) |
| BW | `DLCA_BW_Transition...XReactiveStaticMeshActor_0.bUseDisabled == False` (and `..._3.bUseDisabled == True`) | `_0` True, `_3` False ('UNLOCK ... - $250' prompt) |
| EMP | `DLCA_EMP_Transition...XReactiveStaticMeshActor_2.bUseDisabled == False` (and `..._1` True) | `_2` True, `_1` False ('- $1000') |
| TWN | `DLCA_TWN_Transition...XReactiveStaticMeshActor_0.bUseDisabled == False` (and `..._2` True) | `_0` True, `_2` False ('- $500') |

- To unlock from the mod without the price check, the game's own op is `XSeqAct_ToggleReactiveActorUse_1` (input 0) in each of BW/EMP/TWN Main_Sequence; the native handler is `XReactiveActor.OnToggleReactiveActorUse(XSeqAct_ToggleReactiveActorUse Action)` (iNative 0, Native: callable unnumbered native).
- The museum items use the same pattern 35 times (`DLCA_HUB_Gallery_Game` Main_Sequence.Prefabs sub-sequences: `DLCA_ModelViewer_PFB_Seq`, `_0`..`_11` (13), `DLCA_MusImageHoz_PFB_Seq`, `_0`..`_9` (11), `DLCA_MusImageVert_PFB_Seq_0`, `DLCA_UnlockMusic1..4`, `DLCAMovie_Viewer_PFB_Seq_1/2/3/6/7/8`). Chain: GetCurrency -> CompareInt (price via SeqVar_External) -> AdjustCurrency -> ToggleReactiveActorUse; there are 35 `'Gallery Item Unlocked'` senders.

**ZEP starter-item gate** (`DLCA_Hub_Game.TheWorld.PersistentLevel.Main_Sequence`):

`SeqEvent_Destroyed_3` (Originator `XLootContainerKAsset_0`) -> `SeqAct_AndGate_1` input 0; `SeqEvent_Destroyed_4` (Originator `XLootContainerKActor_2`) -> `SeqAct_AndGate_1` input 0; `SeqAct_AndGate_1` 'Out' -> `XSeqAct_ActivateRemoteEvent_3` EventName `EnableZepButton`. (An AndGate fires after every linked source has fired: inferred from the engine class, not readable here.)

| Actor (DLCA_Hub_Game.TheWorld.PersistentLevel.) | Class | Archetype | Location | In the gate | Other Kismet |
|---|---|---|---|---|---|
| XLootContainerKAsset_0 | XLootContainerKAsset | PreCoalescedItemAssets.Pickup_Weapon_Pistol_Founder_MaxAmmo | 52038.0, -17925.9, 5380.0 | yes | |
| XLootContainerKActor_2 | XLootContainerKActor | PreCoalescedItemAssets.Pickup_StableTonic_Shield_Bonus_Initial | 52009.5, -17898.0, 5377.2 (DrawScale3D 0.5036) | yes | XSeqEvent_Used_2 -> sound |
| XLootContainerKActor_0 | XLootContainerKActor | PreCoalescedItemAssets.Pickup_Plasmid_Enrage_Founder_MaxAmmo | 52106.8, -16945.8, 5436.0 | no | SeqEvent_Destroyed_2 -> XSeqAct_AwardLoot_1 (arc_Stabletonic_loot.Loot_StableTonic_Mesmerize_MezHumans) |
| XLootContainerKActor_5 / _6 / _7 | XLootContainerKActor | Pickup_Plasmid_Incinerate / Undertow / RollingThunder_Founder_MaxAmmo | 52019.9, -16948.6, 5438 / 52183.5, -16894.0, 5438 / 51936.0, -16901.6, 5438 | no | |

This differs from the PLAN.md note (vigor stand `XLootContainerKActor_0` near 52248, -17293, 5380 "or" the shield upgrade): in the data the gate is the pistol **and** the shield tonic, both on the desk near (52020, -17910, 5380); no DLCA_Hub_Game actor sits at the PLAN.md coordinates (nearest: `XMarker_0` at 52339.4, -17467.6, 5321.1, 206 units; `XLootContainerKActor_0` is 379 units away). PLAN.md's point is probably where the player stood (inferred). PLAN.md calls KActor_0's vigor "Possession"; its archetype is `Pickup_Plasmid_Enrage_Founder_MaxAmmo` (Enrage = Possession's internal name, inferred). `SeqAct_AndGate` keeps its fired-input state in `Transient` fields (`bOpen`, `LinkedOutputFiredStatus`). Whether a save/load between the two pickups resets the gate is unverified.

Other DLCA_Hub_Game facts:
- Save point: `XReactiveInterpActor_1` at 50830.7, -15883.1, 5398.0, mesh `Books.Meshes.Book_Bible_Open`, UseDisplayString 'SAVE PROGRESS'. XSeqEvent_Used_3 -> ToggleReactiveActorUse_0 DisableUse -> `XSeqAct_Checkpoint_0` (lookup `DLCA_Save`) 'Finished' -> ToggleReactiveActorUse_1 EnableUse; `XSeqEvent_CheckpointLoaded_0` [DLCA_Save] -> EnableUse.
- `HideDoors` (sent by the ZEP and TWN GO buttons) -> SeqAct_ToggleHidden_62 on XReactiveInterpActor_7 and XReactiveInterpActor_5.
- Five leaderboard buttons (XReactiveStaticMeshActor_3.._7, 'VIEW ... LEADERBOARDS', bUseDisabled True, FailedUseDisplayString 'LEADERBOARDS HAVE BEEN RETIRED'): online, skipped.
- Vending machines: XVendingMachine_4 (`DLCA_Arc_XVendingMachines.DLCA_Vending_Vigors`, 51264.7, -14908.7, 5290) and XVendingMachine_5 (`...DLCA_Vending_Weapons`, 51266.4, -14618.2, 5290).
- Ribbons on the walls: 4 x `SeqEvent_LevelLoaded` -> 60 `XSeqAct_GetQuestInfo` (Quest_DLCA_*_Ribbon01..15) 'Yes' -> `SeqAct_ToggleHidden` on XReactiveInterpActors (first one at 49647.0, -17020.9, 5415: beside the BW painting).
- Console (cheat) events present: `cash` (-> `XSeqAct_AwardLoot_3`, 7 x `Arc_Consumable_Loot.Loot_Currency_Money_*` loot, no AdjustCurrency), `BW`, `twn`, `Emp` (tonic AwardLoot -> `XSeqAct_AdjustCurrency` +10000, chained: Emp -> AwardLoot_0 -> +10000 -> AwardLoot_4 -> +10000 -> AwardLoot_2 -> +10000; twn enters at AwardLoot_4, BW at AwardLoot_2); Transition levels: `Hub`; Gallery: `zepcomplete`, `bwcomplete`, `empcomplete`, `twncomplete`.
- Sub-sequence `Sequence_0`: remote events `ZEP_SetModifiers`, `BW_SetModifiers`, `TWN_SetModifiers`, `EMP_SetModifiers` -> SeqAct_Switch on named Int `CurrentWave` (15 links) -> `XSeqAct_ModifyWorldAILevel` (WorldAILevelToSet) -> `XSeqAct_ChangeIntensity` (IntensityLevel `Challenge_Wave01`..`Challenge_Wave15`). DLCA_Hub_Game is not in any arena's streaming list. ZEP carries its own copy: `DLCA_ZEP_Game.TheWorld.PersistentLevel.Main_Sequence.Sequence_2` has the same four listeners (`XSeqEvent_RemoteEvent_61..64`) with identical WorldAILevel / intensity values; `ZEP_SetModifiers` is sent from DLCA_ZEP_Game (`XSeqAct_ActivateRemoteEvent_4`, `Sequence_2.XSeqAct_ActivateRemoteEvent_64`) and DLCA_ZEP_Armory_Game (`Prefabs.XSeqAct_ActivateRemoteEvent_64`). BW/EMP/TWN copies were not checked.

| Wave | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| ZEP WorldAILevel | 1 | 6 | 11 | 16 | 21 | 26 | 31 | 36 | 41 | 46 | 51 | 56 | 61 | 66 | 73 |
| BW | 47 | 52 | 57 | 62 | 67 | 72 | 77 | 82 | 87 | 92 | 97 | 102 | 107 | 112 | 119 |
| TWN | 64 | 69 | 74 | 79 | 84 | 89 | 94 | 99 | 104 | 109 | 114 | 119 | 124 | 129 | 135 |
| EMP | 109 | 112 | 115 | 118 | 121 | 123 | 125 | 127 | 129 | 131 | 133 | 135 | 137 | 139 | 141 |

- Sub-sequence `PatriotVO`: reads named Bools `BW_AllWavesComplete`, `TWN_AllWavesComplete`, `EMP_AllWavesComplete`, `ZEP_AllWavesComplete`, `PlayerFailedMap` (all defined in Master_P) after `XSeqAct_ALoadingScreenHasJustClosed_1` [DLCA_01, DLCA_02, DLCA_03, DLCA_04, DLCA] to pick the hub greeting. These are readable "arena finished / last run failed" flags.

How found: `pkg.py kismet DLCA_Hub_Game.xxx TheWorld`, `pkg.py actors DLCA_Hub_Game.xxx`, `pkg.py kismet` on each hub level (raw in the scratch dir as `k_<level>.txt`), `pkg.py search 'Unlock|Purchase|Persist|GameFlag|Challenge|Arena|DLCA|Checkpoint|MainMenu|Currency|Money|SavedLevel'`, `pkg.py class XReactiveActor 'Use|Save|Persist|Checkpoint'`, `pkg.py class XPlayerControllerSPChallenge`, `XGameInfoSPChallenge`, grep of ClassDump.txt for bUseDisabled / UseDisplayString.

### Starting Clash in the Clouds from the menu; checkpoints (hub side of 2e)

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
| ReturnToMain | 'BIOSHOCK INFINITE' | CheckpointDisplayPicture None; LargeCheckpointDisplayPicture S_ReturnToMain_Loading.0-Default |

(Pictures are XWeakReference (`weak:`) values; for the DLCA rows CheckpointDisplayPicture and LargeCheckpointDisplayPicture are the same.)

- The only checkpoint ever written in the hub levels is `DLCA_Save` (HUB_P `XSeqAct_Checkpoint_0` after each hub loading screen closes; Hub_Game `XSeqAct_Checkpoint_0` at the 'SAVE PROGRESS' book). `XSeqAct_Checkpoint` props: CheckpointDisplayInfoStructLookupName, bKeepInMemory, bIsBookMark.
- `XSeqAct_LoadGameFromMainMenu`: no instance in any DLCA package (the only two are in the base game's `S_UI_MenuTest`). Menu classes in the script DB: `XMainMenu` (HasAtLeastOneDLCMap, native), `XDLCMissionsScreen` (UniqueDLCIDs, DLCPlayGameScreenArchetype, DLCDifficultySelectArchetype, DLCLoadGameArchetype, CurrentScreenInstance; its functions are OnContentChanged, OnStorageDeviceChange, ClearOnlineDelegates, OnLoginChange, RegisterOnlineDelegates, BackOrCancel; none starts a map by name), `XDLC2SinglePlayerMenu`; `XSeqAct_StartDLCCDeathCheckpointLoad` exists in XCore but has no instance in exports_index.tsv; `Arc_XGameInfo.SPCheckpointDisplayInfo.AdditionalDLCMenuItems` is not set. How the menu item turns into the map open is native: not readable statically.
- Starting an arena from the hub needs no menu: fire the GO button's Use (or its chain), which ends in the Master_P remote event `'load DLCA_ZEP_P'` / `'Load DLCA_BW_P'` / `'load DLCA_twn_p'` / `'Load DLCA_EMP_P'`. Those four listeners in Master_P only do PrepareMapChange -> CommitMapChange (+ SetQuickPlayVar); the teleport to the arena marker, loading screen and ability filter are done by the Transition level before the event.
- Game mode config (`DLCA__XGame.ini`): `[XCore.XGameInfo] +IntensityLevels=Challenge_Wave01..15`; `[XCore.XItemSupport] +SupportedItemPackages=DLCA_PreCoalescedItemAssets, DLCA_Arc_GenQuests, _Trash_Arc_DLCA_Loot, Trash_DLCA` (the last two under ";IG_HACK: Remove Trash Packages before ship"); sections `[DLCA]`, `[DLCA_Save]`, `[DLCA_01]`..`[DLCA_04]` hold the loading-screen tips (+Message=DLCATip01/02/04/05); `[XCore.XGameInfoSPChallenge] LevelToLeaderboardMapping` (online, skipped).

How found: read `DLCA__XEngine.ini` and `DLCA__XGame.ini`; `pkg.py dump DLCA_CheckpointInfo_SF.xxx XCheckpointDisplayInfo`; `pkg.py class XGameEngine 'DLC|Checkpoint|...'`, `XMainMenu`, `XDLCMissionsScreen`, `XSeqAct_Checkpoint`; grep of exports_index.tsv for `LoadGameFromMainMenu`, `XCheckpointDisplayInfo`; `pkg.py props Master_P.xxx '^Arc_XGameInfo\.SPCheckpointDisplayInfo$'`; `pkg.py props DLCA_HUB_P.xxx / DLCA_ZEP_P.xxx '^DLCA_Arc_General\.DLCAGameInfo_...'`.

## Waves (2c)

### ZEP waves (2c)

**Spawn groups.** Each group lives in `DLCA_ZEP_P.xxx`, exports 60722-60734, and holds one `GroupAIs` entry. Every archetype is class **XHuman** (export index). Groups used in ZEP (`DLCA_Arc_XAISpawnGroups.`): DLCA_F_Pistol_Group, DLCA_F_Melee_Group, DLCA_F_MachineGunner_Group, DLCA_F_Carbine_Group, DLCA_F_Shotgun_Group, DLCA_F_Flak_Group, DLCA_F_Handyman_Group, DLCA_F_RPG_Group, DLCA_F_Sniper_Group, DLCA_F_MOC_Group, DLCA_F_HandCannon_Group, DLCA_F_DevilsKiss_Group, DLCA_F_Patriot_Group; wave 10's scripted spawners name `DLCA_Arc_Siren.DLCA_Siren_Pawn` directly. The short group names in the tables below are the `<X>` of `DLCA_F_<X>_Group`. (editor: the archetype and parent archetype of every group are in "Enemy archetypes, spawn groups and directories (all arenas)", tables 1 and 2; this arena's copy of that table was merged there after checking that every row matches.)

**Wave table.**
- Counts are the `SpawnGroups` entries of `DLCA_Arc_ZEP_SpawnDirectories.DLCA_ZEP_WaveNN` (TierName `SinglePlayerTier`; DLCA_ZEP_P exports 60708-60721; there is no Wave10 directory). Each entry yields one pawn.
- For every wave except 13, the directory matches the wave package's spawners one-to-one (checked per group). Certainty: high. Wave 1 also matches the run-time count (3 pistol + 2 melee).
- "sec1" means local to deck section `XFloatingSection_0`; "sec0" means no Guid.

| Wave | Archetypes x count | Spawner kind (op) | Spawn sections (sec1/sec0) | Arrival |
|---|---|---|---|---|
| 1 | PistolBeta x3, Melee x2 | XSeqAct_SpawnAI_1 + 5 RandomAppearanceGroupSpawner | 3 sec1, 2 sec0 | appear; set Catatonic during the intro fly-by (`SetNeutralForFlyIn`) |
| 2 | MachineGunner x4, Melee x2 | SpawnAI_2 + 6 | 3/3 | appear |
| 3 | CarbineBeta x3, ShotgunBeta x2 | SpawnAI_3 + 5 | 5 sec1 | appear |
| 4 | CarbineBeta x3, Flakman x1, ShotgunBeta x2 | SpawnAI_4 + 6 | 5/1 | appear |
| 5 | Handyman x1 | SpawnAI_5 + 1 | sec0 | appear; then `XSeqAct_SoftMoveAI_1` to `DLCA_ZEP_Game` `XMarker_2` |
| 6 | RPGBeta x2, CarbineBeta x2, Melee x2 | SpawnAI_6 + 6 | 5/1 | appear |
| 7 | Sniper x2, MoCMan x1, ShotgunBeta x3 | SpawnAI_7 + 6 | 4/2 | appear |
| 8 | MoCMan x2, Flakman x2 | SpawnAI_8 + 4 | 4 sec1 | appear (skylines hidden) |
| 9 | Handyman x1, CarbineBeta x3, HandCannonBeta x2 | SpawnAI_9 + 6 | 6 sec1 | appear |
| 10 | Siren x1, CarbineBeta x2, MachineGunner x2; plus Melee x3 corpses raised by the Siren | `Wave10.XSeqAct_SpawnAI_2` with 5 XAIScriptedSpawner (in `DLCA_ZEP_Game`); `Wave10.XSeqAct_SpawnAI_1` with 3 XAIDeadSpawner | 4 sec1, 1 none; corpses 2 sec1, 1 none | appear; corpses resurrected |
| 11 | Patriot x1, CarbineBeta x2, DKBeta x1 | SpawnAI_11 + 4 | 3/1 | appear |
| 12 | DKBeta x2, MoCMan x2 | SpawnAI_12 + 4 | 4 sec1 | appear (skylines hidden) |
| 13 | Handyman x1, DKBeta x2 (directory). The package also has MachineGunner x2 and Carbine x3 spawners that match no directory entry (inferred unused). | SpawnAI_13 + 8 | 4/4 | appear |
| 14 | MoCMan x1, Sniper x2, ShotgunBeta x2 | SpawnAI_14 + 5 | 5 sec1 | appear |
| 15 | Handyman x2, Patriot x1 | `Wave15.XSeqAct_SpawnAI_0` + 3 | 3 sec1 | appear |

**Spawn op settings.** No wave SpawnAI op sets SpawnEffectsList, DelayBetweenSpawns, CycleUsedSpawnerActors or AdditionalPawnLabels; all keep their defaults.

**The run-time "4 present, 5th after the first death" in wave 1** is not explained by any static data found. It is not in the directory, the spawners or the scenario tactics (no MaxOccupancy in Wave01). One possible cause is the native spawn queue (`XSeqAct_SpawnAI.AIsAwaitingSpawn`, `NumAIsRemainingToSpawn`) (inferred).

**Spawners per wave.**
- Positions are `XPrivateLocalLocation`; yaw is in 65536 units.
- Section 1 = SpawnFloatingSectionGuid (A=749491792, B=1093259646, C=1774381194, D=3263865180) = `DLCA_Zep_p.TheWorld.PersistentLevel.XFloatingSection_0`. Section 0 = no Guid.
- All spawners have Faction `'Founders - Assasins'`, `bForceSpawn=True` and `SpawnerCollections=[ZepCollection<wave>]`.

| Wave | Spawner (DCLA_ZEP_WaveN.TheWorld.PersistentLevel.) | Group (DLCA_Arc_XAISpawnGroups.) | Local loc | Yaw | Sec | PawnLabels | Appearance override (Arc_XAIAppearanceOverrides.) |
|---|---|---|---|---|---|---|---|
| 1 | XAIRandomAppearanceGroupSpawner_14 | Melee | (-10363.0, -2205.0, 11277.1) | 0 | 1 | - | Combat_Short_F |
| 1 | XAIRandomAppearanceGroupSpawner_17 | Pistol | (-6200.0, 945.0, 11758.2) | 0 | 0 | Left | Combat_Med_F_T1 |
| 1 | XAIRandomAppearanceGroupSpawner_18 | Pistol | (-3941.0, 2451.0, 12566.2) | 0 | 0 | ZepCenter | Combat_Pistol_F |
| 1 | XAIRandomAppearanceGroupSpawner_7 | Melee | (-6665.0, -1943.0, 10383.0) | -22528 | 1 | - | Combat_Short_F |
| 1 | XAIRandomAppearanceGroupSpawner_8 | Pistol | (-5658.0, -1515.0, 11277.1) | 0 | 1 | ZepCenter | Combat_Pistol_F |
| 2 | XAIRandomAppearanceGroupSpawner_10 | Melee | (-5229.0, -4141.0, 11256.1) | 0 | 1 | - | Combat_Short_F |
| 2 | XAIRandomAppearanceGroupSpawner_15 | MachineGunner | (-7248.8, -8826.5, 10654.2) | 0 | 0 | - | Combat_Med_F_T1 |
| 2 | XAIRandomAppearanceGroupSpawner_24 | MachineGunner | (-7152.0, -3032.0, 12427.5) | 6656 | 1 | ZepBirdsnest | Combat_Med_F_T1 |
| 2 | XAIRandomAppearanceGroupSpawner_27 | MachineGunner | (-6224.0, -3405.0, 12427.5) | 0 | 1 | ZepBirdsnest | Combat_Med_F_T1 |
| 2 | XAIRandomAppearanceGroupSpawner_31 | Melee | (-3556.0, 875.0, 11758.2) | -18688 | 0 | - | Combat_Short_F |
| 2 | XAIRandomAppearanceGroupSpawner_9 | MachineGunner | (-5736.0, 1236.0, 12520.2) | 0 | 0 | ZepBow | Combat_Med_F_T1 |
| 3 | XAIRandomAppearanceGroupSpawner_1 | Carbine | (-6102.0, -3137.0, 12427.6) | -33344 | 1 | ZepBirdsnest | Combat_Med_F_T1 |
| 3 | XAIRandomAppearanceGroupSpawner_2 | Carbine | (-5584.0, -4010.0, 11277.1) | -33344 | 1 | ZepCenter | Combat_Med_F_T1 |
| 3 | XAIRandomAppearanceGroupSpawner_3 | Carbine | (-5899.0, -2085.0, 11277.1) | -33344 | 1 | ZepCenter | Combat_Med_F_T1 |
| 3 | XAIRandomAppearanceGroupSpawner_4 | Shotgun | (-10522.0, -3269.0, 11277.4) | 0 | 1 | - | Combat_Short_F_T2 |
| 3 | XAIRandomAppearanceGroupSpawner_5 | Shotgun | (-7013.0, -5095.0, 10379.5) | 0 | 1 | - | Combat_Short_F_T2 |
| 4 | XAIRandomAppearanceGroupSpawner_10 | Shotgun | (-6594.0, -3412.0, 10378.2) | -17984 | 1 | - | Combat_Short_F |
| 4 | XAIRandomAppearanceGroupSpawner_21 | Carbine | (-8612.0, -7742.0, 10654.2) | 0 | 0 | ZepCenter | Combat_Med_F_T1 |
| 4 | XAIRandomAppearanceGroupSpawner_22 | Shotgun | (-5998.0, -4153.0, 11277.1) | -10336 | 1 | - | Combat_Short_F |
| 4 | XAIRandomAppearanceGroupSpawner_7 | Carbine | (-7735.0, -3470.0, 11277.3) | 0 | 1 | ZepCenter | Combat_Long_F |
| 4 | XAIRandomAppearanceGroupSpawner_8 | Flak | (-8433.0, -3272.0, 11277.3) | 0 | 1 | Left | Combat_Exp_F_T1 |
| 4 | XAIRandomAppearanceGroupSpawner_9 | Carbine | (-7175.0, -3121.0, 12427.6) | 29216 | 1 | ZepBirdsnest | Combat_Long_F |
| 5 | XAIRandomAppearanceGroupSpawner_13 | Handyman | (-5125.0, 2395.0, 12528.3) | 0 | 0 | Handyman | - |
| 6 | XAIRandomAppearanceGroupSpawner_15 | Melee | (-5804.0, -4158.0, 11277.1) | 0 | 1 | - | Combat_Short_F |
| 6 | XAIRandomAppearanceGroupSpawner_20 | RPG | (-5921.0, -3281.0, 12427.6) | 0 | 1 | ZepBirdsnest | Combat_Exp_F_T2 |
| 6 | XAIRandomAppearanceGroupSpawner_21 | RPG | (-10509.0, -4734.0, 11277.4) | 0 | 1 | ZepStern | Combat_Exp_F_T2 |
| 6 | XAIRandomAppearanceGroupSpawner_24 | Carbine | (-5631.0, -2055.0, 11277.1) | 0 | 1 | ZepCenter | Combat_Med_F_T1 |
| 6 | XAIRandomAppearanceGroupSpawner_25 | Carbine | (-6165.0, -8422.0, 10644.2) | 0 | 0 | ZepCenter | Combat_Med_F_T1 |
| 6 | XAIRandomAppearanceGroupSpawner_26 | Melee | (-6165.0, -3482.0, 10378.2) | 0 | 1 | - | Combat_Short_F |
| 7 | XAIRandomAppearanceGroupSpawner_23 | Sniper | (-7067.0, -2839.0, 12427.5) | 33216 | 1 | ZepBirdsnest | Combat_Long_F |
| 7 | XAIRandomAppearanceGroupSpawner_27 | MOC | (-6655.0, -2412.0, 11277.2) | 2368 | 1 | MOC | - |
| 7 | XAIRandomAppearanceGroupSpawner_30 | Sniper | (-6335.0, -3412.0, 12427.5) | 0 | 1 | ZepBirdsnest | Combat_Long_F |
| 7 | XAIRandomAppearanceGroupSpawner_31 | Shotgun | (-5764.0, -2042.0, 11277.1) | 0 | 1 | - | Combat_Short_F_T2 |
| 7 | XAIRandomAppearanceGroupSpawner_32 | Shotgun | (-2714.0, 945.0, 11758.2) | -13376 | 0 | - | Combat_Short_F_T2 |
| 7 | XAIRandomAppearanceGroupSpawner_33 | Shotgun | (-7454.0, -8790.0, 10644.3) | 0 | 0 | - | Combat_Exp_F_T1 |
| 8 | XAIRandomAppearanceGroupSpawner_34 | MOC | (-7799.8, -2312.0, 10342.7) | -1664 | 1 | MOC | Combat_Med_F_T1 |
| 8 | XAIRandomAppearanceGroupSpawner_35 | MOC | (-5732.0, -2170.0, 11269.9) | 0 | 1 | MOC | Combat_Short_F |
| 8 | XAIRandomAppearanceGroupSpawner_38 | Flak | (-6137.0, -3340.0, 10342.7) | -32608 | 1 | ZepCenter | Combat_Exp_F_T1 |
| 8 | XAIRandomAppearanceGroupSpawner_40 | Flak | (-6422.0, -2861.0, 11263.1) | 15520 | 1 | ZepCenter | Combat_Exp_F_T1 |
| 9 | XAIRandomAppearanceGroupSpawner_0 | HandCannon | (-5654.0, -4570.0, 11249.9) | 0 | 1 | ZepCenter | Combat_Pistol_F |
| 9 | XAIRandomAppearanceGroupSpawner_1 | Carbine | (-6638.0, -2682.0, 11277.2) | 0 | 1 | ZepCenter | Combat_Med_F_T1 |
| 9 | XAIRandomAppearanceGroupSpawner_2 | Carbine | (-7863.0, -4200.0, 10378.5) | 0 | 1 | ZepStern | Combat_Med_F_T1 |
| 9 | XAIRandomAppearanceGroupSpawner_3 | Handyman | (-8294.0, -3150.0, 11277.3) | 0 | 1 | - | - |
| 9 | XAIRandomAppearanceGroupSpawner_40 | Carbine | (-6781.0, -3733.0, 12427.5) | 0 | 1 | ZepBirdsnest | Combat_Med_F_T1 |
| 9 | XAIRandomAppearanceGroupSpawner_5 | HandCannon | (-3137.0, -3532.0, 10092.2) | 0 | 1 | ZepBow | Combat_Pistol_F |
| 11 | XAIRandomAppearanceGroupSpawner_12 | Carbine | (-7601.0, -8657.0, 10644.3) | 0 | 0 | Right | Combat_Med_F_T1 |
| 11 | XAIRandomAppearanceGroupSpawner_18 | DevilsKiss | (-5939.0, -3232.0, 12427.6) | -12096 | 1 | None | Combat_Med_F_T1 |
| 11 | XAIRandomAppearanceGroupSpawner_19 | Carbine | (-5760.0, -2255.0, 11277.1) | 0 | 1 | ZepCenter | Combat_Med_F_T1 |
| 11 | XAIRandomAppearanceGroupSpawner_8 | Patriot | (-5581.0, -4354.0, 11277.1) | 0 | 1 | ZepCenter | Patriot |
| 12 | XAIRandomAppearanceGroupSpawner_0 | DevilsKiss | (-5387.0, -2368.0, 11277.1) | 0 | 1 | - | Combat_Exp_F_T1 |
| 12 | XAIRandomAppearanceGroupSpawner_22 | DevilsKiss | (-5792.0, -2665.0, 11277.1) | 0 | 1 | - | Combat_Exp_F_T1 |
| 12 | XAIRandomAppearanceGroupSpawner_25 | MOC | (-3165.0, -3426.0, 10141.9) | 0 | 1 | MOC | Combat_Med_F_T1 |
| 12 | XAIRandomAppearanceGroupSpawner_28 | MOC | (-5553.0, -4023.0, 11277.1) | 0 | 1 | MOC | Combat_Med_F_T1 |
| 13 | XAIRandomAppearanceGroupSpawner_22 | Handyman | (-3808.0, 2606.0, 12528.3) | 0 | 0 | - | - |
| 13 | XAIRandomAppearanceGroupSpawner_29 | MachineGunner | (-6920.0, -5191.0, 10383.0) | 0 | 1 | - | Combat_Med_F_T1 |
| 13 | XAIRandomAppearanceGroupSpawner_30 | MachineGunner | (-6920.0, -7536.0, 10646.1) | 0 | 0 | - | Combat_Med_F_T1 |
| 13 | XAIRandomAppearanceGroupSpawner_31 | Carbine | (-7382.0, 1139.0, 11758.2) | 0 | 0 | Left | Combat_Med_F_T1 |
| 13 | XAIRandomAppearanceGroupSpawner_32 | Carbine | (-12166.0, -3511.0, 11254.1) | 0 | 1 | ZepStern | Combat_Med_F_T1 |
| 13 | XAIRandomAppearanceGroupSpawner_33 | Carbine | (-12166.0, -2878.0, 11254.1) | 0 | 1 | ZepStern | Combat_Med_F_T1 |
| 13 | XAIRandomAppearanceGroupSpawner_34 | DevilsKiss | (-7447.0, 1315.0, 11758.2) | 0 | 0 | Left | - |
| 13 | XAIRandomAppearanceGroupSpawner_35 | DevilsKiss | (-6502.0, -2201.0, 10377.7) | 0 | 1 | - | - |
| 14 | XAIRandomAppearanceGroupSpawner_0 | Shotgun | (-8050.0, -2317.0, 10377.7) | 0 | 1 | None | Combat_Exp_F_T2 |
| 14 | XAIRandomAppearanceGroupSpawner_36 | Sniper | (-7206.0, -3119.0, 12427.6) | 0 | 1 | ZepBirdsnest | Combat_Long_F |
| 14 | XAIRandomAppearanceGroupSpawner_37 | Sniper | (-6220.0, -3270.0, 12427.5) | 0 | 1 | ZepBirdsnest | Combat_Long_F |
| 14 | XAIRandomAppearanceGroupSpawner_41 | Shotgun | (-5938.0, -5137.0, 11277.1) | -18016 | 1 | None | Combat_Exp_F_T2 |
| 14 | XAIRandomAppearanceGroupSpawner_42 | MOC | (-7723.0, -3299.0, 11277.3) | 0 | 1 | MOC | - |
| 15 | XAIRandomAppearanceGroupSpawner_43 | Patriot | (-5597.0, -4215.0, 11277.1) | 0 | 1 | - | Patriot |
| 15 | XAIRandomAppearanceGroupSpawner_48 | Handyman | (-6778.0, -2928.0, 12427.5) | 0 | 1 | Handyman | - |
| 15 | XAIRandomAppearanceGroupSpawner_9 | Handyman | (-5597.0, -2102.0, 11277.1) | 0 | 1 | Handyman | - |

**Wave 10 spawners.** All are in `DLCA_ZEP_Game.TheWorld.PersistentLevel`.

| Actor | Local loc | Sec | Pawn | Label | Override |
|---|---|---|---|---|---|
| XAIScriptedSpawner_0 | (-5647.0, -2384.0, 11277.1) | 1 | DLCA_Arc_Siren.DLCA_Siren_Pawn | ZepCenter | - |
| XAIScriptedSpawner_1 | (-7224.0, -3408.0, 12427.6) | 1 | DLCA_Arc_CarbineBeta.DLCA_CarbineBeta_Pawn | ZepBirdsnest | Combat_Med_F_T1 |
| XAIScriptedSpawner_3 | (-7226.0, -2423.0, 10377.8) | 1 | DLCA_Arc_MachineGunner.DLCA_MachineGunner_Pawn | ZepCenter | Combat_Med_F_T1 |
| XAIScriptedSpawner_4 | (-5696.0, -4512.0, 11277.1) | 1 | DLCA_Arc_CarbineBeta.DLCA_CarbineBeta_Pawn | ZepCenter | Combat_Med_F_T1 |
| XAIScriptedSpawner_5 | (-7780.0, -7460.0, 10646.1) | none | DLCA_Arc_MachineGunner.DLCA_MachineGunner_Pawn | Right | Combat_Med_F_T1 |
| XAIDeadSpawner_0 | (-9570.0, -3170.0, 11373.0) | none | DLCA_Arc_Melee.DLCA_Melee_Pawn | - | Combat_Short_F_T2 |
| XAIDeadSpawner_1 | (-9091.0, -3248.0, 11277.3) | 1 | DLCA_Arc_Melee.DLCA_Melee_Pawn | - | Combat_Short_F_T2 |
| XAIDeadSpawner_2 | (-9404.0, -3541.0, 11277.4) | 1 | DLCA_Arc_Melee.DLCA_Melee_Pawn | - | Combat_Short_F_T2 |

The dead spawners use Gen_DeathPoses, SirenPriority 10 and bCanBeReapedByCorpseManager False. All 8 wave-10 spawners have `bForceSpawn=True` and Faction `'Founders - Assasins'`.

**Per-wave Kismet.** All paths below are in `DLCA_ZEP_Game.TheWorld.PersistentLevel.Main_Sequence`. Each wave has a sub-sequence `Wave01`..`Wave15`.

*Pattern for waves 1-9 and 11-15:*
- `WaveNN:'AutoIn0'` → `SeqEvent_SequenceActivated` → `XSeqAct_SpawnAI_n` (directory + collection + Scenario named var `ZEPScenario`) + `XSeqAct_JumpScenarioToEntry_n` (ScenarioEntryName=`WaveNN`).
- SpawnAI 'Finished' → `XSeqAct_ActivateRemoteEvent_45` `UpdateEnemyCount`. Wave01 instead uses `_39` `AISpawned` → `_0` `SetNeutralForFlyIn`; Wave02 uses `_44`.
- `XSeqAct_AITacticPattern_1` (TacticName=`WaveNN`) 'AI Killed by anything' → `XSeqAct_CountObjects_0` (`XSeqVar_ScenarioAIs` of `XAIScenarioActor_0`) → `SeqCond_CompareInt_0` (<= 2) → `XSeqAct_JumpScenarioToEntry_0`. That is the rush entry: "When there are 2 left, all in the 'All' tactical group rush the player".

*Per-wave extras:*
- Wave05: `SpawnAI_5` LastSpawnedAI=`HandymanWave5` → `XSeqAct_SoftMoveAI_1` to `XMarker_2`.
- Wave07: `SpawnAI_7` 'Out' → `PatternContainerLoader_0`.
- Wave11: `ForceCorpsePurge_1`.
- Wave15:
  - `CountObjects_0` with LabelsToFilter=[Handyman] (<= 1) → `XSeqAct_AITacticControl_0`:1 (tactic Wave15 / group HandymanHighGround).
  - `CountObjects_1` (<= 1) → the rush entry.
- Wave10:
  - `SeqEvent_SequenceActivated_9` → `JumpScenarioToEntry_10` `Wave10`, `XSeqAct_ActivateRemoteEvent_0` `SpawnDeadGuys`, `PatternContainerLoader_1`, `XSeqAct_SpawnAI_2` and `ForceCorpsePurge_1`.
  - `Wave10.XSeqEvent_RemoteEvent_5` `SpawnDeadGuys` → `Wave10.XSeqAct_SpawnAI_1` (dead spawners).
  - `SpawnAI_2` 'Finished' → `_46` `UpdateEnemyCount`.
  - At top level, `XSeqEvent_PatternMatched_0` (ContainerRef `Arc_SEmporia.UnDeadSpawned`) → `SeqAct_ModifyObjectList_0` (list `UnDead`) → `XSeqAct_AddPawnsToScenario_1` (`XAIScenarioActor_0`) → `UpdateEnemyCount`.
- At top level, `XSeqAct_AITacticPattern_2` 'AI Killed by anything' → `UpdateEnemyCount`.

*Who starts each sub-sequence:*
- Wave01: `PrefabSequence_0` 'scenario activated'.
- Wave02..14: `XSeqEvent_RemoteEvent` `StartWaveNN` → `WaveNN:'AutoIn0'`. These are RemoteEvent_4 (02), 19 (03), 20 .. 30 (04 .. 14).
- Wave15: `XSeqEvent_RemoteEvent_31` `StartWave15` → `SeqAct_Toggle_15` → `SeqAct_Delay_0` (0.5 s) → `Wave15:'AutoIn0'`. `XSeqEvent_RemoteEvent_3` `StartWave15` → `Toggle_1` + `PatternContainerLoader_2`.
- Extra `StartWaveNN` receivers drive `SeqAct_Toggle_N`, the Blue Ribbon challenge events: each toggle enables that wave's `ChallengeComplete` receiver (bEnabled False by default) and runs an `XSeqAct_InstancePattern_N` (e.g. `StartWave02` → `XSeqEvent_RemoteEvent_32` → `SeqAct_Toggle_6` → `XSeqAct_InstancePattern_6`, toggling `XSeqEvent_RemoteEvent_33` `ChallengeComplete`).
*Debug console events:* `ZPSpawnWave1` → `PrefabSequence_0:'Activate_Scenario'`; `ZPSpawnWave2/3/4` → `Wave02/03/04:'AutoIn0'`. `DLCA_ZEP_P` adds console events `set1`..`set15` (set CurrentWave) and `Loadout`.

**Scenario actor.** `DLCA_ZEP_Game.TheWorld.PersistentLevel.XAIScenarioActor_0` sits at (-9626, -3459, 11242) and has 17 ScenarioTactics:
- `EveryoneInTheMiddle_copy_1` ('Get to the center', `XAISpatialRestriction_0`).
- `Wave01`..`Wave15`. Their TacticalGroups are Base / Right / Left / ZepCenter / ZepBow / ZepStern / ZepBirdsnest, with matching PawnLabelNames and patrol paths:
  - `DLCA_ZEP_Game` `XAIPatrolPath_0/1/2`
  - `DCLA_ZEP_Tear_Ship` `XAIPatrolPath_0/2/3`
  - `DLCA_ZEP_Tear_Ext` `XAIPatrolPath_4`
- Wave05 adds a `Handyman` group (PatrolPath_2) and `Tactical_Group_1`.
- Wave15 adds `HandymanHighGround` (PawnArchetypeRef DLCA_Handyman_Pawn, LimitedOccupancy True, MaxOccupancy 1).
- The rush entry has groups All (Role `Arc_XAIRoles.Flusher`), Sniper, RPG, Flak, Handyman and MOC.

**Global life cycle** (top level of `DLCA_ZEP_Game` Main_Sequence unless noted):

*Wave 1 start:*
1. `DLCA_ZEP_IntroCam_Nar` `XSeqAct_ActivateRemoteEvent_5` `StartWave1` → `XSeqEvent_RemoteEvent_6` → `XSeqAct_ActivateRemoteEvent_5` `LaunchFirstTimeWave`. `StartWave1` is sent when the loading screen closes, on the first-time path too (see 2e, Wave 1 step 1), so wave 1 spawns during the intro fly-by.
2. `XSeqEvent_RemoteEvent_5` → `SeqAct_SetInt_0` (CurrentWave=1) → `XSeqAct_ActivateRemoteEvent_4` `ZEP_SetModifiers` → `_1` `StartZEPWave1`.
3. `XSeqEvent_RemoteEvent_52` → `PrefabSequence_0:'Activate_Scenario'` + `XSeqAct_DLCA_UpdateEnemiesLeft_1`:1 (ShowEnemiesLeftWidget).

*PrefabSequence_0:*
- `IsScenarioActive_3` No → `HasScenarioBeenSaved_2` → No: `XSeqAct_ActivateScenario_3`; Yes: `RestoreScenario_2`.
- Output 'scenario activated' → `Wave01`.

*Counting:*
1. `UpdateEnemyCount` → `XSeqEvent_RemoteEvent_61` → `XSeqAct_CountObjects_1` (`XSeqVar_ScenarioAIs_2`; Count → `SeqVar_Int_13` 'iAliveScenarioGoons').
2. → `XSeqAct_DLCA_UpdateEnemiesLeft_0`:0 (SetEnemiesLeft; 'Number of Enemies' = iAliveScenarioGoons) → 'Set Enemies Left Complete' → `XSeqAct_ActivateRemoteEvent_42` `CountedAndRefreshed`.
3. `XSeqEvent_RemoteEvent_68` branches:
   - `SeqCond_CompareInt_2` (== 0) → `XSeqAct_ActivateRemoteEvent_23` **`WaveComplete`** (→ `_2` `UnloadUneededPAckages`) + `SeqAct_Gate_2` → `CompareInt_3` (CurrentWave == 1 → `_73` `ModalScore`).
   - `SeqCond_CompareInt_14` (== 1) → `_19` `StartFinalAICallout`.

*Wave end:*
- `WaveComplete` is received by `DLCA_ZEP_Armory_Item` `XSeqEvent_RemoteEvent_3` → `SeqAct_Switch_1` (CurrentWave): Links 1-14 → a `SetWave` sender each (`XSeqAct_ActivateRemoteEvent_1`, `_19`, `_4`, `_5`, `_6`, `_9`, `_10` .. `_16`, `_8`), each followed by a `SeqAct_Gate`; Link 15 → `XSeqAct_ActivateRemoteEvent_0` `'Achievement - ZEP Waves Complete'` (the win screen, Key answer 11; no `SetWave`). Also by `DLCA_ZEP_IntroBarge` `XSeqEvent_RemoteEvent_3`, and by `Sequence_6.XSeqEvent_RemoteEvent_3` (bEnabled False until toggled).
- `SetWave` → `XSeqEvent_RemoteEvent_2` → `SeqAct_AddInt_0` (CurrentWave += 1) → `XSeqAct_ActivateRemoteEvent_3` `InterstitialRoom` → the armory (see 2e).

*Difficulty per wave* (`Sequence_2`):
- `ZEP_SetModifiers` → `Sequence_2.XSeqEvent_RemoteEvent_64` → `Sequence_2.SeqAct_Switch_1` (CurrentWave) → `XSeqAct_ModifyWorldAILevel_*` (WorldAILevelToSet) → `XSeqAct_ChangeIntensity_*` (IntensityLevel `Challenge_WaveNN`).
- WorldAILevel for waves 1..15: 1, 6, 11, 16, 21, 26, 31, 36, 41, 46, 51, 56, 61, 66, 73.
- `Sequence_2` also holds `TWN_SetModifiers` / `BW_SetModifiers` / `EMP_SetModifiers` for the other arenas.

How found:
- `pkg.py props DLCA_ZEP_P.xxx 'DLCA_Arc_ZEP_SpawnDirectories|DLCA_Arc_XAISpawnGroups'`
- `pkg.py actors DCLA_ZEP_WaveN.xxx`
- `pkg.py kismet DLCA_ZEP_Game.xxx` (`waves_kismet_summary.txt`, `top_game_k.txt`)
- `pkg.py props ... XAIScenarioActor_0` (`scenario.txt`)
- the export index (pawn class, column 3)

### BW waves (2c)

**Spawn mechanism.** Ops: `DLCA_BW_Game.TheWorld.PersistentLevel.Main_Sequence.XSeqAct_SpawnAI_N`.
- Each op has SpawnDirectory=`DLCA_Arc_BW_SpawnDirectories.<dir>` and SpawnerCollection=`<name>`, plus Scenario `DLCA_BW_Game.TheWorld.PersistentLevel.XAIScenarioActor_1` at (9296, 7747, 3438).
- Each XAISpawnDirectory has one TierSpawnGroups entry 'SinglePlayerTier' listing XAISpawnGroups. These are cooked into DLCA_BW_P.xxx, export idx 56735-56757.
- Each collection's spawner count equals its directory's group count, and the group filters match one-for-one (checked for all 23 pairs). So **count per archetype = number of spawners** (high confidence).
- XSeqAct_SpawnAI queues spawns (transient AIsAwaitingSpawn, DelayBetweenSpawns). So not every pawn has to appear at the same instant (inferred).

**Spawn groups → pawn archetype.** Group paths are `DLCA_Arc_XAISpawnGroups.DLCA_F_<X>_Group`, each with one GroupAIs entry, cooked into DLCA_BW_P idx 56758-56769. The archetype path is what a pawn's ObjectArchetype reads at run time. Every archetype is class XHuman. Groups used in BW (`<X>`): MachineGunner, RPG, Shotgun, Patriot, DevilsKiss, MOC, Flak, HandCannon, Melee, Sniper, Handyman, Pistol. (editor: the archetype and parent archetype of every group are in "Enemy archetypes, spawn groups and directories (all arenas)", tables 1 and 2; this arena's copy of that table was merged there after checking that every row matches.)

**Compact wave table.**
- Spawner kind is always XAIGroupSpawner via XSeqAct_SpawnAI.
- "sec" = FWIT section index of the spawners (see 2d-i).
- Arrival: all enemies simply appear at their spawners. Spawners on a barge move with it, because their positions are local to the barge's section.

| Wave | Archetypes x count (directory → collection, SpawnAI op) | Spawner sections | Arrival / staging |
|---|---|---|---|
| 1 | MG x3, RPG x2, Shotgun x2 = 7 (DLCA_BW_Wave01 → Wave_01, SpawnAI_0) | 0 (world) | 3 shotgunners soft-move on the DLCA_BW_SL skyline (`XTBarSplineActor_1`) to DLCA_BW_SL XMarker_0/1/6. Gunners soft-move to Game XMarker_18/8. Balloon_A turret (`XTurret_0`) is activated. |
| 2 | MG x3, Patriot x1, DevilsKiss x1 (Wave02 → Wave_02, SpawnAI_2), then at ≤3 left MG x3, MOC x1 (Wave02B → Wave_02B, SpawnAI_3) = 9 | 1 (Barge_C), 4 (Geo2); 2B on 3 (Barge_B) | Barge C flies in (`SeqAct_Interp_2` 'bargeC'). Geo2 drops 975 (`Interp_5`). 2B spawns and then `SeqAct_JoinFloatingSection_0` (weak:XFloatingSection_6). Barge B flies in (`Interp_3` 'brgb'). |
| 3 | DevilsKiss x4 (Wave03, SpawnAI_5), then at ≤1 left DevilsKiss x2 (Wave03B, SpawnAI_1) = 6 | 0, 4 | appear; skyline `XTBarSplineActor_6` toggled off; tears 0/1/4 removed |
| 4 | MG x3, Flak x2, HandCannon x2 (Wave04, SpawnAI_7), then at ≤4 left MG x2, Melee x2 (Wave04B, SpawnAI_4) = 11 | 4 (Geo2) | Geo2 moves (`Interp_15`) → 'Geo2Arrived' → tactic Wave4Deploy; AllFlush at ≤2 |
| 5 | Sniper x3 (Wave05, SpawnAI_12); after the first kill Melee x3, either Wave05B (SpawnAI_10, world) or Wave05C (SpawnAI_6, sec 4) = 6 | 0; 4 | Choice via `SeqEvent_Touch_0` on `XTriggerVolume_1`: Touched → 05C, Empty → 05B |
| 6 | Handyman x1 (Wave06, SpawnAI_8) = 1 | 4 | soft-moves to Game XMarker_6, XMarker_4, XMarker_12 (`XSeqAct_SoftMoveAI_5/6/7`). DLCA_BW_TurretBall_1's own Kismet removes its tear group 9 (`XSeqAct_SubstantiateObject_25`, on StartWave06/07/11/14/15). DLCA_BW_Game `SubstantiateObject_16` removes Game tear groups 2, 3, 0. [verifier: soft-move list and removal ops added] |
| 7 | RPG x1, MG x2, Melee x2 (Wave07, SpawnAI_11), then at ≤2 left Patriot x1, MG x3, Melee x2 (Wave07B, SpawnAI_14) = 11 | 2 (Barge_A); 8 (Barge_2) | Barge A flies in (`Interp_16` 'brga', on 'SpawnWave7'), then Barge 2 (`Interp_10` 'brg', on 'SpawnWave7B'). Armory `DLCA_PurchaseRes_Seq` RE_70 StartWave07 → `SeqAct_SetBool_10` 'bw_wave_7-11-12-15' (also set on StartWave11/12/15) → `SeqAct_WaitForLevelsVisible_4` [DLCA_BW_Barge_1] → `SeqCond_CompareBool_5` TRUE → ARE_39 'Res_Station_Purchased_BW'. DLCA_BW_Barge_1 holds `XResurrectionStation_3`. [verifier fix: the claim that "XResurrectionStation_2 is toggled on" was not supported. XResurrectionStation_2 is in Armory_Game and is toggled by `DLCA_PurchaseRes_Seq.SeqAct_Toggle_0` on load / 'Res_Station_Used_Default_Turn_On'.] |
| 8 | Flak x1, Shotgun x3, MG x2 (Wave08, SpawnAI_15) = 6 | 9 (Barge_3) | Barge 3 (`Interp_14`) → 'Brg3Arrived' → loop `Interp_7`; Flak (label Wave8Flak) soft-moves to Barge_3 XMarker_20 on 'Wave8SoftMoves'; Barge_3 `XTurret_1` on ('Brg3TurretOn', `XSeqAct_ModifyTurret_0`). The wave also needs that turret destroyed: `SeqEvent_Destroyed_1` (Originator XTurret_1) → ARE_4 'Brg3Destroyed' → `SeqAct_Switch_3` (see the end-chain table). |
| 9 | Patriot x2, MG x5, MOC x1 (Wave09, SpawnAI_23) = 8 | 0 | appear; AllFlush at ≤2 |
| 10 | Flak x2, Shotgun x3, MG x3 (Wave10 → Wave10, SpawnAI_17) = 8 | 4 (x5), 3 (x2), 1 (x1) | appear on Geo2 / Barge B / Barge C |
| 11 | MG x5, Shotgun x2, Patriot x1 (Wave11 → Wave_11_a, SpawnAI_20) = 8 | 10 (Barge_4), 11 (Barge_5) | RE_98 'Wave11Ready' → `SeqAct_Delay_16` (2 s) → `Interp_6` brings Barge 4 + 5 (vars 'brg4' = XFloatingSection_14, 'brg5' = XFloatingSection_16) → Wave11_Deploy1 (`JumpScenarioToEntry_26`, via 'Wave11Deploy'); AllFlush at ≤2 (`CountObjects_19`/`CompareInt_19`) |
| 12 | MG x5, Shotgun x2, Sniper x1 (Wave12 → Wave_12_a, SpawnAI_18) = 8 | 2 (Barge_A), 7 (Barge_1) | appear; Wave12_Deploy2 at ≤3 |
| 13 | MG x4, Flak x1, Melee x2 (Wave13 → Wave_13_a, SpawnAI_19) = 7 | 0 | appear; Wave13_Deploy2 at ≤3 |
| 14 | Pistol x4 (Founders), Handyman x1 (Wave14 → Wave_14_a, SpawnAI_13) = 5 | 0 | Handyman soft-moves to Game XMarker_4 and XMarker_2 (`XSeqAct_SoftMoveAI_2/3/4`) |
| 15 | MG x3, HandCannon x1, RPG x1 (Wave15 → Wave_15_a, SpawnAI_21); MG, HandCannon, RPG (Wave15B → Wave_15_b, SpawnAI_22); MG x1, HandCannon x2, Shotgun x1 (Wave15C → Wave_15_c, SpawnAI_9) = 12 | 10, 11; 12 (Zep) | Zeppelin `Interp_13` 'zep'. 15B on `SeqEvent_Touch_1` (`XTriggerVolume_2`). 15C on DLCA_BW_Zep `SeqEvent_Touch_3` (`XTriggerVolume_3`) after `XSeqAct_DespawnAI_1` [Wave15GunnerB, Wave15RPG, Wave15GunnerA]. |

Wave 15 note: 15C first despawns three labelled 15A/15B pawns, so the "enemies left" counter can differ from live pawns (inferred).

How found:
- `pkg.py props DLCA_BW_P.xxx "DLCA_BW_Wave"` and `"DLCA_F_.*_Group$"`.
- `pkg.py actors DLCA_BW_Game.xxx XAIGroupSpawner` (scratch: sp_table.txt, spawndirs.txt, spawngroups.txt).
- exports_index.tsv for archetype classes.
- `pkg.py kismet` plus the helper wsum.py (scratch: wsum_all.txt).

**Enemies-left counter (DLCA_BW_Game Main_Sequence):**
- Each StartWaveNN → `SeqAct_SetInt` iNumOfWaveGoons = N (table in Key answers) → ARE 'ResetTheKillCounter'.
- RE_50 'ResetTheKillCounter' → `XSeqAct_DLCA_UpdateEnemiesLeft_2` input 0 SetEnemiesLeft ("Number of Enemies" = $iNumOfWaveGoons).
- `XSeqEvent_PatternMatched_0` (ContainerRef weak:DLCA_Arc_XPatterns.DLCA_AIDied) → `SeqAct_SubtractInt_1` (iNumOfWaveGoons -= 1) → UpdateEnemiesLeft_2 input 0.
- `SeqCond_CompareInt_14` 'ValueA == B' (ValueB = 1, i.e. one enemy left) → ARE_19 'StartFinalAICallout' (+ `SeqAct_Log_1`).

**Wave start receivers and wave-end chains.**
- All ops are in `DLCA_BW_Game.TheWorld.PersistentLevel.Main_Sequence`; RE = XSeqEvent_RemoteEvent.
- Each gate In is fed by the named `XSeqAct_AITacticPattern_N` output 'AI Killed by anything'. The gate is opened (input 1) by the op in the "opened by" note; before that, kills are ignored.
- The CompareInt output used is 'ValueA <= ValueB' with ValueB = 0. It goes through a second Gate before the Delay.
- After the CompareInt: SeqAct_Delay 0.1 → ARE 'WaveComplete'.

| Wave | StartWaveNN receiver (spawn) | End: Gate ← AITacticPattern | CountObjects / CompareInt |
|---|---|---|---|
| 1 | RE_44 (SpawnAI_0); RE_4 opens Gate_4 | Gate_4 ← _4 (opened by RE_4 StartWave01) | CountObjects_3 / CompareInt_3 (→ also 'wave1complete') |
| 2 | RE_26 (SpawnAI_2); RE_18 opens Gate_5 (2B count) | Gate_8 ← _8 (opened by RE_180 'Wave2BSpawned') | _5 / _5 |
| 3 | RE_145 | Gate_1 ← _5 (opened by SpawnAI_1 Finished) | _2 / _2 |
| 4 | RE_15 | Gate_34 ← _20 (opened by SpawnAI_4 Finished) | _8 / _8 |
| 5 | RE_77 | Gate_28 ← _17 (opened by RE_68 'Wave5BSpawned') | _12 / _12 |
| 6 | RE_151 | Gate_11 ← _9 (opened by SpawnAI_8 Finished; first kill ends it: Gate_11 → Gate_20 → Delay_26 → ARE_35 WaveComplete → ARE_64 'Wave6Complete') | none |
| 7 | RE_9 | Gate_43 ← _23 (opened by SpawnAI_14 Finished) | _14 / _25 |
| 8 | RE_153 | Gate_44 ← _24 (opened by SpawnAI_15 Finished) | _15 / _15 → Gate_45 → `SeqAct_Switch_3` (LinkCount 2; also fed by RE_90 'Brg3Destroyed') Link 2 → Delay_28 → ARE_41 WaveComplete → ARE_66 'Wave8Complete'. Needs all dead **and** Barge_3's turret destroyed (inferred from stock Switch auto-increment). [verifier: added] |
| 9 | RE_154 | Gate_2 ← _7 (opened by SpawnAI_23 Finished) | _0 / _0 |
| 10 | RE_114 | Gate_51 ← _30 (opened by SpawnAI_17 Finished) | _18 / _18 |
| 11 | RE_156 | Gate_57 ← _33 (opened by RE_100 'Wave11Ready') | _20 / _20 |
| 12 | RE_165 | Gate_49 ← _29 (opened by RE_99 'Wave12Ready', sent on SpawnAI_18 Finished) | _17 / _17 |
| 13 | RE_158 (spawn), RE_115 (end) | Gate_66 ← _41 (opened by RE_115 StartWave13) | _23 / _23 |
| 14 | RE_159 | Gate_72 ← _42 (opened by SpawnAI_13 Finished) | _24 / _24 (+ '14Complete') |
| 15 | RE_168 | Gate_38 ← _28 (opened by RE_125 'Wave15CSpawned') | CountObjects_13 / CompareInt_13 → Gate_37 → ARE_85 'Wave15Wiped' → RE_126 → `SeqAct_Switch_4` (also fed by RE_81 'PlayerLeftZep', sent from DLCA_BW_Zep `SeqEvent_Touch_5` UnTouched through Gate_18, which 'zeppelinDestroyed' opens) → Link 2 → Gate_26 → Delay_35 0.1 → ARE_56 WaveComplete (+ 'Achievement - BW Waves Complete'). [verifier: Gate_38/_28 and CompareInt_13 added] |

- Mid-wave triggers use the same pattern (a Gate, then CountObjects ≤ k, then an ARE or a tactic jump), or the first kill. Each is listed as (count gate, opened by) → CompareInt → result:
  - (`Gate_5`, StartWave02) → `CompareInt_4` ≤3 → ARE_12 'Wave2B'.
  - (`Gate_15`, SpawnAI_5 Finished) → `CompareInt_7` ≤1 → ARE_21 'SpawnWave3B'.
  - (`Gate_22`, SpawnAI_7) → `CompareInt_10` ≤4 → ARE_28 'SpawnWave4B'.
  - (`Gate_35`, SpawnAI_11) → `CompareInt_11` ≤2 → ARE_34 'SpawnWave7B'.
  - Wave5_oneDead.
  - Tactic jumps:
    - wave 4 AllFlush: `Gate_34` → `CompareInt_6` ≤2 → `JumpScenarioToEntry_5`.
    - wave 7 Wave7Deploy_B_PatFree: `Gate_12` ('Wave7BIn') → `CompareInt_9` ≤3 → `JST_17`.
    - wave 9 AllFlush: `Gate_47` → `CompareInt_16` ≤2 → `Gate_46` → `JST_23`. `Gate_46` input 2 (Close, stock order) is fed by StartWave10.
    - wave 11 AllFlush: `Gate_55` → `CompareInt_19` ≤2 → `JST_21`.
    - wave 12 Wave12_Deploy2: `Gate_59` → `CompareInt_21` ≤3 → `JST_25`.
    - wave 13 Wave13_Deploy2: `Gate_62` → `CompareInt_22` ≤3 → `JST_29`.
  - [verifier: event-name case fixed; thresholds and ops added]
- Other per-wave events seen: 'wave1complete', 'wave2complete', 'wave3complete', 'wave4complete', 'Wave5Complete', 'Wave6Complete', 'Wave7Complete', 'Wave8Complete', 'Wave11Complete', 'Wave12Complete', 'Wave13Complete', '14Complete', 'Last Wave Complete'; wave 15 also sends 'Achievement - BW Waves Complete' (not needed for co-op).

**Scenario tactics.** `DLCA_BW_Game.TheWorld.PersistentLevel.XAIScenarioActor_1` ScenarioTactics (36 entries), switched by `XSeqAct_JumpScenarioToEntry`:
- Waves 1-2: Wave1Default, Wave1Deploy, Wave2Default, Wave2Aggro, Wave2BargeBArrived.
- Waves 3-5: Wave3, Wave3_flush, Wave4Default, Wave4Deploy, Wave5, Wave5_oneDead.
- Waves 6-8: Wave6Free, Wave6_BackOff1, Wave6_BackOff2, Wave7Default, Wave7Deploy, Wave7Deploy_B, Wave7Deploy_B_PatFree, Wave8Default, Wave8Deploy.
- Shared: AllFlush.
- Waves 9-12: Wave10_Default, Wave9_Default, Wave11_Default, Wave11_Deploy1, Wave11_Deploy2, Wave12_Default, Wave12_Deploy1, Wave12_Deploy2.
- Waves 13-15: Wave13_Default, Wave13_Deploy1, Wave13_Deploy2, Wave14_Default, Wave14_Fallback1, Wave14_Fallback2, Wave15Default.

**Blue Ribbon challenges** (DLCA_BW_Game2): XSeqAct_InstancePattern ops over DLCA_Arc_XPatterns.BlueRibbonChallenges_BW*. They run per wave through `SeqAct_Switch_3` (Index CurrentWave). Not needed for co-op spawning.

The full spawner list (116 rows, with labels and positions) is in the appendix at the end.

#### All BW spawners (XAIGroupSpawner; the BW section's appendix)

- Paths are `<Level>.TheWorld.PersistentLevel.<Spawner>`.
- Group = `DLCA_Arc_XAISpawnGroups.DLCA_F_<Group>_Group`.
- Appearance = `Arc_XAIAppearanceOverrides.AIAppearance_<Appearance>`.
- Location is XPrivateLocalLocation, local to the section (FWIT index; FS_n = DLCA_BW_Game XFloatingSection_n, matched through SpawnFloatingSectionGuid).
- Yaw: 65536 = 360 degrees.
- All 116 spawners have bForceSpawn True. [verifier fix: the earlier text said "the 3 DLCA_BW_Zep spawners"]

| Collection | Level | Spawner | Group | PawnLabels | Appearance | Faction | XPrivateLocalLocation | Section idx (FS) | Yaw |
|---|---|---|---|---|---|---|---|---|---|
| Wave_01 | DLCA_BW_Game | XAIGroupSpawner_0 | MachineGunner | Wave1Shotgunner, Wave1ShotgunnerC | Combat_Med_F_T2 | Vox Populi | (9520.1, 7477.0, 3224.1) | 0 (world) | -224 |
| Wave_01 | DLCA_BW_Game | XAIGroupSpawner_1 | RPG | Wave1Gunner, Wave1GunnerB | Combat_Exp_F_T2 | Vox Populi | (13433.1, 11361.0, 3224.1) | 0 (world) | -71744 |
| Wave_01 | DLCA_BW_Game | XAIGroupSpawner_2 | RPG | Wave1DK | Combat_Exp_F_T2 | Vox Populi | (13069.1, 10580.0, 3224.1) | 0 (world) | -110336 |
| Wave_01 | DLCA_BW_Game | XAIGroupSpawner_9 | MachineGunner | Wave1GunnerSide, Wave1GunnerC | Combat_Med_F_T3 | Vox Populi | (12986.6, 11092.6, 3224.1) | 0 (world) | -71776 |
| Wave_01 | DLCA_BW_Game | XAIGroupSpawner_11 | Shotgun | Wave1Shotgunner, Wave1ShotgunnerA | Combat_Short_F | Vox Populi | (10001.1, 7519.0, 3224.1) | 0 (world) | -32736 |
| Wave_01 | DLCA_BW_Game | XAIGroupSpawner_12 | Shotgun | Wave1Shotgunner, Wave1ShotgunnerB | Combat_Short_F | Vox Populi | (9737.1, 7273.0, 3224.1) | 0 (world) | 10784 |
| Wave_01 | DLCA_BW_Game | XAIGroupSpawner_35 | MachineGunner | Wave1Gunner, Wave1GunnerA | Combat_Med_F_T3 | Vox Populi | (10594.1, 7914.0, 3224.1) | 0 (world) | -32736 |
| Wave_02 | DLCA_BW_Game | XAIGroupSpawner_4 | DevilsKiss | Wave2DK | DevilsKissBeta_F | Vox Populi | (17623.1, 1227.0, 1776.1) | 1 (FS_4) | -110336 |
| Wave_02 | DLCA_BW_Game | XAIGroupSpawner_6 | MachineGunner | Wave2Gunner, Wave2GunnerB | Combat_Med_F_T2 | Vox Populi | (17015.1, 1558.0, 1776.1) | 1 (FS_4) | -110336 |
| Wave_02 | DLCA_BW_Game | XAIGroupSpawner_7 | MachineGunner | Wave2Gunner, Wave2GunnerA | Combat_Med_F_T2 | Vox Populi | (16387.1, 1558.0, 1776.1) | 1 (FS_4) | -110336 |
| Wave_02 | DLCA_BW_Game | XAIGroupSpawner_68 | Patriot | Wave2Pat | Patriot | Vox Populi | (18151.1, 4647.0, 1720.1) | 4 (FS_0) | -110336 |
| Wave_02 | DLCA_BW_Game | XAIGroupSpawner_130 | MachineGunner | Wave2Gunner, Wave2GunnerC | Combat_Med_F_T2 | Vox Populi | (17555.1, 805.0, 1776.1) | 1 (FS_4) | -110336 |
| Wave_02B | DLCA_BW_Game | XAIGroupSpawner_8 | MachineGunner | Wave2BGunnerAlt, Wave2BGunnerA, BargeB | Combat_Med_F_T2 | Vox Populi | (16915.1, 6342.0, 927.1) | 3 (FS_6) | -110336 |
| Wave_02B | DLCA_BW_Game | XAIGroupSpawner_13 | MachineGunner | Wave2BGunner, Wave2BGunnerC, BargeB | Combat_Med_F_T2 | Vox Populi | (15931.1, 5042.0, 927.1) | 3 (FS_6) | -110336 |
| Wave_02B | DLCA_BW_Game | XAIGroupSpawner_14 | MachineGunner | Wave2BGunner, Wave2BGunnerB, BargeB | Combat_Med_F_T2 | Vox Populi | (15931.1, 5419.0, 927.1) | 3 (FS_6) | -110336 |
| Wave_02B | DLCA_BW_Game | XAIGroupSpawner_15 | MOC | Wave2MOC, BargeB | MoC | Vox Populi | (17180.1, 5986.0, 927.1) | 3 (FS_6) | -110336 |
| Wave_03 | DLCA_BW_Game | XAIGroupSpawner_16 | DevilsKiss | Wave3MOC, Wave3MOCA | DevilsKissBeta_F | Vox Populi | (13202.1, 4774.0, 1890.6) | 0 (world) | -110336 |
| Wave_03 | DLCA_BW_Game | XAIGroupSpawner_19 | DevilsKiss | Wave3MOC, Wave3MOCC | DevilsKissBeta_F | Vox Populi | (15942.1, 5839.0, -119.9) | 0 (world) | -110336 |
| Wave_03 | DLCA_BW_Game | XAIGroupSpawner_21 | DevilsKiss | Wave3MOC, Wave3MOCD | DevilsKissBeta_F | Vox Populi | (18379.1, 4835.0, 1720.1) | 4 (FS_0) | -110336 |
| Wave_03 | DLCA_BW_Game | XAIGroupSpawner_91 | DevilsKiss | Wave3MOC, Wave3MOCB | DevilsKissBeta_F | Vox Populi | (11695.1, 1402.0, 274.3) | 0 (world) | -110336 |
| Wave_03B | DLCA_BW_Game | XAIGroupSpawner_18 | DevilsKiss | Wave3MOC | DevilsKissBeta_F | Vox Populi | (14727.0, 9634.6, 465.1) | 0 (world) | -144128 |
| Wave_03B | DLCA_BW_Game | XAIGroupSpawner_20 | DevilsKiss | Wave3MOC | DevilsKissBeta_F | Vox Populi | (13779.0, 10489.3, 465.1) | 0 (world) | -144128 |
| Wave_04 | DLCA_BW_Game | XAIGroupSpawner_5 | MachineGunner | Wave4, Wave4Gunner | Combat_Med_F_T3 | Vox Populi | (19749.1, 4705.0, 1720.1) | 4 (FS_0) | -97184 |
| Wave_04 | DLCA_BW_Game | XAIGroupSpawner_22 | Flak | Wave4, Wave4Flak, Wave4FlakB | Combat_Exp_F_T3 | Vox Populi | (19067.1, 4835.0, 1720.1) | 4 (FS_0) | -97184 |
| Wave_04 | DLCA_BW_Game | XAIGroupSpawner_23 | Flak | Wave4, Wave4Flak, Wave4FlakA | Combat_Exp_F_T3 | Vox Populi | (19541.1, 2400.0, 1720.1) | 4 (FS_0) | -97184 |
| Wave_04 | DLCA_BW_Game | XAIGroupSpawner_24 | MachineGunner | Wave4, Wave4Gunner | Combat_Med_F_T3 | Vox Populi | (19900.1, 2711.0, 1720.1) | 4 (FS_0) | -97184 |
| Wave_04 | DLCA_BW_Game | XAIGroupSpawner_25 | HandCannon | Wave4, Wave4HC | Combat_HC_F | Vox Populi | (20365.1, 4104.0, 1720.1) | 4 (FS_0) | -97184 |
| Wave_04 | DLCA_BW_Game | XAIGroupSpawner_27 | HandCannon | Wave4, Wave4HC | Combat_HC_F | Vox Populi | (20365.1, 3151.0, 1720.1) | 4 (FS_0) | -97184 |
| Wave_04 | DLCA_BW_Game | XAIGroupSpawner_28 | MachineGunner | Wave4, Wave4Gunner | Combat_Med_F_T3 | Vox Populi | (20188.1, 3704.0, 1720.1) | 4 (FS_0) | -97184 |
| Wave_04B | DLCA_BW_Game | XAIGroupSpawner_29 | Melee | Wave4, Wave4HC | Combat_Short_F_T3 | Vox Populi | (20397.1, 3886.0, 1720.1) | 4 (FS_0) | -97184 |
| Wave_04B | DLCA_BW_Game | XAIGroupSpawner_30 | MachineGunner | Wave4, Wave4Gunner | Combat_Med_F_T3 | Vox Populi | (20063.1, 3389.0, 1720.1) | 4 (FS_0) | -97184 |
| Wave_04B | DLCA_BW_Game | XAIGroupSpawner_31 | Melee | Wave4, Wave4HC | Combat_Short_F_T3 | Vox Populi | (20397.1, 3518.0, 1720.1) | 4 (FS_0) | -97184 |
| Wave_04B | DLCA_BW_Game | XAIGroupSpawner_42 | MachineGunner | Wave4, Wave4Gunner | Combat_Med_F_T3 | Vox Populi | (20063.1, 4036.0, 1720.1) | 4 (FS_0) | -97184 |
| Wave_05 | DLCA_BW_Game | XAIGroupSpawner_17 | Sniper | Wave5, Wave5C | Combat_Long_F | Vox Populi | (13392.1, 10940.0, 3224.1) | 0 (world) | -67232 |
| Wave_05 | DLCA_BW_Game | XAIGroupSpawner_33 | Sniper | Wave5, Wave5A | Combat_Long_F | Vox Populi | (8988.1, 278.0, 274.3) | 0 (world) | -81664 |
| Wave_05 | DLCA_BW_Game | XAIGroupSpawner_41 | Sniper | Wave5, Wave5B | Combat_Long_F | Vox Populi | (9060.1, 278.0, 3327.1) | 0 (world) | -81664 |
| Wave_05B | DLCA_BW_Game | XAIGroupSpawner_38 | Melee | Wave5Melee | Combat_Short_F | Vox Populi | (11280.1, 8725.0, 3224.1) | 0 (world) | -32736 |
| Wave_05B | DLCA_BW_Game | XAIGroupSpawner_39 | Melee | Wave5Melee | Combat_Short_F | Vox Populi | (11686.1, 8962.0, 3224.1) | 0 (world) | -32736 |
| Wave_05B | DLCA_BW_Game | XAIGroupSpawner_40 | Melee | Wave5Melee | Combat_Short_F | Vox Populi | (11687.1, 9323.0, 3224.1) | 0 (world) | -32736 |
| Wave_05C | DLCA_BW_Game | XAIGroupSpawner_10 | Melee | Wave5Melee | Combat_Short_F | Vox Populi | (20411.1, 3779.0, 1720.1) | 4 (FS_0) | -32736 |
| Wave_05C | DLCA_BW_Game | XAIGroupSpawner_36 | Melee | Wave5Melee | Combat_Short_F | Vox Populi | (20004.1, 3181.0, 1720.1) | 4 (FS_0) | -32736 |
| Wave_05C | DLCA_BW_Game | XAIGroupSpawner_37 | Melee | Wave5Melee | Combat_Short_F | Vox Populi | (20410.1, 3418.0, 1720.1) | 4 (FS_0) | -32736 |
| Wave_06 | DLCA_BW_Game | XAIGroupSpawner_26 | Handyman | Wave6 | None | Vox Populi | (20198.1, 4036.0, 1720.1) | 4 (FS_0) | -97184 |
| Wave_07 | DLCA_BW_Game | XAIGroupSpawner_44 | RPG | Wave7RPG, Wave7 | Combat_Exp_F_T3 | Vox Populi | (13609.1, 4320.0, 4576.1) | 2 (FS_7) | -66368 |
| Wave_07 | DLCA_BW_Game | XAIGroupSpawner_48 | MachineGunner | Wave7Gunner, Wave7 | Combat_Med_F_T3 | Vox Populi | (13888.1, 4320.0, 4576.1) | 2 (FS_7) | -81664 |
| Wave_07 | DLCA_BW_Game | XAIGroupSpawner_49 | MachineGunner | Wave7Gunner, Wave7 | Combat_Med_F_T3 | Vox Populi | (13888.1, 5499.0, 4576.1) | 2 (FS_7) | -81664 |
| Wave_07 | DLCA_BW_Game | XAIGroupSpawner_50 | Melee | Wave7Melee, Wave7 | Combat_Short_F_T3 | Vox Populi | (13223.1, 5499.0, 4576.1) | 2 (FS_7) | -81664 |
| Wave_07 | DLCA_BW_Game | XAIGroupSpawner_51 | Melee | Wave7Melee, Wave7 | Combat_Short_F_T3 | Vox Populi | (13223.1, 4942.0, 4576.1) | 2 (FS_7) | -81664 |
| Wave_07B | DLCA_BW_Game | XAIGroupSpawner_34 | Melee | Wave7BMelee, Wave7B | Combat_Short_F_T3 | Vox Populi | (17218.1, 6452.0, 5018.1) | 8 (FS_11) | -81664 |
| Wave_07B | DLCA_BW_Game | XAIGroupSpawner_46 | MachineGunner | Wave7BGunner, Wave7B | Combat_Med_F_T3 | Vox Populi | (17488.1, 7359.0, 5018.1) | 8 (FS_11) | -81664 |
| Wave_07B | DLCA_BW_Game | XAIGroupSpawner_52 | MachineGunner | Wave7BGunner, Wave7B | Combat_Med_F_T3 | Vox Populi | (17883.1, 6025.0, 5018.1) | 8 (FS_11) | -81664 |
| Wave_07B | DLCA_BW_Game | XAIGroupSpawner_53 | Melee | Wave7BMelee, Wave7B | Combat_Short_F_T3 | Vox Populi | (17218.1, 7009.0, 5018.1) | 8 (FS_11) | -81664 |
| Wave_07B | DLCA_BW_Game | XAIGroupSpawner_57 | MachineGunner | Wave7BGunner, Wave7B | Combat_Med_F_T3 | Vox Populi | (17815.1, 7009.0, 5018.1) | 8 (FS_11) | -81664 |
| Wave_07B | DLCA_BW_Game | XAIGroupSpawner_76 | Patriot | Wave7BPat, Wave7B | Patriot | Vox Populi | (17520.1, 6025.0, 5018.1) | 8 (FS_11) | -81664 |
| Wave_08 | DLCA_BW_Game | XAIGroupSpawner_47 | Shotgun | Wave8, Wave8Flush | Combat_Short_VP_T3 | Vox Populi | (16458.1, 10945.0, 4064.1) | 9 (FS_13) | -81664 |
| Wave_08 | DLCA_BW_Game | XAIGroupSpawner_54 | Flak | Wave8, Wave8Flak | Combat_Exp_VP_T3 | Vox Populi | (16745.1, 9492.0, 4064.1) | 9 (FS_13) | -81664 |
| Wave_08 | DLCA_BW_Game | XAIGroupSpawner_56 | Shotgun | Wave8, Wave8Flush | Combat_Short_VP_T3 | Vox Populi | (16808.1, 10945.0, 4064.1) | 9 (FS_13) | -81664 |
| Wave_08 | DLCA_BW_Game | XAIGroupSpawner_58 | Shotgun | Wave8, Wave8Flush | Combat_Short_VP_T3 | Vox Populi | (17057.1, 10945.0, 4064.1) | 9 (FS_13) | -85312 |
| Wave_08 | DLCA_BW_Game | XAIGroupSpawner_59 | MachineGunner | Wave8, Wave8Flush | Combat_Med_VP_T2 | Vox Populi | (17227.1, 10631.0, 4064.1) | 9 (FS_13) | -85312 |
| Wave_08 | DLCA_BW_Game | XAIGroupSpawner_60 | MachineGunner | Wave8, Wave8Flush | Combat_Med_VP_T2 | Vox Populi | (16536.1, 10631.0, 4064.1) | 9 (FS_13) | -85312 |
| Wave_09 | DLCA_BW_Game | XAIGroupSpawner_55 | MOC | Wave9AMoc | MoC_VP | Vox Populi | (12060.1, 719.0, 274.3) | 0 (world) | -85312 |
| Wave_09 | DLCA_BW_Game | XAIGroupSpawner_61 | Patriot | Wave9A, Wave9APat | Patriot_Lincoln | Vox Populi | (11987.1, 282.0, 274.3) | 0 (world) | -85312 |
| Wave_09 | DLCA_BW_Game | XAIGroupSpawner_62 | Patriot | Wave9B, Wave9BPat | Patriot_Lincoln | Vox Populi | (15267.1, 8343.0, 465.1) | 0 (world) | -85312 |
| Wave_09 | DLCA_BW_Game | XAIGroupSpawner_63 | MachineGunner | Wave9B | Combat_Med_VP_T2 | Vox Populi | (15390.1, 7886.0, 465.1) | 0 (world) | -85312 |
| Wave_09 | DLCA_BW_Game | XAIGroupSpawner_64 | MachineGunner | Wave9B | Combat_Med_VP_T2 | Vox Populi | (15619.1, 9022.0, 465.1) | 0 (world) | -85312 |
| Wave_09 | DLCA_BW_Game | XAIGroupSpawner_65 | MachineGunner | Wave9B | Combat_Med_VP_T2 | Vox Populi | (14852.1, 8900.0, 465.1) | 0 (world) | -85312 |
| Wave_09 | DLCA_BW_Game | XAIGroupSpawner_66 | MachineGunner | Wave9A | Combat_Med_VP_T2 | Vox Populi | (9805.1, 710.0, 274.3) | 0 (world) | -64192 |
| Wave_09 | DLCA_BW_Game | XAIGroupSpawner_67 | MachineGunner | Wave9A | Combat_Med_VP_T2 | Vox Populi | (11812.1, 879.0, 274.3) | 0 (world) | -72672 |
| Wave10 | DLCA_BW_Game | XAIGroupSpawner_3 | Flak | Wave10Flak, Wave10FlakB | Combat_Exp_VP_T3 | Vox Populi | (18341.1, 2762.0, 1720.1) | 4 (FS_0) | -99360 |
| Wave10 | DLCA_BW_Game | XAIGroupSpawner_69 | MachineGunner | Wave10Gunner, Wave10GunnerB | Combat_Med_VP_T2 | Vox Populi | (16055.1, 1206.0, 1776.1) | 1 (FS_4) | -95200 |
| Wave10 | DLCA_BW_Game | XAIGroupSpawner_70 | Flak | Wave10Flak, Wave10FlakA | Combat_Exp_VP_T3 | Vox Populi | (18250.1, 4647.0, 1720.1) | 4 (FS_0) | -110336 |
| Wave10 | DLCA_BW_Game | XAIGroupSpawner_71 | Shotgun | Wave10Shotgun | Combat_Short_VP_T3 | Vox Populi | (19547.1, 4647.0, 1720.1) | 4 (FS_0) | -110336 |
| Wave10 | DLCA_BW_Game | XAIGroupSpawner_72 | Shotgun | Wave10Shotgun | Combat_Short_VP_T3 | Vox Populi | (19996.1, 3676.0, 1720.1) | 4 (FS_0) | -110336 |
| Wave10 | DLCA_BW_Game | XAIGroupSpawner_73 | Shotgun | Wave10Shotgun | Combat_Short_VP_T3 | Vox Populi | (20132.1, 2918.0, 1720.1) | 4 (FS_0) | -95200 |
| Wave10 | DLCA_BW_Game | XAIGroupSpawner_74 | MachineGunner | Wave10Gunner, Wave10GunnerA | Combat_Med_VP_T2 | Vox Populi | (17185.1, 6203.0, 927.1) | 3 (FS_6) | -95200 |
| Wave10 | DLCA_BW_Game | XAIGroupSpawner_75 | MachineGunner | Wave10Gunner, Wave10GunnerA | Combat_Med_VP_T2 | Vox Populi | (16583.1, 6077.0, 927.1) | 3 (FS_6) | -95200 |
| Wave_11_a | DLCA_BW_Game | XAIGroupSpawner_45 | MachineGunner | Wave11AGunner, Wave11A | Combat_Med_VP_T2 | Vox Populi | (19448.1, 6431.0, 5472.1) | 10 (FS_15) | -93312 |
| Wave_11_a | DLCA_BW_Game | XAIGroupSpawner_77 | Patriot | Wave11Pat, Wave11B, Wave11BStay | Patriot_Lincoln | Vox Populi | (20879.1, 6520.0, 5904.1) | 11 (FS_17) | -93312 |
| Wave_11_a | DLCA_BW_Game | XAIGroupSpawner_79 | Shotgun | Wave11Shotgun, Wave11A | Combat_Short_VP_T3 | Vox Populi | (18759.1, 7873.0, 5472.1) | 10 (FS_15) | -93312 |
| Wave_11_a | DLCA_BW_Game | XAIGroupSpawner_81 | MachineGunner | Wave11BGunner, Wave11B, Wave11BStay | Combat_Med_VP_T2 | Vox Populi | (20376.1, 7448.0, 5904.1) | 11 (FS_17) | -93312 |
| Wave_11_a | DLCA_BW_Game | XAIGroupSpawner_82 | MachineGunner | Wave11AGunner, Wave11A | Combat_Med_VP_T2 | Vox Populi | (19056.1, 7927.0, 5472.1) | 10 (FS_15) | -93312 |
| Wave_11_a | DLCA_BW_Game | XAIGroupSpawner_83 | MachineGunner | Wave11AGunner, Wave11A | Combat_Med_VP_T2 | Vox Populi | (19056.1, 6431.0, 5472.1) | 10 (FS_15) | -93312 |
| Wave_11_a | DLCA_BW_Game | XAIGroupSpawner_84 | Shotgun | Wave11Shotgun, Wave11A | Combat_Short_VP_T3 | Vox Populi | (18894.1, 6787.0, 5472.1) | 10 (FS_15) | -93312 |
| Wave_11_a | DLCA_BW_Game | XAIGroupSpawner_103 | MachineGunner | Wave11BGunner, Wave11B, Wave11BStay | Combat_Med_VP_T2 | Vox Populi | (20376.1, 7873.0, 5904.1) | 11 (FS_17) | -93312 |
| Wave_12_a | DLCA_BW_Game | XAIGroupSpawner_43 | Shotgun | Wave12Shotgun, Wave12A | Combat_Short_VP_T3 | Vox Populi | (15478.1, 3716.0, 4502.8) | 7 (FS_9) | -93312 |
| Wave_12_a | DLCA_BW_Game | XAIGroupSpawner_78 | Sniper | Wave12Sniper | Combat_Long_VP_T3 | Vox Populi | (13850.1, 5294.0, 4576.1) | 2 (FS_7) | -60544 |
| Wave_12_a | DLCA_BW_Game | XAIGroupSpawner_85 | MachineGunner | Wave12BGunner, Wave12B | Combat_Med_VP_T2 | Vox Populi | (13460.1, 4231.0, 4576.1) | 2 (FS_7) | -93312 |
| Wave_12_a | DLCA_BW_Game | XAIGroupSpawner_86 | Shotgun | Wave12Shotgun, Wave12A | Combat_Short_VP_T3 | Vox Populi | (15478.1, 5939.0, 4529.0) | 7 (FS_9) | -93312 |
| Wave_12_a | DLCA_BW_Game | XAIGroupSpawner_87 | MachineGunner | Wave12AGunner, Wave12A, Wave12GunnerA | Combat_Med_VP_T2 | Vox Populi | (15900.1, 6445.0, 4502.8) | 7 (FS_9) | -93312 |
| Wave_12_a | DLCA_BW_Game | XAIGroupSpawner_88 | MachineGunner | Wave12AGunner, Wave12A | Combat_Med_VP_T2 | Vox Populi | (16088.1, 3734.0, 4502.8) | 7 (FS_9) | -93312 |
| Wave_12_a | DLCA_BW_Game | XAIGroupSpawner_89 | MachineGunner | Wave12BGunner, Wave12B | Combat_Med_VP_T2 | Vox Populi | (14006.1, 4340.0, 4576.1) | 2 (FS_7) | -93312 |
| Wave_12_a | DLCA_BW_Game | XAIGroupSpawner_90 | MachineGunner | Wave12BGunner, Wave12B | Combat_Med_VP_T2 | Vox Populi | (13460.1, 5534.0, 4576.1) | 2 (FS_7) | -93312 |
| Wave_13_a | DLCA_BW_Game | XAIGroupSpawner_32 | MachineGunner | Wave13Gunner | Combat_Med_VP_T3 | Vox Populi | (13118.3, 4221.4, 1890.6) | 0 (world) | -151168 |
| Wave_13_a | DLCA_BW_Game | XAIGroupSpawner_92 | Flak | Wave13Flak | Combat_Exp_VP_T3 | Vox Populi | (12903.1, 5110.0, 1890.6) | 0 (world) | -149376 |
| Wave_13_a | DLCA_BW_Game | XAIGroupSpawner_93 | Melee | Wave13Melee | Combat_Short_VP_T3 | Vox Populi | (12773.1, 4771.0, 1890.6) | 0 (world) | -110336 |
| Wave_13_a | DLCA_BW_Game | XAIGroupSpawner_95 | MachineGunner | Wave13Gunner | Combat_Med_VP_T3 | Vox Populi | (12847.1, 3873.0, 1890.6) | 0 (world) | -110336 |
| Wave_13_a | DLCA_BW_Game | XAIGroupSpawner_96 | MachineGunner | Wave13GunnerB | Combat_Med_VP_T3 | Vox Populi | (13419.3, 3893.6, 1890.6) | 0 (world) | -138368 |
| Wave_13_a | DLCA_BW_Game | XAIGroupSpawner_97 | MachineGunner | Wave13GunnerB | Combat_Med_VP_T3 | Vox Populi | (13049.3, 3713.6, 1890.6) | 0 (world) | -138368 |
| Wave_13_a | DLCA_BW_Game | XAIGroupSpawner_98 | Melee | Wave13Melee | Combat_Short_VP_T3 | Vox Populi | (12847.1, 4586.0, 1890.6) | 0 (world) | -110336 |
| Wave_14_a | DLCA_BW_Game | XAIGroupSpawner_94 | Handyman | Wave14Handy | Handyman_VP | Vox Populi | (11426.4, 8918.7, 3224.1) | 0 (world) | -93088 |
| Wave_14_a | DLCA_BW_Game | XAIGroupSpawner_99 | Pistol | Wave14PistolA | Combat_Pistol_F_T2 | Founders | (12000.6, 4210.7, 1890.6) | 0 (world) | -110336 |
| Wave_14_a | DLCA_BW_Game | XAIGroupSpawner_100 | Pistol | Wave14PistolA | Combat_Pistol_F_T2 | Founders | (12419.3, 4396.3, 1890.6) | 0 (world) | -110336 |
| Wave_14_a | DLCA_BW_Game | XAIGroupSpawner_101 | Pistol | Wave14PistolB | Combat_Pistol_F_T2 | Founders | (14067.6, 8492.7, 465.1) | 0 (world) | -110336 |
| Wave_14_a | DLCA_BW_Game | XAIGroupSpawner_102 | Pistol | Wave14PistolB | Combat_Pistol_F_T2 | Founders | (13298.0, 9061.7, 465.1) | 0 (world) | -93088 |
| Wave_15_a | DLCA_BW_Game | XAIGroupSpawner_80 | MachineGunner | Wave15GunnerA | Combat_Med_VP_T3 | Vox Populi | (18823.1, 6838.0, 5472.1) | 10 (FS_15) | -93312 |
| Wave_15_a | DLCA_BW_Game | XAIGroupSpawner_105 | HandCannon | Wave15Flush | Combat_HC_VP_T3 | Vox Populi | (20409.1, 8092.0, 5904.1) | 11 (FS_17) | -93312 |
| Wave_15_a | DLCA_BW_Game | XAIGroupSpawner_106 | MachineGunner | Wave15GunnerB | Combat_Med_VP_T3 | Vox Populi | (20711.1, 8092.0, 5904.1) | 11 (FS_17) | -93312 |
| Wave_15_a | DLCA_BW_Game | XAIGroupSpawner_107 | MachineGunner | Wave15GunnerA | Combat_Med_VP_T3 | Vox Populi | (18864.1, 6429.0, 5472.1) | 10 (FS_15) | -93312 |
| Wave_15_a | DLCA_BW_Game | XAIGroupSpawner_108 | RPG | Wave15RPG | Combat_Exp_VP_T3 | Vox Populi | (20409.1, 6660.0, 5904.1) | 11 (FS_17) | -93312 |
| Wave_15_b | DLCA_BW_Game | XAIGroupSpawner_104 | MachineGunner | Wave15GunnerC, Wave15GunnerC2 | Combat_Med_VP_T3 | Vox Populi | (22136.1, 12355.0, 7079.5) | 12 (FS_19) | -93312 |
| Wave_15_b | DLCA_BW_Game | XAIGroupSpawner_111 | RPG | Wave15GunnerC, Wave15GunnerC1 | Combat_Exp_VP_T3 | Vox Populi | (24398.1, 5475.0, 6910.2) | 12 (FS_19) | -93312 |
| Wave_15_b | DLCA_BW_Game | XAIGroupSpawner_112 | HandCannon | Wave15Flush, Wave15FlushZep | Combat_HC_VP_T3 | Vox Populi | (23743.1, 12197.0, 8122.0) | 12 (FS_19) | -93312 |
| Wave_15_c | DLCA_BW_Zep | XAIGroupSpawner_110 | Shotgun | Wave15Flush, Wave15FlushZep | Combat_Short_VP_T3 | Vox Populi | (26141.1, 8077.0, 6637.1) | 12 (FS_19) | -80928 |
| Wave_15_c | DLCA_BW_Game | XAIGroupSpawner_113 | MachineGunner | Wave15CGunner, Wave15CGunner3 | Combat_Med_VP_T3 | Vox Populi | (25835.1, 11502.0, 7479.6) | 12 (FS_19) | -80928 |
| Wave_15_c | DLCA_BW_Zep | XAIGroupSpawner_114 | HandCannon | Wave15CGunner, Wave15CGunner2 | Combat_HC_VP_T3 | Vox Populi | (26267.1, 9563.0, 6637.1) | 12 (FS_19) | -80928 |
| Wave_15_c | DLCA_BW_Zep | XAIGroupSpawner_115 | HandCannon | Wave15CGunner, Wave15CGunner1 | Combat_HC_VP_T3 | Vox Populi | (25894.1, 9598.0, 6637.1) | 12 (FS_19) | -80928 |

### EMP waves (2c)

**Spawn directory group → archetype.** Groups are `DLCA_Arc_XAISpawnGroups.DLCA_F_<X>_Group`, cooked in DLCA_EMP_Game, exports 33054-33068. Every pawn archetype is class **XHuman** (export index class column). Groups used in EMP: `DLCA_F_Carbine_Group`, `DLCA_F_DevilsKiss_Group`, `DLCA_F_Flak_Group`, `DLCA_F_HandCannon_Group`, `DLCA_F_Handyman_Group`, `DLCA_F_RPG_Group`, `DLCA_F_HomingRPG_Group`, `DLCA_F_MachineGunner_Group`, `DLCA_F_Melee_Group`, `DLCA_F_MOC_Group`, `DLCA_F_Patriot_Group`, `DLCA_F_Pistol_Group`, `DLCA_F_Shotgun_Group`, `DLCA_F_Sniper_Group`, `DLCA_Siren_Group` (`DLCA_F_RPG_Group` and `DLCA_F_HomingRPG_Group` both hold `DLCA_Arc_RPG.DLCA_RPGBeta_Pawn`). (editor: the archetype and parent archetype of every group are in "Enemy archetypes, spawn groups and directories (all arenas)", tables 1 and 2; this arena's copy of that table was merged there after checking that every row matches.)

**Wave table.** The spawner kind for every op is `XSeqAct_SpawnAI`: SpawnDirectory (`DLCA_Arc_EMP_SpawnDirectories.<dir>`, TierName SinglePlayerTier) plus SpawnerCollection, matched against `XAIGroupSpawner` actors.

How certain the counts are: they are the directory TierSpawnGroups counts. The sum per wave equals the Kismet `iNumOfWaveGoons` SetInt (certain), except wave 9 (dynamic).

| Wave | Archetypes × count (directory → op → collection) | Total = iNumOfWaveGoons | Arrival |
|---|---|---|---|
| 1 | MG ×3, Patriot ×2 (DLCA_EMP_Wave01 → SpawnAI_1 → Emp_Wave01, sec 20). At ≤3 left ('Wave1Brg1'): Shotgun ×4 (Wave01B → SpawnAI_2 → Emp_Wave01B, sec 1 = Brg1) | 9 | First group appears. Shotguns ride barge Brg1: SeqAct_Interp_7, InterpData_7 16.4 s on XFloatingSection_0, then 'deploy' → 'Brg1Deploy' + SoftMoveAI |
| 2 | MG ×2, Shotgun ×4, RPG ×2 (Wave02 → SpawnAI_3 → Emp_Wave02, 9 spawners, sec 4) | 8 | Appear. XSeqAct_AIEnableDisableTBarUsage on Wave2GunnerA, then 'Wave2SoftMove' |
| 3 | Carbine ×1, MG ×3, Flak ×3 (Wave03 → SpawnAI_25 → Emp_Wave03: 5 on sec 3 = Brg2, 2 Flak on sec 20). At ≤4 left ('Wave3B'): MG ×2, HandCannon ×2 (Wave03B → SpawnAI_4 → Emp_Wave03B, sec 21 = Brg15) | 11 | Brg2 barge: Interp_8, InterpData_8 12.0 s rate 0.7 on outer XFloatingSection_10, then bob on _2, 'Jump' → 'OKtoJump'. Brg15: InterpData_20 19.4 s on outer XFloatingSection_30, then 'deploy' → '3BDeploy' |
| 4 | MG ×4, HomingRPG ×2, HandCannon ×2 (Wave04 → SpawnAI_5 → Emp_Wave04, sec 4) | 8 | Appear ('Wave04SoftMoves'). Brg15 unloaded |
| 5 | Handyman ×2 (Wave05 → SpawnAI_6 → Emp_Wave05: XAIGroupSpawner_17 sec 20, _75 sec 0) | 2 | Appear. Scenario alternates Emp_Wave05_HandyA/HandyB every 20 s |
| 6 | Sniper ×4 (Wave06 → SpawnAI_24 → Emp_Wave06). On the first Wave6Sniper death (AITacticPattern_12 → Gate_67 → SeqAct_Switch_4): Sniper ×1 + MG ×2. The Wave06B directory goes to Emp_Wave06B (SpawnAI_27) if the player is **outside**, or to Emp_Wave06C (SpawnAI_8) if **inside** `Game.XTriggerVolume_3` (Touch → SetInt_28 = 2, UnTouch → SetInt_0 = 1) | 7 | Appear. 'TurnOffSkyline' (DetachFromSkyline). Section 4 'World' interp InterpData_10 (10 s) on XFloatingSection_3 |
| 7 | DevilsKiss ×3, HandCannon ×2, MG ×3 (Wave07 → SpawnAI_9 → Emp_Wave07 on secs 8/9/10 = Brg3/4/5) | 8 | Spawned on three barges as they fly in: InterpData_13 35.4 s rate 1.2 on XFloatingSection_7/_8/_14, then 'Arrived' → 'Wave7bargesArrived' → scenario Emp_Wave07 |
| 8 | Patriot ×2, RPG ×1, HandCannon ×1, MG ×3 (Wave08 → SpawnAI_10 → Emp_Wave08, sec 4) | 7 | Appear. Brg5 leaves (InterpData_22 on _14). 'World' InterpData_24 on _3, 'Reversed' → 'TurnOnSkyline' |
| 9 | **RPG ×2** (Wave09_Start → SpawnAI_14 → Emp_Wave09, 30 s after Zep/Brg6/Brg7 load) + 6 dead MG bodies (SpawnAI_20 → Game.XAIDeadSpawner_0.._5, PawnLabels ZepCorpse) · **MG ×4** (DLC_EMP_Wave09B → SpawnAI_12 → Emp_Wave09) on 'SpawnWave9' · **Patriot ×1, MG ×1** (Wave09_C → SpawnAI_7 → Emp_Wave09C) on 'SpawnWave9C' = Touch `DLCA_EMP_Brg7.XTriggerVolume_0` · **MG ×2, Siren ×1** (Wave09_D → SpawnAI_11 → Emp_Wave09D, sec 11) on 'SpawnWave9D' = Touch `DLCA_EMP_Zep.XTriggerVolume_3`; this first despawns the Wave9Gunner pawns | dynamic: SetInt_29 = CountObjects_3 of scenario AIs | Zeppelin `DLCA_EMP_Zep` (XZeppelin, sec 11): InterpData_23 141.6 s on outer XFloatingSection_18, 'Spawn' → 'SpawnWave9', 'pause2'. Barges Brg6/Brg7 via InterpData_25 on _16/_17. End = **'Wave9DWiped' AND 'PlayerLeftZep'** (SeqAct_AndGate_0) → Gate_26 → Gate_27 → 'TeleportAfterWave9'. 'PlayerLeftZep' = `DLCA_EMP_Zep.TheWorld.PersistentLevel.Main_Sequence.XSeqAct_ActivateRemoteEvent_47`, behind `SeqAct_Gate_18` (bOpen False), fed by `SeqEvent_Touch_5` 'UnTouched' on `DLCA_EMP_Zep.TheWorld.PersistentLevel.XTriggerVolume_2` (local (29655.3, -16356.6, -2452.0), bAllowDeadPawns); Gate_18 opens on 'zeppelinDestroyed' (Zep `XSeqAct_ActivateRemoteEvent_0`, after `XSeqEvent_Used_0` on Zep `XReactiveInterpActor_1` → ToggleReactiveActorUse_0 → PlayScriptedSequence_2 → `SeqAct_Interp_1` 'Destroyed' → Toggle_8). So the player must destroy the zeppelin (Use) and then leave its volume. 'Wave9DWiped' = Game `XSeqAct_ActivateRemoteEvent_13` from `SeqCond_CompareInt_10` ≤ 0 |
| 10 | Melee ×5, MG ×2 (Wave10 → SpawnAI_0 → Emp_Wave10). At ≤3 left ('SpawnWave10B'): Melee ×4 (Wave10B → SpawnAI_26 → Emp_Wave10B). 'Wave10Bspawned' opens Gate_65; at ≤4 left ('Wave10C'): Melee ×4 (Wave10C → SpawnAI_15 → Emp_Wave10C) | 15 | Appear. 'TurnOffSkyline'. Zep/Brg6/Brg7 unloaded. DespawnAI of leftovers |
| 11 | Handyman ×2 (Wave11 → SpawnAI_16 → Emp_Wave11) | 2 | Appear. 'TurnOnSkyline'. Scenario Emp_Wave11_HandyA/B alternate every 20 s |
| 12 | Patriot ×2, MG ×5, MoC ×1 (Wave12 → SpawnAI_21 → Emp_Wave12). On 'Wave12MOCDead': MoC ×1 (Wave12B → SpawnAI_17 → Emp_Wave12B) | 9 | Appear. 'TurnOffSkyline'. Section 4 'World' InterpData_17 (10.0 s) on outer XFloatingSection_1 |
| 13 | Pistol ×2, Shotgun ×1, MG ×2 (Wave13 → SpawnAI_22 → Emp_Wave13, sec 7 = Brg11) on 'PlayerReadyForWave13'. At ≤2 left ('Wave13B'): Shotgun ×4, MG ×2 (Wave13B → SpawnAI_23 → Emp_Wave13B, secs 6/17). At ≤4 left ('Barge14'): Shotgun ×1, HandCannon ×2, MG ×1 (Wave13C → SpawnAI_19 → Emp_Wave13C, sec 18 = Brg14) | 15 | Brg11-14 + Turret3 loaded first. Brg11: InterpData_32 on outer _24. Brg12/13: InterpData_35 12.4 s on outer _25/_28, 5 s after Wave13B. Brg14: InterpData_3 17.4 s on outer _26. Each then loops bob. GeoB (sec 20) moves (DLCA_EMP_P SeqAct_Interp_0, +(-3943, 0, -1406) over 8.5 s) |
| 14 | Handyman ×1 (Wave14 → SpawnAI_13 → Emp_Wave14) | 1 | Appear ('Wave14SoftMove'). Barges Brg12/13/14 leave (InterpData_19/_18/_11). 10 s after TeleportAfterWave14, GeoB returns (reverse at PlayRate 20) |
| 15 | Siren ×1 (Wave15 → SpawnAI_18 → Emp_Wave15: XAIGroupSpawner_2, sec 20) on 'DumpBrg8Corpses' + 3 s. Plus resurrectable corpses: Brg8Corpse 4, Brg9Corpse 4, Brg10Corpse 3 `XAIDeadSpawner`s (MG/Shotgun/Flakman; table below), spawned by each level's own `XSeqAct_SpawnAI_0` when the level becomes visible | 1 (SetInt_11), + AddInt_0 per 'UndeadAddedToScenario' | Corpse barges: InterpData_29 40.4 s on XFloatingSection_19 (Brg8C); InterpData_30 44.8 s on _20 (Brg9C), 4 s later; InterpData_31 54.4 s on _21 (Brg10C), after 'Brg8FirstPause' + 10 s. Their 'Dump' events (DumpBrgNCorpses) tip the corpses. The Siren revives them; scenario entries Emp_Wave15_SirenTop/Low/Center |

Abbreviations: MG = MachineGunner, MoC = MoCMan, HC = HandCannon.

**Kismet life cycle of one wave.** All ops are under `DLCA_EMP_Game.TheWorld.PersistentLevel.Main_Sequence.`; the example is wave 1.
1. 'StartWave01' receivers (all in Main_Sequence): `XSeqEvent_RemoteEvent_42` → `SeqAct_Gate_19` in 1 (open; Gate_19 bOpen=False); `_188` → `XSeqAct_SpawnAI_1` (Finished → `SeqAct_SetInt_14` iNumOfWaveGoons=9 → `XSeqAct_ActivateRemoteEvent_112` 'ResetTheKillCounter'); `_143` → `SeqAct_Toggle_0` (→ `XSeqAct_InstancePattern_1`); `_168` → `SeqAct_ToggleHidden_23` in 1.
   - Other waves: the receiver runs `XSeqAct_JumpScenarioToEntry_N` (on `XAIScenarioActor_0`) and then the wave's first SpawnAI: W2 _8 Emp_Wave02 → SpawnAI_3; W3 _6 Emp_Wave03 → SpawnAI_25; W4 _7 Emp_Wave04 → SpawnAI_5; W5 _0 Emp_Wave05_HandyA → SpawnAI_6; W6 _13 Emp_Wave06 → SpawnAI_24; W8 _12 Emp_Wave08 → SpawnAI_10; W10 _14 Emp_Wave10 → SpawnAI_0; W11 ('TurnOnSkyline' first) _21 Emp_Wave11_HandyA → SpawnAI_16; W12 _23 Emp_Wave12 → SpawnAI_21; W13 (on 'PlayerReadyForWave13') _34 Emp_Wave13 → SpawnAI_22; W9: SpawnAI_14 after MLS_1/MLS_8 + Delay_40 (30 s), later ('SpawnWave9') _1 Emp_Wave09 → SpawnAI_12; W15 ('DumpBrg8Corpses' → Delay_59 3 s) _17 Emp_Wave15 → SpawnAI_18. W7 (SpawnAI_9) and W14 (SpawnAI_13) are run directly by StartWave07/14. Wave 1 has no JumpScenarioToEntry (no op targets entry Emp_Wave01).
   - `XAIScenarioActor_0` (at (29310, 4268, -7920)) has 31 ScenarioTactics: Emp_Wave01, Emp_Wave01_1PatDead, Emp_Wave02, Emp_Wave02_1RPGDead, Emp_Wave03, Emp_Wave03_1FlakDead, Emp_Wave03_Brg15Landed, Emp_Wave04, Emp_Wave04_1HomingRPGDead, Emp_Wave05_HandyA, Emp_Wave05_HandyB, Emp_Wave05_1HandyDead, Emp_Wave06, Emp_Wave06B, Emp_Wave07, Emp_Wave07_2DKDead, Emp_Wave08, Emp_Wave09, Emp_Wave10, Emp_Wave11_HandyA, Emp_Wave11_HandyB, Emp_Wave11_1HandyDead, Emp_Wave12, Emp_Wave12_1PatDead, Emp_Wave12_GunnerFree1PatDead, Emp_Wave12_GunnerFree, Emp_Wave15, Emp_Wave15_SirenTop, Emp_Wave15_SirenCenter, Emp_Wave15_SirenLow, Emp_Wave13 (none for wave 14). 35 `XSeqAct_JumpScenarioToEntry` ops switch between them.
2. Every death: `XSeqAct_AITacticPattern_2` 'AI Killed by anything' → Gate_19 → `XSeqAct_CountObjects_1` (Objects = `XSeqVar_ScenarioAIs`, ScenarioPtr XAIScenarioActor_0) → `SeqCond_CompareInt_0` ≤ 3 → `XSeqAct_ActivateRemoteEvent_9` 'Wave1Brg1' (sub-group). 'Wave1Brg1' opens `SeqAct_Gate_1`; from then on `XSeqAct_AITacticPattern_5` 'AI Killed by anything' → Gate_1 → `XSeqAct_CountObjects_2` → `SeqCond_CompareInt_2` ≤ 0 (which also closes Gate_1). 38 `XSeqAct_AITacticPattern` ops exist in Main_Sequence; 12 carry a PawnLabelsToFilter (list in step 6).
3. At 0 left: Delay 0.1 → `XSeqAct_ActivateRemoteEvent_7x` **'WaveComplete'**. There are 14 firers: _54 and _71.._83 (wave 1: CountObjects_2 → `SeqCond_CompareInt_2` → `SeqAct_Delay_31` → `_71`). Its receivers: `Sequence_20.XSeqEvent_RemoteEvent_3` (Blue Ribbon quest check) and `XSeqEvent_RemoteEvent_3` → `SeqAct_Gate_68` in 1 (re-open the per-kill counter gate; see Key answer 5). It does not change iNumOfWaveGoons. In parallel: Delay 2 → **'TeleportAfterWaveN'** (Instigator = an XMarker), then `SeqAct_SetInt` CurrentWave = N+1.
   - Waves 2 and 4 go through 'ConnectToTeleportAfterWave2Event' / 'ConnectToTeleportAfterWave4'; GameB then fires TeleportAfterWave2/4 and sets CurrentWave 3/5 (GameB SetInt_0/_1).
   - Mid-wave reinforcements use the same count pattern with a higher threshold: W1 ≤3, W3 ≤4, W10 ≤3 then ≤4, W13 ≤2 then ≤4.
4. CurrentWave setters (DLCA_EMP_Game unless GameB is named): 2 SetInt_13 · 3 GameB SetInt_0 · 4 SetInt_2 · 5 GameB SetInt_1 · 6 SetInt_5 · 7 SetInt_6 · 8 SetInt_7 · 9 SetInt_3 · 10 SetInt_9 · 11 SetInt_10 · 12 SetInt_12 · 13 SetInt_8 · 14 SetInt_1 · 15 SetInt_4.
5. Final wave: `XSeqAct_AITacticPattern_23` (PawnLabelsToFilter Wave15Siren) 'AI Killed by anything' → `XSeqAct_ActivateRemoteEvent_58` 'SirenDead'. It has three receivers: `XSeqEvent_RemoteEvent_92` → `SeqAct_Delay_25` (2 s) **directly**; `_16` → `SeqAct_Gate_103` in 1 (open; later kills via `XSeqAct_AITacticPattern_42` → Gate_103 → `XSeqAct_CountObjects_26` → `SeqCond_CompareInt_24` ≤ 0 → Gate_32 / Gate_85 → Delay_25); `_85` → `SeqAct_Gate_32` in 0. So wave 15 ends 2 s after the Siren dies, whether or not revived corpses remain (inferred from the direct link). Delay_25 → `XSeqAct_ActivateRemoteEvent_32` 'Achievement - EMP Waves Complete' → `XSeqEvent_RemoteEvent_1` → `SeqAct_CameraFade_50` → `SeqAct_Interp_1` (InterpData_1, cam1 = CameraActor_1) 'screen' → `XSeqAct_ActivateRemoteEvent_95` **'Last Wave Complete'** → GameB ... 'Transition_hub' → Transition Teleport XMarker_0 → 'Load DLCA Hub'.
6. Other AITacticPattern filters: Wave2RPG, Wave3Flak, Wave4HomingRPG, Wave5Handy, Wave6Sniper, Wave7DK, Wave9Gunner, Wave11Handy, Wave12Patriot, Wave12Gunner, Wave1Patriot, Wave15Siren. Some of them feed the Blue Ribbon challenges (Sequence_20 'ChallengeSucceeded'/'ChallengeFailed').

How found: `pkg.py kismet DLCA_EMP_Game.xxx` → `game_kismet.txt`; `spawnai.py`, `kg.py`, `back.py`, `fwd.py`, `wave.py` (scratch); `pkg.py props` on the SpawnDirectories and XAISpawnGroups; export index class column.

**Spawner actors per collection.** All 119 are `DLCA_EMP_Game.TheWorld.PersistentLevel.XAIGroupSpawner_*`, Faction Founders, bForceSpawn True. Group is `DLCA_F_<x>_Group`. Appearance is `Arc_XAIAppearanceOverrides.<x>`. Sec is the FWIT index (sec 0 = no GUID). Location is local to the section. When a collection has more spawners than the directory count (Emp_Wave02 has 9 for 8), the directory count decides (inferred); which spawners get used is decided natively and is not readable statically (unverified).

| Collection | Spawner | Sec | Local location | Yaw | Group | PawnLabels | Appearance |
|---|---|---|---|---|---|---|---|
| Emp_Wave01 | XAIGroupSpawner_0 | 20 | 27188.7, 3893.7, -5823.9 | 0 | MachineGunner | Wave1GunnerHigh | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave01 | XAIGroupSpawner_4 | 20 | 29601.7, 2510.7, -8005.9 | -17664 | Patriot | Wave1Patriot, Wave1PatriotB | AIAppearance_Patriot |
| Emp_Wave01 | XAIGroupSpawner_5 | 20 | 29151.7, 6026.7, -7532.6 | -9632 | MachineGunner | Wave1Gunner, Wave1Gunner2 | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave01 | XAIGroupSpawner_11 | 20 | 27747.7, 4282.7, -7536.0 | 0 | MachineGunner | Wave1Gunner, Wave1Gunner1 | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave01 | XAIGroupSpawner_85 | 20 | 32113.7, 3909.7, -8303.8 | 0 | Patriot | Wave1Patriot, Wave1PatriotA | AIAppearance_Patriot |
| Emp_Wave02 | XAIGroupSpawner_9 | 4 | 34106.2, -2486.3, -4479.9 | 34432 | Shotgun | Wave2Shotgun, Wave2ShotgunB | AIAppearance_Combat_Short_F_T3 |
| Emp_Wave02 | XAIGroupSpawner_12 | 4 | 32480.7, -3833.3, -4783.7 | 34432 | MachineGunner | Wave2Gunner, Wave2GunnerB | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave02 | XAIGroupSpawner_16 | 4 | 32591.7, -4440.3, -4783.7 | 34432 | MachineGunner | Wave2Gunner, Wave2GunnerA | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave02 | XAIGroupSpawner_19 | 4 | 33688.7, -1111.3, -4478.1 | 32256 | RPG | Wave2RPG | AIAppearance_Combat_Exp_F_T3 |
| Emp_Wave02 | XAIGroupSpawner_21 | 4 | 33475.7, -3875.3, -4677.1 | 34432 | MachineGunner | Wave2Gunner | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave02 | XAIGroupSpawner_27 | 4 | 34736.2, -1674.9, -4479.9 | 34432 | Shotgun | Wave2Shotgun, Wave2ShotgunD | AIAppearance_Combat_Short_F_T3 |
| Emp_Wave02 | XAIGroupSpawner_28 | 4 | 33903.1, -5817.3, -4479.9 | 34432 | Shotgun | Wave2Shotgun, Wave2ShotgunA | AIAppearance_Combat_Short_F_T3 |
| Emp_Wave02 | XAIGroupSpawner_32 | 4 | 33742.7, -7095.3, -4479.9 | 32256 | RPG | Wave2RPG | AIAppearance_Combat_Exp_F_T3 |
| Emp_Wave02 | XAIGroupSpawner_86 | 4 | 34557.7, -6184.8, -4479.9 | 34432 | Shotgun | Wave2Shotgun, Wave2ShotgunC | AIAppearance_Combat_Short_F_T3 |
| Emp_Wave03 | XAIGroupSpawner_10 | 20 | 27735.7, -5897.3, -7446.2 | 67968 | Flak | Wave3FlakLow, Wave3Flak | AIAppearance_Combat_Exp_F_T3 |
| Emp_Wave03 | XAIGroupSpawner_15 | 20 | 27853.7, -3886.3, -6677.0 | 67968 | Flak | Wave3FlakTop, Wave3Flak | AIAppearance_Combat_Exp_F_T3 |
| Emp_Wave03 | XAIGroupSpawner_18 | 3 | 24297.7, -3593.3, -5047.9 | 65344 | MachineGunner | Wave3Gunner, Wave3Gunner2 | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave03 | XAIGroupSpawner_30 | 3 | 24074.7, -1983.3, -5047.9 | 65344 | Flak | Wave3FlakBrg | AIAppearance_Combat_Exp_F_T3 |
| Emp_Wave03 | XAIGroupSpawner_40 | 3 | 24450.7, -1859.3, -5047.9 | 65344 | Carbine | Wave3Gunner, Wave3Gunner4 | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave03 | XAIGroupSpawner_41 | 3 | 24513.7, -3279.3, -5047.9 | 65344 | MachineGunner | Wave3Gunner, Wave3Gunner1 | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave03 | XAIGroupSpawner_108 | 3 | 24584.7, -2683.3, -5047.9 | 65344 | MachineGunner | Wave3Gunner, Wave3Gunner3 | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave04 | XAIGroupSpawner_20 | 4 | 32490.7, -850.3, -7430.9 | 32256 | HomingRPG | Wave4HomingRPG, Wave4HomingRPG2 | AIAppearance_Combat_Exp_F_T3 |
| Emp_Wave04 | XAIGroupSpawner_22 | 4 | 34255.7, -5978.3, -6873.9 | 34432 | MachineGunner | Wave4Gunner, Wave4Gunner4 | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave04 | XAIGroupSpawner_23 | 4 | 33876.7, -1911.3, -6873.7 | 34432 | MachineGunner | Wave4Gunner, Wave4Gunner2 | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave04 | XAIGroupSpawner_24 | 4 | 31845.7, -4291.3, -6687.9 | 34432 | MachineGunner | Wave4Gunner, Wave4Gunner1 | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave04 | XAIGroupSpawner_25 | 4 | 34090.7, -3418.3, -6873.4 | 34432 | HandCannon | Wave4HC | AIAppearance_Combat_HC_F_T3 |
| Emp_Wave04 | XAIGroupSpawner_26 | 4 | 34170.7, -4885.3, -6874.3 | 34432 | HandCannon | Wave4HC | AIAppearance_Combat_HC_F_T3 |
| Emp_Wave04 | XAIGroupSpawner_50 | 4 | 32748.7, -7584.3, -7430.9 | 32256 | HomingRPG | Wave4HomingRPG, Wave4HomingRPG1 | AIAppearance_Combat_Exp_F_T3 |
| Emp_Wave04 | XAIGroupSpawner_105 | 4 | 33878.7, -6380.3, -6873.6 | 34432 | MachineGunner | Wave4Gunner, Wave4Gunner3 | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave05 | XAIGroupSpawner_17 | 20 | 21934.4, -787.0, -2047.9 | 65344 | Handyman | Wave5Handy, Wave5HandyB | (none) |
| Emp_Wave05 | XAIGroupSpawner_75 | 0 (no GUID) | 23799.4, 1064.0, -2888.0 | 65344 | Handyman | Wave5Handy, Wave5HandyA | (none) |
| Emp_Wave06 | XAIGroupSpawner_1 | 4 | 33779.7, -1792.3, -4479.9 | 32256 | Sniper | Wave6Sniper, Wave6Sniper2 | AIAppearance_Combat_Long_F_T3 |
| Emp_Wave06 | XAIGroupSpawner_33 | 4 | 32801.7, -969.3, -7430.9 | 32256 | Sniper | Wave6Sniper, Wave6Sniper4 | AIAppearance_Combat_Long_F_T3 |
| Emp_Wave06 | XAIGroupSpawner_35 | 4 | 32454.7, -7062.3, -7392.5 | 32256 | Sniper | Wave6Sniper, Wave6Sniper3 | AIAppearance_Combat_Long_F_T3 |
| Emp_Wave06 | XAIGroupSpawner_107 | 4 | 33779.7, -6476.3, -4479.9 | 32256 | Sniper | Wave6Sniper, Wave6Sniper1 | AIAppearance_Combat_Long_F_T3 |
| Emp_Wave07 | XAIGroupSpawner_14 | 9 | 29469.7, -11833.3, -6455.9 | 32256 | HandCannon | Wave7HC | AIAppearance_Combat_HC_VP_T3 |
| Emp_Wave07 | XAIGroupSpawner_43 | 9 | 28369.7, -12030.3, -6455.9 | 32256 | MachineGunner | Wave7DK3 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave07 | XAIGroupSpawner_44 | 10 | 30754.7, -8621.3, -6223.9 | 32256 | DevilsKiss | Wave7DK, Wave7DK2 | AIAppearance_DevilsKissBeta_VP |
| Emp_Wave07 | XAIGroupSpawner_45 | 9 | 28399.7, -12428.3, -6455.9 | 32256 | DevilsKiss | Wave7DK, Wave7DK3 | AIAppearance_DevilsKissBeta_VP |
| Emp_Wave07 | XAIGroupSpawner_46 | 9 | 29280.7, -11464.3, -6455.9 | 32256 | HandCannon | Wave7HC | AIAppearance_Combat_HC_VP_T3 |
| Emp_Wave07 | XAIGroupSpawner_47 | 8 | 27827.7, -10619.3, -6927.9 | 32256 | DevilsKiss | Wave7DK, Wave7DK1 | AIAppearance_DevilsKissBeta_VP |
| Emp_Wave07 | XAIGroupSpawner_48 | 8 | 27676.7, -10216.3, -6927.9 | 32256 | MachineGunner | Wave7DK1 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave07 | XAIGroupSpawner_49 | 10 | 31381.7, -10019.3, -6223.9 | 32256 | MachineGunner | Wave7DK2 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave08 | XAIGroupSpawner_42 | 4 | 32954.7, -280.3, -7430.9 | 32256 | Patriot | Wave8Patriot, Wave8Patriot2 | AIAppearance_Patriot_Lincoln |
| Emp_Wave08 | XAIGroupSpawner_51 | 4 | 33508.7, -4140.3, -6874.1 | 32256 | HandCannon | Wave8Flush, Wave8Flush1 | AIAppearance_Combat_HC_VP_T3 |
| Emp_Wave08 | XAIGroupSpawner_52 | 4 | 32954.7, -7749.3, -7430.9 | 32256 | Patriot | Wave8Patriot | AIAppearance_Patriot_Lincoln |
| Emp_Wave08 | XAIGroupSpawner_53 | 4 | 32694.7, -4353.3, -6875.3 | 32256 | RPG | Wave8RPG, Wave8RPG1 | AIAppearance_Combat_Exp_VP_T3 |
| Emp_Wave08 | XAIGroupSpawner_56 | 4 | 32694.7, -3894.3, -6875.4 | 32256 | MachineGunner | Wave8Gunner, Wave8Gunner1 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave08 | XAIGroupSpawner_57 | 4 | 32694.7, -5989.3, -7151.9 | 32256 | MachineGunner | Wave8Gunner, Wave8Gunner2 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave08 | XAIGroupSpawner_62 | 4 | 32694.7, -2217.3, -7151.9 | 32256 | MachineGunner | Wave8Gunner, Wave8Gunner3 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave09 | XAIGroupSpawner_54 | 11 | 33912.7, -12529.3, -2024.5 | -51168 | MachineGunner | Wave9Gunner, Wave9Gunner3 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave09 | XAIGroupSpawner_58 | 12 | 29211.7, -8777.3, -3938.9 | -47968 | RPG | Wave9RPG | AIAppearance_Combat_Exp_VP_T3 |
| Emp_Wave09 | XAIGroupSpawner_59 | 11 | 33629.7, -11849.3, -2024.5 | -48384 | MachineGunner | Wave9Gunner, Wave9Gunner2 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave09 | XAIGroupSpawner_60 | 11 | 33341.7, -12162.3, -2024.5 | -45472 | MachineGunner | Wave9Gunner, Wave9Gunner1 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave09 | XAIGroupSpawner_61 | 11 | 33423.7, -12621.3, -2024.5 | -44064 | MachineGunner | Wave9Gunner, Wave9Gunner4 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave09 | XAIGroupSpawner_64 | 13 | 28842.7, -10828.3, -1960.9 | -47968 | RPG | Wave9RPG | AIAppearance_Combat_Exp_VP_T3 |
| Emp_Wave01B | XAIGroupSpawner_3 | 1 | 33449.7, 5577.7, -6639.9 | 0 | Shotgun | Wave1Shotgun, Wave1Shotgun2 | AIAppearance_Combat_Short_F_T3 |
| Emp_Wave01B | XAIGroupSpawner_6 | 1 | 32899.7, 6675.7, -6639.9 | 0 | Shotgun | Wave1Shotgun, Wave1Shotgun3 | AIAppearance_Combat_Short_F_T3 |
| Emp_Wave01B | XAIGroupSpawner_7 | 1 | 33133.7, 5577.7, -6639.9 | 0 | Shotgun | Wave1Shotgun, Wave1Shotgun1 | AIAppearance_Combat_Short_F_T3 |
| Emp_Wave01B | XAIGroupSpawner_8 | 1 | 33133.7, 6938.7, -6639.9 | 0 | Shotgun | Wave1Shotgun, Wave1Shotgun4 | AIAppearance_Combat_Short_F_T3 |
| Emp_Wave03B | XAIGroupSpawner_13 | 21 | 27694.7, -6021.3, -5255.9 | 80928 | MachineGunner | Wave3B, Wave3BGunner2 | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave03B | XAIGroupSpawner_109 | 21 | 26787.7, -5530.3, -5255.9 | 80928 | HandCannon | Wave3HC | AIAppearance_Combat_HC_F_T3 |
| Emp_Wave03B | XAIGroupSpawner_110 | 21 | 26397.7, -5654.3, -5255.9 | 80928 | MachineGunner | Wave3B, Wave3BGunner1 | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave03B | XAIGroupSpawner_111 | 21 | 26397.7, -6018.3, -5255.9 | 80928 | HandCannon | Wave3HC | AIAppearance_Combat_HC_F_T3 |
| Emp_Wave06B | XAIGroupSpawner_36 | 4 | 34024.7, -5585.3, -6856.9 | 34432 | MachineGunner | Wave6Gunner, Wave6Gunner1 | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave06B | XAIGroupSpawner_91 | 4 | 34510.7, -3119.3, -6875.2 | 34432 | MachineGunner | Wave6Gunner, Wave6Gunner2 | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave06B | XAIGroupSpawner_106 | 4 | 34559.7, -5596.3, -6875.0 | 32256 | Sniper | Wave6Sniper, Wave6Sniper5 | AIAppearance_Combat_Long_F_T3 |
| Emp_Wave06C | XAIGroupSpawner_Wave6C_36 | 4 | 35501.7, -6286.3, -4489.0 | 32256 | Sniper | Wave6Sniper, Wave6Sniper5 | AIAppearance_Combat_Long_F_T3 |
| Emp_Wave06C | XAIGroupSpawner_Wave6C_91 | 4 | 35762.7, -3748.3, -4633.9 | 34432 | MachineGunner | Wave6Gunner, Wave6Gunner2 | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave06C | XAIGroupSpawner_Wave6C_106 | 4 | 35131.7, -5925.3, -4470.9 | 34432 | MachineGunner | Wave6Gunner, Wave6Gunner1 | AIAppearance_Combat_Med_F_T3 |
| Emp_Wave09C | XAIGroupSpawner_63 | 11 | 32919.7, -13595.3, -1707.3 | -47968 | MachineGunner | Wave9ZepGunner, Wave9ZepGunnerX | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave09C | XAIGroupSpawner_66 | 11 | 28082.7, -15775.3, -2193.8 | -47968 | Patriot | Wave9Patriot | AIAppearance_Patriot_Lincoln |
| Emp_Wave09D | XAIGroupSpawner_65 | 11 | 30642.7, -16888.3, -2466.9 | -29376 | MachineGunner | Wave9ZepGunner, Wave9ZepGunner3 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave09D | XAIGroupSpawner_67 | 11 | 33975.7, -15914.3, -1642.9 | -29376 | Siren | Wave9Siren | (none) |
| Emp_Wave09D | XAIGroupSpawner_68 | 11 | 32236.7, -16096.3, -2466.9 | -29376 | MachineGunner | Wave9ZepGunner, Wave9ZepGunner2 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave10 | XAIGroupSpawner_34 | 4 | 32756.7, -4133.3, -6876.3 | 32256 | Melee | Wave10Melee, Wave10Melee3 | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave10 | XAIGroupSpawner_55 | 4 | 34143.7, -4636.3, -6874.1 | 32256 | MachineGunner | Wave10Gunner, Wave10Gunner2 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave10 | XAIGroupSpawner_70 | 4 | 31860.7, -3984.3, -6687.9 | 32256 | Melee | Wave10Melee, Wave10Melee4 | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave10 | XAIGroupSpawner_72 | 4 | 34375.7, -2070.3, -6874.3 | 32256 | Melee | Wave10Melee, Wave10Melee2 | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave10 | XAIGroupSpawner_73 | 4 | 34143.7, -3206.3, -6874.4 | 32256 | Melee | Wave10Melee, Wave10Melee5 | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave10 | XAIGroupSpawner_74 | 4 | 34143.7, -4231.3, -6872.7 | 32256 | MachineGunner | Wave10Gunner, Wave10Gunner1 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave10 | XAIGroupSpawner_77 | 4 | 32694.7, -1926.3, -7151.9 | 32256 | Melee | Wave10Melee, Wave10Melee1 | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave11 | XAIGroupSpawner_31 | 4 | 33771.4, -2024.0, -4479.9 | 96448 | Handyman | Wave11Handy, Wave11HandyB | AIAppearance_Handyman_VP |
| Emp_Wave11 | XAIGroupSpawner_76 | 4 | 33881.4, -102.0, -4479.9 | 96448 | Handyman | Wave11Handy, Wave11HandyA | AIAppearance_Handyman_VP |
| Emp_Wave12 | XAIGroupSpawner_78 | 4 | 32694.7, -1748.3, -7151.9 | 32256 | Patriot | Wave12Patriot, Wave12Patriot1 | AIAppearance_Patriot_Lincoln |
| Emp_Wave12 | XAIGroupSpawner_79 | 4 | 32694.7, -6439.3, -7151.9 | 32256 | Patriot | Wave12Patriot, Wave12Patriot2 | AIAppearance_Patriot_Lincoln |
| Emp_Wave12 | XAIGroupSpawner_80 | 4 | 32547.7, -6439.3, -7151.9 | 32256 | MachineGunner | Wave12Gunner, Wave12GunnerLeft, Wave12GunnerLeft1 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave12 | XAIGroupSpawner_81 | 4 | 32990.7, -6307.3, -7151.9 | 32256 | MachineGunner | Wave12Gunner, Wave12GunnerLeft, Wave12GunnerLeft2 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave12 | XAIGroupSpawner_82 | 4 | 32547.7, -1679.3, -7151.9 | 32256 | MachineGunner | Wave12Gunner, Wave12GunnerRight, Wave12GunnerRight1 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave12 | XAIGroupSpawner_83 | 4 | 33750.7, -4414.3, -6873.3 | 32256 | MachineGunner | Wave12Gunner, Wave12GunnerCenter | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave12 | XAIGroupSpawner_84 | 4 | 32818.7, -1679.3, -7151.9 | 32256 | MachineGunner | Wave12Gunner, Wave12GunnerRight, Wave12GunnerRight2 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave12 | XAIGroupSpawner_95 | 4 | 34204.7, -5704.3, -6874.3 | 32256 | MOC | Wave12MOC | AIAppearance_MoC_VP |
| Emp_Wave13 | XAIGroupSpawner_29 | 7 | 30898.7, -2766.8, -4751.9 | 60000 | MachineGunner | Wave13Gunner, Wave13GunnerA | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave13 | XAIGroupSpawner_87 | 7 | 30461.7, -4020.8, -4751.9 | 60000 | Pistol | Wave13Shotgun, Wave13ShotgunA | AIAppearance_Combat_Pistol_VP |
| Emp_Wave13 | XAIGroupSpawner_88 | 7 | 30210.7, -4020.8, -4751.9 | 60000 | Shotgun | Wave13Shotgun, Wave13ShotgunB | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave13 | XAIGroupSpawner_89 | 7 | 31254.7, -2915.8, -4751.9 | 60000 | Pistol | Wave13Shotgun, Wave13ShotgunC | AIAppearance_Combat_Pistol_VP |
| Emp_Wave13 | XAIGroupSpawner_99 | 7 | 30681.7, -2959.8, -4751.9 | 60000 | MachineGunner | Wave13Gunner, Wave13GunnerB | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave14 | XAIGroupSpawner_92 | 6 | 31133.7, -975.8, -4431.9 | 53071 | Handyman | Wave14Handy | AIAppearance_Handyman_VP |
| Emp_Wave15 | XAIGroupSpawner_2 | 20 | 32224.7, 4036.7, -8303.8 | -30784 | Siren | Wave15Siren | (none) |
| Emp_Wave10B | XAIGroupSpawner_37 | 4 | 34089.7, -5584.3, -6868.7 | 21216 | Melee | Wave10Melee, Wave10MeleeG | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave10B | XAIGroupSpawner_38 | 4 | 33705.7, -6269.3, -6871.6 | 21248 | Melee | Wave10Melee, Wave10MeleeI | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave10B | XAIGroupSpawner_71 | 4 | 31983.7, -3790.3, -6687.9 | 33344 | Melee | Wave10Melee, Wave10MeleeF | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave10B | XAIGroupSpawner_112 | 4 | 34841.7, -6269.3, -6874.0 | 21248 | Melee | Wave10Melee, Wave10MeleeH | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave10C | XAIGroupSpawner_39 | 4 | 32833.7, -3756.3, -4783.6 | 21248 | Melee | Wave10Melee | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave10C | XAIGroupSpawner_113 | 4 | 32833.7, -4423.3, -4783.6 | 21248 | Melee | Wave10Melee | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave10C | XAIGroupSpawner_114 | 4 | 32833.7, -4758.3, -4783.7 | 21248 | Melee | Wave10Melee | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave10C | XAIGroupSpawner_115 | 4 | 32833.7, -4114.3, -4783.5 | 21248 | Melee | Wave10Melee | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave12B | XAIGroupSpawner_69 | 4 | 34489.7, -5784.3, -6874.5 | 32256 | MOC | Wave12MOC | AIAppearance_MoC_VP |
| Emp_Wave13B | XAIGroupSpawner_93 | 6 | 31604.7, -1001.8, -4431.9 | 60000 | MachineGunner | Wave13GunnerB, Wave13GunnerB1 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave13B | XAIGroupSpawner_94 | 6 | 32088.7, 161.2, -4431.9 | 60000 | Shotgun | Wave13ShotgunB | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave13B | XAIGroupSpawner_96 | 6 | 31616.7, -911.8, -4431.9 | 60000 | Shotgun | Wave13ShotgunB | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave13B | XAIGroupSpawner_97 | 17 | 29702.7, -761.8, -4431.9 | 60000 | Shotgun | Wave13ShotgunB | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave13B | XAIGroupSpawner_98 | 17 | 29702.7, -1347.8, -4431.9 | 60000 | Shotgun | Wave13ShotgunB | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave13B | XAIGroupSpawner_101 | 17 | 28912.7, -1956.8, -4431.9 | 60000 | Shotgun | Wave13ShotgunB | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave13B | XAIGroupSpawner_104 | 17 | 29303.7, -810.8, -4431.9 | 60000 | MachineGunner | Wave13GunnerB, Wave13GunnerB2 | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave13C | XAIGroupSpawner_90 | 18 | 28305.7, -4530.8, -4557.9 | 60000 | Shotgun | Wave13ShotgunC | AIAppearance_Combat_Short_VP_T3 |
| Emp_Wave13C | XAIGroupSpawner_100 | 18 | 28849.7, -4200.8, -4557.9 | 60000 | MachineGunner | Wave13GunnerC | AIAppearance_Combat_Med_VP_T3 |
| Emp_Wave13C | XAIGroupSpawner_102 | 18 | 28912.7, -3436.8, -4557.9 | 60000 | HandCannon | Wave13ShotgunC | AIAppearance_Combat_HC_VP_T3 |
| Emp_Wave13C | XAIGroupSpawner_103 | 18 | 28743.7, -4530.8, -4557.9 | 60000 | HandCannon | Wave13ShotgunC | AIAppearance_Combat_HC_VP_T3 |

**Dead spawners** (`XAIDeadSpawner`). Siren-revivable corpses, bForceSpawn True, Faction Founders, SpawnFloatingSectionGuid set.

| Level | Spawner | PawnArch | PawnLabels |
|---|---|---|---|
| DLCA_EMP_Game (wave 9, SpawnAI_20) | XAIDeadSpawner_0.._5 | DLCA_Arc_MachineGunner.DLCA_MachineGunner_Pawn | ZepCorpse, Corpse |
| DLCA_EMP_Brg8Corpse | _0, _2, _18 | DLCA_Arc_MachineGunner.DLCA_MachineGunner_Pawn | Brg8Corpse, Corpse |
| DLCA_EMP_Brg8Corpse | _1 | DLCA_Arc_Shotgun.DLCA_ShotgunBeta_Pawn | Brg8Corpse, Corpse |
| DLCA_EMP_Brg9Corpse | _3, _4 | MachineGunner_Pawn | Brg9Corpse, Corpse |
| DLCA_EMP_Brg9Corpse | _5 | ShotgunBeta_Pawn | Brg9Corpse, Corpse |
| DLCA_EMP_Brg9Corpse | _18 | DLCA_Arc_Flakman.DLCA_Flakman_Pawn | Brg9Corpse, Corpse |
| DLCA_EMP_Brg10Corpse | _0, _18 | MachineGunner_Pawn | Brg9Corpse (sic), Corpse |
| DLCA_EMP_Brg10Corpse | _4 | Flakman_Pawn | Brg9Corpse (sic), Corpse |

How found: `pkg.py props <lvl> 'PersistentLevel\.XAIDeadSpawner_\d+$'`; back-traces of each corpse level's `XSeqAct_SpawnAI_0` (LevelLoaded → Delay). Brg8Corpse is also triggered by 'Brg10CompletedFirstPass'.

### TWN waves (2c)

**Spawner kind:**
- `XSeqAct_SpawnAI` with var 'AI Spawner(s)' = `XAIScriptedSpawner_*` (in `DLCA_TWN_Game`, 111 exports, 95 used live), 'Scenario' = `XAIScenarioActor_Wave_N`.
- Spawner props: `bForceSpawn True`; `SpawnInfo {PawnArch, PawnLabels, PawnAppearanceOverride Arc_XAIAppearanceOverrides.AIAppearance_*, bSpawnWithWeaponEquipped, Faction=Founders}`; `SpawnFloatingSectionGuid`; `XPrivateLocalLocation`; `XPrivateLocalRotation`.
- Counts are exact: one pawn per spawner, every spawner fires once (inferred from XAIScriptedSpawner semantics; it matches the ZEP run-time count style).
- Unused spawners: XAIScriptedSpawner_1, 11, 13, 15, 22, 27, 29, 30, 35, 41, 50, 57, 69, 72, 77, w1s3.

**Archetypes** (all in `DLCA_TWN_Game.xxx`, class XHuman, export index col 3): Short names used below: PistolBeta = `DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn`; MachineGunner = `DLCA_Arc_MachineGunner.DLCA_MachineGunner_Pawn`; Melee = `DLCA_Arc_Melee.DLCA_Melee_Pawn`; ShotgunBeta = `DLCA_Arc_Shotgun.DLCA_ShotgunBeta_Pawn`; Flakman = `DLCA_Arc_Flakman.DLCA_Flakman_Pawn`; MoCMan = `DLCA_Arc_MoCMan.DLCA_MoCMan_Pawn`; RPGBeta = `DLCA_Arc_RPG.DLCA_RPGBeta_Pawn`; Handyman = `DLCA_Arc_Handyman.DLCA_Handyman_Pawn`; Patriot = `DLCA_Arc_Patriot.DLCA_Patriot_Pawn`; Sniper = `DLCA_Arc_Sniper.DLCA_Sniper_Pawn`; HandCannonBeta = `DLCA_Arc_HandCannon.DLCA_HandCannonBeta_Pawn`; CarbineBeta = `DLCA_Arc_CarbineBeta.DLCA_CarbineBeta_Pawn`; DKBeta = `DLCA_Arc_DKBeta.DLCA_DKBeta_Pawn`. (editor: the archetype and parent archetype of every group are in "Enemy archetypes, spawn groups and directories (all arenas)", tables 1 and 2; this arena's copy of that table was merged there after checking that every row matches.)

**Compact table** (FS = `DLCA_TWN_FloatControl.TheWorld.PersistentLevel.XFloatingSection_N`):

| Wave | Archetypes x count | Total | Spawner kind (op → spawners) | Arrival |
|---|---|---|---|---|
| 1 | 3 PistolBeta, 2 MachineGunner, 1 Melee | 6 | SpawnAI_19 → 6 | Barge C (FS8) x3, Barge F (FS10) x3 |
| 2 | 3 PistolBeta, 3 MachineGunner, 1 ShotgunBeta | 7 | SpawnAI_20 → 7 | Barge B (FS7) x3, Barge G (FS11) x2, Barge H (FS15) x1, Rooftop (FS2) x1 |
| 3 | 3 MachineGunner, 2 PistolBeta, 2 Flakman | 7 | SpawnAI_34 → 4; SpawnAI_26 → 3 (on 'Wave3_SpawnBargeE') | Barge G x3, Rooftop x2; 2 at world positions on Barge E's path (no section) |
| 4 | 4 MachineGunner, 1 PistolBeta, 1 RPGBeta, 1 Melee, 1 MoCMan | 8 | SpawnAI_33 → 7 and SpawnAI_27 → 1 MoCMan, both fired at once by XSeqAct_ActivateScenario_4 (SpawnAI_33 'Finished' + 'Wave04_TeleportComplete' → XSeqAct_MemoryGate_3 → SeqAct_Delay_5 (0.5 s) → 'Barge D Alternate') | islands FS1 x3, FS2 x2, FS3 x1; Barge C x2 |
| 5 | 3 PistolBeta, 1 Handyman | 4 | SpawnAI_28 → 4 | Handyman on Barge F (FS10); pistols FS2, FS3, FS8 |
| 6 | 3 MachineGunner, 2 PistolBeta, 1 ShotgunBeta, 1 Patriot | 7 | SpawnAI_29 → 7 | Barge C x3, Barge B x3, Patriot on Rooftop |
| 7 | 2 Flakman, 2 Sniper, 1 PistolBeta, 1 MoCMan | 6 | SpawnAI_11 → 6 | FS10, FS8, FS2, FS1, FS7, FS3 (one each) |
| 8 | 3 HandCannonBeta, 2 CarbineBeta, 1 RPGBeta, 1 Flakman | 7 | SpawnAI_17 → 7 | Barge G x3, Barge E (FS4) x2, Barge F x2 |
| 9 | 3 DKBeta, 2 RPGBeta, 1 MachineGunner | 6 | SpawnAI_18 → 6 | Barge E x2, Barge F x2, Barge B x2 |
| 10 | 4 MachineGunner, 2 RPGBeta, 1 DKBeta, 1 Sniper | 8 | SpawnAI_31 → 8 | Hotel (FS1) x6, Rooftop x2 |
| 11 | 2 Melee, 2 Flakman, 1 RPGBeta, 1 DKBeta | 6 | SpawnAI_10 → 2, then SpawnAI_35 → 4 (on SpawnAI_10 Finished) | FS1, FS2, Atrium (FS3) x4 |
| 12 | 4 CarbineBeta, 2 DKBeta, 2 MachineGunner | 8 | SpawnAI_1 → 8 (after 'Wave12_LOADED', XSeqAct_MemoryGate_9) | Atrium x4, Hotel x2, Rooftop x2 |
| 13 | 2 Patriot, 2 Sniper | 4 | SpawnAI_5 → 4 (after 'Wave13_LOADED', XSeqAct_MemoryGate_10) | FS2, FS3, Barge G, Barge B |
| 14 | 3 RPGBeta, 3 MachineGunner, 2 ShotgunBeta | 8 | SpawnAI_32 → 8 | Atrium x4, Rooftop x3, Hotel x1 |
| 15 | 2 DKBeta, 1 Handyman | 3 | SpawnAI_30 → 3 (XSeqAct_ActivateScenario_11, XSeqAct_MemoryGate_8) | Rooftop x2 (Handyman, DK), Hotel x1 |

**Arrival details:**
- "Barge X" pawns spawn on the barge's inner floating section, which rides its outer section along a Matinee path ('Barge X START' in FloatControl).
- `XSeqAct_SoftMoveAI` (LabelsToFilter e.g. 'Barge C') then moves them off when the barge docks.
- "nonbarge" pawns spawn directly on the islands or on sections without a barge move.
- No skyline, gunship or tear arrivals were found.

**Data quirks:**
- Wave 11 spawners carry PawnLabels 'Wave 15', but their op's Scenario is `XAIScenarioActor_Wave_11`.
- Wave 4's MoCMan (XAIScriptedSpawner_92) has PawnLabels [MOC] only.
- XAIScriptedSpawner_33 and _32 (wave 5) have AIRole `Arc_XAIRoles.Flusher`.

**Per-spawner table** (location = XPrivateLocalLocation, local to the section shown; yaw in 65536 units, normalised to 0..65535: raw values can be larger or negative, e.g. XAIScriptedSpawner_33 raw 81764 = 16228):

| Wave | SpawnAI op | Spawner (XAIScriptedSpawner_*) | Archetype (DLCA_Arc_*.DLCA_*_Pawn) | PawnLabels | Local location | Yaw | Section |
|---|---|---|---|---|---|---|---|
| 1 | XSeqAct_SpawnAI_19 | 38 | MachineGunner | [MG, 'Barge C', 'Wave 1'] | (7244.0, -3214.1, -2707.9) | 25892 | FS8 Barge C |
| 1 | XSeqAct_SpawnAI_19 | w1s2 | PistolBeta | [Pistol, 'Barge F', 'Wave 1'] | (2247.9, -5923.6, -2757.9) | 14156 | FS10 Barge F |
| 1 | XSeqAct_SpawnAI_19 | w1s1 | PistolBeta | [Pistol, 'Barge F', 'Wave 1'] | (782.4, -5862.7, -2757.9) | 16208 | FS10 Barge F |
| 1 | XSeqAct_SpawnAI_19 | 21 | PistolBeta | [Pistol, 'Barge C', 'Wave 1'] | (6171.4, -4348.7, -2707.9) | 25312 | FS8 Barge C |
| 1 | XSeqAct_SpawnAI_19 | w1s4 | MachineGunner | [MG, 'Barge F', 'Wave 1'] | (1839.2, -6353.3, -2757.9) | 11180 | FS10 Barge F |
| 1 | XSeqAct_SpawnAI_19 | 14 | Melee | [Melee, 'Barge C', 'Wave 1'] | (5890.1, -4491.0, -2707.9) | 26056 | FS8 Barge C |
| 2 | XSeqAct_SpawnAI_20 | 10 | PistolBeta | [Pistol, 'Barge G', 'Wave 2'] | (99.2, -8543.1, -5825.9) | 61928 | FS11 Barge G |
| 2 | XSeqAct_SpawnAI_20 | 12 | MachineGunner | [MG, 'Barge H', 'Wave 2'] | (3521.0, -5849.8, -5633.9) | 33000 | FS15 Barge H |
| 2 | XSeqAct_SpawnAI_20 | 18 | PistolBeta | [Pistol, 'Barge B', 'Wave 2'] | (6342.7, -7341.7, -4915.9) | 21288 | FS7 Barge B |
| 2 | XSeqAct_SpawnAI_20 | 16 | ShotgunBeta | [Shotgun, 'Barge B', 'Wave 2'] | (6603.5, -6038.1, -4915.9) | 49968 | FS7 Barge B |
| 2 | XSeqAct_SpawnAI_20 | 3 | PistolBeta | [Pistol, Rooftop, 'Wave 2'] | (1870.6, -9174.6, -6480.3) | 49744 | FS2 Rooftop |
| 2 | XSeqAct_SpawnAI_20 | 19 | MachineGunner | [MG, 'Barge G', 'Wave 2'] | (60.5, -9847.3, -5825.9) | 51976 | FS11 Barge G |
| 2 | XSeqAct_SpawnAI_20 | 17 | MachineGunner | [MG, 'Barge B', 'Wave 2'] | (6244.5, -7626.0, -4915.9) | 34712 | FS7 Barge B |
| 3 | XSeqAct_SpawnAI_34 | 20 | MachineGunner | [MG, 'Barge G', 'Wave 3'] | (-48.4, -8668.9, -5825.9) | 63272 | FS11 Barge G |
| 3 | XSeqAct_SpawnAI_34 | w1s5 | PistolBeta | [Pistol, 'Barge G', 'Wave 3'] | (291.2, -8329.2, -5825.9) | 3464 | FS11 Barge G |
| 3 | XSeqAct_SpawnAI_34 | w1s7 | MachineGunner | [MG, Rooftop, 'Wave 3'] | (3604.1, -8087.7, -7119.9) | 16140 | FS2 Rooftop |
| 3 | XSeqAct_SpawnAI_34 | w1s6 | Flakman | [Flak, 'Barge G', 'Wave 3'] | (227.1, -9945.0, -5825.9) | 520 | FS11 Barge G |
| 3 | XSeqAct_SpawnAI_26 | 5 | PistolBeta | [Pistol, 'Barge E', 'Wave 3'] | (6097.0, -29154.1, -3421.0) | 60456 | none (world) |
| 3 | XSeqAct_SpawnAI_26 | 4 | Flakman | [Flak, 'Barge E', 'Wave 3'] | (2008.2, -9473.2, -7231.9) | 14084 | FS2 Rooftop |
| 3 | XSeqAct_SpawnAI_26 | 2 | MachineGunner | [MG, 'Barge E', 'Wave 3'] | (6005.8, -29536.9, -3384.6) | 1736 | none (world) |
| 4 | XSeqAct_SpawnAI_33 | 97 | MachineGunner | [MG, nonbarge, 'Wave 4'] | (3904.4, -7894.5, -7119.9) | 48800 | FS2 Rooftop |
| 4 | XSeqAct_SpawnAI_33 | 94 | PistolBeta | [Pistol, 'Barge C', 'Wave 4'] | (5908.1, -3998.6, -2707.9) | 48800 | FS8 Barge C |
| 4 | XSeqAct_SpawnAI_33 | 98 | RPGBeta | [RPG, nonbarge, 'Wave 4'] | (3717.1, -8273.6, -7119.9) | 400 | FS2 Rooftop |
| 4 | XSeqAct_SpawnAI_33 | 95 | MachineGunner | [MG, nonbarge, 'Wave 4'] | (8495.4, -6092.0, -6156.8) | 33120 | FS1 Hotel |
| 4 | XSeqAct_SpawnAI_33 | 99 | Melee | [Melee, 'Barge C', 'Wave 4'] | (6907.1, -2777.0, -2707.9) | 48800 | FS8 Barge C |
| 4 | XSeqAct_SpawnAI_33 | 93 | MachineGunner | [MG, nonbarge, 'Wave 4'] | (11329.5, -5105.3, -6093.9) | 48800 | FS1 Hotel |
| 4 | XSeqAct_SpawnAI_33 | 96 | MachineGunner | [MG, nonbarge, 'Wave 4'] | (2108.0, -640.5, -3744.4) | 56896 | FS3 Atrium |
| 4 | XSeqAct_SpawnAI_27 | 92 | MoCMan | [MOC] | (13554.1, -6186.3, -6158.2) | 48800 | FS1 Hotel |
| 5 | XSeqAct_SpawnAI_28 | 78 | Handyman | [Handyman, nonbarge, 'Wave 5'] | (2150.5, -6071.6, -2757.9) | 49136 | FS10 Barge F |
| 5 | XSeqAct_SpawnAI_28 | 33 | PistolBeta | [Short, nonbarge, 'Wave 5'] | (1654.8, -9228.6, -6480.3) | 16228 | FS2 Rooftop |
| 5 | XSeqAct_SpawnAI_28 | 31 | PistolBeta | [Short, nonbarge, 'Wave 5'] | (2024.2, -2343.4, -3844.9) | 52352 | FS3 Atrium |
| 5 | XSeqAct_SpawnAI_28 | 32 | PistolBeta | [Short, nonbarge, 'Wave 5'] | (5992.8, -4351.1, -2707.9) | 49976 | FS8 Barge C |
| 6 | XSeqAct_SpawnAI_29 | 62 | PistolBeta | [Pistol, 'Barge C', 'Wave 6'] | (6765.9, -3034.6, -2707.9) | 48640 | FS8 Barge C |
| 6 | XSeqAct_SpawnAI_29 | 64 | MachineGunner | [MG, 'Barge B', 'Wave 6'] | (6297.4, -6093.7, -4915.9) | 62528 | FS7 Barge B |
| 6 | XSeqAct_SpawnAI_29 | 68 | ShotgunBeta | [Shotgun, 'Barge C', 'Wave 6'] | (6155.3, -4180.2, -2707.9) | 39904 | FS8 Barge C |
| 6 | XSeqAct_SpawnAI_29 | 65 | Patriot | [Patriot, nonbarge, 'Wave 6'] | (1616.9, -8693.2, -6480.3) | 50440 | FS2 Rooftop |
| 6 | XSeqAct_SpawnAI_29 | 66 | MachineGunner | [MG, 'Barge B', 'Wave 6'] | (6730.7, -7210.2, -4915.9) | 40220 | FS7 Barge B |
| 6 | XSeqAct_SpawnAI_29 | 67 | MachineGunner | [MG, 'Barge C', 'Wave 6'] | (7050.5, -3475.1, -2707.9) | 36096 | FS8 Barge C |
| 6 | XSeqAct_SpawnAI_29 | 63 | PistolBeta | [Pistol, 'Barge B', 'Wave 6'] | (6448.7, -7387.2, -4915.9) | 62528 | FS7 Barge B |
| 7 | XSeqAct_SpawnAI_11 | 70 | Flakman | [Flak, 'Barge F', 'Wave 7'] | (787.1, -6319.9, -2757.9) | 25216 | FS10 Barge F |
| 7 | XSeqAct_SpawnAI_11 | 71 | Flakman | [Flak, 'Barge C', 'Wave 7'] | (6588.6, -4117.7, -2707.9) | 25216 | FS8 Barge C |
| 7 | XSeqAct_SpawnAI_11 | 73 | PistolBeta | [Pistol, 'Wave 7'] | (1510.3, -9228.2, -6480.3) | 61184 | FS2 Rooftop |
| 7 | XSeqAct_SpawnAI_11 | 74 | Sniper | [Sniper, nonbarge, 'Wave 7'] | (13483.5, -6001.8, -6157.1) | 32576 | FS1 Hotel |
| 7 | XSeqAct_SpawnAI_11 | 76 | Sniper | [Sniper, 'Barge B', 'Wave 7'] | (6247.0, -7385.2, -4915.9) | 32056 | FS7 Barge B |
| 7 | XSeqAct_SpawnAI_11 | 75 | MoCMan | [nonbarge, Wave7_MoC] | (1318.2, -4118.7, -4670.2) | 25216 | FS3 Atrium |
| 8 | XSeqAct_SpawnAI_17 | 51 | RPGBeta | [nonbarge, 'Wave 8'] | (332.2, -12686.3, -5647.9) | 8496 | FS4 Barge E |
| 8 | XSeqAct_SpawnAI_17 | 25 | HandCannonBeta | [nonbarge, 'Wave 8'] | (1258.6, -13792.5, -5647.9) | 7040 | FS4 Barge E |
| 8 | XSeqAct_SpawnAI_17 | 56 | CarbineBeta | [nonbarge, 'Wave 8'] | (-359.6, -8256.5, -5825.9) | 64160 | FS11 Barge G |
| 8 | XSeqAct_SpawnAI_17 | 52 | HandCannonBeta | [nonbarge, 'Wave 8'] | (733.9, -5957.8, -2757.9) | 64160 | FS10 Barge F |
| 8 | XSeqAct_SpawnAI_17 | 55 | CarbineBeta | [nonbarge, 'Wave 8'] | (235.1, -9642.6, -5825.9) | 64160 | FS11 Barge G |
| 8 | XSeqAct_SpawnAI_17 | 53 | HandCannonBeta | [nonbarge, 'Wave 8'] | (2130.1, -5832.1, -2757.9) | 64160 | FS10 Barge F |
| 8 | XSeqAct_SpawnAI_17 | 54 | Flakman | [nonbarge, 'Wave 8'] | (94.9, -9925.1, -5825.9) | 64160 | FS11 Barge G |
| 9 | XSeqAct_SpawnAI_18 | 34 | DKBeta | [nonbarge, 'Wave 9'] | (1062.7, -13027.7, -5647.9) | 27172 | FS4 Barge E |
| 9 | XSeqAct_SpawnAI_18 | 80 | MachineGunner | [nonbarge, 'Wave 9'] | (598.3, -5991.9, -2757.9) | 16284 | FS10 Barge F |
| 9 | XSeqAct_SpawnAI_18 | 28 | RPGBeta | [nonbarge, 'Wave 9'] | (6589.3, -7361.1, -4915.9) | 62528 | FS7 Barge B |
| 9 | XSeqAct_SpawnAI_18 | 39 | RPGBeta | [nonbarge, 'Wave 9'] | (1309.1, -13321.2, -5647.9) | 20400 | FS4 Barge E |
| 9 | XSeqAct_SpawnAI_18 | 81 | DKBeta | [nonbarge, 'Wave 9'] | (2217.6, -6368.5, -2757.9) | 17628 | FS10 Barge F |
| 9 | XSeqAct_SpawnAI_18 | 40 | DKBeta | ['Barge B', 'Wave 9'] | (6517.8, -6013.1, -4915.9) | 16680 | FS7 Barge B |
| 10 | XSeqAct_SpawnAI_31 | 84 | RPGBeta | [nonbarge, 'Wave 10'] | (10936.6, -6916.0, -6093.9) | 25216 | FS1 Hotel |
| 10 | XSeqAct_SpawnAI_31 | 85 | MachineGunner | [nonbarge, 'Wave 10'] | (11192.8, -6861.2, -6093.9) | 25216 | FS1 Hotel |
| 10 | XSeqAct_SpawnAI_31 | 86 | MachineGunner | [nonbarge, 'Wave 10'] | (3989.0, -7009.1, -7119.9) | 46688 | FS2 Rooftop |
| 10 | XSeqAct_SpawnAI_31 | 87 | DKBeta | [nonbarge, 'Wave 10'] | (11658.7, -5100.3, -6087.5) | 25216 | FS1 Hotel |
| 10 | XSeqAct_SpawnAI_31 | 88 | MachineGunner | [nonbarge, 'Wave 10'] | (10659.4, -5097.7, -6093.9) | 25216 | FS1 Hotel |
| 10 | XSeqAct_SpawnAI_31 | 90 | MachineGunner | [nonbarge, 'Wave 10'] | (3633.0, -6867.8, -7119.9) | 25216 | FS2 Rooftop |
| 10 | XSeqAct_SpawnAI_31 | 91 | RPGBeta | [nonbarge, 'Wave 10'] | (13637.4, -5865.8, -6158.7) | 15752 | FS1 Hotel |
| 10 | XSeqAct_SpawnAI_31 | 89 | Sniper | [nonbarge, 'Wave 10'] | (8043.6, -6174.3, -6155.0) | 25216 | FS1 Hotel |
| 11 | XSeqAct_SpawnAI_10 | 24 | Melee | [nonbarge, 'Wave 15'] | (10425.1, -7277.6, -6093.9) | 15936 | FS1 Hotel |
| 11 | XSeqAct_SpawnAI_10 | 23 | Flakman | [nonbarge, 'Wave 15'] | (6530.1, -11247.6, -6601.9) | 15936 | FS2 Rooftop |
| 11 | XSeqAct_SpawnAI_35 | 60 | Flakman | [nonbarge, 'Wave 15'] | (1682.5, -405.8, -3738.7) | 15936 | FS3 Atrium |
| 11 | XSeqAct_SpawnAI_35 | 49 | RPGBeta | [nonbarge, 'Wave 15'] | (-1532.1, -655.0, -4076.0) | 24032 | FS3 Atrium |
| 11 | XSeqAct_SpawnAI_35 | 61 | Melee | [nonbarge, 'Wave 15'] | (5474.1, -898.6, -4074.7) | 61216 | FS3 Atrium |
| 11 | XSeqAct_SpawnAI_35 | 58 | DKBeta | [nonbarge, 'Wave 15'] | (3479.7, -1825.9, -3714.6) | 15936 | FS3 Atrium |
| 12 | XSeqAct_SpawnAI_1 | 103 | DKBeta | [DK, 'Wave 12'] | (2071.2, 1979.0, -3261.0) | 24032 | FS3 Atrium |
| 12 | XSeqAct_SpawnAI_1 | 104 | CarbineBeta | [nonbarge, 'Wave 12'] | (10986.3, -3482.8, -6153.2) | 24032 | FS1 Hotel |
| 12 | XSeqAct_SpawnAI_1 | 105 | CarbineBeta | [nonbarge, 'Wave 12'] | (-805.7, -516.0, -4109.3) | 15936 | FS3 Atrium |
| 12 | XSeqAct_SpawnAI_1 | 106 | MachineGunner | [nonbarge, 'Wave 12'] | (1574.5, -3959.0, -4661.2) | 59616 | FS3 Atrium |
| 12 | XSeqAct_SpawnAI_1 | 100 | DKBeta | [DK, 'Wave 12'] | (2426.8, -7713.5, -7231.9) | 15936 | FS2 Rooftop |
| 12 | XSeqAct_SpawnAI_1 | 102 | CarbineBeta | [nonbarge, 'Wave 12'] | (11073.8, -6977.6, -6093.9) | 15936 | FS1 Hotel |
| 12 | XSeqAct_SpawnAI_1 | 101 | CarbineBeta | [nonbarge, 'Wave 12'] | (1030.1, 172.6, -3720.0) | 15936 | FS3 Atrium |
| 12 | XSeqAct_SpawnAI_1 | 107 | MachineGunner | [nonbarge, 'Wave 12'] | (4734.4, -7025.9, -7119.9) | 15936 | FS2 Rooftop |
| 13 | XSeqAct_SpawnAI_5 | 82 | Patriot | [nonbarge, Patriot, 'Wave 13', PatriotPatrol] | (6678.9, -8525.5, -6601.9) | 49488 | FS2 Rooftop |
| 13 | XSeqAct_SpawnAI_5 | 26 | Patriot | [nonbarge, Patriot, 'Wave 13'] | (4908.5, -1226.6, -4105.4) | 48940 | FS3 Atrium |
| 13 | XSeqAct_SpawnAI_5 | 37 | Sniper | [nonbarge, Patriot, 'Wave 13'] | (-33.5, -10021.3, -5825.9) | 49448 | FS11 Barge G |
| 13 | XSeqAct_SpawnAI_5 | 79 | Sniper | [nonbarge, Handy, 'Wave 13'] | (6256.0, -6378.6, -4915.9) | 49920 | FS7 Barge B |
| 14 | XSeqAct_SpawnAI_32 | 46 | RPGBeta | [nonbarge, 'Wave 14'] | (10659.4, -3978.7, -6156.2) | 25216 | FS1 Hotel |
| 14 | XSeqAct_SpawnAI_32 | 48 | MachineGunner | [nonbarge, 'Wave 14'] | (6594.4, -10796.7, -6601.9) | 25216 | FS2 Rooftop |
| 14 | XSeqAct_SpawnAI_32 | 45 | RPGBeta | [nonbarge, 'Wave 14'] | (6054.4, -1314.7, -4076.3) | 25216 | FS3 Atrium |
| 14 | XSeqAct_SpawnAI_32 | 43 | MachineGunner | [nonbarge, 'Wave 14'] | (4876.4, 389.3, -4108.1) | 25216 | FS3 Atrium |
| 14 | XSeqAct_SpawnAI_32 | 42 | RPGBeta | [nonbarge, 'Wave 14'] | (6572.4, -9758.7, -6601.9) | 25216 | FS2 Rooftop |
| 14 | XSeqAct_SpawnAI_32 | 44 | MachineGunner | [nonbarge, 'Wave 14'] | (764.4, -457.7, -3723.1) | 25216 | FS3 Atrium |
| 14 | XSeqAct_SpawnAI_32 | 36 | ShotgunBeta | [nonbarge, 'Wave 14'] | (2266.4, -2671.7, -4063.7) | 25216 | FS3 Atrium |
| 14 | XSeqAct_SpawnAI_32 | 47 | ShotgunBeta | [nonbarge, 'Wave 14'] | (3904.4, -10031.7, -7119.9) | 25216 | FS2 Rooftop |
| 15 | XSeqAct_SpawnAI_30 | 59 | Handyman | [nonbarge, Handy, 'Wave 15'] | (3088.3, -11059.2, -7119.9) | 3680 | FS2 Rooftop |
| 15 | XSeqAct_SpawnAI_30 | 0 | DKBeta | [nonbarge, DK, 'Wave 15'] | (10844.1, -5211.4, -6093.9) | 18080 | FS1 Hotel |
| 15 | XSeqAct_SpawnAI_30 | 83 | DKBeta | [nonbarge, DK, 'Wave 15'] | (6797.1, -10544.4, -6601.9) | 18080 | FS2 Rooftop |

**Scenario actors** (`DLCA_TWN_Game.TheWorld.PersistentLevel.XAIScenarioActor_Wave_1..15`, exports 27099-27113; all near (9565..11777, -6376, -1061)):

| Wave | TacticName(s) | Tactical-group PawnLabelNames |
|---|---|---|
| 1 | Atrium | 'Barge C' ; 'Barge F' ; 'Wave 1' (Flusher role, Arc_XAIRoles.Flusher, MaxOccupancy 1) |
| 2 | Rooftop | 'Wave 2' x3 ; 'Barge B' ; 'Barge G' ; 'Barge H' |
| 3 | Rooftop | 'Wave 3' x4 ; 'Barge E', Flak ; 'Barge G', Flak |
| 4 | 'Geo Config 2' | 'Wave 4' x4 |
| 5 | 'Wave 5 Tactic' | 'Wave 5' |
| 6 | 'Wave 6 Tactic', Flusher | 'Wave 6' x3 ; 'Barge B' ; 'Barge C' ; Patriot |
| 7 | 'Wave 7 Tactic' | Wave7_MoC ; 'Wave 7' x3 ; 'Barge B' ; 'Barge C' ; 'Barge F' |
| 8, 10, 11, 12, 14 | Atrium | 'Wave N' |
| 9, 15 | Atrium, Rooftop, Hotel | 'Wave N' |
| 13 | Atrium | 'Wave 13' ; 'Wave 13', PatriotPatrol |

- Groups use `SpatialRestrictionRef weak:DLCA_TWN_Kyn...XAISpatialRestriction_*` (e.g. XAISpatialRestriction_Barge_C, XAISpatialRestriction_AT_Full).

**Wave life cycle** (all in `DLCA_TWN_Game.TheWorld.PersistentLevel.Main_Sequence` unless prefixed):
1. Start. `StartWaveNN` listener, by wave 1-15: XSeqEvent_RemoteEvent_37, 69, 39, 40, 41, 42, 43, 51, 45, 46, 10, 48, 49, 50, 47.
   - It fires XSeqAct_ActivateScenario_N (Scenario `XAIScenarioActor_Wave_N`) → XSeqAct_SpawnAI_* → 'Finished' → `'Wave N AI Spawned'`, plus 'Barge X START' to FloatControl.
   - Wave 1 also sends 'Hide Balloon Tears' and streams barges C/F first (MLS_33 Finished → 'Barge C START', 'Barge F START' → SeqAct_AndGate_0 → ActivateScenario_0).
   - Scenario activators by wave: ActivateScenario_0, 2, 3, 4, 5, 6, 7, 8, 9, 10, 1, 12, 13, 14, 11.
2. Enemies-left HUD (display only). `Display_Remaining_AIs_In_Current_Wave.XSeqEvent_RemoteEvent_*` ('Wave N AI Spawned') and `.XSeqAct_AITacticPattern_0` and `_2.._15` (15 ops; there is no `_1`) 'AI Killed by anything' each feed `.XSeqAct_CountObjects_1.._15` (XSeqVar_ScenarioAIs) → `.XSeqAct_DLCA_UpdateEnemiesLeft_*` (input 0 'Set Enemies Left', var 'Number of Enemies'). Example: `.XSeqEvent_RemoteEvent_22` 'Wave 15 AI Spawned' → `.XSeqAct_CountObjects_2` (Wave_15) → `.XSeqAct_DLCA_UpdateEnemiesLeft_0` → `.SeqCond_CompareInt_4`.
   - When 1 is left → `.XSeqAct_ActivateRemoteEvent_125` 'StartFinalAICallout'.
3. Difficulty. `'TWN_SetModifiers'` → `Sequence_3` (DLCA_CashDifficultyMods) → `SeqAct_Switch_3[CurrentWave]` → XSeqAct_ModifyWorldAILevel 64, 69, 74, ..., 129, 135 for waves 1-15.
4. Completion: XSeqAct_AITacticPattern_N (ScenarioRef Wave_W) 'AI Killed by anything' → XSeqAct_CountObjects_N → SeqCond_CompareInt == 0 → gate → SeqAct_Gate_75 → SeqAct_Switch_5:

| Wave | TacticPattern | CountObjects | CompareInt | Gate | Switch_5 link → 'Scenario WN DEACTIVATE' op |
|---|---|---|---|---|---|
| 1 | 16 | 16 | 16 | 87 | XSeqAct_ActivateRemoteEvent_172 |
| 2 | 17 | 17 | 1 | 72 | _190 |
| 3 | 18 | 18 | 7 | 77 | _182 |
| 4 | 19 | 19 | 8 | 78 | _184 |
| 5 | 21 | 21 | 10 | 93 | _183 |
| 6 | 20 | 20 | 14 | 0 (+ CompareInt_11 == 1 → Gate_94 → Wave6_Flusher) | _185 |
| 7 | 25 | 25 | 15 | 96 | _125 |
| 8 | 24 | 24 | 3 | 95 | _187 |
| 9 | 22 | 22 | 12 | 88 | _186 |
| 10 | 23 | 23 | 13 | 89 | _188 |
| 11 | 30 | 30 | 9 | 79 | _181 |
| 12 | 26 | 26 | 5 | 85 | _26 |
| 13 | 27 | 27 | 6 | 76 | _25 |
| 14 | 29 | 29 | 4 | 84 | _166 |
| 15 | 28 | 28 | 2 | 73 | _24 'Achievement - TWN Waves Complete' |

   - Each wave gate is opened by 'Scenario W(N-1) DEACTIVATE' and closed by 'Scenario WN DEACTIVATE'. Wave 1's Gate_87 starts open (class default `Engine.Default__SeqAct_Gate` bOpen=True); the other 14 have bOpen=False.
   - `SeqAct_Gate_75` and `SeqAct_Gate_90` keep the default bOpen=True; Gate_75's 'Open/Close Wave End Counter' senders are dead.
   - `SeqAct_Switch_5` has no Index var, so it counts up from Link 1 (class defaults Indices=[1], IncrementAmount=1).
   - Each TacticPattern also feeds `XSeqAct_ReapplyCurrentScenarioEntry_*`.
5. Then → `SeqAct_Gate_90` → `SeqAct_Delay_7` (0.1 s) → `XSeqAct_ActivateRemoteEvent_82` `'WaveComplete'`. Listeners: `DLCA_TWN_Armory_Item` XSeqEvent_RemoteEvent_6; `DLCA_TWN_Sound_Global` XSeqEvent_RemoteEvent_29 (→ Sequence_2 'Stop'); `DLCA_TWN_Game` `BlueRibbonChallenge.Sequence_0.XSeqEvent_RemoteEvent_3` (bEnabled=False until enabled). (`DLCA_Sound_Global` is not streamed in TWN: its LevelStreaming entries are only in DLCA_BW_P and DLCA_EMP_P.)
6. Blue Ribbon Challenge (optional score bonus): `BlueRibbonChallenge.XSeqEvent_RemoteEvent_104` ('StartWave01') etc. → `XSeqAct_InstancePattern_*` → 'ChallengeFailed'/'ChallengeSucceeded'. It does not gate waves.

How found:
- `ktrace.py trace DLCA_TWN_Game XSeqEvent_RemoteEvent_<N>` (tw_01..15.txt);
- `pkg.py props DLCA_TWN_Game.xxx 'XAIScriptedSpawner|XAIScenarioActor'`;
- scratch `wt2.py` (spawner table) and `tact.py`;
- export index for archetype classes.

### Enemy archetypes, spawn groups and directories (all arenas)

Summary: "Arena summaries > Enemies". Tables 1-6 below are the full reference.

#### 1. Master table: enemy pawn archetypes (sorted by kind)

All rows: pawn class `XHuman`; controller class `XAIController`; `BaseShieldCapacity = 0` (from `Arc_XBasePawns.XBaseHuman`); archetype default `Faction = Founders` (from `Arc_XAIBase.XAI_HumanBase_Pawn`, spawners override it); `HealthGrowth = 1`. Archetype chain for every row: `<DLCA archetype> <- <parent> <- Arc_XAIBase.XAI_HumanBase_Pawn <- Arc_XBasePawns.XBaseHuman` (HandCannon goes through `Arc_XAIPistol.XAI_PistolBeta_Pawn`, Sniper through `Arc_XAIMachineGunner.XAI_GunnerBeta_Pawn`, the tear Patriot through `Arc_XAIPatriot.Patriot_Pawn`). The base `Arc_XAIBase.XAI_HumanBase_Pawn` sets `BaseHealthMax = 200`, `HealthGrowth = 1.3`, `Faction = Founders`; `Arc_XBasePawns.XBaseHuman` sets `Faction = 'True Neutral'`.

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

Controller archetype parents (all class `XAIController`): `DLCA_*_Controller <- Arc_XAI<X>.*_Controller <- Arc_XAIBase.XAI_HumanBase_Controller`; five DLCA controllers parent directly to `Arc_XAIBase.XAI_HumanBase_Controller`: `DLCA_Arc_Handyman.DLCA_Handyman_Controller`, `DLCA_Arc_Melee.DLCA_MeleeBeta_Controller`, `DLCA_Arc_MoCMan.DLCA_MoCMan_Controller`, `DLCA_Arc_Shotgun.DLCA_ShotgunBeta_Controller`, `DLCA_Arc_Siren.DLCA_Siren_Controller` (note the Melee one is named `DLCA_MeleeBeta_Controller`, not `DLCA_Melee_Controller`). `Arc_XAIDKBeta.DKBeta_Controller <- Arc_XAIMelee.XAI_MeleeBeta_Controller`. (Verifier: "four" corrected to five; a zero-width character inside the ShotgunBeta name was removed.)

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
| `bKillSelfAfterMesmerize` | True | the base `Arc_XAI*` pawns of Pistol, MachineGunner, Carbine, Melee, RPG, Shotgun, Flakman (HandCannon inherits it from `Arc_XAIPistol`, Sniper from `Arc_XAIMachineGunner`) | Melee, Pistol, HandCannon, MachineGunner, Carbine, Shotgun, Sniper, RPG, Flakman. Not set (default) on DKBeta, MoCMan, Patriot, Handyman, Siren |
| `bCanBeMeleeExecuted` | False | base pawn | DKBeta, Patriot, Handyman, Siren |
| `bMesmerizeOnHacked` / `bChangeFactionOnHacked` / `FactionToSetOnHacked` / `HackMesmerizeLevel` | True / True / `Mesmerized` / 1 | `Arc_XAIPatriot.Patriot_Pawn` | Patriot (both) |
| `bCanBeLiftedByRollingThunder` | False | `Arc_XAIPatriot.Patriot_Pawn` | Patriot (both) |
| `AggroToAddWhenMesmerizeWearsOff` | 1000 | `Arc_XAIHandyman.CoreParts.Handyman_Pawn` | Handyman |

A possessed pawn keeps its archetype and class; only its faction changes (run-time `FactionID` / `MesmerizedFactionID`, both non-Edit bytes on `XPawn`), so "is this an enemy" needs a faction check or the game's own count, not the archetype alone.

How found: `LC_ALL=C grep '^DLC.DLCA' exports_index.tsv`, then `awk` on class column for `XHuman|XPawn|XHumanoid|XTurret|XDLC2Pawn|XDLCCPawn|XElizabethAggroDecoy|XSubstantiatableAISpawner`; `pkg.py props <pkg> '^<archetype>$' --depth 3` for each of the 76 distinct archetypes (raw in `p2_enemies/arch/`), chain resolved by `p2_enemies/table.py` (raw result `master_raw.txt`); class chains from `pkg.py class XHuman` and `pkg.py search`.

#### 2. Spawn groups (class `XAISpawnGroup`, single property `GroupAIs`)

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

#### 3. Spawn directories (class `XAISpawnDirectory`): what each spawn op creates

`XAISpawnDirectory.TierSpawnGroups[0]` = `{SpawnGroups = [...], TierName = SinglePlayerTier}` (one tier in all 78). A Kismet `XSeqAct_SpawnAI` has `SpawnDirectory` + `SpawnerCollection` (a name matched against `XAIGroupSpawner.SpawnerCollections`) and, separately, an `'AI Spawner(s)'` variable link (property `Spawners`, `XAIScriptedSpawner` objects); each directory entry is placed on a group spawner of that collection whose `SpawnGroupFilters` holds that group (inferred from the 1:1 match of directory contents and spawner filters in ZEP, BW and EMP; the matching code is native and not readable statically). Group names below omit the `DLCA_Arc_XAISpawnGroups.DLCA_F_` prefix and `_Group` suffix (Siren is `DLCA_Arc_XAISpawnGroups.DLCA_Siren_Group`).

**ZEP** (`DLCA_Arc_ZEP_SpawnDirectories.DLCA_ZEP_WaveNN`, in `DLCA_ZEP_P`; used by `DLCA_ZEP_Game...Main_Sequence.WaveNN.XSeqAct_SpawnAI_*` with collection `ZepCollection<N>` (16 `XSeqAct_SpawnAI` in `DLCA_ZEP_Game`: 14 with a directory + 2 in Wave10); spawners are the 69 `XAIRandomAppearanceGroupSpawner` actors in `DCLA_ZEP_Wave<N>`, all `Faction = 'Founders - Assasins'`; per package 5/6/5/6/1/6/6/4/6/-/4/4/8/5/3 for waves 1..15, i.e. one per directory entry except Wave13, which has 8 spawners (3 Carbine, 2 DevilsKiss, 1 Handyman, 2 MachineGunner filters) for a 3-entry directory):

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
| (no DLCA_ZEP_Wave10) | Wave10's two `XSeqAct_SpawnAI` ops have no directory: `...Main_Sequence.Wave10.XSeqAct_SpawnAI_2` links `DLCA_ZEP_Game.TheWorld.PersistentLevel.XAIScriptedSpawner_0/_1/_3/_4/_5` (`_0` = `DLCA_Siren_Pawn` label `ZepCenter`; `_1`, `_4` Carbine; `_3`, `_5` MachineGunner; all `'Founders - Assasins'`; output `Finished` -> `Wave10.XSeqAct_ActivateRemoteEvent_46`), and `Wave10.XSeqAct_SpawnAI_1` links `XAIDeadSpawner_0/_1/_2` (`DLCA_Melee_Pawn` corpses, override `Combat_Short_F_T2`, for the Siren to raise). Confirmed by the Kismet links (no longer inferred) | 5 + 3 corpses |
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

**EMP** (`DLCA_Arc_EMP_SpawnDirectories.*`, in `DLCA_EMP_Game`; note the one misnamed `DLC_EMP_Wave09B`; 28 `XSeqAct_SpawnAI` in `DLCA_EMP_Game...Main_Sequence`, one of them (`XSeqAct_SpawnAI_20`) without a directory: it links the 6 `DLCA_EMP_Game.TheWorld.PersistentLevel.XAIDeadSpawner_0..5` corpses, output `Finished` -> `XSeqAct_ActivateRemoteEvent_62`; spawners are 119 `XAIGroupSpawner` in `DLCA_EMP_Game`, all `Faction = Founders`. Each corpse level `DLCA_EMP_Brg8Corpse` / `Brg9Corpse` / `Brg10Corpse` has its own `...Main_Sequence.XSeqAct_SpawnAI_0` that links its `XAIDeadSpawner`s):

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

**TWN** (`DLCA_Arc_TWN_SpawnDirectories.DLCA_TWN_Wave_01..15`, in `DLCA_TWN_Game`): each directory holds exactly ONE group, used with collection `Wave<N>` and one `XAIGroupSpawner` per collection (`DLCA_TWN_Game.TheWorld.PersistentLevel.XAIGroupSpawner_0..14`, `Faction` unset). The bulk of TWN enemies come from **111 `XAIScriptedSpawner`** actors in `DLCA_TWN_Game` that name the archetype directly in `SpawnInfo.PawnArch`. 36 `XSeqAct_SpawnAI` in `DLCA_TWN_Game`: 15 with a directory, 21 without. Of the 21: 18 link scripted spawners through `'AI Spawner(s)'` (95 distinct spawners in all); the 3 with `SpawnerCollection = Room1Wave10Thru20` (`XSeqAct_SpawnAI_6`, `_8`, `_22`) link no spawner and no TWN spawner carries that collection name. 16 scripted spawners are linked by no `XSeqAct_SpawnAI` (`XAIScriptedSpawner_1, _11, _13, _15, _22, _27, _29, _30, _35, _41, _50, _57, _69, _72, _77, _w1s3`); how they spawn, if at all, is not readable statically.

Mismatch (verifier): the TWN group spawners for `Wave3` and `Wave7`..`Wave15` all have `SpawnGroupFilters = [DLCA_Arc_XAISpawnGroups.DLCA_F_MachineGunner_Group]`, so for `Wave7`..`Wave15` the directory's group (HandCannon, Flak, Carbine, Patriot, RPG, DevilsKiss, HomingRPG, MOC, ShotgunArmored) is not in its spawner's filter. `Wave1` (Melee), `Wave2` (Pistol), `Wave3` (MachineGunner), `Wave4` (Shotgun), `Wave5` (Handyman), `Wave6` (Sniper) match. What the game spawns for the mismatched entries is not readable statically.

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

TWN scripted spawner totals by `SpawnInfo.PawnArch` (all `Faction = Founders`): MachineGunner 28, Pistol 17, DKBeta 11, RPG 10, Carbine 6, Flakman 7, Melee 6, Shotgun 6, Sniper 7, Patriot 4, HandCannon 3, MoCMan 3, Handyman 3. Plus `DLCA_TWN_Barge_A_Nar`: 2 `XAIScriptedSpawner` (`XAIScriptedSpawner_0`, `XAIScriptedSpawner_38`, both MachineGunner, `Faction = Founders`) driven by `DLCA_TWN_Barge_A_Nar.TheWorld.PersistentLevel.Main_Sequence.XSeqAct_SpawnScriptedAI_0`.

How found: `pkg.py dump <pkg> '^XAISpawnDirectory$'` (raw `dirs_*.txt`, summary `dirs_summary.txt` by `sumdirs.py`); `pkg.py dump <pkg> '^XSeqAct_SpawnAI$'` (table `spawnai_table.txt`); `pkg.py dump <pkg> '^(XAIGroupSpawner|XAIRandomAppearanceGroupSpawner)$'` and `'^(XAIScriptedSpawner|XAIDeadSpawner|XSubstantiatableAISpawner|XSeqAct_SpawnScriptedAI)$'` (raw `spawners/*.txt`, summaries `spawners_summary.txt`, `agg.txt`).

#### 4. Turrets and other enemy-like actors (class `XTurret : XReactiveSkeletalMeshActor`; not pawns)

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

(editor: the four TWN gun balloons are in `DLCA_TWN_Balloon_A..D`, which the TWN section found named by no streaming, visibility or wait op: probably never loaded.) Gun balloon = "Mosquito" (inferred from `UseDisplayString = TURRET` + balloon archetype name; the word Mosquito is not in the data). Whether these turrets count toward `NumberOfEnemiesLeft` is not readable from the archetypes; they are not `XPawn`, so a pawn scan will never see them.

Friendly Elizabeth tears (substantiatable; listed so the scan can exclude them). Archetype chains (verifier-corrected; not all go through `Arc_XTurret`): MG `<- Arc_XSubstantiatableActors.Instantiable_MGTurret <- Arc_XTurret.Turret_MachineGun_VP <- Arc_XTurret.Turret_MachineGun_BaseFounder`; RPG (both) `<- Arc_XSubstantiatableActors.Instantiable_RocketTurrret` (sic, three r) `<- Arc_XTurret.Turret_Rocket_BaseFounder`; gun balloon `<- Arc_XSubstantiatableActors.Instantiable_GunBalloonTurret <- Arc_XTurret.Turret_GunBalloon_Base`; airship bombardment `<- Arc_XSubstantiatableActors.Instantiable_BombardmentTurret <- Arc_TearPrefabs.xDeprecated_Turret_Statue_Bombardment.Turret_Statue_Bombardment_10Arc0 <- Arc_XZeppelins.BombardmentTurretA_Shanty <- Arc_XZeppelins.BombardmentTurretANarrow`; decoy `<- Arc_XElizabeth_CombatAssist.Tear_Decoy_Booker`; Patriot `<- Arc_XSubstantiatableActors.AIs.Substantiable_AI_Friendly_Patriot <- Arc_XSubstantiatableActors.AIs.Substantiatable_AI_Friendly_MG_Beta`:

| Tear archetype | Class | Archetype `TurretStateInfo.Faction` | MaxHealth / Current | Placed in (count) |
|---|---|---|---|---|
| `Arc_TearPrefabs.Turret_Sandbags_MachineGun.Turret_Statue_MachineGun_Arc1` | XTurret | `PlayerAllies` (from `Arc_XSubstantiatableActors.Instantiable_MGTurret`) | 670 / 370 | `DCLA_ZEP_Tear_Ship` 1, `DLCA_BW_Barge_1` 2, `DLCA_BW_Game` 2, `DLCA_BW_Zep` 1, `DLCA_EMP_Game` 2, `DLCA_TWN_Geo_Atrium` 1, `DLCA_TWN_Geo_Rooftops` 1 |
| `Arc_TearPrefabs.Turret_Sandbags_RPG.Turret_Sandbags_RPG_7Arc0` | XTurret | `Founders` on the archetype (no ally faction set statically; run-time value unknown) | 670 / 370 | `DCLA_ZEP_Tear_Ship` 1, `DLCA_BW_Barge_1` 1, `DLCA_BW_Game` 1, `DLCA_EMP_Game` 2 |
| `Arc_TearPrefabs.Turret_Statue_RPG.Turret_Statue_RPG_3Arc0` | XTurret | `Founders` (same remark) | 670 / 370 | `DLCA_TWN_Geo_Rooftops` 1 |
| `Arc_TearPrefabs.Turret_GunBalloon.Turret_GunBalloon_Arc1` | XTurret | `Mesmerized` | 670 / 278 | `DLCA_BW_TurretBall_1` 1, `DLCA_EMP_Turret1`/`2`/`3` 1 each, `DLCA_TWN_Bloon_Tear_1`..`4` 1 each |
| `Arc_TearPrefabs.Turret_Airship_Bombardment.Turret_Airship_Bombardment_Arc1` | XTurret | `Founders` (same remark) | 3000 / 2000 | `DLCA_EMP_Game` 1 |
| `Arc_TearPrefabs.Decoy_Booker.Decoy_LizRoom_21Arc0` | XElizabethAggroDecoy (`: XTurret`) | `Players` | 1000 | `DCLA_ZEP_Tear_Ship` 1, `DLCA_BW_Game` 1, `DLCA_EMP_Brg12` 1, `DLCA_EMP_Game` 2, `DLCA_EMP_Zep` 1, `DLCA_TWN_Geo_Atrium` 1, `DLCA_TWN_Geo_Rooftops` 1 |
| `DLCA_Arc_TearPrefabs.DLCA_Patriot.Patriot_Arc0` | XSubstantiatableAISpawner | spawns `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear`, `SpawnInfo.Faction = Mesmerized` (inherited from `Arc_XSubstantiatableActors.AIs.Substantiable_AI_Friendly_Patriot`), override `Arc_XAIAppearanceOverrides.AIAppearance_Patriot_Tear` | - | `DLCA_ZEP_Tear_Ext` 1, `DLCA_EMP_Game` 1, `DLCA_EMP_Brg11` 1 |

The tear Patriot is an `XHuman` with an `XAIController` (archetype `Arc_XAIPatriot.Controllers.XAI_Patriot_Controller`): it passes a class-only enemy test. Exclude by ObjectArchetype `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear`. Placed tear Patriot spawners (no instance overrides of `SpawnInfo`): `DLCA_ZEP_Tear_Ext.TheWorld.PersistentLevel.XSubstantiatableAISpawner_0` at (-8808.0, -11032.0, 10573.5), `DLCA_EMP_Game.TheWorld.PersistentLevel.XSubstantiatableAISpawner_1` at (25313.3, 77.6, -6978.5), `DLCA_EMP_Brg11.TheWorld.PersistentLevel.XSubstantiatableAISpawner_2` at (29836.8, -4224.5, -4831.9) (XPrivateLocalLocation; floating section not resolved).

Also `XTurret` but irrelevant: `Arc_XWeaponSlave.Turrets.WeaponSlaveTurret_{Base,Carbine,Flak,Gatling,HandCannon,MG,Pistol,RPG,Shotgun,Sniper,VP_Carbine,VP_Flak,VP_MG,VP_Shotgun}` (`WeaponSlaveTurret_Base` is in `DLCA_BW_P`, `DLCA_EMP_P`, `DLCA_HUB_P`, `DLCA_TWN_P`, `DLCA_ZEP_P`, `dlca_CoalescedItems`, not in `DLCA_Master_P`; some subtypes also in `DLCA_EMP_Game`, `DLCA_TWN_Game`, the EMP corpse levels and the TWN balloon levels; all 14 are loaded in the hub ObjectDump; verifier corrected "13").

Full placed list with coordinates: `p2_enemies/placed_table.txt`.

How found: `pkg.py dump <pkg> '^(XTurret|XElizabethAggroDecoy)$'` for the 26 packages with placed instances (raw `placed/*.txt`, table by `placedtab.py`); effective archetype values by `tinfo.py` / `table.py`.

#### 5. Appearance overrides, factions and levels set by spawners

`XAIAppearanceOverride` properties actually set in the DLC (64 exports checked = those in `DLCA_ZEP_P`, `DLCA_BW_P`, `DLCA_EMP_Game`, `DLCA_TWN_Game`; DLC-wide there are 76 exports of 34 distinct objects, the extra copies in `DLCA_HUB_P` (Toasty), the EMP corpse levels, `DLCA_EMP_Brg11` and `DLCA_TWN_Barge_A_Nar`): `PawnAttachmentSetOverride`, `CompatibleBodyMeshes`, `BodyMeshOverrides[].SkeletalMesh`, `VoiceTypeCollectionOverride`, `SubtitledSpeaker`, and `ThirdPersonRHWeaponModelMeshOverrides` (4 exports). Nothing gameplay-related. Naming: `AIAppearance_Combat_<Pistol|Short|Med|Long|Exp|HC>_<F|VP>[_T1|_T2|_T3]` (F = Founder look, VP = Vox look, T = tier of armour look), `AIAppearance_DevilsKissBeta_<F|VP>`, `AIAppearance_Handyman_VP`, `AIAppearance_MoC`, `AIAppearance_MoC_VP`, `AIAppearance_Patriot`, `AIAppearance_Patriot_Lincoln`, `AIAppearance_Patriot_Tear`, and the DLC's own `DLCA_Arc_XAIAppearanceOverride.DLCA_AIAppearance_Toasty`.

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

The faction name `'Founders - Assasins'` is spelled exactly so (one "s" in the middle). ZEP wave spawners are `XAIRandomAppearanceGroupSpawner` (array `PawnAppearanceOverrides`); BW/EMP/TWN use `XAIGroupSpawner` (single `PawnAppearanceOverride`); scripted, dead and tear spawners use `SpawnInfo.PawnAppearanceOverride` (struct `AISpawnInfo`: `PawnArch`, `PawnLabels`, `PawnAppearanceOverride`, `Faction`, `MinAILevel`, `MaxAILevel`, `bGiveDefaultLoot`, `bGiveDefaultInventory`, `bSpawnWithWeaponEquipped`, `bGainsFactionMemberKnowledge`, `bCanBeReapedByCorpseManager`, `SirenResurrectionAnimSet`; the struct `XAISpawner.AISpawnInfo` has 54 members, also e.g. `bDead`, `SpawnFloatingSectionIndex`, `AIRole`, `CaptainPawn`).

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

#### 6. What the mod's enemy scan must accept

Pawn class -> controller class pairs:

| Pawn class | Controller class | Accept as enemy when |
|---|---|---|
| `XHuman` | `XAIController` (exact class; instance names `XAIController_N`) | ObjectArchetype is one of the 14 enemy paths in table 1 (not `DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear`), pawn alive, not possessed |
| `XHuman` | `XAIElizabethController` | never (Elizabeth) |
| `XHuman` | `XPlayerControllerSPChallenge` | never (player, archetype `DLCA_Arc_General.DLCA_XPlayerPawn`) |

That is the complete list: no other `XPawn` subclass is exported by any DLCA package (script DB subclasses are only `XHumanoid`, `XHuman`, `XDLC2Pawn`, `XDLCCPawn`; the last two are unused here), and there is no other AI controller class (script DB `XAIController` subclasses `XDLC2AIController` and `XDLCBAIElizabethController` are unused; DLCA exports only `XAIController` and `XAIElizabethController`). Likewise the `XTurret` subclasses `XDLC2Turret` / `XDLCCTurret` are unused; only `XTurret` and `XElizabethAggroDecoy` occur.

The game's own "which AIs" filter (verifier addition): every arena has an `XSeqVar_AIs` named `FinalAI` whose `PawnArchetypesInclusionExclusionRules.ExclusionList = [weak:DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear]` (no inclusion list, no `LabelsToFilter`, `bIncludeElizabeth` / `bIncludeDeadAIs` not set): `DLCA_ZEP_Game.TheWorld.PersistentLevel.Main_Sequence.XSeqVar_AIs_65`, `DLCA_BW_Game...Main_Sequence.XSeqVar_AIs_65`, `DLCA_EMP_Game...Main_Sequence.XSeqVar_AIs_65`, `DLCA_TWN_Game...Main_Sequence.Display_Remaining_AIs_In_Current_Wave.XSeqVar_AIs_1`. In ZEP it is the `Instigator` of `XSeqAct_ActivateRemoteEvent_19` (EventName `StartFinalAICallout`). The ZEP wave counters themselves (`WaveNN.XSeqAct_CountObjects_0`) count `XSeqVar_ScenarioAIs` (ScenarioPtr `DLCA_ZEP_Game.TheWorld.PersistentLevel.XAIScenarioActor_0`), not an archetype list. So the game's own rule = "all AIs except the tear Patriot", which matches the allow-list below.

Enemy archetype allow-list (14): `DLCA_Arc_Melee.DLCA_Melee_Pawn`, `DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn`, `DLCA_Arc_HandCannon.DLCA_HandCannonBeta_Pawn`, `DLCA_Arc_MachineGunner.DLCA_MachineGunner_Pawn`, `DLCA_Arc_CarbineBeta.DLCA_CarbineBeta_Pawn`, `DLCA_Arc_Shotgun.DLCA_ShotgunBeta_Pawn`, `DLCA_Arc_Sniper.DLCA_Sniper_Pawn`, `DLCA_Arc_RPG.DLCA_RPGBeta_Pawn`, `DLCA_Arc_Flakman.DLCA_Flakman_Pawn`, `DLCA_Arc_DKBeta.DLCA_DKBeta_Pawn`, `DLCA_Arc_MoCMan.DLCA_MoCMan_Pawn`, `DLCA_Arc_Patriot.DLCA_Patriot_Pawn`, `DLCA_Arc_Handyman.DLCA_Handyman_Pawn`, `DLCA_Arc_Siren.DLCA_Siren_Pawn`.

Traps for the scan:
- Corpses: `XAIDeadSpawner` creates dead `XHuman` pawns of enemy archetypes (ZEP 3, EMP 17) for the Siren; a Siren can raise them, so the same pawn may become live later (inferred from `XAIDeadSpawner.SirenPriority` / `AISpawnInfo.SirenResurrectionAnimSet` and the `XPatternEvent_AISirenSuccessfulResurrection` class; not observed).
- Possessed enemies keep class and archetype; possessed Patriots change faction to `Mesmerized`.
- Base-game parents (`Arc_XAI*.…_Pawn`) are loaded as archetypes only; no spawner in the DLC spawns one directly. The base tear archetypes `Arc_XSubstantiatableActors.AIs.Substantiable_AI_Friendly_Patriot` (`PawnArch = Arc_XAIPatriot.Patriot_Pawn`, `Faction = Mesmerized`) and `Arc_XSubstantiatableActors.AIs.Substantiatable_AI_Friendly_MG_Beta` (`PawnArch = Arc_XAIMachineGunner.XAI_GunnerBeta_Pawn`, `Faction = PlayerAllies`) name them, but every placed tear spawner is `DLCA_Arc_TearPrefabs.DLCA_Patriot.Patriot_Arc0` (`PawnArch = DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear`). (Verifier: reworded; the old sentence called them "spawned directly" and then said no actor uses them.)
- Not an XPawn but references pawn archetypes: `XSeqCond_IsArchetype` (Tesla-coil prefabs in BW/EMP test `Arc_XAIHandyman.CoreParts.Handyman_Pawn`) and `XPatternPredicateObj_ArchIsA` inside `XSeqAct_InstancePattern` ops (EMP 11 under `Main_Sequence`, TWN 8 under `Main_Sequence.BlueRibbonChallenge`) test `DLCA_*` archetypes and also `Arc_XAIPatriot.Patriot_Pawn` / `Arc_XAIPatriot.Patriot_Pawn_Tear`; by the name these are archetype-IsA checks, so a DLCA pawn would also match its base parent (inferred). The ZEP `XAIScenarioActor_0.ScenarioTactics` names `weak:DLCA_Arc_Handyman.DLCA_Handyman_Pawn` (`PawnArchetypeRef`).
- Turrets are `XTurret` actors, outside any pawn scan (table 4).

## Floating sections, skylines, hooks, tears, Elizabeth (2d)

### ZEP floating sections, skylines, tears, Elizabeth (2d)

#### 2d(i) Floating sections

| Level (run-time name) | Actor full path | Location | FloatingSectionGuid | What moves it |
|---|---|---|---|---|
| `DLCA_Zep_p` (package DLCA_ZEP_P) | `DLCA_Zep_p.TheWorld.PersistentLevel.XFloatingSection_0` | (-7232.0, -4736.0, 10352.0) | (A=749491792, B=1093259646, C=1774381194, D=3263865180) | See the deck row notes below. |
| `DLCA_ZEP_Armory_Game` | `...XFloatingSection_1` | (-36421.1, -1475.4, -14804.0) yaw -3072 | (A=3893551360, B=1327384766, C=2691412145, D=2234866996) | Only `Prefabs.SeqAct_Interp_7` ('Duck' group), on remote event `UD_Machine_ON`. Section 2 at run time = armory. |
| `DLCA_ZEP_IntroCam_Nar` | `...XFloatingSection_0` | (-26240.0, -7021.0, 12587.0), DrawScale 2 | (A=2687136754, B=1312060119, C=3427639209, D=1156939755) | 'Barge' group of the intro `SeqAct_Interp_1`. Section 3 at run time = intro camera. |

Notes on the deck (section 1 at run time):
- It is moved by `DLCA_ZEP_P` `Main_Sequence.SeqAct_Interp_0`: bLooping; its Completed output re-triggers itself; var 'Floating' = `SeqVar_Object_3`.
- `InterpData_0`:
  - InterpLength 7.9837, group 'Floating'.
  - `InterpTrackMove_0` PosTrack Z: 0 at t=0, -151.0195 at t=4, -0.0605 at t=8, CIM_CurveAuto.
  - X/Y drift under 0.015; rotation 0; MoveFrame `IMF_RelativeToInitial`.
- It is started by remote event `StartShipWobbleDucky` (`DLCA_ZEP_P` `XSeqEvent_RemoteEvent_1`), sent by `DLCA_ZEP_IntroCam_Nar` `XSeqAct_ActivateRemoteEvent_0` right after wave 1 starts.
- The player joins it through `IntroCam_Nar` `SeqAct_JoinFloatingSection_1` (FloatingSectionActor `weak:DLCA_Zep_p.TheWorld.PersistentLevel.XFloatingSection_0`).

Section indexes 1/2/3 are the run-time order from PLAN.md. A static index is not stored; the mod should match by Guid.

Other related actors:
- Gangway bridges in `DLCA_ZEP_DockingStation` (archetype `FloatingSectionBridges.Gangway_512x1024_Arc`):
  - `XReactiveSkeletalMeshFloatingSectionBridge_0` at (-8764.0, -6596.0, 10568.0) yaw 16384: `XDynamicMarker_1` → `DLCA_ZEP_Geo` `XDynamicMarker_0`.
  - `XReactiveSkeletalMeshFloatingSectionBridge_1` at (-6944.0, -6596.0, 10568.0): `XDynamicMarker_2` → Geo `XDynamicMarker_3`.
- The only placed actors in `DLCA_ZEP_P` are `PlayerStart_0` (-672.0, -3360.0, 10392.7) yaw 32768, `StaticLightCollectionActor_1`, `XFloatingSection_0`, `XMarker_2` (-256.0, -3421.0, 10389.0) and `XWorldInfo_6`.

How found: `pkg.py actors` on `DLCA_ZEP_P`, `DLCA_ZEP_Armory_Game`, `DLCA_ZEP_IntroCam_Nar` and `DLCA_ZEP_DockingStation`; `pkg.py props DLCA_ZEP_P.xxx 'InterpData_0|InterpTrackMove_0'` (`ZEP_P_interp.txt`).

#### 2d(ii) Skylines and hang points (freight hooks)
No freight-hook class exists in any ZEP package. Hang points are `XTBarSplineActor` with Hangpoint archetypes.

| Level | Actors (from pkg.py actors) |
|---|---|
| `DLCA_ZEP_Skyline` (LevelStreamingKismet; hidden in waves 8 and 12) | `XTBarSplineParent_2` (archetype `Arc_XZiplines.BasicSkyline.XTBarSplineParent_Basic`) at (-9440, -3248, 11648). `XTBarSplineActor_4` (-9440, -3098, 11648) and `XTBarSplineActor_5` (-9440, -3398, 11648), both `Arc_XZiplines.BasicSkyline.ZiplineSplineActorBasic` with TBarSplineParent=`XTBarSplineParent_2`. Also 22 `XTBarSplineChildNode` and 44 `XAIContextMarkerTBarJumpPoint` (`Arc_XZiplines.TBarJumpPoint`). The export index counts one more XTBarSplineActor and one more parent: forced archetype exports. |
| `DLCA_ZEP_Game` | `XTBarSplineActor_4` (-3562.7, -455.1, 12759.0) and `_5` (-7399.1, -7969.3, 12343.0), archetype `Arc_XZiplines.Hangpoint.Hangpoint_Prefab.Hangpoint_Prefab_Arc5`. `XAIContextMarkerBollardAttachPoint_4` (-4226.6, -457.2, 12453.1) and `_5` (-7401.2, -7305.4, 12037.1). Also 4 XTBarSplineLoftNode. |
| `DLCA_ZEP_Geo` | `XTBarSplineActor_0` (-6662.2, -3268.6, 13475.0) and `_1` (-6672.2, -3351.6, 13475.0), Hangpoint_Prefab_Arc5. `XAIContextMarkerBollardAttachPoint_0/1` at z 13169.1. Also 4 XTBarSplineLoftNode. |
| `DCLA_ZEP_Tear_Ship` | `XTBarSplineActor_1` (-2095.5, -5402.2, 12345.1), archetype `Arc_TearPrefabs.HangPoint_Balcony_FirstAid_Full.HangPoint_Balcony_Arc3`. It is a tear (group 23). |
| `DLCA_ZEP_Kyn` | 1 `XTBarToGroundVolume` |

Which section the skyline positions are local to was not resolved: no Guid is printed for them.

How found: the export index (class counts per package); `pkg.py actors` on `DLCA_ZEP_Skyline`, `DLCA_ZEP_Game`, `DLCA_ZEP_Geo` and `DCLA_ZEP_Tear_Ship`.

#### 2d(iii) Tears
**Class counts** (export index):
- `DCLA_ZEP_Tear_Ship`: XSubstantiatableActorGroup 20 (all placed, listed below), XTurret 2, XElizabethAggroDecoy 1, XLootContainerKActor 18.
- `DLCA_ZEP_Tear_Ext`: XSubstantiatableActorGroup 13, XSubstantiatableAISpawner 1, XResurrectionStation 2, XLootContainerKActor 10.

**Per-wave selection** (same Kismet pattern in both tear levels):
1. `StartNextWave` → Tear_Ship `XSeqEvent_RemoteEvent_1` → `XSeqAct_SubstantiateObject_0` (ShouldUnsubstantiate=True, list 'Ship Tears' = `SeqVar_ObjectList_1`, 21 entries).
2. → `SeqAct_ToggleHidden_30` → `XSeqAct_ActivateRemoteEvent_15` `UnsubstantiateExtTears` (Tear_Ext `XSeqEvent_RemoteEvent_1` → `XSeqAct_SubstantiateObject_2`, ShouldUnsubstantiate=True, list `SeqVar_ObjectList_31`, 13 entries). Tear_Ext also unsubstantiates the Patriot group G4 alone (`XSeqAct_SubstantiateObject_7`) on `Transition_hub` and on `PlayerDied` (`XSeqEvent_RemoteEvent_23`).
3. → `SeqAct_Switch_0` (CurrentWave; Link N → `WaveNN_Tear`, N = 2..15).
4. Each `WaveNN_Tear` event hides the 'Ship Tears' / 'External Tears' list (input 0), then unhides that wave's list (input 1; Hide/UnHide input names inferred).
- Wave 1's set is unhidden on `SeqEvent_LevelLoaded_0` → `ToggleHidden_29` → `ToggleHidden_0`:1.
- Elizabeth opens one tear at a time (game behaviour; inferred, not read statically).

Tear_Ship groups (`DCLA_ZEP_Tear_Ship.TheWorld.PersistentLevel.`, archetype package `Arc_TearPrefabs.` unless noted):

| Group | Brings | Location |
|---|---|---|
| G0 | WeaponPickup_Barrel_Shotgun_Founder | (-12391.9, -2852.0, 11371.5) |
| G1 | WeaponPickup_Barrel_MachineGun_Founder | (-12439.0, -3981.2, 11371.5) |
| G2 | HealthPickup_ShippingCrate | (-7169.8, -3341.2, 11427.1) |
| G3 | HealthPickup_DoctorVendo | (-5893.0, -2964.0, 10534.0) |
| G4 | WeaponPickup_Barrel_SniperRifle_Founder | (-6955.0, -3289.3, 12523.4) |
| G5 | Cover_BrickWall | (-2689.5, -3369.6, 10338.6) |
| G6 | Turret_Sandbags_MachineGun (+ `XTurret_0`) | (-2531.2, -2744.7, 10274.1) |
| G7 | Cover_PoliceBarricade | (-10299.8, -3345.3, 11467.4) |
| G8 | Hazard_TeslaCoil_Single | (-8006.0, -3359.0, 11732.0) |
| G9 | WeaponPickup_Barrel_Shotgun_VP | (-6030.9, -3308.0, 11371.5) |
| G11 | DLCA_Arc_TearPrefabs.WeaponPickup_Hearth_HandCannon_Founder_DLCA | (-12259.1, -3280.4, 11441.8) |
| G12 | VigorPickup_Podium_Salts | (-6431.7, -3742.1, 10544.5) |
| G13 | DLCA_Arc_TearPrefabs.WeaponPickup_Barrel_Carbine_Founder_DLCA | (-7413.3, -4810.4, 10475.5) |
| G14 | VigorPickup_Barrel_Salts | (-7173.3, -3300.3, 11367.5) |
| G15 | Decoy_Booker (+ `XElizabethAggroDecoy_0`) | (-9106.4, -3379.3, 11404.0) |
| G16 | WeaponPickup_Barrel_Shotgun_Founder | (-6690.3, -3044.2, 12523.5) |
| G17 | WeaponPickup_Hearth_Carbine_Founder | (-12403.1, -2576.4, 12433.8) |
| G18 | VigorPickup_Peddler_Salts | (-12208.1, -4083.8, 12345.7) |
| G21 | Turret_Sandbags_RPG (+ `XTurret_2`) | (-10168.5, -1176.5, 11405.9) |
| G23 | HangPoint_Balcony_FirstAid_Full (hang point) | (-2092.6, -5673.5, 11785.3) |

Tear_Ext groups (`DLCA_ZEP_Tear_Ext.TheWorld.PersistentLevel.`):

| Group | Brings | Location |
|---|---|---|
| G0 | WeaponPickup_Hearth_Carbine_VP | (-2464.4, 1299.1, 11937.8) |
| G1 | VigorPickup_Barrel_Salts | (-1331.1, 1233.1, 11851.5) |
| G2 | WeaponPickup_Barrel_Carbine_VP | (-1978.3, 2946.0, 12635.5) |
| G3 | Cover_PoliceBarricade | (-7362.6, 594.6, 11943.4) |
| G4 | DLCA_Arc_TearPrefabs.DLCA_Patriot. See the Patriot note after this table. | (-8806.9, -11039.3, 10788.9) |
| G5 | WeaponPickup_Barrel_MachineGun_Founder | (-7358.9, -8636.0, 10731.5) |
| G6 | HealthPickup_ShippingCrate | (-4882.8, 2902.2, 12671.1) |
| G7 | WeaponPickup_Hearth_RPG_Founder | (-7167.6, -10091.1, 10833.8) |
| G8 | Hazard_OilPatch_MechanicalHorse | (-2736.4, 2474.9, 12588.0) |
| G14 | WeaponPickup_Barrel_Shotgun_Founder | (-4394.7, 1386.4, 12619.5) |
| G28 | VigorPickup_Barrel_Salts | (-7493.9, -8995.6, 10735.5) |
| G30 | Hazard_OilPatch_MechanicalHorse | (-8600.0, -9261.1, 10704.0) |
| G32 | WeaponPickup_Hearth_SniperRifle_Founder | (-3793.5, 2075.6, 12725.8) |

The Patriot tear (G4):
- Spawner: `XSubstantiatableAISpawner_0` at (-8808.0, -11032.0, 10573.5) yaw 16384, display 'OPEN TEAR'.
- Archetype `DLCA_Arc_TearPrefabs.DLCA_Patriot.Patriot_Arc0` (parent `Arc_XSubstantiatableActors.AIs.Substantiable_AI_Friendly_Patriot`).
- SpawnInfo.PawnArch is **`DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear`** (ally), override `AIAppearance_Patriot_Tear`.

Tear sets per wave (group numbers as above; S = Tear_Ship, E = Tear_Ext):

| Wave | Ship (S) | Ext (E) |
|---|---|---|
| 1 | 0, 1, 5, 4, 12, 3, 9, 17 | 28, 30, 0, 6 |
| 2 | 6, 2, 0, 23, 12, 3, 18, 13 | 30, 1, 32, 2, 3 |
| 3 | 0, 21, 14, 6, 12, 3, 16, 17 | 7, 30, 2, 32, 14 |
| 4 | 8, 9, 3, 21, 12, 18 | 32, 2, 30, 3, 5 |
| 5 | 3, 5, 12, 17, 11 | 7, 1, 8, **4 (Patriot)** |
| 6 | 6, 2, 4, 7, 12, 3, 18, 13 | 8, 6, 30 |
| 7 | 14, 5, 0, 23, 12, 3, 17, 13 | 8, 0, 3, 32, 2 |
| 8 | 6, 1, 23, 21, 8, 12, 3, 18, 13 | 28, 2, 8 |
| 9 | 23, 15, 12, 3, 17, 13 | 7, 1, 32, **4 (Patriot)** |
| 10 | 1, 4, 3, 6, 9, 8, 12, 18 | 30, 2, 8, 28 |
| 11 | 8, 4, 5, 9, 1, 0, 12, 3, 17 | 30, 28, 6, 0 |
| 12 | 21, 4, 3, 12, 18 | 8, 28, 3 |
| 13 | 6, 15, 3, 0, 12, 17 | 2, 7, 1 |
| 14 | 2, 7, 4, 1, 12, 3, 18, 13 | 6, 30, 3 |
| 15 | 7, 4, 6, 23, 0, 12, 3, 17, 11, 13 | 8, 1, 7, **4 (Patriot)** |

Also in `DLCA_ZEP_Tear_Ext` (prefab `Main_Sequence.Prefabs.DLCA_PurchaseRes_Seq`):
- `XResurrectionStation_0` at (-5265.9, 1418.3, 11680.3), archetype `DLCA_Prefabs.DLCA_PurchaseRes.DLCA_PurchaseRes_TWN_Arc8`.
- `XResurrectionStation_5` at (-5265.8, 1222.6, 11888.3), archetype `...DLCA_PurchaseRes_16Arc0`.
- 12 purchase buttons `XReactiveStaticMeshActor_3..14` near (-5230, 1595, 11936): `XSeqEvent_Used_*` → `XSeqAct_GetCurrency_*` / `XSeqAct_AdjustCurrency_*` (-500 / -1000 / -2000).

How found:
- `pkg.py actors` and `pkg.py kismet` on both tear levels
- `pkg.py props ... SeqVar_ObjectList` (`ts_lists.txt`, `te_lists.txt`)
- `pkg.py props DLCA_ZEP_P.xxx '^DLCA_Arc_TearPrefabs\.DLCA_Patriot\.Patriot_Arc0$'`
- scratch `tearwave.py`

#### 2d(iv) Elizabeth
- She is **spawned**, not placed:
  - Op: `Elizabeth_AdultLiz.TheWorld.PersistentLevel.Main_Sequence.XSeqAct_SpawnRadialAI_1`, run by `XSeqEvent_RemoteEvent_0` `SpawnLiz`.
  - SpawnInfo: PawnArch **`Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia`** (XHuman; parent `Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn`; a forced export in `DLCA_ZEP_P.xxx`, export 76849). Faction Elizabeth, bCanBeReapedByCorpseManager False.
  - Placement: around `Elizabeth_AdultLiz.TheWorld.PersistentLevel.XMarker_ElizabethInitialSpawnLocation`, radius 200-1000.
  - Then `XSeqAct_ActivateRemoteEvent_19` `LizSpawnComplete`.
- The sender of `SpawnLiz` is `Elizabeth_Base` `XSeqAct_ActivateRemoteEvent_21`. `ActivateElizabeth` (from `DLCA_ZEP_P` `XSeqAct_ActivateRemoteEvent_1`, after `SeqAct_WaitForLevelsVisible_1`) → `Elizabeth_Base` `XSeqEvent_RemoteEvent_14` → `SeqAct_SetBool_9` (ElizabethShouldBeActive=True) → `SeqAct_Gate_12` → `SeqAct_Toggle_1` (toggles `SeqEvent_PlayerSpawned_0`) → `SeqCond_CompareBool_0` (`XSeqVar_ElizabethIsActive`) FALSE → `SeqCond_CompareBool_9` (ElizabethShouldBeActive) TRUE → `XSeqAct_ActivateRemoteEvent_0` `DisableLizSpawn` → `XSeqAct_ActivateRemoteEvent_21` `SpawnLiz`. (`EnableLizSpawn` / `DisableLizSpawn` receivers open / close `Gate_12`.)
- `DLCA_ZEP_P` `Sequence_21`: `LizInitComplete` → `TeleportLiztoMarker` to `DLCA_ZEP_P` `XMarker_2` → `XSeqAct_SetElizabethAbilities_3` (WeaponToss, VigorAmmoToss, HealthToss, CoinToss True).
- During the intro, `DLCA_ZEP_IntroCam_Nar` `TeleportLiztoMarker` uses `XMarker_3`. `TeleportElizabethToPlayer` fires on each armory teleport.

How found: `pkg.py kismet Elizabeth_AdultLiz.xxx`, `Elizabeth_Base.xxx`; the export index.

### BW floating sections, skylines, tears, Elizabeth (2d)

#### 2d-i. Floating sections

All section actors are `DLCA_BW_Game.TheWorld.PersistentLevel.XFloatingSection_N` unless another level is named.
- The index table is `DLCA_BW_P_FWIT.XWorldFloatingSectionIndexTable` (MapData, 14 entries: Index, ActorGuid, LevelNames).
- A spawner's SpawnFloatingSectionGuid equals the ActorGuid of the section it rides. On the XFloatingSection actor itself the property is named **FloatingSectionGuid**; FWIT calls the same value ActorGuid. The "Guid A" column is its first dword.
- Movement is SeqAct_Interp matinee, IMF_RelativeToInitial.
- Arrival matinees stop themselves at an event key: their output 'Pause' or 'pause1' is wired to their own input 2 (stock Stop). They are played again later to leave (inferred).

| FWIT idx | Section actor (Guid A) | Placed at | Base / carrier | Levels on it | Motion (op, length, what) |
|---|---|---|---|---|---|
| 1 | XFloatingSection_4 (2743473093) | (16208, 1376, 1791) | base _2 (16065, 1424, 1859) | Barge_C | `Interp_2` 'bargeC' moves _2, len 12.02 s, offsets up to z -3552; bob `Interp_4` on _4 |
| 2 | _7 (3857432077) | (13408, 4384, 4644) | base _3 | Barge_A | `Interp_16` 'brga' moves _3, len 26.25 s; bob `Interp_17` |
| 3 | _6 (2032982297) | (16204, 5158, 956) | base _5 | Barge_B | `Interp_3` 'brgb' moves _5, len 14.97 s; bob `Interp_18` |
| 4 | _0 (1659799982) | (18096, 2688, 1767) | base _18 (18038, 2849, 1751) | Geo2, Game3 | `Interp_5` geo2 moves _0 itself (not base _18): len 7.03 s, z 0 → -975, y +109 at the middle key. It plays (input 0) from ARE_16 'SkylineOff' on StartWave02 and is reversed (input 1) by `Delay_13` 0.5 s after 'wave2complete'. `Interp_15` geo2, also on _0: len 18.55 s, ends at offset (-671, 8253, -358). It plays on StartWave04 (then 'Geo2Arrived') and is reversed on 'wave4complete'. |
| 5 | _1 (1963256850) | (11195, 6363, 3789) | - | Balloon_A | `Interp_9` 'Turret' loop 18.54 s from LevelLoaded, PlayRate 0.7 |
| 6 | _8 (3450942455) | (13504, 4845, 3023) | - | TurretBall_1 | `Interp_0` 'Turret' loop 18.54 s at PlayRate 0.7, offsets x 0..1112, y -269..1454, z -282..373 |
| 7 | _9 (4117284490) | (15636, 3530, 4552) | - | Barge_1 | bob `Interp_11` from LevelLoaded + 0.5 s |
| 8 | _11 (2809762127) | (17506, 7473, 5024) | base _10 | Barge_2 | `Interp_10` 'brg' moves _10, len 38.72 s; bob `Interp_12` |
| 9 | _13 (953052308) | (16704, 9760, 4055) | base _12 | Barge_3 | `Interp_14` 'brg' moves _12, len 25.10 s, ends at (-2308, 5160, -17721) → Completed → unload Barge_3; `Interp_7` 'BargeLoop' loop 22.45 s on _13 |
| 10 | _15 (4255296209) | (19155, 7872, 5513) | base _14 | Barge_4 | `Interp_6` brg4 moves _14, len 15.58 s; bob `Interp_19` |
| 11 | _17 (1988370941) | (20720, 6768, 5924) | base _16 | Barge_5 | `Interp_6` brg5 moves _16; bob `Interp_8` (PlayRate 0.7) |
| 12 | _19 (2957312220) | (23721, 6053, 7025) | base _20 (23707, 5898, 6949; DrawScale 2) | Zep, Zep_Sound | `Interp_13` 'zep' moves _20, len 87.66 s, ends at (7901, -30892, -33799) (falls away); `Interp_28` loop 8.16 s, z -35..0 on _19 |
| 13 | DLCA_BW_Geo.TheWorld.PersistentLevel.XFloatingSection_0 (674237948) | (3582, 5225, 5339), DrawScale 10 | - | Vista | none |
| 14 | DLCA_BW_Armory_Game.TheWorld.PersistentLevel.XFloatingSection_0 (3225610678) | (-36421.1, -1475.4, -14804.0), yaw -3072 | - | Armory_Item | Armory `Prefabs.SeqAct_Interp_7` 'Duck', z -161, len 1.49 s |

- Every "bob" loop (`Interp_4/8/11/12/17/18/19`): len 7.806 s, z keys +105.0 / -47.0 / -152.7, pitch/yaw/roll ≤ 2.8 degrees. Barge_5's `Interp_8` plays at PlayRate 0.7, so its period is about 11.2 s (inferred: 7.806 / 0.7).
- `XSeqAct_FloatingSectionDrift_0/1` appear in two prefab sequences: `DLCA_BW_Armory_Game...Prefabs.DLCA_PurchaseRes_Seq` and `DLCA_BW_Barge_1...Prefabs.ResurrectionStation_PFB_Seq` (player drift around resurrection). [verifier fix: the earlier text said "only DLCA_PurchaseRes_Seq"]
- DLCA_BW_Float `SeqAct_Interp_3` loops at PlayRate 0.25, driven by 'Tear_Balloon_C_Brought_IN' (Play) and '_OUT' (input 3).

How found: `pkg.py props DLCA_BW_P_FWIT_SF.xxx XWorldFloatingSectionIndexTable`; `pkg.py actors DLCA_BW_Game.xxx XFloatingSection`; matinee keys via the helper interp.py (scratch: fwit.txt, fs_table.txt, interp_game.txt, interp_other.txt).

#### 2d-ii. Skylines and hooks

Counts per level (from exports_index):

| Level | XTBarSplineActor | Other |
|---|---|---|
| DLCA_BW_SL | 2 | XTBarSplineParent 1, XTBarSplineChildNode 10, XAIContextMarkerTBarJumpPoint 67, XSeqAct_ToggleAICanUseTBar 1, XSeqAct_SoftMoveAI 3 |
| DLCA_BW_Game | 3 | XTBarSplineLoftNode 6, XTBarToGroundVolume 7 |
| DLCA_BW_Geo2 | 2 | LoftNode 4, ToGround 1 |
| DLCA_BW_Barge_2, _4, _5, _B, _C | 4 each in the index (pkg.py actors lists 2 placed hangpoint actors per barge, e.g. Barge_B XTBarSplineActor_4/5) | LoftNode 8, ToGround 1 each |
| DLCA_BW_Barge_1, Barge_A | 0 | XTBarToGroundVolume 1 each |
| DLCA_BW_Zep | 1 | LoftNode 2, ToGround 5 |
| DLCA_BW_P | 4 | LoftNode 5, Parent 1 (forced-export archetypes) |

Named examples:
- Skyline loop: `DLCA_BW_SL.TheWorld.PersistentLevel.XTBarSplineActor_0` at (17336, 10270, 448) and `XTBarSplineActor_1` at (17336, 9970, 448). Archetype Arc_XZiplines.BasicSkyline.ZiplineSplineActorBasic, parent `XTBarSplineParent_0`.
- Hook points:
  - `DLCA_BW_Game...XTBarSplineActor_0` / `_7` (archetype Arc_TearPrefabs.HangPoint_Small.HangPoint_Small_Arc4, tear hooks)
  - `DLCA_BW_Game...XTBarSplineActor_6` (Arc_XZiplines.Hangpoint.Hangpoint_Prefab.Hangpoint_Prefab_Arc5)
  - Barge hooks Arc_XZiplines.Hangpoint.Hangpoint_Barge_PFB.Hangpoint_Barge_PFB_Arc0/_Arc4
  - `DLCA_BW_Zep...XTBarSplineActor_7`
- There is no separate freight-hook class.
- Kismet: DLCA_BW_SL `SeqAct_Toggle_8` turns XTBarSplineActor_0/1 on (wave 1). Several waves toggle skyline use on or off. The skyline is the arrival path of the wave-1 shotgunners.

How found: exports_index class counts; `pkg.py actors <level> "^XTBarSplineActor$|^XTBarSplineParent$"`.

#### 2d-iii. Tears

Class `XSubstantiatableActorGroup`; archetypes come from Arc_TearPrefabs.*.

| Level | Count |
|---|---|
| DLCA_BW_Game | 22 |
| DLCA_BW_Game3 | 2 |
| DLCA_BW_Barge_1 | 6 placed (+1 forced-export archetype; exports_index shows 7) |
| DLCA_BW_Barge_4 | 1 |
| DLCA_BW_Barge_C | 1 |
| DLCA_BW_TurretBall_1 | 1 |
| DLCA_BW_Zep | 4 placed (+1 forced-export archetype; exports_index shows 5) |
| DLCA_BW_P | 17 forced-export archetypes |

Tear positions below are XPrivateLocalLocation, local to the section of their level per FWIT: Barge_1 → 7, Barge_4 → 10, Barge_C → 1, TurretBall_1 → 6, Zep → 12, Game3 → 4, DLCA_BW_Game → 0 (inferred from the level→section table, not from a per-actor Guid).

**What they bring:**
- MG turret: Turret_Sandbags_MachineGun / Turret_Statue_MachineGun. Locations: Game _14 (9747.3, 5266.4, 964.1); Game _18 (14703.3, 1474.4, 417.1); Barge_1 _0 (16288.2, 5383.7, 4644.1) and _1 (14743.2, 5231.8, 4644.1); Zep _2 (26127.1, 11429.8, 7604.1).
- RPG turret: Turret_Sandbags_RPG. Locations: Game _4 (14820.9, 5964.1, 562.1); Barge_1 _3 (15563.3, 4767.9, 5190.1).
- Gun balloon: `DLCA_BW_TurretBall_1...XSubstantiatableActorGroup_9` Turret_GunBalloon at (13316.1, 5011.0, 3298.9).
- Salts barrels: VigorPickup_Barrel_Salts (Game _0, _11, _16, _21; Barge_1 _5; Zep _1).
- Weapon barrels: FlakCannon_VP, Carbine_Founder, All_Founder, All_VP, SniperRifle_Founder, Shotgun_Founder.
- Health: HealthPickup_ShippingCrate (Game _3, _9, _12; Barge_1 _2; Barge_C _16; Zep _0).
- RPG hearth: WeaponPickup_Hearth_RPG_Founder (Game _13).
- Cover: Cover_Billboard (Game _19, at (9315.4, 1406.2, 3568.0)); Cover_PoliceBarricade (Barge_1 _4).
- Decoy: Decoy_Booker (Game _2).
- Hazards: Hazard_OilPatch_MechanicalHorse (Game _1, _20); Hazard_TeslaCoil_Single (Game _5, _22).
- Hooks: HangPoint_Small (Game _6, _7).

**No ally pawns.** No mosquito or motorized-patriot tears exist in BW (no Patriot_Pawn_Tear or mosquito export in any DLCA_BW package. Arc_XAIPatriot.Patriot_Pawn_Tear and DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear exist in DLCA_EMP_Game and DLCA_ZEP_P; mosquito/patriot-tear matches also appear in DLCA_EMP_Brg11). XTurret actors: Game 3, Barge_1 3, Barge_3 4, Balloon_A 2, TurretBall_1 1, Zep 1.

**Kismet:**
- Kismet only removes tears per wave: `XSeqAct_SubstantiateObject` with ShouldUnsubstantiate=True. Examples:
  - wave 3: Game `SubstantiateObject_4` removes groups 4, 0, 1, and `Toggle_2` input 1 turns skyline `XTBarSplineActor_6` off.
  - wave 6: Game `SubstantiateObject_16` removes groups 2, 3, 0.
  - DLCA_BW_TurretBall_1's own `XSeqAct_SubstantiateObject_25` removes its group 9 on StartWave06/07/11/14/15. Its `ToggleHidden_1` unhides the balloon on StartWave05/06/10/13/14; the balloon is hidden on load.
  - DLCA_BW_Float `SeqAct_Interp_3` brings Balloon_C in and out ('Tear_Balloon_C_Brought_IN' / '_OUT').
- `DLCA_BW_Liz_Tears...XSeqEvent_RemoteEvent_1` 'StartNextWave' → `XSeqAct_SubstantiateObject_3` (unsubstantiate ObjectList 'TearsList').
- `XSeqAct_SubstantiateObject_1` handles ObjectList 'Wave4Tears'.
- Opening a tear is the player asking Elizabeth: native, not Kismet (inferred).
- The armory Entrance tear is a matinee (`Entrance.SeqAct_Interp_0`, Emitter_3/4).

How found: `pkg.py actors <level> XSubstantiatableActorGroup` via the helper tears.py (scratch: tears_table.txt, tears_*.txt); `pkg.py kismet DLCA_BW_Liz_Tears.xxx`.

#### 2d-iv. Elizabeth

- **Not placed in BW levels.**
- The always-loaded levels Elizabeth_AdultLiz, Elizabeth_Awareness and Elizabeth_Base (streaming group 'Elizabeth') hold her logic.
- Spawn: `Elizabeth_AdultLiz.TheWorld.PersistentLevel.Main_Sequence.XSeqAct_SpawnRadialAI_1`, triggered by `XSeqEvent_RemoteEvent_0` 'SpawnLiz'.
  - SpawnInfo.PawnArch=`Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia` (class XHuman, archetype Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn; forced export in DLCA_BW_P idx 72154).
  - Faction Elizabeth; bGiveDefaultLoot False.
  - Spawned around `XMarker_ElizabethInitialSpawnLocation` (2879.5, -4112.0, 100000), radius 200-1000. Out ARE_19 'LizSpawnComplete'.
- 'SpawnLiz' is sent by `Elizabeth_Base...XSeqAct_ActivateRemoteEvent_21`, after ARE_0 'DisableLizSpawn' (gated by `SeqCond_CompareBool_9`).
- What starts it in BW (verifier, traced):
  1. `DLCA_BW_Game...SeqEvent_LevelLoaded_2` → ARE_23 'ActivateElizabeth'.
  2. Elizabeth_Base RE_14 → `SetBool_9` (ElizabethShouldBeActive = True) → `Gate_12` (input 1 from RE_23 'EnableLizSpawn', input 2 from RE_22 'DisableLizSpawn'; stock Open/Close).
  3. → `Toggle_1` → `CompareBool_0` (XSeqVar_ElizabethIsActive FALSE) → `CompareBool_9` (ElizabethShouldBeActive TRUE).
  4. → ARE_0 'DisableLizSpawn' → ARE_21 'SpawnLiz'.
  - So she spawns once, when DLCA_BW_Game is loaded and visible. 'DisableLizSpawn' then closes Gate_12 (inferred).
- `Elizabeth_Base...XSeqAct_TeleportElizabethToPlayer_0` brings her to the player on remote event 'TeleportElizabethToPlayer'. In BW that event is sent by:
  - IntroCam_Nar ARE_2, after StartWave01;
  - Game ARE_8 (from RE_0 'LizInitComplete');
  - interstitial ARE_78 (arrival in the armory) and ARE_7 (leaving through the door).
- Also present: `XSeqAct_SetElizabethAbilities` x1 and `XElizabethAggroDecoy` x1 in DLCA_BW_Game; `XSeqAct_SetPlayerLizNavDestination_0` in the interstitial prefab.

How found: `pkg.py kismet Elizabeth_AdultLiz.xxx . "Spawn|RemoteEvent"`; `pkg.py kismet Elizabeth_Base.xxx`; exports_index for the archetype.

### EMP floating sections, skylines, tears, Elizabeth (2d)

**(i) XFloatingSection.**
- Counts: 30 in DLCA_EMP_Game, 1 in DLCA_EMP_P (`XFloatingSection_0`), 1 in DLCA_EMP_Armory_Game (`XFloatingSection_0`).
- Index table: `DLCA_EMP_P_FWIT.XWorldFloatingSectionIndexTable` (export 6 of `DLCA_EMP_P_FWIT_SF.xxx`; not under TheWorld, no _N suffix) maps GUID (`MapData[].ActorGuid`, equal to the section actor's `FloatingSectionGuid`) → `Index` → `LevelNames`. 22 entries, every one matched to a section actor.
- Inner sections carry the actors (spawners use their GUID). Outer sections have no FWIT entry. They are the Kismet "mover" targets, and each one has `Attached` = its inner section.

| Sec | Inner section (Game. = DLCA_EMP_Game.TheWorld.PersistentLevel.) | Outer mover | FWIT levels | Spawner collections on it |
|---|---|---|---|---|
| 1 | Game.XFloatingSection_0 | (moved directly) | Brg1 | Emp_Wave01B (4) |
| 2 | Game.XFloatingSection_6 | | Turret2 | |
| 3 | Game.XFloatingSection_2 | Game._10 | Brg2 | Emp_Wave03 (5) |
| 4 | Game.XFloatingSection_3 | Game._1 | GameB, GeoA | 60 spawners: Emp_Wave02, 04, 06, 06B, 06C, 08, 10, 10B, 10C, 11, 12, 12B |
| 5 | Game.XFloatingSection_5 | | Turret1 | |
| 6 | Game.XFloatingSection_23 | Game._25 | Brg12 | 13B, 14 |
| 7 | Game.XFloatingSection_22 | Game._24 | Brg11 | Emp_Wave13 (+ Brg11 XSubstantiatableAISpawner_2) |
| 8 | Game.XFloatingSection_7 | | Brg3 | Emp_Wave07 |
| 9 | Game.XFloatingSection_8 | | Brg4 | Emp_Wave07 |
| 10 | Game.XFloatingSection_9 | Game._14 | Brg5 | Emp_Wave07 |
| 11 | Game.XFloatingSection_15 | Game._18 | Zep, Zep_Sound | 09, 09C, 09D |
| 12 | Game.XFloatingSection_16 | | Brg6 | 09 |
| 13 | Game.XFloatingSection_17 | | Brg7 | 09 |
| 14 | Game.XFloatingSection_19 | | Brg8Corpse | 4 XAIDeadSpawner |
| 15 | Game.XFloatingSection_20 | | Brg9Corpse | 4 XAIDeadSpawner |
| 16 | Game.XFloatingSection_21 | | Brg10Corpse | 3 XAIDeadSpawner |
| 17 | Game.XFloatingSection_12 | Game._28 | Brg13 | 13B |
| 18 | Game.XFloatingSection_13 | Game._26 | Brg14 | 13C |
| 19 | Game.XFloatingSection_27 | | Turret3 | |
| 20 | DLCA_EMP_P.TheWorld.PersistentLevel.XFloatingSection_0 | | GeoB | Emp_Wave01, 03 (Flak), 05, 15 |
| 21 | Game.XFloatingSection_29 | Game._30 | Brg15 | 03B |
| 22 | DLCA_EMP_Armory_Game.TheWorld.PersistentLevel.XFloatingSection_0 | | Armory_Item | |

- Other outer-only Game sections: `_11`. Kismet interp variable names for the movers include 'Barge', 'Barge2', 'barge3', 'brg', 'brg2', 'brg6', 'brg7', 'brg14', 'bob', 'World', 'zep' (Game) and 'geoB' (DLCA_EMP_P).
- Section positions (as `XPrivateLocalLocation` of the section actor; that these are world coordinates is unverified): Game._0 (33296, 5504, -6529); Game._3 (31424, -3944, -6595); P._0 (26014, -4080, -6619); Armory._0 (-36421.1, -1475.4, -14804), yaw -3072.

Motion is all done by Kismet `SeqAct_Interp`:

| Motion | Interp | Length / period |
|---|---|---|
| Barge 'bob' loops | InterpData_2/5/6/12/14/15/21/26/27/34/36 | 7.81 s, z about -153..+105, PlayRate 0.5-1.2 |
| Brg6/7 bob | InterpData_16 | 9.0 s |
| Arrivals | InterpData_7 (Brg1) 16.4 s · _8 (Brg2) 12.0 s · _20 (Brg15) 19.4 s · _13 (Brg3/4/5) 35.4 s · _25 (Brg6/7) 12.0 s · _23 (zep) 141.6 s · _32 (Brg11) 8.0 s · _35 (Brg12/13) 12.4 s · _3 (Brg14) 17.4 s · _29/_30/_31 corpse barges 40.4/44.8/54.4 s | |
| Sec 4 'World' | InterpData_10 (10 s, W6) · _24 (9.1 s, W8) · _17 (10.0 s, W12) | |
| Sec 20 GeoB | `DLCA_EMP_P...Main_Sequence.SeqAct_Interp_0`, InterpData_0 8.524 s, RelativeToInitial to (-3943.0, 0, -1406.0); on StartWave13; reversed at PlayRate 20 ten seconds after TeleportAfterWave14 | |

GameB has 2 `XSeqAct_FloatingSectionDrift` ops in the level (`DLCA_EMP_GameB.TheWorld.PersistentLevel.Main_Sequence.Prefabs.DLCA_PurchaseRes_Seq.XSeqAct_FloatingSectionDrift_0/_1`; 2 more are the cooked prefab archetype `DLCA_Prefabs.DLCA_PurchaseRes.PrefabSequence_1.*`). There are Kismet sub-sequences 'Audio_For_Floating_Worlds'/_0/_1 (input 'StartMove': `Audio_For_Floating_Worlds_0` on StartWave06, `Audio_For_Floating_Worlds` on StartWave12; 'StopMove' e.g. `Audio_For_Floating_Worlds_1` from SeqAct_Interp_24 Completed/Reversed).

How found: `fsjoin.py` (FWIT ⋈ actors), `interp_summary.txt`, `pkg.py actors`, the walkers.

**(ii) Skylines and freight hooks.** Placed-actor counts per level are from the export index. Class names are as cooked.

| Level | Actors |
|---|---|
| DLCA_EMP_SL | 1 XTBarSplineParent, 12 XTBarSplineChildNode, 2 XTBarSplineActor, 49 XAIContextMarkerTBarJumpPoint |
| DLCA_EMP_Game | 3 XTBarSplineActor, 6 XTBarSplineLoftNode, 1 XTBarToGroundVolume |
| DLCA_EMP_GameB | 2 XTBarSplineActor, 4 XTBarSplineLoftNode |
| Brg5, Brg6, Brg7, Brg11, Brg12, Brg13, Brg14 | each: 2 XTBarSplineActor, 4 XTBarSplineLoftNode, 1 XTBarToGroundVolume |
| DLCA_EMP_Zep | 1 XTBarSplineActor, 2 XTBarSplineLoftNode, 5 XTBarToGroundVolume |
| Brg1, Brg2, Brg3, Brg15 | 1 XTBarToGroundVolume each |
| GeoA, Kyn | 2 XTBarToGroundVolume each |

- No separate "freight hook" class appears. The tear prefab `Arc_TearPrefabs.HangPoint_Small` provides hang points (sky-hook points, inferred; see (iii)).
- Kismet: 'TurnOffSkyline' (W6, W10, W12, W13) runs `DLCA_EMP_SL...XSeqAct_DetachFromSkyline` on the player. 'TurnOnSkyline' fires on W8 (reverse), W11 and W15.

How found: `awk` on exports_index.tsv by class; the wave walkers.

**(iii) Tears.**
- Class `XSubstantiatableActorGroup`: 35 in Game, 4 in GameB, 1 each in Brg7, Brg11, Brg12, Brg13, Zep, Turret1, Turret2 and Turret3.
- A group's contents (`SubEnabledActors`) appear when the tear is opened (by the player through Elizabeth (inferred)).
- Wave-start Kismet ops **unsubstantiate** (close) groups with `XSeqAct_SubstantiateObject` ShouldUnsubstantiate=True:

| Wave | Groups closed |
|---|---|
| W6 | Game _2, _4; GameB _18, _2 |
| W7 | Game _19, _20, _5, _21, _18; GameB _0, _1 |
| W8 | Game _1, _17, _10 |
| W9 | GameB _0 |
| W10 | Game _30, _37, _10; Turret2 _25 |
| W11 | Game _22, _23, _6 |
| W12 | Game _21, _2; Turret1 _24 |
| W13 | Game _25; GameB _0 |
| W15 | Game _9, _30, _11, _26, _12; Brg13 _0 |
| Transition_hub | Brg11 _36, Game _35 (Game _35 also on PlayerDied) |
| After wave 1 (TeleportAfterWave1) | Game _6, _2, _29, _17, _4, _35 |
| After wave 2 (TeleportAfterWave2) | Game _11, _21, _32, _31, _8, _9 |
| After wave 3 (TeleportAfterWave3) | Game _3, _33, _13, _38 |
| After wave 4 (TeleportAfterWave4) | Game _16, _15 |

The four "after wave" rows were missing in the first version; all 47 `XSeqAct_SubstantiateObject` ops in DLCA_EMP_Game have ShouldUnsubstantiate=True. Three (`_10` group _36, `_11` group _12, `_24` group _7) have no event upstream within 6 links, and `_1` (group _24) follows `XSeqEvent_ActorSubstantiated_0`. How found: `subst.py` (verifier scratch) over `pkg.py kismet`.

- Ally Patriot tear: `XSubstantiatableAISpawner`, archetype `DLCA_Arc_TearPrefabs.DLCA_Patriot.Patriot_Arc0`. That archetype's PawnArch is **`DLCA_Arc_Patriot.DLCA_Patriot_Pawn_Tear`**, appearance AIAppearance_Patriot_Tear. Copies are Game.XSubstantiatableAISpawner_1 (group _35) and Brg11.XSubstantiatableAISpawner_2 (group _36).
- Turret tears are `XTurret`: Gun balloons in Turret1/2/3 (Turret_GunBalloon_Arc1), Sandbags MG/RPG statues in Game, and Turret_Airship_Bombardment in Game _24.
- No mosquito or other spawned allies were found.

| Level | Group (<level>.TheWorld.PersistentLevel.) | Tear prefab archetype | Location | Key actors brought |
|---|---|---|---|---|
| Brg11 | XSubstantiatableActorGroup_36 | DLCA_Arc_TearPrefabs.DLCA_Patriot.Patriot_Arc2 | 29830.5, -4228.4, -4603.1 | XSubstantiatableAISpawner (Patriot_Arc0) |
| Brg12 | XSubstantiatableActorGroup_0 | Arc_TearPrefabs.Decoy_Booker.Decoy_LizRoom_Arc0 | 31240.0, -1250.0, -4300.0 | XElizabethAggroDecoy (Decoy_LizRoom_21Arc0) |
| Brg13 | XSubstantiatableActorGroup_0 | Arc_TearPrefabs.HealthPickup_ShippingCrate.HealthPickup_ShippingCrate_2Arc0 | 30170.3, -231.8, -4295.9 | XLootContainerKActor (HealthPickUp_ShippingCrate_Arc1), XLootContainerKActor (HealthPickUp_ShippingCrate_Arc2) |
| Brg7 | XSubstantiatableActorGroup_0 | Arc_TearPrefabs.HealthPickup_ShippingCrate.HealthPickup_ShippingCrate_2Arc0 | 28264.3, -11142.7, -1829.9 | XLootContainerKActor (HealthPickUp_ShippingCrate_Arc1), XLootContainerKActor (HealthPickUp_ShippingCrate_Arc2) |
| Game | XSubstantiatableActorGroup_0 | Arc_TearPrefabs.VigorPickup_Barrel_Salts.WeaponPickup_Barrel_SniperRifle_Founder_1Arc0 | 22057.1, -6420.0, -6804.5 | XLootContainerKActor (VigorPickup_Barrel_Salts_22Arc0) |
| Game | XSubstantiatableActorGroup_1 | Arc_TearPrefabs.Hazard_WaterPatch_Hydrant.Hazard_WaterPatch_Hydrant_3Arc0 | 27165.8, -7088.4, -7275.5 | - |
| Game | XSubstantiatableActorGroup_10 | Arc_TearPrefabs.Turret_Sandbags_RPG.Turret_Statue_MachineGun_Arc3 | 26865.3, -5238.1, -6541.9 | XTurret (Turret_Sandbags_RPG_7Arc0) |
| Game | XSubstantiatableActorGroup_11 | Arc_TearPrefabs.VigorPickup_Barrel_Salts.WeaponPickup_Barrel_SniperRifle_Founder_1Arc0 | 34277.2, -6650.4, -4388.5 | XLootContainerKActor (VigorPickup_Barrel_Salts_22Arc0) |
| Game | XSubstantiatableActorGroup_12 | Arc_TearPrefabs.Hazard_OilPatch_MechanicalHorse.OilPatch_MechanicalHorse_1Arc0 | 32675.6, -3197.1, -4736.0 | - |
| Game | XSubstantiatableActorGroup_13 | Arc_TearPrefabs.Hazard_TeslaCoil_Single.Hazard_TeslaCoil_Single_Arc0 | 26898.0, -4163.0, -6216.0 | - |
| Game | XSubstantiatableActorGroup_15 | Arc_TearPrefabs.WeaponPickup_Barrel_RPG_Founder.WeaponPickup_Barrel_SniperRifle_Founder_1Arc0 | 28112.1, -4772.0, -6580.5 | XLootContainerKAsset (WeaponPickup_Barrel_RPG_Founder_12Arc0), XLootContainerKAsset (WeaponPickup_Barrel_RPG_Founder_12Arc1) |
| Game | XSubstantiatableActorGroup_16 | Arc_TearPrefabs.WeaponPickup_Barrel_Carbine_VP.WeaponPickup_Barrel_SniperRifle_Founder_1Arc0 | 30916.0, -3406.8, -6596.5 | XLootContainerKAsset (WeaponPickup_Barrel_Carbine_VP_19Arc0), XLootContainerKAsset (WeaponPickup_Barrel_Carbine_VP_19Arc1) |
| Game | XSubstantiatableActorGroup_17 | Arc_TearPrefabs.Turret_Sandbags_RPG.Turret_Statue_MachineGun_Arc3 | 26862.4, -2977.2, -6541.9 | XTurret (Turret_Sandbags_RPG_7Arc0) |
| Game | XSubstantiatableActorGroup_18 | Arc_TearPrefabs.Cover_PoliceBarricade.SmallCover_PoliceBarricade_1Arc0 | 26955.2, -5686.3, -7263.6 | - |
| Game | XSubstantiatableActorGroup_19 | Arc_TearPrefabs.WeaponPickup_Barrel_SniperRifle_Founder.WeaponPickup_Barrel_SniperRifle_Founder_1Arc0 | 26602.0, -3043.1, -7368.5 | XLootContainerKAsset (WeaponPickup_Barrel_SniperRifle_Founder_Arc2), XLootContainerKAsset (WeaponPickup_Barrel_SniperRifle_Founder_Arc4) |
| Game | XSubstantiatableActorGroup_2 | Arc_TearPrefabs.Decoy_Booker.Decoy_LizRoom_Arc0 | 30265.0, 1304.0, -7880.0 | XElizabethAggroDecoy (Decoy_LizRoom_21Arc0) |
| Game | XSubstantiatableActorGroup_20 | Arc_TearPrefabs.Cover_PoliceBarricade.SmallCover_PoliceBarricade_1Arc0 | 29855.2, -1985.3, -7656.6 | - |
| Game | XSubstantiatableActorGroup_21 | Arc_TearPrefabs.Decoy_Booker.Decoy_LizRoom_Arc0 | 29929.8, -3435.6, -6542.0 | XElizabethAggroDecoy (Decoy_LizRoom_21Arc0) |
| Game | XSubstantiatableActorGroup_22 | Arc_TearPrefabs.Hazard_WaterPatch_Hydrant.Hazard_WaterPatch_Hydrant_3Arc0 | 27973.5, 2325.1, -7896.5 | - |
| Game | XSubstantiatableActorGroup_23 | Arc_TearPrefabs.Hazard_OilPatch_MechanicalHorse.OilPatch_MechanicalHorse_1Arc0 | 30217.6, 2455.9, -7960.0 | - |
| Game | XSubstantiatableActorGroup_24 | Arc_TearPrefabs.Turret_Airship_Bombardment.Turret_Airship_Bombardment_Arc2 | 29170.1, 4416.8, -3568.1 | XTurret (Turret_Airship_Bombardment_Arc1) |
| Game | XSubstantiatableActorGroup_25 | Arc_TearPrefabs.HangPoint_Small.HangPoint_Small_Arc6 | 29996.1, -6112.5, -6940.9 | - |
| Game | XSubstantiatableActorGroup_26 | Arc_TearPrefabs.HangPoint_Small.HangPoint_Small_Arc6 | 35461.6, -627.5, -3327.9 | - |
| Game | XSubstantiatableActorGroup_29 | Arc_TearPrefabs.WeaponPickup_Barrel_RPG_Founder.WeaponPickup_Barrel_SniperRifle_Founder_1Arc0 | 28826.1, -3397.0, -6588.5 | XLootContainerKAsset (WeaponPickup_Barrel_RPG_Founder_12Arc0), XLootContainerKAsset (WeaponPickup_Barrel_RPG_Founder_12Arc1) |
| Game | XSubstantiatableActorGroup_3 | Arc_TearPrefabs.WeaponPickup_Hearth_MachineGun_VP.LargeCover_Fireplace_SniperRifle_Arc0 | 28835.7, -4135.7, -8038.2 | XLootContainerKAsset (WeaponPickup_Hearth_MachineGun_VP_5Arc0) |
| Game | XSubstantiatableActorGroup_30 | Arc_TearPrefabs.VigorPickup_Barrel_Salts.WeaponPickup_Barrel_SniperRifle_Founder_1Arc0 | 35974.3, -3232.3, -4580.5 | XLootContainerKActor (VigorPickup_Barrel_Salts_22Arc0) |
| Game | XSubstantiatableActorGroup_31 | Arc_TearPrefabs.HealthPickup_ShippingCrate.HealthPickup_ShippingCrate_2Arc0 | 24477.4, -7306.0, -6758.9 | XLootContainerKActor (HealthPickUp_ShippingCrate_Arc1), XLootContainerKActor (HealthPickUp_ShippingCrate_Arc2) |
| Game | XSubstantiatableActorGroup_32 | Arc_TearPrefabs.HealthPickup_ShippingCrate.HealthPickup_ShippingCrate_2Arc0 | 32937.2, 4112.8, -8176.9 | XLootContainerKActor (HealthPickUp_ShippingCrate_Arc1), XLootContainerKActor (HealthPickUp_ShippingCrate_Arc2) |
| Game | XSubstantiatableActorGroup_33 | Arc_TearPrefabs.WeaponPickup_Barrel_SniperRifle_Founder.WeaponPickup_Barrel_SniperRifle_Founder_1Arc0 | 32112.1, -5152.0, -4690.5 | XLootContainerKAsset (WeaponPickup_Barrel_SniperRifle_Founder_Arc2), XLootContainerKAsset (WeaponPickup_Barrel_SniperRifle_Founder_Arc4) |
| Game | XSubstantiatableActorGroup_35 | DLCA_Arc_TearPrefabs.DLCA_Patriot.Patriot_Arc2 | 25310.9, 70.6, -6763.1 | XSubstantiatableAISpawner (Patriot_Arc0) |
| Game | XSubstantiatableActorGroup_36 | Arc_TearPrefabs.Hazard_TeslaCoil_Single.Hazard_TeslaCoil_Single_Arc0 | 34098.0, -8115.0, -4024.0 | - |
| Game | XSubstantiatableActorGroup_37 | Arc_TearPrefabs.HealthPickup_ShippingCrate.HealthPickup_ShippingCrate_2Arc0 | 33398.2, -7677.2, -7292.9 | XLootContainerKActor (HealthPickUp_ShippingCrate_Arc1), XLootContainerKActor (HealthPickUp_ShippingCrate_Arc2) |
| Game | XSubstantiatableActorGroup_38 | Arc_TearPrefabs.HangPoint_Small.HangPoint_Small_Arc6 | 24145.7, -5537.5, -4243.9 | - |
| Game | XSubstantiatableActorGroup_4 | Arc_TearPrefabs.HealthPickup_ShippingCrate.HealthPickup_ShippingCrate_2Arc0 | 27157.2, -873.4, -7469.1 | XLootContainerKActor (HealthPickUp_ShippingCrate_Arc1), XLootContainerKActor (HealthPickUp_ShippingCrate_Arc2) |
| Game | XSubstantiatableActorGroup_5 | Arc_TearPrefabs.Cover_PoliceBarricade.SmallCover_PoliceBarricade_1Arc0 | 27018.2, -2505.3, -7267.6 | - |
| Game | XSubstantiatableActorGroup_6 | Arc_TearPrefabs.Turret_Sandbags_MachineGun.Turret_Statue_MachineGun_Arc3 | 27364.9, 5068.1, -7293.9 | XTurret (Turret_Statue_MachineGun_Arc1) |
| Game | XSubstantiatableActorGroup_7 | Arc_TearPrefabs.WeaponPickup_Barrel_MachineGun_VP.WeaponPickup_Barrel_SniperRifle_Founder_1Arc0 | 28865.1, 1764.0, -8916.5 | XLootContainerKAsset (WeaponPickup_Barrel_MachineGun_VP_22Arc0), XLootContainerKAsset (WeaponPickup_Barrel_MachineGun_VP_22Arc1) |
| Game | XSubstantiatableActorGroup_8 | Arc_TearPrefabs.Cover_AppleCart.SmallCover_AppleCart_Arc2 | 28878.7, -4391.3, -6509.4 | - |
| Game | XSubstantiatableActorGroup_9 | Arc_TearPrefabs.Turret_Sandbags_MachineGun.Turret_Statue_MachineGun_Arc3 | 34521.8, -4144.1, -4525.9 | XTurret (Turret_Statue_MachineGun_Arc1) |
| GameB | XSubstantiatableActorGroup_0 | Arc_TearPrefabs.HangPoint_Small.HangPoint_Small_Arc6 | 31280.0, -5133.2, -5360.9 | - |
| GameB | XSubstantiatableActorGroup_1 | Arc_TearPrefabs.HangPoint_Small.HangPoint_Small_Arc6 | 31263.8, -3167.9, -3725.9 | - |
| GameB | XSubstantiatableActorGroup_18 | Arc_TearPrefabs.WeaponPickup_Hearth_GatlingGun.LargeCover_Fireplace_SniperRifle_Arc0 | 34899.1, -4127.6, -6590.2 | XLootContainerKAsset (WeaponPickup_Hearth_GatlingGun_4Arc0) |
| GameB | XSubstantiatableActorGroup_2 | Arc_TearPrefabs.VigorPickup_Barrel_Salts.WeaponPickup_Barrel_SniperRifle_Founder_1Arc0 | 35946.4, -1781.3, -4388.5 | XLootContainerKActor (VigorPickup_Barrel_Salts_22Arc0) |
| Turret1 | XSubstantiatableActorGroup_24 | Arc_TearPrefabs.Turret_GunBalloon.Turret_GunBalloon_Arc0 | 29584.5, -1458.0, -5282.0 | XTurret (Turret_GunBalloon_Arc1) |
| Turret2 | XSubstantiatableActorGroup_25 | Arc_TearPrefabs.Turret_GunBalloon.Turret_GunBalloon_Arc0 | 29584.5, -7066.0, -3493.0 | XTurret (Turret_GunBalloon_Arc1) |
| Turret3 | XSubstantiatableActorGroup_4 | Arc_TearPrefabs.Turret_GunBalloon.Turret_GunBalloon_Arc0 | 27703.5, -1804.4, -3498.6 | XTurret (Turret_GunBalloon_Arc1) |
| Zep | XSubstantiatableActorGroup_0 | Arc_TearPrefabs.Decoy_Booker.Decoy_LizRoom_Arc0 | 31328.5, -16035.0, -2341.0 | XElizabethAggroDecoy (Decoy_LizRoom_21Arc0) |

How found: `tears2.py` over `pkg.py actors` (scratch `tears_compact.txt`); `pkg.py props` on the Patriot tear archetype.

**(iv) Elizabeth.**
- The levels `Elizabeth_Base`, `Elizabeth_AdultLiz` and `Elizabeth_Awareness` are AlwaysLoaded under DLCA_EMP_P.
- Spawn chain:
  1. 'ActivateElizabeth' (DLCA_EMP_P, after PlayerSpawned and the Elizabeth levels are visible; also Transition) goes to `Elizabeth_Base...XSeqEvent_RemoteEvent_14`.
  2. That sets SetBool ElizabethShouldBeActive, then 'DisableLizSpawn', then **'SpawnLiz'**.
  3. 'SpawnLiz' goes to `Elizabeth_AdultLiz.TheWorld.PersistentLevel.Main_Sequence.XSeqAct_SpawnRadialAI_1`, around `Elizabeth_AdultLiz.TheWorld.PersistentLevel.XMarker_ElizabethInitialSpawnLocation`, radius 200-1000. It has PawnArch **`Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia`** (class XHuman; the same archetype is cooked in DLCA_BW_P, DLCA_EMP_P, DLCA_HUB_P, DLCA_TWN_P, DLCA_ZEP_P and base-game S_EMP_P, S_EMP2_P), Faction Elizabeth, and is followed by 'LizSpawnComplete'.
- The Elizabeth_* levels exist twice: `DLC\DLCA\CookedPCConsole_FR\Elizabeth_AdultLiz.xxx` (5264 bytes) and `XGame\CookedPCConsole_FR\Elizabeth_AdultLiz.xxx` (5207 bytes); both copies' `XSeqAct_SpawnRadialAI_1` use the same PawnArch. Which copy loads is not readable statically.
- DLCA_EMP_P contains the controller archetype `Arc_XAIElizabeth.XAIElizabethController_Controller` (class XAIElizabethController; a cooked archetype, not a placed actor).
- Teleports: IntroCam 'TeleportLiztoMarker' (XMarker_0); the armory and GameB fire 'TeleportElizabethToPlayer'.

How found: `pkg.py kismet Elizabeth_Base.xxx / Elizabeth_AdultLiz.xxx`; export index.

### TWN floating sections, skylines, tears, Elizabeth (2d)

#### 2d (i) Floating sections

- There are 33 `DLCA_TWN_FloatControl.TheWorld.PersistentLevel.XFloatingSection_0..32`.
- All moved by Matinee (`SeqAct_Interp`/`InterpData_*` in FloatControl's Main_Sequence; Interp group vars name the section).
- Spawner `SpawnFloatingSectionGuid` → section (Guid A shown):

| Section | Role (from Interp group names / spawner labels) | Guid A | Rest loc | Base | Motion |
|---|---|---|---|---|---|
| FS0 | BhookA (freight hook A; 1 unused spawner) | 4028098667 | (5223.9, -5453.4, -5433.0) | - | InterpData_34/35/49 'BhookA' |
| FS1 | Hotel island (18 spawners, 15 used live) | 1508439378 | (11577.6, -5771.8, -6098.0) | - | 20 s idle loop InterpData_1 (group Hotel, z span 224); relocated between waves by one-shot InterpData_26/29/34/35/36/49 |
| FS2 | Rooftop island (21; 19 live) | 4276745748 | (3261.0, -9148.0, -7134.0) | - | 20 s idle loop InterpData_1/_2 (z -7134..-7018); one-shot InterpData_26/34/35/49 |
| FS3 | Atrium island (19; 16 live) | 1536180902 | (2080.0, -3882.0, -4460.0) | - | 20 s idle loop InterpData_1/_3 (z -4621..-4460); one-shot InterpData_26/35/36/49 |
| FS4 | Barge E inner (6; 4 live) | 3152317398 | (1420.0, -13355.0, -5691.0) | FS27, rel (188, 165, -129) | bob InterpData_41 (7.8056 s, z -153..105) |
| FS5 | BhookC | 2084922700 | (8777.2, -9299.2, -4911.0) | - | InterpData_34/35/49 'BhookC' |
| FS6 | Barge A inner | 2148264271 | (10892.0, -1457.0, -5534.0) | FS23 | bob InterpData_38 |
| FS7 | Barge B inner (10; 10 live) | 962479796 | (6556.6, -7620.7, -4955.0) | FS24 | bob InterpData_39 |
| FS8 | Barge C inner (11; 10 live) | 2042570077 | (7134.6, -3015.9, -2759.0) | FS25 | loop InterpData_27 (10 s, z -160..0) |
| FS9 | Barge D inner | 1534873359 | (-2727.0, -344.0, -2837.0) | FS26 | bob InterpData_40 |
| FS10 | Barge F inner (12; 9 live) | 4113323387 | (2443.0, -6117.0, -2798.0) | FS28 | bob InterpData_42 |
| FS11 | Barge G inner (9; 9 live) | 4281851384 | (17.0, -8201.0, -5873.0) | FS29 | bob InterpData_43 |
| FS12 / FS13 / FS14 | balloon-tear carriers (by proximity to Bloon_Tear_3 / _4 / _1, inferred) | 3440819721 / 2578200396 / 1538566402 | (7371.1, -11979.6, -5934.0) / (14068.4, -6260.6, -4757.0) / (5047.2, -356.1, -2353.0) | - | looping 75-85 s paths (InterpData_20/22/24) |
| FS15 | Barge H inner (1; 1 live) | 1505222284 | (3153.0, -5800.0, -5685.0) | FS30 | bob InterpData_44 |
| FS16 | Barge I inner | 1507737210 | (9770.0, -9606.0, -5285.0) | FS31 | bob InterpData_45 |
| FS17 | Barge J inner | 1029455571 | (8217.0, 110.0, -3205.0) | FS32 | bob InterpData_17 |
| FS18-FS21 | no spawners (FS18 InterpData_30, FS20 InterpData_28 at StartWave04) | - | e.g. FS18 (-523.8, -5014.6, -5348.0) | - | one-shot moves |
| FS22 | BhookB | 4251038884 | (162.0, -10931.6, -5759.0) | - | InterpData_34/49 'BhookB' |
| FS23..FS32 | barge A..J outer movers (Attached = inner) | e.g. FS25 2884270330 | e.g. FS25 (7232.0, -3136.0, -2708.0) | - | barge paths (length, PlayRate): FS24 InterpData_31 (9.5, 0.5), FS25 InterpData_48 (12.5, 0.7), FS26 InterpData_47 (36), FS27 InterpData_37 (16) and _11 (22.5, 0.85), FS28 InterpData_50 (15), FS29 InterpData_46 (12, 0.6), FS30 InterpData_33 (47.5, 0.6), FS23 InterpData_6 (25), FS31 InterpData_8 (15), FS32 InterpData_13 (15) |

- Barge letter → (outer, inner): A (23, 6), B (24, 7), C (25, 8), D (26, 9), E (27, 4), F (28, 10), G (29, 11), H (30, 15), I (31, 16), J (32, 17).
- Barge events in FloatControl: 'Barge X START', 'Barge X Alternate', 'BargeX_StartPosition(2)', 'Barge X Parked', 'Reset Barges'.
- Other sections:
  - `DLCA_TWN_Sky` XFloatingSection_0..2 (TuneOut=True, background).
  - `DLCA_TWN_IntroCam_Nar` XFloatingSection_0, 1.
  - `DLCA_TWN_Armory_Game.TheWorld.PersistentLevel.XFloatingSection_0` at (-36421.1, -1475.4, -14804.0), yaw -3072, Guid A 783211458.
- How found: `pkg.py props DLCA_TWN_FloatControl.xxx 'XFloatingSection|InterpData|InterpTrackMove'`; scratch `fs.py`, `interp.py`, `barge_fs.py`; guid → section map in `guid2sec.json`.

#### 2d (ii) Skyline rails and freight hooks

- Positions as `pkg.py actors` prints them; section attachment not serialized. Section by proximity (inferred).

| Level | Actor (`<level>.TheWorld.PersistentLevel.`) | Archetype | Pos | Id |
|---|---|---|---|---|
| DLCA_TWN_Geo_Skyline | XTBarSplineActor_2 | Arc_XZiplines.BasicSkyline.ZiplineSplineActorBasic | (-640, 3414, -2816), spline length 80075.0 | 3 |
| DLCA_TWN_Geo_Skyline | XTBarSplineActor_3 | same | (-640, 3114, -2816), spline length 76694.5 | 4 |
| DLCA_TWN_BHook_A | XTBarSplineActor_0 (hook) + XAIContextMarkerBollardAttachPoint_0 | Arc_XZiplines.Hangpoint.Hangpoint_Prefab.Hangpoint_Prefab_Arc5 / _3Arc0 | (4911.0, -4838.2, -5108.0) (FS0) | 0 |
| DLCA_TWN_BHook_B | XTBarSplineActor_0 + XAIContextMarkerBollardAttachPoint_0 | same | (869.3, -10939.1, -5389.0) (FS22) | 1 |
| DLCA_TWN_BHook_C | XTBarSplineActor_0 + XAIContextMarkerBollardAttachPoint_0 | same | (8592.2, -9930.5, -4537.0) (FS5) | 2 |
| DLCA_TWN_Barge_D | XTBarSplineActor_7, _8 + Bollard _6, _7 | Arc_XZiplines.Hangpoint.Hangpoint_Barge_PFB.Hangpoint_Barge_PFB_Arc0 / _Arc4 | (-3180.2, -88.9, -2008.0), (-2306.2, -88.9, -2008.0) | 5, 6 |
| DLCA_TWN_Barge_E | XTBarSplineActor_5, _6 + Bollard _4, _5 | same | (1917.7, -13209.7, -4864.0), (1299.7, -13827.7, -4864.0) | 7, 8 |
| DLCA_TWN_Barge_G | XTBarSplineActor_3, _4 + Bollard _2, _3 | same | (-424.2, -7920.9, -5040.0), (449.8, -7920.9, -5040.0) | 9, 10 |

- No placed rails in the other levels.
- `DLCA_TWN_Game` holds 53 XAIBehaviorChaseOnSkyline and 24 XAIBehaviorIsTargetOnHookPoint (AI behaviour objects, not rails).
- How found: export index grep `XTBarSplineActor|Bollard` per TWN package; `pkg.py actors <level> 'XTBarSplineActor|XAIContextMarkerBollard'`.

#### 2d (iii) Tears

- Class `XSubstantiatableActorGroup`, archetypes `Arc_TearPrefabs.*`. Opened by Elizabeth in play (normal tear mechanics).
- Closed between waves: `'Wave Loading Event'` → each level's `XSeqEvent_RemoteEvent_6` → `XSeqAct_SubstantiateObject` (ShouldUnsubstantiate=True).

| Level | Group (PersistentLevel.) | Brings (archetype) | Pos |
|---|---|---|---|
| DLCA_TWN_Bloon_Tear_1 | XSubstantiatableActorGroup_0 (+ XTurret_0) | Turret_GunBalloon.Turret_GunBalloon_Arc0 (gun-balloon turret, XTurret Turret_GunBalloon_Arc1) | (4999.6, -278.1, -1848.0) |
| DLCA_TWN_Bloon_Tear_2 | XSubstantiatableActorGroup_2 (+ XTurret_2) | same | (577.0, -10902.3, 401.0); level never streamed (inferred unused) |
| DLCA_TWN_Bloon_Tear_3 | XSubstantiatableActorGroup_3 (+ XTurret_3) | same | (7300.4, -11916.0, -5441.0) |
| DLCA_TWN_Bloon_Tear_4 | XSubstantiatableActorGroup_4 (+ XTurret_4) | same | (13978.5, -6285.0, -4257.0) |
| DLCA_TWN_Geo_Atrium | _1 / _2 / _3 / _4 / _5 / _7 / _9 | Turret_Sandbags_MachineGun (MG turret) / Decoy_Booker / WeaponPickup_Barrel_MachineGun_VP / HealthPickup_ShippingCrate / WeaponPickup_Barrel_RPG_Founder / Hazard_TeslaCoil_Single / WeaponPickup_Barrel_Carbine_Founder | (2688.7, -1078.2, -3389.9) / (6162.2, -586.1, -3952.0) / (978.2, -2222.3, -3624.5) / (221.2, -3481.8, -4524.9) / (4003.1, -3480.0, -4564.5) / (2036.0, -4091.0, -4206.0) / (6196.0, 1060.7, -3988.5) |
| DLCA_TWN_Geo_Hotel | _0 / _1 / _4 / _5 / _6 / _7 | HealthPickup_ShippingCrate / WeaponPickup_Barrel_MachineGun_Founder / WeaponPickup_Hearth_HandCannon_Founder / VigorPickup_Podium_Salts / VigorPickup_Barrel_Salts / WeaponPickup_Hearth_FlakCannon_Founder | (11869.2, -4681.8, -5964.9) / (12807.4, -6540.8, -6072.5) / (11162.3, -6236.9, -5902.2) / (11971.5, -7447.9, -5935.5) / (14411.1, -5693.4, -6072.5) / (10582.6, -5708.4, -5898.2) |
| DLCA_TWN_Geo_Rooftops | _0 / _1 / _2 / _3 / _4 / _8 / _10 / _11 / _14 | HealthPickup_ShippingCrate / Turret_Sandbags_MachineGun / Decoy_Booker / Cover_BrickWall / Cover_BrickWall / Turret_Statue_RPG / WeaponPickup_Barrel_Carbine_VP / WeaponPickup_Barrel_Shotgun_Founder / VigorPickup_Barrel_Salts | (1508.6, -7791.2, -7092.9) / (6025.8, -9522.7, -6617.9) / (4977.9, -6776.9, -6990.0) / (3185.8, -11524.5, -6923.4) / (6824.8, -10133.5, -6404.4) / (2134.3, -10794.5, -6865.3) / (3759.2, -12106.0, -7028.5) / (1437.1, -8992.0, -7122.5) / (4045.1, -7588.0, -7024.5) |

- Balloon-tear visibility: FloatControl `'Hide Balloon Tears'` (XSeqEvent_RemoteEvent_59) → 'Hide Balloon Tear1/3/4' → each Bloon_Tear level's `XSeqEvent_RemoteEvent_62` → `SeqAct_ToggleHidden_0` input 0.
  - 'Unhide …' → `XSeqEvent_RemoteEvent_61` → input 1.
  - Sent at StartWave01/04/10..15 (hide). 'Unhide Balloon Tears' comes from `DLCA_TWN_Game` Switch_2 Link 5 (XSeqAct_ActivateRemoteEvent_152) and from FloatControl on 'Reset Geo 1' (XSeqAct_ActivateRemoteEvent_145), 'Reset Geo 2' (_150), 'Reset Geo 3' / 'Reset Geo 3B' (_152, via SeqAct_SetFloat_6) and 'Reset Geo 4' (_148).
- `DLCA_TWN_Balloon_A..D` (one placed XTurret each, e.g. `DLCA_TWN_Balloon_A.TheWorld.PersistentLevel.XTurret_1`, archetype Arc_XTurret.Turret_GunBalloon_Base) are never streamed (inferred unused).
- No mosquito, motorized patriot or freight-hook tears.
- How found: export index grep `XSubstantiatableActorGroup`; `pkg.py actors`; `ktrace.py ev 'balloon tear'`; `pkg.py kismet DLCA_TWN_Bloon_Tear_1.xxx`.

#### 2d (iv) Elizabeth

- Not placed in any TWN level.
- Elizabeth_Base (306 exports) and Elizabeth_AdultLiz (20) are always loaded (`LevelStreamingAlwaysLoaded_6` / `_9`), with Elizabeth_Awareness (`_5`).
- `DLCA_TWN_P` `SeqEvent_PlayerSpawned_0` → `SeqAct_WaitForLevelsVisible`(Elizabeth_Base, Elizabeth_AdultLiz) → `XSeqAct_ActivateRemoteEvent_0` `'ActivateElizabeth'`.
- Spawn chain (packages `DLC\DLCA\CookedPCConsole_FR\Elizabeth_Base.xxx` and `Elizabeth_AdultLiz.xxx`; same-named copies exist in `XGame\CookedPCConsole_FR`):
  1. `Elizabeth_Base.TheWorld.PersistentLevel.Main_Sequence.XSeqEvent_RemoteEvent_14` 'ActivateElizabeth' → SeqAct_SetBool_9 → SeqAct_Gate_12 → SeqAct_Toggle_1 → SeqCond_CompareBool_0 FALSE → SeqCond_CompareBool_9 TRUE → XSeqAct_ActivateRemoteEvent_0 'DisableLizSpawn' → XSeqAct_ActivateRemoteEvent_21 'SpawnLiz'.
  2. `Elizabeth_AdultLiz.TheWorld.PersistentLevel.Main_Sequence.XSeqEvent_RemoteEvent_0` 'SpawnLiz' → **`XSeqAct_SpawnRadialAI_1`** (SpawnInfo PawnArch **`Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia`**, Faction Elizabeth, bGiveDefaultLoot False; centre `Elizabeth_AdultLiz.TheWorld.PersistentLevel.XMarker_ElizabethInitialSpawnLocation` at (2879.5, -4112.0, 100000.0); radius 200..1000) → XSeqAct_ActivateRemoteEvent_19 'LizSpawnComplete'.
- `'TeleportElizabethToPlayer'` is sent by `DLCA_TWN_IntroCam_Nar` `XSeqAct_ActivateRemoteEvent_2` (non-first-time branch, after 'TeleportPlayerToAtrium') and by the armory prefab `XSeqAct_ActivateRemoteEvent_7`/`_78`.
  - In `Elizabeth_Base` the listener `XSeqEvent_RemoteEvent_10` → `SeqCond_CompareBool_5` (XSeqVar_ElizabethIsActive) TRUE → `XSeqAct_TeleportElizabethToPlayer_0` (PreferredDistanceFromPlayer=1000); the same op is also fed by `SeqEvent_PlayerSpawned_0` 'Respawn Only' and by the console event `SeqEvent_Console_10`.
- Archetype: `Arc_XAIElizabeth.XAI_ElizabethAdult_Pawn_6Emporia` (from Elizabeth_AdultLiz, not a TWN package).
- How found: `ktrace.py ev 'activateelizabeth|teleportelizabethtoplayer'`; `pkg.py kismet Elizabeth_Base.xxx` / `Elizabeth_AdultLiz.xxx` 'Main_Sequence' (verifier: `kg.py fwd`); `pkg.py actors Elizabeth_AdultLiz.xxx XMarker`.

## Starting a wave: Prepare for battle and the armory door (2e)

Armory prefab prefixes: ZEP `IR`, BW `IAP`, EMP `PFB.`, TWN `P.` = `DLCA_<X>_Armory_Game.TheWorld.PersistentLevel.Main_Sequence.Prefabs.DLCA_InterstitialRoom_PFB_Seq`. The hub side (menu entry, checkpoints) is in "The paintings and the arena locks".

### ZEP wave start (2e)

**IR** below = `DLCA_ZEP_Armory_Game.TheWorld.PersistentLevel.Main_Sequence.Prefabs.DLCA_InterstitialRoom_PFB_Seq`.

**Wave 1 (first entry).** `DLCA_ZEP_IntroCam_Nar` handles it:
1. `ZEP_Loading_Screen_Closed` has two receivers:
   - `XSeqEvent_RemoteEvent_0` → `SeqAct_Gate_2` (open, AutoCloseCount 1) → `XSeqAct_ActivateRemoteEvent_5` **`StartWave1`** + `_22` `UnhideIntroCamBooker` + `_1` `TeleportLiztoMarker` (XMarker_3). This fires on both paths, so `LaunchFirstTimeWave` / CurrentWave=1 / wave-1 spawn happen as the loading screen closes (Gate open by default: UE3 default, inferred).
   - `XSeqEvent_RemoteEvent_3` → `SeqCond_CompareBool_0` (bPlayedFirst) + `SeqAct_Gate_3`:1:
     - TRUE → `SeqAct_Teleport_0` (player to `IntroCam_Nar` `XMarker_2` (-919, -3398, 10310)) + `StartWave1`; `Teleport_0` → `SeqAct_WaitForLevelsVisible_0` [DLCA_ZEP_Game, DLCA_ZEP_Geo] → step 2.
     - FALSE → `SetBool_0` (bPlayedFirst=True; also opens `Gate_0`) → `TogglePreventDeath_1` → `SetPhysics_0` → `XSeqAct_PlayScriptedSequence_0` (fly-by).
2. 'Sequence Cleaned Up' (or `WaitForLevelsVisible_0` 'Finished') → `PlayerAbilityFilter_1` → `SetPhysics_1` → `XSeqAct_ActorSetFaction_0` (Founders) → `TogglePreventDeath_0`:1 → `_2` `TeleportElizabethToPlayer`; in parallel `XSeqAct_UIShowText_0` 'The O.P.S Zeal' (no output link).
3. → `XSeqAct_ActivateRemoteEvent_44` **`StartWave01`** → `_19` `'Start Waves'` → `_3` `UnloadFlyByCamGeo` → `SeqAct_JoinFloatingSection_1` → `_0` `StartShipWobbleDucky` → `XSeqAct_MemoryGate_0` → `_38` `UpdateEnemyCount`.
4. In `DLCA_ZEP_Game`, `StartWave01` (`XSeqEvent_RemoteEvent_44`) → `XSeqAct_MemoryGate_0`:1; its input 0 comes from `Interstitial_Reward_NEXT_BR` (step 5) → `XSeqEvent_RemoteEvent_18` → `SeqAct_Switch_0` Link 1 → `Gate_4` → `SetObject_10` (Challenge_Loot = `DLCA_Arc_GenQuests.Loot_Quest_DLCA_ZEP_Ribbon01`) → `SetObject_11` (Challenge_Quest = `DLCA_Arc_GenQuests.Quest_DLCA_ZEP_Ribbon01`) → `SetBool_33` (ChallengeIsPositive). MemoryGate out → `XSeqAct_ActivateRemoteEvent_0` **`GiveChallenge`** + `_6` `ModalBRCFirst` (adaptive training `DLCA_Arc_AdaptiveTraining.Messages.DLCA_BRCIntro`, EXATD_ModalMessage).
5. In IR, `'Start Waves'` → `Gate_14` → `ShowHideChallengeUI_11` → `WaveDisplay_8` → `UpdateEnemiesLeft_5`:1 → `IR.XSeqAct_ActivateRemoteEvent_21` `Interstitial_Reward_NEXT_BR`.
6. In `DLCA_ZEP_IntroCam_Nar`: `AISpawned` (`XSeqEvent_RemoteEvent_64`) → `XSeqAct_MemoryGate_0`:1 (input 0 = `StartShipWobbleDucky` sender, input 2 = `SeqAct_Delay_0` after `_38`). `SetNeutralForFlyIn` (`XSeqEvent_RemoteEvent_2`) → `Gate_0` (closed until the first-time path opens it) → `ActorSetFaction_1` Catatonic.

**"PREPARE FOR BATTLE" modal (the match is inferred: see Open points, item 1).**
- Op: `DLCA_ZEP_Game.TheWorld.PersistentLevel.Main_Sequence.Sequence_6.XSeqAct_DisplayModalDialog_1`.
- ModalDialogArchetypeToDisplay: `DLCA_Arc_GFxMovies.DLCA_BlueRibbonModal`, class XDLCA_SPChallengeModalScreen (DLCA_ZEP_P export 69277). It has type `XDLCA_MST_BlueRibbonDisplay`, ScreenTitleLocKey `NextBlueRibbon`, MovieInfo `DLCA_GFxMovieInfos.BlueRibbonModal_Data` and InputContext `Arc_XInput.UIOnlyInputContext`.
- Localization (`DLC\DLCA\Localization\INT\UserInterface.INT` [XDLCA_SPChallengeModalScreen]): NextBlueRibbon = BLUE RIBBON CHALLENGE, NextWaveInfo = PREPARE FOR BATTLE, NextWavePreamble = GET READY TO FIGHT:.
- Trigger: `Sequence_6.XSeqEvent_RemoteEvent_1` `GiveChallenge`, which also opens `Gate_1` / `Gate_12` and `Toggle_1`.
- Only `'OK/Confirm'` is linked: → `Sequence_6.XSeqAct_AwardLoot_0` (Challenge_Loot) → `_21` `ChallengeAwarded` → `Sequence_6.SeqAct_Switch_1` (CurrentWave) → `SpawnBRCGear01..15`.
- **For wave 1 the wave is already running when this modal shows.** That matches run time: active with 0 left. For waves 2+ the static chain opens it on arrival in the armory (`IR._112` `Interstitial_Reward_NEXT_BR` after `Teleport_27`), i.e. before the door is used (not checked at run time).
- Waves 2+: `Interstitial_Reward_NEXT_BR` → `XSeqEvent_RemoteEvent_18` → `SeqAct_Switch_0` (CurrentWave) → Gate → SetObject `Challenge_Loot` (`DLCA_Arc_GenQuests.Loot_Quest_DLCA_ZEP_RibbonNN`) → SetObject `Challenge_Quest` (`DLCA_Arc_GenQuests.Quest_DLCA_ZEP_RibbonNN`) → SetBool `ChallengeIsPositive` → `GiveChallenge`.
- The modal can be closed for a remote player without a click (inferred) by calling `ModalDialogCallback(ModalID, 1 /*EMDCR_ConfirmPressed*/, 0)` on that op, or `ActivateNamedOutputLink('OK/Confirm')`.

**Wave over → armory (IR 'WaveOver' input).**
1. `InterstitialRoom` → `DLCA_ZEP_Armory_Game` `Prefabs.XSeqEvent_RemoteEvent_3` → `Prefabs.SeqAct_Switch_0` (CurrentWave) → SetObject `current_wave_teleport_marker` → IR input 'WaveOver'.
2. In IR: `SeqEvent_SequenceActivated_0` → `SetBool_17` (Armory_Ready) → `CompareBool_0`.
3. FALSE → `XSeqAct_DLCA_UIShowText_0` 'Wave Complete' + `XSeqAct_UpdateChallengeUI_WaveDisplay_0`:2 (WaveFinished, Max 15).
4. → `Delay_2` (3 s) → `WaveDisplay_4` → `XSeqAct_UpdateChallengeUI_CountdownTimer_0` (10 s) → 'Countdown Reached Zero' → `UpdateEnemiesLeft_2`:2 (Hide) → `CompareBool_2` (Player_IN_Res_Station): FALSE → `CameraFade_50` (+ `MemoryGate_0`:4); TRUE → `IR.XSeqAct_MemoryGate_0`:0, released by remote event `Death_To_Armory_Activate` (`IR.XSeqEvent_RemoteEvent_7` → `MemoryGate_0`:1) → `CameraFade_50`.
5. → `CameraFade_50` → `TogglePreventDeath_1` → `LevelVisibility_3` → `MLS_1` (load DLCA_Armory_Weapons) → `SetPhysics_1` → `PlayerAbilityFilter_0` → `Delay_3` → `ForceCorpsePurge_0` → **`SeqAct_Teleport_27`** (to `XMarker_0`).
6. → `TeleportElizabethToPlayer` → `Toggle_4` → `SetPhysics_2` → `PlayerAbilityFilter_2` → `CameraFade_51` → `_112` `Interstitial_Reward_NEXT_BR`.
7. `_112` also → `SetAIHealthPercentage_0` 1 → PlaySound → `AdjustCurrency` CT_VigorEnergy +999 → `GiveAmmo` 20 → `UD_Spawn_Item_Reward`; and `Entrance:'EnableTear'`.

Prefab outputs:
- 'In Room' → `Prefabs` `_64` `ZEP_SetModifiers` → `_37` `UpdateSkylinesEnabled`.
- 'Done_Fade' → `Prefabs.SeqCond_CompareInt_0` (CurrentWave == 2) → `_69` `ModalStartTheFight` (adaptive training `DLCA_StartFight`, HUD message 4 s).

**Wave start markers.** `Prefabs.SeqAct_Switch_0`, Link N is the new wave N. All markers are in `DLCA_ZEP_Armory_Game.TheWorld.PersistentLevel`.

| Wave | Marker | Wave | Marker | Wave | Marker |
|---|---|---|---|---|---|
| 1 | XMarker_StartPos1 | 6 | XMarker_StartPos1 | 11 | XMarker_StartPos1 |
| 2 | XMarker_StartPos2 | 7 | XMarker_StartPos2 | 12 | XMarker_StartPos2 |
| 3 | XMarker_4 | 8 | XMarker_1 | 13 | XMarker_4 |
| 4 | XMarker_StartPos4 | 9 | XMarker_StartPos4 | 14 | XMarker_StartPos4 |
| 5 | XMarker_StartPos5 | 10 | XMarker_2 | 15 | XMarker_2 |

Marker positions:

| Marker | Position |
|---|---|
| XMarker_StartPos1 | (-480.0, -3392.0, 10339.0) yaw 33664 |
| XMarker_StartPos2 | (-2290.9, 1875.7, 12631.3) |
| XMarker_StartPos3 | (-5952.0, -3294.0, 12453.0) (unused by the switch) |
| XMarker_StartPos4 | (-6266.8, -9102.1, 10734.9) yaw 16320 |
| XMarker_StartPos5 | (-11944.4, -2408.3, 11220.6) |
| XMarker_1 | (-11936.4, -3295.3, 11291.6) |
| XMarker_2 | (-10339.4, -3295.3, 12243.6) |
| XMarker_4 | (-9975.0, 1305.0, 13451.0) |
| XMarker_0 (armory arrival) | (-37236.3, -2629.5, -14987.9) |

`Prefabs.SeqEvent_LevelLoaded_16` sets StartPos1 at load.

**Armory door → next wave.**
- Door: `DLCA_ZEP_Armory_Game.TheWorld.PersistentLevel.XReactiveInterpActor_0`, archetype `DLCA_Prefabs.DLCA_InterstitialRoom_PFB.DLCA_InterstitialRoom_PFB_Arc0`, at (-34778.8, -2026.9, -14818.0).
- `Trigger_0` (-34801.0, -2028.0, -14814.0) touch → `IR.Entrance.XSeqAct_ToggleReactiveActorUse_0` (enables Use).

The chain:
1. **`IR.Entrance.XSeqEvent_Used_2`** 'Use Completed' → `Entrance.XSeqAct_ActivateRemoteEvent_14` `LutLab_Museum_DisableFrob` → `Entrance.SeqAct_Interp_0` (tear open; Emitter_3 / Emitter_4).
2. Completed → `Entrance.Gate_0` → `Toggle_3` → `Toggle_6` → FinishSequence → Entrance output 'TearCompleted' → **`IR.XSeqAct_ToggleReactiveActorUse_3`:1**.
3. Its Out → `PlaySound_7` → `PlaySound_6` → `CameraFade_52` → `PlayerAbilityFilter_1` → **`IR.XSeqAct_ActivateRemoteEvent_51` `StartNextWave`** → `Delay_62` (2 s) → `SetPlayerLizNavDestination_0`:1 → **`IR.SeqAct_Teleport_25`** (to WaveStartLocation = `current_wave_teleport_marker`).
4. → `SetBool_16` → `TogglePreventDeath_0`:1 → `_7` `TeleportElizabethToPlayer` → `PlayerAbilityFilter_3` → `LevelVisibility_4`:1 → `MLS_0`:1 (unload DLCA_Armory_Weapons).
5. → **`IR.XSeqAct_UpdateChallengeUI_WaveDisplay_1`:1** (WaveStarted; CurrentWave, Max 15) → 'Wave Started Complete' → `UpdateEnemiesLeft_0`:1 (Show) → `CameraFade_53`.

Who receives `StartNextWave`:
- `IR.XSeqEvent_RemoteEvent_10` → `IR.SeqAct_Switch_7` (CurrentWave) → Gates → `StartWave02..15` senders (`IR.XSeqAct_ActivateRemoteEvent_66..77, 64, 65`). These reach `DLCA_ZEP_Game` `StartWaveNN`, and the wave spawns.
- `DCLA_ZEP_Tear_Ship` `XSeqEvent_RemoteEvent_1` (tears reset).
- `DLCA_ZEP_Tear_Ext` `Prefabs.DLCA_PurchaseRes_Seq.XSeqEvent_RemoteEvent_10` → `SetBool_11`.

Debug shortcuts:
- Console event `skip_room` (`IR.SeqEvent_Console_0`) → `IR.SeqAct_SetBool_0` (sets `IR.SeqVar_Bool_0` True; the op has no output link). At the next 'WaveOver', `CompareBool_0` reads that bool: TRUE → `ToggleReactiveActorUse_3`:1 (skips the countdown and the armory).
- Prefab input `Debug_Skip_Wait` (`SequenceActivated_1`) → `ToggleReactiveActorUse_3`:1.

**Leave button.**
- `DLCA_ZEP_Armory_Game.TheWorld.PersistentLevel.XReactiveStaticMeshActor_0` at (-36177.8, -3963.0, -14635.0), UseDisplayString 'RETURN TO THE COLUMBIAN ARCHEOLOGICAL SOCIETY'.
- → `IR.XSeqEvent_Used_0` → `IR.XSeqAct_DisplayModalDialog_0` (`DLCA_Arc_GFxMovies.DLCA_LeaveRoomConfirmation`; 'Are you sure you want to leave? You will restart at wave 1 when you return.') → 'OK/Confirm' → `IR` `_1` `'Player Left Room'`.

**Death.**
- `PlayerDied` (sent by `DLCA_ZEP_Tear_Ext...Prefabs.DLCA_PurchaseRes_Seq.XSeqEvent_PlayerTeleportedToResurrectionStation_3` (`XResurrectionStation_5`) → `...DLCA_PurchaseRes_Seq.XSeqAct_ActivateRemoteEvent_17`; the `DLCA_Armory_Res` `XSeqAct_ActivateRemoteEvent_5` `PlayerDied` op has no incoming link) → `DLCA_ZEP_Tear_Ext...Prefabs.DLCA_PurchaseRes_Seq.XSeqEvent_RemoteEvent_20` → `CameraFade_3` → `ShowHideChallengeUI_2` → `XSeqAct_PlayScriptedSequence_4` 'Sequence Ready'.
- → `XSeqAct_DisplayModalDialog_3` (`DLCA_Arc_GFxMovies.DLCA_WaveSummaryModal`) → OK / closed → `XSeqAct_DisplayModalDialog_0` (`DLCA_Arc_GFxMovies.DLCA_SelectionModal`). Its outputs:

  | Output | Leads to |
  |---|---|
  | `Closed-No Button Pressed` and `ReturnToOffice` | `SeqAct_Gate_0` → `SetBool_7` → `CompareBool_0` → TRUE `Transition_hub` / FALSE `Challenge_UI_Unhide` |
  | `ClearScoreAndContinue` | `SetBool_6` → `ScoreDisplay_2` (clear score) → `SetAIHealthPercentage_0` 1 → `SeqAct_Teleport_25` → `Audio_Restart_Music` → `SeqCond_CompareBool_3` TRUE → `XSeqAct_ActivateRemoteEvent_113` `ChallengeFailed` |
  | `RestartRoom` | `XSeqAct_PlayerAbilityFilter_3` → `CameraFade_1` → `SetPhysics_3` → `ScoreDisplay_0` / `ScoreDisplay_1` (clear) → `SeqAct_Switch_9` → `XSeqAct_ShowLoadingScreen_0..3` → `XSeqAct_ActivateRemoteEvent_14` `'load DLCA_Reset_Level_P'` (full map change); + `ChallengeFailed` |

**Ops that set the wave counters.**
- Game state: CurrentWave (named Kismet int `CurrentWave`) is set by `DLCA_ZEP_Game` `SeqAct_SetInt_0` (=1, on `LaunchFirstTimeWave`) and `SeqAct_AddInt_0` (+1, on `SetWave`). Enemies left: `XSeqAct_CountObjects_1` → `iAliveScenarioGoons`.
- HUD and controller ops:

  | Op class | Ops (path) | Inputs used |
  |---|---|---|
  | XSeqAct_UpdateChallengeUI_WaveDisplay | `IR.XSeqAct_UpdateChallengeUI_WaveDisplay_0`:2 (WaveFinished), `_1`:1 (WaveStarted), `_4`, `_8` | enum DLCA_UpdateChallengeUI_WaveDisplay_Inputs: 0 SetWave, 1 WaveStarted, 2 WaveFinished, 3 WaveFailed. Outputs: Out, SetWaveComplete, WaveStartedComplete, WaveFinishedComplete, WaveFailedComplete. Vars CurrentWaveNumber (+0xA8), MaxWaveNumber (+0xAC). |
  | XSeqAct_DLCA_UpdateEnemiesLeft | `DLCA_ZEP_Game` `XSeqAct_DLCA_UpdateEnemiesLeft_0`:0 (SetEnemiesLeft), `_1`:1 (Show); `IR` `_0`:1, `_2`:2, `_5`:1 | 0 SetEnemiesLeft, 1 ShowEnemiesLeftWidget, 2 HideEnemiesLeftWidget. NumEnemies at +0xA8. |
  | XSeqAct_ShowHideChallengeUI | `IR.XSeqAct_ShowHideChallengeUI_11`, Tear_Ext `_2` | 0 Show, 1 Hide |
  | XSeqAct_UpdateChallengeUI_CountdownTimer | `IR.XSeqAct_UpdateChallengeUI_CountdownTimer_0` (Time at +0xA8) | 0 SetCountdownDuration, 1 StartWaveCountdown, 2 StartChallengeCountdown, 3 AbortCountdown |

- These four classes extend `XSeqAct_ChallengeUI_Base`, which has transient `ActivatedInputLinks` / `PendingOutputLinks` arrays.
- `XPlayerControllerSPChallenge` (ClassDump, hub run) holds CurrentScore +0x1C04, CurrentBlueRibbonCount +0x1C08, NumberOfEnemiesLeft +0x1C0C, CurrentWaveNumber +0x1C10, MaxWaveNumber +0x1C14, bWaveIsActive in the dword at +0x1C54 (bit by reflection). These ops presumably write those fields natively (inferred). The class's leaderboard/login members are online: skipped.

**Functions a ProcessEvent watcher can see or call** (script DB):
- Script, visible to a ProcessEvent hook: `SequenceOp.Reset()`, `SequenceEvent.Toggled()`, `SequenceEvent.RegisterEvent()`, `SeqAct_Latent.Update`.
- No `Activated` event exists on SequenceOp in this build.
- `XSeqAct_ActivateRemoteEvent`, `XSeqEvent_RemoteEvent`, `XSeqEvent_Used`, `XSeqAct_ToggleReactiveActorUse`, `XSeqAct_ActivateScenario`, `XSeqAct_JumpScenarioToEntry`, the WaveDisplay/UpdateEnemiesLeft ops and `XSeqAct_CountObjects` declare **no** functions. Firing them is native (inferred), so a watcher will not see them through ProcessEvent.
- Unnumbered natives (iNative=0) that can be called through ProcessEvent:
  - `SequenceOp.ForceActivateInput(Int InputIdx)`
  - `SequenceOp.ActivateOutputLink(Int OutputIdx)`
  - `SequenceOp.ActivateNamedOutputLink(Name XLinkName)`
  - `SequenceEvent.CheckActivate(Actor InOriginator, Actor InInstigator, optional bool bTest, ...)`
  - `XSeqAct_DisplayModalDialog.ModalDialogCallback(Int ModalID, Byte EModalDialogCallbackResult, Int SelectionIndex)`; EMDCR 0 Closed_NoButtonPressed, 1 ConfirmPressed, 2 CancelPressed.
  - `XSeqAct_SpawnAI.OnAISpawned(XPawn)` (Native|Public) and `OnSpawnedAIStatusChanged` (Private)
  - `XSeqAct_AITacticPattern.OnTacticPatternMatched(...)`
- `XPlayerControllerSPChallenge.EndChallengeRoom()` is an unnumbered native.
- `XAISpawner.OnAISpawned(XPawn SpawnedPawn)` is a script **delegate** (flags Public|Delegate, script 3 bytes); `XAIRandomAppearanceGroupSpawner` (via `XAIGroupSpawner`), `XAIScriptedSpawner` and `XAIDeadSpawner` derive from `XAISpawner`. If the spawner fires it through ProcessDelegate, a ProcessEvent hook would see each spawn (bound to `XSeqAct_SpawnAI.OnAISpawned`) (inferred, untested).

**Answer to open question 10, for ZEP** (inferred, untested). To start the next wave on both PCs, fire the same op the door fires, on each game thread, once the armory phase is reached:
- `ForceActivateInput(1)` on `IR.XSeqAct_ToggleReactiveActorUse_3` (the path `Debug_Skip_Wait` and a set `skip_room` bool end in: sounds, fade, `StartNextWave`, teleport, WaveStarted HUD).
- Or `ForceActivateInput(0)` on `IR.XSeqAct_ActivateRemoteEvent_51` (`StartNextWave` only; no teleport or HUD).
- For wave 1, the start comes from the intro (`DLCA_ZEP_IntroCam_Nar` `StartWave01` / `StartWave1`), or `DLCA_ZEP_Game` `XSeqAct_ActivateRemoteEvent_5` `LaunchFirstTimeWave` (after `StartWave1`, which `ZEP_Loading_Screen_Closed` sends on both the first-time and the `bPlayedFirst` path).
- To mirror the host's wave start, the client can watch for `StartWaveNN` / `StartNextWave` by observing `Sequence.ActiveSequenceOps` (a script-DB property of Engine.Sequence) or the `CurrentWave` named variable. `Sequence.FindSeqObjectsByName` and `FindSeqObjectsByClass` are unnumbered natives that can find the ops by name. ProcessEvent will not see them (inferred).

How found:
- `pkg.py kismet` on `DLCA_ZEP_Armory_Game` (`ag_compact.txt`), `DLCA_ZEP_Game`, `DLCA_ZEP_IntroCam_Nar` and `DLCA_ZEP_Tear_Ext`
- scratch `kgraph.py` (forward/backward graph walk)
- `pkg.py class` on `SequenceOp`, `SequenceEvent`, `XSeqAct_DisplayModalDialog`, `XSeqAct_SpawnAI`, `XSeqAct_AITacticPattern` and `XPlayerControllerSPChallenge`
- `pkg.py enum`
- ClassDump.txt
- `UserInterface.INT`

### BW wave start (2e)

Prefix used below: `IAP` = `DLCA_BW_Armory_Game.TheWorld.PersistentLevel.Main_Sequence.Prefabs.DLCA_InterstitialRoom_PFB_Seq`.

**Wave 1** (from `DLCA_BW_IntroCam_Nar.TheWorld.PersistentLevel.Main_Sequence`):
1. 'BW_Loading_Screen_Closed' → `SeqAct_Gate_0` → `SeqAct_Interp_0` (intro camera, PlayRate 1.25) → Completed → `SeqAct_Delay_1` → `SeqAct_Gate_32`.
2. → `XSeqAct_ActivateRemoteEvent_8` 'UnloadIntroCamGeo' → `_1` **'Start Waves'** → `_5` **'StartWave01'** → `_2` 'TeleportElizabethToPlayer'.
3. 'StartWave01' goes to DLCA_BW_Game: SpawnAI_0, SetInt iNumOfWaveGoons=7, gates; and to Game2 / SL / Game3 receivers.
4. 'Start Waves' → `IAP.XSeqEvent_RemoteEvent_91` → `IAP.SeqAct_Gate_14` → `IAP.XSeqAct_ShowHideChallengeUI_11` (input 0 ShowChallengeUI).
5. 'Show Complete' → `IAP.XSeqAct_UpdateChallengeUI_WaveDisplay_8` input 0 SetWave (CurrentWave = named var CurrentWave, Max 15).
6. 'Set Values Complete' → WaveDisplay_8 input 1 **WaveStarted**.
7. 'Wave Started Complete' → `IAP.XSeqAct_DLCA_UpdateEnemiesLeft_5` input 1 ShowEnemiesLeftWidget → `IAP.XSeqAct_ActivateRemoteEvent_21` 'Interstitial_Reward_NEXT_BR'.
8. In DLCA_BW_Game2: `XSeqEvent_RemoteEvent_18` → `SeqAct_Switch_3` (Index CurrentWave) → `SeqAct_Gate_34..49` → SetObject Challenge_Loot = DLCA_Arc_GenQuests.Loot_Quest_DLCA_BW_RibbonNN → `SeqAct_SetBool_23` → `SeqAct_Gate_36` → `XSeqAct_ActivateRemoteEvent_24` 'GiveChallenge'.
9. → `Sequence_0.XSeqEvent_RemoteEvent_1` → `DLCA_BW_Game2.TheWorld.PersistentLevel.Main_Sequence.Sequence_0.XSeqAct_DisplayModalDialog_1`.
   - ModalDialogArchetypeToDisplay = DLCA_Arc_GFxMovies.DLCA_BlueRibbonModal.
   - Outputs: Out, 'Closed-No Button Pressed', 'OK/Confirm'.
   - 'OK/Confirm' → `Sequence_0.XSeqAct_AwardLoot_0` → ARE_21 'ChallengeAwarded' → `Sequence_0.SeqAct_Switch_1`.
   - This is the **"PREPARE FOR BATTLE / GET READY TO FIGHT:"** box (strings NextWaveInfo / NextWavePreamble of [XDLCA_SPChallengeModalScreen]; inferred match). The wave is already running when it shows, which matches PLAN.md ("wave already active, 0 left").

**Wave end → armory**:
1. 'WaveComplete' → DLCA_BW_Armory_Item `XSeqEvent_RemoteEvent_4` → `SeqAct_Switch_1` (Index $CurrentWave, links 1-14) → ARE 'Send_To_Room' (+ 'Deposit Reward').
2. → `DLCA_BW_Armory_Game...Prefabs.XSeqEvent_RemoteEvent_0` → `SeqAct_AccessObjectList_0` (14 markers, index $bw_teleport_index).
3. → **`...Prefabs.SeqAct_AddInt_1` (CurrentWave += 1)** → `SeqCond_CompareBool_2`. FALSE → interstitial input 'WaveOver'; TRUE → 'Debug_Skip_Wait'.
4. WaveOver chain:
   1. SetBool Armory_Ready.
   2. `IAP.XSeqAct_DLCA_UIShowText_0` 'Wave Complete' + `IAP.XSeqAct_UpdateChallengeUI_WaveDisplay_0` WaveFinished.
   3. Delay 3 s → `WaveDisplay_4` SetWave → `IAP.XSeqAct_UpdateChallengeUI_CountdownTimer_0` StartWaveCountdown (10 s) → 'Countdown Reached Zero' → UpdateEnemiesLeft_2 Hide.
   4. CameraFade_50 → TogglePreventDeath_1 → LevelVisibility_3 (DLCA_Armory_Geo) → MLS_1 (DLCA_Armory_Weapons) → `XSeqAct_ForceCorpsePurge_0`.
   5. `SeqAct_Teleport_27` (to DLCA_BW_Armory_Game XMarker_18 at (-37224.4, -2629.6, -14979.9), the armory) → ARE_78 TeleportElizabethToPlayer → Toggle_4 → SetPhysics_2 → AbilityFilter_2 → CameraFade_51. Between steps 4 and 5: SetPhysics_1 → AbilityFilter_0 → Delay_3 (0.2 s) → ForceCorpsePurge_0.
   6. → ARE_112 'Interstitial_Reward_NEXT_BR' (Blue Ribbon modal for the next wave, inferred) → 'EnableTear' (Entrance).
5. Interstitial outputs:
   - 'In Room' → ARE_18 'Wave Loading Event' (streams the next barges) → ARE_62 'BW_SetModifiers'.
   - 'Done_Fade' → ARE_3 'Wave_Start_Fade_Done'.
   - 'Done_Teleport' → AddInt_0 (bw_teleport_index += 1) → ARE_1 'Wave_Start_Teleport_Done'.
   - Variable link WaveStartLocation = $current_wave_teleport_marker.

**Wave-start teleport markers** (verifier, gap filled).
- Source: `DLCA_BW_Armory_Game...Prefabs.SeqVar_ObjectList_0`, read by `Prefabs.SeqAct_AccessObjectList_0` input 3 (stock 'At Index') with Index $bw_teleport_index. `bw_teleport_index` is declared as `DLCA_BW_P...SeqVar_Int_4` with no IntValue, so it starts at 0 (inferred).
- `IAP.SeqAct_Teleport_25` moves the player to the selected marker after the door. All markers are `DLCA_BW_Armory_Game.TheWorld.PersistentLevel.XMarker_N`, in world coordinates (inferred).
- List order (index 0..13): XMarker_9, 2, 5, 6, 12, 4, 17, 3, 8, 16, 19, 14, 7, 0. Index i is used for wave i+2 (inferred from stock AccessObjectList and AddInt_0 after each teleport).

  | idx | Marker | Location |
  |---|---|---|
  | 0 | XMarker_9 | (12618.5, 6219.4, 455.0) |
  | 1 | XMarker_2 | (10181.5, 7337.2, 3269.0) |
  | 2 | XMarker_5 | (12959.0, 4557.0, 506.0) |
  | 3 | XMarker_6 | (17802.7, 2913.3, 1950.0) |
  | 4 | XMarker_12 | (9212.6, 830.8, 3355.0) |
  | 5 | XMarker_4 | (15415.2, 6192.9, 4597.0) |
  | 6 | XMarker_17 | (17684.7, 4215.6, 2028.0) |
  | 7 | XMarker_3 | (12645.6, 3312.1, 1965.7) |
  | 8 | XMarker_8 | (13147.8, 10421.3, 3258.0) |
  | 9 | XMarker_16 | (13499.0, 5707.0, 4859.0) |
  | 10 | XMarker_19 | (20432.0, 6656.0, 6273.0) |
  | 11 | XMarker_14 | (14929.2, 9483.1, 479.4) |
  | 12 | XMarker_7 | (18728.1, 4861.4, 1955.6) |
  | 13 | XMarker_0 | (13526.0, 5636.0, 4817.0) |

**Armory door, waves 2-15.** Door actor: `DLCA_BW_Armory_Game.TheWorld.PersistentLevel.XReactiveInterpActor_8`.
1. `IAP.Entrance.XSeqEvent_Used_2` 'Use Completed' → `IAP.Entrance.XSeqAct_ActivateRemoteEvent_14` 'LutLab_Museum_DisableFrob' → `IAP.Entrance.SeqAct_Interp_0` (tear opening, len 0.77 s) → Completed → Entrance Gate_0 → Toggle_3 → Toggle_6 → FinishSequence_0.
2. Entrance output 'TearCompleted' → `IAP.XSeqAct_ToggleReactiveActorUse_3` (input 1, door) → PlaySound_7/6 → `SeqAct_CameraFade_52` → `XSeqAct_PlayerAbilityFilter_1` → **`IAP.XSeqAct_ActivateRemoteEvent_51` 'StartNextWave'**.
3. `IAP.XSeqEvent_RemoteEvent_10` 'StartNextWave' → **`IAP.SeqAct_Switch_7`** (Index $CurrentWave). Links 2..15 → `SeqAct_Gate_0..13` → ARE:

   | Wave | ARE |
   |---|---|
   | 2 | ARE_66 StartWave02 |
   | 3 | ARE_67 StartWave03 |
   | 4 | ARE_68 StartWave04 |
   | 5 | ARE_69 StartWave05 |
   | 6 | ARE_70 StartWave06 |
   | 7 | ARE_71 StartWave07 |
   | 8 | ARE_72 StartWave08 |
   | 9 | ARE_73 StartWave09 |
   | 10 | ARE_64 StartWave10 |
   | 11 | ARE_65 StartWave11 |
   | 12 | ARE_74 StartWave12 |
   | 13 | ARE_75 StartWave13 |
   | 14 | ARE_76 StartWave14 |
   | 15 | ARE_77 StartWave15 |

4. In parallel, ARE_51 → `SeqAct_Delay_62` 2 s → `XSeqAct_SetPlayerLizNavDestination_0` → **`SeqAct_Teleport_25`** (to WaveStartLocation) → SetBool_16 Armory_Ready → TogglePreventDeath_0 → ARE_7 TeleportElizabethToPlayer → AbilityFilter_3 → LevelVisibility_4 → MLS_0 (DLCA_Armory_Weapons) Finished → `IAP.XSeqAct_UpdateChallengeUI_WaveDisplay_1` input 1 WaveStarted → 'Wave Started Complete' → `XSeqAct_DLCA_UpdateEnemiesLeft_0` Show → CameraFade_53.
5. So StartWaveNN fires right when the door's Use completes, before the 2 s delay and the teleport. Enemies appear when SpawnAI or the barge matinee runs. That fits PLAN.md's "about 4 s after F" (inferred).
6. Also: `IAP.Entrance.SeqEvent_Touch_10` (Trigger_0) toggles door use.
7. Leave-room confirm: `XSeqEvent_Used_0` on `XReactiveStaticMeshActor_0` → `XSeqAct_DisplayModalDialog_0` (DLCA_Arc_GFxMovies.DLCA_LeaveRoomConfirmation; 'OK/Confirm' → ARE_1 'Player Left Room').

**Death dialog**: `DLCA_BW_Armory_Game.TheWorld.PersistentLevel.Main_Sequence.Prefabs.DLCA_PurchaseRes_Seq.XSeqAct_DisplayModalDialog_0`.
- Archetype DLCA_Arc_GFxMovies.DLCA_SelectionModal.
- Outputs:

  | Output | Goes to |
  |---|---|
  | Out | — |
  | 'Closed-No Button Pressed' | Gate_0 |
  | ClearScoreAndContinue | SetBool_6 |
  | RestartRoom | XSeqAct_PlayerAbilityFilter_3 |
  | ReturnToOffice | Gate_0 |

- `XSeqAct_DisplayModalDialog_1/2/3` in the same prefab use DLCA_WaveSummaryModal.
- The prefab receives 'StartNextWave' (RE_10) and 'Death_To_Armory_Activate', and sends 'Challenge_UI_Unhide'.

**Who sets the counters**:
- Named Kismet var `CurrentWave`: `DLCA_BW_P...SeqVar_Int_21`, IntValue 1. It is incremented only by `DLCA_BW_Armory_Game...Prefabs.SeqAct_AddInt_1`.
- Wave number on the HUD: `XSeqAct_UpdateChallengeUI_WaveDisplay` input 0 SetWave (vars Current/Max). Max is 15.
- Enemies left: `XSeqAct_DLCA_UpdateEnemiesLeft` input 0 SetEnemiesLeft.
- These presumably also write the controller's XPlayerControllerSPChallenge.CurrentWaveNumber / MaxWaveNumber / NumberOfEnemiesLeft / bWaveIsActive natively (inferred; not readable statically).

**Input and output names**, from script-DB enums (stored on the ops' KismetLinkHelperArray):

| Class | Inputs | Outputs |
|---|---|---|
| XSeqAct_UpdateChallengeUI_WaveDisplay | 0 SetWave, 1 WaveStarted, 2 WaveFinished, 3 WaveFailed | Out, SetWaveComplete, WaveStartedComplete, WaveFinishedComplete, WaveFailedComplete |
| XSeqAct_DLCA_UpdateEnemiesLeft | 0 SetEnemiesLeft, 1 ShowEnemiesLeftWidget, 2 HideEnemiesLeftWidget | Out, SetEnemiesLeftComplete, ShowEnemiesLeftComplete, HideEnemiesLeftComplete |
| XSeqAct_ShowHideChallengeUI | 0 ShowChallengeUI, 1 HideChallengeUI | Out, ShowChallengeUIComplete, HideChallengeUIComplete |
| XSeqAct_UpdateChallengeUI_CountdownTimer | 0 SetCountdownDuration, 1 StartWaveCountdown, 2 StartChallengeCountdown, 3 AbortCountdown | Out, SetCountdownDurationComplete, StartWaveCountdownComplete, StartChallengeCountdownComplete, AbortCountdownComplete, AnyCountdownReachedZero, WaveCountdownReachedZero, ChallengeCountdownReachedZero |

- All four derive from XSeqAct_ChallengeUI_Base.
- The cooked XLinkNames on the ops are display strings, not the enum names: 'Show Complete', 'Set Values Complete', 'Wave Started Complete' and 'Countdown Reached Zero'. For example, `IAP.XSeqAct_UpdateChallengeUI_CountdownTimer_0` (Time 10) has 'Countdown Reached Zero' wired to `UpdateEnemiesLeft_2` input 2. [verifier: output enums added from `pkg.py enum`]

**Functions a ProcessEvent watcher could see** (script DB). "u-native" = unnumbered native (iNative=0 + Native), callable through ProcessEvent.

| Function | Kind | Notes |
|---|---|---|
| `XSeqAct_DisplayModalDialog.ModalDialogCallback` | u-native | the modal's only function |
| `XSeqAct_SpawnAI.OnAISpawned(XPawn)` | u-native | |
| `XSeqAct_SpawnAI.OnSpawnedAIStatusChanged(XPawn, EPawnStatusChange)` | u-native, Private | |
| `XSeqAct_AITacticPattern.OnTacticPatternMatched(Name, Name, out Params)` | u-native, Final | |
| `XSeqAct_AITacticPattern.GetFilterObjects` | u-native | |
| `SequenceOp.ForceActivateInput(Int)` | u-native, Final | |
| `SequenceOp.ActivateOutputLink(Int)` | u-native | |
| `SequenceOp.ActivateNamedOutputLink(Name)` | u-native | |
| `SequenceEvent.CheckActivate(...)` | u-native | |
| `SequenceEvent.RegisterEvent` / `Toggled` | script events | |
| `XReactiveActor.OnUseDurationCompleted(Array<XPawn>)` | u-native, Protected | the door's Use completing |
| `XReactiveActor.OnToggleReactiveActorUse` | u-native | |
| `XReactiveActor.OnTriggerReactiveActor` | script, 36 bytes | |
| `Actor/Pawn/Controller.OnTeleport(SeqAct_Teleport)` (also XPawn.OnTeleport, script 14 bytes) | script | fires for `SeqAct_Teleport_25/27` (inferred: stock Kismet teleport calls the target's OnTeleport) |
| `XTBarSplineActor.OnToggle` | script | |
| `XPlayerControllerSPChallenge.EndChallengeRoom` | u-native | the class's leaderboard functions are online, skipped |

- XSeqAct_ActivateRemoteEvent, XSeqEvent_RemoteEvent, XSeqEvent_Used, SeqAct_Switch, XSeqAct_JumpScenarioToEntry and XSeqAct_CountObjects declare **no functions of their own**. Their activation is native Kismet ticking, not visible to ProcessEvent.
- Candidate co-op wave starters, all with exact paths above (inferred):
  - on the game thread, `SequenceOp.ForceActivateInput(0)` on `IAP.XSeqAct_ActivateRemoteEvent_51` ('StartNextWave');
  - or on the per-wave `IAP.XSeqAct_ActivateRemoteEvent_64..77`;
  - or on `DLCA_BW_IntroCam_Nar...XSeqAct_ActivateRemoteEvent_1` / `_5` for wave 1.

How found:
- `pkg.py kismet` on DLCA_BW_IntroCam_Nar, DLCA_BW_Armory_Game, DLCA_BW_Armory_Item and DLCA_BW_Game2, plus the helpers dumpseq.py, ct.py and back.py (scratch: inter_seq.txt, wsum_all.txt, kis_DLCA_BW_Game2.txt).
- `pkg.py props ... "UpdateChallengeUI_WaveDisplay_8$"` and `"DisplayModalDialog_1$"`.
- `pkg.py enum "DLCA_UpdateChallengeUI_WaveDisplay|DLCA_UpdateEnemiesLeft|..."` and `pkg.py class <Class>`.
- `grep -a "prepare for battle"` in DLC\DLCA\Localization\INT\UserInterface.INT.

### EMP wave start (2e)

The armory is `DLCA_EMP_Armory_Game`, prefab `DLCA_Prefabs.DLCA_InterstitialRoom_PFB`. Below, `PFB.` = `DLCA_EMP_Armory_Game.TheWorld.PersistentLevel.Main_Sequence.Prefabs.DLCA_InterstitialRoom_PFB_Seq.`

- The door actor is `DLCA_EMP_Armory_Game.TheWorld.PersistentLevel.XReactiveInterpActor_0` at (-34761.0, -2032.0, -14823.0), sec 22 (inferred).
- The armory return point is `XMarker_0` at (-37218.4, -2634.6, -14992.9).

**Door → wave start:**
1. `PFB.Entrance.XSeqEvent_Used_2` (Originator XReactiveInterpActor_0) 'Use Completed' fires `PFB.Entrance.XSeqAct_ActivateRemoteEvent_14` 'LutLab_Museum_DisableFrob' and `Entrance.XSeqAct_PlaySound_13`. `PFB.XSeqEvent_Used_2`, a second Used event on the same actor, has no links.
2. Then `Entrance.SeqAct_Interp_0` (tear Emitter_3/_4) 'Completed' → Gate_0 → Toggle_3/_6 → `Entrance.SeqAct_FinishSequence_0`.
3. The Entrance output 'TearCompleted' → `PFB.XSeqAct_ToggleReactiveActorUse_3` in 1 (door unusable) → PlaySound_7/_6 → `SeqAct_CameraFade_52` (0.25 s) → `XSeqAct_PlayerAbilityFilter_1` → **`PFB.XSeqAct_ActivateRemoteEvent_51` 'StartNextWave'**.
4. Then `PFB.XSeqEvent_RemoteEvent_10` → **`PFB.SeqAct_Switch_7`** (Index = named var CurrentWave, 15 links). Link N → SeqAct_Gate_(N-2) → `XSeqAct_ActivateRemoteEvent_` …
   - Link 2: _66 'StartWave02'
   - _67 … _73 (W3-W9)
   - Link 10: _64 'StartWave10'
   - _65 (W11), _74 (W12), _75 (W13), _76 (W14)
   - Link 15: _77 'StartWave15'
5. In parallel, StartNextWave runs:
   1. Delay_62 (2 s), then SetPlayerLizNavDestination_0, then `PFB.SeqAct_Teleport_25` (player to the External 'WaveStartLocation', which is named var `current_wave_teleport_marker`).
   2. SetBool_16 Armory_Ready, TogglePreventDeath_0, 'TeleportElizabethToPlayer'.
   3. PlayerAbilityFilter_3, then SeqAct_LevelVisibility_4 (hide DLCA_Armory_Geo), then MLS_0 in 1 (unload DLCA_Armory_Weapons).
   4. **`PFB.XSeqAct_UpdateChallengeUI_WaveDisplay_1` in 1 = WaveStarted** (CurrentWave, Max 15), then **`PFB.XSeqAct_DLCA_UpdateEnemiesLeft_0` Show**, then CameraFade_53, then FinishSequence, then 'Done_Fade', then 'EMP_Wave_Fadeout_Complete'.

**After a wave:**
1. 'TeleportAfterWaveN' (Instigator = XMarker) is received in the armory level, outside the prefab, by `DLCA_EMP_Armory_Game.TheWorld.PersistentLevel.Main_Sequence.Prefabs.XSeqEvent_RemoteEvent_N` (W1 _77, W2 _108, W3 _109, W4 _125, W5 _126, W6 _127, W7 _139, W8 _140, W9 _141, W10 _142, W11 _157, W12 _158, W13 _159, W14 _99) → `Prefabs.SeqAct_SetObject_N` (current_wave_teleport_marker) → prefab input **'WaveOver'** (name printed by pkg.py kismet) → SetBool_17 Armory_Ready = True → CompareBool_0. There is no TeleportAfterWave15.
2. FALSE branch: `XSeqAct_DLCA_UIShowText_0` 'Wave Complete' (HMC_DLCA_WaveComplete), then **`PFB.XSeqAct_UpdateChallengeUI_WaveDisplay_0` WaveFinished**, then Delay_2 (3 s), then **WaveDisplay_4 SetWave**, then **`PFB.XSeqAct_UpdateChallengeUI_CountdownTimer_0` StartWaveCountdown (Time 10)**.
3. 'Countdown Reached Zero' → `XSeqAct_DLCA_UpdateEnemiesLeft_2` Hide → CompareBool_2 (Player_IN_Res_Station) → MemoryGate_0 → CameraFade_50 → TogglePreventDeath_1 → LevelVisibility_3 (show DLCA_Armory_Geo) → MLS_1 (load DLCA_Armory_Weapons) → SetPhysics_1 → AbilityFilter_0 → Delay_3 (0.2 s).
4. → `XSeqAct_ForceCorpsePurge_0` → `SeqAct_Teleport_27` (to XMarker_0) → 'TeleportElizabethToPlayer' → Toggle_4 → SetPhysics_2 Walking → AbilityFilter_2 → CameraFade_51 → **`PFB.XSeqAct_ActivateRemoteEvent_112` 'Interstitial_Reward_NEXT_BR'**.
5. That leads to SetAIHealthPercentage 1, AdjustCurrency CT_VigorEnergy +999, and Entrance 'EnableTear' (the door becomes usable).

**Wave 1 ('Start Waves' from IntroCam_Nar):** `PFB.XSeqEvent_RemoteEvent_91` → Gate_14 → `XSeqAct_ShowHideChallengeUI_11` Show → `WaveDisplay_8` SetWave, then WaveStarted (Max 15) → `XSeqAct_DLCA_UpdateEnemiesLeft_5` Show → `PFB.XSeqAct_ActivateRemoteEvent_21` **'Interstitial_Reward_NEXT_BR'**. The Game level has already fired StartWave01 when it became visible.

**Blue Ribbon modal ("Prepare for battle", inferred).**
- Localization `[XDLCA_SPChallengeModalScreen]` (DLC/DLCA/Localization/INT/UserInterface.INT): NextBlueRibbon=BLUE RIBBON CHALLENGE, NextWaveInfo=PREPARE FOR BATTLE, NextWavePreamble=GET READY TO FIGHT:.
- Archetype `DLCA_Arc_GFxMovies.DLCA_BlueRibbonModal`: class XDLCA_SPChallengeModalScreen, type XDLCA_MST_BlueRibbonDisplay, ScreenTitleLocKey NextBlueRibbon. It is cooked in DLCA_EMP_Game (export 37537).
- Chain:
  1. 'Interstitial_Reward_NEXT_BR' → `DLCA_EMP_Game...Main_Sequence.XSeqEvent_RemoteEvent_18` → `Main_Sequence.SeqAct_Switch_0` (CurrentWave) → Gate.
  2. → SetObject Challenge_Loot (`DLCA_Arc_GenQuests.Loot_Quest_DLCA_EMP_RibbonNN`) → SetObject Challenge_Quest (`Quest_DLCA_EMP_RibbonNN`) → SetBool ChallengeIsPositive.
  3. → SeqAct_Gate_2 → `Main_Sequence.XSeqAct_ActivateRemoteEvent_0` 'GiveChallenge' → `Sequence_20.XSeqEvent_RemoteEvent_1`.
  4. → **`DLCA_EMP_Game.TheWorld.PersistentLevel.Main_Sequence.Sequence_20.XSeqAct_DisplayModalDialog_1`** (export 41519). Var links: Player, BlueRibbonQuest.
  5. Outputs: `Out` (no links), `Closed-No Button Pressed` (no links), `OK/Confirm` → `Sequence_20.XSeqAct_AwardLoot_0` → 'ChallengeAwarded' → `Sequence_20.SeqAct_Switch_1` (CurrentWave) → 'SpawnBRCGear01..15'.
- On WaveComplete, Sequence_20 completes the quest → `AwardLoot_1` (`DLCA_PreCoalescedItemAssets.BaseKills.DLCA_Loot_Accomp_CashAward_BRCCompleted`) → 'ChallengeComplete'.

**Other modals:**
- Armory `PFB.XSeqAct_DisplayModalDialog_0`: DLCA_Arc_GFxMovies.DLCA_LeaveRoomConfirmation, on `XReactiveStaticMeshActor_0` 'RETURN TO THE COLUMBIAN ARCHEOLOGICAL SOCIETY' (Used_0). Outputs Out, 'Closed-No Button Pressed', 'OK/Confirm' (→ `PFB.XSeqAct_ActivateRemoteEvent_1` 'Player Left Room'), 'No/Cancel'.
- Death/restart: `DLCA_EMP_GameB.TheWorld.PersistentLevel.Main_Sequence.Prefabs.DLCA_PurchaseRes_Seq.XSeqAct_DisplayModalDialog_0` (export 2132), DLCA_Arc_GFxMovies.DLCA_SelectionModal. Outputs:
  - Out: none
  - 'Closed-No Button Pressed': SeqAct_Gate_0
  - ClearScoreAndContinue: SeqAct_SetBool_6
  - RestartRoom: XSeqAct_PlayerAbilityFilter_3
  - ReturnToOffice: SeqAct_Gate_0
- `..._1`/`_2` (DLCA_WaveSummaryModal) lead to ScoreDisplay_8/_5. `_3` (WaveSummaryModal) leads to DisplayModalDialog_0. GameB events include PlayerDied, Death_To_Armory_Activate, 'load DLCA_Reset_Level_P' and Transition_hub.

**Input enums** (script DB):
- `XSeqAct_UpdateChallengeUI_WaveDisplay` (XCore; chain: XSeqAct_ChallengeUI_Base > SequenceAction). Transient CurrentWaveNumber/MaxWaveNumber. Inputs: 0 SetWave, 1 WaveStarted, 2 WaveFinished, 3 WaveFailed.
- `XSeqAct_DLCA_UpdateEnemiesLeft` inputs: 0 SetEnemiesLeft, 1 Show, 2 Hide.
- `XSeqAct_ShowHideChallengeUI` inputs: 0 Show, 1 Hide.
- `XSeqAct_UpdateChallengeUI_CountdownTimer` inputs: 0 SetCountdownDuration, 1 StartWaveCountdown, 2 StartChallengeCountdown, 3 AbortCountdown.
- `EModalDialogCallbackResult`: 0 Closed_NoButtonPressed, 1 ConfirmPressed, 2 CancelPressed.
- Link labels as the class defaults (CDOs, `Default__<Class>` InputLinks/OutputLinks/VariableLinks) spell them, i.e. the names a by-name lookup would see:
  - WaveDisplay inputs 'Set Values', 'Wave Started', 'Wave Finished', 'Wave Failed'; outputs Out, 'Wave Finished Complete' (the '... Complete' outputs); vars Player, 'Current Wave Number (optional)', 'Max Wave Number (optional)'.
  - DLCA_UpdateEnemiesLeft inputs 'Set Enemies Left', Show, Hide. ShowHideChallengeUI inputs Show, Hide.
  - CountdownTimer inputs 'Set Value', 'Start Wave Countdown', 'Start Challenge Countdown', 'Abort Countdown'; output 'Countdown Reached Zero'.
  - XSeqAct_DisplayModalDialog input Display. SeqAct_LevelStreamingBase (MultiLevelStreaming) inputs Load, Unload.

**Functions** (script DB, `pkg.py class/func`):

| Function | Flags | Note |
|---|---|---|
| `SequenceOp.ForceActivateInput(Int InputIdx)` | Final\|Native, iNative 0 | callable |
| `SequenceOp.ActivateOutputLink(Int)` / `ActivateNamedOutputLink(Name)` / `HasLinkedOps` | Final\|Native\|Public, iNative 0 | callable |
| `SequenceEvent.CheckActivate(Actor InOriginator, Actor InInstigator, optional Bool bTest, optional out Array<Int> ActivateIndices, optional Bool bPushTop)` | Native, iNative 0 | callable |
| `SequenceEvent.Toggled` / `RegisterEvent` | script events | |
| `SequenceEvent.Reset` | script | |
| `XSeqAct_DisplayModalDialog.ModalDialogCallback(Int ModalID, Byte<EModalDialogCallbackResult> CallbackAction, Int SelectionIndex)` | Final\|Native, iNative 0 | callable |
| `XSeqAct_SpawnAI.OnAISpawned(XPawn InSpawnedAI)` | Native, iNative 0 | |
| `XSeqAct_SpawnAI.OnSpawnedAIStatusChanged(XPawn, Byte<EPawnStatusChange>)` | Final\|Native\|Private, iNative 0 | |
| `XSeqAct_AITacticPattern.OnTacticPatternMatched(Name PatternName, Name FilterName, out Array Parameters)` / `GetFilterObjects(...)` | Final\|Native\|Public, iNative 0 | |
| `XPlayerControllerSPChallenge.EndChallengeRoom()` | Native, iNative 0 | |

- `XSeqAct_UpdateChallengeUI_WaveDisplay`, `XSeqAct_DLCA_UpdateEnemiesLeft`, `XSeqAct_CountObjects`, `XSeqAct_ActivateRemoteEvent` and `XSeqEvent_RemoteEvent` declare **no** functions.
- `XPlayerControllerSPChallenge` holds the Transient CurrentScore, NumberOfEnemiesLeft, CurrentWaveNumber, MaxWaveNumber and bWaveIsActive. Leaderboard/login functions on that class: online, skipped.

**For open question 10** (inferred from the graph):
- **Every** wave in EMP starts through the remote event 'StartWaveNN', fired by one op per wave:
  - Waves 2-15: the armory ops `PFB.XSeqAct_ActivateRemoteEvent_66..77/_64/_65`, reached via 'StartNextWave'.
  - Wave 1: `DLCA_EMP_Game...Main_Sequence.XSeqAct_ActivateRemoteEvent_1`.
- On the game thread, `ForceActivateInput(0)` on `PFB.XSeqAct_ActivateRemoteEvent_51` ('StartNextWave') reproduces the door's effect after the tear animation. This includes the player teleport to `current_wave_teleport_marker` and the UI. It skips the ops before _51 (`PFB.XSeqAct_ToggleReactiveActorUse_3` in 1 that makes the door unusable, PlaySound_7/_6, CameraFade_52, PlayerAbilityFilter_1), so the door would stay usable (inferred). Switch_7 reads the named var CurrentWave, so the client's CurrentWave must already equal the wave to start.
- Watch candidates:
  - CurrentWave changes on `XPlayerControllerSPChallenge.CurrentWaveNumber`.
  - The named Kismet var `CurrentWave`, a SeqVar_Int written by SetInt_N after TeleportAfterWaveN. Its address must be resolved at run time.
  - bWaveIsActive.
- None of the wave ops is a script function a ProcessEvent hook would see.

How found: `pkg.py kismet DLCA_EMP_Armory_Game.xxx`, `who.py`/`back.py`/`fwd.py` traces, `pkg.py exports` for the full paths, `pkg.py class XSeqAct_* / SequenceOp / SequenceEvent / XPlayerControllerSPChallenge`, `pkg.py func SequenceEvent.CheckActivate`, `pkg.py enum`, `grep UserInterface.INT`.

### TWN wave start (2e)

Prefix P = `DLCA_TWN_Armory_Game.TheWorld.PersistentLevel.Main_Sequence.Prefabs.DLCA_InterstitialRoom_PFB_Seq.`

**Wave 1 ("Prepare for battle"):**
1. `TWN_Loading_Screen_Closed` (sent by `DLCA_TWN_Transition` XSeqAct_ActivateRemoteEvent_29) → `DLCA_TWN_IntroCam_Nar` XSeqEvent_RemoteEvent_17 → SeqCond_CompareBool_1 (SeqVar_Bool_2 'FirstTime?', initial 1):
   - TRUE (first entry) → SeqAct_SetBool_0 → XSeqAct_PlayScriptedSequence_2 (intro camera; 'StartMusic', 'TeleportLiztoMarker', 'ShowBargeA/B', 'HideBarges'...) 'Sequence Cleaned Up' → XSeqAct_ActivateRemoteEvent_11 'HideBooker' → IntroCam XSeqAct_ActivateRemoteEvent_373 `'PlayerAtAtrium'`.
   - FALSE → XSeqAct_ActivateRemoteEvent_372 'TeleportPlayerToAtrium' → XSeqAct_ActivateRemoteEvent_2 'TeleportElizabethToPlayer'; 'TeleportPlayerToAtrium' → `DLCA_TWN_Geo_Atrium` XSeqEvent_RemoteEvent_222 → SeqAct_Teleport_25 (to `DLCA_TWN_Geo_Atrium.TheWorld.PersistentLevel.XMarker_10`) → Geo_Atrium XSeqAct_ActivateRemoteEvent_373 `'PlayerAtAtrium'`.
2. → IntroCam XSeqEvent_RemoteEvent_223 → XSeqAct_ActivateRemoteEvent_9 ('UnloadIntroCamGeo') → SeqCond_CompareBool_25 (SeqVar_Bool_0 'Respawned?'): TRUE → SeqAct_CameraFade_8, FALSE → SeqAct_SetBool_75 ('Respawned?' := True); both → XSeqAct_PlayerAbilityFilter_1 → SeqAct_SetPhysics_0 → SeqAct_ToggleGodMode_0 → XSeqAct_ActivateRemoteEvent_0 **`'Start Waves'`**.
3. `'Start Waves'` listeners:
   - (a) `DLCA_TWN_Game` XSeqEvent_RemoteEvent_22 → SeqAct_SetInt_0 (CurrentWave := 1) → 'TWN_SetModifiers' → XSeqAct_ActivateRemoteEvent_177 `'StartWave01'`.
   - (b) P.XSeqEvent_RemoteEvent_91 → P.SeqAct_Gate_14 (AutoCloseCount 1) → P.XSeqAct_ShowHideChallengeUI_11 → P.XSeqAct_UpdateChallengeUI_WaveDisplay_8 ('Current Wave Number (optional)' = named CurrentWave, 'Max Wave Number (optional)' = 15) 'Wave Started Complete' → P.XSeqAct_DLCA_UpdateEnemiesLeft_5 → P.XSeqAct_ActivateRemoteEvent_21 'Interstitial_Reward_NEXT_BR'.
   - (c) `DLCA_TWN_FloatControl` XSeqEvent_RemoteEvent_6.
4. 'Interstitial_Reward_NEXT_BR' → `DLCA_TWN_Game` BlueRibbonChallenge.XSeqEvent_RemoteEvent_18 → SeqAct_Switch_4 → … → BlueRibbonChallenge.XSeqAct_ActivateRemoteEvent_189 'GiveChallenge' → `BlueRibbonChallenge.Sequence_0.XSeqAct_DisplayModalDialog_1` (archetype `DLCA_Arc_GFxMovies.DLCA_BlueRibbonModal`, class XDLCA_SPChallengeModalScreen, type XDLCA_MST_BlueRibbonDisplay, ScreenTitleLocKey NextBlueRibbon = "BLUE RIBBON CHALLENGE"; output 'OK/Confirm' → XSeqAct_AwardLoot_0).
   - The loc string NextWaveInfo="PREPARE FOR BATTLE" sits in the same [XDLCA_SPChallengeModalScreen] section. This modal is most likely the "Prepare for battle" box (inferred). The modal does not gate wave start, which already ran in (a). This matches the PLAN fact "wave already active with 0 left".

**Wave counter variables:**
- `CurrentWave` = `DLCA_TWN_P.TheWorld.PersistentLevel.Main_Sequence.SeqVar_Int_7` (VarName CurrentWave), used through SeqVar_Named.
- Writers: `DLCA_TWN_Game` SeqAct_SetInt_0 (:= 1) and `DLCA_TWN_Armory_Game.TheWorld.PersistentLevel.Main_Sequence.Prefabs.SeqAct_AddInt_0` (+= 1 on 'Send_To_Room').
- Other named vars in DLCA_TWN_P: `SeqVar_Bool_13` Armory_Ready, `SeqVar_Bool_10` Player_IN_Res_Station. In Armory_Game: `Prefabs.SeqVar_Object_15` TWN_WaveTeleport.
- HUD ops (none sets XPlayerControllerSPChallenge fields directly; that is native, inferred):
  - XSeqAct_UpdateChallengeUI_WaveDisplay: P._0, _1, _2, _4, _8.
  - XSeqAct_DLCA_UpdateEnemiesLeft: DLCA_TWN_Game Display_Remaining_AIs_In_Current_Wave._0.._14; P._0, P._1, P._2, P._5.
  - Input names (class defaults in XCore): WaveDisplay 'Set Values' / 'Wave Started' / 'Wave Finished' / 'Wave Failed'; UpdateEnemiesLeft 'Set Enemies Left' / 'Show' / 'Hide' (var 'Number of Enemies'); ShowHideChallengeUI 'Show' / 'Hide'.
  - Waves 2+ "Wave Started" HUD: P.SeqAct_LevelVisibility_4 'Finished' → P.XSeqAct_MultiLevelStreaming_0 input 1 'Finished' → P.XSeqAct_UpdateChallengeUI_WaveDisplay_1 input 1 'Wave Started' (CurrentWave, Max 15) → P.XSeqAct_DLCA_UpdateEnemiesLeft_0 'Show' → P.SeqAct_CameraFade_53. Also 'Challenge_UI_Unhide' (P.XSeqEvent_RemoteEvent_40) → P.SeqAct_Gate_15 → P.XSeqAct_ShowHideChallengeUI_0 → P.XSeqAct_UpdateChallengeUI_WaveDisplay_2 'Set Values' then 'Wave Started' → P.XSeqAct_DLCA_UpdateEnemiesLeft_1 'Show'.
  - XSeqAct_ShowHideChallengeUI: P._0, P._11.
  - XSeqAct_UpdateChallengeUI_CountdownTimer: P._0 (10 s).

**Wave complete → armory:**
1. 'WaveComplete' → `DLCA_TWN_Armory_Item` XSeqEvent_RemoteEvent_6 → SeqAct_Switch_1[CurrentWave] → 'Send_To_Room' + 'Deposit Reward'.
2. → `DLCA_TWN_Armory_Game` Prefabs.XSeqEvent_RemoteEvent_19 → Prefabs.SeqAct_AddInt_0 → prefab input 'WaveOver' → P.SeqEvent_SequenceActivated_0 → SetBool Armory_Ready → P.SeqCond_CompareBool_0.
3. FALSE branch: P.XSeqAct_DLCA_UIShowText_0 'Wave Complete' + P.XSeqAct_UpdateChallengeUI_WaveDisplay_0 'Wave Finished Complete' → Delay 3 → WaveDisplay_4 → P.XSeqAct_UpdateChallengeUI_CountdownTimer_0 'Countdown Reached Zero' → UpdateEnemiesLeft_2 (hide) → CompareBool Player_IN_Res_Station → P.XSeqAct_MemoryGate_0.
4. → P.SeqAct_CameraFade_50 → TogglePreventDeath_1 → SeqAct_LevelVisibility_3 (DLCA_Armory_Geo) → P.XSeqAct_MultiLevelStreaming_1 (DLCA_Armory_Weapons) → SetPhysics → PlayerAbilityFilter_0 → Delay 0.2 → ForceCorpsePurge → P.SeqAct_Teleport_27 (player → `DLCA_TWN_Armory_Game.TheWorld.PersistentLevel.XMarker_1` (-37216.4, -2633.6, -14961.9)).
5. → P.XSeqAct_ActivateRemoteEvent_78 'TeleportElizabethToPlayer' → … → P.SeqAct_CameraFade_51 → P.XSeqAct_ActivateRemoteEvent_112 'Interstitial_Reward_NEXT_BR' → P.Entrance 'EnableTear'.
6. Then the armory prefab's 'In Room' output → `Prefabs.XSeqAct_ActivateRemoteEvent_68` 'TWN_SetModifiers' → `Prefabs.XSeqAct_ActivateRemoteEvent_18` `'Wave Loading Event'` (streams the next wave's barges, see 2a). ARE_18 also feeds `Prefabs.SeqAct_Switch_0[CurrentWave]` → the 'Respawn_XMarker_Atrium/Rooftop/Hotel_Get' events; 'Done_Teleport' → `Prefabs.SeqAct_Switch_1` → 'WaveNN_TeleportComplete'.

**Armory door (waves 2-15):**
- Actor: `DLCA_TWN_Armory_Game.TheWorld.PersistentLevel.XReactiveInterpActor_0`, archetype `DLCA_Prefabs.DLCA_InterstitialRoom_PFB.DLCA_InterstitialRoom_PFB_Arc0`, at (-34759.0, -2031.0, -14792.0).
- Chain:
  1. P.Entrance.XSeqEvent_Used_2 'Use Completed' → 'LutLab_Museum_DisableFrob' → P.Entrance.SeqAct_Interp_0 (OpenTear) → 'TearCompleted'.
  2. → P.XSeqAct_ToggleReactiveActorUse_3 → P.XSeqAct_PlaySound_7 → P.XSeqAct_PlaySound_6 → P.SeqAct_CameraFade_52 (0.25 s) → P.XSeqAct_PlayerAbilityFilter_1 → **P.XSeqAct_ActivateRemoteEvent_51 `'StartNextWave'`**.
  3. Branch (a): → P.XSeqEvent_RemoteEvent_10 → P.SeqAct_Switch_7 (Index = CurrentWave, IncrementAmount 0) 'Link N' → P.SeqAct_Gate_(N-2) (AutoCloseCount 1) → 'StartWaveNN'. The senders are P.XSeqAct_ActivateRemoteEvent_66..73 (waves 2-9), _64 (10), _65 (11), _74..77 (12-15).
  4. Branch (b): → P.SeqAct_Delay_62 (Duration 2 s) → P.XSeqAct_SetPlayerLizNavDestination_0 → P.SeqAct_Teleport_25 (Destination = external var → TWN_WaveTeleport) → P.SeqAct_SetBool_16 (Armory_Ready) → P.XSeqAct_TogglePreventDeath_0.
- 'Debug_Skip_Wait' input → P.SeqEvent_SequenceActivated_1 → the same path.
- Second listener of 'StartNextWave': `DLCA_TWN_Geo_Rooftops` Prefabs.DLCA_PurchaseRes_Seq.XSeqEvent_RemoteEvent_10.
- TWN_WaveTeleport is set by `DLCA_TWN_Armory_Game ... Prefabs.SeqAct_SetObject_*` on 'Scenario WN DEACTIVATE' (editor: casing as in `pkg.py kismet DLCA_TWN_Armory_Game.xxx`, EventName='Scenario W1 DEACTIVATE' ...) to `XMarker_WaveStart_(N+1)`, all in `DLCA_TWN_Armory_Game.TheWorld.PersistentLevel`. Positions as printed, section unknown:

| After wave | SetObject op | Marker | Location |
|---|---|---|---|
| 1 | Prefabs.SeqAct_SetObject_14 | XMarker_WaveStart_2 | (2075.5, -13578.2, -8163.0) |
| 2 | _5 | XMarker_WaveStart_3 | (3181.0, -5779.1, -7713.0) |
| 3 | _7 | XMarker_WaveStart_4 | (-11513.7, 4756.1, 254.0) |
| 4 | _6 | XMarker_WaveStart_5 | (2818.9, -12228.1, -6985.0) |
| 5 | _11 | XMarker_WaveStart_6 | (5480.6, -28071.8, -3377.0) |
| 6 | _10 | XMarker_WaveStart_7 | (89.8, -8546.2, -8489.0) |
| 7 | _8 | XMarker_WaveStart_8 | (13803.6, -10666.1, 930.0) |
| 8 | _9 | XMarker_WaveStart_9 | (-665.5, 17646.0, 1447.0) |
| 9 | _2 | XMarker_WaveStart_10 | (2070.7, -338.1, -3663.0) |
| 10 | _3 | XMarker_WaveStart_11 | (8338.1, -5251.0, -4068.0) |
| 11 | _13 | XMarker_WaveStart_12 | (6742.3, -9993.4, -6479.0) |
| 12 | _12 | XMarker_WaveStart_13 | (8683.8, -15070.4, -5243.6) |
| 13 | _1 | XMarker_WaveStart_14 | (5951.6, -4253.2, -4862.7) |
| 14 | _0 | XMarker_WaveStart_15 | (1477.7, -4450.3, -4651.0) |

**Other dialogs:**
- Leave armory:
  - `DLCA_TWN_Armory_Game.TheWorld.PersistentLevel.XReactiveStaticMeshActor_0` ('RETURN TO THE COLUMBIAN ARCHEOLOGICAL SOCIETY', at (-36158.0, -3967.0, -14609.0)) → P.XSeqEvent_Used_0 → P.XSeqAct_DisplayModalDialog_0.
  - Archetype `DLCA_Arc_GFxMovies.DLCA_LeaveRoomConfirmation`, class XModalDialog, 'LEAVE CHALLENGE', YES/NO. Output 'OK/Confirm' → P.XSeqAct_ActivateRemoteEvent_1 'Player Left Room'.
- Death (prefix R = `DLCA_TWN_Geo_Rooftops.TheWorld.PersistentLevel.Main_Sequence.Prefabs.DLCA_PurchaseRes_Seq.`):
  1. 'PlayerDied' → R.XSeqEvent_RemoteEvent_20 → R.SeqAct_CameraFade_3 → R.XSeqAct_ShowHideChallengeUI_2 'Hide Complete' → R.XSeqAct_PlayScriptedSequence_4 'Sequence Ready' → R.XSeqAct_DisplayModalDialog_3 (`DLCA_WaveSummaryModal`, title RoomSummary).
  2. → **R.XSeqAct_DisplayModalDialog_0** (`DLCA_Arc_GFxMovies.DLCA_SelectionModal`: XDLCA_MST_SelectionModal, YouHaveDied / PleaseSelect, SelectionOptionLocKeys [ClearScoreAndContinue, RestartRoom, ReturnToOffice]).
  3. Outputs:
     - 'Closed-No Button Pressed' → R.SeqAct_Gate_0
     - 'ClearScoreAndContinue' → R.SeqAct_SetBool_6
     - 'RestartRoom' → R.XSeqAct_PlayerAbilityFilter_3 → R.SeqAct_CameraFade_1 → … → R.SeqAct_Switch_9 → R.XSeqAct_ShowLoadingScreen_* → R.XSeqAct_ActivateRemoteEvent_14 'load DLCA_Reset_Level_P' (full reload) + 'ChallengeFailed'
     - 'ReturnToOffice' → R.SeqAct_Gate_0
  4. 'Death_To_Armory_Activate' (R.XSeqAct_ActivateRemoteEvent_29) → P.XSeqEvent_RemoteEvent_7 → P.XSeqAct_MemoryGate_0 input 1 (armory entry flow).
  5. WaveSummaryModal R._1 / R._2 also exist (outputs → R.XSeqAct_UpdateChallengeUI_ScoreDisplay_8 / _5).

**Functions visible to ProcessEvent** (script DB; PLAN open question 10):
- `XSeqAct_DisplayModalDialog.ModalDialogCallback(Int ModalID, Byte CallbackAction, Int SelectionIndex)` — unnumbered native (Final|Native), callable.
- `XSeqAct_SpawnAI.OnAISpawned(XPawn)` (Native, callable) and `OnSpawnedAIStatusChanged` (Final|Native|Private).
- `XSeqAct_AITacticPattern.OnTacticPatternMatched(Name, Name, out Array)` and `GetFilterObjects`; `XSeqAct_InstancePattern.GetFilterObjects`.
- `SequenceOp.ForceActivateInput(Int)`, `ActivateOutputLink(Int)`, `ActivateNamedOutputLink(Name)` — unnumbered natives.
- `SequenceEvent.CheckActivate(Actor, Actor, optional Bool bTest, optional out Array<Int>, optional Bool bPushTop)` — unnumbered native. `SequenceEvent.RegisterEvent`/`Toggled` are script events (3 bytes).
- No functions in the script DB for: XSeqAct_ActivateScenario, XSeqAct_DLCA_UpdateEnemiesLeft, XSeqAct_UpdateChallengeUI_WaveDisplay/CountdownTimer, XSeqAct_ActivateRemoteEvent, XSeqEvent_RemoteEvent, XSeqEvent_Used, XSeqAct_CountObjects, XSeqAct_MultiLevelStreaming, XSeqAct_ShowHideChallengeUI, XSeqAct_SoftMoveAI, XSeqAct_MemoryGate, XSeqAct_ToggleReactiveActorUse, XSeqAct_ModifyWorldAILevel.
  - Their activation is native, so a ProcessEvent watcher does not see these ops run.
- `XPlayerControllerSPChallenge`: fields CurrentWaveNumber, MaxWaveNumber, NumberOfEnemiesLeft, bWaveIsActive, CurrentScore (Transient). Its functions are leaderboard/login (online, skipped) plus `EndChallengeRoom()` (native).
- To start wave N on both machines (inferred), on the host either:
  - call `ForceActivateInput(0)` on the sender `P.XSeqAct_ActivateRemoteEvent_51` ('StartNextWave', which also runs the teleport) or on the per-wave `StartWaveNN` sender (P.XSeqAct_ActivateRemoteEvent_64..77; wave 1 `DLCA_TWN_Game` XSeqAct_ActivateRemoteEvent_177); or
  - call `CheckActivate` on the `DLCA_TWN_Game` StartWaveNN listener.
- To detect wave progress, poll `CurrentWave` (`DLCA_TWN_P...SeqVar_Int_7`, IntValue) or the controller fields.

How found:
- `pkg.py kismet` on DLCA_TWN_Armory_Game, Armory_Item, Geo_Rooftops, IntroCam_Nar and Game;
- `ktrace.py trace/ev/node`, `back.py`;
- `pkg.py props ... DLCA_Arc_GFxMovies.*`; `pkg.py class/search/enum`;
- `DLC\DLCA\Localization\INT\UserInterface.INT` ([XDLCA_SPChallengeModalScreen]);
- refs.py for the named-variable definitions.

## Open points

Merged from the sections' "Unresolved", "Not readable statically" and "Not found statically" lists and the verifiers' remaining gaps. Each item names the arena (or "all") and what would settle it.

**Needs a run-time check (cannot be read statically)**

1. All: whether the Blue Ribbon modal (`XSeqAct_DisplayModalDialog_1`, archetype `DLCA_Arc_GFxMovies.DLCA_BlueRibbonModal`) is the "PREPARE FOR BATTLE" box. Its archetype's title key is `NextBlueRibbon`; `NextWaveInfo` is not referenced by any archetype (PLAN.md open question 10).
2. All: whether the challenge UI ops (`XSeqAct_UpdateChallengeUI_WaveDisplay`, `XSeqAct_DLCA_UpdateEnemiesLeft`) write `XPlayerControllerSPChallenge.CurrentWaveNumber` / `NumberOfEnemiesLeft` / `bWaveIsActive` (native code), and whether `NumberOfEnemiesLeft` counts turrets, corpses or raised corpses.
3. ZEP: wave 1 "4 present at the start, the 5th after the first death" (PLAN.md, run time) has no static trace: not in the directory, the spawners or the scenario tactics (no MaxOccupancy in Wave01). Suspected: the native spawn queue (`XSeqAct_SpawnAI.AIsAwaitingSpawn`, `NumAIsRemainingToSpawn`) (inferred).
4. Spawner selection when a collection has more spawners than its directory has entries is native: ZEP wave 13 (8 spawners, 3 directory entries; the 3 that match are inferred), EMP `Emp_Wave02` (9 spawners for 8). TWN: what spawns for directories `DLCA_TWN_Wave_07..15` whose groups are not in the collection's only spawner filter (MachineGunner), how the 16 TWN `XAIScriptedSpawner`s that no `XSeqAct_SpawnAI` links are used, and the 3 `Room1Wave10Thru20` ops without spawners. One pawn per spawner and the spawn order inside one SpawnAI list are inferred.
5. Floating-section locality not stored statically: ZEP `DLCA_ZEP_Skyline` actors; TWN `XMarker_WaveStart_N`, the rail and hook actors and the tear groups; the tear Patriot spawners and the hostile turrets (given as `XPrivateLocalLocation` only); BW tear positions per FWIT (inferred). EMP section-actor positions labelled "(world)" are their `XPrivateLocalLocation` (unverified as world).
6. Hub: whether the checkpoint really restores `bUseDisabled` of the Transition buttons (native save code; check in-game); which bit of the `XReactiveActor` bitfield at +0x0250 is `bUseDisabled` (resolve by reflection); whether `DLCA_Hub_Game` `SeqAct_AndGate_1` keeps its transient fired-input state across a save/load between the two ZEP starter pickups.
7. Hub / all: why leaving an arena reloads through `XEntry_P` (PLAN.md, run time) when the Kismet only fires `'Load DLCA Hub'` (native map-change code). The run-time game info is probably `DLCA_Master_P...XGameInfoSPChallenge_1` with `ChallengeMapType = ECMT_Master` in hub and arenas alike (inferred), so `ChallengeMapType` likely cannot tell hub from arena. `XPlayerControllerSPChallenge.CompletedBRCMap` holds blue-ribbon completions (inferred from the name).
8. ZEP: when `XSeqEvent_PlayerTeleportedToResurrectionStation_3` fires (assumed: native death handling teleports the player to `XResurrectionStation_5`).
9. Enemies: why run-time `XHealthMax` is 294 / 540 for `BaseHealthMax` 292 / 536 (about +0.7 %, native or an attribute); the run-time faction of the RPG and bombardment tear turrets after Elizabeth opens them (archetype says `Founders`).
10. EMP: how `DLCA_EMP_Turret2` gets loaded, if at all (no volume entry, no Kismet streaming op; its own Kismet listens to StartWave10); the brush bounds and coverage of `DLCA_EMP_P.TheWorld.PersistentLevel.XLevelStreamingVolume_0`; which copy of `Elizabeth_AdultLiz` (DLC or XGame) is loaded.
11. TWN / enemies: the 4 gun-balloon `XTurret`s sit in `DLCA_TWN_Balloon_A..D`, which no TWN streaming, visibility or wait op names; whether they ever appear (editor: the two sections together suggest not).

**Not walked or not extracted (static work left)**

12. ZEP: what `'Last Wave Complete'` → `DLCA_PurchaseRes_Seq.SeqAct_WaitForLevelsVisible_0` [DLCA_Zep_p] → `SetBool_0` leads to after wave 15 (summary / leave flow).
13. BW: the exact arrival pose of each barge (key time of each matinee's 'Pause' event).
14. EMP: three unsubstantiate ops in `DLCA_EMP_Game` (`XSeqAct_SubstantiateObject_10`, `_11`, `_24`) have no triggering event within 6 links upstream. The `XDLCA_MST_*` modal-type enum lives in a DLC script package that is not in the script DB, so the full list of modal types was not enumerated (verifier note).
15. Hub: the BW and EMP copies of the `<X>_SetModifiers` listeners were not checked (the hub's `DLCA_Hub_Game` `Sequence_0` table and ZEP's `DLCA_ZEP_Game` `Sequence_2` were; TWN's `Sequence_3` is in TWN 2c and matches).
16. Input link names of plain ops are not serialized. Where a section says "input 1 = Unload / Hide / Open" without a CDO check it uses UE3 defaults (inferred). Verified from class defaults: `Engine.Default__SeqAct_LevelStreamingBase` InputLinks = [Load, Unload]; the `XSeqAct_ToggleReactiveActorUse`, `XSeqAct_ShowLoadingScreen`, `SeqAct_Gate`, `XSeqAct_ModifyQuest`, `XSeqAct_AddRemoveSwapWeapons` and challenge-UI link names listed in the hub's 2a-ii and 2b and in each arena's 2e. Stock `SeqAct_Switch` auto-increment (BW `Switch_2/3/4`) and Interp input order (Play/Reverse/Stop/Pause) remain inferred.

**Design questions for the mod**

17. No ProcessEvent-visible function exists on remote events, `XSeqEvent_Used`, `XSeqAct_SpawnAI` activation or the challenge UI ops, so how the client learns of 'StartWaveNN' / 'StartNextWave' / 'WaveComplete' is open. Candidates: poll the named `CurrentWave` SeqVar_Int and the controller fields; `SeqAct_Latent.Update` on latent ops (inferred); the `XAISpawner.OnAISpawned` script delegate for a spawn watcher (inferred, untested).
18. Starting a wave on a peer with `ForceActivateInput(0)` on the armory prefab's `XSeqAct_ActivateRemoteEvent_51` (inferred, untested): it skips `XSeqAct_ToggleReactiveActorUse_3` (the door stays usable) and needs the peer's `CurrentWave` set first, because `SeqAct_Switch_7` reads it.
19. Co-op AI awareness: TWN wave 1's `XSeqAct_SpawnAI_19` links 'Perfect Knowledge' to `XSeqVar_SinglePlayerController` only (inferred: wave 1's AI knows only player 1 at spawn).
20. Arena detection timing: `DLCA_EMP_Game` and `DLCA_TWN_Game` are Kismet-streamed and appear after the map change; `'Tier 1-4'` or `Transient.LevelStreamingPersistent_<MainLevelName>` come earlier (inferred). EMP's streaming volume pre-loads later barges hidden, so level presence is not a wave signal.

## Appendix: verification notes

What each verifier re-checked and fixed. Items still open are collected in "Open points".

### Hub and packages

Verifier note (2026-12-14): every package name and size, the hub/arena streaming lists and classes, all Master_P / HUB_P / Reset_Level_P / Transition / Hub_Game / Office_Geo Kismet ops and links cited, the 7 buttons (paths, positions, yaw, strings, bUseDisabled, mesh components), the markers, the loot actors, the WorldAILevel table, the checkpoint info, the ini lines and the ClassDump offsets were re-read with pkg.py, ObjectDump.txt and ClassDump.txt. Raw extracts: `dist\recon-0.11.0\verify_p2_hub\`.

### ZEP

- Re-ran on the files on disk and confirmed: all package sizes; the 43 AlwaysLoaded / 4 Kismet streaming levels and the 4 streaming groups (exports 5413-5459, 76944-76947); no LevelStreaming class in `DLCA_Master_P`; `PrepareMapChange_0/1/2/3/4/35` targets; all 69 wave-spawner rows (group, local loc, yaw, section, PawnLabels, override, collection, faction, bForceSpawn: exact match); the 14 spawn directories and 13 spawn groups (exports 60708-60734) and every parent archetype / XHuman class; the wave-10 spawners; all SpawnAI ops; the counting / WaveComplete / SetWave chain; the deck Interp track; the 3 floating sections and Guids; the door chain, the `Switch_7` → `StartWave02..15` sender map and the start-marker table and positions; the Blue Ribbon modal, archetype and loc text; both tear tables and all 15 per-wave tear sets; the Patriot tear spawner; Elizabeth spawn op; the death-modal outputs; WorldAILevel 1..73; script-DB functions and enums; ClassDump offsets.
- Fixed: Tear_Ship group count (20, not 21); wave-10 scripted-spawner overrides (`_3`, `_4`, `_5` are all `Combat_Med_F_T1`); the `PlayerDied` sender; the `skip_room` path; the op name `XSeqAct_SubstantiateObject_2`; the wave-1 intro start (`StartWave1` is sent on both paths); `ChallengeFailed` on ClearScoreAndContinue; the Armory_Item `Switch_1` link 15 (wave 15 end).
- Added: the `ActivateElizabeth` → `SpawnLiz` chain, the wave-1 `MemoryGate_0` inputs, the res-station branch of the armory transfer, the wave-15 win-screen chain, the Patriot-tear unsubstantiate on hub/death, the `XAISpawner.OnAISpawned` delegate note.
- How found: `pkg.py dump/actors/props/kismet/class/enum/search/callers` on `DLCA_ZEP_P`, `DLCA_Master_P`, `DLCA_ZEP_Game`, `DLCA_ZEP_Armory_Game`, `DLCA_ZEP_Armory_Item`, `DLCA_ZEP_IntroCam_Nar`, `DLCA_ZEP_IntroBarge`, both tear levels, `DCLA_ZEP_Wave1..15`, `DLCA_ZEP_Skyline/Geo/DockingStation`, `Elizabeth_AdultLiz/Base`, `DLCA_Armory_Res`; export index; ClassDump.txt; `UserInterface.INT`. Scratch and helper scripts (`wavetab.py`, `tw.py`, `kback.py`, `grp.py`, `wail.py`) are in `dist\recon-0.11.0\verify_p2_zep\`.

### BW

- **Re-checked and confirmed:** package sizes, painting/unlock actors and chains, Master_P map change, the 30 AL / 16 LSK streaming entries and their groups, the Switch_2 table, the 23 SpawnAI ops with directories/collections, all 116 appendix rows, iNumOfWaveGoons per wave, the group→archetype table, the FWIT table and section Guids, matinee lengths, the armory door / Switch_7 / Switch_1 / AddInt_1 chains, the modal dialogs and their outputs, Elizabeth's spawn op, and the script-DB function kinds.
- **Fixed in place** (marked [verifier ...]):
  - DLCA_BW_Zep is not always loaded.
  - End gates are opened by the last spawn, not by StartWaveNN.
  - Wave 8 also needs Barge_3's turret destroyed (`Switch_3`), and the wave 15 chain was incomplete.
  - Wrong XResurrectionStation_2 claim for wave 7.
  - Remote-event name case; bForceSpawn applies to all 116 spawners.
  - FloatingSectionGuid property name; Interp_5/_15 targets; PlayRates 0.7.
  - XLootContainerKAsset; FloatingSectionDrift locations; tear counts incl. forced exports; TurretBall removal op.
  - Soft-move markers for waves 6/14; the UI op I/O names; CompareInt_14 == 1.
- **Added:** mid-wave thresholds, the Elizabeth activation chain, the wave-start teleport marker table, the DLCA_BW_Kyn class counts.
- **Inferred, not provable statically:**
  - Stock UE3 input orders: Gate In/Open/Close, Interp Play/Reverse/Stop/Pause, MLS Load/Unload, AccessObjectList input 3 = At Index.
  - The SeqAct_Switch auto-increment for Switch_2/3/4 (no Index var).
  - The "PREPARE FOR BATTLE" box = Game2 `Sequence_0.XSeqAct_DisplayModalDialog_1`.
- Not found statically: whether the WaveDisplay / UpdateEnemiesLeft ops write XPlayerControllerSPChallenge.CurrentWaveNumber / NumberOfEnemiesLeft / bWaveIsActive (native code).
- Not found statically: the exact barge arrival pose (key time of each matinee's 'Pause' event) was not extracted.
- Traced: 'Wave5BSpawned' is ARE_30 after `SpawnAI_10` (05B) → `ToggleAIPerfectKnowledge_9`, or ARE_29 after `SpawnAI_6` (05C) → `ToggleAIPerfectKnowledge_8`. 'Wave11Deploy' (ARE_49) is fired by `SeqAct_Interp_6`'s event output 'deploy' while Barge 4/5 arrive. 'Wave15CSpawned' (ARE_60) follows `ToggleAIPerfectKnowledge_11`.
- Online objects: none met in BW Kismet except the 'Achievement - BW Waves Complete' event (achievement, skipped).

### EMP

**Verification (p2_emp verifier, 2026-12-14).** Re-ran pkg.py (exports/props/kismet/actors/func) and the export index on every claim class: package sizes, LevelStreaming objects and groups, the streaming volume lists, painting/unlock actors and positions, the arrival chain, all 28 SpawnAI ops (directory, collection, trigger), all 15 spawn directories and 15 spawn groups, the 119-row spawner table (diffed identical), dead spawners, iNumOfWaveGoons and CurrentWave setters, reinforcement thresholds, the armory door chain and Switch_7 → StartWave02..15, after-wave UI chain, the three modals and their outputs, floating-section table (FWIT join), interp lengths, skyline counts, tear placements and unsubstantiate triggers, Elizabeth chain, function flags. Fixed in place: the per-kill counter chain (was "WaveComplete per kill"), wave 1 JumpScenario claim, SirenDead receivers, Blue Ribbon timing for waves 2-15, FWIT object path, FloatingSectionDrift count (2 placed, not 4), Elizabeth cooked-in package list, the XAIElizabethController wording, directory-name exceptions. Added: per-wave JumpScenario → SpawnAI table, the 31 scenario tactics, PlayerLeftZep/zeppelinDestroyed chain, after-wave unsubstantiates, CDO link labels, 'Player Left Room', the TeleportAfterWaveN receivers in the armory, the SVLS_Loaded caution, IntroCam_Nar never unloaded. Scratch: `dist\recon-0.11.0\verify_p2_emp\` (kq.py, join.py, subst.py).

### TWN

- Not found statically: whether `XMarker_WaveStart_N`, the rail/hook actors and the tear groups are local to a floating section (their props carry no Base or SpawnFloatingSectionGuid); positions are as printed.
- Not found statically: which code shows the "PREPARE FOR BATTLE" text (loc key `NextWaveInfo`); no archetype property in the TWN packages names it, so the Blue Ribbon modal link above stays (inferred).
- Not found statically: how many pawns one `XAIScriptedSpawner` produces (one each is inferred) and the run-time order in which a SpawnAI list spawns.
- Verified against the files (no change needed): package sizes, painting/unlock actors, the 17 + 38 streaming objects and their PackageNames, MLS_1/MLS_2 level lists, CurrentWave = `DLCA_TWN_P...SeqVar_Int_7`, all 15 StartWaveNN listeners, ActivateScenario and SpawnAI ops, the 95 live spawners (archetype, labels, location, section), the wave-end table (TacticPattern / CountObjects / CompareInt / Gate / Switch_5 links), the 33 FloatControl sections (Guid, rest location, Base, Interp data), the armory door chain, the Switch_7 / Gate_0..13 / ARE_64..77 table, the XMarker_WaveStart_2..15 positions, the death dialog outputs, the difficulty table, the rails and tear groups, and the script-DB function flags.
- Corrected by the verifier: 'WaveComplete' listeners (DLCA_Sound_Global is not streamed in TWN); Transition wait list (9th level DLCA_TWN_IntroCam_Nar); 'Geo Cluster 2' does not unload Barge_C; Switch_2 links 10-15 (MLS_46 not MLS_45; MLS_29 unloads Barge_G/B; ARE_11 'Reset Geo 4'); wave 4's MoCMan SpawnAI_27 fires with SpawnAI_33, not after MemoryGate_3; 'In Room' → ARE_68 'TWN_SetModifiers' → ARE_18; event casing 'Death_To_Armory_Activate'; Elizabeth spawn chain and archetype found; spawner counts per section now give live counts; yaw normalisation stated; Perfect-Knowledge link is only on SpawnAI_19; HUD op lists; intro first-time/respawn branches; Delay_62 = 2 s.

### Enemies

Verifier pass (2026-12-14, re-run of the tools; scratch in `dist/recon-0.11.0/verify_p2_enemies/`): `exports_index.tsv` awk counts per class and package; `pkg.py props DLCA_ZEP_P.xxx '_Pawn(_Tear)?$|XBaseHuman$' --depth 1` + `chain.py` (archetype chains, health, controller, weapon, mesmerize flags; cross-checked in BW_P, EMP_Game, TWN_Game, HUB_P, corpse levels, Barge_A_Nar, Brg11); `pkg.py dump <pkg> '^XAISpawnGroup$'`, `'^XAISpawnDirectory$' --depth 6` (+ `sumdirs2.py`), `'^XSeqAct_SpawnAI$'`, `'^XAIGroupSpawner$'`, `'^XAIRandomAppearanceGroupSpawner$'`, `'^(XAIScriptedSpawner|XAIDeadSpawner)$'` (+ `sumgs.py`, `agg.py` reproduced the section-5 table exactly); `pkg.py kismet <pkg> '' 'SpawnAI|CountObjects|XSeqVar_AIs'`; `pkg.py props <level> 'PersistentLevel\.XTurret_[0-9]+$'` for the 7 hostile turrets; `refs.py <arena>_Game.xxx '<pawn archetype regex>'` (who references pawn archetypes); `grep` on `ObjectDump.txt`.

### Editor (merge of 2026-12-14)

- Sources: `dist\recon-0.11.0\sections\p2_hub.md`, `p2_zep.md`, `p2_bw.md`, `p2_emp.md`, `p2_twn.md`, `p2_enemies.md` (all verified). The merge script `dist\recon-0.11.0\editor\build.py` cuts them by heading and reassembles them; a token check confirmed that every backticked name, dotted path, identifier and decimal number of the six files is still in this document, except the removed duplicate table named below.
- Removed as duplicates: ZEP 2a(ii)'s copy of the Master_P `PrepareMapChange` table (the hub table in "Hub streaming and map switching (2a-ii)" has the same ops and targets); the four per-arena "group → archetype" tables (the build script checked every row against the enemy tables 1 and 2 and stopped on any mismatch; none was found).
- Moved: each section's "Unresolved" / "Not readable statically" / "Not found statically" list into "Open points"; the verifier notes into this appendix; the sections' own key answers into "Arena summaries".
- Corrected: the TWN package table called `DLCA_Master_P` and `DLCA_Armory_Weapons` "always loaded" (TWN's own 2a (ii) lists `DLCA_Armory_Weapons` as `LevelStreamingKismet_36`, loaded in the armory); the TWN event name 'Scenario wN deactivate' is 'Scenario WN DEACTIVATE' (`pkg.py kismet DLCA_TWN_Armory_Game.xxx`).
- Notes added (marked "editor"): the inferred "PREPARE FOR BATTLE" match in ZEP; the wave-1 versus waves-2-15 sender of 'Interstitial_Reward_NEXT_BR' in BW; the `DLCA_Twn_p` casing of the TWN sub-persistent name; the TWN gun balloons sitting in never-loaded levels.
