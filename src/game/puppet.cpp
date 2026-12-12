#include "core/crash.h"
#include "game/puppet.h"

#include <windows.h>

#include <atomic>
#include <bit>
#include <cmath>
#include <cstdio>
#include <mutex>

#include "core/log.h"
#include "core/paths.h"
#include "core/safe_read.h"
#include "game/call.h"
#include "game/game_thread.h"
#include "game/interp.h"
#include "net/net.h"
#include "ue/layout.h"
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

// The puppet is only shown here for now: the one place where positions are verified to be
// plain world coordinates on both PCs (floating section 0, PLAN.md Phase 4 step 2).
constexpr const char* kHubMap = "DLCA_Master_P";
constexpr uint32_t kStaleMs = 3000;  // no state from the other player for this long: remove
// The socket on a body mesh that the game's own head attachments use
// (XActorAttachment.BoneOrSocketName of DLCA_Arc_XActorAttachments.DLCA_MaleHead_Toasty).
constexpr const char* kHeadSocket = "HeadRIGsocket";

std::atomic<bool> g_follow{true};      // show the other player as a puppet (overlay checkbox)
std::atomic<bool> g_local_hub{false};  // our own pawn is in the hub, section 0 (sampler)

// One actor of ours. A pointer alone is not an identity: the engine reuses the address of a
// destroyed actor, also for a new actor of the same class (PLAN.md open question 8). The
// GObjects index and the FName (name + instance number) are compared on every use as well.
struct ActorRef {
  uintptr_t ptr{};
  int32_t index{-1};
  int32_t name{}, number{};
};

// Only accessed on the game thread. Both meshes have their origin at the feet.
struct Vec { float x, y, z; };
struct Rot { int32_t pitch, yaw, roll; };

// Where the head goes relative to the body: the body mesh's head socket, measured once in
// the body's own frame (as if the body had yaw 0).
struct HeadFit {
  bool ready{};
  int tries{};
  Vec offset{};  // from the body's origin (its feet)
  Rot rot{};
};

struct Puppet {
  ActorRef body, head;
  HeadFit fit;
  float height{};
  uint32_t serial{};  // unique per spawn; 0 = none
  bool net{};         // follows the other player (else: the overlay's test puppet)
};
Puppet current;
uint32_t g_serial = 0;    // game thread
uint32_t g_walk_gen = 0;  // game thread: only the newest walk test may move the puppet
Interp g_track;           // game thread
uint32_t g_track_recv = 0;
ULONGLONG g_probe_me_until = 0, g_probe_me_next = 0;  // sampler thread only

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
  // The head: where the body mesh's head socket is (see FitHead).
  const call::Function* get_socket = nullptr;  // SkeletalMeshComponent.GetSocketByName
  const call::Function* bone_loc = nullptr;    // SkeletalMeshComponent.GetBoneLocation
  const call::Function* bone_quat = nullptr;   // SkeletalMeshComponent.GetBoneQuaternion
  Prop sock_bone, sock_loc, sock_rot;          // SkeletalMeshSocket.BoneName/RelativeLocation/RelativeRotation
  int32_t head_socket = -1;                    // FName index of kHeadSocket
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
  Prop velocity, accel;
  // Animation inputs (XPawn), for the walk experiment; offsets inside the structs below.
  Prop anim_speed;     // XPawn.ReplicatedAnimatedSpeed (XReplicatedAnimatedSpeed)
  Prop anim_speed_val; // XReplicatedAnimatedSpeed.AnimatedSpeedOverride (bool flag is at +0)
  Prop blend;          // XPawn.SpeedBlendWeightParams (XSpeedBlendWeightParams)
  Prop blend_cp, blend_w;  // .SpeedCPLastSetValue, .CurrentSpeedWeight
  Prop post_vel;       // XPawn.LastPostPhysicsVelocity
  Prop delete_me;      // Actor.bDeleteMe (optional): set once the engine has destroyed it
  uint32_t delete_mask = 0;
} r;

// A UBoolProperty's bit mask (docs/offsets.md). False unless it is a single bit of a DWORD.
bool BoolProp(uintptr_t type, const char* name, Prop& prop, uint32_t& mask) {
  constexpr uintptr_t kBoolMask = 0x58;
  return ue::reflection::FindProp(type, name, prop) && prop.type == "BoolProperty" &&
         prop.elem_size == 4 && prop.offset > 0 && obj::IsValid(prop.ptr) &&
         core::SafeRead(prop.ptr + kBoolMask, mask) && std::has_single_bit(mask);
}

ActorRef Capture(uintptr_t actor) {
  ActorRef a;
  const auto& l = ue::L();
  if (!obj::IsValid(actor) || obj::ClassOf(actor) != r.cls ||
      !core::SafeRead(actor + static_cast<uintptr_t>(l.obj_index), a.index) ||
      !core::SafeRead(actor + static_cast<uintptr_t>(l.obj_name), a.name) ||
      !core::SafeRead(actor + static_cast<uintptr_t>(l.obj_name) + 4, a.number))
    return {};
  a.ptr = actor;
  return a;
}

// Still the actor we spawned: the live GObjects entry at the same index, with the same name
// and class, and not destroyed (a destroyed actor stays in GObjects until garbage collection).
bool Same(const ActorRef& a) {
  if (!a.ptr || !obj::IsValid(a.ptr) || obj::ClassOf(a.ptr) != r.cls) return false;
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

bool Alive(const Puppet& p) { return Same(p.body) && (!p.head.ptr || Same(p.head)); }

void Frame();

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
  r.get_socket = call::Describe("Engine.SkeletalMeshComponent.GetSocketByName");
  r.bone_loc = call::Describe("Engine.SkeletalMeshComponent.GetBoneLocation");
  r.bone_quat = call::Describe("Engine.SkeletalMeshComponent.GetBoneQuaternion");
  r.head_socket = ue::names::IndexOf(kHeadSocket);
  if (const uintptr_t sock = obj::FindByPath("Engine.SkeletalMeshSocket", "Class")) {
    ue::reflection::FindProp(sock, "BoneName", r.sock_bone);
    ue::reflection::FindProp(sock, "RelativeLocation", r.sock_loc);
    ue::reflection::FindProp(sock, "RelativeRotation", r.sock_rot);
  }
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
                          ue::reflection::FindProp(actor_cls, "Acceleration", r.accel);
  r.set_collision = call::Describe("Engine.Actor.SetCollisionType");
  r.set_trace = call::Describe("Engine.PrimitiveComponent.SetTraceBlocking");
  r.primitive = obj::FindByPath("Engine.PrimitiveComponent", "Class");
  r.no_collision = NoCollisionType();
  if (actor_cls) ue::reflection::FindProp(actor_cls, "AllComponents", r.components);
  if (!pawn_props) LOG_WARN("Puppet: Pawn.Mesh/Controller or Actor.Physics not found");
  if (const uintptr_t xpawn = obj::FindByPath("XCore.XPawn", "Class")) {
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
  r.ok = props && pawn_props && r.spawn && r.set_mesh && r.set_loc && r.set_rot && r.get_local &&
         r.get_floating && r.get_world && r.get_floating_rot;
  if (!actor_cls || !BoolProp(actor_cls, "bDeleteMe", r.delete_me, r.delete_mask)) {
    r.delete_mask = 0;
    LOG_WARN("Puppet: Actor.bDeleteMe not found; relying on GObjects index + name alone");
  }
  if (!r.ok) SetLast("cannot resolve SkeletalMeshActorSpawnable / its functions (see log)");
  // From here on the game thread checks and drives the puppet once per frame.
  if (r.ok) gt::SetFrameCallback(&Frame);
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
  Prop target, blocks;
  uint32_t a{}, b{};
  if (!gt::IsGameThread() || !obj::IsValid(cls) ||
      !BoolProp(cls, "bProjTarget", target, a) || !BoolProp(cls, "bBlocksBullets", blocks, b) ||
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

void Expire(const Puppet& p) {
  for (const ActorRef* part : {&p.head, &p.body}) {
    // Actor.Destroy is a numbered native (not callable): a tiny LifeSpan makes the engine
    // destroy the actor itself on its next tick.
    if (Same(*part) &&
        !core::SafeWrite(part->ptr + static_cast<uintptr_t>(r.lifespan.offset), 0.001f))
      LOG_ERROR("Puppet: LifeSpan write failed");
  }
}

// Game thread: what the overlay shows.
void Publish() {
  const bool alive = current.serial != 0;
  const std::string name = alive ? obj::FullName(current.body.ptr) : std::string();
  std::lock_guard lock(g_mu);
  g_status.alive = alive;
  g_status.net = alive && current.net;
  g_status.actor = name;
}

// Game thread: forget the puppet (after expiring it, or when the engine destroyed it).
void Drop(const std::string& why) {
  current = {};
  ++g_walk_gen;
  g_track.Clear();
  Publish();
  SetLast(why);
}

bool Place(uintptr_t actor, Vec loc, Rot rot) {
  call::Params l(*r.set_loc), q(*r.set_rot);
  return l.SetAt(0, loc) && q.SetAt(0, rot) && call::Invoke(actor, l) && call::Invoke(actor, q);
}

constexpr double kUnitsToRad = 2.0 * 3.14159265358979323846 / 65536.0;

// Rotation matrices the way UE3 builds them: row i is where local axis i points.
struct M3 { double m[3][3]; };
M3 FromRot(Rot rot) {  // FRotationMatrix
  const double p = rot.pitch * kUnitsToRad, y = rot.yaw * kUnitsToRad, o = rot.roll * kUnitsToRad;
  const double sp = std::sin(p), cp = std::cos(p), sy = std::sin(y), cy = std::cos(y),
               sr = std::sin(o), cr = std::cos(o);
  return {{{cp * cy, cp * sy, sp},
           {sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp},
           {-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp}}};
}
M3 FromQuat(const float q[4]) {  // FQuatRotationTranslationMatrix; q = X, Y, Z, W
  const double x2 = q[0] + q[0], y2 = q[1] + q[1], z2 = q[2] + q[2];
  const double xx = q[0] * x2, xy = q[0] * y2, xz = q[0] * z2, yy = q[1] * y2, yz = q[1] * z2,
               zz = q[2] * z2, wx = q[3] * x2, wy = q[3] * y2, wz = q[3] * z2;
  return {{{1 - (yy + zz), xy + wz, xz - wy},
           {xy - wz, 1 - (xx + zz), yz + wx},
           {xz + wy, yz - wx, 1 - (xx + yy)}}};
}
M3 Mul(const M3& a, const M3& b) {
  M3 c{};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j)
      for (int k = 0; k < 3; ++k) c.m[i][j] += a.m[i][k] * b.m[k][j];
  return c;
}
Rot ToRot(const M3& a) {  // FMatrix::Rotator
  const double yaw = std::atan2(a.m[0][1], a.m[0][0]);
  const double pitch = std::atan2(a.m[0][2], std::hypot(a.m[0][0], a.m[0][1]));
  const double sy[3] = {-std::sin(yaw), std::cos(yaw), 0};  // the Y axis of (pitch, yaw, 0)
  const double roll = std::atan2(a.m[2][0] * sy[0] + a.m[2][1] * sy[1],
                                 a.m[1][0] * sy[0] + a.m[1][1] * sy[1]);
  auto units = [](double rad) { return static_cast<int32_t>(std::lround(rad / kUnitsToRad)) & 0xFFFF; };
  return {units(pitch), units(yaw), units(roll)};
}
Vec Turn(Vec v, int32_t yaw) {  // rotate about the up axis
  const double a = (yaw & 0xFFFF) * kUnitsToRad, s = std::sin(a), c = std::cos(a);
  return {static_cast<float>(v.x * c - v.y * s), static_cast<float>(v.x * s + v.y * c), v.z};
}

// Measures where the body mesh's head socket is, in the body's own frame. The game attaches
// its head meshes to that socket; a head mesh actor of ours has no such link (Actor.SetBase is
// a numbered native), so Move() puts the head there itself. All through script functions and
// reflected fields. False while the skeleton has no usable pose yet.
bool FitHead(Puppet& p) {
  if (!r.get_socket || !r.bone_loc || !r.bone_quat || r.head_socket < 0 || r.sock_bone.offset < 0 ||
      r.sock_loc.offset < 0 || r.sock_rot.offset < 0 || r.get_socket->native_index != 0 ||
      r.bone_loc->native_index != 0 || r.bone_quat->native_index != 0)
    return false;
  const uintptr_t body = p.body.ptr;
  const uintptr_t comp = ue::RPtr(body + static_cast<uintptr_t>(r.comp.offset));
  if (!obj::IsValid(comp) || obj::OuterOf(comp) != body) return false;
  const int32_t socket_name[2] = {r.head_socket, 0};
  uintptr_t socket = 0;
  call::Params gs(*r.get_socket);
  if (!gs.SetAt(0, socket_name) || !call::Invoke(comp, gs) || !gs.Get("ReturnValue", socket) ||
      !obj::IsValid(socket))
    return false;
  int32_t bone[2] = {};
  Vec rel_loc{};
  Rot rel_rot{};
  if (!core::SafeRead(socket + static_cast<uintptr_t>(r.sock_bone.offset), bone) ||
      !core::SafeRead(socket + static_cast<uintptr_t>(r.sock_loc.offset), rel_loc) ||
      !core::SafeRead(socket + static_cast<uintptr_t>(r.sock_rot.offset), rel_rot))
    return false;
  Vec bone_at{};
  float quat[4] = {};
  call::Params bl(*r.bone_loc), bq(*r.bone_quat);  // Space 0 (the default) = world
  if (!bl.SetAt(0, bone) || !call::Invoke(comp, bl) || !bl.Get("ReturnValue", bone_at) ||
      !bq.SetAt(0, bone) || !call::Invoke(comp, bq) || !bq.Get("ReturnValue", quat))
    return false;
  const double norm = quat[0] * quat[0] + quat[1] * quat[1] + quat[2] * quat[2] + quat[3] * quat[3];
  const Vec at = GetVia<Vec>(r.get_floating, body);
  const Rot facing = GetVia<Rot>(r.get_floating_rot, body);
  const float up = bone_at.z - at.z;
  if (!(norm > 0.98 && norm < 1.02) || !(up > 60 && up < 400)) return false;  // no pose yet
  const M3 bone_m = FromQuat(quat);
  // Socket = its relative transform, then the bone's.
  const Vec world{
      static_cast<float>(bone_at.x + rel_loc.x * bone_m.m[0][0] + rel_loc.y * bone_m.m[1][0] + rel_loc.z * bone_m.m[2][0]),
      static_cast<float>(bone_at.y + rel_loc.x * bone_m.m[0][1] + rel_loc.y * bone_m.m[1][1] + rel_loc.z * bone_m.m[2][1]),
      static_cast<float>(bone_at.z + rel_loc.x * bone_m.m[0][2] + rel_loc.y * bone_m.m[1][2] + rel_loc.z * bone_m.m[2][2])};
  Rot rot = ToRot(Mul(FromRot(rel_rot), bone_m));
  p.fit.offset = Turn({world.x - at.x, world.y - at.y, world.z - at.z}, -facing.yaw);
  rot.yaw = (rot.yaw - facing.yaw) & 0xFFFF;
  p.fit.rot = rot;
  p.fit.ready = true;
  LOG_INFO("Puppet: head socket %s is %.1f units up (offset %.1f %.1f %.1f, rotation %d %d %d)",
           kHeadSocket, up, p.fit.offset.x, p.fit.offset.y, p.fit.offset.z, rot.pitch, rot.yaw, rot.roll);
  return true;
}

// Moves the whole puppet: `feet` is the body's origin, `yaw` where it faces.
bool Move(const Puppet& p, Vec feet, int32_t yaw) {
  if (!Alive(p) || !Place(p.body.ptr, feet, {0, yaw & 0xFFFF, 0})) return false;
  if (!p.head.ptr) return true;
  if (!p.fit.ready) return Place(p.head.ptr, feet, {0, yaw & 0xFFFF, 0});
  const Vec off = Turn(p.fit.offset, yaw);
  return Place(p.head.ptr, {feet.x + off.x, feet.y + off.y, feet.z + off.z},
               {p.fit.rot.pitch, (p.fit.rot.yaw + yaw) & 0xFFFF, p.fit.rot.roll});
}

bool SpawnPart(uintptr_t pc, uintptr_t mesh, Vec at, Rot face, ActorRef& part) {
  if (!obj::IsValid(mesh) || obj::NameOf(obj::ClassOf(mesh)) != "SkeletalMesh" ||
      !obj::IsValid(r.cls)) return false;
  call::Params p(*r.spawn);
  uintptr_t actor{};
  if (!p.Set("SpawnClass", r.cls) || !p.Set("SpawnLocation", at) ||
      !p.Set("SpawnRotation", face) || !p.Set("bNoCollisionFail", 1u) ||
      !p.Set("FloatingSectionIndex", 0) || !call::Invoke(pc, p) ||
      !p.Get("ReturnValue", actor)) return false;
  part = Capture(actor);
  if (!part.ptr) return false;
  const auto comp = ue::RPtr(actor + static_cast<uintptr_t>(r.comp.offset));
  call::Params m(*r.set_mesh);
  return obj::IsValid(comp) && obj::OuterOf(comp) == actor &&
         m.Set("NewMesh", mesh) && call::Invoke(comp, m) &&
         DisableCollision(actor) && IgnoreProjectiles(actor, r.cls);
}

// A controllerless XHuman has no initialized Kynapse bot, and any shot fired near one
// dereferences that missing bot (PLAN.md open question 7). So the puppet is two plain mesh
// actors (body + head), which are in no pawn list. `centre` is where a pawn's location would
// be (the middle of its collision cylinder); the meshes go one half-height lower.
void PostSpawn(const PlayerSnapshot& s, const SpawnSpec& spec, bool net_owned, Vec centre,
               int32_t yaw) {
  const auto body = obj::FindByPath(spec.body_mesh.c_str(), "SkeletalMesh");
  const auto head = spec.head_mesh.empty() ? 0 : obj::FindByPath(spec.head_mesh.c_str(), "SkeletalMesh");
  if (!body || (!head && !spec.head_mesh.empty())) return SetLast("mesh not loaded in this map");
  const Rot face{0, yaw & 0xFFFF, 0};
  const auto pc = s.pc, pawn = s.pawn;
  gt::Post([=]() mutable {
    core::crash::last = "puppet.spawn";
    if (current.serial) {
      if (!net_owned) SetLast("already spawned: Remove first");
      return;
    }
    if (net_owned && !g_follow) return;
    if (!obj::IsValid(pc) || !obj::IsValid(pawn) || r.pawn_cyl.offset < 0 ||
        r.cyl_height.offset < 0) return SetLast("spawn skipped: player gone");
    Puppet next;
    const auto cyl = ue::RPtr(pawn + static_cast<uintptr_t>(r.pawn_cyl.offset));
    if (!obj::IsValid(cyl) ||
        !core::SafeRead(cyl + static_cast<uintptr_t>(r.cyl_height.offset), next.height) ||
        !(next.height > 0 && next.height < 500)) return SetLast("missing player height");
    centre.z -= next.height;
    if (!SpawnPart(pc, body, centre, face, next.body) ||
        (head && !SpawnPart(pc, head, centre, face, next.head))) {
      Expire(next);
      return SetLast("mesh spawn or collision setup failed");
    }
    // A head mesh on its own would stay at the body's origin, on the floor (seen 2026-12-11).
    if (next.head.ptr && FitHead(next)) Move(next, centre, face.yaw);
    next.serial = ++g_serial;
    next.net = net_owned;
    current = next;
    ++g_walk_gen;
    g_track.Clear();
    Publish();
    char buf[256];
    std::snprintf(buf, sizeof(buf), "spawned %s #%u: %s (GObjects %d)%s",
                  net_owned ? "the other player's puppet" : "test puppet", next.serial,
                  obj::NameOf(next.body.ptr).c_str(), next.body.index,
                  next.head.ptr ? " + head" : "");
    SetLast(buf);
  });
}

void DoSpawn(const PlayerSnapshot& s, const SpawnSpec& spec) {
  if (!s.has_pawn || s.map != kHubMap || s.floating_section != 0)
    return SetLast("load the CitC hub (section 0) first");
  // 200 units in front of the player, facing them.
  const double yaw = (s.rotation[1] & 0xFFFF) * (2.0 * 3.14159265358979 / 65536.0);
  const Vec at{s.location[0] + static_cast<float>(200.0 * std::cos(yaw)),
               s.location[1] + static_cast<float>(200.0 * std::sin(yaw)), s.location[2]};
  PostSpawn(s, spec, false, at, s.rotation[1] ^ 32768);
}

void DoNudge(const PlayerSnapshot& s) {
  gt::Post([pawn = s.pawn] {
    core::crash::last = "puppet.nudge";
    if (!Alive(current) || current.net) return SetLast("no test puppet");
    const auto loc_off = static_cast<uintptr_t>(r.loc.offset);
    if (obj::IsValid(pawn)) LOG_INFO("Puppet: %s", Spaces("player", pawn, loc_off).c_str());
    const auto body = current.body.ptr;
    Vec at = GetVia<Vec>(r.get_floating, body);
    Rot rot = GetVia<Rot>(r.get_floating_rot, body);
    at.x += 100;
    rot.yaw = ((rot.yaw & 65535) + 16384) & 65535;
    if (!Move(current, at, rot.yaw)) return SetLast("nudge failed");
    SetLast(Spaces("puppet after nudge", body, loc_off));
  });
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

struct Walk {
  uint32_t serial, gen;  // the puppet and the walk request this chain belongs to
  Vec start, dir;
  int yaw;
  ULONGLONG start_ms;
  int frames;
};

// One step per frame; re-posts itself until the time is up. A newer walk request, a remove
// or a respawn changes g_walk_gen / the serial, and this chain then ends without touching
// anything: only one walk ever moves the puppet.
void WalkStep(Walk w) {
  if (w.gen != g_walk_gen || w.serial != current.serial || !Alive(current)) return;
  const auto elapsed = GetTickCount64() - w.start_ms;
  const float distance = (elapsed >= 4000 ? 0 : elapsed < 2000 ? elapsed : 4000 - elapsed) * 0.15f;
  const Vec at{w.start.x + w.dir.x * distance, w.start.y + w.dir.y * distance, w.start.z};
  if (!Move(current, at, w.yaw ^ (elapsed >= 2000 ? 32768 : 0)))
    return SetLast("walk failed");
  ++w.frames;
  if (elapsed >= 4000) {
    char buf[96];
    std::snprintf(buf, sizeof(buf), "walk #%u ended after %d frames", w.gen, w.frames);
    return SetLast(buf);
  }
  gt::Post([w] { WalkStep(w); });
}

void DoWalkTest(const PlayerSnapshot& s) {
  if (!s.has_pawn) return SetLast("no pawn");
  // 500 units ahead of the view, then right for 2 s and back for 2 s, facing where it goes.
  const double yaw = (s.rotation[1] & 65535) * (2.0 * 3.14159265358979 / 65536.0);
  const Vec fwd{static_cast<float>(std::cos(yaw)), static_cast<float>(std::sin(yaw)), 0};
  Vec start{s.location[0] + fwd.x * 500, s.location[1] + fwd.y * 500, s.location[2]};
  const int right = ((s.rotation[1] & 65535) + 16384) & 65535;
  gt::Post([=]() mutable {
    core::crash::last = "puppet.walk";
    if (!Alive(current) || current.net) return SetLast("no test puppet");
    start.z -= current.height;
    const uint32_t gen = ++g_walk_gen;  // cancels a walk that is still running
    char buf[64];
    std::snprintf(buf, sizeof(buf), "walk #%u running", gen);
    SetLast(buf);
    WalkStep({current.serial, gen, start, {-fwd.y, fwd.x, 0}, right, GetTickCount64(), 0});
  });
}

void DoRemove() {
  gt::Post([] {
    core::crash::last = "puppet.remove";
    if (!current.serial) return SetLast("nothing spawned");
    Expire(current);
    Drop("removed puppet");
  });
}

// Game thread, every frame while a net puppet exists: place it where the other player was
// Interp::kDelayMs ago, between the two states around that moment.
void DriveFromNet() {
  const net::Status st = net::GetStatus();
  const uint32_t now = net::NowMs();
  const auto& rs = st.remote;
  const bool show = g_follow && g_local_hub && st.phase == net::Phase::Connected &&
                    st.has_remote && rs.has_pawn && rs.map == kHubMap && rs.section == 0 &&
                    now - st.remote_recv_ms < kStaleMs;
  if (!show) {
    core::crash::last = "puppet.net_remove";
    Expire(current);
    return Drop("other player's puppet removed (they or you left the hub, or the link dropped)");
  }
  if (st.remote_recv_ms != g_track_recv) {
    g_track_recv = st.remote_recv_ms;
    g_track.Push(rs.time_ms, st.remote_recv_ms, Pose{{rs.loc[0], rs.loc[1], rs.loc[2]}, rs.rot[1] & 0xFFFF});
  }
  Pose p;
  if (!g_track.Sample(now, p)) return;
  core::crash::last = "puppet.net_move";
  if (!Move(current, {p.loc[0], p.loc[1], p.loc[2] - current.height}, p.yaw)) {
    Expire(current);
    Drop("other player's puppet: move failed, removed");
  }
}

// Game thread, once per frame (gt::SetFrameCallback), not during loading screens.
void Frame() {
  if (!current.serial) return;
  if (!Alive(current)) {
    Expire(current);  // whichever part is left
    return Drop("actor gone (map change or destroyed)");
  }
  // The skeleton may need a frame before its bones have a pose: retry the head for a while.
  if (current.head.ptr && !current.fit.ready && current.fit.tries < 120) {
    core::crash::last = "puppet.fit_head";
    if (FitHead(current)) {
      const Vec at = GetVia<Vec>(r.get_floating, current.body.ptr);
      Move(current, at, GetVia<Rot>(r.get_floating_rot, current.body.ptr).yaw);
    } else if (++current.fit.tries == 120) {
      LOG_WARN("Puppet: no head socket pose on the body mesh; removing the head");
      Puppet head_only;
      head_only.head = current.head;
      Expire(head_only);
      current.head = {};
    }
  }
  if (current.net) DriveFromNet();
}

// Sampler thread: spawn the other player's puppet when both players stand in the hub.
void MaybeSpawnNetPuppet(const PlayerSnapshot& s) {
  static ULONGLONG next_try = 0;
  const ULONGLONG now = GetTickCount64();
  if (!g_follow || !g_local_hub || now < next_try || GetStatus().alive) return;
  const net::Status st = net::GetStatus();
  const auto& rs = st.remote;
  if (st.phase != net::Phase::Connected || !st.has_remote || !rs.has_pawn || rs.map != kHubMap ||
      rs.section != 0 || net::NowMs() - st.remote_recv_ms >= kStaleMs)
    return;
  next_try = now + 1000;
  if (!Resolve()) {
    next_try = now + 5000;  // Resolve scans every object: don't retry at 20 Hz
    return;
  }
  PostSpawn(s, SpawnSpec{}, true, Vec{rs.loc[0], rs.loc[1], rs.loc[2]}, rs.rot[1]);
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
void RequestWalkTest() {
  std::lock_guard lock(g_mu);
  g_req = Req::Walk;
}
void RequestProbeMe() {
  std::lock_guard lock(g_mu);
  g_req = Req::ProbeMe;
}
void RequestRemove() {
  std::lock_guard lock(g_mu);
  g_req = Req::Remove;
}

bool FollowNet() { return g_follow; }
void SetFollowNet(bool on) { g_follow = on; }

void Tick(const PlayerSnapshot& s) {
  static bool loaded = false;
  if (!loaded) {
    loaded = true;
    g_follow = GetPrivateProfileIntW(L"Puppet", L"ShowOtherPlayer", 1,
                                     (core::paths::SelfDir() + L"\\InfiniteTogether.ini").c_str()) != 0;
  }
  g_local_hub = s.has_pawn && s.map == kHubMap && s.floating_section == 0;
  Req req;
  SpawnSpec spec;
  {
    std::lock_guard lock(g_mu);
    req = g_req;
    spec = g_req_spec;
    g_req = Req::None;
  }
  if (req != Req::None && Resolve()) {
    switch (req) {
      case Req::Spawn: DoSpawn(s, spec); break;
      case Req::Nudge: DoNudge(s); break;
      case Req::Remove: DoRemove(); break;
      case Req::Walk: DoWalkTest(s); break;
      case Req::ProbeMe:
        g_probe_me_until = GetTickCount64() + 4100;
        g_probe_me_next = 0;
        SetLast("probing your pawn for 4 s: walk now");
        break;
      default: break;
    }
  }
  // Sampler thread: guarded reads only.
  const ULONGLONG now = GetTickCount64();
  if (now < g_probe_me_until && now >= g_probe_me_next && s.has_pawn && obj::IsValid(s.pawn)) {
    g_probe_me_next = now + 1000;
    LOG_INFO("Puppet: probe of your pawn: %s", AnimProbe(s.pawn).c_str());
  }
  MaybeSpawnNetPuppet(s);
}

Status GetStatus() {
  std::lock_guard lock(g_mu);
  return g_status;
}

}  // namespace it::game::puppet
