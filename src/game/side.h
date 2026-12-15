#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "game/actions.h"
#include "game/player.h"
#include "net/protocol.h"

// The players' own side of co-op (0.10.0, protocol 8), next to the enemies' (game/combat.h):
//   - what each player does with its weapons: read here, sent as Action messages, and kept
//     for the other player's stand-in to show (game/puppet.cpp);
//   - money: income shared between the two wallets (game/money.h);
//   - place: which part of the game each player is in.
// It reads net::TakeSide() and nobody else does. Tick runs on the sampler thread (guarded
// reads only); the one write, to our own wallet, runs on the game thread (gt::Post).
namespace it::game::side {

void Tick(const PlayerSnapshot& s);  // sampler thread, after combat::Tick

// ---- for the stand-in (any thread; the game thread reads these every frame) -----------------
uint32_t ShownVersion();      // changes whenever GetShown() would return something new
actions::Shown GetShown();    // what the other player holds and last did
bool ShowActions();           // [Puppet] ShowActions (default 1): gun in hand, flash, moves
void SetShowActions(bool on);
bool MuzzleFlash();           // [Puppet] MuzzleFlash (default 1; 0 in 0.12.0-0.12.1; ini only; docs/muzzle_flash.md)

// How to show a weapon the other player holds: read from the game's own third-person model of
// it (XWeapon.ThirdPersonModelDefinitionArchetype, an XWeaponModelThirdPerson). Resolved on
// the sampler thread; every pointer is a game object that must be re-validated before use.
struct Gear {
  std::string weapon;      // the weapon's archetype path (the key)
  bool ok = false;         // mesh and socket were found
  std::string why;         // if not
  uintptr_t model = 0;     // the third-person model archetype
  uintptr_t mesh = 0;      // its SkeletalMesh
  int32_t socket[2] = {};  // FName of the socket on the holder's body it goes into
  int32_t muzzle[2] = {};  // FName of the muzzle socket on `mesh` ({0,0} = none)
  uintptr_t flash = 0;     // ParticleSystem of its muzzle flash (0 = none found)
  uint8_t flash_group = 0; // the effect pool group it plays in (XEffectParticle.ParticleSystemGroup)
  // Body clips for whoever holds it (FName indices, -1 = none found) and the set each is in.
  // Only sets made for the same rig as the stand-in's body are listed (see SameRig in side.cpp).
  std::vector<uintptr_t> owner_sets;
  int32_t clip_fire = -1, clip_reload = -1, clip_cast = -1;
  uintptr_t set_fire = 0, set_reload = 0, set_cast = 0;
  // 0.13.0: XWeapon.WeaponType (XWeaponEnums.EWeaponType: 0 WT_Plasmid, 1 WT_OneHander,
  // 2 WT_LightTwoHander, 3 WT_HeavyTwoHander, 4 WT_UberTwoHander, ...); -1 = not read. The
  // stand-in's armed pose picks its aim clip by it (game/puppet.cpp, "armed pose").
  int weapon_type = -1;
};
// EWeaponType values used by the stand-in.
constexpr int kWeaponOneHander = 1;
constexpr int kWeaponLightTwoHander = 2;
constexpr int kWeaponUberTwoHander = 4;
// False while it is not resolved yet (the next Tick does it).
bool GetGear(const std::string& weapon, Gear& out);
// A melee swing has no third-person weapon: its clip comes from the game's male melee set.
struct MeleeClip {
  bool resolved = false;
  uintptr_t set = 0;  // the AnimSet (0 = not loaded)
  int32_t clip = -1;  // FName index
};
MeleeClip GetMeleeClip();
// 0.11.0: whether `clip` (an FName index) of `set` may play on the stand-in's body: the set is
// made for the same rig as the body's walking set, and the clip is one of its full-body (not
// additive) clips. False until this module has resolved its fields. Guarded reads only: any
// thread.
bool BodyClipUsable(uintptr_t set, int32_t clip);

// ---- money ----------------------------------------------------------------------------------
uint8_t MoneyMode();            // our own setting ([Money] Share), proto::kMoney*
void SetMoneyMode(uint8_t m);   // saved to the ini

// ---- lobby ----------------------------------------------------------------------------------
bool Follow();              // [Lobby] Follow (default 1): as the joiner, take the painting the host took
void SetFollow(bool on);
bool LockPaintings();       // [Lobby] LockPaintings (default 1): as the joiner, known paintings only ask the host
void SetLockPaintings(bool on);

// The mod's lobby panel at the main menu (ui/overlay.cpp): each player's name and Ready.
std::string PlayerName();                      // ours, as typed ([Lobby] Name; "" = none)
void SetPlayerName(const std::string& name);   // printable ASCII, at most proto::kMaxPlayerName; saved
void SetReady(bool ready);                     // ours; the other PC is told
bool LobbyPanel();          // [Lobby] Panel (default 1): the panel opens by itself at the main menu
void SetLobbyPanel(bool on);

// 0.12.0 (game/ready.h). Any thread; the sampler thread acts on the next tick and says what it did
// in Status::play.
void Play();      // the host: both games start Clash in the Clouds (both players Ready, both at the menu)
void GoToHost();  // the joiner: the host is in Clash in the Clouds already; start it here too
bool WaveReady();  // [Lobby] WaveReady (default 1): in an arena's armory the next wave waits for both
void SetWaveReady(bool on);

struct Status {
  // The lobby's players.
  std::string own_name, other_name;
  bool own_ready = false, other_ready = false;
  bool other_player_known = false;  // the other PC has told its name and Ready
  bool menu_up = false;             // we are at the main menu itself (past the start screen, not on a load)
  net::proto::PlaceKind own_kind = net::proto::PlaceKind::Unknown, other_kind = net::proto::PlaceKind::Unknown;
  // Actions.
  bool sampling = false;         // our own weapons are being read
  std::string own[3];            // what we hold, short names
  uint32_t sent_fires = 0, sent_other = 0;
  std::string other[3];          // what the other player holds, short names
  std::string other_doing;       // "firing", "reloading", ... or ""
  uint32_t recv_actions = 0;
  // Money.
  bool wallet_known = false;
  int32_t wallet = 0;
  int32_t other_wallet = -1;     // as last reported (-1 = unknown)
  uint8_t mode = 0;              // the setting that rules this session
  bool mode_from_host = false;   // we are the client and the host's setting differs from ours
  int64_t mirrored = 0, matched = 0, refused = 0, own_gained = 0;
  int32_t last_added = 0;        // the newest amount added to our wallet
  uint32_t last_added_age_ms = 0;
  // Place.
  std::string own_place, other_place;  // "hub", "arena DLCA_ZEP_Game, wave 3", ...
  std::string notice;                  // e.g. the other player went into an arena
  std::string follow;                  // what following the host is doing, or why it stopped
  uint64_t notice_tick = 0, follow_tick = 0;  // GetTickCount64() when each was set
  int paintings_known = 0;
  std::string paintings;               // the arenas whose painting this PC knows, e.g. "ZEP, BW"
  bool connected = false, hosting = false;
  std::string last;                    // newest outcome worth showing
  // 0.12.0: Play.
  bool walking = false;                // the game is being taken from the main menu into Clash in the Clouds
  bool walk_available = true;          // the mod found the game's menu functions (or has not looked yet)
  std::string play;                    // what Play did, or why it could not ("" = nothing yet)
  uint64_t play_tick = 0;              // GetTickCount64() when it was set
  std::string play_blocked;            // the host's Play: "" = it can be pressed, else what it waits for
  bool can_go_to_host = false;         // the joiner's "Go to the host"
  // 0.12.0: the armory ready-up. 0 nothing to say, 1 we are ready and wait for the other player,
  // 2 the other player is ready and we are not, 3 both are ready: the next wave starts.
  bool armory_on = false;
  int armory = 0;
};
Status GetStatus();

}  // namespace it::game::side
