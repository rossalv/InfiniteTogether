#include "core/crash.h"
#include "game/puppet.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/log.h"
#include "core/paths.h"
#include "core/safe_read.h"
#include "game/call.h"
#include "game/gait.h"
#include "game/ident.h"
#include "game/game_thread.h"
#include "game/interp.h"
#include "game/rails.h"
#include "game/sections.h"
#include "game/side.h"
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
// 0.11.0 (game/rails.h): held poses, in Anim::gait after the gaits. The hang is the T-bar's only
// full-body loop (riding idles are additive and no base pose); the fall loop is in the walking
// set itself. Both sets are made for the body's rig and loaded in the hub and every arena
// (docs/recon/classes_0.11.0.md, "Animation clips"), checked again by side::BodyClipUsable.
// 0.14.0: every skyline clip (rails::RideAnim picks one); Anim::gait = kPoseBase + the Ride.
constexpr int kPoseBase = 10;
constexpr int kRides = static_cast<int>(rails::Ride::kCount);
bool IsHeld(int gait) { return gait > kPoseBase && gait < kPoseBase + kRides; }
constexpr const char* kSkylineSet = "GenMale_Unarmed_Animations.GenMale_UA_SkyLine_AnimSet";
// Names copied exactly from the set (docs/recon/classes_0.11.0.md 4.1: mixed TBar_/Tbar_). The
// riding idles (TBar_Additive*RidingIdle) are additive: never played. Only the fall is in the
// walking set; the others are in kSkylineSet.
constexpr const char* kRideClipNames[kRides] = {
    nullptr,                                     // None (the gait)
    "Tbar_StoppedIdle_untitled",                 // Hang: 2.667 s loop
    "Tbar_Lean_Poses_untitled",                  // Ride: 0.267 s, 9-frame pose strip, one frame held
    "TBar_LatchAndSwing_Light_untitled",         // MountLight: 1.067 s once
    "TBar_LatchAndSwing_Hard_untitled",          // MountHard: 2.4 s once
    "TBar_DismountBase_untitled",                // Dismount: 0.467 s once
    "TBarToTBar_Fall_Controlled_Base_untitled",  // RailFall: 3.333 s loop
    "Falling_Controlled_Base_untitled",          // Fall: 3.0 s loop (walking set)
};
bool InLocoSet(rails::Ride r) { return r == rails::Ride::Fall; }
const char* GaitName(int gait) {
  if (gait >= 0 && gait < kGaits) return kGaitNames[gait];
  return IsHeld(gait) ? rails::RideName(static_cast<rails::Ride>(gait - kPoseBase)) : "?";
}
// Ground speed (units/s) at which each moving clip's feet don't slide, at play rate 1.
// Measured 2026-12-11 with the foot probe (planted foot in component space, CL 29795):
// WalkFwd ~185, RunFwd ~420, SprintFwd ~580.
std::atomic<float> g_clip_speed[kGaits] = {0.f, 185.f, 420.f, 580.f};
std::atomic<float> g_walk_test_speed{150.f};
// Tuning aid (overlay checkbox): measures each clip's real ground speed from the planted foot.
std::atomic<bool> g_foot_probe{false};
constexpr const char* kFeet[2] = {"GenericHumanLFoot", "GenericHumanRFoot"};
// What the other player holds (0.10.0). The body's right hand bone: where the gun goes if the
// body mesh has no socket for it (same naming as the feet above; not seen in game yet).
constexpr const char* kHandBone = "GenericHumanRHand";
constexpr uint32_t kFlashGapMs = 90;      // at most ~11 muzzle flashes a second
constexpr uint32_t kFlashStopMs = 300;    // a flash whose particles loop forever is stopped after this
constexpr int kFlashStops = 4;            // such flashes waiting to be stopped (one per kFlashGapMs)
constexpr ULONGLONG kGunRetryMs = 2000;   // after a gun actor was lost or could not be made
constexpr int kGearSlots = 3;             // AnimSets slots of the body we may fill with action clips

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
  // 0.11.0: a held pose while the other player rides a skyline or is in the air.
  rails::PoseFilter pose_filter;
  rails::Pose pose{rails::Pose::Ground};
  // 0.14.0: which skyline clip (rails.h RideAnim; a clip that did not play is marked bad there),
  // the lean frame shown, and the clip kind last logged.
  rails::RideAnim ride;
  int ride_frame{-1};
  rails::Ride ride_logged{rails::Ride::None};
  // 0.13.0, the armed pose: the AnimSets slot InitAnim put the walking set into, the set it
  // holds now (kLocoSet, or the armed walking set while the other player holds a gun).
  int loco_slot{-1};
  uintptr_t loco_base{}, loco_now{};
  bool armed{}, armed_bad{};
};

// What the other player holds and does, shown on its puppet (game thread). The gun is the
// weapon's own third-person mesh as one more mesh actor, put into the body's hand every frame
// the way the head is put on the neck. A shot is a flash at the gun; a swing, a reload and a
// cast are one-shot clips on the body, where the game has one that fits the body's rig.
struct GearState {
  ActorRef gun;
  std::string want;      // what that player holds in the right hand, as last told
  std::string weapon;    // what `gun` shows, or what was tried last ("" = nothing)
  bool known{};          // `info` is that of `weapon`
  bool tried{};          // a gun for `weapon` was made or could not be: not again until it changes
  side::Gear info;
  HeadFit hand;          // where on the body it goes
  HeadFit muzzle;        // the gun's own muzzle socket (ready = it has one)
  Vec at{};              // where the gun was put last (world)
  Rot rot{};
  bool placed{};
  ULONGLONG next_try{};
  ULONGLONG next_ask{};
  uint32_t seen{};       // side::ShownVersion() handled last
  bool synced{};         // the counters below are those of the other player's current session
  uint32_t fires{}, reloads{}, melees{}, vigors{};
  uint32_t flash_ms{};
  int flash_fails{};
  int flash_loops{-1};   // its particles loop forever (1) or end by themselves (0); -1 = not read yet
  // A one-shot clip on the body, in place of its gait clip.
  int clip{};            // 0 = none, else an actions::Doing
  uint32_t clip_start{}, clip_ms{};
  bool melee_bad{};      // the swing clip did not play: not tried again on this puppet
  uintptr_t aim_set{};   // 0.13.0: the set of the aim pose shown now (while clip is Firing)
  bool aim_bad{};        // the aim pose did not play: not tried again on this puppet
  int slot[kGearSlots] = {-1, -1, -1};  // the body's AnimSets slots we filled, and with what
  uintptr_t slot_set[kGearSlots]{};
  int slot_next{};
  std::string note;      // for the overlay: what is shown, or why not
};

struct Puppet {
  ActorRef body, head;
  HeadFit fit;
  Anim anim;
  GearState gear;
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
uint8_t g_remote_move = 0;  // game thread: the other player's proto::State.move (0.11.0)
// 0.13.0: the exact spot on a skyline (game/rails.h RailTrack). The rail pieces the other player
// rides, found by path on the sampler thread (FindByPath walks every object), used on the game
// thread; the track and the chosen spline of the current piece live on the game thread.
std::mutex g_rail_mu;                                    // guards g_rail_nodes, g_rail_want
std::unordered_map<std::string, ident::Ref> g_rail_nodes;  // path -> its actor here (ptr 0 = not found)
std::string g_rail_want;                                 // a path the game thread asked for
rails::RailTrack g_rail;  // game thread
struct RailChoice {
  std::string node;
  uintptr_t comp = 0;       // the SplineComponent of the piece's connection that matched
  bool ok = false;
  uint32_t checked_ms = 0;
  float error = 0;          // how far our evaluation landed from the sender's rail point
};
RailChoice g_rail_choice;  // game thread
std::unordered_map<std::string, bool> g_rail_told;  // game thread: pieces whose result was logged
// 0.14.0: the other player's raw Actor.Physics and CurrentPathInfo.Speed (0 off a rail).
uint8_t g_remote_physics = 255;  // game thread
float g_remote_rail_speed = 0;   // game thread
// 0.11.0/0.14.0: the skyline clips (sampler thread resolves, game thread plays): the skyline set
// and each clip's FName index, -1 = not usable here. The fall clip's set is the walking set, in
// the body's walking slot already.
std::atomic<uintptr_t> g_ride_set{0};
std::atomic<int32_t> g_ride_clip[kRides] = {-1, -1, -1, -1, -1, -1, -1, -1};
// The EPhysics value named for the drop from a rail (PHYS_XTBarToGround: 17 in this build, read
// by name at run time); -1 = not read.
std::atomic<int> g_drop_physics{-1};
// [Puppet] RailClips (latch, dismount, rail-to-rail fall; 0 = the 0.13.0 clips) and RideLean
// (0, the 0.14.1 default: the stopped idle while riding; 1 lean; -1 the strip mirrored).
std::atomic<bool> g_rail_clips{true};
std::atomic<int> g_ride_lean{0};
std::atomic<int> g_ride_lean_step{1}, g_ride_lean_max{1};  // 0.14.1: [Puppet] RideLeanStep, RideLeanMax
static_assert(kRides == 8, "g_ride_clip's initialiser lists every rails::Ride");
// 0.13.0, the armed pose (see ResolveArmed). [Puppet] ArmedPose, AimPoseMs.
std::atomic<bool> g_armed_pose{true};
std::atomic<int> g_aim_pose_ms{133};
std::atomic<uintptr_t> g_armed_set{0};   // the armed walking set (0 = not loaded or not usable)
std::atomic<uintptr_t> g_aim_set[2] = {};  // aim clips' sets: [0] one-handed, [1] long guns
std::atomic<int32_t> g_aim_clip{-1};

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
  Prop hidden_prop;    // Actor.bHidden (optional): read back after SetHidden (HidePart)
  uint32_t hidden_mask = 0;
  // 0.13.0: hiding the mesh component itself (HidePart). Actor.SetHidden left the head's bHidden
  // clear (0.11.1 log, 2026-12-14): the head stayed in view, parked at our own player.
  const call::Function* comp_hidden = nullptr;  // PrimitiveComponent.SetHidden (final, unnumbered)
  Prop hidden_game;                             // PrimitiveComponent.HiddenGame, read back
  uint32_t hidden_game_mask = 0;
  // 0.13.0: the head's look (HeadLook): it is lit and shadowed like the body, and wears the
  // materials of the game's own head attachment. Each part optional.
  const call::Function* set_material = nullptr;   // MeshComponent.SetMaterial
  const call::Function* shadow_parent = nullptr;  // PrimitiveComponent.SetShadowParent
  const call::Function* force_update = nullptr;   // ActorComponent.ForceUpdate
  Prop mesh_materials;                            // MeshComponent.Materials
  uintptr_t material_cls = 0;                     // Engine.MaterialInterface
  struct LightBit {
    const char* name;
    Prop prop;
    uint32_t mask = 0;
  };
  std::vector<LightBit> light_bits;               // PrimitiveComponent bools copied body -> head
  // What the other player holds (all optional).
  Prop comp_mesh;      // SkeletalMeshComponent.SkeletalMesh
  Prop mesh_sockets;   // SkeletalMesh.Sockets
  Prop sock_name;      // SkeletalMeshSocket.SocketName
  // The muzzle flash (0.12.1, docs/muzzle_flash.md): a particle component from the game's own
  // effect pool (WorldInfo.MyEmitterPool), the way the game plays its guns' flashes. Up to
  // 0.12.0 it was a spawned EmitterSpawnable, which crashed the game (see Flash).
  struct FlashApi {
    bool ok = false;
    Prop world_info;              // Actor.WorldInfo
    Prop my_pool;                 // WorldInfo.MyEmitterPool
    uintptr_t world_cls = 0, pool_cls = 0, psc_cls = 0, psys_cls = 0;
    const call::Function* get_pooled = nullptr;  // EmitterPool.GetPooledComponent
    const call::Function* set_translation = nullptr, *set_rotation = nullptr;  // PrimitiveComponent.*
    const call::Function* attach = nullptr;      // Actor.AttachComponentToSpecificFloatingSection
    const call::Function* set_active = nullptr;  // ParticleSystemComponent.SetActive
    const call::Function* deactivate = nullptr;  // ParticleSystemComponent.DeactivateSystem
    Prop tmpl, finished, old_pos, velocity;      // ParticleSystemComponent.Template /
                                                 // __OnSystemFinished__Delegate / OldPosition / PartSysVelocity
    Prop abs_loc, abs_rot, active;               // PrimitiveComponent.AbsoluteTranslation / AbsoluteRotation,
    uint32_t abs_loc_mask = 0, abs_rot_mask = 0, active_mask = 0;  // ParticleSystemComponent.bIsActive
    Prop emitters, lod_levels, required, loops;  // ParticleSystem.Emitters, ParticleEmitter.LODLevels,
                                                 // ParticleLODLevel.RequiredModule, ParticleModuleRequired.EmitterLoops
    int32_t finished_name = -1;                  // FName OnParticleSystemFinished
    // The pool's own OnParticleSystemFinished: the most derived one (XEmitterPool overrides it,
    // and ProcessEvent calls exactly the UFunction it is given). Found per pool class.
    uintptr_t give_back_cls = 0;
    const call::Function* give_back = nullptr;
  } flash;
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

// Still the object we captured: the live GObjects entry at the same index, with the same name
// and class (any object, also a component).
bool SameObject(const ActorRef& a) {
  if (!a.ptr || !obj::IsValid(a.ptr) || obj::ClassOf(a.ptr) != a.cls) return false;
  const auto& l = ue::L();
  int32_t index = -1, name = 0, number = 0;
  return core::SafeRead(a.ptr + static_cast<uintptr_t>(l.obj_index), index) &&
         core::SafeRead(a.ptr + static_cast<uintptr_t>(l.obj_name), name) &&
         core::SafeRead(a.ptr + static_cast<uintptr_t>(l.obj_name) + 4, number) && index == a.index &&
         name == a.name && number == a.number;
}

// Still the actor we spawned: SameObject, and not destroyed (a destroyed actor stays in
// GObjects until garbage collection).
bool Same(const ActorRef& a) {
  if (!SameObject(a)) return false;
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
std::atomic<int32_t> g_hand_name{-1};
bool ResolveAnimNames() {
  if (g_hand_name < 0) g_hand_name = ue::names::IndexOf(kHandBone);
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

// The muzzle flash's names (read-only, any thread). Optional: without them no flash is shown.
void ResolveFlash() {
  auto& f = r.flash;
  const auto cls = [](const char* path) { return obj::FindByPath(path, "Class"); };
  const auto callable = [](const call::Function* fn) { return fn && fn->native_index == 0; };
  const uintptr_t actor_cls = cls("Engine.Actor");
  const uintptr_t prim_cls = cls("Engine.PrimitiveComponent");
  const uintptr_t emitter_cls = cls("Engine.ParticleEmitter");
  const uintptr_t lod_cls = cls("Engine.ParticleLODLevel");
  const uintptr_t req_cls = cls("Engine.ParticleModuleRequired");
  f.world_cls = cls("Engine.WorldInfo");
  f.pool_cls = cls("Engine.EmitterPool");
  f.psc_cls = cls("Engine.ParticleSystemComponent");
  f.psys_cls = cls("Engine.ParticleSystem");
  f.get_pooled = call::Describe("Engine.EmitterPool.GetPooledComponent");
  f.set_translation = call::Describe("Engine.PrimitiveComponent.SetTranslation");
  f.set_rotation = call::Describe("Engine.PrimitiveComponent.SetRotation");
  f.attach = call::Describe("Engine.Actor.AttachComponentToSpecificFloatingSection");
  f.set_active = call::Describe("Engine.ParticleSystemComponent.SetActive");
  f.deactivate = call::Describe("Engine.ParticleSystemComponent.DeactivateSystem");
  f.finished_name = ue::names::IndexOf("OnParticleSystemFinished");
  // Looked up here so that GiveBackFn finds them in Describe's cache on the game thread.
  call::Describe("XCore.XEmitterPool.OnParticleSystemFinished");
  call::Describe("Engine.EmitterPool.OnParticleSystemFinished");
  std::string missing;
  const auto need = [&](uintptr_t owner, const char* name, Prop& p, const char* type) {
    if (owner && ue::reflection::FindProp(owner, name, p) && p.offset > 0 && p.type == type) return true;
    missing += std::string(missing.empty() ? "" : ", ") + name;
    return false;
  };
  const auto need_bool = [&](uintptr_t owner, const char* name, Prop& p, uint32_t& mask) {
    if (owner && ue::reflection::FindBool(owner, name, p, mask) && p.offset > 0) return true;
    missing += std::string(missing.empty() ? "" : ", ") + name;
    return false;
  };
  bool ok = need(actor_cls, "WorldInfo", f.world_info, "ObjectProperty");
  ok = need(f.world_cls, "MyEmitterPool", f.my_pool, "ObjectProperty") && ok;
  ok = need(f.psc_cls, "Template", f.tmpl, "ObjectProperty") && ok;
  ok = need(f.psc_cls, "__OnSystemFinished__Delegate", f.finished, "DelegateProperty") && f.finished.elem_size == 12 && ok;
  ok = need(f.psc_cls, "OldPosition", f.old_pos, "StructProperty") && f.old_pos.elem_size == 12 && ok;
  ok = need(f.psc_cls, "PartSysVelocity", f.velocity, "StructProperty") && f.velocity.elem_size == 12 && ok;
  ok = need_bool(prim_cls, "AbsoluteTranslation", f.abs_loc, f.abs_loc_mask) && ok;
  ok = need_bool(prim_cls, "AbsoluteRotation", f.abs_rot, f.abs_rot_mask) && ok;
  ok = need_bool(f.psc_cls, "bIsActive", f.active, f.active_mask) && ok;
  ok = need(f.psys_cls, "Emitters", f.emitters, "ArrayProperty") && ok;
  ok = need(emitter_cls, "LODLevels", f.lod_levels, "ArrayProperty") && ok;
  ok = need(lod_cls, "RequiredModule", f.required, "ObjectProperty") && ok;
  ok = need(req_cls, "EmitterLoops", f.loops, "IntProperty") && ok;
  const bool calls = f.world_cls && f.pool_cls && f.psc_cls && f.psys_cls && callable(f.get_pooled) &&
                     callable(f.set_translation) && callable(f.set_rotation) && callable(f.attach) &&
                     callable(f.set_active) && callable(f.deactivate) && f.finished_name > 0;
  f.ok = ok && calls;
  if (!f.ok)
    LOG_WARN("Puppet: the game's effect pool cannot be used (missing: %s%s); no muzzle flash on the other player",
             missing.empty() ? "" : missing.c_str(), calls ? "" : (missing.empty() ? "functions" : ", functions"));
}

// The head's look (see HeadLook). The bools that decide how a primitive is lit and shadowed in
// this build (it has no light environments and no lighting channels; scriptdb 2026-12-15).
void ResolveHeadLook() {
  r.set_material = call::Describe("Engine.MeshComponent.SetMaterial");
  r.shadow_parent = call::Describe("Engine.PrimitiveComponent.SetShadowParent");
  r.force_update = call::Describe("Engine.ActorComponent.ForceUpdate");
  for (const call::Function** f : {&r.set_material, &r.shadow_parent, &r.force_update})
    if (*f && ((*f)->native_index != 0 || (*f)->params.empty())) *f = nullptr;
  if (const uintptr_t mesh_comp = obj::FindByPath("Engine.MeshComponent", "Class"))
    if (!ue::reflection::FindProp(mesh_comp, "Materials", r.mesh_materials) || r.mesh_materials.type != "ArrayProperty")
      r.mesh_materials = Prop{};
  r.material_cls = obj::FindByPath("Engine.MaterialInterface", "Class");
  static constexpr const char* kLightBits[] = {
      "CastShadow", "bCastDynamicShadow", "bSelfShadowOnly", "bUsePrecomputedShadows", "bForceDirectLightMap",
      "bForceLightVolumeLighting", "bForceFallbackCubeMapSpecularProbe", "bAdjustCubeMapSpecularFromBakedLights",
      "bBlendBetweenCubeMapProbes", "AllowPerObjectShadowsAfterWholeSceneRadius", "bAcceptsStaticDecals",
      "bAcceptsDynamicDecals"};
  r.light_bits.clear();
  for (const char* name : kLightBits) {
    Resolved::LightBit b{name, {}, 0};
    if (r.primitive && BoolProp(r.primitive, name, b.prop, b.mask)) r.light_bits.push_back(b);
  }
  LOG_INFO("Puppet: head look: %zu lighting settings, SetMaterial %s, SetShadowParent %s, ForceUpdate %s",
           r.light_bits.size(), r.set_material ? "yes" : "no", r.shadow_parent ? "yes" : "no",
           r.force_update ? "yes" : "no");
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
    ue::reflection::FindProp(sock, "SocketName", r.sock_name);
  }
  if (const uintptr_t comp_cls = obj::FindByPath("Engine.SkeletalMeshComponent", "Class"))
    ue::reflection::FindProp(comp_cls, "SkeletalMesh", r.comp_mesh);
  if (const uintptr_t mesh_cls = obj::FindByPath("Engine.SkeletalMesh", "Class"))
    ue::reflection::FindProp(mesh_cls, "Sockets", r.mesh_sockets);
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
  r.comp_hidden = call::Describe("Engine.PrimitiveComponent.SetHidden");
  if (r.comp_hidden && (r.comp_hidden->native_index != 0 || r.comp_hidden->params.empty())) r.comp_hidden = nullptr;
  if (!r.primitive || !BoolProp(r.primitive, "HiddenGame", r.hidden_game, r.hidden_game_mask)) r.hidden_game_mask = 0;
  ResolveHeadLook();
  r.no_collision = NoCollisionType();
  if (actor_cls) ue::reflection::FindProp(actor_cls, "AllComponents", r.components);
  ResolveAnim();
  ResolveFlash();
  r.ok = props && actor_cls && r.spawn && r.set_mesh && r.set_loc && r.set_rot && r.get_local &&
         r.get_floating && r.get_world && r.get_floating_rot;
  if (!actor_cls || !BoolProp(actor_cls, "bHidden", r.hidden_prop, r.hidden_mask)) r.hidden_mask = 0;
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
  for (const ActorRef* part : {&p.gear.gun, &p.head, &p.body}) {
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
    std::snprintf(buf, sizeof(buf), "%s x%.2f at %.0f u/s", GaitName(current.anim.gait),
                  current.anim.rate, std::hypot(current.anim.vel[0], current.anim.vel[1]));
    g_status.anim = buf;
  }
  g_status.gear = alive ? current.gear.note : std::string();
  // 0.14.0: the skyline clip shown ("" = none: the gait).
  g_status.ride.clear();
  if (alive && current.anim.node && IsHeld(current.anim.gait)) {
    const Anim& a = current.anim;
    char buf[96];
    if (a.gait == kPoseBase + static_cast<int>(rails::Ride::Ride))
      std::snprintf(buf, sizeof(buf), "%s, frame %d of %d (turning %.0f deg/s)", GaitName(a.gait), a.ride_frame + 1,
                    rails::RideAnim::kLeanFrames, a.ride.TurnRate());
    else
      std::snprintf(buf, sizeof(buf), "%s", GaitName(a.gait));
    g_status.ride = buf;
  }
}

// Game thread: forget the puppet (after expiring it, or when the engine destroyed it).
void Drop(const std::string& why) {
  current = {};
  ++g_walk_gen;
  g_track.Clear();
  g_rail.Clear();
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

// The mesh component of one of our parts (the animated body's, or a plain mesh actor's): 0 if
// it is not there, or is not that actor's own.
uintptr_t MeshCompOf(const ActorRef& part) {
  if (!part.ptr) return 0;
  const Prop& prop = r.anim_cls && part.cls == r.anim_cls ? r.anim_comp : r.comp;
  if (prop.offset <= 0) return 0;
  const uintptr_t comp = ue::RPtr(part.ptr + static_cast<uintptr_t>(prop.offset));
  return obj::IsValid(comp) && obj::OuterOf(comp) == part.ptr ? comp : 0;
}
uintptr_t BodyComp(const Puppet& p) { return MeshCompOf(p.body); }

// Where a socket of `comp` is now, in world space: the socket's bone in its current (animated)
// pose, then the socket's relative transform. Called right after the body was placed, so the
// bone reflects the new placement (and the pose of the last animation update).
bool SocketWorldOn(uintptr_t comp, const HeadFit& fit, Vec& out, Rot& out_rot) {
  if (!comp || !obj::IsValid(comp)) return false;
  Vec bone_at{};
  float quat[4] = {};
  call::Params bl(*r.bone_loc), bq(*r.bone_quat);  // Space 0 (the default) = world
  if (!bl.SetAt(0, fit.bone) || !call::Invoke(comp, bl) || !bl.Get("ReturnValue", bone_at) ||
      !bq.SetAt(0, fit.bone) || !call::Invoke(comp, bq) || !bq.Get("ReturnValue", quat))
    return false;
  const double norm = quat[0] * quat[0] + quat[1] * quat[1] + quat[2] * quat[2] + quat[3] * quat[3];
  if (!(norm > 0.98 && norm < 1.02)) return false;
  const M3 b = FromQuat(quat);
  const Vec& l = fit.rel_loc;
  out = {static_cast<float>(bone_at.x + l.x * b.m[0][0] + l.y * b.m[1][0] + l.z * b.m[2][0]),
         static_cast<float>(bone_at.y + l.x * b.m[0][1] + l.y * b.m[1][1] + l.z * b.m[2][1]),
         static_cast<float>(bone_at.z + l.x * b.m[0][2] + l.y * b.m[1][2] + l.z * b.m[2][2])};
  out_rot = ToRot(Mul(FromRot(fit.rel_rot), b));
  return true;
}

bool SocketsUsable() {
  return r.get_socket && r.bone_loc && r.bone_quat && r.sock_bone.offset >= 0 && r.sock_loc.offset >= 0 &&
         r.sock_rot.offset >= 0 && r.get_socket->native_index == 0 && r.bone_loc->native_index == 0 &&
         r.bone_quat->native_index == 0;
}

// Reads a socket of `comp`'s mesh by name: its bone and relative transform.
bool ReadSocket(uintptr_t comp, const int32_t name[2], HeadFit& fit) {
  if (!SocketsUsable() || !comp || name[0] <= 0) return false;
  const int32_t socket_name[2] = {name[0], name[1]};
  uintptr_t socket = 0;
  call::Params gs(*r.get_socket);
  return gs.SetAt(0, socket_name) && call::Invoke(comp, gs) && gs.Get("ReturnValue", socket) &&
         obj::IsValid(socket) &&
         core::SafeRead(socket + static_cast<uintptr_t>(r.sock_bone.offset), fit.bone) &&
         core::SafeRead(socket + static_cast<uintptr_t>(r.sock_loc.offset), fit.rel_loc) &&
         core::SafeRead(socket + static_cast<uintptr_t>(r.sock_rot.offset), fit.rel_rot);
}

// After `fit`'s bone and relative transform were read: checks that the skeleton has a pose
// there (between `lo` and `hi` units above the body's origin) and stores the socket in the
// body's own frame as the fallback. False while there is no usable pose yet.
bool FinishFit(const Puppet& p, HeadFit& fit, float lo, float hi, float& up) {
  Vec world{};
  Rot rot{};
  if (!SocketWorldOn(BodyComp(p), fit, world, rot)) return false;
  // The socket is in world space, so the body's origin is taken in world space too (its
  // floating location is in its section's frame, which can be up to a deck's travel away).
  const Vec at = GetVia<Vec>(r.get_world, p.body.ptr);
  const Rot facing = GetVia<Rot>(r.get_floating_rot, p.body.ptr);
  up = world.z - at.z;
  if (!(up > lo && up < hi) || !(std::hypot(world.x - at.x, world.y - at.y) < 300.f)) return false;  // no pose yet
  fit.offset = Turn({world.x - at.x, world.y - at.y, world.z - at.z}, -facing.yaw);
  rot.yaw = (rot.yaw - facing.yaw) & 0xFFFF;
  fit.rot = rot;
  fit.ready = true;
  return true;
}

// Reads the body mesh's head socket (bone + relative transform) and checks that the skeleton
// has a pose. The game attaches its head meshes to that socket; a head mesh actor of ours has
// no such link (Actor.SetBase is a numbered native), so Move() puts the head there itself,
// every time, from the bone's current pose. All through script functions and reflected
// fields. False while the skeleton has no usable pose yet.
bool FitHead(Puppet& p) {
  if (!SocketsUsable() || r.head_socket < 0) return false;
  const int32_t socket_name[2] = {r.head_socket, 0};
  float up = 0;
  if (!ReadSocket(BodyComp(p), socket_name, p.fit) || !FinishFit(p, p.fit, 60.f, 400.f, up)) return false;
  LOG_INFO("Puppet: head socket %s is %.1f units up (offset %.1f %.1f %.1f, rotation %d %d %d)",
           kHeadSocket, up, p.fit.offset.x, p.fit.offset.y, p.fit.offset.z, p.fit.rot.pitch, p.fit.rot.yaw,
           p.fit.rot.roll);
  return true;
}

// Puts one attached part (the head, the gun) where its socket on the body is now, in world
// space (section 0), read after the body was placed, so it stays on the body wherever the
// section is right now. Before the socket is known the part sits at the body's origin.
// `where`/`facing`: set if the part was put at the socket's own place (else left alone). A
// hidden body need not have a fresh pose, so its parts go by the stored offset.
bool PlacePart(const Puppet& p, const ActorRef& part, const HeadFit& fit, Vec feet, int32_t yaw, int section,
               Vec* where = nullptr, Rot* facing = nullptr) {
  if (!fit.ready) return Place(part.ptr, feet, {0, yaw & 0xFFFF, 0}, section);
  Vec at{};
  Rot rot{};
  if (!p.hidden && SocketWorldOn(BodyComp(p), fit, at, rot)) {
    if (!Place(part.ptr, at, rot)) return false;
    if (where) *where = at;
    if (facing) *facing = rot;
    return true;
  }
  const Vec off = Turn(fit.offset, yaw);
  return Place(part.ptr, {feet.x + off.x, feet.y + off.y, feet.z + off.z},
               {fit.rot.pitch, (fit.rot.yaw + yaw) & 0xFFFF, fit.rot.roll}, section);
}

// Moves the whole puppet: `feet` is the body's origin in floating section `section`, `yaw`
// where it faces. The head and the gun follow their sockets on the body.
bool Move(Puppet& p, Vec feet, int32_t yaw, int section = 0) {
  if (!Alive(p) || !Place(p.body.ptr, feet, {0, yaw & 0xFFFF, 0}, section)) return false;
  p.feet = feet;
  p.section = section;
  p.yaw = yaw & 0xFFFF;
  const bool ok = !p.head.ptr || PlacePart(p, p.head, p.fit, feet, yaw, section);
  // The gun is an extra: if it cannot be placed, the puppet still moved.
  GearState& g = p.gear;
  if (g.gun.ptr && Same(g.gun)) {
    g.placed = false;
    Vec at{NAN, 0, 0};
    Rot rot{};
    if (PlacePart(p, g.gun, g.hand, feet, yaw, section, &at, &rot) && !std::isnan(at.x)) {
      g.at = at;
      g.rot = rot;
      g.placed = true;
    }
  }
  return ok;
}

// Logged once per object and kind.
bool FirstTime(uintptr_t what, int kind) {
  static std::vector<std::pair<uintptr_t, int>> told;
  if (std::find(told.begin(), told.end(), std::make_pair(what, kind)) != told.end()) return false;
  if (told.size() > 64) told.clear();
  told.emplace_back(what, kind);
  return true;
}

bool HidePart(const ActorRef& part, bool hidden) {
  call::Params h(*r.set_hidden);
  if (!Same(part) || !h.SetAt(0, static_cast<uint32_t>(hidden ? 1 : 0)) || !call::Invoke(part.ptr, h)) return false;
  // 0.11.1: read Actor.bHidden back. Seen 2026-12-14 (external read): the body's bit flipped,
  // the head's (a SkeletalMeshActorSpawnable; the body is an XReactiveSkeletalMeshActor, whose
  // XReactiveActor has its own SetHidden) stayed as it was.
  uint32_t flags = 0;
  const bool actor_bit_wrong = r.hidden_mask &&
                               core::SafeRead(part.ptr + static_cast<uintptr_t>(r.hidden_prop.offset), flags) &&
                               ((flags & r.hidden_mask) != 0) != hidden;
  if (actor_bit_wrong && FirstTime(part.ptr, 0))
    LOG_WARN("Puppet: SetHidden(%d) on %s ran, but its bHidden still reads %d (flags 0x%08X)%s", hidden ? 1 : 0,
             obj::NameOf(part.ptr).c_str(), hidden ? 0 : 1, flags,
             r.comp_hidden ? "; its mesh component is hidden by itself too" : "");
  // 0.13.0: the mesh component is hidden (and shown) by itself as well, on every part, the same
  // way both ways. What is drawn is the component; this does not depend on the actor's bit.
  if (const uintptr_t comp = MeshCompOf(part); comp && r.comp_hidden) {
    call::Params c(*r.comp_hidden);
    if (!c.SetAt(0, static_cast<uint32_t>(hidden ? 1 : 0)) || !call::Invoke(comp, c)) {
      if (FirstTime(part.ptr, 1)) LOG_WARN("Puppet: PrimitiveComponent.SetHidden on %s failed", obj::NameOf(comp).c_str());
    } else if (uint32_t bits = 0; r.hidden_game_mask &&
                                  core::SafeRead(comp + static_cast<uintptr_t>(r.hidden_game.offset), bits) &&
                                  ((bits & r.hidden_game_mask) != 0) != hidden && FirstTime(part.ptr, 2)) {
      LOG_WARN("Puppet: PrimitiveComponent.SetHidden(%d) on %s ran, but HiddenGame reads %d", hidden ? 1 : 0,
               obj::NameOf(comp).c_str(), hidden ? 0 : 1);
    }
  }
  return true;
}

// ---- the head's look (0.13.0) ----------------------------------------------------------------
// The stand-in's face looked like a pale mask in the arena light (2026-12-14): the head is a plain
// SkeletalMeshActorSpawnable with that class's default lighting settings, the body a copy of the
// game's animated crowd figure. So the head takes the body's lighting and shadow settings, the
// body as its shadow parent, and the materials of the game's own head attachment for this head
// (DLCA_Arc_XActorAttachments.DLCA_MaleHead_Toasty, XActorAttachment.Materials) where that
// archetype is loaded. Everything is logged; [Puppet] HeadLook=0 turns it off.
constexpr const char* kHeadAttachment = "DLCA_Arc_XActorAttachments.DLCA_MaleHead_Toasty";
std::atomic<bool> g_head_look{true};

std::string MaterialList(uintptr_t holder, const Prop& arr_prop) {
  ue::TArrayRaw arr{};
  if (arr_prop.offset <= 0 || !core::SafeRead(holder + static_cast<uintptr_t>(arr_prop.offset), arr) || arr.num > 32 ||
      arr.max < arr.num || (arr.num && !arr.data))
    return "(not readable)";
  std::string out;
  for (uint32_t i = 0; i < arr.num; ++i) {
    const uintptr_t m = ue::RPtr(arr.data + i * 4);
    out += (i ? ", " : "") + (m && obj::IsValid(m) ? obj::PathOf(m) : std::string("None"));
  }
  return out.empty() ? "(none)" : out;
}

void HeadLook(Puppet& p) {
  if (!g_head_look || !p.head.ptr) return;
  const uintptr_t head = MeshCompOf(p.head), body = BodyComp(p);
  if (!head || !body) return;
  core::crash::last = "puppet.head_look";
  // 1. Lighting and shadow settings, bit by bit, from the body's component.
  std::string copied;
  for (const auto& b : r.light_bits) {
    uint32_t from = 0, to = 0;
    const uintptr_t at = head + static_cast<uintptr_t>(b.prop.offset);
    if (!core::SafeRead(body + static_cast<uintptr_t>(b.prop.offset), from) || !core::SafeRead(at, to)) continue;
    const bool want = (from & b.mask) != 0;
    if (((to & b.mask) != 0) == want) continue;
    if (core::SafeWrite(at, want ? (to | b.mask) : (to & ~b.mask)))
      copied += std::string(copied.empty() ? "" : ", ") + b.name + "=" + (want ? "1" : "0");
  }
  // 2. The body casts the head's shadow with its own (one shadow, not two).
  bool shadow = false;
  if (r.shadow_parent) {
    call::Params sp(*r.shadow_parent);
    shadow = sp.SetAt(0, static_cast<uint32_t>(body)) && call::Invoke(head, sp);
  }
  // 3. The head attachment's materials, slot by slot (empty slots keep the mesh's own).
  const std::string before = MaterialList(head, r.mesh_materials);
  int set = 0;
  std::string from_att = "not loaded here";
  if (const uintptr_t att = obj::FindByPath(kHeadAttachment); att && r.set_material && r.material_cls) {
    Prop att_materials;
    ue::TArrayRaw arr{};
    if (ue::reflection::FindProp(obj::ClassOf(att), "Materials", att_materials) && att_materials.type == "ArrayProperty" &&
        core::SafeRead(att + static_cast<uintptr_t>(att_materials.offset), arr) && arr.num <= 16 && arr.max >= arr.num &&
        (!arr.num || arr.data)) {
      from_att = MaterialList(att, att_materials);
      for (uint32_t i = 0; i < arr.num; ++i) {
        const uintptr_t m = ue::RPtr(arr.data + i * 4);
        if (!m || !obj::IsValid(m) || !ue::reflection::IsA(obj::ClassOf(m), r.material_cls)) continue;
        call::Params sm(*r.set_material);
        if (sm.Set("ElementIndex", static_cast<int32_t>(i)) && sm.Set("Material", static_cast<uint32_t>(m)) &&
            call::Invoke(head, sm))
          ++set;
      }
    } else {
      from_att = "its Materials cannot be read";
    }
  }
  // Bits written directly take effect when the component is attached again.
  bool updated = false;
  if (!copied.empty() && r.force_update) {
    call::Params fu(*r.force_update);
    updated = fu.SetAt(0, 0u) && call::Invoke(head, fu);
  }
  LOG_INFO("Puppet: head look: lighting from the body [%s]%s, shadow parent %s, %d material(s) from %s [%s]; head "
           "materials before [%s], after [%s]; body materials [%s]",
           copied.empty() ? "all the same already" : copied.c_str(), updated ? " (component updated)" : "",
           shadow ? "set" : "not set", set, kHeadAttachment, from_att.c_str(), before.c_str(),
           MaterialList(head, r.mesh_materials).c_str(), MaterialList(body, r.mesh_materials).c_str());
}

// Actor.SetHidden on every part. A hidden puppet keeps its meshes and clips loaded: they are
// part of the hub, and once nothing uses them the game unloads them when the hub streams out
// for an arena ("mesh not loaded in this map", two-PC run 2026-12-12).
bool SetHidden(Puppet& p, bool hidden) {
  if (!CanHide()) return false;
  bool ok = true;
  for (const ActorRef* part : {&p.body, &p.head}) {
    if (!part->ptr) continue;
    if (HidePart(*part, hidden)) continue;
    ok = false;
    LOG_WARN("Puppet: SetHidden(%d) on the %s failed (%s)", hidden ? 1 : 0, part == &p.body ? "body" : "head",
             Same(*part) ? "the call failed" : "the actor is gone");
  }
  // The gun stays hidden until it is in the hand; a failure here is its own (ShowGear drops a
  // gun that is gone).
  if (p.gear.gun.ptr && (hidden || p.gear.hand.ready)) HidePart(p.gear.gun, hidden);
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
bool SetClipOn(Anim& a, int32_t name, float rate, bool keep_phase);
bool SetGait(Anim& a, int gait, float rate) {
  if (!SetClipOn(a, g_clip_name[gait], rate, a.gait > kIdle && a.gait < kGaits && gait > kIdle)) return false;
  a.gait = gait;
  a.rate = rate;
  return true;
}
// Plays clip `name` (an FName index; it must be in the component's AnimSets) in a loop.
bool SetClipOn(Anim& a, int32_t name, float rate, bool keep_phase) {
  if (!obj::IsValid(a.node)) return false;
  float phase = 0;
  if (keep_phase) {
    float t = 0;
    const float len = SeqLength(a.node);
    if (len > 0 && core::SafeRead(a.node + static_cast<uintptr_t>(r.node_time.offset), t))
      phase = std::fmod(std::max(t, 0.f) / len, 1.f);
  }
  const int32_t clip[2] = {name, 0};
  call::Params sa(*r.set_anim);
  if (!sa.Set("Sequence", clip) || !call::Invoke(a.node, sa)) return false;
  const float len = SeqLength(a.node);
  if (len <= 0) return false;  // the clip is not in the component's AnimSets
  call::Params pa(*r.play_anim);
  if (!pa.Set("bLoop", 1u) || !pa.Set("InRate", rate) || !pa.Set("StartTime", phase * len) ||
      !call::Invoke(a.node, pa)) return false;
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
  a.loco_slot = slot;
  a.loco_base = a.loco_now = loco_set;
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
  if (a.prev_ms && planted == a.planted && dt > 0.f && dt < 0.1f && a.gait > kIdle && a.gait < kGaits && a.rate > 0.f &&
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

bool EnsureSet(Puppet& p, uintptr_t set);

// 0.14.0: the clips rails::RideAnim may pick now: resolved here and allowed by [Puppet] RailClips.
uint32_t RideMask() {
  uint32_t mask = 0;
  const bool skyline = obj::IsValid(g_ride_set.load());
  for (int i = 1; i < kRides; ++i) {
    const auto ride = static_cast<rails::Ride>(i);  // not `r`: that is the global resolved-names struct
    if (g_ride_clip[i].load() > 0 && (skyline || InLocoSet(ride))) mask |= rails::RideBit(ride);
  }
  return g_rail_clips ? mask : (mask & rails::kRideClips013);
}

// 0.11.0/0.14.0: a skyline clip on the body instead of a gait (game/rails.h RideAnim): a loop
// (hang idle, the two falls), a one-shot from its start (latch, dismount; its real length goes
// back to RideAnim), or one held frame of the lean strip (InRate 0 at that frame's time, the way
// PlayAim holds the aim pose). False if it is not shown: not resolved or no slot now (tried again
// next frame), or it did not play on this body (marked bad in RideAnim: never tried again).
bool ShowRide(Puppet& p, const rails::RideOut& o) {
  Anim& a = p.anim;
  const int want = kPoseBase + static_cast<int>(o.clip);
  const bool lean = o.clip == rails::Ride::Ride;
  if (a.gait == want && !o.start && (!lean || o.frame == a.ride_frame)) return true;
  const int32_t clip = g_ride_clip[static_cast<int>(o.clip)].load();
  const uintptr_t set = InLocoSet(o.clip) ? 0 : g_ride_set.load();
  if (clip <= 0 || (set && !obj::IsValid(set)) || (!set && !InLocoSet(o.clip)) || !obj::IsValid(a.node)) return false;
  // The fall clip is only in the plain walking set: while the walking slot still holds the armed
  // set (the swap back failed or has not happened), not now, and NOT marked bad (it would never
  // be tried again on this stand-in).
  if (InLocoSet(o.clip) && a.armed) return false;
  p.gear.clip = 0;  // a held pose ends any one-shot action clip
  if (set && !EnsureSet(p, set)) return false;  // no slot now: try again next frame
  core::crash::last = "puppet.pose";
  bool ok = false;
  float len = 0;
  if (!rails::IsOneShot(o.clip) && !lean) {
    ok = SetClipOn(a, clip, 1.f, false);
  } else {
    const int32_t name[2] = {clip, 0};
    call::Params sa(*r.set_anim);
    if (sa.Set("Sequence", name) && call::Invoke(a.node, sa)) {
      a.gait = -1;  // whatever happens next, the node no longer plays its gait clip
      len = SeqLength(a.node);
      float at = 0, rate = 1.f;
      if (lean) {
        rate = 0.f;
        at = std::clamp(len * static_cast<float>(o.frame) / static_cast<float>(rails::RideAnim::kLeanFrames - 1), 0.f,
                        std::max(len - 0.001f, 0.f));
      }
      call::Params pa(*r.play_anim);
      ok = len > 0 && pa.Set("bLoop", 0u) && pa.Set("InRate", rate) && pa.Set("StartTime", at) && call::Invoke(a.node, pa);
    }
  }
  if (!ok) {
    a.ride.Fail(o.clip);
    a.gait = -1;  // whatever the node plays now, a gait or another clip goes back on
    LOG_WARN("Puppet: the skyline clip %s (%s) did not play on the body; not tried again on this stand-in",
             kRideClipNames[static_cast<int>(o.clip)], rails::RideName(o.clip));
    return false;
  }
  if (rails::IsOneShot(o.clip)) a.ride.SetLength(o.clip, static_cast<uint32_t>(len * 1000.f));
  a.gait = want;
  a.rate = lean ? 0.f : 1.f;
  a.ride_frame = lean ? o.frame : -1;
  Publish();
  return true;
}

// ---- the armed pose (0.13.0) -------------------------------------------------------------------
// Up to 0.12.x the stand-in walked and stood with the unarmed set, so a gun in its right hand
// hung at the hip, its flash near the floor. Now, while a gun is in its hand, the slot of the
// body's AnimSets that holds the unarmed walking set holds the game's armed one instead. That
// set (GenMale_MG_Locomotion_AnimSet: its soldiers' rifle carry) has the same four clip names
// and ground speeds (210 / 700 / 1050 units/s, recon p1d_clips) and the same rig (checked again
// by side::BodyClipUsable), and is loaded in all four arenas, not in the hub (there the stand-in
// keeps the unarmed set). One set for every gun: the game has no armed walk/run for one-handers
// (GenMale_PI_Locomotion_AnimSet has an idle and one run only). A shot shows an aim pose (see
// PlayAim). [Puppet] ArmedPose=0 turns both off.
bool WantArmed(const Puppet& p, rails::Pose pose) {
  const GearState& g = p.gear;
  return g_armed_pose && !p.anim.armed_bad && pose == rails::Pose::Ground && !p.hidden && g.gun.ptr && g.placed &&
         g.hand.ready && g_armed_set.load() != 0;
}

bool SwapWalkSet(Puppet& p, bool armed) {
  Anim& a = p.anim;
  const uintptr_t to = armed ? g_armed_set.load() : a.loco_base;
  ue::TArrayRaw sets{};
  uintptr_t in_slot = 0;
  const auto give_up = [&](const char* why) {
    a.armed_bad = true;
    LOG_WARN("Puppet: armed pose off for this stand-in: %s", why);
    return false;
  };
  if (!a.node || !a.comp || !obj::IsValid(a.comp) || a.loco_slot < 0 || !obj::IsValid(to)) return false;
  if (!core::SafeRead(a.comp + static_cast<uintptr_t>(r.anim_sets.offset), sets) || !sets.data ||
      a.loco_slot >= static_cast<int>(sets.num) || sets.num > 16 || sets.max < sets.num ||
      !core::SafeRead(sets.data + static_cast<uint32_t>(a.loco_slot) * 4, in_slot))
    return give_up("the body's AnimSets cannot be read");
  if (in_slot != a.loco_now) return give_up("the walking set's slot holds something else now");
  core::crash::last = "puppet.armed";
  if (!core::SafeWrite(sets.data + static_cast<uint32_t>(a.loco_slot) * 4, to)) return give_up("the slot cannot be written");
  a.loco_now = to;
  const int gait = a.gait >= kIdle && a.gait < kGaits ? a.gait : kIdle;
  if (!SetGait(a, gait, a.gait == gait ? a.rate : 1.f)) {
    // Not playable after all: the plain set goes back, and stays.
    core::SafeWrite(sets.data + static_cast<uint32_t>(a.loco_slot) * 4, a.loco_base);
    a.loco_now = a.loco_base;
    a.armed = false;
    SetGait(a, kIdle, 1.f);
    return give_up("its clips did not play on the body");
  }
  a.armed = armed;
  LOG_INFO("Puppet: %s (%s in AnimSets slot %d)", armed ? "gun in the hand: armed walking set" : "unarmed walking set again",
           obj::NameOf(to).c_str(), a.loco_slot);
  Publish();
  return true;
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
  // 0.11.0: on a skyline or a hook, or in the air, the other player's body holds a pose.
  const rails::Pose pose = p.net ? a.pose_filter.Step(g_remote_move, now) : rails::Pose::Ground;
  if (pose != a.pose) {
    a.pose = pose;
    LOG_INFO("Puppet: the other player is %s", rails::PoseName(pose));
  }
  // 0.14.0: which skyline clip (latch, hang idle, lean, dismount, falls; game/rails.h RideAnim).
  rails::RideOut ride;
  rails::RideIn in;
  if (p.net) {
    a.ride.SetAvailable(RideMask());
    a.ride.SetLean(g_ride_lean);
    a.ride.SetLeanRange(g_ride_lean_step, g_ride_lean_max);
    in.pose = pose;
    const int drop = g_drop_physics.load();
    in.drop = drop >= 0 && g_remote_physics == drop;
    in.hook = (g_remote_move & net::proto::kMoveHook) != 0;
    in.rail_speed = g_remote_rail_speed;
    in.vel[0] = a.vel[0];
    in.vel[1] = a.vel[1];
    in.now = now;
    ride = a.ride.Step(in);
  }
  // 0.13.0: a gun in the hand walks and stands with the armed walking set (not under a held
  // pose: the fall clip is in the plain walking set, and a swap would restart the gait clip).
  // A one-shot gear clip (the aim pose after a shot, a reload) normally holds the swap off, but
  // not for a skyline clip, which ends that gear clip anyway (ShowRide): the armed set has no
  // fall clip (recon sets_data: GenMale_MG/PI_Locomotion_AnimSet lack
  // Falling_Controlled_Base_untitled), so a jump right after a shot would otherwise find the
  // armed set in the walking slot.
  if (const bool want = WantArmed(p, pose) && ride.clip == rails::Ride::None;
      want != a.armed && (!p.gear.clip || ride.clip != rails::Ride::None))
    SwapWalkSet(p, want);
  // A clip that fails is marked bad in RideAnim; ask again (each try leaves one clip less).
  bool held = false;
  for (int tries = 0; tries < kRides && ride.clip != rails::Ride::None; ++tries) {
    held = ShowRide(p, ride);
    if (held) break;
    if (a.ride.Usable(ride.clip)) break;  // not now (no slot, not resolved yet): the gait this frame
    ride = a.ride.Step(in);
  }
  if (const rails::Ride shown = held ? ride.clip : rails::Ride::None; shown != a.ride_logged) {
    LOG_INFO("Puppet: skyline clip: %s", rails::RideName(shown));
    a.ride_logged = shown;
    Publish();
  }
  if (held) return;
  // A one-shot action clip plays to its end; only a swing keeps playing while the body moves.
  if (GearState& g = p.gear; g.clip) {
    const bool soft = g.clip != static_cast<int>(actions::Doing::Melee);
    if (now - g.clip_start < g.clip_ms && !(soft && gait != kIdle)) return;
    g.clip = 0;
    a.gait = -1;  // back to the gait clip, below
  }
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

// --- What the other player holds and does (game thread) ---

void SetGearNote(Puppet& p, const std::string& note) {
  if (p.gear.note == note) return;
  p.gear.note = note;
  LOG_INFO("Puppet: gear: %s", note.c_str());
  Publish();
}

void DropGun(Puppet& p) {
  GearState& g = p.gear;
  if (Same(g.gun) && !core::SafeWrite(g.gun.ptr + static_cast<uintptr_t>(r.lifespan.offset), 0.001f))
    LOG_ERROR("Puppet: LifeSpan write failed (gun)");
  g.gun = {};
  g.hand = {};
  g.muzzle = {};
  g.placed = false;
}

// The sockets of the body's mesh, logged once per run of the game: what a gun could be held by.
void LogBodySockets(uintptr_t comp) {
  static bool logged = false;
  if (logged || r.comp_mesh.offset < 0 || r.mesh_sockets.offset < 0 || r.sock_name.offset < 0) return;
  logged = true;
  const uintptr_t mesh = ue::RPtr(comp + static_cast<uintptr_t>(r.comp_mesh.offset));
  ue::TArrayRaw list{};
  if (!obj::IsValid(mesh) || !core::SafeRead(mesh + static_cast<uintptr_t>(r.mesh_sockets.offset), list) ||
      !list.data || list.num > 256 || list.max < list.num)
    return;
  std::string all;
  for (uint32_t i = 0; i < list.num; ++i) {
    const uintptr_t socket = ue::RPtr(list.data + i * 4);
    if (!obj::IsValid(socket)) continue;
    all += (all.empty() ? "" : ", ") +
           ue::names::Get(ue::RI32(socket + static_cast<uintptr_t>(r.sock_name.offset))) + "@" +
           ue::names::Get(ue::RI32(socket + static_cast<uintptr_t>(r.sock_bone.offset)));
  }
  LOG_INFO("Puppet: the body mesh %s has %u sockets (name@bone): %s", obj::PathOf(mesh).c_str(), list.num,
           all.c_str());
}

// Where the gun goes on the body: the socket the game's own third-person model of the weapon
// names; else a socket of the body's mesh on the right hand bone; else that bone itself.
// False while the skeleton has no pose yet (retried), or for good after 120 tries.
bool FitHand(Puppet& p) {
  GearState& g = p.gear;
  const uintptr_t comp = BodyComp(p);
  if (!SocketsUsable() || !comp) return false;
  LogBodySockets(comp);
  const int32_t hand_bone = g_hand_name;
  const char* how = "the weapon's own socket";
  HeadFit fit;
  if (!ReadSocket(comp, g.info.socket, fit)) {
    bool found = false;
    const uintptr_t mesh = r.comp_mesh.offset >= 0 ? ue::RPtr(comp + static_cast<uintptr_t>(r.comp_mesh.offset)) : 0;
    ue::TArrayRaw list{};
    if (hand_bone > 0 && r.mesh_sockets.offset >= 0 && obj::IsValid(mesh) &&
        core::SafeRead(mesh + static_cast<uintptr_t>(r.mesh_sockets.offset), list) && list.data && list.num <= 256 &&
        list.max >= list.num) {
      for (uint32_t i = 0; i < list.num && !found; ++i) {
        const uintptr_t socket = ue::RPtr(list.data + i * 4);
        if (!obj::IsValid(socket) || ue::RI32(socket + static_cast<uintptr_t>(r.sock_bone.offset)) != hand_bone) continue;
        found = core::SafeRead(socket + static_cast<uintptr_t>(r.sock_bone.offset), fit.bone) &&
                core::SafeRead(socket + static_cast<uintptr_t>(r.sock_loc.offset), fit.rel_loc) &&
                core::SafeRead(socket + static_cast<uintptr_t>(r.sock_rot.offset), fit.rel_rot);
      }
    }
    how = "a socket on the right hand bone";
    if (!found) {
      if (hand_bone <= 0) return false;
      fit = {};
      fit.bone[0] = hand_bone;  // the bone itself
      how = "the right hand bone";
    }
  }
  float up = 0;
  if (!FinishFit(p, fit, 10.f, 400.f, up)) return false;
  fit.tries = g.hand.tries;
  g.hand = fit;
  LOG_INFO("Puppet: gun held by %s (%s, bone %s), %.1f units up (offset %.1f %.1f %.1f)", how,
           ue::names::Get(g.info.socket[0]).c_str(), ue::names::Get(fit.bone[0]).c_str(), up, fit.offset.x,
           fit.offset.y, fit.offset.z);
  return true;
}

bool SpawnGun(Puppet& p) {
  GearState& g = p.gear;
  core::crash::last = "puppet.gun";
  ActorRef gun;
  if (!SpawnPart(p.body.ptr, g.info.mesh, 0, p.feet, {0, p.yaw, 0}, p.section, gun)) {
    if (Same(gun)) core::SafeWrite(gun.ptr + static_cast<uintptr_t>(r.lifespan.offset), 0.001f);
    return false;
  }
  // Out of sight until it is in the hand (a part without its socket sits at the body's feet).
  if (!HidePart(gun, true)) {
    core::SafeWrite(gun.ptr + static_cast<uintptr_t>(r.lifespan.offset), 0.001f);
    return false;
  }
  g.gun = gun;
  g.hand = {};
  g.muzzle = {};
  g.placed = false;
  // Its own muzzle socket, for the flash (read now, used with a distance check).
  const uintptr_t comp = ue::RPtr(gun.ptr + static_cast<uintptr_t>(r.comp.offset));
  if (g.info.muzzle[0] > 0 && obj::IsValid(comp) && obj::OuterOf(comp) == gun.ptr)
    g.muzzle.ready = ReadSocket(comp, g.info.muzzle, g.muzzle);
  return true;
}

// Puts a clip set into the anim body's own AnimSets, unless it is there already: into an empty
// slot, or over the set we put in longest ago. Only our instance's array is written, and only
// slots that are empty or hold what we wrote ourselves.
bool EnsureSet(Puppet& p, uintptr_t set) {
  Anim& a = p.anim;
  GearState& g = p.gear;
  ue::TArrayRaw sets{};
  uintptr_t items[16] = {};
  if (!a.comp || !obj::IsValid(a.comp) || !obj::IsValid(set) || r.anim_sets.offset < 0) return false;
  if (!core::SafeRead(a.comp + static_cast<uintptr_t>(r.anim_sets.offset), sets) || !sets.data || !sets.num ||
      sets.num > 16 || sets.max < sets.num ||
      !core::SafeCopy(items, reinterpret_cast<const void*>(sets.data), sets.num * sizeof(uintptr_t)))
    return false;
  int slot = -1;
  for (uint32_t i = 0; i < sets.num; ++i) {
    if (items[i] == set) return true;
    if (!items[i] && slot < 0) slot = static_cast<int>(i);
  }
  const int mine = g.slot_next % kGearSlots;
  if (slot < 0) {
    // Full. The node plays a gait clip now (see PlayClip), which is in none of our slots.
    slot = g.slot[mine];
    if (g.clip || slot < 0 || slot >= static_cast<int>(sets.num) || items[slot] != g.slot_set[mine]) return false;
  }
  if (!core::SafeWrite(sets.data + static_cast<uint32_t>(slot) * 4, set)) return false;
  g.slot[mine] = slot;
  g.slot_set[mine] = set;
  g.slot_next = mine + 1;
  LOG_INFO("Puppet: clip set %s in AnimSets slot %d of %u", obj::PathOf(set).c_str(), slot, sets.num);
  return true;
}

enum class Played { Yes, NotNow, BadClip };

// Plays `clip` of `set` once on the body, from its start; Animate() returns to the gait clip
// when it has ended (at most `max_s` seconds).
Played PlayClip(Puppet& p, actions::Doing what, uintptr_t set, int32_t clip, uint32_t now, float max_s) {
  Anim& a = p.anim;
  GearState& g = p.gear;
  if (!a.node || !obj::IsValid(a.node) || clip <= 0 || !obj::IsValid(set)) return Played::NotNow;
  if (IsHeld(a.gait)) return Played::NotNow;  // 0.11.0: a held pose (skyline clip) wins
  core::crash::last = "puppet.clip";
  if (!EnsureSet(p, set)) return Played::NotNow;
  const int32_t name[2] = {clip, 0};
  call::Params sa(*r.set_anim);
  if (!sa.Set("Sequence", name) || !call::Invoke(a.node, sa)) return Played::NotNow;
  a.gait = -1;  // whatever happens next, the node no longer plays its gait clip
  g.clip = 0;
  const float len = SeqLength(a.node);
  call::Params pa(*r.play_anim);
  if (len <= 0 || !pa.Set("bLoop", 0u) || !pa.Set("InRate", 1.f) || !pa.Set("StartTime", 0.f) ||
      !call::Invoke(a.node, pa))
    return Played::BadClip;  // Animate() puts the gait clip back in this same frame
  g.clip = static_cast<int>(what);
  g.clip_start = now;
  g.clip_ms = static_cast<uint32_t>(std::min(len, max_s) * 1000.f);
  return Played::Yes;
}

// Takes `set` out of the AnimSets slots this puppet's gear filled (the two aim sets have clips of
// the same name: only one of them may be in the body's sets at a time).
void DropSet(Puppet& p, uintptr_t set) {
  Anim& a = p.anim;
  GearState& g = p.gear;
  ue::TArrayRaw sets{};
  if (!set || !a.comp || !obj::IsValid(a.comp) ||
      !core::SafeRead(a.comp + static_cast<uintptr_t>(r.anim_sets.offset), sets) || !sets.data || sets.num > 16 ||
      sets.max < sets.num)
    return;
  for (int i = 0; i < kGearSlots; ++i) {
    uintptr_t in_slot = 0;
    if (g.slot_set[i] != set || g.slot[i] < 0 || g.slot[i] >= static_cast<int>(sets.num) ||
        !core::SafeRead(sets.data + static_cast<uint32_t>(g.slot[i]) * 4, in_slot) || in_slot != set)
      continue;
    if (core::SafeWrite(sets.data + static_cast<uint32_t>(g.slot[i]) * 4, uintptr_t{0})) {
      g.slot_set[i] = 0;
      g.slot[i] = -1;
    }
  }
}

// 0.13.0: a shot while standing with the armed walking set shows the gun's aim pose: one frame
// ([Puppet] AimPoseMs, default the middle) of the game's AimPoses_untitled strip (0.27 s, 9
// frames), held still for 0.6 s after the last shot. Guns the game holds with one hand aim with
// the pistol's set, the others with the machine gun's (all loaded in the four arenas).
Played PlayAim(Puppet& p, uint32_t now) {
  Anim& a = p.anim;
  GearState& g = p.gear;
  const int family = g.info.weapon_type == side::kWeaponOneHander ? 0 : 1;
  const uintptr_t set = g_aim_set[family].load(), other = g_aim_set[1 - family].load();
  const int32_t clip = g_aim_clip.load();
  if (!a.armed || g.aim_bad || !set || clip <= 0 || !a.node || !obj::IsValid(a.node)) return Played::NotNow;
  if (g.clip == static_cast<int>(actions::Doing::Firing) && g.aim_set == set) {
    g.clip_start = now;  // still aiming: held 0.6 s from this shot
    return Played::Yes;
  }
  if (IsHeld(a.gait)) return Played::NotNow;
  if (other && other != set) DropSet(p, other);
  core::crash::last = "puppet.aim";
  if (!EnsureSet(p, set)) return Played::NotNow;
  const int32_t name[2] = {clip, 0};
  call::Params sa(*r.set_anim);
  if (!sa.Set("Sequence", name) || !call::Invoke(a.node, sa)) return Played::NotNow;
  a.gait = -1;
  g.clip = 0;
  const float len = SeqLength(a.node);
  const float at = std::clamp(static_cast<float>(g_aim_pose_ms.load()) / 1000.f, 0.f, std::max(len - 0.001f, 0.f));
  call::Params pa(*r.play_anim);
  if (len <= 0 || !pa.Set("bLoop", 0u) || !pa.Set("InRate", 0.f) || !pa.Set("StartTime", at) || !call::Invoke(a.node, pa))
    return Played::BadClip;
  g.clip = static_cast<int>(actions::Doing::Firing);
  g.clip_start = now;
  g.clip_ms = 600;
  g.aim_set = set;
  return Played::Yes;
}

// ---- the muzzle flash --------------------------------------------------------------------------
// Up to 0.12.0 a flash was a spawned EmitterSpawnable, and that crashed the game (exe+0x574674,
// two copies on Ross's PC 2026-12-15): Actor.Spawn copies the class's particle component with no
// Template and bAutoActivate set, and Infinite's AEmitter::PostBeginPlay then starts the
// component's "alive" effect through that missing Template, inside Spawn, before SetTemplate
// could run. The game plays its own guns' flashes from the effect pool every world has
// (WorldInfo.MyEmitterPool, an XEmitterPool): a pooled component with the template already set.
// So does this, in the order the PC analysis worked out (docs/muzzle_flash.md).
//
// A pooled component may be handed out again by the pool as soon as it was taken back, so it is
// never kept. The one exception: a flash whose particles loop forever (some guns' flashes do,
// e.g. the crank gun's) is remembered by GObjects identity for kFlashStopMs and stopped then, if
// it is still the same component, of the same pool, with the same template, and still running.
struct FlashStop {
  bool used{};
  ActorRef psc;
  uintptr_t pool{}, tmpl{};
  uint32_t due{};  // net::NowMs()
};
FlashStop g_flash_stops[kFlashStops];

// Whether any emitter of `ps` loops forever (ParticleModuleRequired.EmitterLoops 0 in its first
// LOD level). Anything unreadable counts as looping: it is then stopped, never left running.
bool FlashLoops(uintptr_t ps) {
  const auto& f = r.flash;
  ue::TArrayRaw list{};
  if (!core::SafeRead(ps + static_cast<uintptr_t>(f.emitters.offset), list) || list.num > 64 || list.num > list.max ||
      (list.num && !list.data))
    return true;
  for (uint32_t i = 0; i < list.num; ++i) {
    const uintptr_t emitter = ue::RPtr(list.data + i * 4);
    if (!emitter) continue;  // an empty slot in the editor's list
    ue::TArrayRaw lods{};
    if (!obj::IsValid(emitter) || !core::SafeRead(emitter + static_cast<uintptr_t>(f.lod_levels.offset), lods) ||
        !lods.num || !lods.data || lods.num > lods.max)
      return true;
    const uintptr_t lod = ue::RPtr(lods.data);
    const uintptr_t required = obj::IsValid(lod) ? ue::RPtr(lod + static_cast<uintptr_t>(f.required.offset)) : 0;
    int32_t loops = 0;
    if (!obj::IsValid(required) || !core::SafeRead(required + static_cast<uintptr_t>(f.loops.offset), loops) ||
        loops <= 0)
      return true;
  }
  return false;
}

// The effect pool of the world `actor` is in (live, not being destroyed), or 0.
uintptr_t EffectPool(uintptr_t actor) {
  const auto& f = r.flash;
  const uintptr_t world = ue::RPtr(actor + static_cast<uintptr_t>(f.world_info.offset));
  if (!obj::IsValid(world) || !ue::reflection::IsA(obj::ClassOf(world), f.world_cls)) return 0;
  const uintptr_t pool = ue::RPtr(world + static_cast<uintptr_t>(f.my_pool.offset));
  if (!obj::IsValid(pool) || !ue::reflection::IsA(obj::ClassOf(pool), f.pool_cls)) return 0;
  uint32_t flags = 0;
  if (r.delete_mask && (!core::SafeRead(pool + static_cast<uintptr_t>(r.delete_me.offset), flags) ||
                        (flags & r.delete_mask)))
    return 0;
  return pool;
}

// The pool's own OnParticleSystemFinished for its class, the most derived one: ProcessEvent
// calls exactly the UFunction it is given, and XEmitterPool overrides the stock one (it also
// keeps the particle lights). Found once per pool class (Describe scans the objects once).
const call::Function* GiveBackFn(uintptr_t pool) {
  auto& f = r.flash;
  const uintptr_t cls = obj::ClassOf(pool);
  if (cls == f.give_back_cls) return f.give_back;
  f.give_back_cls = cls;
  f.give_back = nullptr;
  for (uintptr_t c = cls; c; c = ue::reflection::SuperOf(c)) {
    const std::string path = obj::PathOf(c) + ".OnParticleSystemFinished";
    const call::Function* fn = call::Describe(path.c_str());
    if (fn && fn->native_index == 0 && !fn->params.empty()) {
      f.give_back = fn;
      break;
    }
    if (c == f.pool_cls) break;
  }
  if (!f.give_back)
    LOG_WARN("Puppet: %s has no callable OnParticleSystemFinished; muzzle flash components are not given back",
             obj::PathOf(cls).c_str());
  return f.give_back;
}

// Hands a component we took but did not start back to the pool, the way a finished one goes back.
void GiveBack(uintptr_t pool, uintptr_t psc) {
  const call::Function* fn = GiveBackFn(pool);
  if (!fn) return;  // it stays on the pool's active list; the pool reuses its oldest ones
  call::Params back(*fn);
  if ((back.Set("PSC", psc) || back.SetAt(0, psc))) call::Invoke(pool, back);
}

// Once per frame (game thread): stops the looping flashes that are due.
void StopFlashes(uint32_t now) {
  const auto& f = r.flash;
  for (FlashStop& slot : g_flash_stops) {
    if (!slot.used || static_cast<int32_t>(now - slot.due) < 0) continue;
    const FlashStop stop = slot;
    slot = {};
    uint32_t bits = 0;
    if (!f.ok || !SameObject(stop.psc) || obj::OuterOf(stop.psc.ptr) != stop.pool ||
        ue::RPtr(stop.psc.ptr + static_cast<uintptr_t>(f.tmpl.offset)) != stop.tmpl ||
        !core::SafeRead(stop.psc.ptr + static_cast<uintptr_t>(f.active.offset), bits) || !(bits & f.active_mask))
      continue;  // over already, or not ours any more
    core::crash::last = "puppet.flash_stop";
    call::Params off(*f.deactivate);
    call::Invoke(stop.psc.ptr, off);  // its particles die out, then the pool takes it back
  }
}

// One flash at the gun: the weapon's own muzzle flash particles, from the game's effect pool.
void Flash(Puppet& p, uint32_t now) {
  GearState& g = p.gear;
  const auto& f = r.flash;
  if (!side::MuzzleFlash() || !f.ok || g.flash_fails >= 3 || !g.placed || !g.info.flash || !Same(g.gun) ||
      now - g.flash_ms < kFlashGapMs)
    return;
  g.flash_ms = now;
  const uintptr_t ps = g.info.flash;
  if (!obj::IsValid(ps) || !ue::reflection::IsA(obj::ClassOf(ps), f.psys_cls)) {
    g.info.flash = 0;  // unloaded since it was found
    return;
  }
  core::crash::last = "puppet.flash";
  if (g.flash_loops < 0) {
    g.flash_loops = FlashLoops(ps) ? 1 : 0;
    if (g.flash_loops)
      LOG_INFO("Puppet: the muzzle flash %s does not end by itself; each one is stopped after %u ms",
               obj::PathOf(ps).c_str(), kFlashStopMs);
  }
  FlashStop* stop = nullptr;
  if (g.flash_loops) {
    for (FlashStop& slot : g_flash_stops)
      if (!slot.used) {
        stop = &slot;
        break;
      }
    if (!stop) return;  // all waiting to be stopped: this shot shows no flash
  }
  const auto fail = [&](const char* why) {
    if (++g.flash_fails == 1) LOG_INFO("Puppet: muzzle flash not shown: %s", why);
    if (g.flash_fails == 3) LOG_WARN("Puppet: muzzle flash: %s; no more flashes for this gun", why);
  };
  const uintptr_t pool = EffectPool(p.body.ptr);
  if (!pool) return fail("this world has no effect pool");
  Vec at = g.at;
  Rot rot = g.rot;
  if (g.muzzle.ready) {
    Vec m{};
    Rot mr{};
    const uintptr_t comp = ue::RPtr(g.gun.ptr + static_cast<uintptr_t>(r.comp.offset));
    if (obj::IsValid(comp) && obj::OuterOf(comp) == g.gun.ptr && SocketWorldOn(comp, g.muzzle, m, mr) &&
        std::hypot(m.x - at.x, m.y - at.y, m.z - at.z) < 300.f) {
      at = m;
      rot = mr;
    }
  }
  // 1. A component with the flash's template, not started yet.
  call::Params get(*f.get_pooled);
  uintptr_t psc = 0;
  if (!(get.Set("EmitterTemplate", ps) || get.SetAt(0, ps)) || !(get.Set("bAutoActivate", 0u) || get.SetAt(1, 0u)) ||
      !(get.Set("InParticleSystemGroup", g.info.flash_group) || get.SetAt(2, g.info.flash_group)) ||
      !call::Invoke(pool, get) || !get.Get("ReturnValue", psc))
    return fail("the effect pool could not be asked for a component");
  if (!psc) return fail("the effect pool gave no component");
  if (!obj::IsValid(psc) || !ue::reflection::IsA(obj::ClassOf(psc), f.psc_cls) || obj::OuterOf(psc) != pool)
    return fail("the effect pool gave something other than one of its own components");  // not touched
  // 2. At once: how the pool gets it back when the flash is over (the pool clears this
  // delegate when it takes a component back, and GetPooledComponent does not set it).
  struct ScriptDelegate {
    uint32_t object;
    int32_t name, number;
  };
  static_assert(sizeof(ScriptDelegate) == 12, "FScriptDelegate on Win32: UObject*, FName");
  const ScriptDelegate done{static_cast<uint32_t>(pool), f.finished_name, 0};
  if (!core::SafeWrite(psc + static_cast<uintptr_t>(f.finished.offset), done)) {
    GiveBack(pool, psc);
    return fail("the component's finish delegate could not be set");
  }
  if (ue::RPtr(psc + static_cast<uintptr_t>(f.tmpl.offset)) != ps) {
    GiveBack(pool, psc);
    return fail("the effect pool's component has another template");
  }
  // 3. Where: in world coordinates (the pool's components are), in floating section 0, which is
  // where the gun's world position is (the old emitter was spawned there too).
  uint32_t abs_loc = 0, abs_rot = 0;
  if (!core::SafeRead(psc + static_cast<uintptr_t>(f.abs_loc.offset), abs_loc) || !(abs_loc & f.abs_loc_mask) ||
      !core::SafeRead(psc + static_cast<uintptr_t>(f.abs_rot.offset), abs_rot) || !(abs_rot & f.abs_rot_mask)) {
    GiveBack(pool, psc);
    return fail("the effect pool's components are not placed in world coordinates");
  }
  call::Params move(*f.set_translation);
  call::Params turn(*f.set_rotation);
  call::Params attach(*f.attach);
  const Vec still{};
  if (!(move.Set("NewTranslation", at) || move.SetAt(0, at)) || !(turn.Set("NewRotation", rot) || turn.SetAt(0, rot)) ||
      !(attach.Set("NewComponent", psc) || attach.SetAt(0, psc)) ||
      !(attach.Set("SectionIndex", 0) || attach.SetAt(1, 0)) || !call::Invoke(psc, move) || !call::Invoke(psc, turn) ||
      // A reused component still has the last place it played at: no streak from there.
      !core::SafeWrite(psc + static_cast<uintptr_t>(f.old_pos.offset), at) ||
      !core::SafeWrite(psc + static_cast<uintptr_t>(f.velocity.offset), still) || !call::Invoke(pool, attach)) {
    GiveBack(pool, psc);
    return fail("the component could not be placed at the gun");
  }
  // A looping flash must be found again to be stopped: no start without its identity.
  const ActorRef ref = stop ? Capture(psc, obj::ClassOf(psc)) : ActorRef{};
  if (stop && !ref.ptr) {
    GiveBack(pool, psc);
    return fail("the component could not be told apart from others");
  }
  // 4. Start it.
  call::Params on(*f.set_active);
  uint32_t active = 0;
  if (!(on.Set("bNowActive", 1u) || on.SetAt(0, 1u)) || !call::Invoke(psc, on) ||
      !core::SafeRead(psc + static_cast<uintptr_t>(f.active.offset), active) || !(active & f.active_mask)) {
    GiveBack(pool, psc);
    return fail("the component did not start");
  }
  if (stop) *stop = FlashStop{true, ref, pool, ps, now + kFlashStopMs};
  static bool said = false;
  if (!said) {
    said = true;
    LOG_INFO("Puppet: first muzzle flash: %s (group %u%s) from %s at %.0f %.0f %.0f (%s)", obj::PathOf(ps).c_str(),
             g.info.flash_group, g.flash_loops ? ", stopped after a moment" : "", obj::PathOf(pool).c_str(), at.x,
             at.y, at.z, g.muzzle.ready ? "the gun's muzzle socket" : "the gun itself");
  }
}

// Once per frame while the other player's puppet is shown: the gun it holds, and what it did
// since the last frame.
void ShowGear(Puppet& p, uint32_t now) {
  GearState& g = p.gear;
  if (!side::ShowActions() || !CanHide()) {
    if (g.gun.ptr || !g.weapon.empty()) {
      DropGun(p);
      g.weapon.clear();
      g.known = g.tried = false;
      SetGearNote(p, "");
    }
    g.synced = false;
    return;
  }
  const ULONGLONG tick = GetTickCount64();
  if (g.gun.ptr && !Same(g.gun)) {  // the engine destroyed it (its mesh went with a map part)
    DropGun(p);
    g.tried = false;
    g.next_try = tick + kGunRetryMs;
    SetGearNote(p, actions::ShortName(g.weapon) + ": the gun in the hand was removed by the game, trying again");
  }
  // What is new since the last frame.
  uint32_t fires = 0, reloads = 0, melees = 0, vigors = 0;
  if (const uint32_t version = side::ShownVersion(); version != g.seen || !g.synced) {
    g.seen = version;
    const actions::Shown s = side::GetShown();
    g.want = s.weapon[net::proto::kHandRight];
    if (g.synced && s.fires >= g.fires && s.reloads >= g.reloads && s.melees >= g.melees && s.vigors >= g.vigors) {
      fires = s.fires - g.fires;
      reloads = s.reloads - g.reloads;
      melees = s.melees - g.melees;
      vigors = s.vigors - g.vigors;
    }
    g.fires = s.fires;
    g.reloads = s.reloads;
    g.melees = s.melees;
    g.vigors = s.vigors;
    g.synced = true;
  }
  // The gun.
  if (g.want != g.weapon) {
    DropGun(p);
    g.weapon = g.want;
    g.known = g.tried = false;
    g.info = {};
    g.flash_fails = 0;
    g.flash_loops = -1;
    g.next_try = std::max(g.next_try, tick + 150);  // a quick weapon wheel does not spawn every gun on the way
    g.next_ask = 0;
    if (g.weapon.empty()) SetGearNote(p, "");
  }
  if (!g.weapon.empty() && !g.known && tick >= g.next_ask) {
    g.next_ask = tick + 100;
    g.known = side::GetGear(g.weapon, g.info);  // resolved on the sampler thread
    if (g.known && !g.info.ok) SetGearNote(p, actions::ShortName(g.weapon) + " is not shown in the hand: " + g.info.why);
  }
  if (g.known && g.info.ok && !g.gun.ptr && !g.tried && tick >= g.next_try) {
    g.tried = true;
    if (!SpawnGun(p)) {
      g.tried = false;
      g.next_try = tick + kGunRetryMs * 5;
      SetGearNote(p, actions::ShortName(g.weapon) + " is not shown in the hand: its mesh could not be spawned");
    }
  }
  if (g.gun.ptr && !g.hand.ready) {
    core::crash::last = "puppet.fit_hand";
    if (FitHand(p)) {
      Move(p, p.feet, p.yaw, p.section);
      if (g.placed && HidePart(g.gun, false)) {
        SetGearNote(p, actions::ShortName(g.weapon) + " in the hand");
      } else {
        DropGun(p);
        SetGearNote(p, actions::ShortName(g.weapon) + " is not shown in the hand: it could not be placed there");
      }
    } else if (++g.hand.tries >= 120) {
      DropGun(p);
      SetGearNote(p, actions::ShortName(g.weapon) + " is not shown in the hand: the body has no socket or hand bone for it");
    }
  }
  // What it did. A swing shows always; the others only on a standing body (it has one
  // full-body clip at a time, and a moving body needs its steps).
  if (!(fires || reloads || melees || vigors)) return;
  const bool standing = std::hypot(p.anim.vel[0], p.anim.vel[1]) < 40.f;
  if (melees && !g.melee_bad) {
    const side::MeleeClip m = side::GetMeleeClip();
    if (m.resolved && PlayClip(p, actions::Doing::Melee, m.set, m.clip, now, 1.5f) == Played::BadClip) {
      g.melee_bad = true;
      LOG_WARN("Puppet: the swing clip did not play on the body; swings are not shown");
    }
  } else if (reloads && standing && g.known && g.info.clip_reload > 0) {
    if (PlayClip(p, actions::Doing::Reloading, g.info.set_reload, g.info.clip_reload, now, 3.5f) == Played::BadClip)
      g.info.clip_reload = -1;
  } else if (vigors && standing && g.known && g.info.clip_cast > 0) {
    if (PlayClip(p, actions::Doing::Casting, g.info.set_cast, g.info.clip_cast, now, 1.5f) == Played::BadClip)
      g.info.clip_cast = -1;
  } else if (fires && standing && g.known && g.info.clip_fire > 0 &&
             !(g.clip == static_cast<int>(actions::Doing::Firing) && now - g.clip_start < 150) &&
             (g.clip == 0 || g.clip == static_cast<int>(actions::Doing::Firing))) {
    if (PlayClip(p, actions::Doing::Firing, g.info.set_fire, g.info.clip_fire, now, 0.8f) == Played::BadClip)
      g.info.clip_fire = -1;
  } else if (fires && standing && g.known && g.info.clip_fire <= 0 &&
             (g.clip == 0 || g.clip == static_cast<int>(actions::Doing::Firing))) {
    if (PlayAim(p, now) == Played::BadClip) {
      g.aim_bad = true;
      LOG_WARN("Puppet: the aim pose did not play on the body; shots show the flash only");
    }
  }
  if (fires) Flash(p, now);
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
    HeadLook(next);
    next.serial = ++g_serial;
    next.net = net_owned;
    current = next;
    ++g_walk_gen;
    g_track.Clear();
    g_rail.Clear();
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
  if (!(d2 <= limit * limit)) {
    // Also inside one arena (seen 2026-12-14: a joiner far across the Zeal read "another part of
    // the map"); the hub and the arenas are one map, far apart. Both threads call this.
    thread_local char too_far[112];
    std::snprintf(too_far, sizeof too_far,
                  "the other player is too far away to show (%.0f units: another part of the map, or far across "
                  "this one)", std::sqrt(d2));
    return too_far;
  }
  return nullptr;
}

// ---- 0.13.0: the exact spot on a skyline ------------------------------------------------------
// Game thread: the other player's newest State, into the rail track (or the track cleared
// when they are not on a rail). The offset from the rail point is only meaningful when the
// player's location and the rail point are in the same floating section's frame.
void RailNote(const std::string& line, bool exact);
void PushRail(const net::proto::State& rs) {
  if (rs.rail.empty() || !(rs.move & net::proto::kMoveRail) || rs.rail_section != rs.section) {
    if (g_rail.Count()) g_rail.Clear();
    if (!rs.rail.empty() && rs.rail_section != rs.section) {
      static bool told = false;
      if (!told) {
        told = true;
        LOG_INFO("Puppet: skyline: the rail point is in floating section %d, the rider in %d: the stand-in follows "
                 "the smoothed position (logged once)", rs.rail_section, rs.section);
      }
      RailNote("smoothed: the rail and the rider are in different floating sections", false);
    }
    return;
  }
  rails::RailSample s;
  s.t = rs.time_ms;
  s.node = rs.rail;
  s.dist = rs.rail_dist;
  for (int i = 0; i < 3; ++i) {
    s.off[i] = rs.loc[i] - rs.rail_point[i];
    s.point[i] = rs.rail_point[i];
  }
  s.section = rs.rail_section;
  g_rail.Push(s);
}

// Game thread: where on our copy of rail piece `node` the distance `dist` is (Engine
// SplineActor.Connections[i].SplineComponent, GetLocationAtDistanceAlongSpline).
bool EvalSpline(uintptr_t comp, float dist, float out[3]) {
  static const call::Function* f = nullptr;
  static bool tried = false;
  if (!tried) {
    tried = true;
    f = call::Describe("Engine.SplineComponent.GetLocationAtDistanceAlongSpline");
    if (f && (f->native_index != 0 || !f->Find("Distance") || !f->Find("ReturnValue"))) f = nullptr;
    LOG_INFO("Puppet: SplineComponent.GetLocationAtDistanceAlongSpline %s", f ? "ok" : "missing (no exact skyline spot)");
  }
  if (!f || !comp || !obj::IsValid(comp)) return false;
  call::Params params(*f);
  params.Set("Distance", dist);
  if (!call::Invoke(comp, params)) return false;
  float v[3] = {};
  if (!params.Get("ReturnValue", v)) return false;
  if (!std::isfinite(v[0]) || !std::isfinite(v[1]) || !std::isfinite(v[2])) return false;
  std::memcpy(out, v, sizeof(v));
  return true;
}

// Game thread: the spline components of rail piece `node` (at most 4 connections).
int SplinesOf(uintptr_t node, uintptr_t comps[4]) {
  static ue::reflection::StructArray conns;
  static Prop comp_prop;
  static bool tried = false, ok = false;
  if (!tried) {
    tried = true;
    const uintptr_t spline_actor = obj::FindByPath("Engine.SplineActor", "Class");
    ok = spline_actor && ue::reflection::FindStructArray(spline_actor, "Connections", conns) && conns.elem &&
         ue::reflection::FindProp(conns.elem, "SplineComponent", comp_prop) && comp_prop.offset >= 0 &&
         conns.elem_size >= comp_prop.offset + 4;
    LOG_INFO("Puppet: SplineActor.Connections %s", ok ? "ok" : "missing (no exact skyline spot)");
  }
  if (!ok || !node) return 0;
  ue::TArrayRaw arr{};
  if (!core::SafeRead(node + static_cast<uintptr_t>(conns.array.offset), arr) || !arr.data || arr.num > 64) return 0;
  int n = 0;
  for (uint32_t i = 0; i < arr.num && n < 4; ++i) {
    uintptr_t comp = 0;
    if (core::SafeRead(arr.data + i * static_cast<uintptr_t>(conns.elem_size) + static_cast<uintptr_t>(comp_prop.offset),
                       comp) &&
        comp && obj::IsValid(comp))
      comps[n++] = comp;
  }
  return n;
}

void RailNote(const std::string& line, bool exact) {
  std::lock_guard lock(g_mu);
  g_status.rail = line;
  if (exact) ++g_status.rail_exact_frames;
  else ++g_status.rail_smoothed_frames;
}

// Game thread: while the other player rides a skyline, put `p` on our copy of the rail, at the
// moment p shows. Leaves p as it is (the smoothed position) when anything does not agree.
void OnRail(uint32_t now, Pose& p) {
  if (!g_rail.Count()) {
    g_rail_choice = {};
    if (!(g_remote_move & net::proto::kMoveRail)) {  // off the rail: no skyline line
      std::lock_guard lock(g_mu);
      g_status.rail.clear();
    }
    return;
  }
  uint32_t target = 0;
  rails::RailSpot spot;
  if (!g_track.Target(now, target) || !g_rail.At(target, spot)) return;
  const std::string piece = spot.node.substr(spot.node.rfind('.') + 1);
  ident::Ref node;
  {
    std::lock_guard lock(g_rail_mu);
    const auto it = g_rail_nodes.find(spot.node);
    if (it == g_rail_nodes.end()) {
      g_rail_want = spot.node;  // the sampler thread looks it up
      return RailNote("smoothed: looking for rail piece " + piece, false);
    }
    node = it->second;
  }
  if (!node.ptr || !ident::Live(node)) return RailNote("smoothed: rail piece " + piece + " is not in this game", false);
  // Which of the piece's splines the sender rides: the one whose point at the sample's distance
  // lands on the sample's rail point. Checked again every 500 ms.
  if (g_rail_choice.node != spot.node || now - g_rail_choice.checked_ms >= 500) {
    uintptr_t comps[4] = {};
    const int n = SplinesOf(node.ptr, comps);
    RailChoice best;
    best.node = spot.node;
    best.checked_ms = now;
    best.error = 1e9f;
    for (int i = 0; i < n; ++i) {
      float at[3];
      if (!EvalSpline(comps[i], spot.check_dist, at)) continue;
      const float e = std::sqrt((at[0] - spot.check_point[0]) * (at[0] - spot.check_point[0]) +
                                (at[1] - spot.check_point[1]) * (at[1] - spot.check_point[1]) +
                                (at[2] - spot.check_point[2]) * (at[2] - spot.check_point[2]));
      if (e < best.error) {
        best.error = e;
        best.comp = comps[i];
      }
    }
    best.ok = best.comp && best.error <= 64.f;
    if (!g_rail_told.count(spot.node) || g_rail_told[spot.node] != best.ok) {
      if (g_rail_told.size() > 256) g_rail_told.clear();
      g_rail_told[spot.node] = best.ok;
      if (best.ok)
        LOG_INFO("Puppet: skyline: following rail piece %s exactly (%d spline(s), %.1f units from the sender's point)",
                 spot.node.c_str(), n, best.error);
      else
        LOG_WARN("Puppet: skyline: rail piece %s does not agree with the sender's point (%d spline(s), nearest %.0f "
                 "units): the stand-in follows the smoothed position",
                 spot.node.c_str(), n, n ? best.error : -1.f);
    }
    g_rail_choice = best;
  }
  if (!g_rail_choice.ok) return RailNote("smoothed: rail piece " + piece + " does not match the other game's", false);
  float at[3];
  if (!EvalSpline(g_rail_choice.comp, spot.dist, at)) return RailNote("smoothed: rail piece " + piece + " not readable", false);
  float loc[3];
  float d2 = 0;
  for (int i = 0; i < 3; ++i) {
    loc[i] = at[i] + spot.off[i];
    d2 += (loc[i] - p.loc[i]) * (loc[i] - p.loc[i]);
  }
  if (d2 > 400.f * 400.f) {
    static uint32_t told_ms = 0;
    if (now - told_ms > 5000) {
      told_ms = now;
      LOG_WARN("Puppet: skyline: the rail spot is %.0f units from the smoothed position: smoothed kept", std::sqrt(d2));
    }
    return RailNote("smoothed: the rail spot is far from the smoothed position", false);
  }
  std::memcpy(p.loc, loc, sizeof(loc));
  RailNote("exact on " + piece, true);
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
      g_remote_move = rs.move;
      g_remote_physics = rs.physics;
      g_remote_rail_speed = rs.rail.empty() ? 0.f : rs.rail_speed;
      Pose in{{rs.loc[0], rs.loc[1], rs.loc[2]}, rs.rot[1] & 0xFFFF};
      in.section = to;
      g_track.Push(rs.time_ms, st.remote_recv_ms, in);
      PushRail(rs);
    }
    if (!g_track.Sample(now, p)) return;
    OnRail(now, p);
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
      g_rail.Clear();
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
    current.gear.synced = false;  // what the other player did meanwhile is not replayed
    Publish();
    char buf[96];
    std::snprintf(buf, sizeof(buf), "other player's puppet shown (floating section %d)", p.section);
    SetLast(buf);
  }
}

// Game thread, once per frame (gt::AddFrameCallback), not during loading screens.
void Frame() {
  StopFlashes(net::NowMs());  // also once the puppet is gone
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
  const uint32_t now = net::NowMs();
  if (current.net) ShowGear(current, now);
  if (current.serial) Animate(current, now);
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

// Sampler thread (0.13.0): the rail piece the game thread asked for, looked up by path. One
// lookup per path per 5 s at most (FindByPath walks every object); a map change forgets all.
void FindRailPieces() {
  static std::unordered_map<std::string, ULONGLONG> tried;
  static std::string map;
  std::string want, here;
  {
    std::lock_guard lock(g_mu);
    here = g_local_map;
  }
  {
    std::lock_guard lock(g_rail_mu);
    want.swap(g_rail_want);
    if (here != map) {
      map = here;
      g_rail_nodes.clear();
      tried.clear();
    }
  }
  if (want.empty()) return;
  const ULONGLONG tick = GetTickCount64();
  auto t = tried.find(want);
  if (t != tried.end() && tick - t->second < 5000) return;
  if (tried.size() > 256) tried.clear();
  tried[want] = tick;
  const uintptr_t o = obj::FindByPath(want.c_str());
  const ident::Ref ref = o ? ident::Capture(o) : ident::Ref{};
  LOG_INFO("Puppet: skyline: rail piece %s %s", want.c_str(), ref.ptr ? "found here" : "NOT found here");
  std::lock_guard lock(g_rail_mu);
  if (g_rail_nodes.size() > 256) g_rail_nodes.clear();
  g_rail_nodes[want] = ref;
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

// 0.14.0, sampler thread: which EPhysics value is the drop from a rail (PHYS_XTBarToGround), by
// name, the way game/player.cpp reads the list (UEnum.Names, a TArray of FName at +0x2C:
// docs/offsets.md "UEnum"). The value itself (17 on CL 29795) is never assumed.
void ResolveDropPhysics() {
  static bool said = false;
  const uintptr_t e = obj::FindByPath("Engine.Actor.EPhysics", "Enum");
  ue::TArrayRaw names{};
  if (e && core::SafeRead(e + 0x2C, names) && names.data && names.num && names.num <= 64 && names.max >= names.num) {
    for (uint32_t i = 0; i < names.num; ++i) {
      const std::string name = ue::names::Get(ue::RI32(names.data + i * 8u));
      if (!rails::IsDrop(name)) continue;
      g_drop_physics = static_cast<int>(i);
      LOG_INFO("Puppet: the drop from a skyline is EPhysics %u (%s)", i, name.c_str());
      return;
    }
  }
  if (!said) {
    said = true;
    LOG_WARN("Puppet: no drop value in Engine.Actor.EPhysics: a skyline dismount shows only when the other player "
             "lands straight from the rail");
  }
}

bool StillSet(uintptr_t set, const char* path);

// 0.11.0/0.14.0, sampler thread: the skyline clips (kRideClipNames) and the drop value. Each clip
// is checked once per set object (side::BodyClipUsable: same rig, in the set); everything is
// looked up again every 5 s while a set is missing or went away with the map.
void ResolvePoses() {
  static ULONGLONG next = 0;
  static uintptr_t loco_set = 0;
  static uintptr_t checked_on[kRides] = {};  // the set each clip was last checked in
  static uintptr_t tried_on[kRides] = {};    // and failed in, how many times
  static int tries[kRides] = {};
  static int said[kRides] = {};              // logged: 1 ready, -1 not usable
  const ULONGLONG tick = GetTickCount64();
  if (tick < next) return;
  const uintptr_t sky_now = g_ride_set.load();
  const bool sky_ok = StillSet(sky_now, kSkylineSet), loco_ok = StillSet(loco_set, kLocoSet);
  bool settled = g_drop_physics >= 0 && sky_ok && loco_ok;
  for (int i = 1; settled && i < kRides; ++i)
    settled = checked_on[i] == (InLocoSet(static_cast<rails::Ride>(i)) ? loco_set : sky_now);
  if (settled) return;
  next = tick + 5000;
  if (g_drop_physics < 0) ResolveDropPhysics();
  const uintptr_t sky = sky_ok ? sky_now : obj::FindByPath(kSkylineSet, "MorphemeAnimSet");
  if (!loco_ok) loco_set = obj::FindByPath(kLocoSet, "MorphemeAnimSet");
  g_ride_set = sky;
  for (int i = 1; i < kRides; ++i) {
    const auto ride = static_cast<rails::Ride>(i);
    const uintptr_t set = InLocoSet(ride) ? loco_set : sky;
    if (!set) {
      g_ride_clip[i] = -1;
      checked_on[i] = 0;
      continue;
    }
    if (checked_on[i] == set) continue;
    checked_on[i] = set;
    const int32_t clip = ue::names::IndexOf(kRideClipNames[i]);
    const bool ok = clip > 0 && side::BodyClipUsable(set, clip);
    g_ride_clip[i] = ok ? clip : -1;
    // A miss may only mean the rig check is not ready yet: asked again for a minute, then kept.
    if (!ok) {
      if (tried_on[i] != set) {
        tried_on[i] = set;
        tries[i] = 0;
      }
      if (++tries[i] < 12) checked_on[i] = 0;
    }
    if (said[i] == (ok ? 1 : -1)) continue;
    said[i] = ok ? 1 : -1;
    if (ok)
      LOG_INFO("Puppet: skyline clip ready: %s (%s)", kRideClipNames[i], rails::RideName(ride));
    else
      LOG_WARN("Puppet: %s has no full-body %s for the body's rig (or it is not checked yet): no %s",
               InLocoSet(ride) ? kLocoSet : kSkylineSet, kRideClipNames[i], rails::RideName(ride));
  }
}

// 0.13.0, sampler thread: the armed walking set and the aim clips' sets, where they are loaded
// (the four arenas). Looked up again every 10 s while one is missing; a found one is checked by
// name (it goes when its map part is unloaded and nothing holds it).
constexpr const char* kArmedSet = "GenMale_MachineGun_Animations.GenMale_MG_Locomotion_AnimSet";
constexpr const char* kAimSets[2] = {"GenMale_Pistol_Animations.GenMale_PI_Weapon_AnimSet",
                                     "GenMale_MachineGun_Animations.GenMale_MG_Weapon_AnimSet"};
constexpr const char* kAimClip = "AimPoses_untitled";
bool StillSet(uintptr_t set, const char* path) {
  const char* dot = std::strrchr(path, '.');
  return set && obj::IsValid(set) && dot && obj::NameOf(set) == dot + 1;
}
void ResolveArmed() {
  static ULONGLONG next = 0;
  static int said = -1;
  const ULONGLONG tick = GetTickCount64();
  if (!g_armed_pose || tick < next) return;
  next = tick + 10000;
  bool all = StillSet(g_armed_set, kArmedSet);
  for (int i = 0; i < 2; ++i) all = all && StillSet(g_aim_set[i], kAimSets[i]);
  if (all && g_aim_clip > 0) return;
  // One pass over GObjects for the three sets (obj::FindByPath would make three).
  const char* paths[3] = {kArmedSet, kAimSets[0], kAimSets[1]};
  uintptr_t found[3] = {};
  for (const uintptr_t o : obj::Snapshot()) {
    if (!o) continue;
    const std::string name = obj::NameOf(o);
    for (int i = 0; i < 3; ++i) {
      if (found[i] || name != std::strrchr(paths[i], '.') + 1) continue;
      if (obj::NameOf(obj::ClassOf(o)) == "MorphemeAnimSet" && obj::PathOf(o) == paths[i]) found[i] = o;
    }
  }
  // Armed walking set: all four gait clips, full-body, for the body's rig.
  uintptr_t armed = found[0];
  for (int i = 0; armed && i < kGaits; ++i)
    if (!side::BodyClipUsable(armed, ue::names::IndexOf(kClips[i]))) armed = 0;
  g_armed_set = armed;
  const int32_t aim = ue::names::IndexOf(kAimClip);
  g_aim_clip = aim;
  for (int i = 0; i < 2; ++i) g_aim_set[i] = aim > 0 && found[i + 1] && side::BodyClipUsable(found[i + 1], aim) ? found[i + 1] : 0;
  const int now_state = (armed ? 1 : 0) | (g_aim_set[0] ? 2 : 0) | (g_aim_set[1] ? 4 : 0);
  if (now_state != said) {
    said = now_state;
    LOG_INFO("Puppet: armed pose: walking set %s, aim pose one-handed %s, long guns %s",
             armed ? "ready" : "not loaded here (or not usable)", g_aim_set[0] ? "ready" : "no",
             g_aim_set[1] ? "ready" : "no");
  }
}

void Tick(const PlayerSnapshot& s) {
  static bool loaded = false;
  if (!loaded) {
    loaded = true;
    g_follow = GetPrivateProfileIntW(L"Puppet", L"ShowOtherPlayer", 1,
                                     core::paths::IniPath().c_str()) != 0;
    g_head_look = GetPrivateProfileIntW(L"Puppet", L"HeadLook", 1, core::paths::IniPath().c_str()) != 0;
    g_armed_pose = GetPrivateProfileIntW(L"Puppet", L"ArmedPose", 1, core::paths::IniPath().c_str()) != 0;
    g_aim_pose_ms = GetPrivateProfileIntW(L"Puppet", L"AimPoseMs", 133, core::paths::IniPath().c_str());
    // 0.14.0: the skyline clips. RideLean may be -1, which GetPrivateProfileInt does not return.
    g_rail_clips = GetPrivateProfileIntW(L"Puppet", L"RailClips", 1, core::paths::IniPath().c_str()) != 0;
    wchar_t lean[16] = {};
    // 0.14.1: no lean by default (the hang idle while riding): in the game the 0.14.0 lean's end
    // frame hung the body almost horizontal. RideLean=1/-1 turns it on, limited to the frames
    // RideLeanStep/RideLeanMax allow (default 1/1: frames 3..5 of 0..8, see RideAnim::SetLeanRange).
    GetPrivateProfileStringW(L"Puppet", L"RideLean", L"0", lean, 16, core::paths::IniPath().c_str());
    const long lean_v = std::wcstol(lean, nullptr, 10);
    g_ride_lean = lean_v > 0 ? 1 : lean_v < 0 ? -1 : 0;
    g_ride_lean_step = std::clamp(
        static_cast<int>(GetPrivateProfileIntW(L"Puppet", L"RideLeanStep", 1, core::paths::IniPath().c_str())), 1, 4);
    g_ride_lean_max = std::clamp(
        static_cast<int>(GetPrivateProfileIntW(L"Puppet", L"RideLeanMax", 1, core::paths::IniPath().c_str())), 0, 4);
    LOG_INFO("Puppet: skyline clips: RailClips=%d (latch, dismount, rail-to-rail fall), RideLean=%d "
             "(RideLeanStep=%d, RideLeanMax=%d)",
             g_rail_clips ? 1 : 0, g_ride_lean.load(), g_ride_lean_step.load(), g_ride_lean_max.load());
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
  ResolvePoses();
  ResolveArmed();
  FindRailPieces();
  MaybeSpawnNetPuppet(s);
}

Status GetStatus() {
  std::lock_guard lock(g_mu);
  return g_status;
}

}  // namespace it::game::puppet
