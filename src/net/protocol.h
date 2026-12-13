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
inline constexpr uint16_t kVersion = 8;          // bump on ANY wire change (3: Phase 5 combat, 4: enemy targets,
                                                 // 5: client-owned enemies, velocities, player events,
                                                 // 6: restart request, enemy list reset,
                                                 // 7: enemy gait, section and crouch; the game's own
                                                 //    wave counter, both ways,
                                                 // 8: what the players do (Action), money, place, lobby)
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
};
inline constexpr uint8_t kLastType = 16;
inline constexpr Type kFirstSideType = Type::Action;

// Both sides send Hello on connect; each side validates the other's.
struct Hello {
  uint16_t version = kVersion;
  std::string mod_version;
  std::string exe_hash;  // SHA-256 hex of the peer's BioShockInfinite.exe
};

struct Reject {
  std::string reason;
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
};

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
  uint8_t flags = 0;  // kEnemyCrouched only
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
enum class LobbyKind : uint8_t {
  Going = 1,  // host -> joiner: the host went (or is) in `arena` through `target`, used from `loc`
  Ask = 2,    // joiner -> host: the joiner's player tried `target` (the way to `arena`)
};
inline constexpr uint8_t kLastLobbyKind = 2;
struct Lobby {
  LobbyKind kind = LobbyKind::Going;
  std::string arena;   // short arena name from its level packages, e.g. "ZEP"
  std::string target;  // full path of the painting's actor (the same on both PCs: it is part of the level)
  int8_t section = -1; // floating section of `loc`
  float loc[3] = {};   // where the player stood when using it
  int32_t pitch = 0, yaw = 0;  // where it looked (UE units)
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
