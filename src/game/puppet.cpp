#include "core/crash.h"
#include "game/puppet.h"

#include <windows.h>

#include <atomic>
#include <bit>
#include <cmath>
#include <cstdio>
#include <mutex>

#include "core/log.h"
#include "core/safe_read.h"
#include "game/call.h"
#include "game/game_thread.h"
#include "ue/mem.h"
#include "ue/names.h"
#include "ue/objects.h"
#include "ue/reflection.h"

namespace it::game::puppet {
namespace {
namespace obj = ue::objects;
using ue::reflection::Prop;

enum class Req { None, Spawn, Nudge, Remove, Walk, ProbeMe };

std::mutex g_mu;  // guards the fields below
Req g_req = Req::None;
SpawnSpec g_req_spec;
Status g_status;
std::atomic<uintptr_t> g_actor{0};
std::atomic<uintptr_t> g_actor_cls{0};  // class of g_actor, for Alive()
std::atomic<uintptr_t> g_controller{0};  // controller we gave the puppet (or 0)
std::atomic<uintptr_t> g_controller_cls{0};
WalkMode g_req_walk = WalkMode::Teleport;
int g_probe_me_ticks = 0;  // sampler ticks left for RequestProbeMe (sampler thread only)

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
  const call::Function* set_collision = nullptr;
  const call::Function* set_trace = nullptr;
  uintptr_t primitive = 0;
  Prop components;
  uint8_t no_collision = 0;
  Prop pawn_cyl, cyl_height;  // Pawn.CylinderComponent, CylinderComponent.CollisionHeight
  Prop pawn_mesh, pawn_controller, physics;  // Pawn.Mesh, Pawn.Controller, Actor.Physics
  Prop attach_set;                           // XPawn.AttachmentSetArchetype (optional)
  Prop velocity, accel;                       // Actor.Velocity, Actor.Acceleration
  Prop accel_rate;                            // Pawn.AccelRate
  const call::Function* spawn_controller = nullptr;  // Pawn.SpawnDefaultController
  // Animation inputs (XPawn), for the walk experiment; offsets inside the structs below.
  Prop anim_speed;     // XPawn.ReplicatedAnimatedSpeed (XReplicatedAnimatedSpeed)
  Prop anim_speed_val; // XReplicatedAnimatedSpeed.AnimatedSpeedOverride (bool flag is at +0)
  Prop blend;          // XPawn.SpeedBlendWeightParams (XSpeedBlendWeightParams)
  Prop blend_cp, blend_w;  // .SpeedCPLastSetValue, .CurrentSpeedWeight
  Prop post_vel;       // XPawn.LastPostPhysicsVelocity
  const call::Function* restore_attach = nullptr;  // XPawn.OnRestoreAttachmentsForDeadPawn
} r;

// Our actor, not a recycled object at the same address: live in GObjects AND still our class.
bool Alive(uintptr_t actor) {
  return actor && obj::IsValid(actor) && obj::ClassOf(actor) == g_actor_cls.load();
}

// UEnum.Names is the TArray<FName> after UField (docs/offsets.md).
uint8_t NoCollisionType() {
  const auto type = obj::FindByPath("Engine.Actor.ECollisionType", "Enum");
  ue::TArrayRaw names{};
  if (!obj::IsValid(type) || !core::SafeRead(type + 0x2C, names) || !names.data ||
      names.num < 2 || names.num > 255 || names.max < names.num) return 0;
  for (uint32_t i = 1; i < names.num; ++i) {
    if (ue::names::Get(ue::RI32(names.data + i * 8)) == "COLLIDE_NoCollision")
      return static_cast<uint8_t>(i);
  }
  return 0;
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
  const uintptr_t actor_cls = obj::FindByPath("Engine.Actor", "Class");
  const bool pawn_props = pawn_cls && actor_cls &&
                          ue::reflection::FindProp(pawn_cls, "Mesh", r.pawn_mesh) &&
                          ue::reflection::FindProp(pawn_cls, "Controller", r.pawn_controller) &&
                          ue::reflection::FindProp(actor_cls, "Physics", r.physics) &&
                          ue::reflection::FindProp(actor_cls, "Velocity", r.velocity) &&
                          ue::reflection::FindProp(actor_cls, "Acceleration", r.accel) &&
                          ue::reflection::FindProp(pawn_cls, "AccelRate", r.accel_rate);
  r.set_collision = call::Describe("Engine.Actor.SetCollisionType");
  r.set_trace = call::Describe("Engine.PrimitiveComponent.SetTraceBlocking");
  r.primitive = obj::FindByPath("Engine.PrimitiveComponent", "Class");
  r.no_collision = NoCollisionType();
  if (actor_cls) ue::reflection::FindProp(actor_cls, "AllComponents", r.components);
  r.spawn_controller = call::Describe("Engine.Pawn.SpawnDefaultController");
  if (!pawn_props) LOG_WARN("Puppet: Pawn.Mesh/Controller or Actor.Physics not found");
  if (const uintptr_t xpawn = obj::FindByPath("XCore.XPawn", "Class")) {
    ue::reflection::FindProp(xpawn, "AttachmentSetArchetype", r.attach_set);
    ue::reflection::FindProp(xpawn, "ReplicatedAnimatedSpeed", r.anim_speed);
    ue::reflection::FindProp(xpawn, "SpeedBlendWeightParams", r.blend);
    ue::reflection::FindProp(xpawn, "LastPostPhysicsVelocity", r.post_vel);
  }
  if (const uintptr_t st = obj::FindByPath("XCore.XPawn.XReplicatedAnimatedSpeed", "ScriptStruct"))
    ue::reflection::FindProp(st, "AnimatedSpeedOverride", r.anim_speed_val);
  if (const uintptr_t st = obj::FindByPath("XCore.XPawn.XSpeedBlendWeightParams", "ScriptStruct")) {
    ue::reflection::FindProp(st, "SpeedCPLastSetValue", r.blend_cp);
    ue::reflection::FindProp(st, "CurrentSpeedWeight", r.blend_w);
  }
  r.restore_attach = call::Describe("XCore.XPawn.OnRestoreAttachmentsForDeadPawn");
  r.ok = props && pawn_props && r.spawn && r.set_mesh && r.set_loc && r.set_rot && r.get_local &&
         r.get_floating && r.get_world && r.get_floating_rot;
  if (!r.ok) SetLast("cannot resolve SkeletalMeshActorSpawnable / its functions (see log)");
  return r.ok;
}

// Actor target flags alone did not stop hits. Ask the engine to update its
// collision structures, then turn off traces on the actor's own primitives.
bool DisableCollision(uintptr_t actor) {
  if (!gt::IsGameThread() || !obj::IsValid(actor) || !r.no_collision ||
      !r.set_collision || r.set_collision->native_index != 0 ||
      !r.set_trace || r.set_trace->native_index != 0 || !obj::IsValid(r.primitive) ||
      r.components.offset < 0 || r.components.type != "ArrayProperty") return false;
  call::Params mode(*r.set_collision);
  if (!mode.Set("NewCollisionType", r.no_collision) || !call::Invoke(actor, mode)) return false;
  ue::TArrayRaw list{};
  uintptr_t items[128];
  if (!obj::IsValid(actor) ||
      !core::SafeRead(actor + static_cast<uintptr_t>(r.components.offset), list) ||
      !list.num || list.num > 128 || list.num > list.max ||
      !core::SafeCopy(items, reinterpret_cast<const void*>(list.data), list.num * sizeof(uintptr_t)))
    return false;
  unsigned changed = 0;
  for (unsigned i = 0; i < list.num; ++i) {
    const auto item = items[i];
    if (!obj::IsValid(item) || obj::OuterOf(item) != actor ||
        !ue::reflection::IsA(obj::ClassOf(item), r.primitive)) continue;
    call::Params trace(*r.set_trace);
    if (!trace.Set("NewBlockZeroExtent", 0u) || !trace.Set("NewBlockNonZeroExtent", 0u) ||
        !call::Invoke(item, trace)) return false;
    ++changed;
  }
  LOG_INFO("Puppet: COLLIDE_NoCollision=%u, trace blocking disabled on %u primitives",
           r.no_collision, changed);
  return changed > 0;
}

// Both Actor flags share one DWORD on CL 29795. Validate the reflected layout before
// touching our new instance. Never write the template or any other bits in the word.
bool IgnoreProjectiles(uintptr_t actor, uintptr_t cls) {
  constexpr uintptr_t kBoolMask = 0x58;  // UBoolProperty metadata, docs/offsets.md
  auto resolve = [](uintptr_t type, const char* name, Prop& prop, uint32_t& mask) {
    return ue::reflection::FindProp(type, name, prop) && prop.type == "BoolProperty" &&
           prop.elem_size == 4 && prop.offset > 0 && obj::IsValid(prop.ptr) &&
           core::SafeRead(prop.ptr + kBoolMask, mask) && std::has_single_bit(mask);
  };
  Prop target, blocks;
  uint32_t a{}, b{};
  if (!gt::IsGameThread() || !obj::IsValid(cls) ||
      !resolve(cls, "bProjTarget", target, a) || !resolve(cls, "bBlocksBullets", blocks, b) ||
      target.offset != blocks.offset || a == b || !obj::IsValid(actor) || obj::ClassOf(actor) != cls)
    return false;
  const auto addr = actor + static_cast<uintptr_t>(target.offset);
  uint32_t before{}, after{};
  if (!core::SafeRead(addr, before)) return false;
  const uint32_t desired = before & ~(a | b);
  if ((before != desired && !core::SafeWrite(addr, desired)) ||
      !core::SafeRead(addr, after) || after != desired) return false;
  LOG_INFO("Puppet: bProjTarget=%08X bBlocksBullets=%08X masks @+0x%X: %08X -> %08X",
           a, b, target.offset, before, after);
  return true;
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

void DoRemove();

void DoSpawn(const PlayerSnapshot& s, const SpawnSpec& spec) {
  core::crash::last = "puppet.DoSpawn";
  if (!s.has_pawn) return SetLast("no pawn: load a map first");
  if (g_actor.load()) return SetLast("already spawned: Remove first");
  // Resolve everything here (sampler thread): FindByPath scans all objects.
  uintptr_t tmpl = 0, cls = r.cls, mesh = 0, head = 0;
  if (spec.pawn) {
    tmpl = obj::FindByPath(spec.pawn_template.c_str());
    if (!tmpl) return SetLast("pawn template not loaded in this map: " + spec.pawn_template);
    cls = obj::ClassOf(tmpl);
    if (!spec.head_set.empty()) {
      head = obj::FindByPath(spec.head_set.c_str(), "XActorAttachmentSet");
      if (!head) return SetLast("head set not loaded in this map: " + spec.head_set);
    }
  }
  if (!spec.body_mesh.empty()) {
    mesh = obj::FindByPath(spec.body_mesh.c_str(), "SkeletalMesh");
    if (!mesh) return SetLast("mesh not loaded in this map: " + spec.body_mesh);
  } else if (!spec.pawn) {
    return SetLast("a mesh actor needs a mesh");
  }
  // 200 units in front of the player, facing them.
  const double yaw = (s.rotation[1] & 0xFFFF) * (2.0 * 3.14159265358979 / 65536.0);
  Vec at{s.location[0] + static_cast<float>(200.0 * std::cos(yaw)),
         s.location[1] + static_cast<float>(200.0 * std::sin(yaw)), s.location[2]};
  const Rot face{0, (s.rotation[1] + 32768) & 0xFFFF, 0};
  const bool is_pawn = spec.pawn;
  const bool want_controller = spec.pawn && spec.controller;
  const uintptr_t pc = s.pc, pawn = s.pawn;
  const int section = s.floating_section < 0 ? 0 : s.floating_section;
  gt::Post([=]() mutable {
    if (!obj::IsValid(pc) || !obj::IsValid(cls) || (tmpl && !obj::IsValid(tmpl)) ||
        (mesh && !obj::IsValid(mesh)) || (head && !obj::IsValid(head)))
      return SetLast("spawn skipped: controller/class/template/mesh no longer valid");
    // A mesh's origin is at its feet but a pawn's location is the centre of its collision
    // cylinder: lower a mesh actor by the player's half-height; a pawn uses the same height.
    float half_height = 0.f;
    if (!is_pawn && r.pawn_cyl.offset >= 0 && r.cyl_height.offset >= 0 && obj::IsValid(pawn)) {
      const uintptr_t cyl = ue::RPtr(pawn + static_cast<uintptr_t>(r.pawn_cyl.offset));
      if (obj::IsValid(cyl) &&
          core::SafeRead(cyl + static_cast<uintptr_t>(r.cyl_height.offset), half_height) &&
          half_height > 0.f && half_height < 500.f)
        at.z -= half_height;
      else
        half_height = 0.f;
    }
    call::Params p(*r.spawn);
    p.Set("SpawnClass", cls);
    p.Set("SpawnLocation", at);
    p.Set("SpawnRotation", face);
    p.Set("bNoCollisionFail", uint32_t{1});
    p.Set("FloatingSectionIndex", section);
    if (tmpl) p.Set("ActorTemplate", tmpl);
    uintptr_t actor = 0;
    if (!call::Invoke(pc, p) || !p.Get("ReturnValue", actor) || !obj::IsValid(actor) ||
        obj::ClassOf(actor) != cls)
      return SetLast("Spawn returned nothing");
    if (actor == tmpl || actor == pawn || actor == pc) return SetLast("spawn returned existing actor");
    g_actor_cls = cls;
    g_actor = actor;
    const uintptr_t comp_off = static_cast<uintptr_t>(is_pawn ? r.pawn_mesh.offset : r.comp.offset);
    const uintptr_t comp = ue::RPtr(actor + comp_off);
    std::string mesh_state = "kept";
    if (mesh) {
      call::Params m(*r.set_mesh);
      mesh_state = obj::IsValid(comp) && m.Set("NewMesh", mesh) && call::Invoke(comp, m)
                       ? "set" : "NOT set (component missing?)";
    }
    std::string head_state = "-";
    if (head) {
      // Our own pawn instance only (never the archetype): point it at the head set, then ask
      // XPawn to (re)build its attachments.
      if (r.attach_set.offset < 0) {
        head_state = "no AttachmentSetArchetype field";
      } else if (!core::SafeWrite(actor + static_cast<uintptr_t>(r.attach_set.offset), head)) {
        head_state = "write failed";
      } else if (!r.restore_attach) {
        head_state = "set written; OnRestoreAttachmentsForDeadPawn not found";
      } else {
        call::Params q(*r.restore_attach);
        head_state = call::Invoke(actor, q) ? "set + OnRestoreAttachmentsForDeadPawn called"
                                            : "set; OnRestoreAttachmentsForDeadPawn refused";
      }
    }
    std::string extra;
    if (is_pawn && want_controller) {
      if (!r.spawn_controller) {
        extra += "; SpawnDefaultController not found";
      } else {
        call::Params c(*r.spawn_controller);
        extra += call::Invoke(actor, c) ? "; SpawnDefaultController called"
                                         : "; SpawnDefaultController refused";
        const uintptr_t ctl = ue::RPtr(actor + static_cast<uintptr_t>(r.pawn_controller.offset));
        if (obj::IsValid(ctl)) {
          g_controller_cls = obj::ClassOf(ctl);
          g_controller = ctl;
        }
      }
    }
    if (is_pawn) {
      const uintptr_t controller = ue::RPtr(actor + static_cast<uintptr_t>(r.pawn_controller.offset));
      uint8_t physics = 0;
      core::SafeRead(actor + static_cast<uintptr_t>(r.physics.offset), physics);
      if (!DisableCollision(actor) || !IgnoreProjectiles(actor, cls)) {
        LOG_ERROR("Puppet: failed to verify projectile flags, removing pawn");
        DoRemove();
        return;
      }
      extra += "; controller " + (controller ? obj::FullName(controller) : std::string("none")) +
              "; physics " + std::to_string(physics);
    }
    char buf[512];
    std::snprintf(buf, sizeof(buf),
                  "spawned %s at (%.0f, %.0f, %.0f) (feet: -%.0f) section %d; mesh %s; head %s%s",
                  obj::FullName(actor).c_str(), at.x, at.y, at.z, half_height, section,
                  mesh_state.c_str(), head_state.c_str(), extra.c_str());
    SetLast(buf);
  });
}

void DoNudge(const PlayerSnapshot& s) {
  core::crash::last = "puppet.DoNudge";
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

// One step of the walk test; re-posts itself for the next frame until the time is up.
struct Walk {
  uintptr_t actor;
  WalkMode mode;
  bool probed;
  bool turned;      // second half walks back
  Vec dir;          // unit, horizontal
  Vec start;
  LARGE_INTEGER t0, last;
  int frames;
};

double Seconds(const LARGE_INTEGER& a, const LARGE_INTEGER& b) {
  LARGE_INTEGER f;
  QueryPerformanceFrequency(&f);
  return static_cast<double>(b.QuadPart - a.QuadPart) / static_cast<double>(f.QuadPart);
}

// What the animation sees: speed control value/weight, our Velocity, post-physics velocity.
std::string AnimProbe(uintptr_t actor) {
  auto f = [actor](const Prop& outer, const Prop& inner) {
    float v = -1.f;
    if (outer.offset >= 0 && inner.offset >= 0)
      core::SafeRead(actor + static_cast<uintptr_t>(outer.offset + inner.offset), v);
    return v;
  };
  Vec vel{}, post{}, acc{};
  uint8_t physics = 0xFF;
  if (r.accel.offset >= 0) core::SafeRead(actor + static_cast<uintptr_t>(r.accel.offset), acc);
  if (r.physics.offset >= 0) core::SafeRead(actor + static_cast<uintptr_t>(r.physics.offset), physics);
  const uintptr_t ctl = r.pawn_controller.offset >= 0
                            ? ue::RPtr(actor + static_cast<uintptr_t>(r.pawn_controller.offset)) : 0;
  if (r.velocity.offset >= 0) core::SafeRead(actor + static_cast<uintptr_t>(r.velocity.offset), vel);
  if (r.post_vel.offset >= 0) core::SafeRead(actor + static_cast<uintptr_t>(r.post_vel.offset), post);
  char buf[384];
  std::snprintf(buf, sizeof(buf),
                "SpeedCP %.2f, SpeedWeight %.2f, speed override %.0f, Velocity (%.0f, %.0f, %.0f), "
                "post-physics (%.0f, %.0f, %.0f), Accel (%.0f, %.0f), physics %u, controller %s",
                f(r.blend, r.blend_cp), f(r.blend, r.blend_w), f(r.anim_speed, r.anim_speed_val),
                vel.x, vel.y, vel.z, post.x, post.y, post.z, acc.x, acc.y, physics,
                ctl ? "yes" : "none");
  return buf;
}

void WalkStep(Walk w) {
  constexpr float kSpeed = 150.f;  // units/s, a walking pace
  if (!Alive(w.actor)) return SetLast("walk test: actor gone");
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  const double total = Seconds(w.t0, now);
  const float dt = static_cast<float>(Seconds(w.last, now));
  w.last = now;
  const uintptr_t vel_off = static_cast<uintptr_t>(r.velocity.offset);
  if (!w.probed && total >= 1.0) {
    w.probed = true;
    LOG_INFO("Puppet: walk probe at 1 s: %s", AnimProbe(w.actor).c_str());
  }
  if (!w.turned && total >= 2.0) {
    w.turned = true;
    w.dir = Vec{-w.dir.x, -w.dir.y, 0};
    const Rot rot = GetVia<Rot>(r.get_floating_rot, w.actor);
    call::Params q(*r.set_rot);
    q.SetAt(0, Rot{0, (rot.yaw + 32768) & 0xFFFF, 0});
    call::Invoke(w.actor, q);
  }
  if (total >= 4.0) {
    core::SafeWrite(w.actor + vel_off, Vec{0, 0, 0});
    if (r.accel.offset >= 0) core::SafeWrite(w.actor + static_cast<uintptr_t>(r.accel.offset), Vec{0, 0, 0});
    if (w.mode == WalkMode::TeleportOverride && r.anim_speed.offset >= 0) {
      core::SafeWrite(w.actor + static_cast<uintptr_t>(r.anim_speed.offset), uint32_t{0});
      core::SafeWrite(w.actor + static_cast<uintptr_t>(r.anim_speed.offset + r.anim_speed_val.offset), 0.f);
    }
    const Vec end = GetVia<Vec>(r.get_floating, w.actor);
    const float dx = end.x - w.start.x, dy = end.y - w.start.y;
    char buf[200];
    std::snprintf(buf, sizeof(buf), "walk test: ended %.0f units from its start, %.1f s, %d frames",
                  std::sqrt(dx * dx + dy * dy), total, w.frames);
    return SetLast(buf);
  }
  ++w.frames;
  if (w.mode == WalkMode::Accel) {
    // Like player input: accelerate along dir; walking physics caps the speed at GroundSpeed.
    float rate = 2048.f;
    if (r.accel_rate.offset >= 0) core::SafeRead(w.actor + static_cast<uintptr_t>(r.accel_rate.offset), rate);
    if (!(rate > 0.f && rate < 100000.f)) rate = 2048.f;
    core::SafeWrite(w.actor + static_cast<uintptr_t>(r.accel.offset), Vec{w.dir.x * rate, w.dir.y * rate, 0});
  } else if (dt > 0.f && dt < 0.25f) {
    const Vec at = GetVia<Vec>(r.get_floating, w.actor);
    call::Params l(*r.set_loc);
    l.SetAt(0, Vec{at.x + w.dir.x * kSpeed * dt, at.y + w.dir.y * kSpeed * dt, at.z});
    call::Invoke(w.actor, l);
    core::SafeWrite(w.actor + vel_off, Vec{w.dir.x * kSpeed, w.dir.y * kSpeed, 0});
    if (w.mode == WalkMode::TeleportOverride && r.anim_speed.offset >= 0 && r.anim_speed_val.offset >= 0) {
      // bUseAnimatedSpeedOverride is the struct's only bool, so bit 0 of its first dword.
      core::SafeWrite(w.actor + static_cast<uintptr_t>(r.anim_speed.offset), uint32_t{1});
      core::SafeWrite(w.actor + static_cast<uintptr_t>(r.anim_speed.offset + r.anim_speed_val.offset), kSpeed);
    }
  }
  gt::Post([w] { WalkStep(w); });
}

void DoWalkTest(const PlayerSnapshot& s, WalkMode mode) {
  core::crash::last = "puppet.DoWalkTest";
  const uintptr_t actor = g_actor.load();
  if (!actor) return SetLast("nothing spawned");
  if (!s.has_pawn) return SetLast("no pawn");
  // Put the puppet 500 units ahead of the player's current view, then walk it to the view's
  // right for 2 s and back for 2 s, facing where it goes: legs in profile, always on screen.
  const double yaw = (s.rotation[1] & 0xFFFF) * (2.0 * 3.14159265358979 / 65536.0);
  const Vec fwd{static_cast<float>(std::cos(yaw)), static_cast<float>(std::sin(yaw)), 0};
  const Vec start{s.location[0] + fwd.x * 500.f, s.location[1] + fwd.y * 500.f, s.location[2]};
  const int32_t right_yaw = (s.rotation[1] + 16384) & 0xFFFF;
  gt::Post([=] {
    if (!Alive(actor)) return SetLast("walk test: actor gone");
    if (r.velocity.offset < 0 || r.accel.offset < 0) return SetLast("walk test: no Velocity/Acceleration field");
    call::Params l(*r.set_loc);
    l.SetAt(0, start);
    call::Invoke(actor, l);
    call::Params q(*r.set_rot);
    q.SetAt(0, Rot{0, right_yaw, 0});
    call::Invoke(actor, q);
    Walk w{};
    w.actor = actor;
    w.mode = mode;
    LOG_INFO("Puppet: walk probe at rest: %s", AnimProbe(actor).c_str());
    w.dir = Vec{-fwd.y, fwd.x, 0};  // fwd rotated +90 degrees (UE: +yaw turns right)
    w.start = GetVia<Vec>(r.get_floating, actor);
    QueryPerformanceCounter(&w.t0);
    w.last = w.t0;
    static const char* const kModeNames[] = {"teleport", "teleport+speed", "accel"};
    SetLast(std::string("walk test (") + kModeNames[static_cast<int>(mode)] + ") running...");
    WalkStep(w);
  });
}

void DoRemove() {
  core::crash::last = "puppet.DoRemove";
  const uintptr_t actor = g_actor.exchange(0);
  if (!actor) return SetLast("nothing spawned");
  const uintptr_t life_off = static_cast<uintptr_t>(r.lifespan.offset);
  gt::Post([=] {
    if (!Alive(actor)) return SetLast("remove: actor already gone");
    // Actor.Destroy is a numbered native in stock UE3; LifeSpan makes the engine destroy the
    // actor itself on its next tick (LifeSpanExpired -> Destroy).
    const bool ok = core::SafeWrite(actor + life_off, 0.001f);
    std::string ctl_state;
    const uintptr_t ctl = g_controller.exchange(0);
    if (ctl && obj::IsValid(ctl) && obj::ClassOf(ctl) == g_controller_cls.load())
      ctl_state = core::SafeWrite(ctl + life_off, 0.001f) ? "; controller too" : "; controller write failed";
    SetLast(std::string(ok ? "remove: LifeSpan set, engine destroys it next tick" : "remove: write failed") +
            ctl_state);
  });
}

}  // namespace

void RequestSpawn(const SpawnSpec& spec) {
  std::lock_guard lock(g_mu);
  g_req = Req::Spawn;
  g_req_spec = spec;
}
void RequestNudge() {
  std::lock_guard lock(g_mu);
  g_req = Req::Nudge;
}
void RequestWalkTest(WalkMode mode) {
  std::lock_guard lock(g_mu);
  g_req = Req::Walk;
  g_req_walk = mode;
}
void RequestProbeMe() {
  core::crash::last = "puppet.RequestProbeMe";
  std::lock_guard lock(g_mu);
  g_req = Req::ProbeMe;
}
void RequestRemove() {
  std::lock_guard lock(g_mu);
  g_req = Req::Remove;
}

void Tick(const PlayerSnapshot& s) {
  Req req;
  SpawnSpec spec;
  WalkMode walk;
  {
    std::lock_guard lock(g_mu);
    req = g_req;
    spec = g_req_spec;
    walk = g_req_walk;
    g_req = Req::None;
  }
  if (req != Req::None && Resolve()) {
    switch (req) {
      case Req::Spawn: DoSpawn(s, spec); break;
      case Req::Nudge: DoNudge(s); break;
      case Req::Remove: DoRemove(); break;
      case Req::Walk: DoWalkTest(s, walk); break;
      case Req::ProbeMe: g_probe_me_ticks = 41; SetLast("probing your pawn for 4 s: walk now"); break;
      default: break;
    }
  }
  // Sampler thread, ~10 Hz: guarded reads only.
  if (g_probe_me_ticks > 0) {
    --g_probe_me_ticks;
    if (g_probe_me_ticks % 10 == 0 && s.has_pawn && obj::IsValid(s.pawn))
      LOG_INFO("Puppet: probe of your pawn: %s", AnimProbe(s.pawn).c_str());
  }
  uintptr_t actor = g_actor.load();
  if (actor && !Alive(actor)) {
    g_controller = 0;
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
