# Offsets (runtime-calibrated, recorded for reference)

The mod **discovers** all of these at runtime (`ue/objects.cpp`, `ue/reflection.cpp`) and logs them on every start. The values below were observed on CL 29795 (exe SHA-256 `BFE69D10…88CA876C4`) on 2026-12-11. They are for humans and offline tools only; the code never hardcodes them.

## Globals (RVA from exe base)
| Global | RVA | Notes |
|---|---|---|
| GNames `TArray<FNameEntry*>` | 0x13001B0 | ~63k names in game; FNameEntry string at +0x10, ANSI |
| GObjects `TArray<UObject*>` | 0x1311D54 | ~82k objects in CitC |

## UObject (only 0x28 bytes: much smaller than stock UE3)
| Field | Offset |
|---|---|
| vtable | +0x00 |
| Index | +0x04 |
| Outer | +0x14 |
| Name (FName: Index, Number) | +0x18 / +0x1C |
| Class | +0x20 |
| (ObjectArchetype?) | +0x24 |

## UField / UStruct
| Field | Offset |
|---|---|
| UField::Next | +0x28 |
| UStruct::SuperField | +0x34 |
| UStruct::Children | +0x38 |
| (property-only chains) | +0x58 / +0x5C / +0x60 (PropertyLink etc., unconfirmed) |

## UEnum
On CL 29795, read-only inspection of Engine.Actor.ECollisionType found a TArray at +0x2C
immediately after UField. Its 12 consecutive 8-byte FNames ran from COLLIDE_CustomDefault
to COLLIDE_MAX. Resolve COLLIDE_NoCollision by name at runtime. Actor.SetCollisionType
and PrimitiveComponent.SetTraceBlocking both have iNative 0. Actor.SetCollision is 262. SetCollisionType has NumParms=1 and ParmsSize=1 (no DWORD padding).

## UFunction (after UStruct)
Derived 2026-12-11 by reading `Engine.Actor.Spawn`, `SkeletalMeshComponent.SetSkeletalMesh` and `Actor.XSetLocalLocationAndMoveActor` live with ReadProcessMemory and matching each against its reflected parameters (NumParms/ParmsSize/ReturnValueOffset all matched). Used in `game/call.cpp`, which re-checks NumParms/ParmsSize per function before trusting iNative.
| Field | Offset | Notes |
|---|---|---|
| FunctionFlags | +0x70 | 0x400 = FUNC_Native |
| iNative (WORD) | +0x74 | >0 = numbered native: not callable via ProcessEvent. Seen: Abs 186, Destroy 279, XSetLocalLocationAndMoveActor 267 (= stock SetLocation), XSetLocalRotationAndMoveActor 299 (= stock SetRotation), Move 266, SetBase 298, SetPhysics 3970 |
| FriendlyName (FName) | +0x78 | |
| NumParms (BYTE) | +0x81 | |
| ParmsSize (WORD) | +0x82 | |
| ReturnValueOffset (WORD) | +0x84 | 0xFFFF = none |
| Func (native pointer) | +0x8C | |

## UProperty
| Field | Offset |
|---|---|
| ArrayDim | +0x2C |
| ElementSize | +0x30 |
| PropertyFlags (low) | +0x34 |
| Offset | +0x48 |
| UBoolProperty bitmask | +0x58 |
| UArrayProperty Inner / UStructProperty Struct / UObjectProperty PropertyClass | +0x58 (same slot as the bitmask; used with a live-object class check each time; the bitmask is verified; Inner and Struct were exercised in game by the 0.8.1 restart step lookup (game/kismet.cpp, OutputLinks); helpers `FindBool` / `StructOf` / `FindStructArray` in ue/reflection.h since 0.9.0) |

## Gameplay fields found by reflection
| Field | Offset | Type | Notes |
|---|---|---|---|
| Actor.XPrivateLocalLocation | +0x44 | FVector | **No script-visible `Location` in Infinite.** "Local" probably means relative to a floating section (`bPhysicsIsAffectedByFloating`, `OnJoinFloatingSection`) |
| Actor.XPrivateLocalRotation | +0x50 | FRotator | Pawn pitch stays 0; view pitch is on the controller |
| Controller.Pawn | +0x1FC | ObjectProperty | |
| Pawn.CylinderComponent → CylinderComponent.CollisionHeight | +0x2E8 → +0x1C4 | float | Player half-height 130 in the CitC hub; pawn location is the cylinder centre |
| SkeletalMeshActor.SkeletalMeshComponent | +0x214 | ComponentProperty | |
| Pawn.Health | +0x2AC | FloatProperty | Stock field; the player uses XHealth below |
| XPawn: XHealth / XHealthMax / XShield / XShieldMax | (see ClassDump.txt) | float | 1600/1600 and 0/0 in the CitC hub |

### Fields used since 0.9.0 (from ClassDump.txt, CL 29795; the code finds each one by name)
The offsets are documentation only. "In game" says whether the running game has confirmed the value's meaning.
| Field | Offset | Type | Used by | In game |
|---|---|---|---|---|
| Actor.Physics / XFloatingSectionIndex / Velocity / Acceleration | +0x84 / +0xBC / +0xE8 / +0xF4 | byte / int / FVector / FVector | suspend, section, steering | Physics, Velocity, Acceleration writes seen (0.8.1); the section read in game (0.9.2 run): 1 on The O.P.S. Zeal's deck (bobs 151 units in z every 7.98 s, own phase per game), 0 on its upper platforms; a pawn moved with XSetFloatingLocationAndMoveActor reads 0 again by the next frame |
| Pawn.bIsCrouched / CrouchHeight / AccelRate / CylinderComponent | +0x22C / +0x23C / +0x268 / +0x2E8 | bool / float / float / ComponentProperty | crouch lift, steering | resolved and used (0.9.0); read in game (0.9.1 run): CollisionHeight 135, CrouchHeight 75 on a melee soldier, so the lift is 60 units |
| XPawn.LastTakeHitInfo / LastDamager | +0x2720 (72 B) / +0x27BC | struct / object | damage log (combat.cpp TrackDamage) | yes (0.9.0): LastDamager named the melee enemy for every hit |
| XPawn.ActionModel | +0x5400 | object (XActionModel) | steering | yes (0.8.1) |
| XActionModel.MovementModel / AimTracker / LookTracker / FaceTracker | +0xE30 / +0xE44 / +0xE4C / +0xE54 | objects | steering, trackers | MovementModel yes (0.8.1); trackers resolved and written without faults (0.9.0) |
| XAIController.bIsSuspended | +0x254 | bool | suspend | yes (0.8.1) |
| XAIMovementModel.DesiredMovementIntention / DesiredMovementType / OverrideDesiredMovementType / DesiredPedalType / ActualPedalType | +0x2A / +0x2B / +0x2D / +0x2E / +0x2F | bytes (enums) | gait (protocol 7) | resolved and written (0.9.0); which of them the animation uses is not isolated |
| XAIMovementModel bools: HasArrived, IsOverridingDesiredMovementType, bMovementIsFrozen, bManualSteeringMode, bManageSmartCombatTrackPedalMoveType | all in the word at +0x58 | bools | steering, gait | HasArrived, frozen, manual yes (0.8.1) |
| XAIMovementModel.TargetLocation / ManualSteeringModeDestination | +0x7C / +0x2F8 (16 B: XFloatingPosition {LocalVector, SectionIndex}) | FVector / struct | steering | TargetLocation yes (0.8.1); the destination not yet |
| XAnimationTrackerBase.TrackTargetEntries | +0x14C | TArray of XAnimationTrackerTargetEntry {Handle, TurnToThresholdOverride, TrackTarget.TrackTargetActor, ...} | trackers | yes (0.9.0): a face target was cleared |
| XAction_TurnTo.MoveDirectionTurnTresholdDeg | +0xE8 | float | turn block | yes (0.9.0): one shared object, `Gen_ActionGraph.Gen_Human_LowerBody.XAction_TurnTo_0`, own value 30 |
| XPlayerControllerSPChallenge.CurrentScore / NumberOfEnemiesLeft / CurrentWaveNumber / MaxWaveNumber / bWaveIsActive | +0x1C04 / +0x1C0C / +0x1C10 / +0x1C14 / +0x1C54 | int / int / int / int / bool | the game's wave counter (game/arena.cpp) | yes (0.9.0): matches the HUD; the wave is already "active" at "Prepare for battle" with 0 left |
| Engine.Actor.SetHidden (function, `bNewHidden`) | by name | script function in the hub's object dump (2026-12-12) | hides the other player's stand-in while it cannot be shown (0.9.3, game/puppet.cpp) | not yet: callable (native index 0) and hiding both meshes is check A of docs/verify_0.9.3.md |
| WorldInfo.Pauser (via Actor.WorldInfo) | by name | object | the wave gate (0.9.3, game/gate.h) and the restart button: set while a game box or the pause menu is open | yes (0.8.1): set at "Prepare for battle" and when the window loses focus |

### Fields used since 0.10.0 (from ClassDump.txt, CL 29795; the code finds each one by name)
All of these were taken from the hub's class and object lists of 2026-12-12. **None has been read or written in the running game yet** (docs/verify_0.10.0.md).
| Field | Offset | Type | Used by |
|---|---|---|---|
| XPawn.CurrentRHWeapon / CurrentLHWeapon / CurrentDedicatedMeleeWeapon | +0x1DE4 / +0x1DE8 / +0x1DF0 | objects (XWeapon) | our own player's hands (game/side.cpp, read only) |
| XWeapon.bIsInTheProcessOfFiring, bHasBegunReloading / bFiringMeleeAttack | word at +0x3F4 / +0x3F8 | bools | actions sent (read only) |
| XWeapon.AmmoCount / TraceShotEndLocation / ThirdPersonModelDefinitionArchetype / LastFiredTime | +0x7C4 / +0xD50 (16 B: XFloatingPosition) / +0xDA8 / +0xE2C | int / struct / object / float | a shot and where it ended; the model the stand-in's gun is made from |
| XWeaponDedicatedMelee.MeleeState | +0xF9C | byte | a swing |
| XWeaponModel.OwnerAnimSets / OwnerAnimationStates / Mesh / AttachmentSocket / MuzzleSocketName / MuzzleFlashPrimary | +0x1FC / +0x208 / +0x1AAC / +0x1AB0 / +0x1ABC / +0x1C20 | TArray / struct / component / FName / FName / struct | the gun's mesh, where it is held, its muzzle and flash, the holder's clip sets |
| XWeaponModelThirdPerson.EquippedSocket | +0x1F98 | FName | the hand socket, tried first |
| SkeletalMesh.Sockets; SkeletalMeshSocket.SocketName / BoneName / RelativeLocation / RelativeRotation | +0xF0; +0x28 / +0x30 / +0x38 / +0x44 | TArray of objects; FName / FName / FVector / FRotator | finding the hand and the muzzle on a mesh (game/puppet.cpp) |
| AnimSet.TrackBoneNames / Sequences; MorphemeAnimSet.RigID | +0x2C / +0x38; +0x2A0 | TArray / TArray; int | the rig check before a clip set is used on the stand-in |
| XPlayerController.CurrentCharacterDefinition → XCharacterDefinition.Money | +0x4B4 (4 B, a native pointer) → by name in the script struct `XCore.XItemSupport.XCharacterDefinition` | pointer → int | the wallet: read, and written when the other player's income is added (game thread) |
| XPlayerController.bIsUsingButtonUseTarget / ButtonUseTarget | word at +0x69C / +0x177C (8 B interface) | bool / interface | the lobby: what the player is using (the arena painting) |
| XGameInfoMenu.MenuUtilityScreenInstance / bHasStartedIntroMatinee, bPressStartScreenComplete | +0x6EC / word at +0x6F0 | object / bools | is the main menu up (the lobby panel) |
| XMenuLevelUtilityScreen.FrontEndMatineeState; XMainMenu.MainMenuState | +0x1F8; +0x218 | bytes (enums) | logged only, to learn the menu's states |
| Functions by name: XPlayerController.StartUsingButtonUseTarget / StopUsingButtonUseTarget, Engine.EmitterSpawnable.SetTemplate, and eight Use functions of the controller watched by event hooks | by name | script functions | following the host through a painting, the muzzle flash, the joiner's painting lock |

Player classes in CitC: controller `XPlayerControllerSPChallenge`, pawn `XHuman > XHumanoid > XPawn > Pawn > Actor`.
Maps: main menu `XEntry_P`, Clash in the Clouds `DLCA_Master_P` (the hub AND every arena: arenas stream in as `DLCA_ZEP_*` levels under the same persistent map, seen in the two-PC run of 2026-12-12; leaving an arena is a full reload through `XEntry_P`).

### CL 29795 firing failure (diagnostic only)
The 2026-12-11 off-target AV (+0x771517, caller +0x77BDD3) led to the
distance test and helper +0x6ADF10. ClassDump names +0x218 Pawn.Controller,
+0x3158 KynapseHandle and +0x48 KynapseHandle.KynapsePointer. live.py
confirmed a null native pointer on the spawned controllerless XHuman only.
The helper's fallback can return 0x1A8 for that case, exactly the invalid
read recorded by the logger. No runtime code uses these addresses.
