#include "game/puppet.h"

#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstdio>
#include <mutex>

#include "core/log.h"
#include "core/safe_read.h"
#include "game/call.h"
#include "game/game_thread.h"
#include "ue/mem.h"
#include "ue/objects.h"
#include "ue/reflection.h"

namespace it::game::puppet {
namespace {
namespace obj = ue::objects;
using ue::reflection::Prop;

enum class Req { None, Spawn, Nudge, Remove };

std::mutex g_mu;  // guards the fields below
Req g_req = Req::None;
std::string g_req_mesh;
Status g_status;
std::atomic<uintptr_t> g_actor{0};

struct Vec { float x, y, z; };
struct Rot { int32_t pitch, yaw, roll; };

void SetLast(const std::string& s) {
  LOG_INFO("Puppet: %s", s.c_str());
  std::lock_guard lock(g_mu);
  g_status.last = s;
}

// Resolved once on the sampler thread (FindByPath scans every object).
struct Resolved {
  bool ok = false;
  uintptr_t cls = 0;  // Engine.SkeletalMeshActorSpawnable
  const call::Function* spawn = nullptr;
  const call::Function* set_mesh = nullptr;
  const call::Function* set_loc = nullptr;  // XSetFloatingLocationAndMoveActor
  const call::Function* set_rot = nullptr;  // XSetFloatingRotationAndMoveActor
  const call::Function* get_local = nullptr;
  const call::Function* get_floating = nullptr;
  const call::Function* get_world = nullptr;
  const call::Function* get_floating_rot = nullptr;
  Prop comp, loc, rot, lifespan;
  Prop pawn_cyl, cyl_height;  // Pawn.CylinderComponent, CylinderComponent.CollisionHeight
} r;

// Our actor, not a recycled object at the same address: live in GObjects AND still our class.
bool Alive(uintptr_t actor) {
  return actor && obj::IsValid(actor) && obj::ClassOf(actor) == r.cls;
}

bool Resolve() {
  if (r.ok) return true;
  r.cls = obj::FindByPath("Engine.SkeletalMeshActorSpawnable", "Class");
  r.spawn = call::Describe("Engine.Actor.Spawn");
  r.set_mesh = call::Describe("Engine.SkeletalMeshComponent.SetSkeletalMesh");
  // Infinite renamed SetLocation/SetRotation to XSetLocal*AndMoveActor but kept them numbered
  // natives (267/299), which ProcessEvent cannot call. The XSetFloating* pair is unnumbered.
  r.set_loc = call::Describe("Engine.Actor.XSetFloatingLocationAndMoveActor");
  r.set_rot = call::Describe("Engine.Actor.XSetFloatingRotationAndMoveActor");
  r.get_local = call::Describe("Engine.Actor.XGetLocalLocation");
  r.get_floating = call::Describe("Engine.Actor.XGetFloatingLocation");
  r.get_world = call::Describe("Engine.Actor.XGetWorldLocation");
  r.get_floating_rot = call::Describe("Engine.Actor.XGetFloatingRotation");
  const bool props = r.cls &&
                     ue::reflection::FindProp(r.cls, "SkeletalMeshComponent", r.comp) &&
                     ue::reflection::FindProp(r.cls, "XPrivateLocalLocation", r.loc) &&
                     ue::reflection::FindProp(r.cls, "XPrivateLocalRotation", r.rot) &&
                     ue::reflection::FindProp(r.cls, "LifeSpan", r.lifespan);
  const uintptr_t pawn_cls = obj::FindByPath("Engine.Pawn", "Class");
  const uintptr_t cyl_cls = obj::FindByPath("Engine.CylinderComponent", "Class");
  const bool ground = pawn_cls && cyl_cls &&
                      ue::reflection::FindProp(pawn_cls, "CylinderComponent", r.pawn_cyl) &&
                      ue::reflection::FindProp(cyl_cls, "CollisionHeight", r.cyl_height);
  if (!ground) LOG_WARN("Puppet: Pawn.CylinderComponent/CollisionHeight not found; puppet will float");
  r.ok = props && r.spawn && r.set_mesh && r.set_loc && r.set_rot && r.get_local &&
         r.get_floating && r.get_world && r.get_floating_rot;
  if (!r.ok) SetLast("cannot resolve SkeletalMeshActorSpawnable / its functions (see log)");
  return r.ok;
}

// Calls a no-argument getter that returns a struct (game thread).
template <typename T>
T GetVia(const call::Function* f, uintptr_t actor) {
  T v{};
  call::Params p(*f);
  if (call::Invoke(actor, p)) p.Get("ReturnValue", v);
  return v;
}

std::string Spaces(const char* who, uintptr_t actor, uintptr_t loc_off) {
  Vec priv{};
  core::SafeRead(actor + loc_off, priv);
  const Vec l = GetVia<Vec>(r.get_local, actor);
  const Vec f = GetVia<Vec>(r.get_floating, actor);
  const Vec w = GetVia<Vec>(r.get_world, actor);
  char buf[320];
  std::snprintf(buf, sizeof(buf),
                "%s: private (%.1f %.1f %.1f) local (%.1f %.1f %.1f) floating (%.1f %.1f %.1f) "
                "world (%.1f %.1f %.1f)",
                who, priv.x, priv.y, priv.z, l.x, l.y, l.z, f.x, f.y, f.z, w.x, w.y, w.z);
  return buf;
}

void DoSpawn(const PlayerSnapshot& s, const std::string& mesh_path) {
  if (!s.has_pawn) return SetLast("no pawn: load a map first");
  if (g_actor.load()) return SetLast("already spawned: Remove first");
  const uintptr_t mesh = obj::FindByPath(mesh_path.c_str(), "SkeletalMesh");
  if (!mesh) return SetLast("mesh not loaded in this map: " + mesh_path);
  // 200 units in front of the player, facing them.
  const double yaw = (s.rotation[1] & 0xFFFF) * (2.0 * 3.14159265358979 / 65536.0);
  Vec at{s.location[0] + static_cast<float>(200.0 * std::cos(yaw)),
               s.location[1] + static_cast<float>(200.0 * std::sin(yaw)), s.location[2]};
  const Rot face{0, (s.rotation[1] + 32768) & 0xFFFF, 0};
  const uintptr_t pc = s.pc, pawn = s.pawn, cls = r.cls,
                  comp_off = static_cast<uintptr_t>(r.comp.offset);
  const int cyl_off = r.pawn_cyl.offset, height_off = r.cyl_height.offset;
  const int section = s.floating_section < 0 ? 0 : s.floating_section;
  const call::Function* spawn = r.spawn;
  const call::Function* set_mesh = r.set_mesh;
  gt::Post([=]() mutable {
    if (!obj::IsValid(pc) || !obj::IsValid(cls) || !obj::IsValid(mesh))
      return SetLast("spawn skipped: controller/class/mesh no longer valid");
    // The pawn's location is the centre of its collision cylinder; a mesh's origin is at its
    // feet. Put the puppet's feet where the player's feet are.
    float half_height = 0.f;
    if (cyl_off >= 0 && height_off >= 0 && obj::IsValid(pawn)) {
      const uintptr_t cyl = ue::RPtr(pawn + static_cast<uintptr_t>(cyl_off));
      if (obj::IsValid(cyl) && core::SafeRead(cyl + static_cast<uintptr_t>(height_off), half_height) &&
          half_height > 0.f && half_height < 500.f)
        at.z -= half_height;
      else
        half_height = 0.f;
    }
    call::Params p(*spawn);
    p.Set("SpawnClass", cls);
    p.Set("SpawnLocation", at);
    p.Set("SpawnRotation", face);
    p.Set("bNoCollisionFail", uint32_t{1});
    p.Set("FloatingSectionIndex", section);
    uintptr_t actor = 0;
    if (!call::Invoke(pc, p) || !p.Get("ReturnValue", actor) || !Alive(actor))
      return SetLast("Spawn returned nothing");
    const uintptr_t comp = ue::RPtr(actor + comp_off);
    bool mesh_ok = false;
    if (obj::IsValid(comp)) {
      call::Params m(*set_mesh);
      mesh_ok = m.Set("NewMesh", mesh) && call::Invoke(comp, m);
    }
    g_actor = actor;
    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "spawned %s at (%.0f, %.0f, %.0f) (feet: -%.0f) section %d; mesh %s",
                  obj::FullName(actor).c_str(), at.x, at.y, at.z, half_height, section,
                  mesh_ok ? "set" : "NOT set (component missing?)");
    SetLast(buf);
  });
}

void DoNudge(const PlayerSnapshot& s) {
  const uintptr_t actor = g_actor.load();
  if (!actor) return SetLast("nothing spawned");
  const uintptr_t loc_off = static_cast<uintptr_t>(r.loc.offset);
  const uintptr_t pawn = s.pawn;
  gt::Post([=] {
    if (!Alive(actor)) return SetLast("nudge skipped: actor gone");
    if (obj::IsValid(pawn)) LOG_INFO("Puppet: %s", Spaces("player", pawn, loc_off).c_str());
    LOG_INFO("Puppet: %s", Spaces("puppet before", actor, loc_off).c_str());
    const Vec before = GetVia<Vec>(r.get_floating, actor);
    const Rot rb = GetVia<Rot>(r.get_floating_rot, actor);
    call::Params l(*r.set_loc);
    l.SetAt(0, Vec{before.x + 100.f, before.y, before.z});
    const bool ok_l = call::Invoke(actor, l);
    call::Params q(*r.set_rot);
    q.SetAt(0, Rot{rb.pitch, (rb.yaw + 16384) & 0xFFFF, rb.roll});
    const bool ok_r = call::Invoke(actor, q);
    LOG_INFO("Puppet: %s", Spaces("puppet after", actor, loc_off).c_str());
    const Vec after = GetVia<Vec>(r.get_floating, actor);
    const Rot ra = GetVia<Rot>(r.get_floating_rot, actor);
    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "nudge: XSetFloatingLocation ok=%d X %.1f -> %.1f (expect +100); "
                  "XSetFloatingRotation ok=%d yaw %d -> %d (expect +16384)",
                  ok_l, before.x, after.x, ok_r, rb.yaw & 0xFFFF, ra.yaw & 0xFFFF);
    SetLast(buf);
  });
}

void DoRemove() {
  const uintptr_t actor = g_actor.exchange(0);
  if (!actor) return SetLast("nothing spawned");
  const uintptr_t life_off = static_cast<uintptr_t>(r.lifespan.offset);
  gt::Post([=] {
    if (!Alive(actor)) return SetLast("remove: actor already gone");
    // Actor.Destroy is a numbered native in stock UE3; LifeSpan makes the engine destroy the
    // actor itself on its next tick (LifeSpanExpired -> Destroy).
    const bool ok = core::SafeWrite(actor + life_off, 0.001f);
    SetLast(ok ? "remove: LifeSpan set, engine destroys it next tick" : "remove: write failed");
  });
}

}  // namespace

void RequestSpawn(const std::string& mesh_path) {
  std::lock_guard lock(g_mu);
  g_req = Req::Spawn;
  g_req_mesh = mesh_path;
}
void RequestNudge() {
  std::lock_guard lock(g_mu);
  g_req = Req::Nudge;
}
void RequestRemove() {
  std::lock_guard lock(g_mu);
  g_req = Req::Remove;
}

void Tick(const PlayerSnapshot& s) {
  Req req;
  std::string mesh;
  {
    std::lock_guard lock(g_mu);
    req = g_req;
    mesh = g_req_mesh;
    g_req = Req::None;
  }
  if (req != Req::None && Resolve()) {
    switch (req) {
      case Req::Spawn: DoSpawn(s, mesh); break;
      case Req::Nudge: DoNudge(s); break;
      case Req::Remove: DoRemove(); break;
      default: break;
    }
  }
  uintptr_t actor = g_actor.load();
  if (actor && !Alive(actor)) {
    uintptr_t expected = actor;
    if (g_actor.compare_exchange_strong(expected, 0)) SetLast("actor gone (map change or destroyed)");
    actor = 0;
  }
  const std::string name = actor ? obj::FullName(actor) : std::string();
  std::lock_guard lock(g_mu);
  g_status.alive = actor != 0;
  g_status.actor = name;
}

Status GetStatus() {
  std::lock_guard lock(g_mu);
  return g_status;
}

}  // namespace it::game::puppet
