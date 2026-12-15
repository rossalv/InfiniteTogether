#include "game/side.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/crash.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/safe_read.h"
#include "game/arena.h"
#include "game/call.h"
#include "game/combat.h"
#include "game/game_thread.h"
#include "game/kismet.h"
#include "game/lobby.h"
#include "game/menu.h"
#include "game/money.h"
#include "game/ready.h"
#include "net/net.h"
#include "ue/layout.h"
#include "ue/mem.h"
#include "ue/names.h"
#include "ue/objects.h"
#include "ue/reflection.h"

namespace it::game::side {
namespace {

namespace rf = ue::reflection;
namespace obj = ue::objects;
namespace proto = net::proto;
using rf::Prop;

std::wstring IniPath() { return core::paths::IniPath(); }

// ---- what is read from the game, by name (sampler thread) -----------------------------------
// Every name below is from this exe's class and object lists (CL 29795, 2026-12-12).
struct Res {
  bool ok = false;
  int tries = 0;
  uintptr_t pawn_cls = 0;      // XCore.XPawn
  uintptr_t weapon_cls = 0;    // XCore.XWeapon
  uintptr_t pc_cls = 0;        // XCore.XPlayerController
  uintptr_t level_cls = 0;     // Engine.Level
  Prop archetype;              // Object.ObjectArchetype
  Prop slot[3];                // XPawn.CurrentRHWeapon / CurrentLHWeapon / CurrentDedicatedMeleeWeapon
  Prop last_fired, ammo, trace_end;  // XWeapon.LastFiredTime / AmmoCount / TraceShotEndLocation
  Prop firing, reloading, melee_fire;  // XWeapon bools
  uint32_t firing_mask = 0, reloading_mask = 0, melee_mask = 0;
  Prop melee_state;            // XWeaponDedicatedMelee.MeleeState
  uintptr_t melee_cls = 0;     // XCore.XWeaponDedicatedMelee
  // The game's third-person model of a weapon.
  uintptr_t model_cls = 0, model_tp_cls = 0;  // XCore.XWeaponModel / XWeaponModelThirdPerson
  uintptr_t effect_cls = 0, particle_cls = 0, psys_cls = 0;  // Engine.XEffect, XCore.XEffectParticle, Engine.ParticleSystem
  uintptr_t animset_cls = 0;   // Engine.AnimSet
  uintptr_t morph_set_cls = 0; // Engine.MorphemeAnimSet
  Prop set_rig, set_bones;     // MorphemeAnimSet.RigID, AnimSet.TrackBoneNames
  Prop tp_arch;                // XWeapon.ThirdPersonModelDefinitionArchetype
  Prop weapon_type;            // XWeapon.WeaponType (EWeaponType, a byte; optional)
  Prop model_mesh, model_socket, model_muzzle, model_flash, model_sets;  // XWeaponModel.Mesh / AttachmentSocket /
                               // MuzzleSocketName / MuzzleFlashPrimary / OwnerAnimSets
  Prop equipped_socket;        // XWeaponModelThirdPerson.EquippedSocket
  Prop comp_mesh;              // SkeletalMeshComponent.SkeletalMesh
  int flash_visual = -1;       // XEffectContainer.VisualEffect, inside MuzzleFlashPrimary
  Prop particle_system;        // XEffectParticle.ParticleSystem
  Prop particle_group;         // XEffectParticle.ParticleSystemGroup (optional: group A without it)
  Prop set_seqs, seq_name, seq_additive;  // AnimSet.Sequences, AnimSequence.SequenceName / bIsAdditive
  uint32_t additive_mask = 0;
  int clip_fire[3] = {-1, -1, -1}, clip_reload[3] = {-1, -1, -1};  // FName offsets inside a model (see ClipOffset)
  // Money.
  Prop cur_def, money;         // XPlayerController.CurrentCharacterDefinition (a native pointer), XCharacterDefinition.Money
  bool wallet_ok = false;
  // Lobby.
  Prop use_target, using_use, priv_rot;  // XPlayerController.ButtonUseTarget / bIsUsingButtonUseTarget, Actor.XPrivateLocalRotation
  uint32_t using_mask = 0;
  const call::Function* set_loc = nullptr;    // Actor.XSetFloatingLocationAndMoveActor
  const call::Function* start_use = nullptr;  // XPlayerController.StartUsingButtonUseTarget
  const call::Function* stop_use = nullptr;   // XPlayerController.StopUsingButtonUseTarget
  bool lobby_ok = false;
  // The main menu: the menu level's game info and its screens (all optional).
  uintptr_t menu_game_cls = 0, main_menu_cls = 0;  // XCore.XGameInfoMenu / XCore.XMainMenu
  Prop press_start, intro_started, menu_screen, front_state, main_state;
  uint32_t press_start_mask = 0, intro_mask = 0;
} r;

// Where `leaf` sits inside a weapon model: OwnerAnimationStates.<state>.GenericSingleAnimActionParameters.<leaf>.
int ClipOffset(const char* state, const char* leaf) {
  Prop states, st, gen, name;
  if (!rf::FindProp(r.model_cls, "OwnerAnimationStates", states)) return -1;
  const uintptr_t s1 = rf::StructOf(states);
  if (!s1 || !rf::FindProp(s1, state, st)) return -1;
  const uintptr_t s2 = rf::StructOf(st);
  if (!s2 || !rf::FindProp(s2, "GenericSingleAnimActionParameters", gen)) return -1;
  const uintptr_t s3 = rf::StructOf(gen);
  if (!s3 || !rf::FindProp(s3, leaf, name) || name.type != "NameProperty") return -1;
  return states.offset + st.offset + gen.offset + name.offset;
}

bool Resolve() {
  if (r.ok) return true;
  static ULONGLONG next = 0;
  const ULONGLONG tick = GetTickCount64();
  if (r.tries >= 40 || tick < next) return false;  // each try walks every object several times
  next = tick + 500;
  ++r.tries;
  const uintptr_t object = obj::FindByPath("Core.Object", "Class");
  r.pawn_cls = obj::FindByPath("XCore.XPawn", "Class");
  r.weapon_cls = obj::FindByPath("XCore.XWeapon", "Class");
  r.pc_cls = obj::FindByPath("XCore.XPlayerController", "Class");
  r.level_cls = obj::FindByPath("Engine.Level", "Class");
  const uintptr_t actor = obj::FindByPath("Engine.Actor", "Class");
  if (!object || !r.pawn_cls || !r.weapon_cls || !r.pc_cls || !r.level_cls || !actor) return false;
  std::string missing;
  const auto need = [&](uintptr_t cls, const char* name, Prop& p) {
    if (cls && rf::FindProp(cls, name, p) && p.offset > 0) return true;
    p = Prop{};
    missing += std::string(missing.empty() ? "" : ", ") + name;
    return false;
  };
  const auto need_bool = [&](uintptr_t cls, const char* name, Prop& p, uint32_t& mask) {
    if (cls && rf::FindBool(cls, name, p, mask) && p.offset > 0) return true;
    p = Prop{};
    mask = 0;
    missing += std::string(missing.empty() ? "" : ", ") + name;
    return false;
  };
  // Actions: without the weapon slots and one fire signal there is nothing to send.
  bool core_ok = need(object, "ObjectArchetype", r.archetype);
  core_ok = need(r.pawn_cls, "CurrentRHWeapon", r.slot[0]) && core_ok;
  need(r.pawn_cls, "CurrentLHWeapon", r.slot[1]);
  need(r.pawn_cls, "CurrentDedicatedMeleeWeapon", r.slot[2]);
  core_ok = need(r.weapon_cls, "LastFiredTime", r.last_fired) && core_ok;
  need(r.weapon_cls, "AmmoCount", r.ammo);
  need(r.weapon_cls, "TraceShotEndLocation", r.trace_end);
  need_bool(r.weapon_cls, "bIsInTheProcessOfFiring", r.firing, r.firing_mask);
  need_bool(r.weapon_cls, "bHasBegunReloading", r.reloading, r.reloading_mask);
  need_bool(r.weapon_cls, "bFiringMeleeAttack", r.melee_fire, r.melee_mask);
  r.melee_cls = obj::FindByPath("XCore.XWeaponDedicatedMelee", "Class");
  need(r.melee_cls, "MeleeState", r.melee_state);
  if (!core_ok) {
    if (r.tries == 40) LOG_WARN("[side] the player's weapons cannot be read (missing: %s): actions are not sent", missing.c_str());
    return false;
  }
  // The third-person models (optional: without them the stand-in holds nothing).
  r.model_cls = obj::FindByPath("XCore.XWeaponModel", "Class");
  r.model_tp_cls = obj::FindByPath("XCore.XWeaponModelThirdPerson", "Class");
  r.effect_cls = obj::FindByPath("Engine.XEffect", "Class");
  r.particle_cls = obj::FindByPath("XCore.XEffectParticle", "Class");
  r.psys_cls = obj::FindByPath("Engine.ParticleSystem", "Class");
  r.animset_cls = obj::FindByPath("Engine.AnimSet", "Class");
  need(r.weapon_cls, "ThirdPersonModelDefinitionArchetype", r.tp_arch);
  if (!rf::FindProp(r.weapon_cls, "WeaponType", r.weapon_type) || r.weapon_type.offset <= 0 ||
      r.weapon_type.elem_size != 1)
    r.weapon_type = Prop{};  // optional: the stand-in then aims every gun like a rifle
  need(r.model_cls, "Mesh", r.model_mesh);
  need(r.model_cls, "AttachmentSocket", r.model_socket);
  need(r.model_cls, "MuzzleSocketName", r.model_muzzle);
  need(r.model_cls, "OwnerAnimSets", r.model_sets);
  need(r.model_tp_cls, "EquippedSocket", r.equipped_socket);
  need(obj::FindByPath("Engine.SkeletalMeshComponent", "Class"), "SkeletalMesh", r.comp_mesh);
  if (need(r.model_cls, "MuzzleFlashPrimary", r.model_flash)) {
    Prop visual;
    const uintptr_t container = rf::StructOf(r.model_flash);
    if (container && rf::FindProp(container, "VisualEffect", visual)) r.flash_visual = visual.offset;
  }
  need(r.particle_cls, "ParticleSystem", r.particle_system);
  if (!r.particle_cls || !rf::FindProp(r.particle_cls, "ParticleSystemGroup", r.particle_group) ||
      r.particle_group.offset <= 0 || r.particle_group.elem_size != 1)
    r.particle_group = Prop{};
  need(r.animset_cls, "Sequences", r.set_seqs);
  r.morph_set_cls = obj::FindByPath("Engine.MorphemeAnimSet", "Class");
  need(r.morph_set_cls, "RigID", r.set_rig);
  need(r.animset_cls, "TrackBoneNames", r.set_bones);
  const uintptr_t seq_cls = obj::FindByPath("Engine.AnimSequence", "Class");
  need(seq_cls, "SequenceName", r.seq_name);
  need_bool(seq_cls, "bIsAdditive", r.seq_additive, r.additive_mask);
  if (r.model_cls) {
    const char* fire[3] = {"FireAnimationStateParameters", "UnifiedFireAnimationStateParameters",
                           "BeginFireAnimationStateParameters"};
    const char* reload[3] = {"ReloadAnimationStateParameters", "BeginReloadAnimationStateParameters",
                             "EndReloadAnimationStateParameters"};
    for (int i = 0; i < 3; ++i) {
      r.clip_fire[i] = ClipOffset(fire[i], "AnimSequenceName");
      r.clip_reload[i] = ClipOffset(reload[i], "AnimSequenceName");
    }
  }
  // Money: the wallet is XCharacterDefinition.Money, reached through the controller's native
  // pointer CurrentCharacterDefinition (a 4-byte "pointer" struct).
  const uintptr_t chardef = obj::FindByPath("XCore.XItemSupport.XCharacterDefinition", "ScriptStruct");
  if (need(r.pc_cls, "CurrentCharacterDefinition", r.cur_def) && chardef && rf::FindProp(chardef, "Money", r.money) &&
      r.money.type == "IntProperty" && r.money.offset >= 0) {
    const uintptr_t ptr_struct = rf::StructOf(r.cur_def);
    const std::string kind = ptr_struct ? obj::NameOf(ptr_struct) : "?";
    r.wallet_ok = r.cur_def.elem_size == 4 && kind == "Pointer";
    if (!r.wallet_ok)
      LOG_WARN("[side] CurrentCharacterDefinition is a %s of %d bytes, not a native pointer: money is left alone",
               kind.c_str(), r.cur_def.elem_size);
  } else {
    missing += std::string(missing.empty() ? "" : ", ") + "XCharacterDefinition.Money";
  }
  // The main menu (optional; only the lobby panel's timing depends on it).
  r.menu_game_cls = obj::FindByPath("XCore.XGameInfoMenu", "Class");
  r.main_menu_cls = obj::FindByPath("XCore.XMainMenu", "Class");
  if (r.menu_game_cls) {
    if (!rf::FindBool(r.menu_game_cls, "bPressStartScreenComplete", r.press_start, r.press_start_mask)) r.press_start = Prop{};
    if (!rf::FindBool(r.menu_game_cls, "bHasStartedIntroMatinee", r.intro_started, r.intro_mask)) r.intro_started = Prop{};
    rf::FindProp(r.menu_game_cls, "MenuUtilityScreenInstance", r.menu_screen);
  }
  if (const uintptr_t util = obj::FindByPath("XCore.XMenuLevelUtilityScreen", "Class"))
    rf::FindProp(util, "FrontEndMatineeState", r.front_state);
  if (r.main_menu_cls) rf::FindProp(r.main_menu_cls, "MainMenuState", r.main_state);
  // Lobby.
  need(r.pc_cls, "ButtonUseTarget", r.use_target);
  need_bool(r.pc_cls, "bIsUsingButtonUseTarget", r.using_use, r.using_mask);
  need(actor, "XPrivateLocalRotation", r.priv_rot);
  r.set_loc = call::Describe("Engine.Actor.XSetFloatingLocationAndMoveActor");
  r.start_use = call::Describe("XCore.XPlayerController.StartUsingButtonUseTarget");
  r.stop_use = call::Describe("XCore.XPlayerController.StopUsingButtonUseTarget");
  r.lobby_ok = r.use_target.offset > 0 && r.priv_rot.offset > 0 && r.set_loc && r.start_use && r.stop_use &&
               r.set_loc->native_index == 0 && r.start_use->native_index == 0 && r.stop_use->native_index == 0;
  r.ok = true;
  LOG_INFO("[side] resolved: weapon slots +0x%X/+0x%X/+0x%X, LastFiredTime +0x%X, AmmoCount +0x%X, third-person model "
           "%s, wallet %s, lobby %s%s%s",
           r.slot[0].offset, r.slot[1].offset, r.slot[2].offset, r.last_fired.offset, r.ammo.offset,
           r.tp_arch.offset > 0 && r.model_mesh.offset > 0 && r.comp_mesh.offset > 0 ? "readable" : "NOT readable",
           r.wallet_ok ? "readable" : "NOT readable", r.lobby_ok ? "usable" : "NOT usable",
           missing.empty() ? "" : "; missing: ", missing.c_str());
  return true;
}

// ---- shared state ---------------------------------------------------------------------------
std::mutex g_mu;  // guards everything below unless it says otherwise
actions::Shown g_shown;
std::atomic<uint32_t> g_shown_version{0};
std::map<std::string, Gear> g_gear;
std::vector<std::string> g_gear_wanted;
MeleeClip g_melee_clip;
Status g_status;
std::string g_last, g_notice, g_follow_text;

std::atomic<bool> g_show_actions{true}, g_flash{true}, g_follow{true}, g_lock{true};
std::atomic<uint8_t> g_money_mode{proto::kMoneySharedIncome};
std::atomic<uintptr_t> g_pc{0}, g_pawn{0};  // our own, as the sampler last saw them
std::atomic<bool> g_connected{false}, g_we_host{false};

// ---- the lobby panel: names and Ready ---------------------------------------------------------
// Guarded by g_mu.
std::string g_name;          // ours, as typed
bool g_ready = false;
bool g_tell_player = false;  // our name or Ready changed: the other PC is told on the next tick
std::string g_other_name;
bool g_other_ready = false, g_other_player_known = false;
std::atomic<bool> g_panel{true};

// What a name may hold on the wire: printable ASCII, no leading or trailing blanks.
std::string CleanName(const std::string& in) {
  std::string out;
  for (char c : in)
    if (c >= 0x20 && c <= 0x7E && out.size() < proto::kMaxPlayerName) out += c;
  const size_t b = out.find_first_not_of(' ');
  if (b == std::string::npos) return {};
  return out.substr(b, out.find_last_not_of(' ') - b + 1);
}


void SetLast(const char* fmt, ...) {
  char buf[320];
  va_list ap;
  va_start(ap, fmt);
  std::vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  {
    std::lock_guard lock(g_mu);
    if (g_last == buf) return;
    g_last = buf;
  }
  LOG_INFO("[side] %s", buf);
}
uint64_t g_notice_tick = 0, g_follow_tick = 0;  // guarded by g_mu
void SetNotice(const std::string& text) {
  {
    std::lock_guard lock(g_mu);
    if (g_notice == text) return;
    g_notice = text;
    g_notice_tick = GetTickCount64();
  }
  if (!text.empty()) LOG_INFO("[lobby] notice: %s", text.c_str());
}
void SetFollowText(const std::string& text) {
  {
    std::lock_guard lock(g_mu);
    if (g_follow_text == text) return;
    g_follow_text = text;
    g_follow_tick = GetTickCount64();
  }
  if (!text.empty()) LOG_INFO("[lobby] %s", text.c_str());
}

void Send(const std::vector<uint8_t>& bytes, bool reliable) {
  if (g_connected) net::SendGame(bytes, reliable);
}

// ---- our own weapons ------------------------------------------------------------------------
std::string ArchetypePath(uintptr_t o) {  // sampler thread
  static std::unordered_map<uintptr_t, std::string> cache;
  const uintptr_t arch = ue::RPtr(o + static_cast<uintptr_t>(r.archetype.offset));
  if (!obj::IsValid(arch)) return "";
  if (cache.size() > 256) cache.clear();
  auto it = cache.find(arch);
  if (it == cache.end()) it = cache.emplace(arch, obj::PathOf(arch)).first;
  return it->second;
}

bool Bit(uintptr_t o, const Prop& p, uint32_t mask) {
  uint32_t v = 0;
  return mask && p.offset > 0 && core::SafeRead(o + static_cast<uintptr_t>(p.offset), v) && (v & mask);
}

actions::WeaponSample ReadWeapon(uintptr_t pawn, int hand) {
  actions::WeaponSample w;
  if (r.slot[hand].offset <= 0) return w;
  const uintptr_t wp = ue::RPtr(pawn + static_cast<uintptr_t>(r.slot[hand].offset));
  if (!wp || !obj::IsValid(wp)) return w;
  const uintptr_t cls = obj::ClassOf(wp);
  if (!rf::IsA(cls, r.weapon_cls)) return w;
  w.present = true;
  w.archetype = ArchetypePath(wp);
  core::SafeRead(wp + static_cast<uintptr_t>(r.last_fired.offset), w.last_fired);
  if (!std::isfinite(w.last_fired)) w.last_fired = 0;
  if (r.ammo.offset > 0 && !core::SafeRead(wp + static_cast<uintptr_t>(r.ammo.offset), w.ammo)) w.ammo = -1;
  w.firing = Bit(wp, r.firing, r.firing_mask);
  w.reloading = Bit(wp, r.reloading, r.reloading_mask);
  w.melee = Bit(wp, r.melee_fire, r.melee_mask);
  if (hand == proto::kHandMelee && r.melee_state.offset > 0 && r.melee_cls && rf::IsA(cls, r.melee_cls))
    core::SafeRead(wp + static_cast<uintptr_t>(r.melee_state.offset), w.state);
  if (hand == proto::kHandRight && r.trace_end.offset > 0 && r.trace_end.elem_size >= 16) {
    struct {
      float v[3];
      int32_t section;
    } fp{};
    if (core::SafeRead(wp + static_cast<uintptr_t>(r.trace_end.offset), fp) && std::isfinite(fp.v[0]) &&
        std::isfinite(fp.v[1]) && std::isfinite(fp.v[2]) && fp.section >= 0 && fp.section <= proto::kMaxSection &&
        (fp.v[0] != 0 || fp.v[1] != 0 || fp.v[2] != 0)) {
      w.has_end = true;
      std::memcpy(w.end, fp.v, sizeof(w.end));
      w.section = static_cast<int8_t>(fp.section);
    }
  }
  return w;
}

actions::Sample ReadSample(const PlayerSnapshot& s) {
  actions::Sample out;
  if (!s.has_pawn || !obj::IsValid(s.pawn) || !rf::IsA(obj::ClassOf(s.pawn), r.pawn_cls)) return out;
  out.valid = true;
  for (int h = 0; h < 3; ++h) out.hand[h] = ReadWeapon(s.pawn, h);
  return out;
}

// ---- how to show a weapon (sampler thread) --------------------------------------------------
template <typename Fn>
void ForEachClip(uintptr_t set, Fn fn) {  // fn(FName index, additive)
  if (r.set_seqs.offset <= 0 || r.seq_name.offset <= 0 || !obj::IsValid(set)) return;
  ue::TArrayRaw seqs{};
  if (!core::SafeRead(set + static_cast<uintptr_t>(r.set_seqs.offset), seqs) || !seqs.data || seqs.num > 2048 ||
      seqs.max < seqs.num)
    return;
  for (uint32_t i = 0; i < seqs.num; ++i) {
    const uintptr_t seq = ue::RPtr(seqs.data + i * 4);
    if (!obj::IsValid(seq)) continue;
    fn(ue::RI32(seq + static_cast<uintptr_t>(r.seq_name.offset)), Bit(seq, r.seq_additive, r.additive_mask));
  }
}

bool Contains(const std::string& hay, const char* needle) {
  const std::string h = lobby::Upper(hay), n = lobby::Upper(needle);
  return h.find(n) != std::string::npos;
}

// The first clip of `sets` that is not additive and whose name has one of `words` (in order
// of preference). -1 if none. `in`: the set it was found in.
int32_t PickClip(const std::vector<uintptr_t>& sets, std::initializer_list<const char*> words,
                 uintptr_t* in = nullptr) {
  for (const char* word : words) {
    int32_t found = -1;
    for (uintptr_t set : sets) {
      ForEachClip(set, [&](int32_t name, bool additive) {
        if (found < 0 && !additive && name > 0 && Contains(ue::names::Get(name), word)) found = name;
      });
      if (found >= 0) {
        if (in) *in = set;
        return found;
      }
    }
  }
  return -1;
}
// The set of `sets` that has the clip `name` (not additive). 0 if none.
uintptr_t SetWithClip(const std::vector<uintptr_t>& sets, int32_t name) {
  for (uintptr_t set : sets) {
    bool found = false;
    ForEachClip(set, [&](int32_t n, bool additive) { found = found || (n == name && !additive); });
    if (found) return set;
  }
  return 0;
}

// The stand-in's body plays Morpheme clips, and those are compiled for one rig: a clip made for
// another skeleton is not safe to run on it. A set is only used for the body if it is of the
// same rig as the set the body already walks with (the same RigID and the same list of bones).
constexpr const char* kBodySet = "GenMale_Unarmed_Animations.GenMale_UA_Locomotion_AnimSet";
bool SameRig(uintptr_t set, uintptr_t ref) {
  if (!r.morph_set_cls || r.set_rig.offset <= 0 || r.set_bones.offset <= 0 || !obj::IsValid(set) ||
      !obj::IsValid(ref) || !rf::IsA(obj::ClassOf(set), r.morph_set_cls) ||
      !rf::IsA(obj::ClassOf(ref), r.morph_set_cls))
    return false;
  if (set == ref) return true;
  int32_t rig_a = 0, rig_b = 0;
  ue::TArrayRaw a{}, b{};
  if (!core::SafeRead(set + static_cast<uintptr_t>(r.set_rig.offset), rig_a) ||
      !core::SafeRead(ref + static_cast<uintptr_t>(r.set_rig.offset), rig_b) || rig_a != rig_b ||
      !core::SafeRead(set + static_cast<uintptr_t>(r.set_bones.offset), a) ||
      !core::SafeRead(ref + static_cast<uintptr_t>(r.set_bones.offset), b) || !a.data || !b.data || !a.num ||
      a.num != b.num || a.num > 512 || a.max < a.num || b.max < b.num)
    return false;
  std::vector<uint8_t> x(a.num * 8u), y(a.num * 8u);  // FName = 8 bytes
  return core::SafeCopy(x.data(), reinterpret_cast<const void*>(a.data), x.size()) &&
         core::SafeCopy(y.data(), reinterpret_cast<const void*>(b.data), y.size()) && x == y;
}
std::string ClipList(const std::vector<uintptr_t>& sets, size_t max_names) {
  std::string out;
  size_t count = 0;
  for (uintptr_t set : sets)
    ForEachClip(set, [&](int32_t name, bool additive) {
      if (++count > max_names) return;
      out += (out.empty() ? "" : " ") + ue::names::Get(name) + (additive ? "(+)" : "");
    });
  if (count > max_names) out += " ... (" + std::to_string(count) + " in all)";
  return out;
}

// The particle system inside an effect: the effect itself, or the first one found in what it
// is made of (XEffectMultiple.Effects, the selectors' branches; a third-person branch first).
uintptr_t FindParticle(uintptr_t effect, int depth, uint8_t& group) {
  if (depth > 5 || !obj::IsValid(effect)) return 0;
  const uintptr_t cls = obj::ClassOf(effect);
  if (!rf::IsA(cls, r.effect_cls)) return 0;
  if (r.particle_cls && rf::IsA(cls, r.particle_cls)) {
    const uintptr_t ps = ue::RPtr(effect + static_cast<uintptr_t>(r.particle_system.offset));
    if (!obj::IsValid(ps) || !rf::IsA(obj::ClassOf(ps), r.psys_cls)) return 0;
    uint8_t g = 0;
    if (r.particle_group.offset > 0 && core::SafeRead(effect + static_cast<uintptr_t>(r.particle_group.offset), g) &&
        g < 3)  // EmitterPool.EParticleSystemGroup: GroupA..GroupC, then EPSG_MAX
      group = g;
    return ps;
  }
  std::vector<uintptr_t> first, rest;
  rf::ForEachProp(cls, true, [&](const Prop& p) {
    if (p.offset <= 0) return true;
    if (p.type == "ObjectProperty") {
      const uintptr_t child = ue::RPtr(effect + static_cast<uintptr_t>(p.offset));
      if (!child || child == effect) return true;
      if (Contains(p.name, "FirstPerson")) return true;
      (Contains(p.name, "ThirdPerson") ? first : rest).push_back(child);
    } else if (p.type == "ArrayProperty" && p.name == "Effects") {
      ue::TArrayRaw arr{};
      if (core::SafeRead(effect + static_cast<uintptr_t>(p.offset), arr) && arr.data && arr.num <= 16 &&
          arr.max >= arr.num)
        for (uint32_t i = 0; i < arr.num; ++i) rest.push_back(ue::RPtr(arr.data + i * 4));
    }
    return true;
  });
  for (const auto* list : {&first, &rest})
    for (uintptr_t child : *list)
      if (const uintptr_t ps = FindParticle(child, depth + 1, group)) return ps;
  return 0;
}

Gear ResolveGear(const std::string& weapon) {
  Gear g;
  g.weapon = weapon;
  const auto fail = [&](const char* why) {
    g.why = why;
    return g;
  };
  if (r.tp_arch.offset <= 0 || r.model_mesh.offset <= 0 || r.comp_mesh.offset <= 0)
    return fail("the game's third-person weapon models cannot be read");
  const uintptr_t w = obj::FindByPath(weapon.c_str());
  if (!obj::IsValid(w) || !rf::IsA(obj::ClassOf(w), r.weapon_cls)) return fail("that weapon is not loaded here");
  const uintptr_t model = ue::RPtr(w + static_cast<uintptr_t>(r.tp_arch.offset));
  if (!obj::IsValid(model) || !rf::IsA(obj::ClassOf(model), r.model_cls)) return fail("it has no third-person model");
  g.model = model;
  if (uint8_t type = 0xFF; r.weapon_type.offset > 0 && core::SafeRead(w + static_cast<uintptr_t>(r.weapon_type.offset), type) &&
                           type < 16)
    g.weapon_type = type;
  const uintptr_t comp = ue::RPtr(model + static_cast<uintptr_t>(r.model_mesh.offset));
  const uintptr_t mesh = obj::IsValid(comp) ? ue::RPtr(comp + static_cast<uintptr_t>(r.comp_mesh.offset)) : 0;
  if (!obj::IsValid(mesh) || obj::NameOf(obj::ClassOf(mesh)) != "SkeletalMesh")
    return fail("its third-person model has no mesh");
  g.mesh = mesh;
  // The socket on the holder: the one for "in the hand" where the model has it, else the plain one.
  if (r.equipped_socket.offset > 0 && r.model_tp_cls && rf::IsA(obj::ClassOf(model), r.model_tp_cls))
    core::SafeRead(model + static_cast<uintptr_t>(r.equipped_socket.offset), g.socket);
  if (g.socket[0] <= 0 || ue::names::Get(g.socket[0]) == "None")
    if (r.model_socket.offset > 0) core::SafeRead(model + static_cast<uintptr_t>(r.model_socket.offset), g.socket);
  if (g.socket[0] <= 0 || ue::names::Get(g.socket[0]) == "None") return fail("its model names no socket to hold it by");
  if (r.model_muzzle.offset > 0) core::SafeRead(model + static_cast<uintptr_t>(r.model_muzzle.offset), g.muzzle);
  if (g.muzzle[0] > 0 && ue::names::Get(g.muzzle[0]) == "None") g.muzzle[0] = g.muzzle[1] = 0;
  if (r.model_flash.offset > 0 && r.flash_visual >= 0 && r.effect_cls && r.particle_system.offset > 0)
    g.flash = FindParticle(
        ue::RPtr(model + static_cast<uintptr_t>(r.model_flash.offset) + static_cast<uintptr_t>(r.flash_visual)), 0,
        g.flash_group);
  // The holder's own clips for this weapon: only from sets made for the body's rig.
  const uintptr_t body_set = obj::FindByPath(kBodySet);
  if (r.model_sets.offset > 0 && r.animset_cls) {
    ue::TArrayRaw sets{};
    if (core::SafeRead(model + static_cast<uintptr_t>(r.model_sets.offset), sets) && sets.data && sets.num <= 16 &&
        sets.max >= sets.num)
      for (uint32_t i = 0; i < sets.num; ++i) {
        const uintptr_t set = ue::RPtr(sets.data + i * 4);
        if (!obj::IsValid(set) || !rf::IsA(obj::ClassOf(set), r.animset_cls)) continue;
        if (SameRig(set, body_set)) {
          g.owner_sets.push_back(set);
        } else {
          LOG_INFO("[side] %s: holder's clip set %s is not for the stand-in's rig, not used",
                   actions::ShortName(weapon).c_str(), obj::PathOf(set).c_str());
        }
      }
  }
  const auto named = [&](const int offsets[3], uintptr_t& in) -> int32_t {
    for (int i = 0; i < 3; ++i) {
      if (offsets[i] < 0) continue;
      const int32_t name = ue::RI32(model + static_cast<uintptr_t>(offsets[i]));
      if (name <= 0 || ue::names::Get(name) == "None") continue;
      if (const uintptr_t set = SetWithClip(g.owner_sets, name)) {
        in = set;
        return name;
      }
    }
    return -1;
  };
  if (!g.owner_sets.empty()) {
    g.clip_fire = named(r.clip_fire, g.set_fire);
    if (g.clip_fire < 0) g.clip_fire = PickClip(g.owner_sets, {"Fire", "Shoot", "Attack"}, &g.set_fire);
    g.clip_reload = named(r.clip_reload, g.set_reload);
    if (g.clip_reload < 0) g.clip_reload = PickClip(g.owner_sets, {"Reload"}, &g.set_reload);
    g.clip_cast = PickClip(g.owner_sets, {"Vigor", "Plasmid", "Cast", "Throw", "Grenade"}, &g.set_cast);
  }
  g.ok = true;
  return g;
}

void ResolveWantedGear() {
  std::vector<std::string> wanted;
  {
    std::lock_guard lock(g_mu);
    wanted.swap(g_gear_wanted);
  }
  for (const std::string& weapon : wanted) {
    const Gear g = ResolveGear(weapon);
    if (g.ok) {
      std::string sets;
      for (uintptr_t set : g.owner_sets) sets += (sets.empty() ? "" : ", ") + obj::PathOf(set);
      LOG_INFO("[side] how to show %s: type %d, model %s, mesh %s, held by socket '%s', muzzle '%s', flash %s, holder's clip "
               "sets [%s], fire clip '%s', reload clip '%s', cast clip '%s'",
               weapon.c_str(), g.weapon_type, obj::PathOf(g.model).c_str(), obj::PathOf(g.mesh).c_str(),
               ue::names::Get(g.socket[0]).c_str(), g.muzzle[0] > 0 ? ue::names::Get(g.muzzle[0]).c_str() : "",
               g.flash ? obj::PathOf(g.flash).c_str() : "(none found)", sets.c_str(),
               g.clip_fire >= 0 ? ue::names::Get(g.clip_fire).c_str() : "",
               g.clip_reload >= 0 ? ue::names::Get(g.clip_reload).c_str() : "",
               g.clip_cast >= 0 ? ue::names::Get(g.clip_cast).c_str() : "");
      if (!g.owner_sets.empty())
        LOG_INFO("[side] clips a holder of %s has: %s", actions::ShortName(weapon).c_str(),
                 ClipList(g.owner_sets, 60).c_str());
    } else {
      SetLast("%s cannot be shown in the other player's hand: %s", actions::ShortName(weapon).c_str(), g.why.c_str());
    }
    std::lock_guard lock(g_mu);
    if (g_gear.size() > 64) g_gear.clear();
    g_gear[weapon] = g;
  }
}

// The swing clip: from the game's male melee set (its thugs' swings), which the hub has loaded.
constexpr const char* kMeleeSet = "GenMale_Melee_Animations.GenMale_ME_Melee_AnimSet";
void ResolveMeleeClip(ULONGLONG now) {
  static ULONGLONG next = 0;
  static int tries = 0;
  {
    std::lock_guard lock(g_mu);
    if (g_melee_clip.resolved && obj::IsValid(g_melee_clip.set)) return;
  }
  if (now < next || tries >= 30 || !r.animset_cls) return;
  next = now + 5000;
  ++tries;
  MeleeClip m;
  const uintptr_t set = obj::FindByPath(kMeleeSet);
  if (obj::IsValid(set) && rf::IsA(obj::ClassOf(set), r.animset_cls)) {
    if (!SameRig(set, obj::FindByPath(kBodySet))) {
      if (tries == 1) LOG_INFO("[side] %s is not for the stand-in's rig (or the body's set is not loaded): no swing clip", kMeleeSet);
    } else {
      m.set = set;
      m.clip = PickClip({set}, {"Attack", "Swing", "Melee", "Strike", "Hit", ""});
      m.resolved = m.clip >= 0;
      if (m.resolved)
        LOG_INFO("[side] melee swings are shown with clip '%s' of %s (it has: %s)", ue::names::Get(m.clip).c_str(),
                 kMeleeSet, ClipList({set}, 40).c_str());
    }
  }
  std::lock_guard lock(g_mu);
  g_melee_clip = m;
}

// ---- money ----------------------------------------------------------------------------------
// Guarded by g_mu.
money::Ledger g_ledger;
bool g_wallet_known = false;
uintptr_t g_wallet_addr = 0;
int32_t g_balance = 0;
uint32_t g_money_seq = 0;
bool g_host_mode_known = false;
uint8_t g_host_mode = 0;
int32_t g_other_wallet = -1;
int32_t g_last_added = 0;
uint32_t g_last_added_ms = 0;
bool g_announce_money = false;
std::atomic<bool> g_money_queued{false};
std::atomic<bool> g_money_off{false};  // a write did not hold: left alone for this run of the game
// Until then (GetTickCount64) a change of our wallet is not income: the game loads, restarts
// an arena or respawns us, and sets the wallet back to what a checkpoint held.
std::atomic<ULONGLONG> g_money_quiet_until{0};
constexpr ULONGLONG kMoneyQuietMs = 4000;
// Our own income counts (and is told to the other PC) kOwnHoldMs after it was seen. If the game
// turns out to be loading or restarting in that time, it was a checkpoint's wallet coming
// back, not income, and is dropped. Guarded by g_mu.
struct OwnGain {
  int32_t amount = 0;
  ULONGLONG at = 0;
};
std::vector<OwnGain> g_own_held;
constexpr ULONGLONG kOwnHoldMs = 1200;

uint8_t ModeNow() {  // g_mu held
  return money::EffectiveMode(g_we_host, g_money_mode, g_host_mode_known, g_host_mode);
}

void SendMoney(int32_t delta, int32_t balance) {  // g_mu held
  proto::Money m;
  m.seq = ++g_money_seq;
  m.mode = g_money_mode;
  m.delta = delta;
  m.balance = balance;
  Send(proto::Encode(m), true);
}

// Where our wallet is right now. 0 = not known (no controller, no character).
uintptr_t WalletAddr(uintptr_t pc) {
  if (!r.wallet_ok || !obj::IsValid(pc) || !rf::IsA(obj::ClassOf(pc), r.pc_cls)) return 0;
  const uintptr_t def = ue::RPtr(pc + static_cast<uintptr_t>(r.cur_def.offset));
  return def > 0x10000 ? def + static_cast<uintptr_t>(r.money.offset) : 0;
}

// Game thread (gt::Post): reads our wallet, reports what our own game did to it, and adds what
// is due from the other player's income. The read and the write are in one place so that our
// own addition is never taken for income.
void MoneyStep() {
  core::crash::last = "side.money";
  g_money_queued = false;
  if (g_money_off) return;
  const uintptr_t addr = WalletAddr(g_pc);
  int32_t now_balance = 0;
  std::lock_guard lock(g_mu);
  if (!addr || !core::SafeRead(addr, now_balance) || !money::PlausibleBalance(now_balance)) {
    g_wallet_known = false;
    return;
  }
  const uint32_t now = net::NowMs();
  const ULONGLONG tick = GetTickCount64();
  const bool quiet = !g_pawn.load() || tick < g_money_quiet_until.load();
  if (quiet && !g_own_held.empty()) {
    int64_t dropped = 0;
    for (const OwnGain& g : g_own_held) dropped += g.amount;
    g_own_held.clear();
    LOG_INFO("[money] %lld that came into our wallet just before a load, restart or respawn is not counted as income",
             static_cast<long long>(dropped));
  }
  if (!g_wallet_known || addr != g_wallet_addr) {
    // A new wallet (first look, a new map): a baseline, not income.
    LOG_INFO("[money] our wallet: %d Silver Eagles (compare with the game's own counter)", now_balance);
    g_wallet_known = true;
    g_wallet_addr = addr;
    g_balance = now_balance;
    g_announce_money = true;
  } else if (now_balance != g_balance && quiet) {
    LOG_INFO("[money] our wallet went from %d to %d while loading, restarting or respawning: taken as it is, not as "
             "income or spending", g_balance, now_balance);
    g_balance = now_balance;
    g_announce_money = true;
  } else if (now_balance != g_balance) {
    const int32_t delta = now_balance - g_balance;
    g_balance = now_balance;
    const uint8_t mode = ModeNow();
    if (g_connected)
      LOG_INFO("[money] our game %s %d (wallet %d)%s", delta > 0 ? "paid" : "took", delta > 0 ? delta : -delta,
               now_balance, mode == proto::kMoneySharedIncome ? "" : "; not shared");
    if (g_connected && mode == proto::kMoneySharedIncome) {
      if (delta > 0) {
        g_own_held.push_back({delta, tick});  // counted below, once it has aged
      } else {
        g_ledger.Local(delta, now);
        SendMoney(delta, now_balance);
      }
    }
  }
  while (!g_own_held.empty() && tick - g_own_held.front().at >= kOwnHoldMs) {
    const int32_t amount = g_own_held.front().amount;
    g_own_held.erase(g_own_held.begin());
    if (!g_connected || ModeNow() != proto::kMoneySharedIncome) continue;
    g_ledger.Local(amount, now);
    SendMoney(amount, g_balance);
  }
  if (g_announce_money && g_connected) {
    g_announce_money = false;
    SendMoney(0, g_balance);
  }
  if (!g_connected || ModeNow() != proto::kMoneySharedIncome) return;
  const int32_t due = g_ledger.Due(now);
  if (due <= 0) return;
  const int64_t want = static_cast<int64_t>(g_balance) + due;
  int32_t check = 0;
  if (want > money::kMaxBalance) {
    g_ledger.Unpay(due);
    LOG_WARN("[money] %d from the other player's income not added: the wallet would pass %d", due, money::kMaxBalance);
    return;
  }
  if (!core::SafeWrite(addr, static_cast<int32_t>(want)) || !core::SafeRead(addr, check) ||
      check != static_cast<int32_t>(want)) {
    g_ledger.Unpay(due);
    g_money_off = true;
    LOG_ERROR("[money] adding %d to the wallet did not hold (wanted %lld, it reads %d): money is left alone from now on",
              due, static_cast<long long>(want), check);
    return;
  }
  g_balance = check;
  g_last_added = due;
  g_last_added_ms = now;
  LOG_INFO("[money] +%d from the other player's income (wallet %d -> %d). The game's own counter shows it at its "
           "next change.", due, check - due, check);
}

void HandleMoney(const proto::Money& m, uint32_t recv_ms) {
  std::lock_guard lock(g_mu);
  g_other_wallet = m.balance;
  if (!g_we_host && (!g_host_mode_known || g_host_mode != m.mode)) {
    g_host_mode_known = true;
    g_host_mode = m.mode;
    LOG_INFO("[money] the host's setting rules: %s%s", money::ModeName(m.mode),
             m.mode != g_money_mode ? " (ours differs)" : "");
  }
  if (m.delta == 0) return;
  const uint8_t mode = ModeNow();
  LOG_INFO("[money] the other player's game %s %d (their wallet %d)%s", m.delta > 0 ? "paid" : "took",
           m.delta > 0 ? m.delta : -m.delta, m.balance, mode == proto::kMoneySharedIncome ? "" : "; not shared");
  if (mode == proto::kMoneySharedIncome) g_ledger.Remote(m.delta, recv_ms);
}

// ---- place and lobby ------------------------------------------------------------------------
lobby::Where g_own, g_own_stable;   // sampler thread; g_own_stable: the last place that was not Loading
int g_own_wave = 0, g_own_waves = 0;
// Guarded by g_mu.
lobby::Where g_other;
int g_other_wave = 0;
lobby::Paintings g_paintings;
bool g_other_known = false;

// 0.12.0: the lobby's Play, and the armory ready-up (game/ready.h; more below).
std::atomic<bool> g_wave_ready{true};  // [Lobby] WaveReady (default 1)
// Guarded by g_mu.
bool g_play_request = false;    // the host pressed Play in the panel (the sampler thread acts on it)
bool g_go_request = false;      // the joiner pressed "Go to the host"
std::string g_play_text;        // what Play did, or why it cannot, for the panel and the corner
uint64_t g_play_tick = 0;
ready::Armory g_armory;
bool g_armory_on = false;       // ready-up applies now: both players in this arena (the sampler decides)
std::string g_armory_arena;     // our arena ("" = not in one)
std::string g_armory_off;       // an arena whose start step could not be fired: its door works as usual
ready::Wave g_other_wave_now;   // the other player's game counter, as last heard
// Sampler thread.
arena::GameWave g_own_game;           // our game's own wave counter (UpdatePlace)
ULONGLONG g_start_pending_until = 0;  // the host's Start came before our main menu was up
int g_wave_ready_sent = -1;           // the WaveReady value last sent this session (-1 = none)
std::atomic<bool> g_armory_fire_failed{false};  // game thread -> sampler

std::vector<std::string> ScanLevels() {  // sampler thread; walks every object
  std::vector<std::string> out;
  for (uintptr_t o : obj::Snapshot()) {
    if (!o || obj::ClassOf(o) != r.level_cls) continue;
    std::string name = obj::NameOf(obj::Outermost(o));
    if (name.empty() || name == "Engine") continue;
    if (std::find(out.begin(), out.end(), name) == out.end()) out.push_back(std::move(name));
  }
  return out;
}

// The name of value `v` of a UEnum (UEnum.Names is the TArray<FName> after UField, docs/offsets.md).
std::string EnumName(const char* path, uint8_t v) {
  const uintptr_t type = obj::FindByPath(path, "Enum");
  ue::TArrayRaw names{};
  if (!obj::IsValid(type) || !core::SafeRead(type + 0x2C, names) || !names.data || v >= names.num || names.num > 255 ||
      names.max < names.num)
    return "?";
  return ue::names::Get(ue::RI32(names.data + v * 8u));
}

// Whether the main menu itself is up. The menu level (XEntry_P) is also what the game passes
// through on every full reload, and it starts on a "press any key" screen: neither is the
// place for the lobby panel, which takes the mouse and the keyboard. The menu level's game
// info says when its start screen is done (XGameInfoMenu.bPressStartScreenComplete). What
// else it and its screens say is logged whenever it changes, to tell a reload from the menu
// (not seen in the game yet). Sampler thread; walks every object.
bool g_menu_up = false;       // guarded by g_mu
ULONGLONG g_menu_since = 0;   // sampler thread: when the menu level was first seen this time
bool ScanMenu(ULONGLONG now) {
  if (!g_menu_since) g_menu_since = now;
  uintptr_t game = 0;
  int screens = 0;
  uint8_t main_state = 0xFF;
  for (uintptr_t o : obj::Snapshot()) {
    if (!o) continue;
    const uintptr_t cls = obj::ClassOf(o);
    if (cls != r.menu_game_cls && cls != r.main_menu_cls) continue;
    if (obj::NameOf(o).compare(0, 9, "Default__") == 0 || obj::NameOf(obj::Outermost(o)) != lobby::kMenuMap) continue;
    if (cls == r.menu_game_cls) {
      game = o;
    } else {
      ++screens;
      if (r.main_state.offset > 0) core::SafeRead(o + static_cast<uintptr_t>(r.main_state.offset), main_state);
    }
  }
  const bool known = game && r.press_start.offset > 0;
  const bool pressed = known && Bit(game, r.press_start, r.press_start_mask);
  const bool intro = game && r.intro_started.offset > 0 && Bit(game, r.intro_started, r.intro_mask);
  const uintptr_t screen = game && r.menu_screen.offset > 0 ? ue::RPtr(game + static_cast<uintptr_t>(r.menu_screen.offset)) : 0;
  uint8_t front = 0xFF;
  if (obj::IsValid(screen) && r.front_state.offset > 0) core::SafeRead(screen + static_cast<uintptr_t>(r.front_state.offset), front);
  // Without the game info's word: a menu level that has stayed for 25 s is not a reload.
  const bool up = known ? pressed : now - g_menu_since >= 25000;
  static int last_sig = -1;
  const int sig = (known ? 1 : 0) | (pressed ? 2 : 0) | (intro ? 4 : 0) | (screen ? 8 : 0) | (front << 4) | (main_state << 12) |
                  (screens << 20) | (up ? 1 << 28 : 0);
  if (sig != last_sig) {
    last_sig = sig;
    LOG_INFO("[lobby] menu level: game info %s, start screen passed %d, intro started %d, utility screen %s, front-end "
             "state %s, main menu screens %d (state %s) => main menu %s",
             game ? "found" : "not found", pressed, intro, screen ? "there" : "none",
             front == 0xFF ? "?" : EnumName("XCore.XUIUtils.EFrontEndMatineeState", front).c_str(), screens,
             main_state == 0xFF ? "?" : EnumName("XCore.XMainMenu.EXMainMenuState", main_state).c_str(),
             up ? "up" : "not up");
  }
  return up;
}

void LoadPaintings() {
  const std::wstring ini = IniPath();
  std::lock_guard lock(g_mu);
  // The ini first (spots really used), then the table's guesses for the rest.
  for (const wchar_t* arena : {L"ZEP", L"BW", L"EMP", L"TWN"}) {
    wchar_t buf[256] = {};
    GetPrivateProfileStringW(L"Lobby", (std::wstring(L"Painting_") + arena).c_str(), L"", buf, 255, ini.c_str());
    std::string value, name;
    for (const wchar_t* c = buf; *c; ++c) value += *c < 0x80 ? static_cast<char>(*c) : '?';
    for (const wchar_t* c = arena; *c; ++c) name += static_cast<char>(*c);
    lobby::Painting p;
    if (lobby::FromIni(name, value, p)) g_paintings.Learn(p);
  }
  const size_t seen = g_paintings.list.size();
  for (const lobby::ArenaInfo& a : lobby::kArenas) g_paintings.Learn(lobby::GuessPainting(a));
  LOG_INFO("[lobby] paintings: %zu known from earlier sessions, %zu from the arena table", seen,
           g_paintings.list.size() - seen);
}

// Is the GO TO button `target` disabled in our game (an arena not unlocked yet)? 1 locked, 0 open,
// -1 cannot tell (not loaded, or not a reactive actor). Sampler thread, guarded reads only.
// XReactiveActor.bUseDisabled: False = the button can be used (docs/recon/arenas.md, the Transition
// levels' Kismet enables it when the arena is bought). The bit is found by reflection on the
// actor's own class.
int PaintingLocked(const std::string& target) {
  static std::string last_target;
  static uintptr_t button = 0, button_cls = 0, mask = 0;
  static Prop flag;
  if (target.empty()) return -1;
  if (target != last_target || !obj::IsValid(button)) {
    last_target = target;
    button = obj::FindByPath(target.c_str());
    if (!obj::IsValid(button)) {
      button = 0;
      return -1;
    }
  }
  const uintptr_t cls = obj::ClassOf(button);
  if (cls != button_cls) {
    button_cls = cls;
    uint32_t m = 0;
    if (!rf::FindBool(cls, "bUseDisabled", flag, m) || flag.offset <= 0) {
      flag = Prop{};
      m = 0;
      LOG_WARN("[lobby] %s has no bUseDisabled: cannot tell if its arena is locked", target.c_str());
    }
    mask = m;
  }
  uint32_t v = 0;
  if (!mask || !core::SafeRead(button + static_cast<uintptr_t>(flag.offset), v)) return -1;
  return (v & mask) ? 1 : 0;
}

void SavePainting(const lobby::Painting& p) {
  const std::string value = lobby::ToIni(p);
  const std::wstring key = L"Painting_" + std::wstring(p.arena.begin(), p.arena.end());
  if (!WritePrivateProfileStringW(L"Lobby", key.c_str(), std::wstring(value.begin(), value.end()).c_str(),
                                  IniPath().c_str()))
    LOG_WARN("[lobby] could not save the painting of arena %s to the ini", p.arena.c_str());
}

// What our controller is using, or could use, right now.
struct UseState {
  bool using_now = false;
  std::string target;  // full path of ButtonUseTarget ("" = none)
  int32_t pitch = 0, yaw = 0;
};
std::string UseTargetPath(uintptr_t pc) {  // any thread; guarded reads
  if (r.use_target.offset <= 0 || !obj::IsValid(pc) || !rf::IsA(obj::ClassOf(pc), r.pc_cls)) return "";
  const uintptr_t target = ue::RPtr(pc + static_cast<uintptr_t>(r.use_target.offset));  // FScriptInterface.Object
  return obj::IsValid(target) ? obj::PathOf(target) : std::string();
}
UseState ReadUse(const PlayerSnapshot& s) {
  static uintptr_t last_ptr = 0;
  static std::string last_path;
  UseState u;
  if (!s.has_pc || r.use_target.offset <= 0 || !obj::IsValid(s.pc) || !rf::IsA(obj::ClassOf(s.pc), r.pc_cls)) return u;
  const uintptr_t target = ue::RPtr(s.pc + static_cast<uintptr_t>(r.use_target.offset));
  if (target != last_ptr) {
    last_ptr = target;
    last_path = obj::IsValid(target) ? obj::PathOf(target) : std::string();
  }
  u.target = obj::IsValid(target) ? last_path : std::string();
  u.using_now = Bit(s.pc, r.using_use, r.using_mask);
  int32_t rot[3] = {};
  if (r.priv_rot.offset > 0 && core::SafeRead(s.pc + static_cast<uintptr_t>(r.priv_rot.offset), rot)) {
    u.pitch = rot[0];
    u.yaw = rot[1];
  }
  return u;
}

// The last thing our player could use in the hub (its ButtonUseTarget), and from where
// (sampler thread). 2026-12-14, first run in the game: the game clears ButtonUseTarget within
// 0.5 s of StartUsingButtonUseTarget, and bIsUsingButtonUseTarget was never seen set, so
// "using AND target" never held and nothing was learned. Now the last target seen counts, if the
// arena loads soon after and the target lies in that arena's transition level.
constexpr ULONGLONG kLearnWindowMs = 12000;
struct LastUse {
  bool any = false;
  ULONGLONG at = 0;
  std::string target;
  lobby::Spot spot;
} g_last_use;

lobby::Follow g_follow_run;  // sampler thread
// Where the host last said it went (sampler thread). Tried once per visit of ours to the hub:
// a joiner that reaches the hub later (still loading, just connected) follows then.
lobby::Painting g_host_goal;
bool g_host_goal_known = false;
uint32_t g_hub_visit = 0, g_goal_tried_visit = UINT32_MAX;

// Game thread: one step of following (put our player on the spot, press or release Use).
void Exec(lobby::Cmd cmd, const lobby::Spot& spot) {
  if (cmd == lobby::Cmd::None || !r.lobby_ok) return;
  gt::Post([cmd, spot] {
    core::crash::last = "side.follow";
    const uintptr_t pc = g_pc, pawn = g_pawn;
    if (!obj::IsValid(pc) || !rf::IsA(obj::ClassOf(pc), r.pc_cls)) return;
    if (cmd == lobby::Cmd::Move) {
      if (!obj::IsValid(pawn) || !rf::IsA(obj::ClassOf(pawn), r.pawn_cls)) return;
      struct {
        float x, y, z;
        int32_t section;
      } fp{spot.loc[0], spot.loc[1], spot.loc[2], spot.section};
      call::Params l(*r.set_loc);
      const int32_t rot[3] = {spot.pitch, spot.yaw, 0};
      // A 12-byte parameter (not seen) can only mean the level itself (as in game/puppet.cpp).
      const float plain[3] = {spot.loc[0], spot.loc[1], spot.loc[2]};
      const bool moved = (l.SetAt(0, fp) || (spot.section == 0 && l.SetAt(0, plain))) && call::Invoke(pawn, l);
      const bool turned = core::SafeWrite(pc + static_cast<uintptr_t>(r.priv_rot.offset), rot);
      LOG_INFO("[lobby] our player put where the host stood (%.0f %.0f %.0f, section %d, yaw %d): %s, %s", spot.loc[0],
               spot.loc[1], spot.loc[2], spot.section, spot.yaw, moved ? "moved" : "MOVE FAILED",
               turned ? "turned" : "TURN FAILED");
    } else {
      call::Params p(*(cmd == lobby::Cmd::Press ? r.start_use : r.stop_use));
      const bool ok = call::Invoke(pc, p);
      LOG_INFO("[lobby] Use %s%s", cmd == lobby::Cmd::Press ? "pressed" : "released", ok ? "" : ": CALL FAILED");
    }
  });
}

proto::Lobby GoingMsg(const lobby::Painting& p) {
  proto::Lobby m;
  m.kind = proto::LobbyKind::Going;
  m.arena = p.arena;
  m.target = p.target;
  m.section = p.spot.section;
  std::memcpy(m.loc, p.spot.loc, sizeof(m.loc));
  m.pitch = p.spot.pitch;
  m.yaw = p.spot.yaw;
  return m;
}

void SendPlace() {
  proto::Place p;
  p.kind = g_own.kind;
  p.arena = g_own.arena;
  p.wave = std::max(g_own_wave, 0);
  Send(proto::Encode(p), true);
}

// The host tells the joiner which painting leads to where the host is.
void SendGoing(const std::string& arena) {
  lobby::Painting p;
  {
    std::lock_guard lock(g_mu);
    if (const lobby::Painting* known = g_paintings.ByArena(arena)) p = *known;
  }
  p.arena = arena;  // an unknown painting still says where the host is
  Send(proto::Encode(GoingMsg(p)), true);
  LOG_INFO("[lobby] told the joiner: we are in arena %s through %s", arena.c_str(),
           p.target.empty() ? "(a painting we do not know yet)" : p.target.c_str());
}

// Our own place, every 2 s or when the map or controller changes (sampler thread).
void UpdatePlace(const PlayerSnapshot& s, ULONGLONG now) {
  static ULONGLONG next = 0;
  static std::string last_map;
  static bool last_pc = false;
  const arena::GameWave gw = s.has_pc ? arena::ReadGameWave(s.pc) : arena::GameWave{};
  g_own_game = gw;
  const int wave = gw.known ? gw.wave : 0;
  const bool wave_changed = wave != g_own_wave;
  if (wave < g_own_wave) g_money_quiet_until = now + kMoneyQuietMs;  // the arena starts over, or we left it
  g_own_wave = wave;
  g_own_waves = gw.known ? gw.waves : 0;
  if (now < next && s.map == last_map && s.has_pc == last_pc) {
    if (wave_changed && g_own.kind == proto::PlaceKind::Arena) SendPlace();
    return;
  }
  next = now + 2000;
  last_map = s.map;
  last_pc = s.has_pc;
  std::vector<std::string> levels;
  if (s.has_pc && s.map == lobby::kCitcMap) levels = ScanLevels();
  {
    const bool at_menu_level = s.has_pc && s.map == lobby::kMenuMap;
    if (!at_menu_level) g_menu_since = 0;
    const bool up = at_menu_level && ScanMenu(now);
    std::lock_guard lock(g_mu);
    g_menu_up = up;
  }
  const lobby::Where w = lobby::Classify(s.has_pc, s.map, levels);
  if (w == g_own) return;
  if (w.kind == proto::PlaceKind::Hub) ++g_hub_visit;
  g_own = w;
  g_money_quiet_until = now + kMoneyQuietMs;
  if (w.kind != proto::PlaceKind::Menu) {  // Ready is the lobby's: it ends when the game goes on
    std::lock_guard lock(g_mu);
    if (g_ready) g_tell_player = true;
    g_ready = false;
  }
  std::string list;
  for (const auto& l : levels) list += (list.empty() ? "" : " ") + l;
  LOG_INFO("[lobby] we are %s%s%s", lobby::Describe(w).c_str(), levels.empty() ? "" : "; levels loaded: ", list.c_str());
  SendPlace();
  if (w.kind == proto::PlaceKind::Loading || w.kind == proto::PlaceKind::Unknown) return;
  const lobby::Where before = g_own_stable;
  g_own_stable = w;
  if (w.kind != proto::PlaceKind::Arena) return;
  // Hub -> arena: what we last held Use on is this arena's painting.
  if (before.kind == proto::PlaceKind::Hub && g_last_use.any && now - g_last_use.at < kLearnWindowMs &&
      !lobby::IsTransitionOf(g_last_use.target, w.arena)) {
    LOG_INFO("[lobby] not learned: the last use target %s is not in arena %s's transition level",
             g_last_use.target.c_str(), w.arena.c_str());
  } else if (before.kind == proto::PlaceKind::Hub && g_last_use.any && now - g_last_use.at < kLearnWindowMs) {
    lobby::Painting p;
    p.arena = w.arena;
    p.target = g_last_use.target;
    p.spot = g_last_use.spot;
    bool news = false;
    {
      std::lock_guard lock(g_mu);
      news = g_paintings.Learn(p);
    }
    if (news) {
      LOG_INFO("[lobby] learned: arena %s is entered through %s (used from %.0f %.0f %.0f, section %d)", p.arena.c_str(),
               p.target.c_str(), p.spot.loc[0], p.spot.loc[1], p.spot.loc[2], p.spot.section);
      SavePainting(p);
    }
  }
  if (g_connected && g_we_host) SendGoing(w.arena);
}

void TrackUse(const PlayerSnapshot& s, const UseState& u, ULONGLONG now) {
  if (u.target.empty() || g_own.kind != proto::PlaceKind::Hub || !s.has_pawn || s.floating_section < 0 ||
      s.floating_section > proto::kMaxSection)
    return;
  g_last_use.any = true;
  g_last_use.at = now;
  g_last_use.target = u.target;
  g_last_use.spot.section = static_cast<int8_t>(s.floating_section);
  std::memcpy(g_last_use.spot.loc, s.location, sizeof(g_last_use.spot.loc));
  g_last_use.spot.pitch = u.pitch;
  g_last_use.spot.yaw = u.yaw;
}

void HandlePlayer(const proto::Player& m) {
  bool changed = false;
  {
    std::lock_guard lock(g_mu);
    const bool ready = (m.flags & proto::kPlayerReady) != 0;
    changed = !g_other_player_known || ready != g_other_ready;
    g_other_name = CleanName(m.name);
    g_other_ready = ready;
    g_other_player_known = true;
  }
  // The name itself stays out of the log.
  if (changed)
    LOG_INFO("[lobby] the other player (%s) is %s", m.name.empty() ? "no name given" : "name given",
             (m.flags & proto::kPlayerReady) ? "ready" : "not ready");
}

void OnHostStart(ULONGLONG now);  // below

void HandleLobby(const proto::Lobby& m, bool we_host, uint32_t now_ms) {
  if (m.kind == proto::LobbyKind::WaveReady) {
    const bool here = g_own.kind == proto::PlaceKind::Arena && m.arena == g_own.arena;
    {
      std::lock_guard lock(g_mu);
      g_armory.Other(here ? m.wave : 0);
    }
    LOG_INFO("[lobby] the other player is %s (arena %s, wave counter %d)%s",
             m.wave ? "ready for the next wave" : "not ready for a wave", m.arena.empty() ? "-" : m.arena.c_str(),
             m.wave, here || !m.wave ? "" : "; not our arena, ignored");
    return;
  }
  if (m.kind == proto::LobbyKind::Start) {
    if (we_host) return;  // only the host starts
    LOG_INFO("[lobby] the host pressed Play");
    OnHostStart(GetTickCount64());
    return;
  }
  if (m.kind == proto::LobbyKind::Ask) {
    if (we_host)
      SetNotice("The other player would like to go to " + lobby::ArenaLabel(m.arena) +
                ": take that painting to go there together");
    return;
  }
  if (we_host) return;  // only the host leads
  lobby::Painting p;
  p.arena = m.arena;
  p.target = m.target;
  p.spot.section = m.section;
  std::memcpy(p.spot.loc, m.loc, sizeof(p.spot.loc));
  p.spot.pitch = m.pitch;
  p.spot.yaw = m.yaw;
  // The host's mod may only know the table's guess too (it says the same spot), or no painting at
  // all (an empty target): then the table's guess is ours as well.
  if (const lobby::ArenaInfo* info = lobby::FindArena(p.arena)) {
    const lobby::Painting guess = lobby::GuessPainting(*info);
    if (p.target.empty() || (p.target == guess.target && lobby::SameSpot(p.spot, guess.spot))) p = guess;
  }
  bool news = false;
  {
    std::lock_guard lock(g_mu);
    news = !p.target.empty() && g_paintings.Learn(p);
    // Only a guess from the host: a spot really used on this PC for the same button is better.
    if (const lobby::Painting* own = g_paintings.ByArena(p.arena); p.guessed && own && own->target == p.target) p = *own;
  }
  if (news && !p.guessed) {
    LOG_INFO("[lobby] learned from the host: arena %s is entered through %s", p.arena.c_str(), p.target.c_str());
    SavePainting(p);
  }
  g_host_goal = p;
  g_host_goal_known = true;
  g_goal_tried_visit = UINT32_MAX;  // a new word from the host: try (again) from where we are
  (void)now_ms;
}

// The joiner goes where the host went: once per visit to the hub, while the host is there.
void MaybeFollow(bool connected, bool we_host, uint32_t now_ms) {
  if (!connected || we_host || !g_host_goal_known || g_follow_run.Busy() || g_goal_tried_visit == g_hub_visit) return;
  const lobby::Painting& p = g_host_goal;
  {
    std::lock_guard lock(g_mu);
    // The host has left that arena again: nothing to follow.
    if (g_other_known && g_other.kind != proto::PlaceKind::Loading &&
        !(g_other.kind == proto::PlaceKind::Arena && g_other.arena == p.arena)) {
      g_host_goal_known = false;
      return;
    }
  }
  if (g_own.kind == proto::PlaceKind::Arena && g_own.arena == p.arena) {
    g_goal_tried_visit = g_hub_visit;
    return SetNotice("");
  }
  if (g_own.kind == proto::PlaceKind::Menu) {
    g_goal_tried_visit = g_hub_visit;
    return SetNotice("The host is in Clash in the Clouds, " + lobby::ArenaLabel(p.arena) +
                     ": press \"Go to the host\" in the co-op lobby (or start it from the game's menu)");
  }
  if (g_own.kind != proto::PlaceKind::Hub) return;  // loading, or another arena: wait for the hub
  const std::string label = lobby::ArenaLabel(p.arena);
  if (!g_follow) {
    g_goal_tried_visit = g_hub_visit;
    return SetNotice("The host went to " + label + ". Following is switched off: take the same painting");
  }
  if (!r.lobby_ok) {
    g_goal_tried_visit = g_hub_visit;
    return SetNotice("The host went to " + label + ": take the same painting (the mod cannot do it here)");
  }
  // An arena still locked in our game: say so, and look again every 2 s while we stay in the hub
  // (the player may buy it now). Its button would not take us there, and the mod never buys it.
  static uint32_t next_look = 0;
  static bool told_locked = false;
  if (static_cast<int32_t>(now_ms - next_look) < 0) return;
  next_look = now_ms + 2000;
  const lobby::ArenaInfo* info = lobby::FindArena(p.arena);
  const int locked = info ? PaintingLocked(info->go) : -1;
  if (locked == 1) {
    if (!told_locked) {
      told_locked = true;
      LOG_INFO("[lobby] the host went to arena %s; it is locked in our game (its GO TO button is disabled)",
               p.arena.c_str());
      SetFollowText("waiting: " + label + " is still locked in your game");
    }
    return SetNotice(lobby::LockedNotice(p.arena));
  }
  if (told_locked) {
    told_locked = false;
    LOG_INFO("[lobby] arena %s is open in our game now: following the host", p.arena.c_str());
  }
  g_goal_tried_visit = g_hub_visit;
  const lobby::Cmd cmd = g_follow_run.Start(p, g_own, now_ms);
  if (g_follow_run.step == lobby::Step::Failed) {
    SetFollowText("not following the host to " + label + ": " + g_follow_run.why);
    return SetNotice("The host went to " + label + ": take the same painting");
  }
  LOG_INFO("[lobby] following the host to arena %s through %s (%s spot%s)", p.arena.c_str(), p.target.c_str(),
           p.guessed ? "the table's guessed" : "a used", locked == 0 ? ", button open" : ", button state unknown");
  SetFollowText("following the host to " + label);
  SetNotice("");
  Exec(cmd, p.spot);
}

void HandlePlace(const proto::Place& m, bool we_host) {
  lobby::Where w{m.kind, m.arena};
  bool changed = false;
  {
    std::lock_guard lock(g_mu);
    changed = !g_other_known || w != g_other;
    g_other = w;
    g_other_wave = m.wave;
    g_other_known = true;
  }
  if (!changed) return;
  LOG_INFO("[lobby] the other player is %s", lobby::Describe(w, m.wave).c_str());
  const bool other_in_citc = w.kind == proto::PlaceKind::Hub || w.kind == proto::PlaceKind::Arena;
  if (!we_host && other_in_citc && g_own.kind == proto::PlaceKind::Menu)
    SetNotice("The host is in Clash in the Clouds: press \"Go to the host\" in the co-op lobby (or start it from "
              "the game's menu)");
  else if (we_host && w.kind == proto::PlaceKind::Arena && g_own.kind == proto::PlaceKind::Hub)
    SetNotice("The other player is in " + lobby::ArenaLabel(w.arena) + " without you");
  else if (w == g_own || w.kind == proto::PlaceKind::Loading)
    SetNotice("");
}

// ---- 0.12.0: the lobby's Play, and the armory ready-up: the game thread's part -----------------

void SetPlayText(const std::string& text) {
  {
    std::lock_guard lock(g_mu);
    if (g_play_text == text) return;
    g_play_text = text;
    g_play_tick = GetTickCount64();
  }
  if (!text.empty()) LOG_INFO("[lobby] play: %s", text.c_str());
}

ready::Wave WaveOf(const arena::GameWave& g) {
  ready::Wave w;
  w.known = g.known;
  w.active = g.active;
  w.wave = g.wave;
  w.left = g.left;
  return w;
}

// Game thread, from OnUse: our player uses the armory door. True: the use goes through. The door
// is told by its path, class and archetype (ready::ArmoryDoorArena); everything else passes.
bool ArmoryDoor(uintptr_t pc, const std::string& target) {
  if (target.find("_Armory_Game.") == std::string::npos || r.use_target.offset <= 0) return true;
  const uintptr_t door = ue::RPtr(pc + static_cast<uintptr_t>(r.use_target.offset));
  if (!obj::IsValid(door)) return true;
  const uintptr_t arch = r.archetype.offset > 0 ? ue::RPtr(door + static_cast<uintptr_t>(r.archetype.offset)) : 0;
  const std::string arena = ready::ArmoryDoorArena(target, obj::NameOf(obj::ClassOf(door)),
                                                   obj::IsValid(arch) ? obj::PathOf(arch) : std::string());
  if (arena.empty()) return true;
  const ready::Wave w = WaveOf(arena::ReadGameWave(pc));
  const ULONGLONG now = GetTickCount64();
  ready::Door d = ready::Door::Pass;
  bool on = false;
  {
    std::lock_guard lock(g_mu);
    on = g_armory_on && g_armory_arena == arena && g_armory_off != arena;
    d = g_armory.Use(on, w, ready::OtherAhead(w, g_other_wave_now), now);
  }
  static ULONGLONG last_call = 0;
  const bool new_press = !last_call || now - last_call >= ready::kPressGapMs;
  last_call = now;
  if (new_press)
    LOG_INFO("[lobby] armory door of %s used (wave counter %d, %s, %d left): %s", arena.c_str(), w.wave,
             w.active ? "active" : "not active", w.left, on ? ready::DoorName(d) : "pass (no ready-up here)");
  return d == ready::Door::Pass || d == ready::Door::Alone;
}

// Game thread, before our controller's own Use functions run (key presses come through
// ProcessEvent): the armory door waits for both players (0.12.0); as the joiner, a known painting
// is not used but asked for.
bool OnUse(uintptr_t self, uintptr_t /*fn*/, void* /*parms*/) {
  if (self != g_pc.load() || !g_connected) return true;
  const std::string target = UseTargetPath(self);
  if (target.empty()) return true;
  if (!ArmoryDoor(self, target)) return false;
  if (g_we_host || !g_lock) return true;
  std::string arena;
  {
    std::lock_guard lock(g_mu);
    if (!lobby::BlockUse(true, true, g_paintings, target, g_other_known ? g_other : lobby::Where{}, &arena)) return true;
  }
  static ULONGLONG last_ask = 0;
  const ULONGLONG now = GetTickCount64();
  if (now - last_ask > 1500) {
    last_ask = now;
    proto::Lobby ask;
    ask.kind = proto::LobbyKind::Ask;
    ask.arena = arena;
    ask.target = target;
    Send(proto::Encode(ask), true);
    SetNotice("The host picks the arena. The host was asked to go to " + lobby::ArenaLabel(arena));
  }
  return false;
}

void InstallUseHooks() {  // sampler thread, once
  static bool done = false;
  if (done || !r.lobby_ok) return;
  done = true;
  int hooked = 0;
  for (const char* name : {"StartUsingButtonUseTarget", "XUseAnyObject", "XUseNonWeaponObject",
                           "XUseNonWeaponObjectOrReload", "XReloadOrUseNonWeaponObject", "XAllUseButtonPress",
                           "XUseObjectThatIsNotUnsubstantiated", "XUseNonWeaponObjectThatIsNotUnsubstantiated"}) {
    const int index = ue::names::IndexOf(name);
    if (index >= 0 && gt::AddEventHook(index, &OnUse) >= 0) ++hooked;
  }
  LOG_INFO("[lobby] watching %d of the controller's Use functions (a joiner's use of a known painting asks the host; "
           "the armory door waits for both players)",
           hooked);
}

// ---- options --------------------------------------------------------------------------------
void LoadOptions() {
  const std::wstring ini = IniPath();
  g_show_actions = GetPrivateProfileIntW(L"Puppet", L"ShowActions", 1, ini.c_str()) != 0;
  // Up to 0.12.0 the flash was a spawned EmitterSpawnable, which crashed the game showing the
  // stand-in inside Actor.Spawn (exe+0x574674 reading 0x88: the copied particle component
  // started with no Template; two copies on Ross's PC 2026-12-15), so 0.12.0 and 0.12.1 had it
  // off. 0.12.1 plays it from the game's own effect pool (game/puppet.cpp Flash); seen working
  // in game 2026-12-15 (about 850 shots, two copies, no crash, docs/muzzle_flash.md): on again.
  g_flash = GetPrivateProfileIntW(L"Puppet", L"MuzzleFlash", 1, ini.c_str()) != 0;
  const UINT share = GetPrivateProfileIntW(L"Money", L"Share", proto::kMoneySharedIncome, ini.c_str());
  g_money_mode = share <= proto::kLastMoneyMode ? static_cast<uint8_t>(share) : proto::kMoneySeparate;
  g_follow = GetPrivateProfileIntW(L"Lobby", L"Follow", 1, ini.c_str()) != 0;
  g_lock = GetPrivateProfileIntW(L"Lobby", L"LockPaintings", 1, ini.c_str()) != 0;
  g_panel = GetPrivateProfileIntW(L"Lobby", L"Panel", 1, ini.c_str()) != 0;
  g_wave_ready = GetPrivateProfileIntW(L"Lobby", L"WaveReady", 1, ini.c_str()) != 0;
  {
    wchar_t wide[64] = {};
    GetPrivateProfileStringW(L"Lobby", L"Name", L"", wide, 64, ini.c_str());
    std::string name;
    for (const wchar_t* c = wide; *c; ++c) name += *c >= 0x20 && *c <= 0x7E ? static_cast<char>(*c) : '?';
    std::lock_guard lock(g_mu);
    g_name = CleanName(name);
  }
  LoadPaintings();
  LOG_INFO("[side] options: show the other player's actions %d (muzzle flash %d), money %s, follow the host %d, "
           "joiner's paintings locked %d, armory ready-up %d",
           g_show_actions.load(), g_flash.load(), money::ModeName(g_money_mode), g_follow.load(), g_lock.load(),
           g_wave_ready.load());
}
void Save(const wchar_t* section, const wchar_t* key, int value) {
  if (!WritePrivateProfileStringW(section, key, std::to_wstring(value).c_str(), IniPath().c_str()))
    LOG_WARN("[side] could not save an option to the ini");
}

actions::Detector g_detector;  // sampler thread
uint32_t g_sent_fires = 0, g_sent_other = 0, g_recv_actions = 0;

// ---- 0.12.0: Play (sampler thread) -------------------------------------------------------------
bool MenuUp() {
  std::lock_guard lock(g_mu);
  return g_menu_up && g_own.kind == proto::PlaceKind::Menu;
}

// The joiner: the host pressed Play.
void OnHostStart(ULONGLONG now) {
  const bool walking = menu::GetStatus().busy;
  switch (ready::StartAction(g_follow, g_own.kind, MenuUp(), walking)) {
    case ready::OnStart::Walk:
      g_start_pending_until = 0;
      SetPlayText("the host pressed Play: starting Clash in the Clouds");
      menu::Start("the host pressed Play");
      break;
    case ready::OnStart::Wait:
      g_start_pending_until = now + ready::kStartPendingMs;
      SetPlayText("the host pressed Play: Clash in the Clouds starts once the game's main menu is up");
      break;
    default:
      g_start_pending_until = 0;
      if (!g_follow)
        SetPlayText("the host pressed Play. Following is switched off: start Clash in the Clouds from the game's menu");
      else if (!walking)
        LOG_INFO("[lobby] the host's Play is not for us now (we are %s)", lobby::Describe(g_own).c_str());
      break;
  }
}

void PlayTick(bool connected, bool hosting, ULONGLONG now) {
  bool play = false, go = false;
  {
    std::lock_guard lock(g_mu);
    play = g_play_request;
    go = g_go_request;
    g_play_request = g_go_request = false;
  }
  const bool menu_up = MenuUp();
  if (play) {
    std::string why;
    {
      std::lock_guard lock(g_mu);
      why = ready::PlayBlocked(connected, hosting, menu_up, g_ready, g_other_player_known, g_other_ready,
                               g_other_known ? g_other.kind : proto::PlaceKind::Unknown);
    }
    if (menu::GetStatus().busy) {
      LOG_INFO("[lobby] Play pressed again: the game is on its way already");
    } else if (!why.empty()) {
      SetPlayText("Play: " + why);
    } else {
      proto::Lobby m;
      m.kind = proto::LobbyKind::Start;
      Send(proto::Encode(m), true);  // first: both games start at the same moment
      SetPlayText("starting Clash in the Clouds; the other player's game does the same");
      menu::Start("we pressed Play");
    }
  }
  if (go) {
    proto::PlaceKind other = proto::PlaceKind::Unknown;
    {
      std::lock_guard lock(g_mu);
      if (g_other_known) other = g_other.kind;
    }
    if (menu::GetStatus().busy) {
      LOG_INFO("[lobby] \"Go to the host\" pressed again: the game is on its way already");
    } else if (ready::CanGoToHost(connected, hosting, menu_up, other)) {
      SetPlayText("starting Clash in the Clouds to join the host");
      menu::Start("we pressed Go to the host");
    } else {
      SetPlayText("Go to the host: the host is not in Clash in the Clouds");
    }
  }
  // A Start that came before our main menu was up.
  if (g_start_pending_until) {
    const ready::OnStart a = ready::StartAction(g_follow, g_own.kind, menu_up, menu::GetStatus().busy);
    if (!connected || a == ready::OnStart::Ignore) {
      g_start_pending_until = 0;
    } else if (a == ready::OnStart::Walk) {
      g_start_pending_until = 0;
      SetPlayText("the host pressed Play: starting Clash in the Clouds");
      menu::Start("the host pressed Play (our main menu is up now)");
    } else if (now > g_start_pending_until) {
      g_start_pending_until = 0;
      SetPlayText("the host pressed Play, but the game's main menu did not come up: start Clash in the Clouds "
                  "from the game's menu");
    }
  }
  // How the walk goes. "loading" ends once we are in Clash in the Clouds (2026-12-15: it stayed
  // on after the arrival).
  static bool loading_shown = false;
  if (loading_shown && (g_own.kind == proto::PlaceKind::Hub || g_own.kind == proto::PlaceKind::Arena)) {
    loading_shown = false;
    SetPlayText("");
  }
  static ready::Step last_step = ready::Step::Idle;
  static uint32_t last_walks = 0;
  const menu::Status ms = menu::GetStatus();
  if (ms.walks == last_walks && ms.step == last_step) return;
  last_walks = ms.walks;
  last_step = ms.step;
  switch (ms.step) {
    case ready::Step::Main: SetPlayText("starting Clash in the Clouds: the game's main menu..."); break;
    case ready::Step::Dlc: SetPlayText("starting Clash in the Clouds: the DLC screen..."); break;
    case ready::Step::Load:
    case ready::Step::Done:
      SetPlayText("loading Clash in the Clouds...");
      loading_shown = true;
      break;
    case ready::Step::Failed:
      SetPlayText("could not start Clash in the Clouds: " + ms.why +
                  (ms.message ? std::string() : std::string(". Start it from the game's menu")));
      break;
    default: break;
  }
}

// ---- 0.12.0: the armory ready-up (sampler thread) ---------------------------------------------
void ArmoryTick(bool connected) {
  const ready::Wave own = WaveOf(g_own_game);
  ready::Wave other;
  if (connected) {
    const combat::Status cs = combat::GetStatus();
    if (cs.other_game_heard) other = WaveOf(cs.other_game);
  }
  const std::string arena = g_own.kind == proto::PlaceKind::Arena ? g_own.arena : std::string();
  if (g_armory_fire_failed.exchange(false)) {
    std::lock_guard lock(g_mu);
    g_armory_off = arena;
  }
  bool on = false, fire = false;
  int own_ready = 0;
  {
    std::lock_guard lock(g_mu);
    if (arena != g_armory_arena) {  // another place: nobody is ready, and every door works again
      g_armory.Reset();
      g_armory_off.clear();
    }
    on = connected && g_wave_ready && !arena.empty() && g_armory_off != arena && g_other_known &&
         g_other.kind == proto::PlaceKind::Arena && g_other.arena == arena;
    g_armory_on = on;
    g_armory_arena = arena;
    g_other_wave_now = other;
    fire = g_armory.Tick(on, own, ready::OtherAhead(own, other));
    own_ready = g_armory.own;
  }
  if (connected && own_ready != g_wave_ready_sent) {
    proto::Lobby m;
    m.kind = proto::LobbyKind::WaveReady;
    m.arena = arena;
    m.wave = std::clamp(own_ready, 0, static_cast<int>(proto::kMaxLobbyWave));
    Send(proto::Encode(m), true);
    if (own_ready || g_wave_ready_sent > 0)
      LOG_INFO("[lobby] told the other player: %s (wave counter %d)",
               own_ready ? "we are ready for the next wave" : "we are not ready for a wave", own_ready);
    g_wave_ready_sent = own_ready;
  }
  if (!fire) return;
  kismet::Step step;
  if (!kismet::FindArmoryStart(arena, step)) {
    LOG_WARN("[lobby] both players are ready, but the armory's start step of %s was not found: its door works as "
             "usual now (use it again)", arena.c_str());
    std::lock_guard lock(g_mu);
    g_armory_off = arena;
    g_armory.Reset();
    return;
  }
  LOG_INFO("[lobby] both players are ready: starting the next wave here (%s, input %d)", step.path.c_str(), step.input);
  gt::Post([step] {
    core::crash::last = "side.armory";
    if (!kismet::Fire(step)) g_armory_fire_failed = true;
  });
}

}  // namespace

void Tick(const PlayerSnapshot& s) {
  static bool loaded = false;
  if (!loaded) {
    loaded = true;
    LoadOptions();
  }
  if (!s.ue_ready) return;
  menu::Tick(s);  // the lobby's Play (0.12.0); needs none of the names below
  if (!Resolve()) {
    net::TakeSide();  // nothing can be done with them
    return;
  }
  core::crash::last = "side.tick";
  InstallUseHooks();
  const net::Status ns = net::GetStatus();
  const bool connected = ns.phase == net::Phase::Connected;
  const ULONGLONG now = GetTickCount64();
  const uint32_t now_ms = net::NowMs();
  g_pc = s.has_pc ? s.pc : 0;
  {
    // A new body, or none: the game is loading, restarting or respawning us (see g_money_quiet_until).
    const uintptr_t pawn = s.has_pawn ? s.pawn : 0;
    if (pawn != g_pawn.load()) g_money_quiet_until = now + kMoneyQuietMs;
    g_pawn = pawn;
  }
  g_we_host = ns.hosting;

  // A new session: everything the other PC needs to know from the start, again.
  static uint32_t session = 0;
  static bool was_connected = false;
  const bool fresh = connected && (!was_connected || ns.session != session);
  if (fresh) {
    session = ns.session;
    g_connected = true;
    g_detector.Reannounce();
    {
      std::lock_guard lock(g_mu);
      g_shown = actions::Shown{};
      ++g_shown_version;
      g_ledger.Clear();
      g_own_held.clear();
      g_host_mode_known = false;
      g_other_wallet = -1;
      g_other_known = false;
      g_other = lobby::Where{};
      g_announce_money = true;
      g_other_player_known = false;
      g_other_name.clear();
      g_other_ready = false;
      g_ready = false;
      g_tell_player = true;
      g_armory.Reset();
    }
    g_wave_ready_sent = -1;  // tell the new session where we are with the armory
    g_start_pending_until = 0;
    SendPlace();
    if (ns.hosting && g_own.kind == proto::PlaceKind::Arena) SendGoing(g_own.arena);
  } else if (!connected && was_connected) {
    g_connected = false;
    {
      std::lock_guard lock(g_mu);
      g_shown = actions::Shown{};
      ++g_shown_version;
      g_ledger.Clear();
      g_own_held.clear();
      g_other_known = false;
      g_other_player_known = false;
      g_other_name.clear();
      g_other_ready = false;
      g_ready = false;
      g_armory.Reset();
    }
    g_wave_ready_sent = -1;
    g_start_pending_until = 0;
    Exec(g_follow_run.Cancel("the connection ended"), {});
    g_host_goal_known = false;
    SetNotice("");
    SetFollowText("");
  }
  was_connected = connected;
  g_connected = connected;

  // Our own weapons.
  const actions::Sample sample = ReadSample(s);
  for (const auto& o : g_detector.Update(sample, now_ms)) {
    if (!connected) continue;
    net::SendGame(proto::Encode(o.action), o.reliable);
    ++(o.action.kind == proto::ActionKind::Fire ? g_sent_fires : g_sent_other);
    if (o.action.kind != proto::ActionKind::Fire)
      LOG_INFO("[side] sent: %s %s", o.action.kind == proto::ActionKind::Equip    ? "we hold"
                                     : o.action.kind == proto::ActionKind::Reload ? "we reload"
                                     : o.action.kind == proto::ActionKind::Melee  ? "we swing"
                                                                                  : "we cast",
               o.action.weapon.empty() ? "(nothing)" : o.action.weapon.c_str());
  }

  // Where we are, and what we use.
  UpdatePlace(s, now);
  const UseState use = ReadUse(s);
  TrackUse(s, use, now);

  // What the other PC says.
  for (const auto& m : net::TakeSide()) {
    const auto type = proto::PeekType(m.data(), m.size());
    if (!type || !connected) continue;
    switch (*type) {
      case proto::Type::Action: {
        proto::Action a;
        if (!proto::Decode(m.data(), m.size(), a)) break;
        ++g_recv_actions;
        {
          std::lock_guard lock(g_mu);
          g_shown.Apply(a, m.recv_ms);
          ++g_shown_version;
        }
        if (a.kind != proto::ActionKind::Fire)
          LOG_INFO("[side] the other player %s %s", a.kind == proto::ActionKind::Equip    ? "holds"
                                                    : a.kind == proto::ActionKind::Reload ? "reloads"
                                                    : a.kind == proto::ActionKind::Melee  ? "swings"
                                                                                          : "casts",
                   a.weapon.empty() ? "(nothing)" : a.weapon.c_str());
        break;
      }
      case proto::Type::Money: {
        proto::Money mm;
        if (proto::Decode(m.data(), m.size(), mm)) HandleMoney(mm, m.recv_ms);
        break;
      }
      case proto::Type::Place: {
        proto::Place p;
        if (proto::Decode(m.data(), m.size(), p)) HandlePlace(p, ns.hosting);
        break;
      }
      case proto::Type::Lobby: {
        proto::Lobby l;
        if (proto::Decode(m.data(), m.size(), l)) HandleLobby(l, ns.hosting, now_ms);
        break;
      }
      case proto::Type::Player: {
        proto::Player pl;
        if (proto::Decode(m.data(), m.size(), pl)) HandlePlayer(pl);
        break;
      }
      default: break;
    }
  }

  // Our name and Ready, when they changed.
  if (connected) {
    proto::Player me;
    bool tell = false;
    {
      std::lock_guard lock(g_mu);
      tell = g_tell_player;
      g_tell_player = false;
      me.name = g_name;
      me.flags = g_ready ? proto::kPlayerReady : 0;
    }
    if (tell) {
      Send(proto::Encode(me), true);
      LOG_INFO("[lobby] told the other player: we are %s", me.flags ? "ready" : "not ready");
    }
  }

  // Following the host through a painting.
  MaybeFollow(connected, ns.hosting, now_ms);
  if (g_follow_run.Busy()) {
    const lobby::Cmd cmd = connected && g_follow ? g_follow_run.Tick(g_own, use.target, now_ms)
                                                 : g_follow_run.Cancel("following was switched off");
    Exec(cmd, g_follow_run.goal.spot);
    if (g_follow_run.step == lobby::Step::Done)
      SetFollowText("followed the host to " + lobby::ArenaLabel(g_follow_run.goal.arena));
    else if (g_follow_run.step == lobby::Step::Failed)
      SetFollowText("could not follow the host to " + lobby::ArenaLabel(g_follow_run.goal.arena) + ": " +
                    g_follow_run.why);
  }

  // 0.12.0: the lobby's Play, and the armory ready-up.
  PlayTick(connected, ns.hosting, now);
  ArmoryTick(connected);

  ResolveWantedGear();
  ResolveMeleeClip(now);

  // Money, 5 times a second, on the game thread.
  static ULONGLONG next_money = 0;
  if (r.wallet_ok && now >= next_money && !g_money_queued.exchange(true)) {
    next_money = now + 200;
    gt::Post(&MoneyStep);
  }

  // What the overlay shows.
  std::lock_guard lock(g_mu);
  Status& st = g_status;
  st.sampling = sample.valid;
  for (int h = 0; h < 3; ++h) {
    st.own[h] = sample.valid && sample.hand[h].present ? actions::ShortName(sample.hand[h].archetype) : "";
    st.other[h] = actions::ShortName(g_shown.weapon[h]);
  }
  st.sent_fires = g_sent_fires;
  st.sent_other = g_sent_other;
  st.recv_actions = g_recv_actions;
  st.other_doing = connected ? actions::DoingName(g_shown.At(now_ms)) : "";
  st.wallet_known = g_wallet_known;
  st.wallet = g_balance;
  st.other_wallet = connected ? g_other_wallet : -1;
  st.mode = ModeNow();
  st.mode_from_host = connected && !ns.hosting && g_host_mode_known && g_host_mode != g_money_mode;
  st.mirrored = g_ledger.mirrored;
  st.matched = g_ledger.matched;
  st.refused = g_ledger.refused;
  st.own_gained = g_ledger.own_gained;
  st.last_added = g_last_added;
  st.last_added_age_ms = g_last_added ? now_ms - g_last_added_ms : 0;
  st.own_place = lobby::Label(g_own, g_own_wave, g_own_waves);
  st.other_place = connected && g_other_known ? lobby::Label(g_other, g_other_wave) : "";
  st.notice = g_notice;
  st.follow = g_follow_text;
  st.own_name = g_name;
  st.other_name = connected ? g_other_name : "";
  st.own_ready = g_ready;
  st.other_ready = connected && g_other_ready;
  st.other_player_known = connected && g_other_player_known;
  st.own_kind = g_own.kind;
  st.menu_up = g_menu_up && g_own.kind == proto::PlaceKind::Menu;
  st.other_kind = connected && g_other_known ? g_other.kind : proto::PlaceKind::Unknown;
  st.notice_tick = g_notice_tick;
  st.follow_tick = g_follow_tick;
  st.paintings_known = static_cast<int>(g_paintings.list.size());
  st.paintings.clear();
  for (const auto& painting : g_paintings.list)
    st.paintings += (st.paintings.empty() ? "" : ", ") + painting.arena + (painting.guessed ? " (spot guessed)" : "");
  st.connected = connected;
  st.hosting = ns.hosting;
  st.last = g_last;
  // 0.12.0.
  {
    const menu::Status ms = menu::GetStatus();
    st.walking = ms.busy;
    st.walk_available = ms.available || ms.missing == "not resolved yet";
  }
  st.play = g_play_text;
  st.play_tick = g_play_tick;
  st.play_blocked = ready::PlayBlocked(connected, ns.hosting, st.menu_up, g_ready, g_other_player_known,
                                       g_other_ready, st.other_kind);
  st.can_go_to_host = ready::CanGoToHost(connected, ns.hosting, st.menu_up, st.other_kind);
  st.armory_on = g_armory_on;
  st.armory = !g_armory_on ? 0
              : g_armory.own > 0 && (g_armory.other == g_armory.own || g_armory.fired == g_armory.own) ? 3
              : g_armory.own > 0                                                                   ? 1
              : g_armory.other > 0 && g_armory.other == g_own_game.wave && !g_own_game.active       ? 2
                                                                                                   : 0;
}

uint32_t ShownVersion() { return g_shown_version; }
actions::Shown GetShown() {
  std::lock_guard lock(g_mu);
  return g_shown;
}
bool ShowActions() { return g_show_actions; }
bool MuzzleFlash() { return g_flash; }
void SetShowActions(bool on) {
  g_show_actions = on;
  Save(L"Puppet", L"ShowActions", on);
}

bool GetGear(const std::string& weapon, Gear& out) {
  if (weapon.empty()) return false;
  std::lock_guard lock(g_mu);
  const auto it = g_gear.find(weapon);
  if (it != g_gear.end()) {
    out = it->second;
    return true;
  }
  if (std::find(g_gear_wanted.begin(), g_gear_wanted.end(), weapon) == g_gear_wanted.end() && g_gear_wanted.size() < 16)
    g_gear_wanted.push_back(weapon);
  return false;
}
MeleeClip GetMeleeClip() {
  std::lock_guard lock(g_mu);
  return g_melee_clip;
}
bool BodyClipUsable(uintptr_t set, int32_t clip) {
  if (!r.ok || clip <= 0 || !obj::IsValid(set)) return false;
  const uintptr_t body = obj::FindByPath(kBodySet);
  return SameRig(set, body) && SetWithClip({set}, clip) == set;
}

uint8_t MoneyMode() { return g_money_mode; }
void SetMoneyMode(uint8_t m) {
  if (m > proto::kLastMoneyMode) m = proto::kMoneySeparate;
  g_money_mode = m;
  Save(L"Money", L"Share", m);
  std::lock_guard lock(g_mu);
  g_announce_money = true;  // tell the other PC
  g_ledger.Clear();
}

std::string PlayerName() {
  std::lock_guard lock(g_mu);
  return g_name;
}
void SetPlayerName(const std::string& name) {
  const std::string clean = CleanName(name);
  {
    std::lock_guard lock(g_mu);
    if (clean == g_name) return;
    g_name = clean;
    g_tell_player = true;
  }
  const std::wstring wide(clean.begin(), clean.end());  // ASCII only
  if (!WritePrivateProfileStringW(L"Lobby", L"Name", wide.c_str(), IniPath().c_str()))
    LOG_WARN("[side] could not save [Lobby] Name");
}
void SetReady(bool ready) {
  std::lock_guard lock(g_mu);
  if (ready == g_ready) return;
  g_ready = ready;
  g_tell_player = true;
}
bool LobbyPanel() { return g_panel; }
void SetLobbyPanel(bool on) {
  g_panel = on;
  Save(L"Lobby", L"Panel", on);
}

void Play() {
  std::lock_guard lock(g_mu);
  g_play_request = true;
}
void GoToHost() {
  std::lock_guard lock(g_mu);
  g_go_request = true;
}
bool WaveReady() { return g_wave_ready; }
void SetWaveReady(bool on) {
  g_wave_ready = on;
  Save(L"Lobby", L"WaveReady", on);
}

bool Follow() { return g_follow; }
void SetFollow(bool on) {
  g_follow = on;
  Save(L"Lobby", L"Follow", on);
}
bool LockPaintings() { return g_lock; }
void SetLockPaintings(bool on) {
  g_lock = on;
  Save(L"Lobby", L"LockPaintings", on);
}

Status GetStatus() {
  std::lock_guard lock(g_mu);
  return g_status;
}

}  // namespace it::game::side
