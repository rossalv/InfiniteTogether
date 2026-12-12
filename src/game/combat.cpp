#include "game/combat.h"

#include <windows.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdarg>
#include <cstdio>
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
void SendStates(uintptr_t host_pc) {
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
      std::lock_guard lock(g_mu);
      if (auto h = g_hits.find(e.id); h != g_hits.end()) en.last_hit_seq = h->second.last_seq;
    }
    batch.enemies.push_back(en);
    if (batch.enemies.size() == proto::kMaxEnemiesPerPacket) flush();
  }
  flush();
  // Dead enemies are forgotten once announced; their ids are never reused.
  std::erase_if(g_enemies, [](const Enemy& e) { return !e.alive; });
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

}  // namespace

void Tick(const PlayerSnapshot& s) {
  const net::Status ns = net::GetStatus();
  const bool connected = ns.phase == net::Phase::Connected;
  const char* role = !connected ? "off" : ns.hosting ? "host" : "client";
  {
    std::lock_guard lock(g_mu);
    if (g_status.role != role) g_status.role = role;
  }
  if (!connected || !ns.hosting || !s.has_pawn) {
    if (!g_enemies.empty()) Reset(connected ? "no pawn" : "not connected");
    if (connected && !ns.hosting) net::TakeGame();  // client side comes in step 5
    return;
  }
  if (!Resolve()) return;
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
  SendStates(s.pc);
}

Status GetStatus() {
  std::lock_guard lock(g_mu);
  return g_status;
}

}  // namespace it::game::combat
