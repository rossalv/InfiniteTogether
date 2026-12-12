#include "game/combat.h"

#include <windows.h>

#include <algorithm>
#include <bit>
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
#include "core/safe_read.h"
#include "game/call.h"
#include "game/game_thread.h"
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
// (a destroyed pawn's address can be reused by a new one, see PLAN.md Q8).
struct Ref {
  uintptr_t ptr{}, cls{};
  int32_t index{-1}, name{}, number{};
};

// ---- reflection (resolved once, sampler thread) ---------------------------------------------
struct Resolved {
  bool ok = false;
  uintptr_t xpawn = 0, ai_ctrl = 0, liz_ctrl = 0, game_info = 0;
  Prop controller, health, health_max, shield, loc, rot, archetype, delete_me;
  uint32_t delete_mask = 0;
  Prop instigator;                            // Actor.Instigator (who fires a weapon)
  const call::Function* freeze = nullptr;     // XPawn.FreezePawn(bEnabled)
  const call::Function* set_loc = nullptr;    // Actor.XSetFloatingLocationAndMoveActor
  const call::Function* set_rot = nullptr;    // Actor.XSetFloatingRotationAndMoveActor
  int fire_name = -1;                         // FName "StandardFire"
  const call::Function* killed_by = nullptr;  // XPawn.XKilledBy(EventInstigator)
  const call::Function* killed = nullptr;     // XGameInfo.Killed (event we watch)
  int killed_name = -1;
  int killed_killer = -1, killed_pawn = -1;  // parameter offsets in XGameInfo.Killed
} r;

bool BoolMask(uintptr_t cls, const char* name, Prop& p, uint32_t& mask) {
  constexpr uintptr_t kBoolMask = 0x58;  // UBoolProperty::BitMask (docs/offsets.md)
  return ue::reflection::FindProp(cls, name, p) && p.type == "BoolProperty" && p.elem_size == 4 &&
         obj::IsValid(p.ptr) && core::SafeRead(p.ptr + kBoolMask, mask) && std::has_single_bit(mask);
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
  return true;
}

Ref Capture(uintptr_t o) {
  Ref a;
  const auto& l = ue::L();
  if (!obj::IsValid(o) || !core::SafeRead(o + static_cast<uintptr_t>(l.obj_index), a.index) ||
      !core::SafeRead(o + static_cast<uintptr_t>(l.obj_name), a.name) ||
      !core::SafeRead(o + static_cast<uintptr_t>(l.obj_name) + 4, a.number))
    return {};
  a.ptr = o;
  a.cls = obj::ClassOf(o);
  return a;
}

bool Same(const Ref& a) {
  if (!a.ptr || !obj::IsValid(a.ptr) || obj::ClassOf(a.ptr) != a.cls) return false;
  const auto& l = ue::L();
  int32_t index = -1, name = 0, number = 0;
  if (!core::SafeRead(a.ptr + static_cast<uintptr_t>(l.obj_index), index) ||
      !core::SafeRead(a.ptr + static_cast<uintptr_t>(l.obj_name), name) ||
      !core::SafeRead(a.ptr + static_cast<uintptr_t>(l.obj_name) + 4, number) ||
      index != a.index || name != a.name || number != a.number)
    return false;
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

// ---- state --------------------------------------------------------------------------------
struct Enemy {
  uint16_t id = 0;
  Ref ref;
  std::string archetype;
  uint16_t order = 0;
  float health_max = 0;
  bool alive = true;
  bool targets_client = false;  // Phase 6: given to the client player (see kEnemyTargetsClient)
  ULONGLONG target_since = 0;
};

// What the game thread learns from applying hits, by net id.
struct HitInfo {
  uint32_t last_seq = 0;
  bool client_kill = false;
};

std::mutex g_mu;  // guards g_hits, g_status, g_killers
std::vector<Enemy> g_enemies;  // sampler thread only
std::unordered_map<uint16_t, HitInfo> g_hits;
std::unordered_map<uintptr_t, uintptr_t> g_killers;  // pawn -> Killer, from XGameInfo.Killed
Status g_status;
uint16_t g_next_id = 1;
std::map<std::string, uint16_t> g_order;  // per archetype: how many seen on this map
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

// Phase 6 target choice: an enemy goes to the other player only when that one is clearly
// nearer (distance ratio below kSwitchRatio) and the last change is kHoldMs old.
constexpr float kSwitchRatio = 0.75f;
constexpr ULONGLONG kHoldMs = 3000;
constexpr float kDriftMax = 400.f;  // client: a fighting copy may wander this far from the host's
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

void Reset(const char* why) {
  if (!g_enemies.empty()) SetLast("forgetting %zu enemies (%s)", g_enemies.size(), why);
  g_enemies.clear();
  g_order.clear();
  SetHostBlock({});
  std::lock_guard lock(g_mu);
  g_killers.clear();
  g_hits.clear();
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
    std::lock_guard lock(g_mu);
    if (g_killers.size() < 256) g_killers[pawn] = killer;
  }
  return true;
}

proto::EnemySpawn SpawnMsg(const Enemy& e) {
  proto::EnemySpawn m;
  m.id = e.id;
  m.archetype = e.archetype;
  m.order = e.order;
  m.section = 0;  // arena enemies seen so far are all in the main section (see PLAN.md)
  float loc[3] = {};
  core::SafeCopy(loc, reinterpret_cast<const void*>(e.ref.ptr + static_cast<uintptr_t>(r.loc.offset)), 12);
  for (int i = 0; i < 3; ++i) m.loc[i] = std::isfinite(loc[i]) ? loc[i] : 0.f;
  int32_t rot[3] = {};
  core::SafeCopy(rot, reinterpret_cast<const void*>(e.ref.ptr + static_cast<uintptr_t>(r.rot.offset)), 12);
  m.yaw = rot[1];
  m.health_max = e.health_max;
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
    e.health_max = Field<float>(o, r.health_max);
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
  }
}

// Sampler thread: deaths, then one EnemyStates batch.
void SendStates(const PlayerSnapshot& s, const net::Status& ns) {
  const uintptr_t host_pc = s.pc;
  const ULONGLONG now = GetTickCount64();
  // The client can be given enemies only while we know where it is, in our map, alive.
  const bool client_ok = ns.has_remote && ns.remote.has_pawn && ns.remote.map == s.map &&
                         ns.remote_age_ms < 2000 && ns.remote.health > 0.f;
  std::vector<uintptr_t> block;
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
    const bool same = Same(e.ref);
    const float health = same ? Field<float>(e.ref.ptr, r.health) : 0.f;
    const uintptr_t ctrl = same ? Field<uintptr_t>(e.ref.ptr, r.controller) : 0;
    if (!same || health <= 0.f || !ctrl) {
      e.alive = false;
      proto::EnemyDeath d;
      d.id = e.id;
      uintptr_t killer = 0;
      bool client = false;
      {
        std::lock_guard lock(g_mu);
        if (auto h = g_hits.find(e.id); h != g_hits.end()) client = h->second.client_kill;
        if (auto k = g_killers.find(e.ref.ptr); k != g_killers.end()) killer = k->second;
        ++g_status.deaths_sent;
        if (client) ++g_status.kills_by_client;
      }
      d.killer = client ? 1 : (killer && killer == host_pc) ? 0 : 2;
      net::SendGame(proto::Encode(d), true);
      SetLast("enemy #%u died (%s, killer %s)", e.id, same ? "health 0" : "pawn gone",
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
    {
      bool want = false;
      if (client_ok) {
        const float dh = Dist2(en.loc, s.location), dc = Dist2(en.loc, ns.remote.loc);
        const float k2 = kSwitchRatio * kSwitchRatio;
        want = e.targets_client ? !(dh < k2 * dc) : (dc < k2 * dh);
      }
      if (want != e.targets_client && (!client_ok || now - e.target_since >= kHoldMs)) {
        e.targets_client = want;
        e.target_since = now;
        SetLast("enemy #%u now targets the %s", e.id, want ? "client" : "host");
      }
    }
    if (e.targets_client) {
      en.flags |= proto::kEnemyTargetsClient;
      block.push_back(e.ref.ptr);
    }
    {
      std::lock_guard lock(g_mu);
      if (auto h = g_hits.find(e.id); h != g_hits.end()) en.last_hit_seq = h->second.last_seq;
    }
    batch.enemies.push_back(en);
    if (batch.enemies.size() == proto::kMaxEnemiesPerPacket) flush();
  }
  flush();
  // Dead enemies are forgotten once announced; their ids are never reused.
  std::erase_if(g_enemies, [](const Enemy& e) { return !e.alive; });
  SetHostBlock(std::move(block));
  std::lock_guard lock(g_mu);
  g_status.tracked = static_cast<int>(g_enemies.size());
  g_status.alive = alive;
}

// Game thread: apply one client hit. `pc` = the host's controller (the kill instigator).
void ApplyHit(Ref ref, uint16_t id, uint32_t seq, float hd, float sd, uintptr_t pc) {
  core::crash::last = "combat.apply_hit";
  auto refuse = [&](const char* why) {
    {
      std::lock_guard lock(g_mu);
      ++g_status.hits_refused;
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
  const bool lethal = health <= 0.f;
  {
    std::lock_guard lock(g_mu);
    ++g_status.hits_applied;
    HitInfo& hi = g_hits[id];
    hi.last_seq = std::max(hi.last_seq, seq);
    if (lethal) hi.client_kill = true;
  }
  if (!lethal) {
    core::SafeWrite(p + static_cast<uintptr_t>(r.health.offset), health);
    return;
  }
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

// Sampler thread: messages from the client.
void HandleClientMessages(uintptr_t pc) {
  static double tokens = 30;  // at most ~30 hits/s, bursts of 30
  static ULONGLONG last = GetTickCount64();
  const ULONGLONG now = GetTickCount64();
  tokens = std::min(30.0, tokens + static_cast<double>(now - last) * 0.03);
  last = now;
  for (const auto& m : net::TakeGame()) {
    {
      std::lock_guard lock(g_mu);
      ++g_status.msgs_received;
    }
    const auto type = proto::PeekType(m.data(), m.size());
    if (type != proto::Type::Hit) continue;  // Fire: cosmetic, later
    proto::Hit h;
    if (!proto::Decode(m.data(), m.size(), h)) continue;
    auto e = std::find_if(g_enemies.begin(), g_enemies.end(),
                          [&](const Enemy& x) { return x.id == h.id && x.alive; });
    if (e == g_enemies.end() || tokens < 1) {
      std::lock_guard lock(g_mu);
      ++g_status.hits_refused;
      continue;
    }
    tokens -= 1;
    // A single hit never does more than the enemy's whole health (+ a shield's worth).
    const float cap = std::max(e->health_max, 1.f);
    const float hd = std::min(h.health_damage, cap), sd = std::min(h.shield_damage, cap);
    const Ref ref = e->ref;
    const uint16_t id = h.id;
    const uint32_t seq = h.seq;
    gt::Post([=] { ApplyHit(ref, id, seq, hd, sd, pc); });
  }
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
  std::string archetype;
  uint16_t order = 0;
  float health_max = 0, health = 0, shield = 0;
  uint32_t acked = 0;
  Sample a, b;  // the two newest states (b newest)
  int samples = 0;
  bool dead = false;
  bool targets_client = false;  // host: this enemy is given to us, so our copy may fire at us
  bool ever_paired = false;
  ULONGLONG dead_at = 0, paired_at = 0;
  Ref local;  // paired local pawn (ptr 0 = none yet)
};

struct LocalEnemy {  // sampler thread: a local enemy pawn
  Ref ref;
  std::string archetype;
  uint16_t order = 0;
  bool paired = false;
};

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
};

std::map<uint16_t, Copy> g_copies;          // sampler thread
std::vector<LocalEnemy> g_locals;           // sampler thread
std::map<std::string, uint16_t> g_lorder;   // sampler thread: local per-archetype order
ULONGLONG g_next_local_scan = 0;
uintptr_t g_client_pc = 0;

std::mutex g_drive_mu;  // guards the four below
std::vector<Drive> g_drive;
std::vector<Ref> g_frozen;   // every local enemy (paired or not): freeze + no fire
bool g_client_on = false;    // client role active (fire block, frame callback)
uintptr_t g_drive_pc = 0;    // the client's own controller (kill instigator)

// Game thread only.
struct GtCopy {
  float expect_h = -1, expect_s = 0;  // last known health/shield (ours or the host's)
  uint32_t last_sent = 0;             // newest Hit seq for this enemy
  bool killed = false;
  ULONGLONG last_snap = 0;            // fighting copies: last correction teleport
};
std::unordered_map<uint16_t, GtCopy> g_gt;
std::unordered_map<uintptr_t, bool> g_no_fire;  // game thread: pawns whose weapons may not fire
std::unordered_map<uintptr_t, bool> g_fighting;  // game thread: copies unfrozen to fight us
uint32_t g_hit_seq = 0;
ULONGLONG g_next_freeze = 0;

void Freeze(uintptr_t pawn, bool on) {
  if (!r.freeze) return;
  call::Params pr(*r.freeze);
  pr.Set("bEnabled", static_cast<uint32_t>(on ? 1 : 0));
  call::Invoke(pawn, pr);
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
  {
    std::lock_guard lock(g_drive_mu);
    if (!g_client_on) {
      if (!g_no_fire.empty() || !g_gt.empty()) {  // just left the client role: let them go
        for (const Ref& f : g_frozen)
          if (Same(f)) Freeze(f.ptr, false);
        g_frozen.clear();
        g_no_fire.clear();
        g_fighting.clear();
        g_gt.clear();
      }
      return;
    }
    drive = g_drive;
    frozen = g_frozen;
    pc = g_drive_pc;
  }
  core::crash::last = "combat.client_frame";
  const ULONGLONG now = GetTickCount64();
  const bool refreeze = now >= g_next_freeze;
  if (refreeze) {
    g_next_freeze = now + 500;
    g_no_fire.clear();
    // Copies of host enemies the host gave to us (Phase 6) are NOT frozen: a frozen pawn's AI
    // never starts fighting (verified 2026-12-12: frozen from spawn, 0 shots in 60 s; unfrozen,
    // copy #1 fired at once). They fight with our game's own AI (aimed at us, animated) while
    // step 3 below keeps them where the host's enemy is. Every other local enemy stays frozen
    // and silent.
    std::unordered_map<uintptr_t, bool> may_fire;
    for (const Drive& d : drive)
      if (d.targets_client && !d.dead) may_fire[d.local.ptr] = true;
    for (const Ref& f : frozen) {
      if (!Same(f)) continue;
      const bool fights = may_fire.count(f.ptr) != 0;
      if (!fights) g_no_fire[f.ptr] = true;
      if (Field<float>(f.ptr, r.health) <= 0.f || !Field<uintptr_t>(f.ptr, r.controller)) continue;
      const bool was = g_fighting.count(f.ptr) != 0;
      if (fights && !was) {
        g_fighting[f.ptr] = true;
        Freeze(f.ptr, false);
        LOG_INFO("[combat] client: %s fights us now (unfrozen)", obj::NameOf(f.ptr).c_str());
      } else if (!fights) {
        if (was) {
          g_fighting.erase(f.ptr);
          LOG_INFO("[combat] client: %s no longer fights us (frozen)", obj::NameOf(f.ptr).c_str());
        }
        Freeze(f.ptr, true);
      }
    }
  }
  for (const Drive& d : drive) {
    if (!Same(d.local)) continue;
    const uintptr_t p = d.local.ptr;
    GtCopy& g = g_gt[d.id];
    float h = Field<float>(p, r.health), sh = Field<float>(p, r.shield);
    if (!std::isfinite(sh) || sh < 0.f) sh = 0.f;
    const bool alive = h > 0.f && Field<uintptr_t>(p, r.controller) != 0;
    if (d.dead) {  // the host says it died: kill our copy through the game
      if (alive && !g.killed && r.killed_by && obj::IsValid(pc)) {
        g.killed = true;
        Freeze(p, false);
        core::SafeWrite(p + static_cast<uintptr_t>(r.health.offset), 0.f);
        call::Params params(*r.killed_by);
        params.Set("EventInstigator", static_cast<uint32_t>(pc));
        const bool ok = call::Invoke(p, params);
        LOG_INFO("[combat] host killed enemy #%u: local copy killed (XKilledBy %s)", d.id, ok ? "called" : "REFUSED");
      }
      continue;
    }
    if (!alive) {
      // Died here: our lethal hit (the game killed it at once, so the drop was never seen
      // above). Report the rest of its health once; the host's death message follows.
      if (!g.killed && g.expect_h > 0.f) {
        g.killed = true;
        proto::Hit hit;
        hit.seq = ++g_hit_seq;
        hit.id = d.id;
        hit.health_damage = g.expect_h;
        hit.shield_damage = std::max(g.expect_s - sh, 0.f);
        hit.flags = 0;
        net::SendGame(proto::Encode(hit), true);
        g.last_sent = hit.seq;
        LOG_INFO("[combat] client: our hit #%u killed enemy #%u here (%.0f damage sent)", hit.seq, d.id,
                 hit.health_damage);
        std::lock_guard lock(g_mu);
        ++g_status.hits_applied;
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
        net::SendGame(proto::Encode(hit), true);
        g.last_sent = hit.seq;
        if (!d.targets_client) Freeze(p, true);  // the hit reaction just unfroze it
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
    // 3. Position: 100 ms in the past, between the two newest states.
    if (d.samples > 0 && r.set_loc && r.set_rot) {
      float loc[3];
      int32_t yaw = d.b.yaw;
      const double rt = static_cast<double>(now) - 100.0;
      if (d.samples > 1 && d.b.t > d.a.t) {
        double f = (rt - static_cast<double>(d.a.t)) / static_cast<double>(d.b.t - d.a.t);
        f = std::clamp(f, 0.0, 1.25);  // a little extrapolation, then hold
        for (int i = 0; i < 3; ++i) loc[i] = d.a.loc[i] + static_cast<float>(f) * (d.b.loc[i] - d.a.loc[i]);
        const int32_t dy = static_cast<int16_t>(static_cast<uint16_t>((d.b.yaw - d.a.yaw) & 0xFFFF));
        yaw = d.a.yaw + static_cast<int32_t>(f * dy);
      } else {
        std::memcpy(loc, d.b.loc, sizeof(loc));
      }
      if (d.targets_client) {
        // A fighting copy moves by itself. Teleporting it every frame keeps it falling
        // (PHYS_Falling, BaseChange every frame) and it never shoots (seen 2026-12-12), so it
        // is only pulled back when it drifts far from the host's enemy, at most once a second.
        float cur[3] = {};
        core::SafeCopy(cur, reinterpret_cast<const void*>(p + static_cast<uintptr_t>(r.loc.offset)), 12);
        if (Dist2(cur, loc) < kDriftMax * kDriftMax || now - g.last_snap < 1000) continue;
        g.last_snap = now;
      }
      call::Params l(*r.set_loc), q(*r.set_rot);
      const int32_t rot[3] = {0, yaw, 0};
      struct V { float x, y, z; } v{loc[0], loc[1], loc[2]};
      struct R { int32_t p, y, r; } rr{rot[0], rot[1], rot[2]};
      if (l.SetAt(0, v)) call::Invoke(p, l);
      // A copy that fights us turns to aim at us itself; only the frozen ones copy the yaw.
      if (!d.targets_client && q.SetAt(0, rr)) call::Invoke(p, q);
    }
  }
}

void ClientReset(const char* why) {
  if (!g_copies.empty() || !g_locals.empty())
    SetLast("client: forgetting %zu host enemies, %zu local (%s)", g_copies.size(), g_locals.size(), why);
  g_copies.clear();
  g_locals.clear();
  g_lorder.clear();
  std::lock_guard lock(g_drive_mu);
  g_drive.clear();
  // g_frozen stays until the game thread has unfrozen them (see ClientFrame).
}

// Sampler thread: local enemy pawns (same test as the host's Scan).
void ScanLocal(const std::string& map) {
  static std::unordered_map<uintptr_t, bool> pawn_class;
  if (pawn_class.size() > 8192) pawn_class.clear();
  std::erase_if(g_locals, [](const LocalEnemy& l) {
    return !Same(l.ref) || Field<float>(l.ref.ptr, r.health) <= 0.f || !Field<uintptr_t>(l.ref.ptr, r.controller);
  });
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
    LocalEnemy l;
    l.ref = Capture(o);
    if (!l.ref.ptr) continue;
    const uintptr_t arch = Field<uintptr_t>(o, r.archetype);
    l.archetype = obj::IsValid(arch) ? obj::PathOf(arch) : "?";
    l.order = g_lorder[l.archetype]++;
    g_locals.push_back(l);
    SetLast("client: local enemy %s (%s #%u)", obj::NameOf(o).c_str(), l.archetype.c_str(), l.order);
  }
}

// Sampler thread: give every unpaired live host enemy a free local pawn of its archetype.
void Pair() {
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
  // Same archetype and spawn order first, then any order. A host enemy that died before our
  // game spawned its copy still claims one (it is killed at once), or our wave never ends.
  for (int pass = 0; pass < 2; ++pass) {
    for (auto& [id, c] : g_copies) {
      if (c.local.ptr || (c.dead && c.ever_paired)) continue;
      for (LocalEnemy& l : g_locals) {
        if (l.paired || l.archetype != c.archetype || (pass == 0 && l.order != c.order)) continue;
        // Never a pawn that is already dead (killed this second, not yet pruned by ScanLocal).
        if (!Same(l.ref) || Field<float>(l.ref.ptr, r.health) <= 0.f ||
            !Field<uintptr_t>(l.ref.ptr, r.controller))
          continue;
        l.paired = true;
        c.local = l.ref;
        c.ever_paired = true;
        c.paired_at = GetTickCount64();
        SetLast("client: host enemy #%u paired with %s (%s)", id, obj::NameOf(l.ref.ptr).c_str(),
                pass == 0 ? "same order" : "other order");
        break;
      }
    }
  }
}

void HandleHostMessages() {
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
        c.health_max = e.health_max;
        c.dead = false;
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
        }
        SetLast("client: host enemy #%u died (killer %s)", d.id,
                d.killer == 1 ? "us" : d.killer == 0 ? "host" : "other");
        break;
      }
      default:
        break;
    }
  }
}

void ClientTick(const PlayerSnapshot& s) {
  if (s.map != g_map) {
    ClientReset("map change");
    g_map = s.map;
  }
  HandleHostMessages();
  const ULONGLONG now = GetTickCount64();
  if (now >= g_next_local_scan) {
    g_next_local_scan = now + 1000;
    ScanLocal(s.map);
  }
  Pair();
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
    d.targets_client = c.targets_client;
    drive.push_back(d);
  }
  // Dead host enemies stay a few seconds (so the game thread sees `dead` and kills the copy);
  // one that never had a copy waits up to 2 minutes for our game to spawn it.
  for (auto it = g_copies.begin(); it != g_copies.end();) {
    const Copy& c = it->second;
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
  }
  std::lock_guard lock(g_mu);
  g_status.tracked = static_cast<int>(g_locals.size());
  g_status.alive = alive;
  g_status.spawns_sent = static_cast<uint32_t>(paired);  // client: paired copies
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
}  // namespace

void Tick(const PlayerSnapshot& s) {
  const net::Status ns = net::GetStatus();
  const bool connected = ns.phase == net::Phase::Connected;
  const char* role = !connected ? "off" : ns.hosting ? "host" : "client";
  {
    std::lock_guard lock(g_mu);
    if (g_status.role != role) g_status.role = role;
  }
  if (connected && !ns.hosting && s.has_pawn && Resolve()) {  // client
    if (!g_enemies.empty()) Reset("now a client");
    EnsureFireHook();
    static bool hooked = false;
    if (!hooked) {
      hooked = true;
      gt::AddFrameCallback(&ClientFrame);
      LOG_INFO("[combat] client: frame callback installed");
    }
    ClientTick(s);
    return;
  }
  ClientOff();
  if (!g_copies.empty() || !g_locals.empty()) ClientReset(connected ? "no pawn" : "not connected");
  if (!connected || !ns.hosting || !s.has_pawn) {
    if (!g_enemies.empty()) Reset(connected ? "no pawn" : "not connected");
    SetHostBlock({});
    if (connected) net::TakeGame();
    return;
  }
  if (!Resolve()) return;
  EnsureFireHook();
  if (g_hook < 0 && r.killed_name >= 0) {
    g_hook = gt::AddEventHook(r.killed_name, &OnKilled);
    LOG_INFO("[combat] watching XGameInfo.Killed (hook %d)", g_hook);
  }
  if (s.map != g_map) {
    Reset("map change");
    g_map = s.map;
  }
  if (ns.session != g_session) {  // a (re)joined client: tell it every enemy again
    g_session = ns.session;
    for (const Enemy& e : g_enemies)
      if (e.alive && Same(e.ref)) net::SendGame(proto::Encode(SpawnMsg(e)), true);
    if (!g_enemies.empty()) SetLast("re-announced %zu enemies to the new client", g_enemies.size());
  }
  const ULONGLONG now = GetTickCount64();
  if (now >= g_next_scan) {
    g_next_scan = now + 1000;
    Scan(s.map);
  }
  HandleClientMessages(s.pc);
  SendStates(s, ns);
}

Status GetStatus() {
  std::lock_guard lock(g_mu);
  return g_status;
}

}  // namespace it::game::combat
