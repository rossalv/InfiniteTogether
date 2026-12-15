#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// Wire format (Phase 3). Little-endian, explicitly serialized field by field: never memcpy a
// struct onto the wire. Every packet: u32 magic 'ITCO', u8 type, then the body.
// Strings: u8 length + bytes (max kMaxStr, no terminator).
namespace it::net::proto {

inline constexpr uint32_t kMagic = 0x4F435449;  // "ITCO"
inline constexpr uint16_t kVersion = 11;         // bump on ANY wire change (3: Phase 5 combat, 4: enemy targets,
                                                 // 5: client-owned enemies, velocities, player events,
                                                 // 6: restart request, enemy list reset,
                                                 // 7: enemy gait, section and crouch; the game's own
                                                 //    wave counter, both ways,
                                                 // 8: what the players do (Action), money, place, lobby,
                                                 // 9: a link that can be picked up again (Link, Roster),
                                                 //    how a player and an enemy move (rails, air), who
                                                 //    spawned an enemy and whose side it is on, Elizabeth),
                                                 // 10: the lobby's Play (both players into Clash in the
                                                 //    Clouds from the main menu) and the armory's ready-up
                                                 //    (Lobby Start, WaveReady, Lobby.wave),
                                                 // 11: possession on the joiner's game (EnemyAct),
                                                 //    turrets and gun balloons (Turret), where on a
                                                 //    skyline (State.rail*)
inline constexpr size_t kMaxStr = 96;

// ENet channels.
inline constexpr uint8_t kChanReliable = 0;  // Hello, Reject, combat events (reliable, ordered)
inline constexpr uint8_t kChanState = 1;     // State (unreliable, sequenced)
inline constexpr uint8_t kChanEnemies = 2;   // EnemyStates, Fire (unreliable, sequenced)
inline constexpr uint8_t kChannels = 3;

enum class Type : uint8_t {
  Hello = 1,
  Reject = 2,
  State = 3,
  // Phase 5 combat (protocol 3). The host's game owns every enemy; see PLAN.md "Phase 5 design".
  EnemySpawn = 4,   // host -> client, reliable
  EnemyStates = 5,  // host -> client, unreliable, ~20 Hz
  EnemyDeath = 6,   // host -> client, reliable
  WaveState = 7,    // reliable; host -> client, and (protocol 7) client -> host with only the
                    // game's own counter filled in
  Fire = 8,         // client -> host, unreliable (cosmetic)
  Hit = 9,          // client -> host, reliable
  // Phase 6 (protocol 5).
  OwnedStates = 10,  // client -> host, unreliable, ~20 Hz: enemies the client owns (runs their AI)
  PlayerEvent = 11,  // both ways, reliable: death, respawn, wave restart
  // Protocol 8, both ways. These three are about the PLAYERS, not the enemies: the network
  // layer hands them out separately (net::TakeSide), so combat's message loops never see them.
  Action = 12,  // what the sender's player does with its weapons (shown on the stand-in)
  Money = 13,   // reliable: what the sender's wallet gained or spent
  Place = 14,   // reliable: which part of the game the sender is in (hub, an arena)
  Lobby = 15,   // reliable: going to an arena together (game/lobby.h)
  Player = 16,  // reliable: the sender's player in the lobby: its name, and whether it is ready
  // Protocol 9.
  Link = 17,       // reliable, sent BEFORE Hello: which host run this is / which one the joiner was in
                   // last. Read by the network layer only (a rejoin continues the session).
  Roster = 18,     // host -> client, reliable: every enemy id alive on the host, sent when a session
                   // starts or is picked up again. A combat message (net::TakeGame).
  Companion = 19,  // unreliable: where the sender's Elizabeth is and what she does (game/liz.h)
  Toss = 20,       // reliable: Elizabeth threw the sender's player something (game/liz.h)
  // Protocol 11.
  EnemyAct = 21,   // client -> host, reliable: the client's player possessed (or let go of) its copy
                   // of a host enemy. A combat message (net::TakeGame).
  Turret = 22,     // reliable, both ways: what the sender's side did to a turret or gun balloon
                   // (game/turrets.h). Read by net::TakeWorld.
};
inline constexpr uint8_t kLastType = 22;
inline constexpr Type kFirstSideType = Type::Action;
// Which reader a received message is queued for (net::TakeGame / TakeSide / TakeCompanion).
// Hello, Reject, State and Link never reach a queue: the network layer reads them itself.
enum class Queue : uint8_t { None, Combat, Side, Companion, World };
inline constexpr Queue QueueOf(Type t) {
  switch (t) {
    case Type::Hello:
    case Type::Reject:
    case Type::State:
    case Type::Link: return Queue::None;
    case Type::Action:
    case Type::Money:
    case Type::Place:
    case Type::Lobby:
    case Type::Player: return Queue::Side;
    case Type::Companion:
    case Type::Toss: return Queue::Companion;
    case Type::Turret: return Queue::World;
    default: return Queue::Combat;
  }
}

// Both sides send Hello on connect; each side validates the other's.
struct Hello {
  uint16_t version = kVersion;
  std::string mod_version;
  std::string exe_hash;  // SHA-256 hex of the peer's BioShockInfinite.exe
};

struct Reject {
  std::string reason;
};

// Protocol 9: picking a dropped link up again. The host draws a random id (never 0) each time
// it starts hosting and sends it; the joiner sends the id of the host run it was last connected
// to (0 = none). When the two match, this connection continues that session: both sides kept
// what they knew about the fight (game/resume.h) instead of starting over. Sent before Hello on
// the same reliable channel, so it is known when Hello makes the session.
struct Link {
  uint32_t link = 0;
};

// The sender's local player, ~20 Hz.
struct State {
  uint32_t seq = 0;
  bool has_pawn = false;
  std::string map;   // outermost package of the player controller, e.g. "DLCA_Master_P"
  std::string base;  // name of the actor the pawn stands on; "" = none/world
  int32_t section = -1;  // Actor.XFloatingSectionIndex of the pawn; loc is in that space
  // Sender's clock (net::NowMs) when loc/rot were read. The receiver interpolates on this
  // timeline, so uneven packet arrival does not show as uneven movement.
  uint32_t time_ms = 0;
  float loc[3] = {};
  int32_t rot[3] = {};  // pitch, yaw, roll in UE units (65536 = 360 deg)
  float health = 0, health_max = 0;
  // Protocol 9: how the pawn moves, for the stand-in's pose (game/rails.h). `physics` is the
  // pawn's Actor.Physics as read (255 = not read); `move` is the sender's own judgement.
  uint8_t physics = 255;
  uint8_t move = 0;  // kMove*
  // Protocol 11: where on a skyline, while kMoveRail (game/rails.h, RailTrack). `rail` is the
  // full path of the rail piece ridden (XPawn.CurrentPathInfo.CurrentPosition.Node, an
  // XTBarSplineLoftNode placed in the level, so the same in both games); "" = not on one, or not
  // read, and then nothing below is on the wire.
  std::string rail;
  float rail_dist = 0;       // CurrentPosition.SplineDistance: how far along that piece
  float rail_speed = 0;      // CurrentPathInfo.Speed
  int8_t rail_section = -1;  // CurrentPosition.PositionOnSpline.SectionIndex
  float rail_point[3] = {};  // CurrentPosition.PositionOnSpline.LocalVector: the point on the rail
};
inline constexpr uint8_t kMoveRail = 1;     // hangs from a skyline (riding it or stopped on it)
inline constexpr uint8_t kMoveCrouched = 2; // Pawn.bIsCrouched
inline constexpr uint8_t kMoveAir = 4;      // jumping or falling (PHYS_Falling), not on a rail
inline constexpr uint8_t kMoveHook = 8;     // hangs from a freight hook (not moving along a rail)
inline constexpr uint8_t kMoveKnownFlags = 15;

// ---- Phase 5 combat ---------------------------------------------------------------------
// A host enemy, named by a net id the host assigns per pawn (never reused within a map).
struct EnemySpawn {
  uint16_t id = 0;
  std::string archetype;  // full path of the pawn's ObjectArchetype (pairs it with a client pawn)
  uint16_t order = 0;     // n-th enemy of this archetype the host has seen on this map
  int32_t section = -1;
  float loc[3] = {};
  int32_t yaw = 0;
  float health_max = 0;
  // Protocol 9: what made it, read from the pawn's own XPawn.SpawnInfo (NameOfSpawner,
  // ContainingLevelName). Placed spawners have the same names on both PCs, so (level, spawner,
  // rank) names the same enemy in both games whatever else spawned around it; "" = not read
  // (the pairing then goes by archetype and order as before).
  std::string spawner;
  std::string level;
  uint16_t rank = 0;      // n-th enemy of this spawner the host has seen on this map
  uint8_t faction = 255;  // its FactionID when first seen (255 = not read)
};

// How an enemy walks on the PC that runs its AI (protocol 7), so the other PC's copy can start,
// stop and walk backward at the same moments (game/steer.h). All zero = nothing could be read
// (or a peer that does not send it, like tools/fakepeer --no-gait): the receiver then goes
// by the speed alone.
struct Gait {
  uint8_t flags = 0;   // kGait*
  uint8_t pedal = 0;   // low nibble DesiredPedalType, high nibble ActualPedalType
  uint8_t move = 0;    // low nibble DesiredMovementType, high nibble OverrideDesiredMovementType
  uint8_t intent = 0;  // DesiredMovementIntention
};
inline constexpr uint8_t kGaitAccel = 1;     // Actor.Acceleration was read: kGaitBraking is meaningful
inline constexpr uint8_t kGaitBraking = 2;   // its Acceleration is zero: it is not walking (stopping,
                                             // standing, or carried by an animation)
inline constexpr uint8_t kGaitModel = 4;     // pedal/move/intent and the three bits below were read
                                             // from its movement model (XAIMovementModel)
inline constexpr uint8_t kGaitArrived = 8;   // HasArrived
inline constexpr uint8_t kGaitManage = 16;   // bManageSmartCombatTrackPedalMoveType
inline constexpr uint8_t kGaitOverride = 32; // IsOverridingDesiredMovementType
inline constexpr uint8_t kGaitKnownFlags = 63;

struct EnemyEntry {
  uint16_t id = 0;
  float loc[3] = {};
  int32_t yaw = 0;
  float vel[3] = {};  // Actor.Velocity (protocol 5): lets a frozen copy play its move animation
  float health = 0, shield = 0;
  uint8_t flags = 0;          // kEnemyAlive | ...
  uint32_t last_hit_seq = 0;  // newest Hit from the client the host has applied to this enemy
  // Protocol 7.
  Gait gait;
  int8_t section = -1;  // Actor.XFloatingSectionIndex (loc is in that space); -1 = not read
};
inline constexpr int8_t kMaxSection = 127;
inline constexpr uint8_t kEnemyAlive = 1;
// The host has given this enemy to the client player (Phase 6). Protocol 5 ("ownership flip"):
// the client OWNS it: the client's copy runs its own AI (fights the client) and the client
// sends its position back (OwnedStates); the host freezes its own pawn, blocks its weapon and
// moves it to the client's reported position. Health and death stay the host's. Chosen by the
// host (game/assign.h).
inline constexpr uint8_t kEnemyTargetsClient = 2;
// Protocol 7: Pawn.bIsCrouched on the sender. Its collision cylinder is shorter then and its
// location (the cylinder's centre) lower: a copy that stands is raised by the difference.
inline constexpr uint8_t kEnemyCrouched = 4;
// Protocol 9: it rides a skyline or is carried through the air on the PC that runs it (not
// walking, not falling free). Its copy is only placed, never steered or left to walk, and it
// does not change hands until it is down again (a copy let go in mid-air would fall).
inline constexpr uint8_t kEnemyRiding = 8;
// Protocol 9: it is on the players' side right now (under Possession, or an ally a tear
// brought). It is not handed over, and its copy stays held and silent.
inline constexpr uint8_t kEnemyFriendly = 16;
inline constexpr uint8_t kEnemyKnownFlags = 31;
inline constexpr uint8_t kOwnedKnownFlags = kEnemyCrouched | kEnemyRiding;
inline constexpr size_t kMaxEnemiesPerPacket = 24;  // 24 * 48 B + header < 1200 (MTU)
// One entry on the wire (checked against the encoder in protocol.cpp).
inline constexpr size_t kEnemyEntryWireBytes = 48, kOwnedEntryWireBytes = 36;

struct EnemyStates {
  uint32_t time_ms = 0;  // host clock when sampled (for interpolation, like State)
  std::vector<EnemyEntry> enemies;  // at most kMaxEnemiesPerPacket; more = several packets
};

struct EnemyDeath {
  uint16_t id = 0;
  uint8_t killer = 0;  // 0 host player, 1 client player, 2 other (AI, world)
  std::string damage_type;
};

struct WaveState {
  std::string arena;  // e.g. "DLCA_BW"
  // The host's wave as the mod counts it from the enemies it sees (0 from a client).
  int32_t wave = 0;
  uint8_t phase = 0;  // 0 none (hub), 1 fighting, 2 cleared
  int32_t enemies_left = 0;
  // Protocol 7: the game's own counter on the sender's player controller
  // (XPlayerControllerSPChallenge). game_known false: not read (not in an arena).
  bool game_known = false;
  bool game_active = false;  // bWaveIsActive
  int32_t game_wave = 0;     // CurrentWaveNumber
  int32_t game_waves = 0;    // MaxWaveNumber
  int32_t game_left = 0;     // NumberOfEnemiesLeft
};

struct Fire {
  uint32_t time_ms = 0;
  std::string weapon;  // weapon class or archetype name
  uint8_t mode = 0;
};

// The client's own game damaged its copy of host enemy `id`; the host applies it.
struct Hit {
  uint32_t seq = 0;  // increases with every Hit the client sends
  uint16_t id = 0;
  float health_damage = 0, shield_damage = 0;
  uint8_t flags = 0;  // bit 0: the client saw it kill the enemy
};

// ---- Phase 6 (protocol 5) -----------------------------------------------------------------
// The client's copies of the enemies it owns (kEnemyTargetsClient), as its own game moves them.
struct OwnedEntry {
  uint16_t id = 0;  // the host's net id
  float loc[3] = {};
  int32_t yaw = 0;
  float vel[3] = {};
  // Protocol 7 (as in EnemyEntry).
  uint8_t flags = 0;  // kOwnedKnownFlags: kEnemyCrouched, kEnemyRiding
  Gait gait;
  int8_t section = -1;
};
struct OwnedStates {
  uint32_t time_ms = 0;  // client clock when sampled
  std::vector<OwnedEntry> enemies;  // at most kMaxEnemiesPerPacket
};

enum class PlayerEventKind : uint8_t {
  Died = 1,         // the sender's player died
  Respawned = 2,    // the sender's player is alive again
  // Either side (protocol 6; host only before): the sender's arena was reset (its enemies all
  // vanished at once without dying, e.g. "restart at wave 1"). The other side should restart
  // too; it is told so on screen (and may follow automatically, [Combat] FollowRestarts).
  WaveRestart = 3,
  // Protocol 6, either side: the sender's player pressed "Restart the arena on both PCs". The
  // sender restarts now; the receiver restarts too (unless [Combat] AutoRestart=0).
  RestartRequest = 4,
  // Protocol 6, host -> client: the host dropped its enemy list (new map, its own restart
  // following the other side's, a long gap). Drop every copy; the live ones are announced again
  // right after. Not a restart.
  EnemiesReset = 5,
};
inline constexpr uint8_t kLastPlayerEventKind = 5;
struct PlayerEvent {
  PlayerEventKind kind = PlayerEventKind::Died;
  int32_t wave = 0;   // the sender's current wave (0 = unknown / hub)
  std::string map;    // the sender's map, e.g. "DLCA_Master_P"
};

// Protocol 9, host -> client: every enemy alive on the host right now. Sent when a session
// starts and when a dropped link is picked up again, before the enemies are announced again:
// a copy the client still holds whose id is not listed died while the link was down. More than
// kMaxRosterIds: several messages, the last one flagged.
inline constexpr size_t kMaxRosterIds = 250;
inline constexpr uint8_t kRosterLast = 1;   // the list is complete with this message
inline constexpr uint8_t kRosterKnownFlags = 1;
struct Roster {
  uint8_t flags = kRosterLast;
  // How often the host has dropped its whole enemy list on this map (a restart, a new map)
  // instead of seeing its enemies die. The same number as in the client's last roster: an id
  // that is missing died. Another number: the list was replaced, nothing here died.
  uint16_t epoch = 0;
  std::vector<uint16_t> ids;  // at most kMaxRosterIds
};

// ---- Protocol 11: possession on the joiner's game ----------------------------------------------
// The host's enemies are copies on the joiner's game. When the joiner's player possesses its copy
// (the Possession vigor), the copy fights for the players in that game only: the joiner says so,
// and the host's game makes its own pawn of that enemy follow the copy (game/combat.cpp).
enum class EnemyActKind : uint8_t {
  Possessed = 1,  // the sender's copy of `id` is on the players' side now; the sender runs it
  Released = 2,   // it is an enemy again (or died): the host takes it back
};
inline constexpr uint8_t kLastEnemyActKind = 2;
struct EnemyAct {
  EnemyActKind kind = EnemyActKind::Possessed;
  uint16_t id = 0;       // the host's net id (never 0)
  uint32_t time_ms = 0;  // sender's clock
};

// ---- Protocol 11: turrets and gun balloons -------------------------------------------------------
// Placed turrets (XTurret actors: the gun balloons and the sandbag guns) are not pawns: each game
// runs its own, and each fires at its own player only. Each side tells the other what its side
// did to each one (game/turrets.h): the damage its player (and its player's allies) did, whether
// it is destroyed there, and whether it fights for the players there (possessed or hacked).
inline constexpr uint8_t kTurretDead = 1;  // destroyed in the sender's game
inline constexpr uint8_t kTurretAlly = 2;  // on the players' side in the sender's game
inline constexpr uint8_t kTurretGone = 4;  // the sender's game does not have it (now): forget it
inline constexpr uint8_t kTurretKnownFlags = 7;
struct Turret {
  std::string path;   // full path of the placed XTurret actor (the same in both games)
  uint32_t life = 0;  // the sender's instance: a new number each time the sender sees a new one
  float damage = 0;   // all the health the sender's side took off this instance so far (>= 0)
  float health = 0, health_max = 0;  // the sender's reading (health_max 0 = not read)
  uint8_t flags = 0;  // kTurret*
};
std::vector<uint8_t> Encode(const EnemyAct& m);
std::vector<uint8_t> Encode(const Turret& m);
bool Decode(const uint8_t* data, size_t size, EnemyAct& out);
bool Decode(const uint8_t* data, size_t size, Turret& out);

// ---- Protocol 8: the players ----------------------------------------------------------------
// What the sender's own player does with what it holds. The sender reads it from its game
// (game/actions.h); the receiver shows it on that player's stand-in. Nothing here changes
// either game's rules: it is for the eyes only.
enum class ActionKind : uint8_t {
  Equip = 1,   // reliable: `weapon` is now in `hand` ("" = that hand is empty). Sent on every
               // change and again for each hand when a session starts.
  Fire = 2,    // unreliable: one shot of the gun in the right hand
  Reload = 3,  // reliable: a reload began
  Melee = 4,   // reliable: a melee swing began
  Vigor = 5,   // reliable: the vigor in the left hand was cast
};
inline constexpr uint8_t kLastActionKind = 5;
inline constexpr uint8_t kHandRight = 0, kHandLeft = 1, kHandMelee = 2, kLastHand = 2;
inline constexpr uint8_t kActionHasEnd = 1;  // `end`/`section` say where the shot ended
inline constexpr uint8_t kActionKnownFlags = 1;
struct Action {
  ActionKind kind = ActionKind::Fire;
  uint8_t hand = kHandRight;
  uint8_t flags = 0;
  uint32_t time_ms = 0;  // sender's clock (net::NowMs)
  std::string weapon;    // full path of the weapon's archetype, e.g. "PreCoalescedItemAssets.PistolFounder"
  int8_t section = -1;   // floating section `end` is in
  float end[3] = {};     // Fire with kActionHasEnd: where the shot's trace ended
};

// The sender's wallet (Silver Eagles) changed by its own game: a pick-up, a reward, a
// purchase. Changes the mod itself made (mirroring the other player's income) are never
// reported. game/money.h decides what the receiver does with it.
inline constexpr uint8_t kMoneySeparate = 0, kMoneySharedIncome = 1, kLastMoneyMode = 1;
struct Money {
  uint32_t seq = 0;     // increases with every Money the sender sends
  uint8_t mode = 0;     // kMoney*: the sender's setting. The host's setting rules the session.
  int32_t delta = 0;    // + gained, - spent; 0 = only announcing the mode and the balance
  int32_t balance = 0;  // the sender's wallet after it (-1 = could not be read)
};

// Which part of the game the sender's player is in. The hub and every arena are one map
// (State.map is the same everywhere), so this is what tells them apart.
enum class PlaceKind : uint8_t { Unknown = 0, Menu = 1, Hub = 2, Arena = 3, Loading = 4 };
inline constexpr uint8_t kLastPlaceKind = 4;
struct Place {
  PlaceKind kind = PlaceKind::Unknown;
  std::string arena;  // Arena: its short name from its level packages, e.g. "ZEP" (DLCA_ZEP_Game)
  int32_t wave = 0;   // the game's own wave number there (0 = none yet)
};

// Going to an arena together (game/lobby.h). The host leads: when its player takes an arena's
// painting, it tells the joiner which actor that was and where it stood, and the joiner's mod
// takes the same painting from the same spot. The joiner cannot lead: its own use of a
// painting is stopped and turned into an Ask.
//
// Protocol 10 (game/ready.h): the host's Play in the lobby panel takes both players from the main
// menu into Clash in the Clouds (Start), and in an arena's armory the next wave starts once both
// players have used the armory door (WaveReady).
enum class LobbyKind : uint8_t {
  Going = 1,      // host -> joiner: the host went (or is) in `arena` through `target`, used from `loc`
  Ask = 2,        // joiner -> host: the joiner's player tried `target` (the way to `arena`)
  Start = 3,      // host -> joiner: the host pressed Play; its game starts Clash in the Clouds now
  WaveReady = 4,  // both ways: the sender's player used the armory door of `arena` with its game's wave
                  // counter at `wave` (0 = not, or no longer, ready). Sent whenever that changes.
};
inline constexpr uint8_t kLastLobbyKind = 4;
inline constexpr int32_t kMaxLobbyWave = 1000;
struct Lobby {
  LobbyKind kind = LobbyKind::Going;
  std::string arena;   // short arena name from its level packages, e.g. "ZEP"
  std::string target;  // full path of the painting's actor (the same on both PCs: it is part of the level)
  int8_t section = -1; // floating section of `loc`
  float loc[3] = {};   // where the player stood when using it
  int32_t pitch = 0, yaw = 0;  // where it looked (UE units)
  int32_t wave = 0;    // WaveReady: the sender's wave counter when it got ready (0..kMaxLobbyWave)
};

// The sender's player as the lobby shows it. The name is what that player typed into the mod's
// lobby panel ([Lobby] Name in the ini; empty = none given), never an account name.
inline constexpr size_t kMaxPlayerName = 20;
inline constexpr uint8_t kPlayerReady = 1;      // pressed Ready in the lobby panel
inline constexpr uint8_t kPlayerFlagsMask = 1;
struct Player {
  std::string name;
  uint8_t flags = 0;
};

// ---- Protocol 9: Elizabeth (game/liz.h) ------------------------------------------------------
// Each game has its own Elizabeth, and each one looks after her own player. What she does for
// one player is told to the other PC, so both games agree on it: where each one is (0.11.0 shows
// it; nothing is moved), and every stage of every throw.
inline constexpr uint8_t kCompanionThere = 1;    // the sender has an Elizabeth (else nothing below counts)
inline constexpr uint8_t kCompanionBusy = 2;     // she is in the middle of a throw or opening a tear
inline constexpr uint8_t kCompanionKnownFlags = 3;
struct Companion {
  uint32_t time_ms = 0;  // sender's clock (net::NowMs)
  uint8_t flags = 0;     // kCompanion*
  int8_t section = -1;   // floating section `loc` is in
  float loc[3] = {};
  int32_t yaw = 0;
  float vel[3] = {};
};

// What Elizabeth threw. The resource is what the catching player gained, as the game counted it.
enum class TossKind : uint8_t { Unknown = 0, Health = 1, Salts = 2, Ammo = 3, Money = 4 };
inline constexpr uint8_t kLastTossKind = 4;
enum class TossStage : uint8_t {
  Offered = 1,  // she holds it up ("catch!"): nothing gained yet
  Caught = 2,   // the sender's player took it: `amount` is what it gained
  Lost = 3,     // the offer ended without a catch
};
inline constexpr uint8_t kLastTossStage = 3;
struct Toss {
  uint32_t seq = 0;  // increases with every throw the sender reports (the stages of one throw share it)
  TossKind kind = TossKind::Unknown;
  TossStage stage = TossStage::Caught;
  int32_t amount = 0;    // Caught: what the player gained (health or salts points, rounds, coins)
  uint32_t time_ms = 0;  // sender's clock
};

std::vector<uint8_t> Encode(const Link& m);
std::vector<uint8_t> Encode(const Roster& m);
std::vector<uint8_t> Encode(const Companion& m);
std::vector<uint8_t> Encode(const Toss& m);
bool Decode(const uint8_t* data, size_t size, Link& out);
bool Decode(const uint8_t* data, size_t size, Roster& out);
bool Decode(const uint8_t* data, size_t size, Companion& out);
bool Decode(const uint8_t* data, size_t size, Toss& out);

std::vector<uint8_t> Encode(const Player& m);
bool Decode(const uint8_t* data, size_t size, Player& out);
std::vector<uint8_t> Encode(const Action& m);
std::vector<uint8_t> Encode(const Money& m);
std::vector<uint8_t> Encode(const Place& m);
std::vector<uint8_t> Encode(const Lobby& m);
bool Decode(const uint8_t* data, size_t size, Action& out);
bool Decode(const uint8_t* data, size_t size, Money& out);
bool Decode(const uint8_t* data, size_t size, Place& out);
bool Decode(const uint8_t* data, size_t size, Lobby& out);

std::vector<uint8_t> Encode(const OwnedStates& m);
std::vector<uint8_t> Encode(const PlayerEvent& m);
bool Decode(const uint8_t* data, size_t size, OwnedStates& out);
bool Decode(const uint8_t* data, size_t size, PlayerEvent& out);

std::vector<uint8_t> Encode(const EnemySpawn& m);
std::vector<uint8_t> Encode(const EnemyStates& m);
std::vector<uint8_t> Encode(const EnemyDeath& m);
std::vector<uint8_t> Encode(const WaveState& m);
std::vector<uint8_t> Encode(const Fire& m);
std::vector<uint8_t> Encode(const Hit& m);
bool Decode(const uint8_t* data, size_t size, EnemySpawn& out);
bool Decode(const uint8_t* data, size_t size, EnemyStates& out);
bool Decode(const uint8_t* data, size_t size, EnemyDeath& out);
bool Decode(const uint8_t* data, size_t size, WaveState& out);
bool Decode(const uint8_t* data, size_t size, Fire& out);
bool Decode(const uint8_t* data, size_t size, Hit& out);

std::vector<uint8_t> Encode(const Hello& m);
std::vector<uint8_t> Encode(const Reject& m);
std::vector<uint8_t> Encode(const State& m);

// Returns the type if the header is valid, else nullopt.
std::optional<Type> PeekType(const uint8_t* data, size_t size);
// Decoders return false on any malformed input (short, overlong string, non-finite float,
// trailing bytes). Strings are sanitized to printable ASCII.
bool Decode(const uint8_t* data, size_t size, Hello& out);
bool Decode(const uint8_t* data, size_t size, Reject& out);
bool Decode(const uint8_t* data, size_t size, State& out);

}  // namespace it::net::proto
