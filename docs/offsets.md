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

## UProperty
| Field | Offset |
|---|---|
| ArrayDim | +0x2C |
| ElementSize | +0x30 |
| PropertyFlags (low) | +0x34 |
| Offset | +0x48 |
| UBoolProperty bitmask | +0x58 |

## Gameplay fields found by reflection
| Field | Offset | Type | Notes |
|---|---|---|---|
| Actor.XPrivateLocalLocation | +0x44 | FVector | **No script-visible `Location` in Infinite.** "Local" probably means relative to a floating section (`bPhysicsIsAffectedByFloating`, `OnJoinFloatingSection`) |
| Actor.XPrivateLocalRotation | +0x50 | FRotator | Pawn pitch stays 0; view pitch is on the controller |
| Controller.Pawn | +0x1FC | ObjectProperty | |
| Pawn.Health | +0x2AC | FloatProperty | Stock field; the player uses XHealth below |
| XPawn: XHealth / XHealthMax / XShield / XShieldMax | (see ClassDump.txt) | float | 1600/1600 and 0/0 in the CitC hub |

Player classes in CitC: controller `XPlayerControllerSPChallenge`, pawn `XHuman > XHumanoid > XPawn > Pawn > Actor`.
Maps: main menu `XEntry_P`, Clash in the Clouds `DLCA_Master_P`.
