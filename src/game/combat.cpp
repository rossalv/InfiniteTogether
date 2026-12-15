#include "game/combat.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "core/crash.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/safe_read.h"
#include "game/arena.h"
#include "game/assign.h"
#include "game/call.h"
#include "game/devcmd.h"
#include "game/foe.h"
#include "game/gait.h"
#include "game/game_thread.h"
#include "game/gate.h"
#include "game/ident.h"
#include "game/interp.h"
#include "game/killers.h"
#include "game/rails.h"
#include "game/kismet.h"
#include "game/resume.h"
#include "game/sections.h"
#include "game/steer.h"
#include "net/net.h"
#include "ue/layout.h"
#include "ue/mem.h"
#include "ue/names.h"
#include "ue/objects.h"
#include "ue/reflection.h"

namespace it::game::combat {
namespace {

namespace obj = ue::objects;
namespace proto = net::proto;
using ue::reflection::Prop;

// ---- identity -----------------------------------------------------------------------------
// A pawn we hold: pointer + GObjects index + FName + class, all re-checked before each use
// (a destroyed pawn's address can be reused by a new one, see PLAN.md Q8; game/ident.h).
using ident::Capture;
using ident::Ref;
using ident::SameRef;

// ---- reflection (resolved once, sampler thread) ---------------------------------------------
struct Resolved {
  bool ok = false;
  uintptr_t xpawn = 0, ai_ctrl = 0, liz_ctrl = 0, game_info = 0, actor = 0;
  Prop controller, health, health_max, shield, loc, rot, archetype, delete_me;
  uint32_t delete_mask = 0;
  Prop instigator;                            // Actor.Instigator (who fires a weapon)
  Prop velocity;                              // Actor.Velocity (optional: copy animation)
  Prop last_damager;                          // XPawn.LastDamager (optional: the damage log)
  Prop hit_info;                              // XPawn.LastTakeHitInfo (optional: the damage log)
  const call::Function* freeze = nullptr;     // XPawn.FreezePawn(bEnabled)
  const call::Function* set_loc = nullptr;    // Actor.XSetFloatingLocationAndMoveActor
  const call::Function* set_rot = nullptr;    // Actor.XSetFloatingRotationAndMoveActor
  int fire_name = -1;                         // FName "StandardFire"
  const call::Function* killed_by = nullptr;  // XPawn.XKilledBy(EventInstigator)
  const call::Function* killed = nullptr;     // XGameInfo.Killed (event we watch)
  int killed_name = -1;
  int killed_killer = -1, killed_pawn = -1;  // parameter offsets in XGameInfo.Killed
  // 0.11.0 (all optional, game/foe.h): what spawned a pawn, and whose side it is on.
  uintptr_t ctrl_cls = 0;                     // Engine.Controller
  int spawn_name = -1, spawn_level = -1;      // XPawn.SpawnInfo.NameOfSpawner / .ContainingLevelName
  Prop owner;                                 // Actor.Owner (the spawner, when SpawnInfo says nothing)
  Prop faction, mes_faction;                  // XPawn.Faction / MesmerizedFaction (NameProperty)
  Prop faction_id, mes_id;                    // XPawn.FactionID / MesmerizedFactionID (ByteProperty)
  Prop mes_level;                             // XPawn.CurrentMesmerizedLevel (FloatProperty)
  Prop state_flags;                           // XPawn.PawnStateFlags (8 bytes; bit 55 = EPS_Suiciding)
  Prop physics, base;                         // Actor.Physics / Actor.Base (optional: skyline riders)
  Prop tbar_use;                              // XPawn.AITBarPathObjectUseStatus (ByteProperty, optional)
  std::vector<std::string> physics_names;     // Engine.Actor.EPhysics by value (empty = not read)
} r;

bool BoolMask(uintptr_t cls, const char* name, Prop& p, uint32_t& mask) {
  return ue::reflection::FindBool(cls, name, p, mask);
}

bool Resolve() {
  static int tries = 0;
  if (r.ok) return true;
  if (tries > 20) return false;
  ++tries;
  Resolved x;
  x.xpawn = obj::FindByPath("XCore.XPawn", "Class");
  x.ai_ctrl = obj::FindByPath("XCore.XAIController", "Class");
  x.liz_ctrl = obj::FindByPath("XCore.XAIElizabethController", "Class");
  x.game_info = obj::FindByPath("Engine.GameInfo", "Class");
  const uintptr_t object = obj::FindByPath("Core.Object", "Class");
  const uintptr_t actor = obj::FindByPath("Engine.Actor", "Class");
  x.actor = actor;
  namespace rf = ue::reflection;
  const bool props = x.xpawn && x.ai_ctrl && x.game_info && object && actor &&
                     rf::FindProp(x.xpawn, "Controller", x.controller) &&
                     rf::FindProp(x.xpawn, "XHealth", x.health) && x.health.type == "FloatProperty" &&
                     rf::FindProp(x.xpawn, "XHealthMax", x.health_max) &&
                     rf::FindProp(x.xpawn, "XShield", x.shield) && x.shield.type == "FloatProperty" &&
                     rf::FindProp(actor, "XPrivateLocalLocation", x.loc) &&
                     rf::FindProp(actor, "XPrivateLocalRotation", x.rot) &&
                     rf::FindProp(object, "ObjectArchetype", x.archetype);
  BoolMask(actor, "bDeleteMe", x.delete_me, x.delete_mask);  // optional
  rf::FindProp(actor, "Instigator", x.instigator);           // optional (client fire block)
  if (!rf::FindProp(actor, "Velocity", x.velocity) || x.velocity.type != "StructProperty") x.velocity = {};
  if (!rf::FindProp(x.xpawn, "LastDamager", x.last_damager) || x.last_damager.type != "ObjectProperty")
    x.last_damager = {};
  if (!rf::FindProp(x.xpawn, "LastTakeHitInfo", x.hit_info) || x.hit_info.type != "StructProperty" ||
      x.hit_info.elem_size < 8 || x.hit_info.elem_size > 128)
    x.hit_info = {};
  x.freeze = call::Describe("XCore.XPawn.FreezePawn");
  x.set_loc = call::Describe("Engine.Actor.XSetFloatingLocationAndMoveActor");
  x.set_rot = call::Describe("Engine.Actor.XSetFloatingRotationAndMoveActor");
  x.fire_name = ue::names::IndexOf("StandardFire");
  x.killed_by = call::Describe("XCore.XPawn.XKilledBy");
  x.killed = call::Describe("XCore.XGameInfo.Killed");
  if (x.killed) {
    if (const auto* p = x.killed->Find("Killer")) x.killed_killer = p->offset;
    if (const auto* p = x.killed->Find("KilledPawn")) x.killed_pawn = p->offset;
  }
  x.killed_name = ue::names::IndexOf("Killed");
  // 0.11.0: spawner and faction fields (docs/recon/classes_0.11.0.md); each one optional.
  x.ctrl_cls = obj::FindByPath("Engine.Controller", "Class");
  if (x.xpawn) {
    Prop info;
    if (rf::FindProp(x.xpawn, "SpawnInfo", info) && info.type == "StructProperty") {
      if (const uintptr_t st = rf::StructOf(info)) {
        Prop a, b;
        if (rf::FindProp(st, "NameOfSpawner", a) && a.type == "NameProperty") x.spawn_name = info.offset + a.offset;
        if (rf::FindProp(st, "ContainingLevelName", b) && b.type == "NameProperty") x.spawn_level = info.offset + b.offset;
      }
    }
    const auto typed = [&](const char* name, const char* type, Prop& p) {
      if (!rf::FindProp(x.xpawn, name, p) || p.type != type || p.offset <= 0) p = {};
    };
    typed("Faction", "NameProperty", x.faction);
    typed("MesmerizedFaction", "NameProperty", x.mes_faction);
    typed("FactionID", "ByteProperty", x.faction_id);
    typed("MesmerizedFactionID", "ByteProperty", x.mes_id);
    typed("CurrentMesmerizedLevel", "FloatProperty", x.mes_level);
    if (!rf::FindProp(x.xpawn, "PawnStateFlags", x.state_flags) || x.state_flags.elem_size != 8) x.state_flags = {};
    typed("AITBarPathObjectUseStatus", "ByteProperty", x.tbar_use);
  }
  if (actor && (!rf::FindProp(actor, "Owner", x.owner) || x.owner.type != "ObjectProperty")) x.owner = {};
  if (actor && (!rf::FindProp(actor, "Physics", x.physics) || x.physics.type != "ByteProperty")) x.physics = {};
  if (actor && (!rf::FindProp(actor, "Base", x.base) || x.base.type != "ObjectProperty")) x.base = {};
  if (const uintptr_t e = obj::FindByPath("Engine.Actor.EPhysics", "Enum")) {  // UEnum.Names, docs/offsets.md
    ue::TArrayRaw names{};
    if (core::SafeRead(e + 0x2C, names) && names.data && names.num && names.num <= 64 && names.max >= names.num)
      for (uint32_t i = 0; i < names.num; ++i) x.physics_names.push_back(ue::names::Get(ue::RI32(names.data + i * 8u)));
  }
  if (!props) {
    LOG_WARN("[combat] reflection lookup failed (try %d): combat sync disabled for now", tries);
    return false;
  }
  if (!x.killed_by || x.killed_by->native_index != 0 || !x.killed_by->Find("EventInstigator")) {
    LOG_WARN("[combat] XPawn.XKilledBy not callable: lethal client hits will only drain health");
    x.killed_by = nullptr;
  }
  x.ok = true;
  r = std::move(x);
  LOG_INFO("[combat] resolved: XHealth +0x%X, XShield +0x%X, Controller +0x%X, ObjectArchetype +0x%X, "
           "XKilledBy %s, Killed params killer@%d pawn@%d",
           r.health.offset, r.shield.offset, r.controller.offset, r.archetype.offset,
           r.killed_by ? "ok" : "missing", r.killed_killer, r.killed_pawn);
  LOG_INFO("[combat] spawner: SpawnInfo.NameOfSpawner %s, ContainingLevelName %s, Actor.Owner %s; side: Faction %s, "
           "MesmerizedFaction %s, FactionID %s, MesmerizedFactionID %s, CurrentMesmerizedLevel %s, PawnStateFlags %s; "
           "riding: Physics %s (%zu names), Base %s, AITBarPathObjectUseStatus %s",
           r.spawn_name >= 0 ? "ok" : "missing", r.spawn_level >= 0 ? "ok" : "missing", r.owner.offset > 0 ? "ok" : "missing",
           r.faction.offset > 0 ? "ok" : "missing", r.mes_faction.offset > 0 ? "ok" : "missing",
           r.faction_id.offset > 0 ? "ok" : "missing", r.mes_id.offset > 0 ? "ok" : "missing",
           r.mes_level.offset > 0 ? "ok" : "missing", r.state_flags.offset > 0 ? "ok" : "missing",
           r.physics.offset > 0 ? "ok" : "missing", r.physics_names.size(), r.base.offset > 0 ? "ok" : "missing",
           r.tbar_use.offset > 0 ? "ok" : "missing");
  return true;
}

// Still that pawn, and not being destroyed (Actor.bDeleteMe).
bool Same(const Ref& a) {
  if (!ident::Live(a)) return false;
  if (r.delete_mask) {
    uint32_t flags = 0;
    if (!core::SafeRead(a.ptr + static_cast<uintptr_t>(r.delete_me.offset), flags) ||
        (flags & r.delete_mask))
      return false;
  }
  return true;
}

template <typename T>
T Field(uintptr_t o, const Prop& p) {
  T v{};
  core::SafeRead(o + static_cast<uintptr_t>(p.offset), v);
  return v;
}

// An AI enemy: possessed by an XAIController that is not Elizabeth's.
bool IsEnemyController(uintptr_t ctrl) {
  if (!ctrl || !obj::IsValid(ctrl)) return false;
  const uintptr_t c = obj::ClassOf(ctrl);
  return ue::reflection::IsA(c, r.ai_ctrl) && !(r.liz_ctrl && ue::reflection::IsA(c, r.liz_ctrl));
}

// An FName in memory (index, number) as text, "" if unreadable.
std::string NameAt(uintptr_t addr) {
  int32_t raw[2] = {};
  if (!core::SafeRead(addr, raw) || raw[0] <= 0) return "";
  std::string n = ue::names::Get(raw[0]);
  if (!n.empty() && raw[1] > 0 && raw[1] < 0x1000000) n += "_" + std::to_string(raw[1] - 1);
  return n;
}

// 0.11.0: which placed spawner made this pawn (game/foe.h). XPawn.SpawnInfo first; then the
// pawn's Owner, when that is an actor placed in a level (not a controller or a pawn).
struct Origin {
  std::string level, spawner;
  const char* how = "none";
  std::string Key() const { return foe::Key(level, spawner); }
};
Origin OriginOf(uintptr_t pawn) {
  Origin o;
  if (r.spawn_name >= 0) {
    o.spawner = NameAt(pawn + static_cast<uintptr_t>(r.spawn_name));
    if (r.spawn_level >= 0) o.level = NameAt(pawn + static_cast<uintptr_t>(r.spawn_level));
    if (!o.Key().empty()) {
      o.how = "SpawnInfo";
      return o;
    }
    o = Origin{};
  }
  if (r.owner.offset > 0) {
    const uintptr_t owner = Field<uintptr_t>(pawn, r.owner);
    if (owner && obj::IsValid(owner)) {
      const uintptr_t c = obj::ClassOf(owner);
      const bool actor_like = !ue::reflection::IsA(c, r.xpawn) && !(r.ctrl_cls && ue::reflection::IsA(c, r.ctrl_cls));
      if (actor_like && foe::SplitActorPath(obj::PathOf(owner), o.level, o.spawner)) {
        o.how = "Owner";
        return o;
      }
    }
  }
  return Origin{};
}

// 0.11.0: the pawn rides a skyline or hangs from a hook (game/rails.h): by its physics value's
// name, or by what it hangs from. Such an enemy stays with the host (its copy is only placed).
bool Riding(uintptr_t pawn) {
  // An AI pawn's skyline phase (XPawn.EAITBarUseStatus, docs/recon/classes_0.11.0.md 1b):
  // 1 jumping to a rail, 2 riding, 3 rail to rail, 4 jumping off; 0 none, 5 accident.
  if (r.tbar_use.offset > 0) {
    const uint8_t use = Field<uint8_t>(pawn, r.tbar_use);
    if (use >= 1 && use <= 4) return true;
  }
  if (r.physics.offset > 0) {
    const uint8_t ph = Field<uint8_t>(pawn, r.physics);
    if (ph < r.physics_names.size() && rails::RideOf(r.physics_names[ph])) return true;
  }
  if (r.base.offset > 0) {
    const uintptr_t base = Field<uintptr_t>(pawn, r.base);
    if (base && obj::IsValid(base) && rails::RideOf(obj::NameOf(base), true)) return true;
  }
  return false;
}

// 0.11.0: whose side a pawn is on now (game/foe.h). Cheap: a few guarded reads.
foe::Sample FoeOf(uintptr_t pawn) {
  foe::Sample s;
  if (r.mes_level.offset > 0) {
    s.level_read = true;
    s.mesmerized_level = Field<float>(pawn, r.mes_level);
    if (!std::isfinite(s.mesmerized_level)) s.mesmerized_level = 0.f;
  }
  if (r.state_flags.offset > 0) s.suiciding = (Field<uint64_t>(pawn, r.state_flags) >> 55) & 1;
  if (r.faction.offset > 0) s.faction = NameAt(pawn + static_cast<uintptr_t>(r.faction.offset));
  if (r.mes_faction.offset > 0) s.mesmerized_faction = NameAt(pawn + static_cast<uintptr_t>(r.mes_faction.offset));
  if (r.faction_id.offset > 0) s.faction_id = Field<uint8_t>(pawn, r.faction_id);
  if (r.mes_id.offset > 0) s.mesmerized_id = Field<uint8_t>(pawn, r.mes_id);
  return s;
}

// ---- state --------------------------------------------------------------------------------
struct Enemy {
  uint16_t id = 0;
  Ref ref;
  std::string archetype;
  uint16_t order = 0;
  Origin origin;          // 0.11.0: its spawner (EnemySpawn.spawner/level)
  uint16_t rank = 0;      // n-th enemy of that spawner
  uint8_t faction = 255;  // FactionID when first seen
  bool friendly = false;  // the host player's ally right now (possessed, or a tear's): kEnemyFriendly
  // 0.13.0 (protocol 11, EnemyAct): the client's player possessed its copy in the client's game.
  // It stays with the client (game/assign.h rule 7b), our pawn follows the copy, held and
  // silent; sent as kEnemyFriendly too.
  bool client_possessed = false;
  bool riding = false;    // on a skyline or a hook (here, or the client's copy that leads it): kEnemyRiding
  float health_max = 0;
  bool alive = true;
  bool targets_client = false;  // Phase 6: given to the client player (see kEnemyTargetsClient)
  ULONGLONG target_since = 0;
  // Phase 6 target choice inputs (game/assign.h).
  float prev_health = -1;
  ULONGLONG hit_by_host = 0, hit_by_client = 0;
  // Ownership flip (protocol 5): the client's reports of this enemy while it owns it, on the
  // client's clock (the same snapshot interpolation as the player puppet).
  Interp owned;
  float owned_vel[3] = {};
  proto::Gait owned_gait;     // protocol 7: how the client's copy walks
  bool owned_crouched = false;
  bool owned_riding = false;  // 0.11.0: the client's copy rides a skyline
  int owned_section = -1;
  ULONGLONG owned_at = 0;  // GetTickCount64 of the newest report (0 = none for this owner)
  // Not dead yet: its pawn vanished (not killed) at this time. Held ~1 s to tell a wave restart
  // (all of them vanish) from a normal removal (send its death).
  ULONGLONG vanished_at = 0;
  ULONGLONG seen_at = 0;      // when Scan found it (a restart's vanish is judged on older ones)
  bool reported = false;      // was in an EnemyStates pass already (older than this tick's scan)
  uint8_t handover_fails = 0;  // hand-overs in a row that got no report from the client's copy
};

// Host role, ownership flip: an enemy the client owns, as the game thread drives our pawn.
struct HostDrive {
  uint16_t id = 0;
  Ref ref;
  Interp track;  // the client's reports
  float vel[3] = {};
  proto::Gait gait;
  bool crouched = false;
  int section = -1;
};

// What the game thread learns from applying hits, by net id.
struct HitInfo {
  uint32_t last_seq = 0;
  bool client_kill = false;
};

std::mutex g_mu;  // guards g_hits, g_status, g_killers
std::vector<Enemy> g_enemies;  // sampler thread only
std::unordered_map<uint16_t, HitInfo> g_hits;
Killers g_killers;  // pawn -> Killer, from XGameInfo.Killed (bounded, game/killers.h)
Status g_status;
uint16_t g_next_id = 1;
std::map<std::string, uint16_t> g_order;  // per archetype: how many seen on this map
foe::Ranks g_ranks;                       // per spawner: how many seen on this map (0.11.0)
std::string g_map;
uint32_t g_session = 0;
ULONGLONG g_next_scan = 0;
int g_hook = -1;

// Host role: enemy pawns given to the client player; their weapons may not fire here (the
// host's AI aims them at the host). Written by the sampler thread, read in OnStandardFire.
std::mutex g_host_block_mu;
std::vector<uintptr_t> g_host_block;
void SetHostBlock(std::vector<uintptr_t> v) {
  std::lock_guard lock(g_host_block_mu);
  g_host_block = std::move(v);
}

// Host role, ownership flip (protocol 5): published by the sampler, used by HostFrame.
std::mutex g_host_drive_mu;
std::vector<HostDrive> g_host_drive;
bool g_host_drive_on = false;
// Host role: wave as we see it (see SendStates).
int32_t g_wave = 0;
uint8_t g_wave_phase = 0;
int g_wave_left = -1;
uint32_t g_wave_session = 0;
// Both roles, sampler thread: the game's own wave counter as we last sent it (game/arena.h).
arena::GameWave g_game_sent;
uint32_t g_game_sent_session = 0;  // client
void FillGameWave(proto::WaveState& w, const arena::GameWave& g) {
  w.game_known = g.known;
  w.game_active = g.active;
  w.game_wave = g.wave;
  w.game_waves = g.waves;
  w.game_left = g.left;
}
arena::GameWave GameWaveOf(const proto::WaveState& w) {
  arena::GameWave g;
  g.known = w.game_known;
  g.active = w.game_active;
  g.wave = w.game_wave;
  g.waves = w.game_waves;
  g.left = w.game_left;
  return g;
}
// 0.9.3, both roles, sampler thread: this game's wave gate (game/gate.h). What the other player
// did to an enemy waits while it is closed: the host keeps the client's hits in g_deferred (in
// order), the client keeps the host's kills on its copies (Copy::dead, see ClientFrame).
gate::Gate g_gate;
struct Deferred {
  Ref ref;
  uint16_t id = 0;
  uint32_t seq = 0;
  float hd = 0, sd = 0;
  bool claims_kill = false;
};
std::vector<Deferred> g_deferred;  // host
constexpr size_t kMaxDeferred = 2048;
bool g_other_running = true;  // host: the client's wave ran at the last look (see SendStates)
// Client: our lethal hits, by enemy (the Hit's seq). Written by the game thread, read by the
// sampler (Pair): until the host has answered that hit, the enemy gets no other pawn of ours.
// Guarded by g_mu.
std::unordered_map<uint16_t, uint32_t> g_kill_sent;
// 0.11.0, a link that can be picked up again (game/resume.h).
// Host, sampler thread: every hit of the client is taken once, also when it is sent again after
// a rejoin; and how often the enemy list was dropped instead of dying (proto::Roster::epoch).
resume::SeqFilter g_seq;
uint16_t g_epoch = 0;
// Client: every hit of ours the host has not answered yet (guarded by g_mu: the game thread
// adds, the sampler removes and sends again). While g_hits_hold is set (the link is down, or it
// is back and the old hits have not gone out again yet) a new hit is only written down, so the
// host gets them all in the order they were made.
resume::HitLog g_hit_log;
bool g_hits_hold = false;  // guarded by g_mu
resume::RosterIn g_roster_in;   // client, sampler thread
int g_roster_epoch = -1;        // client: the epoch of the host's last roster (-1 = none yet)
uint32_t g_client_session = 0;  // client: the session our copies belong to
bool g_link_waiting = false;    // both roles, sampler thread: the link is down, we keep what we know
bool g_waited_as_host = false;  // the role we had while g_link_waiting (Disconnect drops "hosting")
// Both roles: our own player's life, for PlayerEvent Died/Respawned.
int g_life = -1;  // -1 unknown, 0 dead, 1 alive
ULONGLONG g_dead_since = 0;

void Freeze(uintptr_t pawn, bool on);  // client section
void Hold(uintptr_t pawn, bool on);    // client section: Freeze or suspend, by CopyMode

// Client: the copy of an enemy we own fights by itself. Only if it ends up this far from where
// the host last had it (a desync, not normal movement: the host follows our copy) is it moved.
constexpr float kDesyncSnap = 2000.f;
constexpr ULONGLONG kVanishHoldMs = 1000;  // host: a vanished pawn waits this long (restart?)
constexpr ULONGLONG kNoReportMs = 3000;    // host: hand-over without client reports, then back
constexpr ULONGLONG kNewWaveMs = 5000;     // host: cleared this long before enemies = new wave
// Client: forget the host's enemies after this long without a pawn of our own (a death screen
// or a load keeps them; the host keeps its own over any gap on the same map, see Tick).
constexpr ULONGLONG kNoPawnResetMs = 15000;
// Both roles: after a restart we started, followed or were told about, a second one within
// this window is the same restart seen again (the other PC reloading): never sent back.
constexpr ULONGLONG kRestartQuietMs = 30000;
// Both roles: we ran (or are about to run) the restart command here, so the next reset our own
// detection sees is that one, however long the load takes (the quiet window alone can run out
// during a long load and turn our own restart into a new one for the other PC).
constexpr ULONGLONG kExpectResetMs = 180000;
ULONGLONG g_expect_reset_until = 0;     // sampler thread
ULONGLONG g_last_kill = 0;
ULONGLONG g_cleared_at = 0;
ULONGLONG g_no_pawn_since = 0;          // host
ULONGLONG g_client_no_pawn_since = 0;   // client
bool g_client_gap_reset = false;        // client: the copies were dropped in this no-pawn gap
ULONGLONG g_restart_quiet_until = 0;    // both roles, sampler thread
// 0.11.1, both roles, sampler thread: our controller, to tell a load (a new controller: the world
// was loaded again, Restart Checkpoint or the way to the hub) from an arena restart (gate.h).
gate::Reload g_reload;
// Both roles: every enemy vanished at once; this long after, it counts as an arena restart if the
// controller is still the same. Seen 2026-12-14: on the way to the hub the enemies vanished 88 ms
// BEFORE the new controller showed (host) or 57 ms after it (client). Under kVanishHoldMs.
constexpr ULONGLONG kRestartDecideMs = 500;
// 0.13.0, host: after a player comes back (death screen, respawn), or when both waves start
// running, no enemy is handed to the client for this long (game/assign.h rule 9). Seen
// 2026-12-14: one enemy of the old wave went to the client between the death screen and the
// arena restart being recognised (the restart is judged kRestartDecideMs after the vanish).
constexpr ULONGLONG kCalmMs = 2000;
ULONGLONG g_calm_until = 0;  // sampler thread
const char* g_calm_why = "";
void Calm(ULONGLONG now, const char* why) {
  g_calm_until = now + kCalmMs;
  g_calm_why = why;
}
struct PendingVanish {  // client: our local enemies all vanished, not judged yet
  ULONGLONG at = 0;
  int count = 0;
  uintptr_t pc = 0;
};
PendingVanish g_client_vanish;
std::atomic<bool> g_restart_button{false};  // overlay: "Restart the arena on both PCs"
std::atomic<bool> g_test_kill{false};       // 0.12.0, dev command "killwave"
// A restart the other PC asked for, waiting to be run here (sampler thread; see RunRestart).
bool g_restart_pending = false;
std::string g_pending_restart_why;
float Dist2(const float a[3], const float b[3]) {
  float d = 0;
  for (int i = 0; i < 3; ++i) d += (a[i] - b[i]) * (a[i] - b[i]);
  return d;
}

void SetLast(const char* fmt, ...) {
  char buf[256];
  va_list ap;
  va_start(ap, fmt);
  std::vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  LOG_INFO("[combat] %s", buf);
  std::lock_guard lock(g_mu);
  g_status.last = buf;
}

// A short line for the overlay about the other player (died, respawned, restarted the wave).
void SetNotice(const char* fmt, ...) {
  char buf[200];
  va_list ap;
  va_start(ap, fmt);
  std::vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  LOG_INFO("[combat] notice: %s", buf);
  std::lock_guard lock(g_mu);
  g_status.notice = buf;
  g_status.notice_ms = GetTickCount64();
}

// Sampler thread: the other PC's game's own wave counter arrived (protocol 7).
void NoteOtherWave(const arena::GameWave& g, const char* who) {
  arena::GameWave before;
  {
    std::lock_guard lock(g_mu);
    before = g_status.other_game;
    g_status.other_game = g;
    g_status.other_game_heard = true;
  }
  if (g.known == before.known && g.wave == before.wave && g.active == before.active) return;
  if (g.known)
    LOG_INFO("[combat] the %s's game: wave %d of %d, %s, %d enemies left", who, g.wave, g.waves,
             g.active ? "active" : "not active", g.left);
  else
    LOG_INFO("[combat] the %s's game has no wave counter now (not in an arena)", who);
}

// Sampler thread, while connected: say so when the two games stay on different waves (each
// player starts the next wave in their own game, so a short difference is normal).
void CheckWaves(ULONGLONG now) {
  static ULONGLONG since = 0;
  static bool told = false;
  arena::GameWave a, b;
  {
    std::lock_guard lock(g_mu);
    a = g_status.game;
    b = g_status.other_game;
  }
  if (!(a.known && b.known && a.wave != b.wave && (a.active || b.active))) {
    since = 0;
    told = false;
    return;
  }
  if (!since) since = now;
  if (told || now - since < 8000) return;
  told = true;
  SetNotice("the two games are on different waves: wave %d here, wave %d on the other PC", a.wave, b.wave);
}

// Sampler thread, both roles, every tick: this game's wave gate. `pc`: our controller (0 =
// none: no counter, nothing to wait for). `enemies`: any enemy alive here.
void UpdateGate(uintptr_t pc, bool enemies, ULONGLONG now) {
  const arena::GameWave game = arena::ReadGameWave(pc);
  const bool paused = pc && kismet::GamePaused(pc);
  const bool was_valve = g_gate.valve, was_open = g_gate.open;
  gate::Update(g_gate, paused, gate::Running(game.known, game.active, game.left), enemies, now);
  if (g_gate.valve && !was_valve)
    LOG_WARN("[combat] enemies are alive and the game is not paused, but its wave counter says no wave runs "
             "(wave %d of %d, %s, %d left) for %llu s: going by the enemies until it does",
             game.wave, game.waves, game.active ? "active" : "not active", game.left,
             static_cast<unsigned long long>(gate::kValveMs / 1000));
  // Every change of the gate or of its reason, while there is anything to wait for (enemies).
  static int told = -1;
  const int state = (g_gate.open ? 1 : 0) | (paused ? 2 : 0) | (g_gate.wave_on ? 4 : 0);
  if (state != told && game.known && (enemies || g_gate.open != was_open)) {
    told = state;
    LOG_INFO("[combat] wave gate %s here (%s; wave %d of %d, %s, %d left%s)", g_gate.open ? "open" : "closed",
             paused ? "the game is paused" : g_gate.wave_on ? "the wave runs" : "no wave runs", game.wave,
             game.waves, game.active ? "active" : "not active", game.left, g_gate.valve ? "; by the enemies" : "");
  }
  std::lock_guard lock(g_mu);
  g_status.gate_open = g_gate.open;
  g_status.gate_valve = g_gate.valve;
}

// ---- options ([Combat] in InfiniteTogether.ini; the overlay changes and saves them) ----------
// CopyMode: how a copy of an enemy the OTHER PC runs is held still here (see Hold):
//   0 freeze (default, verified 2026-12-12): XPawn.FreezePawn; the pose freezes, it slides.
//   1 freeze + velocity: also write the other PC's Actor.Velocity every frame. Kept for old ini
//     files only (the overlay no longer offers it): a pawn's legs do not follow its Velocity.
//   2 suspend + steer (the walking copies): see SuspendFields. The AI stops deciding but its
//     animation keeps running and its legs follow the other PC's movement (game/steer.h,
//     protocol 7). Suspending and following were seen in game with 0.8.1; the 0.9.0 stops, turns
//     and gait are to be checked in game (docs/two_pc_test.md).
//   Older ini files: CopyVelocity=1 means CopyMode 1.
// CopySteer (default 31, read by game/steer.h): which parts of the steering are on, a bit mask:
//   1 the other PC's gait, 2 trackers, 4 turn block, 8 manual destination, 16 crouch lift.
// SuspendDelayMs (default 2500, at most 5000): CopyMode 2 leaves a newly seen local enemy to its
//   own AI (its weapon blocked) this long first, so it draws its weapon (a pawn held from its
//   spawn stays empty-handed, per the notes cited at SuspendFields). Melee is not blocked in
//   that time (to check in game).
// A restart here fires the arena's own "Restart room from wave 1" step (game/kismet.h).
// AutoRestart (default 1): when the other player presses "Restart the arena on both PCs",
//   restart here too.
// FollowRestarts (default 0, unverified): also restart when the other PC's arena was reset by
//   the game itself (its death menu's "Restart room from wave 1"), detected from its enemies
//   all vanishing.
// RestartCommand (default empty): a console command to run instead when that step is not found
//   (the console has no working restart on this build: LoadCheckpoint does nothing).
struct Options {
  std::atomic<int> copy_mode{0};
  std::atomic<bool> auto_restart{true}, follow_restarts{false};
  std::string restart_cmd;
  ULONGLONG suspend_delay_ms = 2500;
};
Options g_opt;
std::once_flag g_opt_once;
std::wstring IniPath() { return core::paths::IniPath(); }
const Options& Opt() {
  std::call_once(g_opt_once, [] {
    const std::wstring ini = IniPath();
    const int legacy = GetPrivateProfileIntW(L"Combat", L"CopyVelocity", 0, ini.c_str()) != 0 ? 1 : 0;
    g_opt.copy_mode = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"Combat", L"CopyMode", legacy, ini.c_str())), 0, 2);
    // GetPrivateProfileInt reads "-1" as a huge UINT: anything over 5 s is taken as a typo.
    const UINT delay = GetPrivateProfileIntW(L"Combat", L"SuspendDelayMs", 2500, ini.c_str());
    g_opt.suspend_delay_ms = delay <= 5000 ? delay : 2500;
    g_opt.auto_restart = GetPrivateProfileIntW(L"Combat", L"AutoRestart", 1, ini.c_str()) != 0;
    g_opt.follow_restarts = GetPrivateProfileIntW(L"Combat", L"FollowRestarts", 0, ini.c_str()) != 0;
    wchar_t cmd[96] = {};
    GetPrivateProfileStringW(L"Combat", L"RestartCommand", L"", cmd, 96, ini.c_str());
    std::string c;
    for (const wchar_t* p = cmd; *p; ++p)
      if (*p >= 0x20 && *p < 0x7F) c.push_back(static_cast<char>(*p));  // ASCII only
    if (!c.empty()) g_opt.restart_cmd = c;
    LOG_INFO("[combat] options: CopyMode=%d SuspendDelayMs=%llu AutoRestart=%d FollowRestarts=%d RestartCommand='%s'",
             g_opt.copy_mode.load(), g_opt.suspend_delay_ms, g_opt.auto_restart.load() ? 1 : 0,
             g_opt.follow_restarts.load() ? 1 : 0, g_opt.restart_cmd.c_str());
  });
  return g_opt;
}
void SaveOpt(const wchar_t* key, bool on) {
  if (!WritePrivateProfileStringW(L"Combat", key, on ? L"1" : L"0", IniPath().c_str()))
    LOG_WARN("[combat] could not save option %ls", key);
}
int CopyModeNow() { return Opt().copy_mode; }
void WriteVelocity(uintptr_t pawn, const float v[3]) {
  if (r.velocity.offset < 0 || r.velocity.elem_size != 12 || CopyModeNow() != 1) return;
  float c[3];
  for (int i = 0; i < 3; ++i) c[i] = std::isfinite(v[i]) ? std::clamp(v[i], -2000.f, 2000.f) : 0.f;
  core::SafeWriteBytes(reinterpret_cast<void*>(pawn + static_cast<uintptr_t>(r.velocity.offset)), c, sizeof(c));
}
void ReadVec(uintptr_t o, const Prop& p, float out[3]) {
  out[0] = out[1] = out[2] = 0.f;
  if (p.offset < 0) return;
  float v[3] = {};
  core::SafeCopy(v, reinterpret_cast<const void*>(o + static_cast<uintptr_t>(p.offset)), sizeof(v));
  for (int i = 0; i < 3; ++i) out[i] = std::isfinite(v[i]) ? v[i] : 0.f;
}

void SendEvent(proto::PlayerEventKind kind, const std::string& map, int32_t wave) {
  proto::PlayerEvent ev;
  ev.kind = kind;
  ev.wave = wave;
  ev.map = map;
  net::SendGame(proto::Encode(ev), true);
}

// Host: forget every tracked enemy. `tell`: the client drops its copies too (EnemiesReset);
// the enemies still alive here are found and announced again by the next scans.
void SendRoster();  // below
void Reset(const char* why, bool tell = false) {
  if (!g_enemies.empty()) SetLast("forgetting %zu enemies (%s)", g_enemies.size(), why);
  const bool had = !g_enemies.empty();
  if (had) ++g_epoch;  // the list is dropped, nothing in it died (proto::Roster)
  if (tell && had) SendEvent(proto::PlayerEventKind::EnemiesReset, g_map, g_wave);
  g_enemies.clear();
  if (tell && had) SendRoster();  // the client learns the new epoch
  g_order.clear();
  g_ranks.Clear();
  g_next_scan = 0;  // look for enemies again at once
  SetHostBlock({});
  if (!g_deferred.empty()) LOG_INFO("[combat] %zu waiting client hits dropped (%s)", g_deferred.size(), why);
  g_deferred.clear();
  g_seq.Clear();
  std::lock_guard lock(g_mu);
  g_killers.Clear();
  g_hits.clear();
  g_status.waiting = 0;
}

// Host, sampler thread: every enemy alive here (proto::Roster), sent when a session starts or
// is picked up again and whenever the list was replaced. A client that still holds copies
// learns from it which of them died while it could not hear us (game/resume.h).
void SendRoster() {
  std::vector<uint16_t> live;
  for (const Enemy& e : g_enemies)
    if (e.alive && !e.vanished_at) live.push_back(e.id);
  for (const proto::Roster& part : resume::MakeRoster(live, g_epoch)) net::SendGame(proto::Encode(part), true);
}

// Game thread, inside ProcessEvent, before XGameInfo.Killed runs: remember who killed whom.
bool OnKilled(uintptr_t self, uintptr_t /*fn*/, void* parms) {
  // Other classes may have a function called "Killed" with other parameters: only GameInfo's.
  if (!parms || r.killed_killer < 0 || r.killed_pawn < 0 || !obj::IsValid(self) ||
      !ue::reflection::IsA(obj::ClassOf(self), r.game_info))
    return true;
  uintptr_t killer = 0, pawn = 0;
  core::SafeRead(reinterpret_cast<uintptr_t>(parms) + static_cast<uintptr_t>(r.killed_killer), killer);
  core::SafeRead(reinterpret_cast<uintptr_t>(parms) + static_cast<uintptr_t>(r.killed_pawn), pawn);
  if (pawn) {
    // Entries are erased when a tracked enemy's death is sent; kills of pawns we never tracked
    // stay until the table needs room (game/killers.h: old ones go first, never a fresh one).
    std::lock_guard lock(g_mu);
    g_killers.Put(pawn, killer, GetTickCount64());
  }
  return true;
}

proto::EnemySpawn SpawnMsg(const Enemy& e) {
  proto::EnemySpawn m;
  m.id = e.id;
  m.archetype = e.archetype;
  m.order = e.order;
  // Its floating section (-1 if not read; arena enemies seen so far are all in section 0, the
  // level itself, see PLAN.md). The location is in that space.
  m.section = steer::SectionOf(e.ref.ptr);
  float loc[3] = {};
  core::SafeCopy(loc, reinterpret_cast<const void*>(e.ref.ptr + static_cast<uintptr_t>(r.loc.offset)), 12);
  for (int i = 0; i < 3; ++i) m.loc[i] = std::isfinite(loc[i]) ? loc[i] : 0.f;
  int32_t rot[3] = {};
  core::SafeCopy(rot, reinterpret_cast<const void*>(e.ref.ptr + static_cast<uintptr_t>(r.rot.offset)), 12);
  m.yaw = rot[1];
  m.health_max = e.health_max;
  m.spawner = e.origin.spawner;
  m.level = e.origin.level;
  m.rank = e.rank;
  m.faction = e.faction;
  return m;
}

// Sampler thread: find enemy pawns we do not track yet.
void Scan(const std::string& map) {
  // Class -> "is an XPawn" memo; a scan walks ~120k objects.
  static std::unordered_map<uintptr_t, bool> pawn_class;
  if (pawn_class.size() > 8192) pawn_class.clear();
  for (uintptr_t o : obj::Snapshot()) {
    if (!o) continue;
    const uintptr_t c = obj::ClassOf(o);
    if (!c) continue;
    auto it = pawn_class.find(c);
    if (it == pawn_class.end()) it = pawn_class.emplace(c, ue::reflection::IsA(c, r.xpawn)).first;
    if (!it->second) continue;
    const uintptr_t ctrl = Field<uintptr_t>(o, r.controller);
    if (!IsEnemyController(ctrl)) continue;
    if (Field<float>(o, r.health) <= 0.f) continue;
    if (std::any_of(g_enemies.begin(), g_enemies.end(),
                    [&](const Enemy& e) { return e.ref.ptr == o && Same(e.ref); }))
      continue;
    if (obj::NameOf(obj::Outermost(o)) != map) continue;  // archetypes live in other packages
    Enemy e;
    e.ref = Capture(o);
    if (!e.ref.ptr) continue;
    const uintptr_t arch = Field<uintptr_t>(o, r.archetype);
    e.archetype = obj::IsValid(arch) ? obj::PathOf(arch) : "?";
    e.order = g_order[e.archetype]++;
    e.origin = OriginOf(o);
    e.rank = g_ranks.Take(e.origin.Key());
    const foe::Sample side = FoeOf(o);
    e.faction = side.faction_id >= 0 && side.faction_id <= 255 ? static_cast<uint8_t>(side.faction_id) : 255;
    e.friendly = foe::Judge(side) == foe::Side::Ally;
    e.health_max = Field<float>(o, r.health_max);
    e.target_since = GetTickCount64();  // no hand-over before the client can have a copy
    e.seen_at = e.target_since;
    e.id = g_next_id++;
    if (!g_next_id) g_next_id = 1;  // 0 means "none"
    g_enemies.push_back(e);
    net::SendGame(proto::Encode(SpawnMsg(e)), true);
    {
      std::lock_guard lock(g_mu);
      ++g_status.spawns_sent;
    }
    SetLast("enemy #%u %s (%s #%u), health %.0f", e.id, obj::NameOf(o).c_str(), e.archetype.c_str(),
            e.order, Field<float>(o, r.health));
    static int origin_logs = 0;
    if (origin_logs < 40 || e.friendly) {
      ++origin_logs;
      LOG_INFO("[combat] enemy #%u: spawner %s (%s, rank %u), faction %s / %d, %s%s", e.id,
               e.origin.Key().empty() ? "unknown" : e.origin.Key().c_str(), e.origin.how, e.rank,
               side.faction.empty() ? "?" : side.faction.c_str(), side.faction_id, foe::Name(foe::Judge(side)),
               e.friendly ? ": the host's ally, it stays with the host" : "");
    }
  }
}

// Host, sampler thread: the arena here was reset (every tracked enemy vanished at once, none
// killed). Tell the client, unless this is the echo of a restart already in progress (we ran it
// because the client asked, or it is our own button press): then only drop the copies there.
void HostRestartDetected(const PlayerSnapshot& s, int vanished) {
  const ULONGLONG now = GetTickCount64();
  const bool echo = now < g_restart_quiet_until || now < g_expect_reset_until;
  g_expect_reset_until = 0;  // that was it
  if (echo) {
    SendEvent(proto::PlayerEventKind::EnemiesReset, s.map, g_wave);
    SetLast("arena reset here (%d enemies), as expected after the restart", vanished);
  } else {
    g_restart_quiet_until = now + kRestartQuietMs;
    SendEvent(proto::PlayerEventKind::WaveRestart, s.map, g_wave);
    SetNotice("the arena restarted here (%d enemies reset): the client is told to restart too", vanished);
  }
  {
    std::lock_guard lock(g_mu);
    for (const Enemy& e : g_enemies)
      if (e.vanished_at) {
        g_killers.Erase(e.ref.ptr);
        g_hits.erase(e.id);
      }
  }
  std::erase_if(g_enemies, [](const Enemy& e) { return e.vanished_at != 0; });
  // Client hits still waiting for the old wave's enemies (the wave gate) go with them.
  std::erase_if(g_deferred, [](const Deferred& d) {
    return std::none_of(g_enemies.begin(), g_enemies.end(), [&](const Enemy& e) { return e.id == d.id; });
  });
  ++g_epoch;     // the old wave's list was replaced, not killed
  SendRoster();  // (the new wave's enemies, if a scan has found them already)
  // Enemies of the restarted wave that a scan already announced (before the message above, which
  // makes the client drop every copy): number them again from 0, like the client's game does for
  // its own new wave, and announce them again after the message.
  // Entries marked dead earlier in this pass are skipped (erased after the pass).
  g_order.clear();
  g_ranks.Clear();
  for (Enemy& e : g_enemies) {
    if (!e.alive || !Same(e.ref)) continue;
    e.order = g_order[e.archetype]++;
    e.rank = g_ranks.Take(e.origin.Key());
    net::SendGame(proto::Encode(SpawnMsg(e)), true);
  }
}

// Sampler thread: deaths, then one EnemyStates batch.
void SendStates(const PlayerSnapshot& s, const net::Status& ns) {
  const uintptr_t host_pc = s.pc;
  const ULONGLONG now = GetTickCount64();
  // 0.12.0, dev command "killwave" (tests of what comes after a wave, such as the armory): every
  // live enemy that is not our ally dies the way a client's lethal hit kills it (health 0, then
  // XKilledBy with our controller), so the game counts the kills and the wave as its own.
  if (g_test_kill.exchange(false)) {
    std::vector<Ref> refs;
    for (const Enemy& e : g_enemies)
      if (e.alive && !e.friendly && !e.client_possessed && Same(e.ref)) refs.push_back(e.ref);
    LOG_INFO("[combat] killwave: %zu enemies", refs.size());
    gt::Post([refs, host_pc] {
      core::crash::last = "combat.killwave";
      for (const Ref& ref : refs) {
        if (!Same(ref) || !(Field<float>(ref.ptr, r.health) > 0.f)) continue;
        Hold(ref.ptr, false);
        core::SafeWrite(ref.ptr + static_cast<uintptr_t>(r.health.offset), 0.f);
        if (!r.killed_by || !obj::IsValid(host_pc)) continue;
        call::Params params(*r.killed_by);
        params.Set("EventInstigator", static_cast<uint32_t>(host_pc));
        call::Invoke(ref.ptr, params);
      }
    });
  }
  // 0.9.3, the wave gate: enemies stay with the host until our wave runs unpaused and the
  // client's game says its wave runs too (a client at "Prepare for battle" cannot fight them,
  // and at our own box nothing here moves). Our valve open: the counters are not trusted here.
  arena::GameWave other;
  bool other_heard = false;
  {
    std::lock_guard lock(g_mu);
    other = g_status.other_game;
    other_heard = g_status.other_game_heard;
  }
  const bool other_running =
      g_gate.valve || gate::OtherRunning(other_heard, other.known, other.active, other.left);
  const bool waves_on = g_gate.open && other_running;
  // The client's wave just started: hand-overs that failed while it waited are tried at once.
  if (other_running && !g_other_running)
    for (Enemy& e : g_enemies) {
      e.handover_fails = 0;
      if (e.target_since > now) e.target_since = now;
    }
  g_other_running = other_running;
  // The client can be given enemies only while we know where it is, in our map, alive.
  const bool client_there = ns.has_remote && ns.remote.has_pawn && ns.remote.map == s.map &&
                            ns.remote_age_ms < 2000 && ns.remote.health > 0.f;
  const bool client_ok = client_there && waves_on;
  // Rule 9 (calm): moments in which an enemy of a wave that is about to be reset may still be
  // alive here. Our own respawn and the client's are noted where they are seen.
  {
    static bool was_on = false, was_there = false;
    if (waves_on && !was_on) Calm(now, "both waves run again");
    if (client_there && !was_there) Calm(now, "the client is back in this arena");
    was_on = waves_on;
    was_there = client_there;
    static ULONGLONG told_until = 0;
    if (now < g_calm_until && told_until != g_calm_until && std::any_of(g_enemies.begin(), g_enemies.end(), [](const Enemy& e) {
          return e.alive;
        })) {
      told_until = g_calm_until;
      LOG_INFO("[combat] hand-overs wait %.1f s (%s)", static_cast<double>(g_calm_until - now) / 1000.0, g_calm_why);
    }
  }
  {
    static int told = -1;  // 0 no wait, 1 our wave, 2 the client's
    const bool any = std::any_of(g_enemies.begin(), g_enemies.end(), [](const Enemy& e) { return e.alive; });
    const int wait = !any || !client_there || waves_on ? 0 : !g_gate.open ? 1 : 2;
    if (wait != told && any) {
      told = wait;
      if (wait)
        SetLast("enemies stay with the host: %s", wait == 1 ? "the wave does not run here yet (or the game is paused)"
                                                             : "the client has not started its wave yet");
      else if (client_there)
        SetLast("both waves run: enemies can go to the client");
    }
    std::lock_guard lock(g_mu);
    g_status.handover_wait = wait;
  }
  std::vector<uintptr_t> block;
  std::vector<Enemy*> live;
  std::vector<proto::EnemyEntry> entries;
  std::vector<HostDrive> drive;
  int vanished = 0;  // pawns gone (not killed) less than kVanishHoldMs ago
  ULONGLONG first_vanish = 0;
  proto::EnemyStates batch;
  batch.time_ms = net::NowMs();
  auto flush = [&] {
    if (batch.enemies.empty()) return;
    net::SendGame(proto::Encode(batch), false);
    batch.enemies.clear();
  };
  int alive = 0;
  for (Enemy& e : g_enemies) {
    if (!e.alive) continue;
    // The newest client hit applied, read BEFORE the health: ApplyHit writes the health first,
    // so a state never acks a hit with the health from before it.
    uint32_t last_hit_seq = 0;
    {
      std::lock_guard lock(g_mu);
      if (auto h = g_hits.find(e.id); h != g_hits.end()) last_hit_seq = h->second.last_seq;
    }
    const bool same = Same(e.ref);
    const float health = same ? Field<float>(e.ref.ptr, r.health) : 0.f;
    const uintptr_t ctrl = same ? Field<uintptr_t>(e.ref.ptr, r.controller) : 0;
    if (!same && !e.vanished_at) {
      // A pawn the game killed can be destroyed in the same tick (gibbed, fell off): if we saw
      // the kill, its death goes out now; a restart is pawns vanishing WITHOUT a kill.
      bool killed = false;
      {
        std::lock_guard lock(g_mu);
        auto h = g_hits.find(e.id);
        killed = g_killers.Has(e.ref.ptr) || (h != g_hits.end() && h->second.client_kill);
      }
      if (!killed) e.vanished_at = now;
    }
    if (e.vanished_at && now - e.vanished_at < kVanishHoldMs) {
      ++vanished;  // undecided: restart or removal (see below)
      if (!first_vanish || e.vanished_at < first_vanish) first_vanish = e.vanished_at;
      continue;
    }
    if (!same || health <= 0.f || !ctrl) {
      e.alive = false;
      proto::EnemyDeath d;
      d.id = e.id;
      uintptr_t killer = 0;
      bool client = false, game_kill = false;
      {
        std::lock_guard lock(g_mu);
        if (auto h = g_hits.find(e.id); h != g_hits.end()) client = h->second.client_kill;
        game_kill = g_killers.Has(e.ref.ptr);  // XGameInfo.Killed ran for it (the killer can be none)
        killer = g_killers.Get(e.ref.ptr);
        // Never needed again (and the address may be reused by a new pawn).
        g_killers.Erase(e.ref.ptr);
        g_hits.erase(e.id);
        ++g_status.deaths_sent;
        if (client) ++g_status.kills_by_client;
        // How the death showed (PLAN.md open question: do gibbed enemies vanish before their
        // health reads 0?): the pawn still there, gone after a kill we saw, or just gone.
        if (same) ++g_status.deaths_seen_dead;
        else if (game_kill || client) ++g_status.deaths_gone_killed;
        else ++g_status.deaths_gone;
      }
      d.killer = client ? 1 : (killer && killer == host_pc) ? 0 : 2;
      if (same || game_kill || client) g_last_kill = now;
      net::SendGame(proto::Encode(d), true);
      SetLast("enemy #%u died (%s, killer %s)", e.id,
              same ? (health <= 0.f ? "health 0" : "no controller")
                   : (game_kill || client) ? "pawn gone after its kill" : "pawn gone, no kill seen",
              d.killer == 1 ? "client" : d.killer == 0 ? "host" : "other");
      continue;
    }
    ++alive;
    proto::EnemyEntry en;
    en.id = e.id;
    float loc[3] = {};
    int32_t rot[3] = {};
    core::SafeCopy(loc, reinterpret_cast<const void*>(e.ref.ptr + static_cast<uintptr_t>(r.loc.offset)), 12);
    core::SafeCopy(rot, reinterpret_cast<const void*>(e.ref.ptr + static_cast<uintptr_t>(r.rot.offset)), 12);
    for (int i = 0; i < 3; ++i) en.loc[i] = std::isfinite(loc[i]) ? loc[i] : 0.f;
    en.yaw = rot[1];
    en.health = health;
    const float shield = Field<float>(e.ref.ptr, r.shield);
    en.shield = std::isfinite(shield) ? shield : 0.f;
    en.flags = proto::kEnemyAlive;
    ReadVec(e.ref.ptr, r.velocity, en.vel);
    // Protocol 7: how it walks (for the client's suspended copy), its crouch and its section.
    // An enemy the client owns is held here and walks as the client says: no gait of ours.
    const bool led_by_client = e.targets_client && e.owned_at && now - e.owned_at < 1000;
    const steer::Walk walk = steer::Read(e.ref.ptr, !led_by_client);
    en.gait = walk.gait;
    en.section = gait::WireSection(walk.section);
    if (!led_by_client) sections::See(walk.section);
    // An enemy the client leads: its position and section as the client sends them, not where
    // our held pawn is. The held pawn is taken out of a moving section by every move (gait.h),
    // so its own numbers are in section 0 and up to 151 units off the client's; and while our
    // game is paused our pawn may not have followed at all (0.9.3: in every section, so the
    // client never sees its own copy as "far from the host's").
    Pose op;
    if (led_by_client && e.owned.Sample(net::NowMs(), op)) {
      for (int i = 0; i < 3; ++i) en.loc[i] = std::isfinite(op.loc[i]) ? op.loc[i] : 0.f;
      en.section = gait::WireSection(op.section);
    }
    if (walk.crouched) en.flags |= proto::kEnemyCrouched;
    // 0.11.0: the host player's ally now (possessed by us, or a tear's): it stays with the host
    // (game/assign.h rule 7) and the client is told (its copy is only placed).
    const bool friendly = foe::Judge(FoeOf(e.ref.ptr)) == foe::Side::Ally;
    if (friendly != e.friendly) {
      e.friendly = friendly;
      SetLast("enemy #%u is %s", e.id, friendly ? "the host's ally now (possessed?): it stays with the host"
                                                 : "an enemy again");
    }
    // 0.13.0: one the client's player possessed is gone from the client's game's side if the
    // client goes away, dies or leaves the map: it is ours again.
    if (e.client_possessed && !client_there) {
      e.client_possessed = false;
      SetLast("enemy #%u: the client is gone, its possession of it ends here", e.id);
    }
    if (e.friendly || e.client_possessed) en.flags |= proto::kEnemyFriendly;
    // 0.11.0: a skyline rider (ours, or the client's copy that leads it) is not handed over
    // while it rides (game/assign.h rule 8): it stays with whichever game runs it now.
    const bool riding = led_by_client ? e.owned_riding : Riding(e.ref.ptr);
    if (riding != e.riding) {
      e.riding = riding;
      SetLast("enemy #%u %s", e.id,
              riding ? (led_by_client ? "rides a skyline (the client's copy): it stays with the client while it rides"
                                      : "rides a skyline: it stays with the host while it rides")
                     : "is off the skyline");
    }
    if (e.riding) en.flags |= proto::kEnemyRiding;
    // A health drop the client's hits do not explain is the host's (or the world's) doing.
    if (e.prev_health >= 0.f && health < e.prev_health - 0.5f && now - e.hit_by_client > 400)
      e.hit_by_host = now;
    e.prev_health = health;
    en.last_hit_seq = last_hit_seq;
    live.push_back(&e);
    entries.push_back(en);
  }
  // Who fights whom (game/assign.h): nearer player with hysteresis, aggro toward whoever hit it
  // last, balance between the players.
  {
    std::vector<assign::Enemy> in;
    in.reserve(live.size());
    for (size_t i = 0; i < live.size(); ++i) {
      assign::Enemy a;
      a.id = live[i]->id;
      std::memcpy(a.loc, entries[i].loc, sizeof(a.loc));
      a.alive = true;
      a.to_client = live[i]->targets_client;
      a.since_ms = live[i]->target_since;
      a.last_hit_by_host_ms = live[i]->hit_by_host;
      a.last_hit_by_client_ms = live[i]->hit_by_client;
      a.pinned = live[i]->friendly;
      a.pinned_client = live[i]->client_possessed;
      a.keep = live[i]->riding;
      in.push_back(a);
    }
    assign::Players pl;
    std::memcpy(pl.host, s.location, sizeof(pl.host));
    std::memcpy(pl.client, ns.remote.loc, sizeof(pl.client));
    pl.client_ok = client_ok;
    pl.calm = now < g_calm_until;
    assign::Update(in, pl, now);
    for (size_t i = 0; i < live.size(); ++i) {
      Enemy& e = *live[i];
      if (in[i].to_client != e.targets_client) {
        e.owned.Clear();  // a new owner: forget the old owner's reports
        e.owned_at = 0;
        SetLast("enemy #%u now targets the %s", e.id, in[i].to_client ? "client" : "host");
      }
      e.targets_client = in[i].to_client;
      e.target_since = in[i].since_ms;
      if (e.targets_client) {
        entries[i].flags |= proto::kEnemyTargetsClient;
        // Ownership flip: while the client's reports are fresh, its copy is the real one and
        // ours follows it (frozen, weapon blocked, moved every frame by HostFrame). Without
        // fresh reports (no copy there yet, or it went missing) ours keeps fighting the host;
        // if none come for kNoReportMs after the hand-over, the enemy comes back to the host.
        const bool fresh = e.owned_at && now - e.owned_at < 1000;
        if (fresh) {
          block.push_back(e.ref.ptr);
          HostDrive hd;
          hd.ref = e.ref;
          hd.id = e.id;
          hd.track = e.owned;
          std::memcpy(hd.vel, e.owned_vel, sizeof(hd.vel));
          hd.gait = e.owned_gait;
          hd.crouched = e.owned_crouched;
          hd.section = e.owned_section;
          drive.push_back(hd);
        } else if (now >= e.target_since && now - std::max(e.target_since, e.owned_at) > kNoReportMs) {
          if (e.client_possessed) {
            e.client_possessed = false;  // no copy there leads it: the possession is over for us
            SetLast("enemy #%u: no reports of the client's possessed copy, back to the host", e.id);
          }
          // Back off before the next try (after 6, 9, 15, 27, then 30 s): a client with no copy of this
          // enemy (not spawned there yet, or out of step) would otherwise get it every 6 s.
          // assign::Update holds an enemy until since_ms + hold, so a since in the future waits.
          const ULONGLONG backoff = std::min<ULONGLONG>(3000ull << std::min<int>(e.handover_fails, 4), 27000);
          if (e.handover_fails < 255) ++e.handover_fails;
          e.targets_client = false;
          e.target_since = now + backoff;
          e.owned.Clear();
          e.owned_at = 0;
          entries[i].flags &= static_cast<uint8_t>(~proto::kEnemyTargetsClient);
          SetLast("enemy #%u back to the host (no reports from the client's copy; next try in %llu s)",
                  e.id, (backoff + assign::Params{}.hold_ms) / 1000);
        }
      }
    }
  }
  for (const auto& en : entries) {
    batch.enemies.push_back(en);
    if (batch.enemies.size() == proto::kMaxEnemiesPerPacket) flush();
  }
  flush();
  {
    std::lock_guard lock(g_host_drive_mu);
    g_host_drive = std::move(drive);
    g_host_drive_on = true;
  }
  // Wave state from what we see: a wave starts when enemies appear and is cleared when the last
  // one dies. Restart: every tracked enemy vanished at once without dying (the level was reset),
  // see PLAN.md Phase 6. The game's own counter (game/arena.h, protocol 7) is sent along and
  // shown next to it; restarts are still detected from the enemies.
  {
    const arena::GameWave game = arena::ReadGameWave(s.pc);
    const bool killed_now = now - g_last_kill < kVanishHoldMs + 500;
    // Live enemies that were already there when the first pawn vanished: a restart's new wave
    // can be found by the scan in the same tick and must not hide the reset of the old one.
    // Scan reads its own clock before this pass's `now`, so "seen before" alone would count a
    // new wave found in this same tick: only enemies already sent in an earlier pass count.
    int alive_before = 0;
    if (vanished > 0)
      for (const Enemy* e : live)
        if (e->reported && e->seen_at < first_vanish) ++alive_before;
    uint8_t phase = static_cast<uint8_t>((alive > 0 || vanished > 0) ? 1 : (g_wave > 0 ? 2 : 0));
    // A new wave only after the last one stayed cleared a while: waves spawn in groups, and a
    // group can die before the 1 Hz scan finds the next one.
    if (phase == 2 && g_wave_phase == 1) g_cleared_at = now;
    if (phase == 1 && g_wave_phase != 1 && (g_wave == 0 || now - g_cleared_at >= kNewWaveMs)) ++g_wave;
    // A restart: at least 2 enemies, every one of them vanished (none was killed) within the
    // hold window. Their deaths are never sent; the client drops its copies. 0.11.1: judged
    // kRestartDecideMs after the first vanish, so that a load (a new controller, see Tick) is
    // not taken for one; the entries stay undecided until kVanishHoldMs.
    if (vanished >= 2 && alive_before == 0 && !killed_now && now - first_vanish >= kRestartDecideMs &&
        !gate::Reloading(g_reload, now)) {
      HostRestartDetected(s, vanished);
      if (g_wave > 0) --g_wave;  // the same wave comes again
      g_wave_phase = 0;
      alive = static_cast<int>(std::count_if(g_enemies.begin(), g_enemies.end(),
                                             [](const Enemy& e) { return e.alive; }));  // the new wave's
      phase = static_cast<uint8_t>(alive > 0 ? 1 : 0);
      if (phase == 1) ++g_wave;
      vanished = 0;
      live.clear();  // pointers into g_enemies are stale after the erase
    }
    if (phase != g_wave_phase || alive != g_wave_left || ns.session != g_wave_session ||
        !game.SameWave(g_game_sent)) {
      if (game.known && !game.SameWave(g_game_sent))  // every change, also of the enemies left
        LOG_INFO("[combat] the game's wave counter: wave %d of %d, %s, %d enemies left (the mod counts wave %d, "
                 "%d alive)", game.wave, game.waves, game.active ? "active" : "not active", game.left, g_wave, alive);
      g_wave_phase = phase;
      g_wave_left = alive;
      g_wave_session = ns.session;
      g_game_sent = game;
      proto::WaveState w;
      w.arena = s.map;
      w.wave = g_wave;
      w.phase = phase;
      w.enemies_left = alive;
      FillGameWave(w, game);
      net::SendGame(proto::Encode(w), true);
    }
    std::lock_guard lock(g_mu);
    g_status.wave = g_wave;
    g_status.wave_phase = phase;
    g_status.wave_left = alive;
    g_status.game = game;
  }
  // Dead enemies are forgotten once announced; their ids are never reused.
  std::erase_if(g_enemies, [](const Enemy& e) { return !e.alive; });
  for (Enemy& e : g_enemies)
    if (!e.vanished_at) e.reported = true;
  // Hit records of enemies we no longer track (refused hits on dead ones are still acked).
  {
    std::lock_guard lock(g_mu);
    std::erase_if(g_hits, [](const auto& kv) {
      return std::none_of(g_enemies.begin(), g_enemies.end(), [&](const Enemy& e) { return e.id == kv.first; });
    });
  }
  g_seq.KeepIf([](uint16_t id) {
    return std::any_of(g_enemies.begin(), g_enemies.end(), [&](const Enemy& e) { return e.id == id; });
  });
  SetHostBlock(std::move(block));
  std::lock_guard lock(g_mu);
  g_status.tracked = static_cast<int>(g_enemies.size());
  g_status.alive = alive;
}

// Game thread: apply one client hit. `pc` = the host's controller (the kill instigator).
// `claims_kill`: the client saw this hit kill its copy (Hit flags bit 0).
void ApplyHit(Ref ref, uint16_t id, uint32_t seq, float hd, float sd, uintptr_t pc, bool claims_kill) {
  core::crash::last = "combat.apply_hit";
  auto refuse = [&](const char* why) {
    {
      std::lock_guard lock(g_mu);
      ++g_status.hits_refused;
      // Acked anyway: the client keeps showing its own lowered health until the host's state
      // includes its newest hit, so an unacked refusal would stall that enemy there for good.
      HitInfo& hi = g_hits[id];
      hi.last_seq = std::max(hi.last_seq, seq);
    }
    LOG_INFO("[combat] hit #%u on enemy #%u refused: %s", seq, id, why);
  };
  if (!Same(ref)) return refuse("pawn gone");
  const uintptr_t p = ref.ptr;
  float health = Field<float>(p, r.health), shield = Field<float>(p, r.shield);
  if (!(health > 0.f) || !Field<uintptr_t>(p, r.controller)) return refuse("already dead");
  if (!std::isfinite(shield) || shield < 0.f) shield = 0.f;
  // Shield first; shield damage beyond what is left spills into health.
  const float absorbed = std::min(shield, sd);
  shield -= absorbed;
  health -= hd + (sd - absorbed);
  core::SafeWrite(p + static_cast<uintptr_t>(r.shield.offset), shield);
  bool lethal = health <= 0.f;
  // The client's copy died of this hit, but a little health is left here (the two games'
  // numbers drift apart by rounding and by hits applied in another order): trust the kill, as
  // long as what is left is small (at most half the enemy's maximum).
  if (!lethal && claims_kill) {
    const float max = Field<float>(p, r.health_max);
    if (std::isfinite(max) && max > 0.f && health <= 0.5f * max) {
      LOG_INFO("[combat] hit #%u: the client's kill of enemy #%u accepted (%.0f of %.0f left here)", seq, id,
               health, max);
      lethal = true;
    }
  }
  // The ack (last_seq) goes in AFTER the health write: SendStates reads the ack first, so the
  // client never gets this hit acked together with the health from before it. A kill is marked
  // BEFORE the health reaches 0, so SendStates credits the client.
  auto record = [&] {
    std::lock_guard lock(g_mu);
    ++g_status.hits_applied;
    HitInfo& hi = g_hits[id];
    hi.last_seq = std::max(hi.last_seq, seq);
    if (lethal) hi.client_kill = true;
  };
  if (!lethal) {
    core::SafeWrite(p + static_cast<uintptr_t>(r.health.offset), health);
    record();
    return;
  }
  record();
  // Let go first (it may be held because the client owns it, HostFrame), while it is alive:
  // a suspended pawn gets its Physics and AI back before it dies.
  Hold(p, false);
  // A natural death reads XHealth 0 and then loses its controller (recon 2026-12-12), so set
  // 0 first and let the game kill it, crediting the host's controller (score, loot, wave).
  core::SafeWrite(p + static_cast<uintptr_t>(r.health.offset), 0.f);
  if (!r.killed_by || !obj::IsValid(pc)) {
    LOG_WARN("[combat] enemy #%u: health 0 but cannot call XKilledBy", id);
    return;
  }
  call::Params params(*r.killed_by);
  params.Set("EventInstigator", static_cast<uint32_t>(pc));
  const bool ok = call::Invoke(p, params);
  LOG_INFO("[combat] hit #%u killed enemy #%u (XKilledBy %s)", seq, id, ok ? "called" : "REFUSED");
}

void ClientReset(const char* why);  // client section
void Announce(const char* why) {    // host: every live enemy again (a client that lost its copies)
  int n = 0;
  for (const Enemy& e : g_enemies)
    if (e.alive && Same(e.ref)) {
      net::SendGame(proto::Encode(SpawnMsg(e)), true);
      ++n;
    }
  if (n) SetLast("re-announced %d enemies (%s)", n, why);
}

// Both roles, sampler thread: the other player's events (died, back, restarts). `our_map`: a
// restart is only run here when both PCs are in the same map (never from the hub, say).
void HandlePlayerEvent(const proto::PlayerEvent& ev, bool we_host, const std::string& our_map) {
  const char* other = we_host ? "client" : "host";
  const ULONGLONG now = GetTickCount64();
  const bool same_map = !our_map.empty() && ev.map == our_map;
  switch (ev.kind) {
    case proto::PlayerEventKind::Died:
      SetNotice("the %s player died", other);
      break;
    case proto::PlayerEventKind::Respawned:
      SetNotice("the %s player is back", other);
      if (we_host) Calm(now, "the client came back from its death screen");
      // A client that was gone a long time (death screen, load) may have dropped its copies.
      if (we_host) Announce("the client is back");
      break;
    case proto::PlayerEventKind::WaveRestart:
      // The other PC's arena was reset by the game (death menu, pause menu). Its enemies are
      // gone: a client drops its copies (the host announces the new wave). Following it here is
      // optional until seen working (FollowRestarts); otherwise the player is told.
      if (!we_host) ClientReset("the host's arena was reset");
      if (now < g_restart_quiet_until) {
        LOG_INFO("[combat] the %s's arena reset too (the restart we already know about)", other);
        break;
      }
      g_restart_quiet_until = now + kRestartQuietMs;
      if (!same_map) {
        SetNotice("the %s's arena restarted (it is in another map)", other);
      } else if (Opt().follow_restarts) {
        g_restart_pending = true;
        g_pending_restart_why = std::string("the ") + other + "'s arena was reset";
        SetNotice("the %s's arena was reset: restarting here too", other);
      } else {
        SetNotice("the %s restarted the arena: press \"Restart the arena on both PCs\" (F8) to "
                  "restart here too", other);
      }
      break;
    case proto::PlayerEventKind::RestartRequest:
      // A client keeps its copies: if the host really restarts, its EnemiesReset (or
      // WaveRestart) drops them; if it does not, they are still right.
      if (now < g_restart_quiet_until) {
        LOG_INFO("[combat] restart request from the %s ignored: a restart is already under way", other);
        // The client may have dropped copies for its own restart: tell it every enemy again.
        if (we_host) Announce("a restart request we did not run");
        break;
      }
      if (!same_map) {
        SetNotice("the %s restarted its arena (it is in another map: not restarting here)", other);
        if (we_host) Announce("a restart request we did not run");
        break;
      }
      g_restart_quiet_until = now + kRestartQuietMs;
      if (Opt().auto_restart) {
        g_restart_pending = true;
        g_pending_restart_why = std::string("the ") + other + " asked";
        SetNotice("the %s restarted the arena for both: restarting here too", other);
      } else {
        SetNotice("the %s restarted the arena for both (auto-restart is off here: press \"Restart "
                  "the arena on both PCs\" in F8 to follow)", other);
        if (we_host) Announce("a restart request we did not run");
      }
      break;
    case proto::PlayerEventKind::EnemiesReset:
      if (!we_host) ClientReset("the host reset its enemy list");
      break;
  }
}

// Sampler thread: messages from the client. `pc` = our controller (kill instigator), 0 while
// we have none; hits are still acked then (see ApplyHit).
void HandleClientMessages(uintptr_t pc, const std::string& map) {
  static double tokens = 30;  // at most ~30 hits/s, bursts of 30
  static ULONGLONG last = GetTickCount64();
  const ULONGLONG now = GetTickCount64();
  tokens = std::min(30.0, tokens + static_cast<double>(now - last) * 0.03);
  last = now;
  // 0.9.3: the client's hits that waited for our wave (the wave gate), in the order they came.
  if (!g_deferred.empty() && g_gate.open && pc) {
    LOG_INFO("[combat] the wave runs here: %zu waiting client hits applied now", g_deferred.size());
    for (const Deferred& d : g_deferred) {
      const Deferred h = d;
      gt::Post([=] { ApplyHit(h.ref, h.id, h.seq, h.hd, h.sd, pc, h.claims_kill); });
    }
    g_deferred.clear();
  }
  for (const auto& m : net::TakeGame()) {
    {
      std::lock_guard lock(g_mu);
      ++g_status.msgs_received;
    }
    const auto type = proto::PeekType(m.data(), m.size());
    if (type == proto::Type::OwnedStates) {
      proto::OwnedStates os;
      if (!proto::Decode(m.data(), m.size(), os)) continue;
      for (const auto& o : os.enemies) {
        auto e = std::find_if(g_enemies.begin(), g_enemies.end(),
                              [&](const Enemy& x) { return x.id == o.id && x.alive; });
        if (e == g_enemies.end() || !e->targets_client) continue;  // not (or no longer) theirs
        if (!e->owned_at) {
          SetLast("enemy #%u: the client's copy leads now (ours follows it)", e->id);
          e->handover_fails = 0;
        }
        Pose pose;
        std::memcpy(pose.loc, o.loc, sizeof(o.loc));
        pose.yaw = o.yaw;
        pose.crouch = (o.flags & proto::kEnemyCrouched) ? 1.f : 0.f;  // in step with the location
        pose.section = o.section;  // a change of section is a jump, never a blend (interp.h)
        e->owned.Push(os.time_ms, m.recv_ms, pose);
        std::memcpy(e->owned_vel, o.vel, sizeof(o.vel));
        e->owned_gait = o.gait;
        e->owned_crouched = (o.flags & proto::kEnemyCrouched) != 0;
        e->owned_riding = (o.flags & proto::kEnemyRiding) != 0;
        e->owned_section = o.section;
        e->owned_at = now;
      }
      continue;
    }
    if (type == proto::Type::WaveState) {  // protocol 7: the client's game's own wave counter
      proto::WaveState w;
      if (proto::Decode(m.data(), m.size(), w)) NoteOtherWave(GameWaveOf(w), "client");
      continue;
    }
    if (type == proto::Type::PlayerEvent) {
      proto::PlayerEvent ev;
      if (proto::Decode(m.data(), m.size(), ev)) HandlePlayerEvent(ev, true, map);
      continue;
    }
    if (type == proto::Type::EnemyAct) {  // 0.13.0: Possession in the client's game
      proto::EnemyAct act;
      if (!proto::Decode(m.data(), m.size(), act)) continue;
      auto e = std::find_if(g_enemies.begin(), g_enemies.end(), [&](const Enemy& x) { return x.id == act.id && x.alive; });
      if (e == g_enemies.end()) {
        LOG_INFO("[combat] the client %s enemy #%u, which is not alive here", act.kind == proto::EnemyActKind::Possessed
                                                                                 ? "possessed" : "let go of", act.id);
        continue;
      }
      const bool on = act.kind == proto::EnemyActKind::Possessed;
      if (on == e->client_possessed) continue;
      e->client_possessed = on;
      {
        std::lock_guard lock(g_mu);
        if (on) ++g_status.client_possessions;
      }
      SetLast("enemy #%u %s", e->id,
              on ? "was possessed by the client's player: it fights for the players there, ours follows it"
                 : "is no longer possessed by the client's player");
      if (on) SetNotice("The other player possessed enemy #%u", e->id);
      continue;
    }
    if (type != proto::Type::Hit) continue;  // Fire: cosmetic, later
    proto::Hit h;
    if (!proto::Decode(m.data(), m.size(), h)) continue;
    // 0.11.0: a hit the client sends again after a rejoin (it had no answer when the link
    // dropped) may have arrived the first time. Each one is taken once; the first copy has been
    // answered, or will be when it is applied.
    if (!g_seq.Fresh(h.id, h.seq)) {
      LOG_INFO("[combat] hit #%u on enemy #%u came again (sent again after the link was back): taken once", h.seq,
               h.id);
      std::lock_guard lock(g_mu);
      ++g_status.hits_repeated;
      continue;
    }
    auto e = std::find_if(g_enemies.begin(), g_enemies.end(),
                          [&](const Enemy& x) { return x.id == h.id && x.alive; });
    if (e == g_enemies.end() || tokens < 1 || !pc) {
      // Acked anyway (see ApplyHit; pruned in SendStates), but through the game thread's queue:
      // an ack now would overtake this enemy's hits still waiting there, and the client would
      // get the health from before them back for a moment.
      const uint16_t id = h.id;
      const uint32_t seq = h.seq;
      gt::Post([=] {
        std::lock_guard lock(g_mu);
        ++g_status.hits_refused;
        HitInfo& hi = g_hits[id];
        hi.last_seq = std::max(hi.last_seq, seq);
      });
      continue;
    }
    tokens -= 1;
    e->hit_by_client = now;
    // A single hit never does more than the enemy's whole health (+ a shield's worth).
    const float cap = std::max(e->health_max, 1.f);
    const float hd = std::min(h.health_damage, cap), sd = std::min(h.shield_damage, cap);
    const Ref ref = e->ref;
    const uint16_t id = h.id;
    const uint32_t seq = h.seq;
    const bool claims_kill = (h.flags & 1) != 0;
    // 0.9.3, the wave gate: while our wave does not run (the "Prepare for battle" box, a pause)
    // the hit waits. Applied at the box, a kill is not counted by the arena: the wave then starts
    // with one enemy too few and never ends (seen in the two-PC run, 2026-12-12).
    if ((!g_gate.open || !g_deferred.empty()) && g_deferred.size() < kMaxDeferred) {
      if (g_deferred.empty())
        SetLast("the client's hits wait until the wave runs here (first: hit #%u on enemy #%u%s)", seq, id,
                claims_kill ? ", a kill" : "");
      Deferred d;
      d.ref = ref;
      d.id = id;
      d.seq = seq;
      d.hd = hd;
      d.sd = sd;
      d.claims_kill = claims_kill;
      g_deferred.push_back(d);
      continue;
    }
    gt::Post([=] { ApplyHit(ref, id, seq, hd, sd, pc, claims_kill); });
  }
  std::lock_guard lock(g_mu);
  g_status.waiting = static_cast<int>(g_deferred.size());
}

// =============================================================================================
// Client side (PLAN.md Phase 5 step 5). The client's own game spawns its own copy of each wave;
// every local enemy is frozen (XPawn.FreezePawn, re-applied: a hit reaction unfreezes it) and
// its weapon cannot fire (StandardFire is skipped for it). Each host enemy is paired with a
// local enemy of the same archetype and from then on that pawn follows the host's position and
// health. Health drops on a paired pawn that the host did not send are the client's own hits:
// they go to the host as Hit. A host death kills the paired pawn through the game.
// =============================================================================================
struct Sample {
  ULONGLONG t = 0;  // local receive time
  float loc[3] = {};
  int32_t yaw = 0;
};

struct Copy {  // sampler thread
  uint16_t id = 0;
  float vel[3] = {};  // the host's Actor.Velocity for it (copy animation)
  proto::Gait gait;   // protocol 7: how the host's enemy walks, whether it crouches, its section
  bool crouched = false;
  bool riding = false;  // 0.11.0: it rides a skyline on the host (kEnemyRiding): only placed here
  int section = -1;
  Interp track;       // host positions on the host's clock (EnemyStates.time_ms)
  std::string archetype;
  uint16_t order = 0;
  std::string spawner, level;  // protocol 9: what spawned it on the host ("" = not sent)
  uint16_t rank = 0;
  float health_max = 0, health = 0, shield = 0;
  uint32_t acked = 0;
  Sample a, b;  // the two newest states (b newest)
  int samples = 0;
  bool dead = false;
  bool targets_client = false;  // host: this enemy is given to us, so our copy may fire at us
  // 0.9.3: given to us AND our own wave runs (the wave gate is open): only then does our copy
  // fight and lead. At our "Prepare for battle" box or in a pause it stays a held copy and we
  // send no reports, so the host's own pawn goes on fighting the host.
  bool ours = false;
  // Protocol 11: our player possessed our copy of it (its faction is our player's ally here).
  // We lead it then, whoever it was given to: our game runs its AI as our ally, the host's pawn
  // follows ours (EnemyAct tells the host). `host_friendly`: the host's player's ally there
  // (kEnemyFriendly: the host possessed it, or we did and the host knows it).
  bool possessed = false;
  bool host_friendly = false;
  ULONGLONG possess_sent = 0;  // when EnemyAct Possessed went out last (said again every 3 s)
  uint32_t kill_seq = 0;  // our lethal hit on it (Hit seq; 0 = none), see g_kill_sent
  bool ever_paired = false;
  ULONGLONG dead_at = 0, paired_at = 0;
  Ref local;  // paired local pawn (ptr 0 = none yet)
};

struct LocalEnemy {  // sampler thread: a local enemy pawn
  Ref ref;
  std::string archetype;
  uint16_t order = 0;
  std::string key;   // 0.11.0: its spawner (foe::Key), "" = not read
  uint16_t rank = 0; // n-th of that spawner here
  bool paired = false;
  bool death_noted = false;  // NotePreKills has looked at its death
};

// 0.9.3: a local enemy that died here while no host enemy was paired with it: our player
// started a wave before the host did and killed it (each player starts a wave in their own
// game; seen in the two-PC run of 2026-12-12: three of wave 2's six died on the client that
// way, and the host never knew). When the host's game announces the enemy of the same
// archetype and spawn order, it is killed there too (see ClientTick), so both waves end up
// with the same number of kills.
struct PreKill {
  std::string archetype;
  uint16_t order = 0;
  std::string key;  // 0.11.0: its spawner and rank there ("" = not read)
  uint16_t rank = 0;
};
std::vector<PreKill> g_prekills;  // sampler thread
constexpr size_t kMaxPreKills = 64;

// What the game thread drives each frame (published by the sampler at ~20 Hz).
struct Drive {
  uint16_t id = 0;
  Ref local;
  Sample a, b;
  int samples = 0;
  float health = 0, shield = 0;
  uint32_t acked = 0;
  bool dead = false;
  bool targets_client = false;
  float vel[3] = {};
  proto::Gait gait;
  bool crouched = false;
  bool riding = false;  // 0.11.0
  int section = -1;
  Interp track;
};

std::map<uint16_t, Copy> g_copies;          // sampler thread
std::vector<LocalEnemy> g_locals;           // sampler thread
std::map<std::string, uint16_t> g_lorder;   // sampler thread: local per-archetype order
foe::Ranks g_lranks;                        // sampler thread: local per-spawner rank (0.11.0)
ULONGLONG g_next_local_scan = 0;
uintptr_t g_client_pc = 0;

std::mutex g_drive_mu;  // guards the five below
std::vector<Drive> g_drive;
std::vector<Ref> g_frozen;   // every local enemy (paired or not): freeze + no fire
bool g_client_on = false;    // client role active (fire block, frame callback)
uintptr_t g_drive_pc = 0;    // the client's own controller (kill instigator)
bool g_drive_hits_ok = false;  // our player is alive: a copy's death here may be reported
bool g_drive_paused = false;   // the game is paused (a game box is open): no AI runs
bool g_drive_gate_open = true; // 0.9.3: our wave runs: the host's kills may be applied to our copies

// Game thread only.
struct GtCopy {
  Ref local;                          // the pawn this state is about (paired again: start over)
  float expect_h = -1, expect_s = 0;  // last known health/shield (ours or the host's)
  uint32_t last_sent = 0;             // newest Hit seq for this enemy
  bool killed = false;
  ULONGLONG last_snap = 0;            // fighting copies: last correction teleport
};
std::unordered_map<uint16_t, GtCopy> g_gt;
std::unordered_map<uintptr_t, bool> g_no_fire;  // game thread: pawns whose weapons may not fire
std::unordered_map<uintptr_t, bool> g_fighting;  // game thread: copies unfrozen to fight us
struct FirstSeen {
  Ref ref;
  ULONGLONG t = 0;
};
std::unordered_map<uintptr_t, FirstSeen> g_first_seen;  // game thread: local enemy -> first frame seen
std::atomic<uint32_t> g_hit_seq{0};  // game thread (our hits) and sampler thread (pre-kills)
ULONGLONG g_next_freeze = 0;

// Client, game thread or sampler thread: one hit of ours goes to the host, and is remembered
// until the host has answered it (g_hit_log): if the link drops first, it goes again when the
// link is back (0.11.0; before, a kill made in the last seconds of a dying link was lost).
void SendHit(const proto::Hit& hit) {
  std::lock_guard lock(g_mu);
  g_hit_log.Sent({hit.seq, hit.id, hit.health_damage, hit.shield_damage, hit.flags});
  if (!g_hits_hold) net::SendGame(proto::Encode(hit), true);
}

// Client, sampler thread (protocol 11): which copies our own player has possessed. A copy
// whose faction is our player's ally here (foe::Judge) was possessed by us; we lead it from
// then on (`ours`), so our game runs its AI as our ally and the host's pawn follows ours. The
// host is told at each change (EnemyAct) and keeps that enemy with us (assign.h rule 7b); a
// possession is told again every 3 s, so a host that forgot it (a dropped link, a pause in our
// reports) learns it again.
void TrackPossession(ULONGLONG now) {
  for (auto& [id, c] : g_copies) {
    bool ally = false;
    if (!c.dead && c.local.ptr && Same(c.local)) ally = foe::Judge(FoeOf(c.local.ptr)) == foe::Side::Ally;
    if (ally == c.possessed) {
      if (ally && now - c.possess_sent >= 3000) {
        proto::EnemyAct again;
        again.kind = proto::EnemyActKind::Possessed;
        again.id = id;
        again.time_ms = net::NowMs();
        net::SendGame(proto::Encode(again), true);
        c.possess_sent = now;
      }
      continue;
    }
    c.possessed = ally;
    c.possess_sent = now;
    proto::EnemyAct act;
    act.kind = ally ? proto::EnemyActKind::Possessed : proto::EnemyActKind::Released;
    act.id = id;
    act.time_ms = net::NowMs();
    net::SendGame(proto::Encode(act), true);
    LOG_INFO("[combat] client: enemy #%u %s", id,
             ally ? "is possessed by our player: we lead it now (host told)"
                  : "is no longer our player's ally (possession over, dead or gone): host told");
    if (ally) SetNotice("You possessed enemy #%u", id);
  }
}

void Freeze(uintptr_t pawn, bool on) {
  if (!r.freeze) return;
  call::Params pr(*r.freeze);
  pr.Set("bEnabled", static_cast<uint32_t>(on ? 1 : 0));
  call::Invoke(pawn, pr);
}

// ---- suspended copies (CopyMode 2, Phase 6) --------------------------------------------------
// Source: the published notes of another BioShock Infinite co-op project, verified there on a
// different exe build (Steam build 10404041), so every name is looked up by reflection and the
// mode falls back to freezing if a core one is missing:
//   https://github.com/cranebeaker/coop-anything (games/bioshock-infinite/NOTES.md, "v18":
//   "brainless enemies on the client").
// - XAIController.bIsSuspended = true and the pawn's Physics = 0 (PHYS_None): the AI stops
//   deciding (no moves, no targets, no shots) but the Morpheme animation keeps running. Seen
//   working on this exe 2026-12-12 (0.8.1 control run).
// - Its legs follow its movement model, which game/steer.h writes every frame from what the
//   other PC sends (protocol 7: walking or braking, pedal, move type), together with the
//   trackers and the turn thresholds that would otherwise turn it on the spot.
struct SuspendFields {
  int state = 0;  // 0 not tried, 1 ok, -1 missing (CopyMode 2 then freezes instead)
  Prop suspended;  // XAIController.bIsSuspended (BoolProperty)
  uint32_t suspended_mask = 0;
  uintptr_t suspended_cls = 0;  // the class declaring it: a controller is written only if it is one
  Prop physics;            // Actor.Physics (ByteProperty)
};
SuspendFields g_sf;  // game thread

// The offset above was found on XAIController (or the first pawn's controller class). Other
// enemy types (Handyman, Fireman, Patriot) may use other controller classes: every write first
// checks that the controller is of the class that declares the field.
bool CtrlOk(uintptr_t ctrl) {
  return ctrl && g_sf.suspended_cls && obj::IsValid(ctrl) &&
         ue::reflection::IsA(obj::ClassOf(ctrl), g_sf.suspended_cls);
}

// Game thread, once (on the first pawn that has a controller).
bool ResolveSuspend(uintptr_t pawn) {
  if (g_sf.state) return g_sf.state > 0;
  namespace rf = ue::reflection;
  const uintptr_t ctrl = Field<uintptr_t>(pawn, r.controller);
  if (!ctrl || !obj::IsValid(ctrl)) return false;  // try again on the next pawn
  SuspendFields f;
  f.state = -1;
  // On XAIController (every enemy controller is one, see IsEnemyController), else on this
  // controller's own class.
  const bool found = BoolMask(r.ai_ctrl, "bIsSuspended", f.suspended, f.suspended_mask) ||
                     BoolMask(obj::ClassOf(ctrl), "bIsSuspended", f.suspended, f.suspended_mask);
  if (found) f.suspended_cls = obj::OuterOf(f.suspended.ptr);
  // Not CtrlOk(): it reads g_sf, which is only filled in at the end of this function.
  if (found && r.actor && f.suspended_cls && rf::IsA(obj::ClassOf(ctrl), f.suspended_cls) &&
      rf::FindProp(r.actor, "Physics", f.physics) && f.physics.type == "ByteProperty")
    f.state = 1;
  LOG_INFO("[combat] suspend mode: %s (bIsSuspended %s, Physics %s)",
           f.state > 0 ? "available" : "NOT available, copies are frozen instead",
           f.suspended.offset >= 0 ? "found" : "missing", f.physics.offset >= 0 ? "found" : "missing");
  g_sf = f;
  return g_sf.state > 0;
}

void WriteBit(uintptr_t base, const Prop& p, uint32_t mask, bool on) {
  if (p.offset < 0 || !mask) return;
  uint32_t v = 0;
  if (!core::SafeRead(base + static_cast<uintptr_t>(p.offset), v)) return;
  const uint32_t w = on ? (v | mask) : (v & ~mask);
  if (w != v) core::SafeWrite(base + static_cast<uintptr_t>(p.offset), w);
}

// Game thread: how each pawn is held, to let it go the same way (and switch when CopyMode
// changes while it is held). A record stays while its pawn exists, also when the pawn drops
// out of the lists for a while (a client reset): it is still held, and must be let go right.
struct Held {
  int how = 0;          // 1 frozen, 2 suspended
  uint8_t physics = 1;  // its Physics before suspending (PHYS_Walking)
  Ref ref;              // the pawn (its address can be reused by a new pawn)
  Ref ctrl;             // the controller we suspended
  steer::State steer;   // suspended: what game/steer.h wrote on it (undone when it is let go)
};
std::unordered_map<uintptr_t, Held> g_held;

// A record whose pawn is gone: its controller (if it still exists) must not stay suspended.
void Forget(const Held& h) {
  if (h.how == 2 && Same(h.ctrl) && CtrlOk(h.ctrl.ptr))
    WriteBit(h.ctrl.ptr, g_sf.suspended, g_sf.suspended_mask, false);
}

void Suspend(uintptr_t pawn, Held& h, bool on) {
  if (on) {  // the caller checked CtrlOk on the pawn's controller
    const uintptr_t ctrl = Field<uintptr_t>(pawn, r.controller);
    if (h.ctrl.ptr && h.ctrl.ptr != ctrl) Forget(h);  // possessed by another controller since
    if (h.how != 2) {
      h.physics = Field<uint8_t>(pawn, g_sf.physics);
      if (h.physics == 0) h.physics = 1;
    }
    h.ctrl = Capture(ctrl);
    WriteBit(ctrl, g_sf.suspended, g_sf.suspended_mask, true);
    if (Field<uint8_t>(pawn, g_sf.physics) != 0)
      core::SafeWrite(pawn + static_cast<uintptr_t>(g_sf.physics.offset), static_cast<uint8_t>(0));
    return;
  }
  Forget(h);  // whatever the pawn's controller is now
  // Physics back only on a live pawn still at PHYS_None: a dead one has the game's death
  // physics (ragdoll, falling) by now. Kill paths let go before setting health 0.
  const bool alive = Field<float>(pawn, r.health) > 0.f && Field<uintptr_t>(pawn, r.controller) != 0;
  if (alive && Field<uint8_t>(pawn, g_sf.physics) == 0)
    core::SafeWrite(pawn + static_cast<uintptr_t>(g_sf.physics.offset), h.physics);
  // No leftover steering: it stops where it is, and its movement model, trackers and
  // acceleration go back to the AI.
  steer::Release(pawn, h.steer);
}

// Game thread: hold a copy still (on) or let it run on our AI (off), the CopyMode way. Called
// again every 500 ms while held: a hit reaction unfreezes a frozen pawn (PLAN Phase 5). Callers
// have checked the pawn (Same).
void Hold(uintptr_t pawn, bool on) {
  auto it = g_held.find(pawn);
  if (it != g_held.end() && !Same(it->second.ref)) {  // gone, or a new pawn at a reused address
    Forget(it->second);
    g_held.erase(it);
    it = g_held.end();
    if (!on) return;  // the held one is gone; a new one at its address was never held
  }
  if (it == g_held.end()) {
    if (!on) {  // not held by us: let go the old way (a no-op on a pawn that is not frozen)
      Freeze(pawn, false);
      return;
    }
    it = g_held.emplace(pawn, Held{}).first;
    it->second.ref = Capture(pawn);
  }
  Held& h = it->second;
  int want = !on ? 0 : (CopyModeNow() == 2 && ResolveSuspend(pawn)) ? 2 : 1;
  // No suspendable controller (not an XAIController, or none): freeze instead. Decided before
  // letting go, so a pawn that cannot be suspended does not flip between the two every 500 ms.
  if (want == 2 && !CtrlOk(Field<uintptr_t>(pawn, r.controller))) want = 1;
  if (h.how && h.how != want) {  // let go the old way first
    if (h.how == 1) Freeze(pawn, false);
    else Suspend(pawn, h, false);
    h.how = 0;
  }
  if (want == 2) Suspend(pawn, h, true);
  else if (want == 1) Freeze(pawn, true);
  h.how = want;
  if (!want) g_held.erase(it);
}

// Game thread, every frame for a suspended copy: its legs follow the other PC's movement
// (game/steer.h). `loc`, `yaw`: where the copy was just put, `section`: the floating section
// `loc` is in (-1: the copy's own); `vel`, `gait`: the other PC's.
void Steer(uintptr_t pawn, const float loc[3], const float vel[3], int32_t yaw, const proto::Gait& gait,
           ULONGLONG now, int section = -1) {
  auto it = g_held.find(pawn);
  if (it == g_held.end() || it->second.how != 2) return;
  steer::Input in;
  std::memcpy(in.loc, loc, sizeof(in.loc));
  std::memcpy(in.vel, vel, sizeof(in.vel));
  in.yaw = yaw;
  in.gait = gait;
  in.section = section;
  steer::Apply(pawn, it->second.steer, in, now);
}
// A suspended copy that could not be put where the other PC has its enemy: it stands.
void Stand(uintptr_t pawn, ULONGLONG now) {
  const float here[3] = {}, still[3] = {};
  proto::Gait braking;
  braking.flags = proto::kGaitAccel | proto::kGaitBraking;
  Steer(pawn, here, still, 0, braking, now);  // standing: the position and the yaw are not used
}
void SteerFrame() { steer::EndFrame(GetTickCount64()); }  // game thread, once per frame

// Game thread: put a copy where the other PC has its enemy. `section`: the sender's floating
// section for `loc` (-1: not sent). `crouch`: how far the sender's enemy crouches, 0 to 1, from
// the same interpolated pose as `loc` (a standing copy is raised by that share of the height
// difference, gait.h CrouchLift). `yaw` null: its rotation is left alone. Returns the floating
// section the copy was put into, or -1 if it was not moved (the enemy is in a floating section
// this game has not shown on this map: moving an actor into a section that does not exist here
// could crash the game, so the copy stays where it is).
int MoveCopy(uintptr_t pawn, uint16_t id, const float loc[3], int section, float crouch, const int32_t* yaw) {
  if (!r.set_loc) return -1;
  const int here = steer::SectionOf(pawn);
  sections::See(here);
  const int to = gait::MoveSection(section, here, sections::Seen(section));
  if (to < 0) {
    static std::unordered_map<uint16_t, int> told;  // enemy -> the section we last logged
    if (told.size() > 256) told.clear();
    auto [it, fresh] = told.try_emplace(id, -1);
    if (fresh || it->second != section) {
      it->second = section;
      LOG_WARN("[combat] enemy #%u is in floating section %d on the other PC, not seen here (our copy in %d): "
               "not moved",
               id, section, here);
    }
    return -1;
  }
  struct Floating {  // Engine.XFloatingMath.XFloatingPosition
    float x, y, z;
    int32_t section;
  } fp{loc[0], loc[1], loc[2] + steer::CrouchLift(pawn, crouch), to};
  call::Params l(*r.set_loc);
  bool set = l.SetAt(0, fp);
  if (!set && to == 0) {  // a 12-byte parameter (not seen): it can only mean the level itself
    struct V { float x, y, z; } v{fp.x, fp.y, fp.z};
    set = l.SetAt(0, v);
  }
  if (!set) return -1;
  call::Invoke(pawn, l);
  if (yaw && r.set_rot) {
    call::Params q(*r.set_rot);
    struct R { int32_t p, y, r; } rr{0, *yaw, 0};
    if (q.SetAt(0, rr)) call::Invoke(pawn, q);
  }
  return to;
}

// Game thread, inside ProcessEvent: a frozen enemy's weapon must not fire (recon 2026-12-12:
// frozen pistol soldiers kept shooting through XWeapon.StandardFire).
bool OnStandardFire(uintptr_t self, uintptr_t /*fn*/, void* /*parms*/) {
  if (r.instigator.offset < 0 || !obj::IsValid(self)) return true;
  uintptr_t inst = 0;
  if (!core::SafeRead(self + static_cast<uintptr_t>(r.instigator.offset), inst) || !inst) return true;
  bool block = g_no_fire.find(inst) != g_no_fire.end();
  if (!block) {
    std::lock_guard lock(g_host_block_mu);
    block = std::find(g_host_block.begin(), g_host_block.end(), inst) != g_host_block.end();
  }
  if (!block) return true;
  std::lock_guard lock(g_mu);
  ++g_status.fire_blocked;
  return false;
}

// Game thread, every frame while we are a connected client.
void ClientFrame() {
  std::vector<Drive> drive;
  std::vector<Ref> frozen;
  uintptr_t pc = 0;
  bool hits_ok = false, paused = false, gate_open = true;
  {
    std::lock_guard lock(g_drive_mu);
    // Once, on the first frame after the client role ended (this callback stays installed; a
    // host's own holds, HostFrame, come later and are not touched here).
    static bool was_on = false;
    if (!g_client_on) {
      if (was_on) {
        was_on = false;
        std::vector<uintptr_t> held;  // let every pawn we hold go (Hold skips the gone ones)
        for (const auto& kv : g_held) held.push_back(kv.first);
        for (const uintptr_t p : held) Hold(p, false);
        g_frozen.clear();
        g_no_fire.clear();
        g_fighting.clear();
        g_gt.clear();
        g_first_seen.clear();
        g_held.clear();
      }
      return;
    }
    was_on = true;
    drive = g_drive;
    frozen = g_frozen;
    pc = g_drive_pc;
    hits_ok = g_drive_hits_ok;
    paused = g_drive_paused;
    gate_open = g_drive_gate_open;
  }
  core::crash::last = "combat.client_frame";
  const ULONGLONG now = GetTickCount64();
  const bool refreeze = now >= g_next_freeze;
  if (refreeze) {
    // The CopyMode 2 grace counts game time only: while the game is paused (a game box such as
    // "Prepare for battle") no AI runs, so a pawn seen then has not drawn its weapon yet (seen
    // 2026-12-12: suspended 23 s before the game ever unpaused).
    static ULONGLONG last_refreeze = 0;
    if (paused && last_refreeze)
      for (auto& kv : g_first_seen) kv.second.t += now - last_refreeze;
    last_refreeze = now;
    g_next_freeze = now + 500;
    g_no_fire.clear();
    // Copies of host enemies the host gave to us (Phase 6) are NOT frozen: a frozen pawn's AI
    // never starts fighting (verified 2026-12-12: frozen from spawn, 0 shots in 60 s; unfrozen,
    // copy #1 fired at once). They fight with our game's own AI (aimed at us, animated) while
    // step 3 below keeps them where the host's enemy is. Every other local enemy stays frozen
    // and silent.
    // Forget fighting marks of pawns that are gone (an address can be reused, PLAN.md Q8).
    std::erase_if(g_fighting, [&](const auto& kv) {
      return std::none_of(frozen.begin(), frozen.end(), [&](const Ref& f) { return f.ptr == kv.first && Same(f); });
    });
    std::erase_if(g_first_seen, [&](const auto& kv) {
      return std::none_of(frozen.begin(), frozen.end(), [&](const Ref& f) { return SameRef(f, kv.second.ref); });
    });
    // Records of pawns that are gone (a live pawn keeps its record even if it left the lists:
    // it is still held, see Held).
    std::erase_if(g_held, [](const auto& kv) {
      if (Same(kv.second.ref)) return false;
      Forget(kv.second);
      return true;
    });
    std::unordered_map<uintptr_t, bool> may_fire;
    for (const Drive& d : drive)
      if (d.targets_client && !d.dead) may_fire[d.local.ptr] = true;
    for (const Ref& f : frozen) {
      if (!Same(f)) continue;
      const bool fights = may_fire.count(f.ptr) != 0;
      if (!fights) g_no_fire[f.ptr] = true;
      if (Field<float>(f.ptr, r.health) <= 0.f || !Field<uintptr_t>(f.ptr, r.controller)) continue;
      const bool was = g_fighting.count(f.ptr) != 0;
      auto fs = g_first_seen.try_emplace(f.ptr, FirstSeen{f, now}).first;
      if (!SameRef(fs->second.ref, f)) fs->second = FirstSeen{f, now};  // a new pawn, same address
      const ULONGLONG first = fs->second.t;
      if (fights && !was) {
        g_fighting[f.ptr] = true;
        Hold(f.ptr, false);
        LOG_INFO("[combat] client: %s fights us now (runs on our AI)", obj::NameOf(f.ptr).c_str());
      } else if (!fights) {
        if (was) {
          g_fighting.erase(f.ptr);
          LOG_INFO("[combat] client: %s no longer fights us (held)", obj::NameOf(f.ptr).c_str());
        }
        // Suspending (CopyMode 2) a pawn from its spawn leaves it empty-handed: a new one runs
        // its own AI a moment first (weapon blocked above, not moved by step 3). Not held yet
        // also means not moved (see InGrace).
        if (CopyModeNow() == 2 && !g_held.count(f.ptr) && now - first < Opt().suspend_delay_ms) continue;
        Hold(f.ptr, true);
      }
    }
    // Every pawn we still hold stays silent, also one that left the lists for a while.
    for (const auto& kv : g_held)
      if (!may_fire.count(kv.first)) g_no_fire[kv.first] = true;
  }
  for (const Drive& d : drive) {
    if (!Same(d.local)) continue;
    const uintptr_t p = d.local.ptr;
    GtCopy& g = g_gt[d.id];
    if (!SameRef(g.local, d.local)) {  // paired with another pawn (or announced again)
      g = GtCopy{};
      g.local = d.local;
    }
    float h = Field<float>(p, r.health), sh = Field<float>(p, r.shield);
    if (!std::isfinite(sh) || sh < 0.f) sh = 0.f;
    const bool alive = h > 0.f && Field<uintptr_t>(p, r.controller) != 0;
    if (d.dead) {  // the host says it died: kill our copy through the game
      // 0.9.3, the wave gate: only while our own wave runs. Killed at our "Prepare for battle"
      // box, the arena would not count it and our wave would start with one enemy too few.
      if (!gate_open) continue;
      if (alive && !g.killed && r.killed_by && obj::IsValid(pc)) {
        g.killed = true;
        Hold(p, false);
        core::SafeWrite(p + static_cast<uintptr_t>(r.health.offset), 0.f);
        call::Params params(*r.killed_by);
        params.Set("EventInstigator", static_cast<uint32_t>(pc));
        const bool ok = call::Invoke(p, params);
        LOG_INFO("[combat] host killed enemy #%u: local copy killed (XKilledBy %s)", d.id, ok ? "called" : "REFUSED");
      }
      continue;
    }
    if (!alive) {
      if (g_held.count(p)) Hold(p, false);  // dead here: its controller must not stay suspended
      // Died here: our lethal hit (the game killed it at once, so the drop was never seen
      // above). Report the rest of its health once; the host's death message follows. Only a
      // real death (health 0) while we are alive: a pawn our game merely unpossessed or tore
      // down (a restart, our own death) must not kill the host's enemy.
      if (!g.killed && g.expect_h > 0.f && !(h > 0.f) && hits_ok) {
        g.killed = true;
        proto::Hit hit;
        hit.seq = ++g_hit_seq;
        hit.id = d.id;
        hit.health_damage = g.expect_h;
        hit.shield_damage = std::max(g.expect_s - sh, 0.f);
        hit.flags = 1;  // it died here: the host may trust the kill (see ApplyHit)
        SendHit(hit);
        g.last_sent = hit.seq;
        LOG_INFO("[combat] client: our hit #%u killed enemy #%u here (%.0f damage sent)", hit.seq, d.id,
                 hit.health_damage);
        std::lock_guard lock(g_mu);
        ++g_status.hits_applied;
        g_kill_sent[d.id] = hit.seq;  // until the host answers it, this enemy gets no other pawn (Pair)
      }
      continue;
    }
    // 1. Our own hits: a drop below what we last knew.
    if (g.expect_h >= 0.f) {
      const float dh = g.expect_h - h, ds = g.expect_s - sh;
      if (dh > 0.5f || ds > 0.5f) {
        proto::Hit hit;
        hit.seq = ++g_hit_seq;
        hit.id = d.id;
        hit.health_damage = std::max(dh, 0.f);
        hit.shield_damage = std::max(ds, 0.f);
        hit.flags = 0;
        SendHit(hit);
        g.last_sent = hit.seq;
        if (!d.targets_client && g_held.count(p)) Hold(p, true);  // the hit reaction just unfroze it
        {
          std::lock_guard lock(g_mu);
          ++g_status.hits_applied;  // client: hits sent
        }
      }
    }
    g.expect_h = h;
    g.expect_s = sh;
    // 2. The host's health once it has seen all our hits (until then keep our lowered value).
    if (d.acked >= g.last_sent && d.health > 0.f &&
        (std::fabs(d.health - h) > 0.5f || std::fabs(d.shield - sh) > 0.5f)) {
      core::SafeWrite(p + static_cast<uintptr_t>(r.health.offset), d.health);
      core::SafeWrite(p + static_cast<uintptr_t>(r.shield.offset), d.shield);
      g.expect_h = d.health;
      g.expect_s = d.shield;
    }
    // 3. Position: the host's track 100 ms in the past on the host's clock (game/interp.h, the
    // same smoothing as the player puppet); before the first state, the spawn position.
    if (d.samples > 0 && r.set_loc && r.set_rot) {
      float loc[3];
      int32_t yaw = d.b.yaw;
      float crouch = d.crouched ? 1.f : 0.f;  // with the position below: both from one pose
      int section = d.section;                // and the floating section `loc` is in
      Pose pose;
      if (d.track.Sample(net::NowMs(), pose)) {
        std::memcpy(loc, pose.loc, sizeof(loc));
        yaw = pose.yaw;
        crouch = pose.crouch;
        section = pose.section;
      } else {
        std::memcpy(loc, d.b.loc, sizeof(loc));
      }
      if (!d.targets_client && !g_held.count(p)) continue;  // not held yet (CopyMode 2 grace)
      if (d.targets_client) {
        // We own this enemy (protocol 5): our copy fights by itself and the host's pawn follows
        // it, so the host's position is our own echoed back. Teleporting it every frame kept it
        // falling and it never shot (seen 2026-12-12). Only a real desync (far apart for a
        // while) is corrected, at most every 3 s.
        // 0.9.3: the host now sends our own reports back for an enemy we lead, in every section
        // (before: only on the deck), so this only compares with the host's own pawn in the
        // first moments of a hand-over. Never across two floating sections (their numbers are
        // not comparable), and never while the game is paused (nothing moves then: in the
        // two-PC run of 2026-12-12 this fired every 3 s for as long as the host sat at its
        // "Prepare for battle" box). The numbers are logged to find out why if it shows again.
        float cur[3] = {};
        core::SafeCopy(cur, reinterpret_cast<const void*>(p + static_cast<uintptr_t>(r.loc.offset)), 12);
        const int here = steer::SectionOf(p);
        if (paused || std::max(here, 0) != std::max(section, 0)) continue;
        const float d2 = Dist2(cur, loc);
        if (d2 < kDesyncSnap * kDesyncSnap || now - g.last_snap < 3000) continue;
        g.last_snap = now;
        LOG_WARN("[combat] client: our copy of enemy #%u is %.0f units from the host's: moved back (ours %.0f "
                 "%.0f %.0f, the host's %.0f %.0f %.0f, floating section %d)",
                 d.id, std::sqrt(d2), cur[0], cur[1], cur[2], loc[0], loc[1], loc[2], here);
      }
      // A copy that fights us turns to aim at us itself; only the held ones copy the yaw.
      const int moved_to = MoveCopy(p, d.id, loc, section, crouch, d.targets_client ? nullptr : &yaw);
      if (d.targets_client) continue;
      if (d.riding) {  // 0.11.0: on a skyline on the host: placed along it, no steps on the ground
        Stand(p, now);
        continue;
      }
      if (moved_to >= 0) {
        WriteVelocity(p, d.vel);                              // CopyMode 1
        Steer(p, loc, d.vel, yaw, d.gait, now, moved_to);     // CopyMode 2
      } else {
        Stand(p, now);  // not moved (a floating section not seen here): it must not walk on the spot
      }
    }
  }
}

void ClientReset(const char* why) {
  g_client_vanish = {};
  if (!g_copies.empty() || !g_locals.empty())
    SetLast("client: forgetting %zu host enemies, %zu local (%s)", g_copies.size(), g_locals.size(), why);
  g_copies.clear();
  g_locals.clear();
  g_lorder.clear();
  g_lranks.Clear();
  g_prekills.clear();
  g_next_local_scan = 0;  // find (and freeze) the local enemies again at once
  {
    std::lock_guard lock(g_mu);
    g_kill_sent.clear();
    g_hit_log.Clear();  // hits on copies that are gone
    g_status.waiting = 0;
  }
  std::lock_guard lock(g_drive_mu);
  g_drive.clear();
}

// Sampler thread, every tick: a local enemy the game saw killed (XGameInfo.Killed) while no host
// enemy was paired with it is remembered as a pre-kill (see PreKill). A pawn that only vanished
// or was torn down (a restart, a load) is not a kill.
void NotePreKills() {
  for (LocalEnemy& l : g_locals) {
    if (l.death_noted) continue;
    const bool gone = !Same(l.ref);
    if (!gone && Field<float>(l.ref.ptr, r.health) > 0.f && Field<uintptr_t>(l.ref.ptr, r.controller)) continue;
    {
      std::lock_guard lock(g_mu);
      if (!g_killers.Has(l.ref.ptr)) continue;  // not (or not yet) a kill the game saw
    }
    l.death_noted = true;
    if (std::any_of(g_copies.begin(), g_copies.end(), [&](const auto& kv) { return SameRef(kv.second.local, l.ref); }))
      continue;  // paired: its death goes the normal way (our Hit, or the host killed it)
    if (g_prekills.size() >= kMaxPreKills) g_prekills.erase(g_prekills.begin());
    g_prekills.push_back({l.archetype, l.order, l.key, l.rank});
    SetLast("client: %s #%u died here before the host's game had it: it will be killed there when it appears",
            l.archetype.c_str(), l.order);
  }
}

// Sampler thread: local enemy pawns (same test as the host's Scan). Returns how many live local
// enemies vanished (destroyed without dying first) and how many old ones are still alive.
struct LocalScan {
  int vanished = 0, kept = 0;
};
LocalScan ScanLocal(const std::string& map) {
  static std::unordered_map<uintptr_t, bool> pawn_class;
  if (pawn_class.size() > 8192) pawn_class.clear();
  LocalScan out;
  std::erase_if(g_locals, [&](const LocalEnemy& l) {
    const bool gone = !Same(l.ref);
    if (!gone && Field<float>(l.ref.ptr, r.health) > 0.f && Field<uintptr_t>(l.ref.ptr, r.controller)) return false;
    bool killed = false;  // XGameInfo.Killed saw it die here (OnKilled runs in both roles)
    {
      std::lock_guard lock(g_mu);
      killed = g_killers.Erase(l.ref.ptr);
    }
    if (gone) {
      // Destroyed while alive at the last scan. A copy the host had killed, or one our game
      // killed and destroyed between two scans (gibbed), is not a vanish.
      const bool host_kill = std::any_of(g_copies.begin(), g_copies.end(), [&](const auto& kv) {
        return kv.second.dead && kv.second.local.ptr == l.ref.ptr;
      });
      if (!host_kill && !killed) ++out.vanished;
    }
    return true;
  });
  out.kept = static_cast<int>(g_locals.size());
  for (uintptr_t o : obj::Snapshot()) {
    if (!o) continue;
    const uintptr_t c = obj::ClassOf(o);
    if (!c) continue;
    auto it = pawn_class.find(c);
    if (it == pawn_class.end()) it = pawn_class.emplace(c, ue::reflection::IsA(c, r.xpawn)).first;
    if (!it->second) continue;
    if (!IsEnemyController(Field<uintptr_t>(o, r.controller))) continue;
    if (Field<float>(o, r.health) <= 0.f) continue;
    if (std::any_of(g_locals.begin(), g_locals.end(), [&](const LocalEnemy& l) { return l.ref.ptr == o; }))
      continue;
    if (obj::NameOf(obj::Outermost(o)) != map) continue;
    // 0.11.0: our own player's ally (a tear's Patriot we opened, an enemy we possessed before the
    // host's game had it) is not a copy of a host enemy: leave it to our game.
    if (foe::Judge(FoeOf(o)) == foe::Side::Ally) {
      static std::vector<Ref> told;
      if (std::none_of(told.begin(), told.end(), [&](const Ref& t) { return SameRef(t, Capture(o)); })) {
        if (told.size() > 64) told.clear();
        told.push_back(Capture(o));
        LOG_INFO("[combat] client: %s is our player's ally: not an enemy copy, left alone", obj::NameOf(o).c_str());
      }
      continue;
    }
    LocalEnemy l;
    l.ref = Capture(o);
    if (!l.ref.ptr) continue;
    const uintptr_t arch = Field<uintptr_t>(o, r.archetype);
    l.archetype = obj::IsValid(arch) ? obj::PathOf(arch) : "?";
    l.order = g_lorder[l.archetype]++;
    const Origin origin = OriginOf(o);
    l.key = origin.Key();
    l.rank = g_lranks.Take(l.key);
    g_locals.push_back(l);
    SetLast("client: local enemy %s (%s #%u)", obj::NameOf(o).c_str(), l.archetype.c_str(), l.order);
  }
  return out;
}

// Sampler thread: give every unpaired live host enemy a free local pawn of its archetype.
void Pair(ULONGLONG now) {
  for (LocalEnemy& l : g_locals) l.paired = false;
  for (auto& [id, c] : g_copies) {
    if (!c.local.ptr) continue;
    if (c.dead) {  // its pawn is about to be killed by the game thread: never reuse it
      auto it = std::find_if(g_locals.begin(), g_locals.end(), [&](const LocalEnemy& l) { return l.ref.ptr == c.local.ptr; });
      if (it != g_locals.end()) it->paired = true;
      continue;
    }
    if (!Same(c.local)) {  // the pawn is gone: pair again
      c.local = {};
      continue;
    }
    // A copy that died here (our lethal hit) stays paired until the host's death message:
    // never hand the host enemy to another pawn meanwhile.
    auto it = std::find_if(g_locals.begin(), g_locals.end(), [&](const LocalEnemy& l) { return l.ref.ptr == c.local.ptr; });
    if (it != g_locals.end()) it->paired = true;
  }
  // Same spawner and rank first (0.11.0), then the same archetype and spawn order, then any
  // order (foe::Matches). A host enemy that died before our game spawned its copy still claims
  // one (it is killed at once), or our wave never ends.
  static const char* const kPassName[foe::kPasses] = {"same spawner", "same order", "same order, other spawner",
                                                      "other order"};
  for (int pass = 0; pass < foe::kPasses; ++pass) {
    for (auto& [id, c] : g_copies) {
      if (c.local.ptr || (c.dead && c.ever_paired)) continue;
      // 0.9.3: we killed our copy of it and the host has not answered that hit yet (it waits
      // there until the host's wave runs, see the wave gate). Its pawn here is gone for good:
      // it must not take another one (a later enemy's), which the host's answer would then kill.
      if (!c.dead && c.kill_seq && c.acked < c.kill_seq) continue;
      // 0.9.3: a host enemy that is dead already only takes its own counterpart (same spawn
      // order). It can wait a long time now (until our wave runs), and must never take an
      // enemy of a later wave.
      if (c.dead && pass == foe::kPasses - 1) continue;
      const foe::Who host{c.archetype, c.order, foe::Key(c.level, c.spawner), c.rank};
      for (LocalEnemy& l : g_locals) {
        if (l.paired || !foe::Matches(host, foe::Who{l.archetype, l.order, l.key, l.rank}, pass)) continue;
        // Never a pawn that is already dead (killed this second, not yet pruned by ScanLocal).
        if (!Same(l.ref) || Field<float>(l.ref.ptr, r.health) <= 0.f ||
            !Field<uintptr_t>(l.ref.ptr, r.controller))
          continue;
        l.paired = true;
        c.local = l.ref;
        c.ever_paired = true;
        c.paired_at = now;  // the caller's clock: ClientTick compares it with its own `now`
        SetLast("client: host enemy #%u paired with %s (%s)", id, obj::NameOf(l.ref.ptr).c_str(), kPassName[pass]);
        break;
      }
    }
  }
}

void HandleHostMessages(const std::string& map) {
  const ULONGLONG now = GetTickCount64();
  for (const auto& m : net::TakeGame()) {
    {
      std::lock_guard lock(g_mu);
      ++g_status.msgs_received;
    }
    const auto type = proto::PeekType(m.data(), m.size());
    if (!type) continue;
    switch (*type) {
      case proto::Type::EnemySpawn: {
        proto::EnemySpawn e;
        if (!proto::Decode(m.data(), m.size(), e)) break;
        Copy& c = g_copies[e.id];
        const bool fresh = c.id == 0;
        c.id = e.id;
        c.archetype = e.archetype;
        c.order = e.order;
        c.spawner = e.spawner;
        c.level = e.level;
        c.rank = e.rank;
        c.health_max = e.health_max;
        c.dead = false;
        if (c.samples == 0) c.section = e.section;
        if (c.samples == 0) {
          c.b.t = now;
          std::memcpy(c.b.loc, e.loc, sizeof(c.b.loc));
          c.b.yaw = e.yaw;
          c.a = c.b;
          c.samples = 1;
        }
        if (fresh) SetLast("client: host enemy #%u %s #%u", e.id, e.archetype.c_str(), e.order);
        break;
      }
      case proto::Type::EnemyStates: {
        proto::EnemyStates b;
        if (!proto::Decode(m.data(), m.size(), b)) break;
        const uint32_t recv_ms = m.recv_ms;  // arrival, not this tick (interpolation)
        {
          // The host has taken our hits up to these: they need not be sent again after a rejoin.
          std::lock_guard lock(g_mu);
          for (const auto& e : b.enemies) g_hit_log.Acked(e.id, e.last_hit_seq);
        }
        for (const auto& e : b.enemies) {
          auto it = g_copies.find(e.id);
          if (it == g_copies.end() || it->second.dead) continue;
          Copy& c = it->second;
          c.a = c.b;
          c.b.t = now;
          std::memcpy(c.b.loc, e.loc, sizeof(c.b.loc));
          c.b.yaw = e.yaw;
          c.samples = std::min(c.samples + 1, 2);
          c.health = e.health;
          c.shield = e.shield;
          c.acked = e.last_hit_seq;
          std::memcpy(c.vel, e.vel, sizeof(c.vel));
          c.gait = e.gait;
          c.crouched = (e.flags & proto::kEnemyCrouched) != 0;
          c.riding = (e.flags & proto::kEnemyRiding) != 0;
          c.section = e.section;
          Pose pose;
          std::memcpy(pose.loc, e.loc, sizeof(pose.loc));
          pose.yaw = e.yaw;
          pose.crouch = c.crouched ? 1.f : 0.f;  // in step with the location
          pose.section = e.section;  // a change of section is a jump, never a blend (interp.h)
          c.track.Push(b.time_ms, recv_ms, pose);
          const bool hf = (e.flags & proto::kEnemyFriendly) != 0;
          if (hf != c.host_friendly) {
            c.host_friendly = hf;
            if (hf && !c.possessed) SetNotice("The host possessed enemy #%u", e.id);
          }
          const bool tc = (e.flags & proto::kEnemyTargetsClient) != 0;
          if (tc != c.targets_client) {
            c.targets_client = tc;
            SetLast("client: host enemy #%u %s", e.id, tc ? "now targets us (may fire)" : "no longer targets us");
          }
        }
        break;
      }
      case proto::Type::EnemyDeath: {
        proto::EnemyDeath d;
        if (!proto::Decode(m.data(), m.size(), d)) break;
        auto it = g_copies.find(d.id);
        if (it == g_copies.end() || it->second.dead) break;
        it->second.dead = true;
        it->second.dead_at = now;
        {
          std::lock_guard lock(g_mu);
          ++g_status.deaths_sent;  // client: deaths received
          if (d.killer == 1) ++g_status.kills_by_client;
          g_hit_log.Forget(d.id);
        }
        SetLast("client: host enemy #%u died (killer %s)", d.id,
                d.killer == 1 ? "us" : d.killer == 0 ? "host" : "other");
        break;
      }
      case proto::Type::WaveState: {
        proto::WaveState w;
        if (!proto::Decode(m.data(), m.size(), w)) break;
        {
          std::lock_guard lock(g_mu);
          g_status.wave = w.wave;
          g_status.wave_phase = w.phase;
          g_status.wave_left = w.enemies_left;
        }
        NoteOtherWave(GameWaveOf(w), "host");
        break;
      }
      case proto::Type::PlayerEvent: {
        proto::PlayerEvent ev;
        if (proto::Decode(m.data(), m.size(), ev)) HandlePlayerEvent(ev, false, map);
        break;
      }
      case proto::Type::Roster: {
        // 0.11.0: every enemy alive on the host (a session started or was picked up again, or
        // the host replaced its list). A copy of ours that is not on it died while we could
        // not hear the host: it dies here the usual way (ClientFrame, once our wave runs).
        proto::Roster part;
        if (!proto::Decode(m.data(), m.size(), part) || !g_roster_in.Add(part)) break;
        std::vector<uint16_t> held;
        for (const auto& [id, c] : g_copies)
          if (!c.dead) held.push_back(id);
        const resume::RosterDiff diff =
            resume::ReadRoster(held, g_roster_in.Ids(), g_roster_in.Epoch(), g_roster_epoch);
        g_roster_epoch = g_roster_in.Epoch();
        if (diff.replaced) {
          ClientReset("the host's enemy list was replaced");
          break;
        }
        for (const uint16_t id : diff.died) {
          Copy& c = g_copies[id];
          c.dead = true;
          c.dead_at = now;
          std::lock_guard lock(g_mu);
          ++g_status.deaths_sent;
          ++g_status.roster_died;
          g_hit_log.Forget(id);
        }
        if (!diff.died.empty())
          SetLast("client: %zu of our copies are of enemies that died on the host while the link was down "
                  "(%zu alive there)", diff.died.size(), g_roster_in.Ids().size());
        else if (!held.empty())
          SetLast("client: the host's list of %zu enemies matches the %zu copies kept here", g_roster_in.Ids().size(),
                  held.size());
        break;
      }
      default:
        break;
    }
  }
}

// Sampler thread: our copies of the enemies we own, as our game moves them (protocol 5).
void SendOwned() {
  proto::OwnedStates os;
  os.time_ms = net::NowMs();
  auto flush = [&] {
    if (os.enemies.empty()) return;
    net::SendGame(proto::Encode(os), false);
    os.enemies.clear();
  };
  for (const auto& [id, c] : g_copies) {
    if (c.dead || !c.ours || !c.local.ptr || !Same(c.local)) continue;
    const uintptr_t p = c.local.ptr;
    if (!(Field<float>(p, r.health) > 0.f)) continue;
    proto::OwnedEntry o;
    o.id = id;
    ReadVec(p, r.loc, o.loc);
    int32_t rot[3] = {};
    core::SafeCopy(rot, reinterpret_cast<const void*>(p + static_cast<uintptr_t>(r.rot.offset)), 12);
    o.yaw = rot[1];
    ReadVec(p, r.velocity, o.vel);
    // Protocol 7: how our copy walks (for the host's held pawn), its crouch and its section.
    const steer::Walk walk = steer::Read(p, true);
    o.gait = walk.gait;
    o.section = gait::WireSection(walk.section);
    sections::See(walk.section);
    if (walk.crouched) o.flags |= proto::kEnemyCrouched;
    if (Riding(p)) o.flags |= proto::kEnemyRiding;
    os.enemies.push_back(o);
    if (os.enemies.size() == proto::kMaxEnemiesPerPacket) flush();
  }
  flush();
}

// `has_pawn` false: a short gap (death screen, loading) keeps everything; host messages are
// still handled (a reliable message taken late is better than one dropped) and the game thread
// keeps applying host deaths, but nothing local is scanned, paired or reported.
// `connected` false: the link is down and the host is expected back (game/resume.h): the copies
// stay as they are, held, and our hits are written down for later.
void ClientTick(const PlayerSnapshot& s, bool has_pawn, uint32_t session, bool connected, bool resumed) {
  if (!s.map.empty() && s.map != g_map) {
    ClientReset("map change");
    g_map = s.map;
  }
  // 0.11.0: a new session, before any of its messages is read. One that continues the last
  // (the same host run, net::Status::resumed) keeps the copies, and every hit the host has not
  // answered goes again in the order it was made; any other session starts from nothing.
  if (connected && session != g_client_session) {
    const bool first = g_client_session == 0;
    g_client_session = session;
    if (!resumed) {
      if (!first) ClientReset("a new session");
      g_roster_epoch = -1;
      g_roster_in = {};
      std::lock_guard lock(g_mu);
      g_hit_log.Clear();
      g_hits_hold = false;
    } else {
      size_t again = 0, copies = 0;
      for (const auto& [id, c] : g_copies)
        if (!c.dead) ++copies;
      {
        std::lock_guard lock(g_mu);  // SendHit waits here: no new hit overtakes the old ones
        for (const resume::SentHit& h : g_hit_log.Unanswered()) {
          proto::Hit hit;
          hit.seq = h.seq;
          hit.id = h.id;
          hit.health_damage = h.health_damage;
          hit.shield_damage = h.shield_damage;
          hit.flags = h.flags;
          net::SendGame(proto::Encode(hit), true);
          ++again;
        }
        g_hits_hold = false;
        ++g_status.resumes;
        g_status.hits_resent += static_cast<uint32_t>(again);
      }
      if (copies || again)
        SetNotice("the link to the host is back: the fight goes on (%zu copies kept, %zu of our hits sent again)",
                  copies, again);
      else  // no fight (the hub, the box): seen 2026-12-14, "the fight goes on" read oddly there
        SetNotice("the link to the host is back");
    }
  }
  if (!connected) {
    std::lock_guard lock(g_mu);
    g_hits_hold = true;
  }
  HandleHostMessages(s.map);
  const ULONGLONG now = GetTickCount64();
  // Protocol 7: our game's own wave counter goes to the host (on a change, and to a new host).
  {
    const arena::GameWave game = arena::ReadGameWave(s.has_pc ? s.pc : 0);
    // g_game_sent is shared with the host role: a new session starts from nothing, so the first
    // value is logged and sent again (0.9.0 lost the log line after a role switch on one map).
    if (session != g_game_sent_session) g_game_sent = {};
    if (!game.SameWave(g_game_sent) || session != g_game_sent_session) {
      if (game.known && !game.SameWave(g_game_sent))  // every change, also of the enemies left
        LOG_INFO("[combat] the game's wave counter: wave %d of %d, %s, %d enemies left", game.wave, game.waves,
                 game.active ? "active" : "not active", game.left);
      g_game_sent = game;
      g_game_sent_session = session;
      proto::WaveState w;
      w.arena = s.map;
      FillGameWave(w, game);
      net::SendGame(proto::Encode(w), true);
    }
    std::lock_guard lock(g_mu);
    g_status.game = game;
  }
  if (has_pawn) NotePreKills();
  if (has_pawn && now >= g_next_local_scan) {
    g_next_local_scan = now + 1000;
    const LocalScan ls = ScanLocal(s.map);
    // Our arena was reset by the game (death menu, pause menu): every live local enemy vanished
    // at once, none killed by the host. Ask the host to restart too, unless this is the restart
    // we are already doing (it asked, or our button). Our copies stay: they pair with the new
    // wave's pawns until the host's own reset (EnemiesReset) replaces them.
    if (ls.vanished >= 2 && ls.kept == 0) {
      if (now < g_restart_quiet_until || now < g_expect_reset_until) {
        g_expect_reset_until = 0;
        LOG_INFO("[combat] client: our arena was reset (%d enemies), as expected after the restart", ls.vanished);
      } else if (gate::Reloading(g_reload, now)) {
        LOG_INFO("[combat] client: our %d enemies went with the world the game loaded again (a checkpoint, or "
                 "the way to the hub): not an arena restart", ls.vanished);
      } else {
        g_client_vanish = {now, ls.vanished, s.pc};  // judged below, once a new controller had time to show
      }
    }
  }
  // 0.11.1: an arena restart only if no load came with it (seen 2026-12-14: Restart Checkpoint to
  // the hub told the host to restart its wave). No controller (loading): wait for one.
  if (g_client_vanish.at && s.has_pc) {
    const int n = g_client_vanish.count;
    const bool reload = gate::Reloading(g_reload, now) || s.pc != g_client_vanish.pc;
    const bool expected = now < g_restart_quiet_until || now < g_expect_reset_until;  // learned meanwhile
    if (reload) {
      LOG_INFO("[combat] client: our %d enemies went with the world the game loaded again (a checkpoint, or "
               "the way to the hub): not an arena restart", n);
      g_client_vanish = {};
    } else if (now - g_client_vanish.at >= kRestartDecideMs) {
      g_client_vanish = {};
      if (expected) {
        g_expect_reset_until = 0;
        LOG_INFO("[combat] client: our arena was reset (%d enemies), as expected after the restart", n);
      } else {
        g_restart_quiet_until = now + kRestartQuietMs;
        SendEvent(proto::PlayerEventKind::WaveRestart, s.map, 0);
        SetNotice("the arena restarted here (%d enemies reset): the host is told to restart too", n);
      }
    }
  }
  // 0.9.3: our wave gate, our lethal hits the host has not answered yet, and which of the
  // enemies given to us we lead right now.
  UpdateGate(s.has_pc ? s.pc : 0, !g_locals.empty(), now);
  {
    std::lock_guard lock(g_mu);
    std::erase_if(g_kill_sent, [](const auto& kv) { return !g_copies.count(kv.first); });
    for (auto& [id, c] : g_copies) {
      const auto k = g_kill_sent.find(id);
      c.kill_seq = k == g_kill_sent.end() ? 0 : k->second;
    }
  }
  TrackPossession(now);
  for (auto& [id, c] : g_copies) c.ours = (c.targets_client || c.possessed) && g_gate.open;
  // Pre-kills: the host's game has the enemy now. It dies there too (the host applies the hit
  // once its own wave runs), and its entry here never takes one of our pawns.
  for (auto pk = g_prekills.begin(); pk != g_prekills.end();) {
    const auto hit_it = std::find_if(g_copies.begin(), g_copies.end(), [&](const auto& kv) {
      const Copy& c = kv.second;
      if (c.dead || c.local.ptr || c.ever_paired || c.kill_seq) return false;
      const foe::Who host{c.archetype, c.order, foe::Key(c.level, c.spawner), c.rank};
      const foe::Who here{pk->archetype, pk->order, pk->key, pk->rank};
      return foe::Matches(host, here, 0) || foe::Matches(host, here, 1);
    });
    if (hit_it == g_copies.end()) {
      ++pk;
      continue;
    }
    proto::Hit hit;
    hit.seq = ++g_hit_seq;
    hit.id = hit_it->first;
    hit.health_damage = std::max(hit_it->second.health_max, 1.f);
    hit.flags = 1;
    SendHit(hit);
    hit_it->second.kill_seq = hit.seq;
    {
      std::lock_guard lock(g_mu);
      g_kill_sent[hit.id] = hit.seq;
      ++g_status.hits_applied;
    }
    LOG_INFO("[combat] client: host enemy #%u is the %s #%u we killed here before the host had it: killed there "
             "too (hit #%u)", hit.id, pk->archetype.c_str(), pk->order, hit.seq);
    pk = g_prekills.erase(pk);
  }
  if (has_pawn) {
    Pair(now);
    SendOwned();
  }
  std::vector<Drive> drive;
  int alive = 0, paired = 0;
  for (const auto& [id, c] : g_copies) {
    if (!c.dead) ++alive;
    if (!c.local.ptr) continue;
    if (!c.dead) ++paired;
    Drive d;
    d.id = id;
    d.local = c.local;
    d.a = c.a;
    d.b = c.b;
    d.samples = c.samples;
    d.health = c.health;
    d.shield = c.shield;
    d.acked = c.acked;
    d.dead = c.dead;
    d.targets_client = c.ours;
    std::memcpy(d.vel, c.vel, sizeof(d.vel));
    d.gait = c.gait;
    d.crouched = c.crouched;
    d.riding = c.riding;
    d.section = c.section;
    d.track = c.track;
    drive.push_back(d);
  }
  // Dead host enemies stay a few seconds (so the game thread sees `dead` and kills the copy);
  // one that never had a copy waits up to 2 minutes for our game to spawn it.
  int waiting = 0;
  for (auto it = g_copies.begin(); it != g_copies.end();) {
    Copy& c = it->second;
    // 0.9.3, the wave gate: the host's kill is applied to our copy only while our wave runs
    // (ClientFrame), so until then the entry stays, with its pawn reserved, and its clock
    // starts when the gate opens.
    // Only while the kill is still owed here: its pawn lives, or it never had one (its
    // counterpart has not spawned here yet). One already dead here goes by the clock below.
    if (c.dead && !g_gate.open &&
        (!c.ever_paired || (c.local.ptr && Same(c.local) && Field<float>(c.local.ptr, r.health) > 0.f &&
                            Field<uintptr_t>(c.local.ptr, r.controller)))) {
      c.dead_at = now;
      ++waiting;
      ++it;
      continue;
    }
    // Paired: 3 s after the later of death and pairing (a copy claimed late must keep its
    // pawn reserved until the game thread has killed it). Never paired: up to 2 minutes.
    const ULONGLONG since = c.ever_paired ? std::max(c.dead_at, c.paired_at) : c.dead_at;
    const ULONGLONG keep = c.ever_paired ? 3000 : 120000;
    if (c.dead && now - since > keep) it = g_copies.erase(it);
    else ++it;
  }
  std::vector<Ref> frozen;
  for (const LocalEnemy& l : g_locals) frozen.push_back(l.ref);
  {
    std::lock_guard lock(g_drive_mu);
    g_drive = std::move(drive);
    g_frozen = std::move(frozen);
    g_client_on = true;
    g_drive_pc = s.pc;
    g_drive_hits_ok = has_pawn && s.has_health && s.health > 0.f;
    g_drive_paused = kismet::GamePaused(s.pc);
    g_drive_gate_open = g_gate.open;
  }
  {
    static int told = 0;
    if (waiting != told && (waiting == 0 || told == 0))
      SetLast(waiting ? "the host's kills wait until the wave runs here" : "the wave runs here: the host's kills are applied");
    told = waiting;
  }
  std::lock_guard lock(g_mu);
  g_status.waiting = waiting;
  g_status.tracked = static_cast<int>(g_locals.size());
  g_status.alive = alive;
  g_status.spawns_sent = static_cast<uint32_t>(paired);  // client: paired copies
}

// Host role, game thread, every frame: our pawns of enemies the client owns follow the client's
// copy (frozen, weapon blocked by OnStandardFire, moved 100 ms in the past between the two
// newest reports). A pawn that leaves the list (back to us, reports stale, dead) is unfrozen.
std::unordered_map<uintptr_t, Ref> g_host_frozen;  // game thread
ULONGLONG g_host_next_freeze = 0;                   // game thread
void HostFrame() {
  std::vector<HostDrive> drive;
  bool on = false;
  {
    std::lock_guard lock(g_host_drive_mu);
    drive = g_host_drive;
    on = g_host_drive_on;
  }
  core::crash::last = "combat.host_frame";
  const ULONGLONG now = GetTickCount64();
  const bool refreeze = now >= g_host_next_freeze;  // a hit reaction unfreezes (PLAN Phase 5)
  if (refreeze) g_host_next_freeze = now + 500;
  std::unordered_map<uintptr_t, bool> keep;
  if (on) {
    for (const HostDrive& d : drive) {
      if (!Same(d.ref)) continue;
      const uintptr_t p = d.ref.ptr;
      if (!(Field<float>(p, r.health) > 0.f) || !Field<uintptr_t>(p, r.controller)) continue;
      keep[p] = true;
      auto held = g_host_frozen.find(p);
      // A different pawn at a remembered address (the old one was destroyed and the memory
      // reused, PLAN.md Q8) is a new pawn to freeze, not one we already hold.
      if (held == g_host_frozen.end() || !SameRef(held->second, d.ref)) {
        g_host_frozen[p] = d.ref;
        Hold(p, true);  // Hold itself starts over for a new pawn at a reused address
        LOG_INFO("[combat] host: enemy #%u follows the client's copy (held, copy mode %d)", d.id, CopyModeNow());
      } else if (refreeze) {
        Hold(p, true);
      }
      Pose pose;
      if (!r.set_loc || !r.set_rot || !d.track.Sample(net::NowMs(), pose)) continue;
      const int moved_to = MoveCopy(p, d.id, pose.loc, pose.section, pose.crouch, &pose.yaw);
      if (moved_to < 0) {
        Stand(p, now);  // not moved (a floating section not seen here): it must not walk on the spot
        continue;
      }
      WriteVelocity(p, d.vel);                                         // CopyMode 1
      Steer(p, pose.loc, d.vel, pose.yaw, d.gait, now, moved_to);      // CopyMode 2
    }
  }
  for (auto it = g_host_frozen.begin(); it != g_host_frozen.end();) {
    if (keep.count(it->first)) {
      ++it;
      continue;
    }
    if (Same(it->second)) {
      Hold(it->first, false);
      LOG_INFO("[combat] host: %s runs on our AI again", obj::NameOf(it->first).c_str());
    } else if (auto h = g_held.find(it->first); h != g_held.end() && !Same(h->second.ref)) {
      Forget(h->second);  // destroyed: only its controller may need letting go
      g_held.erase(h);
    }
    it = g_host_frozen.erase(it);
  }
}

void HostOff() {
  std::lock_guard lock(g_host_drive_mu);
  g_host_drive_on = false;
  g_host_drive.clear();
}

// Both roles, sampler thread: tell the other PC when our player dies and comes back.
void TrackLife(const PlayerSnapshot& s) {
  static int votes = 0;  // samples in a row that disagree with g_life
  // What becomes of our pawn when we die (PLAN.md open question): logged, nothing depends on it.
  static Ref dead_pawn;
  static bool gone_logged = false;
  const bool alive = s.has_pawn && s.has_health && s.health > 0.f;
  const int life = alive ? 1 : 0;
  const ULONGLONG now = GetTickCount64();
  if (g_life == -1) {
    g_life = life;
    votes = 0;
    return;
  }
  if (g_life == 0 && dead_pawn.ptr && !gone_logged && !Same(dead_pawn)) {
    gone_logged = true;
    LOG_INFO("[combat] dead: our pawn was destroyed %.1f s after we died",
             static_cast<double>(now - g_dead_since) / 1000.0);
  }
  // "No pawn" also happens in menus and loading screens: only report a death we saw (health
  // reached 0), and a respawn after one.
  if (life == g_life || (life == 0 && !(s.has_pawn && s.has_health))) {
    votes = 0;
    return;
  }
  // A pawn can read 0 health for a sample while it is being set up: 3 samples (150 ms) in a row.
  if (++votes < 3) return;
  votes = 0;
  g_life = life;
  proto::PlayerEvent ev;
  ev.kind = alive ? proto::PlayerEventKind::Respawned : proto::PlayerEventKind::Died;
  {
    const bool host = net::GetStatus().hosting;
    std::lock_guard lock(g_mu);
    ev.wave = host ? g_wave : g_status.wave;
  }
  ev.map = s.map;
  net::SendGame(proto::Encode(ev), true);
  if (!alive) {
    g_dead_since = now;
    dead_pawn = Capture(s.pawn);
    gone_logged = false;
    SetLast("we died");
    return;
  }
  Calm(now, "we came back from the death screen");
  const char* pawn = !dead_pawn.ptr                                   ? "pawn at death not known"
                     : (s.pawn == dead_pawn.ptr && Same(dead_pawn))  ? "the same pawn"
                     : Same(dead_pawn)                                ? "a new pawn; the old one still exists"
                                                                      : "a new pawn; the old one is gone";
  SetLast("we are alive again after %.1f s (%s)", static_cast<double>(now - g_dead_since) / 1000.0, pawn);
  dead_pawn = {};
}

// Both roles, sampler thread: the damage log. When our player is hit, say who did it
// (XPawn.LastDamager) and how that enemy is held here. An enemy this PC's AI runs against our
// player may hurt us (a melee enemy given to the client must: PLAN.md Phase 6); a copy that only
// follows the other PC (frozen or suspended, weapon blocked) must not.
void TrackDamage(const PlayerSnapshot& s, bool we_host) {
  static Ref pawn;
  static float last_h = -1, last_s = -1;
  static uint8_t last_info[128] = {};
  static ULONGLONG next_log = 0;
  static uint32_t skipped = 0;
  if (!s.has_pawn || !s.has_health || !obj::IsValid(s.pawn)) {
    pawn = {};
    return;
  }
  float shield = Field<float>(s.pawn, r.shield);
  if (!std::isfinite(shield) || shield < 0.f) shield = 0.f;
  // XPawn.LastTakeHitInfo changes with every hit, also while the dev "god" mode refills the
  // health between our samples, so a hit is seen in scripted tests too.
  uint8_t info[128] = {};
  const size_t info_size = r.hit_info.offset >= 0 ? static_cast<size_t>(r.hit_info.elem_size) : 0;
  if (info_size)
    core::SafeCopy(info, reinterpret_cast<const void*>(s.pawn + static_cast<uintptr_t>(r.hit_info.offset)), info_size);
  if (pawn.ptr != s.pawn || !Same(pawn)) {  // a new pawn: start from its values
    pawn = Capture(s.pawn);
    last_h = s.health;
    last_s = shield;
    std::memcpy(last_info, info, sizeof(info));
    return;
  }
  const float dh = last_h - s.health, ds = last_s - shield;
  // Without a drop, a changed hit record only counts while the dev "god" mode refills us (it
  // hides the drop), and not when the game merely cleared the record.
  const bool new_info = info_size && devcmd::GodOn() && std::memcmp(last_info, info, info_size) != 0 &&
                        std::any_of(info, info + info_size, [](uint8_t b) { return b != 0; });
  last_h = s.health;
  last_s = shield;
  std::memcpy(last_info, info, sizeof(info));
  const bool drop = dh > 0.5f || ds > 0.5f;
  if (!drop && !new_info) return;
  // Who: the pawn or the controller of an enemy we know.
  const uintptr_t who = r.last_damager.offset >= 0 ? Field<uintptr_t>(s.pawn, r.last_damager) : 0;
  const bool who_ok = who && who != s.pawn && who != s.pc && obj::IsValid(who);
  char desc[200] = "something else";
  int kind = 2;  // 0 an enemy this PC runs against us, 1 a copy that only follows the other PC, 2 other
  bool melee = false;
  float dist = -1;
  auto matches = [&](const Ref& ref) {
    return ref.ptr && Same(ref) && (ref.ptr == who || Field<uintptr_t>(ref.ptr, r.controller) == who);
  };
  auto away = [&](const Ref& ref) {
    float loc[3] = {};
    ReadVec(ref.ptr, r.loc, loc);
    return std::sqrt(Dist2(loc, s.location));
  };
  if (who_ok && we_host) {
    for (const Enemy& e : g_enemies) {
      if (!matches(e.ref)) continue;
      const bool led_by_client = e.targets_client && e.owned_at != 0;
      kind = led_by_client ? 1 : 0;
      melee = e.archetype.find("Melee") != std::string::npos;
      dist = away(e.ref);
      std::snprintf(desc, sizeof(desc), "enemy #%u %s (%s)", e.id, e.archetype.c_str(),
                    led_by_client ? "the client's: held here, should NOT hurt us" : "ours");
      break;
    }
  } else if (who_ok) {
    for (const LocalEnemy& l : g_locals) {
      if (!matches(l.ref)) continue;
      melee = l.archetype.find("Melee") != std::string::npos;
      dist = away(l.ref);
      kind = 1;
      const Copy* copy = nullptr;
      for (const auto& [id, c] : g_copies)
        if (c.local.ptr == l.ref.ptr && !c.dead) copy = &c;
      if (copy && copy->targets_client) kind = 0;
      if (copy)
        std::snprintf(desc, sizeof(desc), "our copy of host enemy #%u %s (%s)", copy->id, l.archetype.c_str(),
                      kind == 0 ? "given to us: fights us" : "the host's: held here, should NOT hurt us");
      else
        std::snprintf(desc, sizeof(desc), "local enemy %s (not paired with a host enemy, should NOT hurt us)",
                      l.archetype.c_str());
      break;
    }
  }
  if (kind == 2 && who_ok) std::snprintf(desc, sizeof(desc), "%s", obj::FullName(who).substr(0, 150).c_str());
  {
    std::lock_guard lock(g_mu);
    ++g_status.dmg_hits;
    if (kind == 0) ++g_status.dmg_ours;
    else if (kind == 1) ++g_status.dmg_held;
    if (melee && kind != 2) ++g_status.dmg_melee;
  }
  const ULONGLONG now = GetTickCount64();
  if (now < next_log) {  // at most 4 lines a second
    ++skipped;
    return;
  }
  next_log = now + 250;
  char more[40] = "";
  if (skipped) std::snprintf(more, sizeof(more), " (+%u hits not logged)", skipped);
  skipped = 0;
  LOG_INFO("[combat] we were hit: health %.0f (-%.0f), shield %.0f (-%.0f)%s, by %s%s, %.0f units away%s",
           s.health, std::max(dh, 0.f), shield, std::max(ds, 0.f), drop ? "" : " (no drop seen: god mode)", desc,
           melee ? " [melee]" : "", dist, more);
}

// Both roles: who killed whom (host: death messages; client: a killed pawn is not a restart).
void EnsureKillHook() {
  if (g_hook >= 0 || r.killed_name < 0) return;
  g_hook = gt::AddEventHook(r.killed_name, &OnKilled);
  LOG_INFO("[combat] watching XGameInfo.Killed (hook %d)", g_hook);
}

// Both roles: one StandardFire event hook (client: copies of host enemies; host: enemies
// given to the client).
void EnsureFireHook() {
  static bool hooked = false;
  if (hooked || r.fire_name < 0) return;
  hooked = true;
  gt::AddEventHook(r.fire_name, &OnStandardFire);
  LOG_INFO("[combat] StandardFire block installed");
}

void ClientOff() {
  std::lock_guard lock(g_drive_mu);
  g_client_on = false;
  g_drive.clear();
}

// Both roles, sampler thread: a restart asked for here (overlay button) or by the other PC
// (g_restart_pending, see HandlePlayerEvent) fires the arena's "Restart room from wave 1" step
// on the game thread (game/kismet.h), or RestartCommand if that step is not found.
void RunRestarts(const PlayerSnapshot& s, bool connected) {
  static ULONGLONG pending_since = 0;
  const ULONGLONG now = GetTickCount64();
  if (g_restart_button.exchange(false)) {
    g_restart_quiet_until = now + kRestartQuietMs;
    if (connected) {
      int32_t wave = 0;
      {
        std::lock_guard lock(g_mu);
        wave = net::GetStatus().hosting ? g_wave : g_status.wave;
      }
      // A client keeps its copies: the host's EnemiesReset drops them if it restarts too.
      SendEvent(proto::PlayerEventKind::RestartRequest, s.map, wave);
    }
    g_restart_pending = true;
    g_pending_restart_why = "the restart button";
    SetNotice("restarting the arena%s", connected ? " on both PCs" : "");
  }
  if (!g_restart_pending) {
    pending_since = 0;
    return;
  }
  if (!pending_since) pending_since = now;
  if (now - pending_since > 60000) {  // never got a controller to run it on
    g_restart_pending = false;
    SetNotice("restart dropped: no player controller for 60 s");
    return;
  }
  if (!s.has_pc) return;  // loading: wait
  g_restart_pending = false;
  const uintptr_t pc = s.pc;
  const std::string cmd = Opt().restart_cmd;
  kismet::Step step;
  const bool found = kismet::FindRestartRoom(step);  // scans every object: once per restart
  if (!found && cmd.empty()) {
    LOG_WARN("[combat] restart (%s): this map has no \"Restart room\" step", g_pending_restart_why.c_str());
    SetNotice("could not restart here: no arena \"Restart room\" step in this map");
    return;
  }
  // Not while the game is paused (a game box is open): Kismet would only run the step when the
  // box closes, and one fired at "Prepare for battle" ended that wave at once (seen
  // 2026-12-12: "Wave Complete" with 5 enemies left, then back to the armory).
  if (found && kismet::GamePaused(pc)) {
    LOG_WARN("[combat] restart (%s) not run: the game is paused (a game box is open)", g_pending_restart_why.c_str());
    SetNotice("not restarted: a game box is open here. Close it, then press \"Restart the arena on both PCs\"");
    return;
  }
  if (found && step.found > 1)
    LOG_WARN("[combat] %d \"Restart room\" steps are loaded (one per arena is expected): the first is used, %s",
             step.found, step.path.c_str());
  if (found)
    LOG_INFO("[combat] restarting the arena here (%s): the arena's \"Restart room\" step",
             g_pending_restart_why.c_str());
  else
    LOG_INFO("[combat] restarting the arena here (%s): no \"Restart room\" step, console '%s'",
             g_pending_restart_why.c_str(), cmd.c_str());
  g_expect_reset_until = now + kExpectResetMs;  // the reset our detection sees next is this one
  g_restart_quiet_until = std::max(g_restart_quiet_until, now + kRestartQuietMs);
  gt::Post([=] {
    if (found && kismet::Fire(step)) return;
    if (!cmd.empty()) call::ConsoleCommand(pc, cmd);
  });
}
}  // namespace

void Tick(const PlayerSnapshot& s) {
  const net::Status ns = net::GetStatus();
  const bool connected = ns.phase == net::Phase::Connected;
  // 0.11.0 (game/resume.h): the link is down and the same player is expected back. This side
  // keeps what it knows (the host its enemies and their ids, the client its copies and its
  // unanswered hits) and goes on in its role without sending anything.
  const uint64_t keep_ms = ns.hosting ? resume::kHostKeepMs : resume::kClientKeepMs;
  const bool waiting = resume::Judge(connected, ns.down_ms, keep_ms) == resume::Link::Waiting;
  const bool active = connected || waiting;
  const char* role = !active ? "off" : ns.hosting ? "host" : "client";
  const ULONGLONG now = GetTickCount64();
  {
    std::lock_guard lock(g_mu);
    if (g_status.role != role) g_status.role = role;
    if (!connected) {
      g_status.other_game = {};
      g_status.other_game_heard = false;
    }
    if (!active) {
      g_status.gate_open = true;
      g_status.gate_valve = false;
      g_status.handover_wait = 0;
      g_status.waiting = 0;
    }
    g_status.link_waiting = waiting;
    g_status.keep_left_ms = waiting ? static_cast<uint32_t>(keep_ms - ns.down_ms) : 0;
    g_status.hits_owed = static_cast<uint32_t>(g_hit_log.Size());
  }
  if (waiting != g_link_waiting) {
    g_link_waiting = waiting;
    if (waiting) g_waited_as_host = ns.hosting;
    // The wait ends by itself (timed out) or because this player pressed Disconnect / Leave, which
    // also ends "hosting": the role and the wording come from the wait, not from now (seen
    // 2026-12-14: a host's Disconnect showed the client's "the host did not come back").
    const bool as_host = waiting ? ns.hosting : g_waited_as_host;
    const bool timed_out = ns.down_ms >= keep_ms;
    const unsigned secs = static_cast<unsigned>((as_host ? resume::kHostKeepMs : resume::kClientKeepMs) / 1000);
    if (waiting && as_host)
      SetNotice("the link to the other player dropped: their place in the fight is kept for %u s", secs);
    else if (waiting && net::AutoReconnect() > 0)
      SetNotice("the link to the host dropped: its enemies wait here while the mod tries to get it back (up to "
                "%u s)", secs);
    else if (waiting)  // AutoReconnect 0: nothing tries by itself (seen 2026-12-14: "tries ... 75 s")
      SetNotice("the link to the host dropped: its enemies wait here for up to %u s; press Rejoin (F8, Net tab) "
                "to go on", secs);
    else if (!connected && as_host && timed_out)
      SetNotice("the other player did not come back in %u s: the fight here goes on without them", secs);
    else if (!connected && as_host)
      SetNotice("stopped waiting for the other player: the fight here goes on without them");
    else if (!connected && timed_out)
      SetNotice("the host did not come back in %u s: the enemies here are your own game's again", secs);
    else if (!connected)
      SetNotice("stopped waiting for the host: the enemies here are your own game's again");
  }
  if (!active) {
    g_gate = {};
    g_other_running = true;
  }
  // 0.11.1: a new controller: the game loaded the world again (Restart Checkpoint, the way to the
  // hub). The enemies of the old world are gone with it, and that is no arena restart (gate.h).
  // The host forgets its own (the client drops its copies: EnemiesReset); a client drops its
  // copies and asks the host for its enemies again once it has a pawn (Respawned), as after a
  // long gap.
  if (gate::NoteController(g_reload, s.has_pc ? s.pc : 0, now)) {
    LOG_INFO("[combat] a new player controller: the game loaded the world again (a checkpoint, or the way to "
             "the hub); enemies that went with the old one are not an arena restart");
    if (!g_enemies.empty()) {
      Reset("the world was loaded again", connected);
      g_wave = 0;
      g_wave_phase = 0;
      g_wave_left = -1;
    }
    if (!g_copies.empty() || !g_locals.empty()) {
      ClientReset("the world was loaded again");
      if (active && !ns.hosting) g_client_gap_reset = true;
    }
    g_client_vanish = {};
  }
  // The copy-steering fields (and, while copies walk, the turn actions) are found on this thread.
  if (active) steer::Tick();
  // A restart window stays open while we have no pawn (the restart's load) and 10 s after:
  // the reset is only seen once we are back.
  if (!s.has_pawn && now < g_restart_quiet_until)
    g_restart_quiet_until = std::max(g_restart_quiet_until, now + 10000);
  // Client. Resolve() gives up after 20 tries, so it is first tried once the game is up (a
  // pawn); after that a gap without a pawn (death screen, loading) stays in the client role.
  if (active && !ns.hosting && (s.has_pawn || r.ok) && Resolve()) {
    if (!g_enemies.empty()) Reset("now a client");
    EnsureFireHook();
    static bool hooked = false;
    if (!hooked) {
      hooked = true;
      gt::AddFrameCallback(&ClientFrame);
      gt::AddFrameCallback(&SteerFrame);
      LOG_INFO("[combat] client: frame callback installed");
    }
    HostOff();
    EnsureKillHook();
    g_no_pawn_since = 0;
    if (s.has_pawn) {
      g_client_no_pawn_since = 0;
      if (g_client_gap_reset) {
        // We dropped the host's enemies during the gap: ask for all of them again (the host
        // answers Respawned with every live enemy; a load never sends Respawned by itself).
        g_client_gap_reset = false;
        SendEvent(proto::PlayerEventKind::Respawned, s.map, 0);
        SetLast("client: back after a long gap, asked the host for its enemies again");
      }
    } else {
      if (!g_client_no_pawn_since) g_client_no_pawn_since = now;
      // Once per gap: what the host sends after this (a restart's new wave) is kept.
      if (now - g_client_no_pawn_since > kNoPawnResetMs && !g_client_gap_reset) {
        g_client_gap_reset = true;
        ClientReset("no pawn for a while");
      }
    }
    TrackLife(s);
    TrackDamage(s, false);
    CheckWaves(now);
    RunRestarts(s, connected);
    ClientTick(s, s.has_pawn, ns.session, connected, ns.resumed);
    return;
  }
  ClientOff();
  g_client_no_pawn_since = 0;
  g_client_gap_reset = false;
  if (!g_copies.empty() || !g_locals.empty()) ClientReset(connected ? "not a client" : "not connected");
  if (g_client_session) {  // the client role is over: nothing of it is owed to anybody
    g_client_session = 0;
    std::lock_guard lock(g_mu);
    g_hit_log.Clear();
    g_hits_hold = false;
  }
  if (!connected) g_life = -1;
  else TrackLife(s);
  RunRestarts(s, connected);
  if (!active || !ns.hosting) {
    if (!g_enemies.empty()) Reset(connected ? "not the host" : "not connected");
    HostOff();
    SetHostBlock({});
    g_no_pawn_since = 0;
    return;
  }
  if (!s.has_pawn || !Resolve()) {
    // Hosting without a pawn (death screen, respawn, loading): keep the enemies over any gap
    // on the same map (forgetting them would announce the same pawns again under new ids);
    // every pawn is re-checked when we are back, and a new map resets them. Client messages are
    // still handled, so its hits are applied (or at least acked) and none is lost.
    if (!g_no_pawn_since) g_no_pawn_since = now;
    HostOff();
    SetHostBlock({});
    UpdateGate(s.has_pc ? s.pc : 0, !g_enemies.empty(), now);
    if (r.ok) HandleClientMessages(s.has_pc ? s.pc : 0, s.map);
    else net::TakeGame();
    return;
  }
  g_no_pawn_since = 0;
  EnsureFireHook();
  {
    static bool frame = false;
    if (!frame) {
      frame = true;
      gt::AddFrameCallback(&HostFrame);
      gt::AddFrameCallback(&SteerFrame);
      LOG_INFO("[combat] host: frame callback installed (ownership flip)");
    }
  }
  EnsureKillHook();
  if (s.map != g_map) {
    Reset("map change", true);
    g_map = s.map;
    g_wave = 0;
    g_wave_phase = 0;
    g_wave_left = -1;
    g_game_sent = {};
  }
  if (connected && ns.session != g_session) {  // a (re)joined client: tell it every enemy again
    g_session = ns.session;
    g_game_sent = {};  // shared with the client role: log and send the game's wave counter afresh
    if (!ns.resumed) {
      {
        std::lock_guard lock(g_mu);
        g_hits.clear();  // a new client numbers its hits from 1 again
      }
      g_deferred.clear();  // the old client's waiting hits
      g_seq.Clear();
    } else {
      // 0.11.0: the same client on a new connection. Its hits keep their numbers (what it sends
      // again is taken once, g_seq), its waiting hits stay, and every enemy keeps its id.
      std::lock_guard lock(g_mu);
      ++g_status.resumes;
    }
    // First the list of who is alive (a client that kept its copies learns which died
    // meanwhile), then each of them again.
    SendRoster();
    Announce(ns.resumed ? "the client is back" : "a new client");
    if (ns.resumed) {
      const int n = static_cast<int>(std::count_if(g_enemies.begin(), g_enemies.end(), [](const Enemy& e) { return e.alive; }));
      SetNotice("the link to the other player is back: the fight goes on (%d enemies, the same numbers as before)", n);
    }
  }
  if (now >= g_next_scan) {
    g_next_scan = now + 1000;
    Scan(s.map);
  }
  UpdateGate(s.pc, !g_enemies.empty(), now);
  HandleClientMessages(s.pc, s.map);
  SendStates(s, ns);
  TrackDamage(s, true);
  CheckWaves(now);
}

int CopyMode() { return CopyModeNow(); }
void SetCopyMode(int mode) {
  Opt();
  mode = std::clamp(mode, 0, 2);
  g_opt.copy_mode = mode;
  const wchar_t* v = mode == 2 ? L"2" : mode == 1 ? L"1" : L"0";
  if (!WritePrivateProfileStringW(L"Combat", L"CopyMode", v, IniPath().c_str()))
    LOG_WARN("[combat] could not save CopyMode");
  LOG_INFO("[combat] copy mode %d", mode);
}
bool AutoRestart() { return Opt().auto_restart; }
void SetAutoRestart(bool on) {
  Opt();
  g_opt.auto_restart = on;
  SaveOpt(L"AutoRestart", on);
}
bool FollowRestarts() { return Opt().follow_restarts; }
void SetFollowRestarts(bool on) {
  Opt();
  g_opt.follow_restarts = on;
  SaveOpt(L"FollowRestarts", on);
}
void RequestRestartBoth() { g_restart_button = true; }
void TestKillWave() { g_test_kill = true; }

Status GetStatus() {
  std::lock_guard lock(g_mu);
  return g_status;
}

}  // namespace it::game::combat
