#include "core/crash.h"
#include "game/puppet.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>

#include "core/log.h"
#include "core/paths.h"
#include "core/safe_read.h"
#include "game/call.h"
#include "game/gait.h"
#include "game/game_thread.h"
#include "game/interp.h"
#include "game/sections.h"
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

enum class Req { None, Spawn, Nudge, Remove, Walk };

std::mutex g_mu;  // guards the fields below
Req g_req = Req::None;
SpawnSpec g_req_spec;
Status g_status;

// The overlay's test puppet is only spawned here (the body's meshes are part of the hub).
constexpr const char* kHubMap = "DLCA_Master_P";
constexpr uint32_t kStaleMs = 3000;  // no state from the other player for this long: hide
// The hub and the arenas are parts of one map, tens of thousands of units apart. A player in
// another part is not shown: there is nothing around the puppet there on this PC.
constexpr float kMaxShowDist = 30000.f, kShowAgainDist = 28000.f;
constexpr ULONGLONG kParkEveryMs = 1000;  // a hidden puppet is kept at our own player
// The socket on a body mesh that the game's own head attachments use
// (XActorAttachment.BoneOrSocketName of DLCA_Arc_XActorAttachments.DLCA_MaleHead_Toasty).
constexpr const char* kHeadSocket = "HeadRIGsocket";

// Walking legs without a pawn (PLAN.md Phase 4 step 3, "Animation"): the body is spawned from
// the game's own animated crowd-figure archetype, an XReactiveSkeletalMeshActor whose mesh
// component runs the UE3 anim tree GenMale_AnimTrees.Idle_Base_AT. That tree's full-body node
// "Idle" is an AnimNodeMorphemeSequence, which plays any Morpheme clip found in the
// component's AnimSets. The archetype's AnimSets has empty slots (designers fill one per
// placed actor); we put the male locomotion set into one, on our own instance only.
constexpr const char* kAnimTemplate = "Arc_ActorBase.XIdleActor";
constexpr const char* kLocoSet = "GenMale_Unarmed_Animations.GenMale_UA_Locomotion_AnimSet";
constexpr const char* kAnimNode = "Idle";
enum Gait { kIdle, kWalk, kRun, kSprint, kGaits };
constexpr const char* kClips[kGaits] = {"IdleBase_untitled", "WalkFwd_untitled", "RunFwd_untitled",
                                        "SprintFwd_untitled"};
constexpr const char* kGaitNames[kGaits] = {"idle", "walk", "run", "sprint"};
// Ground speed (units/s) at which each moving clip's feet don't slide, at play rate 1.
// Measured 2026-12-11 with the foot probe (planted foot in component space, CL 29795):
// WalkFwd ~185, RunFwd ~420, SprintFwd ~580.
std::atomic<float> g_clip_speed[kGaits] = {0.f, 185.f, 420.f, 580.f};
std::atomic<float> g_walk_test_speed{150.f};
// Tuning aid (overlay checkbox): measures each clip's real ground speed from the planted foot.
std::atomic<bool> g_foot_probe{false};
constexpr const char* kFeet[2] = {"GenericHumanLFoot", "GenericHumanRFoot"};

std::atomic<bool> g_follow{true};      // show the other player as a puppet (overlay checkbox)
// Our own player, for the game thread (written by the sampler under g_mu).
struct Local {
  bool has_pawn = false;
  float loc[3] = {};
  int32_t yaw = 0;
  int section = -1;
};
Local g_local;
std::string g_local_map;

// One actor of ours. A pointer alone is not an identity: the engine reuses the address of a
// destroyed actor, also for a new actor of the same class (PLAN.md open question 8). The
// GObjects index and the FName (name + instance number) are compared on every use as well.
struct ActorRef {
  uintptr_t ptr{};
  uintptr_t cls{};
  int32_t index{-1};
  int32_t name{}, number{};
};

// Only accessed on the game thread. Both meshes have their origin at the feet.
struct Vec { float x, y, z; };
struct Rot { int32_t pitch, yaw, roll; };

// Where the head goes: the body mesh's head socket. Its bone and relative transform are read
// once; the bone's animated pose is read again on every move. `offset`/`rot` (the socket in
// the body's own frame, as if the body had yaw 0) are the fallback if that read fails.
struct HeadFit {
  bool ready{};
  int tries{};
  int32_t bone[2]{};  // FName of the socket's bone
  Vec rel_loc{};
  Rot rel_rot{};
  Vec offset{};  // from the body's origin (its feet)
  Rot rot{};
};

// The body's animation (game thread). `node` is the anim tree's AnimNodeSequence "Idle".
struct Anim {
  uintptr_t comp{}, node{};
  int gait{-1};
  float rate{};
  float vel[2]{};      // smoothed ground velocity, units/s
  Vec prev{};          // where the body was at the previous frame
  uint32_t prev_ms{};  // 0 = no previous frame yet
  // Foot probe: last frame's foot positions, and per-gait sums of the clip speed estimate.
  Vec foot[2]{};
  int planted{-1};
  double est_sum[4]{};
  int est_n[4]{};
  float pelvis_min[2]{}, pelvis_max[2]{};
  uint32_t est_log_ms{};
};

struct Puppet {
  ActorRef body, head;
  HeadFit fit;
  Anim anim;
  Vec feet{};
  int section{};      // the floating section `feet` is in
  int32_t yaw{};
  float height{};
  uint32_t serial{};  // unique per spawn; 0 = none
  bool net{};         // follows the other player (else: the overlay's test puppet)
  bool hidden{};      // Actor.SetHidden(true): kept, not shown (see DriveFromNet)
  ULONGLONG parked_at{};
};
Puppet current;
uint32_t g_serial = 0;    // game thread
uint32_t g_walk_gen = 0;  // game thread: only the newest walk test may move the puppet
Interp g_track;           // game thread
uint32_t g_track_recv = 0;

void SetLast(const std::string& s) {
  {
    std::lock_guard lock(g_mu);
    if (g_status.last == s) return;  // a retry with the same outcome: said once
    g_status.last = s;
  }
  LOG_INFO("Puppet: %s", s.c_str());
}

// Resolved once on the sampler thread (FindByPath scans every object).
struct Resolved {
  bool ok = false;
  uintptr_t cls = 0;  // Engine.SkeletalMeshActorSpawnable
  const call::Function* spawn = nullptr;
  const call::Function* set_mesh = nullptr;
  // Animated body (optional: without these the body is an inert SkeletalMeshActorSpawnable).
  uintptr_t anim_cls = 0;     // XCore.XReactiveSkeletalMeshActor
  Prop anim_comp;             // XReactiveSkeletalMeshActor.SkeletalMeshComponent
  Prop anim_sets;             // SkeletalMeshComponent.AnimSets
  uintptr_t seq_node_cls = 0; // Engine.AnimNodeSequence
  Prop node_rate, node_time, node_seq;  // AnimNodeSequence.Rate / CurrentTime / AnimSeq
  Prop seq_len;               // AnimSequence.SequenceLength
  const call::Function* find_node = nullptr;  // SkeletalMeshComponent.FindAnimNode
  const call::Function* set_anim = nullptr;   // AnimNodeSequence.SetAnim
  const call::Function* play_anim = nullptr;  // AnimNodeSequence.PlayAnim
  const call::Function* root_axis = nullptr;  // AnimNodeSequence.SetRootBoneAxisOption
  uint8_t rba_default = 0, rba_discard = 0;   // ERootBoneAxis values (RBA_Discard: 0 = unknown)
  bool anim_ok = false;
  // The head: where the body mesh's head socket is (see FitHead).
  const call::Function* get_socket = nullptr;  // SkeletalMeshComponent.GetSocketByName
  const call::Function* bone_loc = nullptr;    // SkeletalMeshComponent.GetBoneLocation
  const call::Function* bone_quat = nullptr;   // SkeletalMeshComponent.GetBoneQuaternion
  const call::Function* bone_name = nullptr;   // SkeletalMeshComponent.GetBoneName (foot probe)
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
  const call::Function* set_hidden = nullptr;  // Actor.SetHidden (optional: without it the puppet
                                               // is removed instead of hidden)
  const call::Function* set_trace = nullptr;
  uintptr_t primitive = 0;
  Prop components;
  uint8_t no_collision = 0;
  Prop pawn_cyl, cyl_height;  // Pawn.CylinderComponent, CylinderComponent.CollisionHeight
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

ActorRef Capture(uintptr_t actor, uintptr_t cls) {
  ActorRef a;
  const auto& l = ue::L();
  if (!cls || !obj::IsValid(actor) || obj::ClassOf(actor) != cls ||
      !core::SafeRead(actor + static_cast<uintptr_t>(l.obj_index), a.index) ||
      !core::SafeRead(actor + static_cast<uintptr_t>(l.obj_name), a.name) ||
      !core::SafeRead(actor + static_cast<uintptr_t>(l.obj_name) + 4, a.number))
    return {};
  a.ptr = actor;
  a.cls = cls;
  return a;
}

// Still the actor we spawned: the live GObjects entry at the same index, with the same name
// and class, and not destroyed (a destroyed actor stays in GObjects until garbage collection).
bool Same(const ActorRef& a) {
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

bool Alive(const Puppet& p) { return Same(p.body) && (!p.head.ptr || Same(p.head)); }

void Frame();

// The value of `name` in a UEnum (UEnum.Names is the TArray<FName> after UField,
// docs/offsets.md). -1 if not found.
int EnumValue(const char* path, const char* name) {
  const auto type = obj::FindByPath(path, "Enum");
  ue::TArrayRaw names{};
  if (!obj::IsValid(type) || !core::SafeRead(type + 0x2C, names) || !names.data ||
      names.num < 2 || names.num > 255 || names.max < names.num) return -1;
  for (uint32_t i = 0; i < names.num; ++i) {
    if (ue::names::Get(ue::RI32(names.data + i * 8)) == name) return static_cast<int>(i);
  }
  return -1;
}

uint8_t NoCollisionType() {
  const int v = EnumValue("Engine.Actor.ECollisionType", "COLLIDE_NoCollision");
  return v > 0 ? static_cast<uint8_t>(v) : 0;
}

// FName indices of the clips and of the anim node (sampler thread; IndexOf scans every name,
// and the clip names only exist once their package is loaded).
int32_t g_clip_name[kGaits] = {-1, -1, -1, -1};
int32_t g_node_name = -1;
int32_t g_foot_name[2] = {-1, -1};
int32_t g_pelvis_name = -1;
bool ResolveAnimNames() {
  for (int i = 0; i < 2; ++i)
    if (g_foot_name[i] < 0) g_foot_name[i] = ue::names::IndexOf(kFeet[i]);
  if (g_pelvis_name < 0) g_pelvis_name = ue::names::IndexOf("GenericHumanPelvis");
  bool ok = true;
  for (int i = 0; i < kGaits; ++i) {
    if (g_clip_name[i] < 0) g_clip_name[i] = ue::names::IndexOf(kClips[i]);
    ok = ok && g_clip_name[i] >= 0;
  }
  if (g_node_name < 0) g_node_name = ue::names::IndexOf(kAnimNode);
  return ok && g_node_name >= 0;
}

void ResolveAnim() {
  r.anim_cls = obj::FindByPath("XCore.XReactiveSkeletalMeshActor", "Class");
  const uintptr_t comp_cls = obj::FindByPath("Engine.SkeletalMeshComponent", "Class");
  r.seq_node_cls = obj::FindByPath("Engine.AnimNodeSequence", "Class");
  const uintptr_t seq_cls = obj::FindByPath("Engine.AnimSequence", "Class");
  r.find_node = call::Describe("Engine.SkeletalMeshComponent.FindAnimNode");
  r.set_anim = call::Describe("Engine.AnimNodeSequence.SetAnim");
  r.play_anim = call::Describe("Engine.AnimNodeSequence.PlayAnim");
  r.root_axis = call::Describe("Engine.AnimNodeSequence.SetRootBoneAxisOption");
  const int def = EnumValue("Engine.AnimNodeSequence.ERootBoneAxis", "RBA_Default");
  const int discard = EnumValue("Engine.AnimNodeSequence.ERootBoneAxis", "RBA_Discard");
  r.rba_default = def >= 0 ? static_cast<uint8_t>(def) : 0;
  r.rba_discard = discard > 0 ? static_cast<uint8_t>(discard) : 0;
  auto callable = [](const call::Function* f) { return f && f->native_index == 0; };
  r.anim_ok = r.anim_cls && comp_cls && r.seq_node_cls && seq_cls &&
              ue::reflection::FindProp(r.anim_cls, "SkeletalMeshComponent", r.anim_comp) &&
              ue::reflection::FindProp(comp_cls, "AnimSets", r.anim_sets) &&
              r.anim_sets.type == "ArrayProperty" &&
              ue::reflection::FindProp(r.seq_node_cls, "Rate", r.node_rate) &&
              ue::reflection::FindProp(r.seq_node_cls, "CurrentTime", r.node_time) &&
              ue::reflection::FindProp(r.seq_node_cls, "AnimSeq", r.node_seq) &&
              ue::reflection::FindProp(seq_cls, "SequenceLength", r.seq_len) &&
              callable(r.find_node) && callable(r.set_anim) && callable(r.play_anim);
  if (!r.anim_ok) LOG_WARN("Puppet: animation classes/functions not found; the body will not animate");
}

bool Resolve() {
  if (r.ok) return true;
  r.cls = obj::FindByPath("Engine.SkeletalMeshActorSpawnable", "Class");
  r.spawn = call::Describe("Engine.Actor.Spawn");
  r.set_mesh = call::Describe("Engine.SkeletalMeshComponent.SetSkeletalMesh");
  r.get_socket = call::Describe("Engine.SkeletalMeshComponent.GetSocketByName");
  r.bone_loc = call::Describe("Engine.SkeletalMeshComponent.GetBoneLocation");
  r.bone_quat = call::Describe("Engine.SkeletalMeshComponent.GetBoneQuaternion");
  r.bone_name = call::Describe("Engine.SkeletalMeshComponent.GetBoneName");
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
  r.set_collision = call::Describe("Engine.Actor.SetCollisionType");
  r.set_hidden = call::Describe("Engine.Actor.SetHidden");
  if (!r.set_hidden || r.set_hidden->native_index != 0 || r.set_hidden->params.empty())
    LOG_WARN("Puppet: Actor.SetHidden not callable; the other player is only shown where the body's "
             "meshes are loaded (the hub)");
  r.set_trace = call::Describe("Engine.PrimitiveComponent.SetTraceBlocking");
  r.primitive = obj::FindByPath("Engine.PrimitiveComponent", "Class");
  r.no_collision = NoCollisionType();
  if (actor_cls) ue::reflection::FindProp(actor_cls, "AllComponents", r.components);
  ResolveAnim();
  r.ok = props && actor_cls && r.spawn && r.set_mesh && r.set_loc && r.set_rot && r.get_local &&
         r.get_floating && r.get_world && r.get_floating_rot;
  if (!actor_cls || !BoolProp(actor_cls, "bDeleteMe", r.delete_me, r.delete_mask)) {
    r.delete_mask = 0;
    LOG_WARN("Puppet: Actor.bDeleteMe not found; relying on GObjects index + name alone");
  }
  if (!r.ok) SetLast("cannot resolve SkeletalMeshActorSpawnable / its functions (see log)");
  // From here on the game thread checks and drives the puppet once per frame.
  if (r.ok) gt::AddFrameCallback(&Frame);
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
  g_status.hidden = alive && current.hidden;
  g_status.actor = name;
  g_status.anim.clear();
  if (alive && current.anim.node && current.anim.gait >= 0) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%s x%.2f at %.0f u/s", kGaitNames[current.anim.gait],
                  current.anim.rate, std::hypot(current.anim.vel[0], current.anim.vel[1]));
    g_status.anim = buf;
  }
}

// Game thread: forget the puppet (after expiring it, or when the engine destroyed it).
void Drop(const std::string& why) {
  current = {};
  ++g_walk_gen;
  g_track.Clear();
  Publish();
  SetLast(why);
}

// `loc` is in floating section `section` (0 = the level itself: plain world coordinates). The
// rotation goes in as before (section 0).
bool Place(uintptr_t actor, Vec loc, Rot rot, int section = 0) {
  call::Params l(*r.set_loc), q(*r.set_rot);
  struct Floating {  // Engine.XFloatingMath.XFloatingPosition
    float x, y, z;
    int32_t section;
  } fp{loc.x, loc.y, loc.z, section};
  // A 12-byte parameter (not seen) can only mean the level itself.
  if (!l.SetAt(0, fp) && (section != 0 || !l.SetAt(0, loc))) return false;
  return q.SetAt(0, rot) && call::Invoke(actor, l) && call::Invoke(actor, q);
}

bool CanHide() { return r.set_hidden && r.set_hidden->native_index == 0 && !r.set_hidden->params.empty(); }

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

uintptr_t BodyComp(const Puppet& p) {
  const Prop& prop = r.anim_cls && p.body.cls == r.anim_cls ? r.anim_comp : r.comp;
  const uintptr_t comp = ue::RPtr(p.body.ptr + static_cast<uintptr_t>(prop.offset));
  return obj::IsValid(comp) && obj::OuterOf(comp) == p.body.ptr ? comp : 0;
}

// Where the head socket is now, in world space: the socket's bone in its current (animated)
// pose, then the socket's relative transform. Called right after the body was placed, so the
// bone reflects the new placement (and the pose of the last animation update).
bool SocketWorld(const Puppet& p, Vec& out, Rot& out_rot) {
  const uintptr_t comp = BodyComp(p);
  if (!comp) return false;
  Vec bone_at{};
  float quat[4] = {};
  call::Params bl(*r.bone_loc), bq(*r.bone_quat);  // Space 0 (the default) = world
  if (!bl.SetAt(0, p.fit.bone) || !call::Invoke(comp, bl) || !bl.Get("ReturnValue", bone_at) ||
      !bq.SetAt(0, p.fit.bone) || !call::Invoke(comp, bq) || !bq.Get("ReturnValue", quat))
    return false;
  const double norm = quat[0] * quat[0] + quat[1] * quat[1] + quat[2] * quat[2] + quat[3] * quat[3];
  if (!(norm > 0.98 && norm < 1.02)) return false;
  const M3 b = FromQuat(quat);
  const Vec& l = p.fit.rel_loc;
  out = {static_cast<float>(bone_at.x + l.x * b.m[0][0] + l.y * b.m[1][0] + l.z * b.m[2][0]),
         static_cast<float>(bone_at.y + l.x * b.m[0][1] + l.y * b.m[1][1] + l.z * b.m[2][1]),
         static_cast<float>(bone_at.z + l.x * b.m[0][2] + l.y * b.m[1][2] + l.z * b.m[2][2])};
  out_rot = ToRot(Mul(FromRot(p.fit.rel_rot), b));
  return true;
}

// Reads the body mesh's head socket (bone + relative transform) and checks that the skeleton
// has a pose. The game attaches its head meshes to that socket; a head mesh actor of ours has
// no such link (Actor.SetBase is a numbered native), so Move() puts the head there itself,
// every time, from the bone's current pose. All through script functions and reflected
// fields. False while the skeleton has no usable pose yet.
bool FitHead(Puppet& p) {
  if (!r.get_socket || !r.bone_loc || !r.bone_quat || r.head_socket < 0 || r.sock_bone.offset < 0 ||
      r.sock_loc.offset < 0 || r.sock_rot.offset < 0 || r.get_socket->native_index != 0 ||
      r.bone_loc->native_index != 0 || r.bone_quat->native_index != 0)
    return false;
  const uintptr_t body = p.body.ptr;
  const uintptr_t comp = BodyComp(p);
  if (!comp) return false;
  const int32_t socket_name[2] = {r.head_socket, 0};
  uintptr_t socket = 0;
  call::Params gs(*r.get_socket);
  if (!gs.SetAt(0, socket_name) || !call::Invoke(comp, gs) || !gs.Get("ReturnValue", socket) ||
      !obj::IsValid(socket))
    return false;
  if (!core::SafeRead(socket + static_cast<uintptr_t>(r.sock_bone.offset), p.fit.bone) ||
      !core::SafeRead(socket + static_cast<uintptr_t>(r.sock_loc.offset), p.fit.rel_loc) ||
      !core::SafeRead(socket + static_cast<uintptr_t>(r.sock_rot.offset), p.fit.rel_rot))
    return false;
  Vec world{};
  Rot rot{};
  if (!SocketWorld(p, world, rot)) return false;
  // The socket is in world space, so the body's origin is taken in world space too (its
  // floating location is in its section's frame, which can be up to a deck's travel away).
  const Vec at = GetVia<Vec>(r.get_world, body);
  const Rot facing = GetVia<Rot>(r.get_floating_rot, body);
  const float up = world.z - at.z;
  if (!(up > 60 && up < 400)) return false;  // no pose yet
  p.fit.offset = Turn({world.x - at.x, world.y - at.y, world.z - at.z}, -facing.yaw);
  rot.yaw = (rot.yaw - facing.yaw) & 0xFFFF;
  p.fit.rot = rot;
  p.fit.ready = true;
  LOG_INFO("Puppet: head socket %s is %.1f units up (offset %.1f %.1f %.1f, rotation %d %d %d)",
           kHeadSocket, up, p.fit.offset.x, p.fit.offset.y, p.fit.offset.z, rot.pitch, rot.yaw, rot.roll);
  return true;
}

// Moves the whole puppet: `feet` is the body's origin in floating section `section`, `yaw`
// where it faces. The head goes where the body's head socket is in world space (section 0),
// read after the body was placed, so it stays on the neck wherever the section is right now.
bool Move(Puppet& p, Vec feet, int32_t yaw, int section = 0) {
  if (!Alive(p) || !Place(p.body.ptr, feet, {0, yaw & 0xFFFF, 0}, section)) return false;
  p.feet = feet;
  p.section = section;
  p.yaw = yaw & 0xFFFF;
  if (!p.head.ptr) return true;
  if (!p.fit.ready) return Place(p.head.ptr, feet, {0, yaw & 0xFFFF, 0}, section);
  Vec at{};
  Rot rot{};
  if (SocketWorld(p, at, rot)) return Place(p.head.ptr, at, rot);
  const Vec off = Turn(p.fit.offset, yaw);
  return Place(p.head.ptr, {feet.x + off.x, feet.y + off.y, feet.z + off.z},
               {p.fit.rot.pitch, (p.fit.rot.yaw + yaw) & 0xFFFF, p.fit.rot.roll}, section);
}

// Actor.SetHidden on both parts. A hidden puppet keeps its meshes and clips loaded: they are
// part of the hub, and once nothing uses them the game unloads them when the hub streams out
// for an arena ("mesh not loaded in this map", two-PC run 2026-12-12).
bool SetHidden(Puppet& p, bool hidden) {
  if (!CanHide()) return false;
  bool ok = true;
  for (const ActorRef* part : {&p.body, &p.head}) {
    if (!part->ptr) continue;
    call::Params h(*r.set_hidden);
    ok = Same(*part) && h.SetAt(0, static_cast<uint32_t>(hidden ? 1 : 0)) && call::Invoke(part->ptr, h) && ok;
  }
  if (ok) p.hidden = hidden;
  return ok;
}

// --- Body animation (game thread) ---

float SeqLength(uintptr_t node) {
  const uintptr_t seq = ue::RPtr(node + static_cast<uintptr_t>(r.node_seq.offset));
  float len = 0;
  if (!obj::IsValid(seq) || !core::SafeRead(seq + static_cast<uintptr_t>(r.seq_len.offset), len) ||
      !(len > 0.01f && len < 600)) return 0;
  return len;
}

// Switches the node to a gait's clip, keeping the step phase between moving clips (each
// cycle is two steps; assumed to start on the same foot).
bool SetGait(Anim& a, int gait, float rate) {
  if (!obj::IsValid(a.node)) return false;
  float phase = 0;
  if (a.gait > kIdle && gait > kIdle) {
    float t = 0;
    const float len = SeqLength(a.node);
    if (len > 0 && core::SafeRead(a.node + static_cast<uintptr_t>(r.node_time.offset), t))
      phase = std::fmod(std::max(t, 0.f) / len, 1.f);
  }
  const int32_t clip[2] = {g_clip_name[gait], 0};
  call::Params sa(*r.set_anim);
  if (!sa.Set("Sequence", clip) || !call::Invoke(a.node, sa)) return false;
  const float len = SeqLength(a.node);
  if (len <= 0) return false;  // the clip is not in the component's AnimSets
  call::Params pa(*r.play_anim);
  if (!pa.Set("bLoop", 1u) || !pa.Set("InRate", rate) || !pa.Set("StartTime", phase * len) ||
      !call::Invoke(a.node, pa)) return false;
  a.gait = gait;
  a.rate = rate;
  return true;
}

// Gives the anim body its clips, finds the node, discards root motion in X/Y (we place the
// body ourselves) and starts idling. False: no animation (the caller falls back).
bool InitAnim(Puppet& p, uintptr_t loco_set) {
  Anim& a = p.anim;
  a.comp = BodyComp(p);
  if (!a.comp || !r.anim_ok || !obj::IsValid(loco_set)) return false;
  // Our instance's AnimSets: an engine-allocated array the spawn copied from the archetype.
  // Only an empty slot of our own copy is written; the archetype is never touched.
  ue::TArrayRaw sets{};
  uintptr_t items[16] = {};
  const uintptr_t arr = a.comp + static_cast<uintptr_t>(r.anim_sets.offset);
  if (!core::SafeRead(arr, sets) || !sets.data || !sets.num || sets.num > 16 || sets.max < sets.num ||
      !core::SafeCopy(items, reinterpret_cast<const void*>(sets.data), sets.num * sizeof(uintptr_t))) {
    LOG_WARN("Puppet: anim body has no usable AnimSets array");
    return false;
  }
  int slot = -1;
  for (uint32_t i = 0; i < sets.num; ++i) {
    if (items[i] == loco_set) { slot = static_cast<int>(i); break; }
    if (!items[i] && slot < 0) slot = static_cast<int>(i);
  }
  if (slot < 0 || (items[slot] != loco_set &&
                   !core::SafeWrite(sets.data + static_cast<uint32_t>(slot) * 4, loco_set))) {
    LOG_WARN("Puppet: no free AnimSets slot on the anim body");
    return false;
  }
  const int32_t node_name[2] = {g_node_name, 0};
  call::Params fn(*r.find_node);
  uintptr_t node = 0;
  if (!fn.Set("InNodeName", node_name) || !call::Invoke(a.comp, fn) || !fn.Get("ReturnValue", node) ||
      !obj::IsValid(node) || !ue::reflection::IsA(obj::ClassOf(node), r.seq_node_cls)) {
    LOG_WARN("Puppet: anim node '%s' not found on the anim body", kAnimNode);
    return false;
  }
  a.node = node;
  if (r.root_axis && r.root_axis->native_index == 0 && r.rba_discard) {
    call::Params ra(*r.root_axis);
    if (!ra.Set("AxisX", r.rba_discard) || !ra.Set("AxisY", r.rba_discard) ||
        !ra.Set("AxisZ", r.rba_default) || !call::Invoke(node, ra))
      LOG_WARN("Puppet: SetRootBoneAxisOption failed");
  }
  if (!SetGait(a, kIdle, 1.f)) {
    LOG_WARN("Puppet: clip %s not playable on the anim body", kClips[kIdle]);
    a.node = 0;
    return false;
  }
  LOG_INFO("Puppet: anim body ready: %s in AnimSets slot %d of %u, node %s", kLocoSet, slot,
           sets.num, obj::FullName(node).c_str());
  return true;
}

// Tuning aid, in the mesh's own (component) space: while a foot is planted in the world, the
// clip moves it backwards relative to the body at the clip's ground speed times the play rate.
// So the planted foot's speed in component space over the rate is the clip's ground speed.
// The pelvis's horizontal range shows whether root motion is really discarded (it should
// stay put; a drift that snaps back each loop means the motion is on another bone).
// Averaged per gait, logged every 2 s.
void ProbeFeet(Puppet& p, uint32_t now) {
  Anim& a = p.anim;
  const uintptr_t comp = BodyComp(p);
  if (!comp || g_foot_name[0] < 0 || g_foot_name[1] < 0 || g_pelvis_name < 0) return;
  auto bone_at = [comp](int32_t name, Vec& out) {
    const int32_t bone[2] = {name, 0};
    call::Params bl(*r.bone_loc);
    return bl.SetAt(0, bone) && bl.Set("Space", 1) && call::Invoke(comp, bl) && bl.Get("ReturnValue", out);
  };
  static bool named = false;
  if (!named && r.bone_name && r.bone_name->native_index == 0) {
    named = true;
    call::Params bn(*r.bone_name);
    int32_t root[2] = {-1, 0};
    if (bn.Set("BoneIndex", 0) && call::Invoke(comp, bn) && bn.Get("ReturnValue", root))
      LOG_INFO("Puppet: foot probe: body bone 0 is %s", ue::names::Get(root[0]).c_str());
  }
  Vec f[2]{}, pelvis{};
  if (!bone_at(g_foot_name[0], f[0]) || !bone_at(g_foot_name[1], f[1]) || !bone_at(g_pelvis_name, pelvis))
    return;
  const int planted = f[0].z <= f[1].z ? 0 : 1;
  const float dt = static_cast<float>(now - a.prev_ms) / 1000.f;
  if (a.prev_ms && planted == a.planted && dt > 0.f && dt < 0.1f && a.gait > kIdle && a.rate > 0.f &&
      std::fabs(f[planted].z - f[1 - planted].z) > 4.f) {
    const float d = std::hypot(f[planted].x - a.foot[planted].x, f[planted].y - a.foot[planted].y);
    a.est_sum[a.gait] += d / dt / a.rate;
    ++a.est_n[a.gait];
    if (a.est_n[a.gait] == 1) a.pelvis_min[0] = a.pelvis_max[0] = pelvis.x, a.pelvis_min[1] = a.pelvis_max[1] = pelvis.y;
    a.pelvis_min[0] = std::min(a.pelvis_min[0], pelvis.x); a.pelvis_max[0] = std::max(a.pelvis_max[0], pelvis.x);
    a.pelvis_min[1] = std::min(a.pelvis_min[1], pelvis.y); a.pelvis_max[1] = std::max(a.pelvis_max[1], pelvis.y);
  }
  a.foot[0] = f[0];
  a.foot[1] = f[1];
  a.planted = planted;
  if (now - a.est_log_ms >= 2000) {
    a.est_log_ms = now;
    for (int g = kWalk; g < kGaits; ++g) {
      if (a.est_n[g] < 10) continue;
      LOG_INFO("Puppet: foot probe: %s clip ground speed ~%.0f u/s (%d frames; setting %.0f); "
               "pelvis range %.0f x %.0f",
               kGaitNames[g], a.est_sum[g] / a.est_n[g], a.est_n[g], g_clip_speed[g].load(),
               a.pelvis_max[0] - a.pelvis_min[0], a.pelvis_max[1] - a.pelvis_min[1]);
      a.est_sum[g] = 0;
      a.est_n[g] = 0;
    }
  }
}

// Once per frame after the puppet was (or was not) moved: measure its ground speed and pick
// the clip and play rate that match it.
void Animate(Puppet& p, uint32_t now) {
  Anim& a = p.anim;
  if (!a.node) return;
  if (g_foot_probe) ProbeFeet(p, now);
  if (a.prev_ms && now != a.prev_ms) {
    const float dt = static_cast<float>(now - a.prev_ms) / 1000.f;
    float vx = (p.feet.x - a.prev.x) / dt, vy = (p.feet.y - a.prev.y) / dt;
    if (dt > 0.5f || std::hypot(vx, vy) > 3000.f) vx = vy = 0;  // a stall or a teleport
    const float k = 1.f - std::exp(-dt / 0.12f);
    a.vel[0] += (vx - a.vel[0]) * k;
    a.vel[1] += (vy - a.vel[1]) * k;
  }
  a.prev = p.feet;
  a.prev_ms = now;
  const float speed = std::hypot(a.vel[0], a.vel[1]);
  const float walk = g_clip_speed[kWalk], run = g_clip_speed[kRun], sprint = g_clip_speed[kSprint];
  // Thresholds between gaits, with hysteresis so that a steady speed doesn't flicker.
  int gait = kIdle;
  if (speed > (a.gait > kIdle ? 25.f : 45.f)) {
    gait = kWalk;
    if (speed > (walk + run) * (a.gait >= kRun ? 0.47f : 0.53f)) gait = kRun;
    if (speed > (run + sprint) * (a.gait >= kSprint ? 0.47f : 0.53f)) gait = kSprint;
  }
  const float rate =
      gait == kIdle ? 1.f : std::clamp(speed / std::max(g_clip_speed[gait].load(), 1.f), 0.5f, 1.8f);
  if (gait != a.gait) {
    core::crash::last = "puppet.anim";
    if (!SetGait(a, gait, rate)) {
      LOG_WARN("Puppet: could not switch the body to %s; animation off", kClips[gait]);
      a.node = 0;
    }
    Publish();
    return;
  }
  if (std::fabs(rate - a.rate) > 0.01f && obj::IsValid(a.node) &&
      core::SafeWrite(a.node + static_cast<uintptr_t>(r.node_rate.offset), rate))
    a.rate = rate;
}

// Spawns one mesh actor: a plain SkeletalMeshActorSpawnable, or (with `tmpl`) a copy of an
// archetype, whose class is then the archetype's class. Our mesh replaces the archetype's.
bool SpawnPart(uintptr_t pc, uintptr_t mesh, uintptr_t tmpl, Vec at, Rot face, int section, ActorRef& part) {
  const uintptr_t cls = tmpl ? r.anim_cls : r.cls;
  const Prop& comp_prop = tmpl ? r.anim_comp : r.comp;
  if (!obj::IsValid(mesh) || obj::NameOf(obj::ClassOf(mesh)) != "SkeletalMesh" ||
      !obj::IsValid(cls) || (tmpl && (!obj::IsValid(tmpl) || obj::ClassOf(tmpl) != cls)))
    return false;
  call::Params p(*r.spawn);
  uintptr_t actor{};
  if (!p.Set("SpawnClass", cls) || !p.Set("SpawnLocation", at) ||
      !p.Set("SpawnRotation", face) || !p.Set("bNoCollisionFail", 1u) ||
      !p.Set("FloatingSectionIndex", section) || (tmpl && !p.Set("ActorTemplate", tmpl)) ||
      !call::Invoke(pc, p) || !p.Get("ReturnValue", actor)) return false;
  part = Capture(actor, cls);
  if (!part.ptr) return false;
  const auto comp = ue::RPtr(actor + static_cast<uintptr_t>(comp_prop.offset));
  call::Params m(*r.set_mesh);
  return obj::IsValid(comp) && obj::OuterOf(comp) == actor &&
         m.Set("NewMesh", mesh) && call::Invoke(comp, m) &&
         DisableCollision(actor) && IgnoreProjectiles(actor, cls);
}

// A controllerless XHuman has no initialized Kynapse bot, and any shot fired near one
// dereferences that missing bot (PLAN.md open question 7). So the puppet is two plain mesh
// actors (body + head), which are in no pawn list. `centre` is where a pawn's location would
// be (the middle of its collision cylinder), in floating section `section`; the meshes go one
// half-height lower. `hidden`: it starts hidden (the other player's puppet, until DriveFromNet
// has put it where that player is). False if nothing was started (the meshes are not loaded
// here).
bool PostSpawn(const PlayerSnapshot& s, const SpawnSpec& spec, bool net_owned, Vec centre, int32_t yaw,
               int section = 0, bool hidden = false) {
  const auto body = obj::FindByPath(spec.body_mesh.c_str(), "SkeletalMesh");
  const auto head = spec.head_mesh.empty() ? 0 : obj::FindByPath(spec.head_mesh.c_str(), "SkeletalMesh");
  if (!body || (!head && !spec.head_mesh.empty())) {
    SetLast(net_owned ? "the other player's body is not loaded here (it is part of the hub): both go to the "
                        "hub once while connected"
                      : "mesh not loaded in this map");
    return false;
  }
  // The animated body's archetype and clips live in packages that come and go with the map:
  // looked up again for every spawn (here, on the sampler thread), never cached.
  uintptr_t tmpl = 0, loco = 0;
  if (r.anim_ok && ResolveAnimNames()) {
    tmpl = obj::FindByPath(kAnimTemplate, "XReactiveSkeletalMeshActor");
    loco = obj::FindByPath(kLocoSet, "MorphemeAnimSet");
    if (!tmpl || !loco) {
      LOG_WARN("Puppet: %s or %s not loaded; the body will not animate", kAnimTemplate, kLocoSet);
      tmpl = loco = 0;
    }
  }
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
    bool animated = false;
    if (tmpl) {
      if (SpawnPart(pc, body, tmpl, centre, face, section, next.body) && InitAnim(next, loco)) {
        animated = true;
      } else {
        LOG_WARN("Puppet: animated body failed; falling back to the inert body");
        Expire(next);
        next.body = {};
        next.anim = {};
      }
    }
    if ((!animated && !SpawnPart(pc, body, 0, centre, face, section, next.body)) ||
        (head && !SpawnPart(pc, head, 0, centre, face, section, next.head))) {
      Expire(next);
      return SetLast("mesh spawn or collision setup failed");
    }
    next.feet = centre;
    next.section = section;
    next.yaw = face.yaw;
    if (hidden && !SetHidden(next, true)) {
      Expire(next);
      return SetLast("the puppet could not be hidden: not spawned");
    }
    // A head mesh on its own would stay at the body's origin, on the floor (seen 2026-12-11).
    if (next.head.ptr && FitHead(next)) Move(next, centre, face.yaw, section);
    next.serial = ++g_serial;
    next.net = net_owned;
    current = next;
    ++g_walk_gen;
    g_track.Clear();
    g_track_recv = 0;
    Publish();
    char buf[256];
    std::snprintf(buf, sizeof(buf), "spawned %s #%u: %s (GObjects %d)%s%s%s",
                  net_owned ? "the other player's puppet" : "test puppet", next.serial,
                  obj::NameOf(next.body.ptr).c_str(), next.body.index,
                  next.head.ptr ? " + head" : "", next.anim.node ? ", animated" : ", not animated",
                  next.hidden ? ", hidden until the other player is here" : "");
    SetLast(buf);
  });
  return true;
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

struct Walk {
  uint32_t serial, gen;  // the puppet and the walk request this chain belongs to
  Vec start, dir;
  int yaw;
  float speed;  // units/s
  ULONGLONG start_ms;
  int frames;
};

// One step per frame; re-posts itself until the time is up. A newer walk request, a remove
// or a respawn changes g_walk_gen / the serial, and this chain then ends without touching
// anything: only one walk ever moves the puppet.
void WalkStep(Walk w) {
  if (w.gen != g_walk_gen || w.serial != current.serial || !Alive(current)) return;
  const auto elapsed = GetTickCount64() - w.start_ms;
  const float distance = (elapsed >= 4000 ? 0 : elapsed < 2000 ? elapsed : 4000 - elapsed) * w.speed / 1000.f;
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
  const float speed = std::clamp(g_walk_test_speed.load(), 10.f, 2000.f);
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
    WalkStep({current.serial, gen, start, {-fwd.y, fwd.x, 0}, right, speed, GetTickCount64(), 0});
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

// Why the other player cannot be shown right now (nullptr: it can). `to`: the floating section
// its newest state is in, as this game may use it. Game thread or sampler thread.
const char* WhyNotShown(const net::Status& st, uint32_t now, bool was_hidden, int& to) {
  to = -1;
  const auto& rs = st.remote;
  if (!g_follow) return "\"Show the other player\" is off";
  if (st.phase != net::Phase::Connected || !st.has_remote || now - st.remote_recv_ms >= kStaleMs)
    return "no link to the other player";
  if (!rs.has_pawn) return "the other player has no body right now (loading, or dead)";
  Local me;
  bool same_map = false;
  {
    std::lock_guard lock(g_mu);
    me = g_local;
    same_map = g_local_map == rs.map;
  }
  if (!me.has_pawn) return "we have no body right now (loading, or dead)";
  if (!same_map) return "the other player is on another map";
  // The same rule as for enemy copies (game/sections.h): only into a section this game has
  // shown. In an arena that is the deck as soon as we stand on it ourselves.
  to = gait::MoveSection(rs.section, -1, sections::Seen(rs.section));
  if (to < 0) return "the other player is on a floating part of the map this game has not shown yet";
  float d2 = 0;
  for (int i = 0; i < 3; ++i) d2 += (rs.loc[i] - me.loc[i]) * (rs.loc[i] - me.loc[i]);
  const float limit = was_hidden ? kShowAgainDist : kMaxShowDist;
  if (!(d2 <= limit * limit)) return "the other player is in another part of the map (hub or arena)";
  return nullptr;
}

// Game thread, every frame while a net puppet exists: place it where the other player was
// Interp::kDelayMs ago, between the two states around that moment. While that player cannot
// be shown the puppet is hidden, not removed (see SetHidden), and kept at our own player, so it
// is always in a part of the map that is loaded.
void DriveFromNet() {
  const net::Status st = net::GetStatus();
  const uint32_t now = net::NowMs();
  const auto& rs = st.remote;
  int to = -1;
  const char* why = WhyNotShown(st, now, current.hidden, to);
  Pose p;
  if (!why) {
    if (st.remote_recv_ms != g_track_recv) {
      g_track_recv = st.remote_recv_ms;
      Pose in{{rs.loc[0], rs.loc[1], rs.loc[2]}, rs.rot[1] & 0xFFFF};
      in.section = to;
      g_track.Push(rs.time_ms, st.remote_recv_ms, in);
    }
    if (!g_track.Sample(now, p)) return;
    // The pose is a little older than `to`: its own section decides.
    if (p.section != 0 && !sections::Seen(p.section)) why = "the other player just changed floating section";
  }
  if (why) {
    if (!current.hidden) {
      core::crash::last = "puppet.net_hide";
      if (!SetHidden(current, true)) {  // no SetHidden in this build: the old way
        Expire(current);
        return Drop(std::string("other player's puppet removed: ") + why);
      }
      g_track.Clear();
      g_track_recv = 0;
      current.parked_at = 0;
      Publish();
      SetLast(std::string("other player's puppet hidden: ") + why);
    }
    const ULONGLONG tick = GetTickCount64();
    if (tick - current.parked_at >= kParkEveryMs) {
      current.parked_at = tick;
      Local me;
      {
        std::lock_guard lock(g_mu);
        me = g_local;
      }
      core::crash::last = "puppet.net_park";
      if (me.has_pawn && me.section >= 0)
        Move(current, {me.loc[0], me.loc[1], me.loc[2] - current.height}, me.yaw, me.section);
    }
    return;
  }
  // While it moves, an animated body faces where it goes (it only has forward clips); when it
  // stands, where the other player looks. It turns smoothly either way.
  int32_t yaw = p.yaw;
  if (current.anim.node && !current.hidden) {
    const float vx = current.anim.vel[0], vy = current.anim.vel[1];
    int32_t target = p.yaw & 0xFFFF;
    if (std::hypot(vx, vy) > 60.f)
      target = static_cast<int32_t>(std::lround(std::atan2(vy, vx) / kUnitsToRad)) & 0xFFFF;
    const int32_t diff = static_cast<int16_t>(static_cast<uint16_t>(target - current.yaw));
    const int32_t max_turn = std::max(200, std::abs(diff) / 6);  // per frame; 200 = 1.1 deg
    yaw = (current.yaw + std::clamp(diff, -max_turn, max_turn)) & 0xFFFF;
  }
  core::crash::last = "puppet.net_move";
  if (!Move(current, {p.loc[0], p.loc[1], p.loc[2] - current.height}, yaw, p.section)) {
    Expire(current);
    return Drop("other player's puppet: move failed, removed");
  }
  if (current.hidden) {  // in place first, then visible: it never shows where it was parked
    core::crash::last = "puppet.net_show";
    if (!SetHidden(current, false)) {
      Expire(current);
      return Drop("other player's puppet: could not be shown again, removed");
    }
    current.anim.prev_ms = 0;  // the jump from where it was parked is not a walk
    current.anim.vel[0] = current.anim.vel[1] = 0;
    Publish();
    char buf[96];
    std::snprintf(buf, sizeof(buf), "other player's puppet shown (floating section %d)", p.section);
    SetLast(buf);
  }
}

// Game thread, once per frame (gt::AddFrameCallback), not during loading screens.
void Frame() {
  if (!current.serial) return;
  if (!Alive(current)) {
    Expire(current);  // whichever part is left
    return Drop("actor gone (map change or destroyed)");
  }
  if (current.net) DriveFromNet();
  if (!current.serial || current.hidden) return;
  // The skeleton may need a frame before its bones have a pose: retry the head for a while
  // (only while the puppet is shown: a hidden mesh need not have a pose).
  if (current.head.ptr && !current.fit.ready && current.fit.tries < 120) {
    core::crash::last = "puppet.fit_head";
    if (FitHead(current)) {
      Move(current, current.feet, current.yaw, current.section);
    } else if (++current.fit.tries == 120) {
      LOG_WARN("Puppet: no head socket pose on the body mesh; removing the head");
      Puppet head_only;
      head_only.head = current.head;
      Expire(head_only);
      current.head = {};
    }
  }
  Animate(current, net::NowMs());
}

// Sampler thread: spawn the other player's puppet. With Actor.SetHidden it is spawned as soon
// as we host or join and stand where its meshes are loaded (the hub), hidden at our own
// player, and kept from then on: DriveFromNet shows it wherever the other player can be shown,
// also in an arena, where the meshes would otherwise be unloaded. Without SetHidden: only
// while that player can be shown, as before.
void MaybeSpawnNetPuppet(const PlayerSnapshot& s) {
  static ULONGLONG next_try = 0;
  const ULONGLONG now = GetTickCount64();
  if (!g_follow || !s.has_pawn || now < next_try || GetStatus().alive) return;
  const net::Status st = net::GetStatus();
  if (st.phase == net::Phase::Idle || st.phase == net::Phase::Error) return;
  next_try = now + 1000;
  if (!Resolve()) {
    next_try = now + 5000;  // Resolve scans every object: don't retry at 20 Hz
    return;
  }
  bool started = false;
  if (CanHide()) {
    if (s.floating_section < 0) return;
    started = PostSpawn(s, SpawnSpec{}, true, Vec{s.location[0], s.location[1], s.location[2]}, s.rotation[1],
                        s.floating_section, true);
  } else {
    int to = -1;
    if (WhyNotShown(st, net::NowMs(), true, to)) return;
    const auto& rs = st.remote;
    started = PostSpawn(s, SpawnSpec{}, true, Vec{rs.loc[0], rs.loc[1], rs.loc[2]}, rs.rot[1], to, false);
  }
  if (!started) next_try = now + 5000;  // FindByPath scans every object too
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
float ClipSpeed(int gait) { return gait > 0 && gait < kGaits ? g_clip_speed[gait].load() : 0.f; }
void SetClipSpeed(int gait, float units_per_s) {
  if (gait > 0 && gait < kGaits) g_clip_speed[gait] = std::clamp(units_per_s, 20.f, 3000.f);
}
float WalkTestSpeed() { return g_walk_test_speed; }
bool FootProbe() { return g_foot_probe; }
void SetFootProbe(bool on) { g_foot_probe = on; }
void SetWalkTestSpeed(float units_per_s) { g_walk_test_speed = std::clamp(units_per_s, 10.f, 2000.f); }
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
  {
    std::lock_guard lock(g_mu);
    g_local.has_pawn = s.has_pawn;
    std::memcpy(g_local.loc, s.location, sizeof(g_local.loc));
    g_local.yaw = s.rotation[1];
    g_local.section = s.floating_section;
    if (g_local_map != s.map) g_local_map = s.map;
  }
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
      default: break;
    }
  }
  MaybeSpawnNetPuppet(s);
}

Status GetStatus() {
  std::lock_guard lock(g_mu);
  return g_status;
}

}  // namespace it::game::puppet
