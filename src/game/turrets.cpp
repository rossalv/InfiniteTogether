#include "game/turrets.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/log.h"
#include "core/paths.h"
#include "core/safe_read.h"
#include "game/call.h"
#include "game/foe.h"
#include "game/game_thread.h"
#include "game/ident.h"
#include "net/net.h"
#include "ue/objects.h"
#include "ue/reflection.h"

// 0.13.0 (protocol 11): the placed turrets and gun balloons of a map, kept in step with the
// other game (the rules are in game/turrets.h).
//
// Sampler thread: finds the placed XTurret actors (one pass over GObjects every 2 s, while a
// map is loaded), reads each one about 5 times a second (guarded reads only), runs its
// turrets::Track, sends and takes the Turret messages. Game thread (gt::Post): the writes
// (XReactiveActor.CurrentHealth, XTurret.bFiringEnabled) and the remote-kill experiment, each
// after re-identifying the actor.
//
// Names from this exe's class list (CL 29795; docs/recon/classes_0.11.0.md and the static read
// of the arenas in dist/recon-0.11.0/p1c_faction): XTurret > XReactiveSkeletalMeshActor >
// XReactiveActor > Actor. EXTurretState: 0 Invalid, 1 Deactivated, 2 Idle, 3 SpinningUp,
// 4 Active, 5 Suppressing, 6 Dead, 7 TrackingNeutral, 8 Disabled. Gun balloons are XTurrets
// too (DLCA_Arc_Turret.DLCA_Turret_Balloon, from Arc_XTurret.Turret_GunBalloon_Base).
namespace it::game::turrets {
namespace {

namespace obj = ue::objects;
namespace rf = ue::reflection;
using ident::Ref;
using rf::Prop;

constexpr uint8_t kStateDead = 6, kStateDisabled = 8;
constexpr ULONGLONG kScanMs = 2000;
constexpr uint32_t kLookMs = 200;

// ---- reflection (resolved once; the feature switches itself off without the health fields) ---
struct Res {
  bool ok = false;
  int tries = 0;
  uintptr_t turret_cls = 0;
  Prop health, health_max;          // XReactiveActor.CurrentHealth / MaxHealth (Float)
  Prop state, faction_id;           // XTurret.ReplicatedTurretState / FactionID (Byte)
  Prop firing;                      // XTurret.bFiringEnabled
  uint32_t firing_mask = 0;
  Prop delete_me;                   // Actor.bDeleteMe
  uint32_t delete_mask = 0;
  const call::Function* destroy = nullptr;  // XReactiveActor.DestroyOrShutdown()
  const call::Function* died = nullptr;     // XReactiveActor.NotifyReactiveActorDiedListeners()
} r;

bool Resolve() {
  if (r.ok) return true;
  static ULONGLONG next = 0;
  const ULONGLONG tick = GetTickCount64();
  if (r.tries >= 20 || tick < next) return false;
  next = tick + 3000;
  ++r.tries;
  const uintptr_t actor = obj::FindByPath("Engine.Actor", "Class");
  const uintptr_t reactive = obj::FindByPath("XCore.XReactiveActor", "Class");
  r.turret_cls = obj::FindByPath("XCore.XTurret", "Class");
  if (!actor || !r.turret_cls) return false;
  const uintptr_t health_cls = reactive ? reactive : r.turret_cls;
  const auto typed = [](uintptr_t cls, const char* name, const char* type, Prop& p) {
    if (!rf::FindProp(cls, name, p) || p.offset <= 0 || (type && p.type != type)) {
      p = Prop{};
      return false;
    }
    return true;
  };
  bool ok = typed(health_cls, "CurrentHealth", "FloatProperty", r.health);
  ok = typed(health_cls, "MaxHealth", "FloatProperty", r.health_max) && ok;
  typed(r.turret_cls, "ReplicatedTurretState", "ByteProperty", r.state);
  typed(r.turret_cls, "FactionID", "ByteProperty", r.faction_id);
  if (!rf::FindBool(r.turret_cls, "bFiringEnabled", r.firing, r.firing_mask) || r.firing.offset <= 0) {
    r.firing = Prop{};
    r.firing_mask = 0;
  }
  if (!rf::FindBool(actor, "bDeleteMe", r.delete_me, r.delete_mask) || r.delete_me.offset <= 0) {
    r.delete_me = Prop{};
    r.delete_mask = 0;
  }
  const auto pod_fn = [](const char* path) -> const call::Function* {
    const call::Function* f = call::Describe(path);
    return f && f->pod_only && f->native_index == 0 ? f : nullptr;
  };
  r.destroy = pod_fn("XCore.XReactiveActor.DestroyOrShutdown");
  r.died = pod_fn("XCore.XReactiveActor.NotifyReactiveActorDiedListeners");
  r.ok = ok;
  LOG_INFO("[turrets] resolved: XTurret %s, XReactiveActor %s, CurrentHealth %s, MaxHealth %s, ReplicatedTurretState %s, "
           "FactionID %s, bFiringEnabled %s, bDeleteMe %s, DestroyOrShutdown %s, NotifyReactiveActorDiedListeners %s "
           "=> turrets %s",
           r.turret_cls ? "ok" : "missing", reactive ? "ok" : "missing (fields looked up on XTurret)",
           r.health.offset > 0 ? "ok" : "missing", r.health_max.offset > 0 ? "ok" : "missing",
           r.state.offset > 0 ? "ok" : "missing", r.faction_id.offset > 0 ? "ok" : "missing",
           r.firing_mask ? "ok" : "missing (no fire hold)", r.delete_mask ? "ok" : "missing",
           r.destroy ? "ok" : "missing", r.died ? "ok" : "missing", ok ? "kept in step" : "NOT kept in step");
  return r.ok;
}

template <typename T>
T Field(uintptr_t o, const Prop& p) {
  T v{};
  if (o && p.offset > 0) core::SafeRead(o + static_cast<uintptr_t>(p.offset), v);
  return v;
}

// Still that actor, and not being destroyed.
bool Same(const Ref& a) {
  if (!ident::Live(a)) return false;
  if (r.delete_mask) {
    uint32_t flags = 0;
    if (!core::SafeRead(a.ptr + static_cast<uintptr_t>(r.delete_me.offset), flags) || (flags & r.delete_mask))
      return false;
  }
  return true;
}

// ---- state (sampler thread unless said otherwise) ---------------------------------------------
struct Entry {
  Ref ref;            // our actor now (ptr 0 = not in our game)
  Ref looked;         // the actor of the last look (a new one = a new instance)
  Track track;
  uint32_t next_look = 0;
  int state = -1;     // ReplicatedTurretState at the last look (-1 = not read)
};
std::map<std::string, Entry> g_turrets;  // by path
std::mutex g_mu;                         // guards g_status
Status g_status;
uint32_t g_session = 0;
bool g_was_connected = false;
ULONGLONG g_next_scan = 0;
std::string g_map;
bool g_remote_kill = false;
ULONGLONG g_next_ini = 0;

void SetLast(const std::string& line) {
  LOG_INFO("[turrets] %s", line.c_str());
  std::lock_guard lock(g_mu);
  g_status.last = line;
}

std::string Short(const std::string& path) {
  const size_t dot = path.find(".TheWorld.PersistentLevel.");
  return dot == std::string::npos ? path : path.substr(0, dot) + "." + path.substr(path.rfind('.') + 1);
}

// One pass over GObjects: the placed turrets of the loaded map. Entries whose actor is gone
// keep their Track (the other side's data, our instance count) with ptr 0.
void Scan() {
  static std::unordered_map<uintptr_t, bool> is_turret;  // class -> derives from XTurret
  if (is_turret.size() > 4096) is_turret.clear();
  std::map<std::string, Ref> found;
  for (const uintptr_t o : obj::Snapshot()) {
    if (!o) continue;
    const uintptr_t c = obj::ClassOf(o);
    if (!c) continue;
    auto it = is_turret.find(c);
    if (it == is_turret.end()) it = is_turret.emplace(c, rf::IsA(c, r.turret_cls)).first;
    if (!it->second) continue;
    const std::string path = obj::PathOf(o);
    if (!IsPlaced(path)) continue;
    const Ref ref = ident::Capture(o);
    if (!ref.ptr || !Same(ref)) continue;
    found.emplace(path, ref);
    if (found.size() >= 64) break;  // an arena has a handful; more means something odd
  }
  for (auto& [path, e] : g_turrets) {
    const auto f = found.find(path);
    if (f == found.end()) e.ref = Ref{};
  }
  int added = 0;
  for (const auto& [path, ref] : found) {
    Entry& e = g_turrets[path];
    if (!ident::SameRef(e.ref, ref)) {
      if (!e.ref.ptr) ++added;
      e.ref = ref;
    }
  }
  if (added) SetLast("found " + std::to_string(added) + " placed turret(s) (" + std::to_string(found.size()) + " now)");
}

// Game thread: the writes of one Act, on the actor `ref` (re-identified here).
void Apply(Ref ref, std::string name, float pending, bool set_firing, bool firing, bool kill) {
  if (!Same(ref)) return;
  const uintptr_t p = ref.ptr;
  if (pending > 0.f && r.health.offset > 0) {
    float h = 0.f;
    if (core::SafeRead(p + static_cast<uintptr_t>(r.health.offset), h) && std::isfinite(h) && h > kFloorHealth) {
      const float now = std::max(h - pending, kFloorHealth);
      core::SafeWrite(p + static_cast<uintptr_t>(r.health.offset), now);
    }
  }
  if (set_firing && r.firing_mask) {
    uint32_t word = 0;
    if (core::SafeRead(p + static_cast<uintptr_t>(r.firing.offset), word)) {
      const uint32_t want = firing ? (word | r.firing_mask) : (word & ~r.firing_mask);
      if (want != word) core::SafeWrite(p + static_cast<uintptr_t>(r.firing.offset), want);
    }
  }
  if (kill) {
    bool done = false;
    if (r.destroy) {
      call::Params none(*r.destroy);
      done = call::Invoke(p, none);
    }
    if (r.died && Same(ref)) {
      call::Params none(*r.died);
      call::Invoke(p, none);
    }
    LOG_INFO("[turrets] %s: destroyed in the other game, DestroyOrShutdown %s ([World] TurretRemoteKill=1)",
             name.c_str(), done ? "called" : "not callable");
  }
}

void TakeMessages() {
  for (const auto& m : net::TakeWorld()) {
    const auto type = proto::PeekType(m.data(), m.size());
    if (!type || *type != proto::Type::Turret) continue;
    proto::Turret t;
    if (!proto::Decode(m.data(), m.size(), t) || !IsPlaced(t.path)) continue;
    if (g_turrets.size() >= 256 && !g_turrets.count(t.path)) continue;
    Track& k = g_turrets[t.path].track;
    const bool was_dead = k.other_known && k.other_dead, was_ally = k.other_known && k.other_ally;
    k.OnRemote(t);
    if (k.other_dead && !was_dead) SetLast(Short(t.path) + " was destroyed in the other game");
    if (k.other_ally && !was_ally) SetLast(Short(t.path) + " fights for the players in the other game");
    std::lock_guard lock(g_mu);
    ++g_status.received;
  }
}

void LoadOptions() {
  const ULONGLONG tick = GetTickCount64();
  if (tick < g_next_ini) return;
  g_next_ini = tick + 5000;
  const bool kill = GetPrivateProfileIntW(L"World", L"TurretRemoteKill", 0, core::paths::IniPath().c_str()) != 0;
  if (kill != g_remote_kill) LOG_INFO("[turrets] [World] TurretRemoteKill=%d", kill ? 1 : 0);
  g_remote_kill = kill;
}

}  // namespace

void Tick(const PlayerSnapshot& s) {
  const net::Status ns = net::GetStatus();
  const bool connected = ns.phase == net::Phase::Connected;
  if (connected && (ns.session != g_session || !g_was_connected)) {
    g_session = ns.session;
    for (auto& [path, e] : g_turrets) e.track.Resend();
  }
  if (!connected && g_was_connected) {
    // The other side's data is from a game we no longer hear: forget it (its copies may hold fire).
    proto::Turret gone;
    gone.flags = proto::kTurretGone;
    for (auto& [path, e] : g_turrets) e.track.OnRemote(gone);
  }
  g_was_connected = connected;
  TakeMessages();
  if (!s.has_pc || !Resolve()) return;
  LoadOptions();

  const ULONGLONG tick = GetTickCount64();
  if (s.map != g_map) {
    g_map = s.map;
    g_next_scan = 0;
  }
  if (tick >= g_next_scan) {
    g_next_scan = tick + kScanMs;
    Scan();
  }

  const uint32_t now_ms = net::NowMs();
  Status st;
  st.readable = true;
  for (auto& [path, e] : g_turrets) {
    if (e.next_look && static_cast<int32_t>(now_ms - e.next_look) < 0) continue;
    e.next_look = now_ms + kLookMs;
    Look l;
    if (e.ref.ptr && Same(e.ref)) {
      const uintptr_t p = e.ref.ptr;
      l.there = true;
      l.fresh = !ident::SameRef(e.looked, e.ref);
      e.looked = e.ref;
      l.health = Field<float>(p, r.health);
      l.health_max = Field<float>(p, r.health_max);
      if (!std::isfinite(l.health)) l.health = 0.f;
      if (!std::isfinite(l.health_max) || l.health_max < 0.f) l.health_max = 0.f;
      // Destroyed: its state says Dead, or its health is 0 while its state says it was in play.
      // A turret not in play yet (Invalid, Deactivated, Disabled: a gun balloon before its wave,
      // a tear's turret before the tear opens) may read 0 health without being destroyed, and
      // telling the other game "destroyed" then would silence a live one there.
      if (r.state.offset > 0) {
        const uint8_t state = Field<uint8_t>(p, r.state);
        e.state = state;
        l.dead = state == kStateDead ||
                 (!(l.health > 0.f) && state != 0 && state != 1 && state != kStateDisabled);
        if (!l.dead && !(l.health > 0.f)) l.health = 0.f;  // not in play: no damage counted
      } else {
        l.dead = !(l.health > 0.f);
      }
      l.ally = r.faction_id.offset > 0 && foe::OfId(Field<uint8_t>(p, r.faction_id)) == foe::Side::Ally;
      l.firing = !r.firing_mask || (Field<uint32_t>(p, r.firing) & r.firing_mask) != 0;
    } else {
      e.ref = Ref{};
    }
    Track& k = e.track;
    const bool was_dead = k.there && k.dead, was_ally = k.there && k.ally;
    const Act a = k.Step(l, now_ms, g_remote_kill);
    if (k.there && k.dead && !was_dead)
      SetLast(Short(path) + " destroyed here (state " + std::to_string(e.state) + ", health " +
              std::to_string(static_cast<int>(l.health)) + ")");
    if (k.there && k.ally && !was_ally) SetLast(Short(path) + " fights for our player here");
    const float pending = a.write_health ? std::max(l.health - a.health, 0.f) : 0.f;
    if (pending > 0.f || a.set_firing || a.kill) {
      if (a.set_firing || a.kill)
        SetLast(Short(path) + (a.kill ? ": asked the game to destroy it" : a.firing ? ": fires again" : ": holds its fire") +
                " (" + a.why + ")");
      gt::Post([ref = e.ref, name = Short(path), pending, sf = a.set_firing, f = a.firing, kill = a.kill] {
        Apply(ref, name, pending, sf, f, kill);
      });
      std::lock_guard lock(g_mu);
      if (pending > 0.f) ++g_status.writes;
      if (a.set_firing && !a.firing) ++g_status.holds;
      if (a.kill) ++g_status.kills;
    }
    if (a.send && connected) {
      net::SendGame(proto::Encode(k.Message(path)), true);
      std::lock_guard lock(g_mu);
      ++g_status.sent;
    }
    if (k.there) {
      ++st.ours;
      st.dead += k.dead;
      st.ally += k.ally;
      st.silenced += k.silenced;
    }
    if (k.other_known) {
      ++st.other_known;
      st.other_dead += k.other_dead;
      st.other_ally += k.other_ally;
    }
  }
  std::lock_guard lock(g_mu);
  g_status.readable = st.readable;
  g_status.ours = st.ours;
  g_status.dead = st.dead;
  g_status.ally = st.ally;
  g_status.silenced = st.silenced;
  g_status.other_known = st.other_known;
  g_status.other_dead = st.other_dead;
  g_status.other_ally = st.other_ally;
}

Status GetStatus() {
  std::lock_guard lock(g_mu);
  return g_status;
}

}  // namespace it::game::turrets
