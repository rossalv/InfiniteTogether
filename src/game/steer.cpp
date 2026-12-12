#include "game/steer.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

#include "core/log.h"
#include "core/paths.h"
#include "core/safe_read.h"
#include "ue/mem.h"
#include "ue/objects.h"
#include "ue/reflection.h"

namespace it::game::steer {
namespace {

namespace obj = ue::objects;
namespace rf = ue::reflection;
using rf::Prop;

constexpr float kTurnBlockDeg = 180.f;      // "never": no heading is further off than this
constexpr float kNoOverride = -1.f;         // TurnToThresholdOverride's own "not set"
constexpr uint64_t kTrackerPassMs = 100;    // a suspended AI does not change its targets often
constexpr uint64_t kTurnHoldMs = 1000;      // the turn block stays this long after the last Apply
constexpr uint64_t kTurnPassMs = 500;
constexpr uint64_t kTurnScanMs = 10000;     // look for new XAction_TurnTo objects this often
constexpr uint32_t kMaxEntries = 16;        // tracker targets per tracker (2 or 3 seen in the notes)
constexpr size_t kMaxFace = 8;
constexpr size_t kMaxTurnActions = 256;     // XAction_TurnTo objects held for the turn block

struct Bit {
  Prop p;
  uint32_t mask = 0;
  bool ok() const { return mask != 0 && p.offset >= 0; }
};

// Resolved once on the sampler thread, then never changed (read from both threads).
struct Fields {
  // An object is only read or written through a field if it is of the class that declares it.
  uintptr_t actor_cls = 0, xpawn = 0, action_model_cls = 0, movement_cls = 0, tracker_cls = 0, turn_cls = 0,
            cylinder_cls = 0;
  // Pawn / Actor.
  Prop action_model;      // XPawn.ActionModel
  Prop accel;             // Actor.Acceleration
  Prop accel_rate;        // Pawn.AccelRate
  Prop section;           // Actor.XFloatingSectionIndex
  Bit crouched;           // Pawn.bIsCrouched
  Prop crouch_height;     // Pawn.CrouchHeight
  Prop cylinder;          // Pawn.CylinderComponent
  Prop collision_height;  // CylinderComponent.CollisionHeight
  // XActionModel.
  Prop movement, face, aim, look;
  // XAIMovementModel.
  Bit arrived, frozen, manual, manage, overriding;
  Prop target;       // TargetLocation (Vector)
  Prop manual_dest;  // ManualSteeringModeDestination (XFloatingPosition)
  int dest_vec = -1, dest_section = -1;  // LocalVector / SectionIndex inside it
  Prop intent, move, move_override, pedal, pedal_actual;
  // XAnimationTrackerBase.TrackTargetEntries (XAnimationTrackerTargetEntry).
  rf::StructArray entries;
  int entry_actor = -1;      // TrackTarget.TrackTargetActor
  int entry_threshold = -1;  // TurnToThresholdOverride
  int entry_handle = -1;     // Handle (4 bytes)
  // XAction_TurnTo.
  Prop turn_threshold;  // MoveDirectionTurnTresholdDeg
  // Parts that work.
  bool steer = false, gait = false, dest = false, face_part = false, threshold_part = false, turn = false,
       crouch = false;
};
Fields g_f;
std::atomic<int> g_state{0};  // 0 not resolved yet, 1 resolved, -1 gave up
std::string g_parts;          // set before g_state becomes 1

bool Ready() { return g_state.load(std::memory_order_acquire) == 1; }

std::atomic<int> g_options{-1};  // -1: read the ini first

bool IsType(const Prop& p, const char* type, int size) { return p.offset >= 0 && p.type == type && p.elem_size == size; }

// Sampler thread. FindByPath walks the object table: never from the game thread.
void Resolve() {
  static int tries = 0;
  static ULONGLONG next = 0;
  if (g_state.load(std::memory_order_acquire) != 0) return;
  const ULONGLONG now = GetTickCount64();
  if (now < next || !obj::Ready() || !rf::Ready()) return;
  next = now + 1000;
  Fields f;
  const uintptr_t actor = obj::FindByPath("Engine.Actor", "Class");
  const uintptr_t pawn = obj::FindByPath("Engine.Pawn", "Class");
  f.xpawn = obj::FindByPath("XCore.XPawn", "Class");
  if (!actor || !pawn || !f.xpawn) {  // the game is not up yet
    if (++tries >= 30) {
      LOG_WARN("[steer] Engine.Actor / Engine.Pawn / XCore.XPawn not found: copies are not steered");
      g_state.store(-1, std::memory_order_release);
    }
    return;
  }
  f.actor_cls = actor;
  f.action_model_cls = obj::FindByPath("XCore.XActionModel", "Class");
  f.movement_cls = obj::FindByPath("XCore.XAIMovementModel", "Class");
  f.tracker_cls = obj::FindByPath("XCore.XAnimationTrackerBase", "Class");
  f.turn_cls = obj::FindByPath("XCore.XAction_TurnTo", "Class");
  f.cylinder_cls = obj::FindByPath("Engine.CylinderComponent", "Class");

  // Pawn / Actor (each optional by itself).
  if (!rf::FindProp(actor, "Acceleration", f.accel) || !IsType(f.accel, "StructProperty", 12)) f.accel = {};
  if (!rf::FindProp(pawn, "AccelRate", f.accel_rate) || !IsType(f.accel_rate, "FloatProperty", 4)) f.accel_rate = {};
  if (!rf::FindProp(actor, "XFloatingSectionIndex", f.section) || !IsType(f.section, "IntProperty", 4)) f.section = {};
  if (!rf::FindBool(pawn, "bIsCrouched", f.crouched.p, f.crouched.mask)) f.crouched = {};
  f.crouch = f.crouched.ok() && f.cylinder_cls && rf::FindProp(pawn, "CrouchHeight", f.crouch_height) &&
             IsType(f.crouch_height, "FloatProperty", 4) && rf::FindProp(pawn, "CylinderComponent", f.cylinder) &&
             f.cylinder.offset >= 0 && f.cylinder.elem_size == 4 &&
             (f.cylinder.type == "ComponentProperty" || f.cylinder.type == "ObjectProperty") &&
             rf::FindProp(f.cylinder_cls, "CollisionHeight", f.collision_height) &&
             IsType(f.collision_height, "FloatProperty", 4);

  // The movement model: standing / walking.
  const bool chain = f.action_model_cls && f.movement_cls && rf::FindProp(f.xpawn, "ActionModel", f.action_model) &&
                     IsType(f.action_model, "ObjectProperty", 4) &&
                     rf::FindProp(f.action_model_cls, "MovementModel", f.movement) &&
                     IsType(f.movement, "ObjectProperty", 4);
  auto flag = [&](const char* name, Bit& b) {
    if (!rf::FindBool(f.movement_cls, name, b.p, b.mask)) b = {};
    return b.ok();
  };
  auto enum_byte = [&](const char* name, Prop& p) {
    if (!rf::FindProp(f.movement_cls, name, p) || !IsType(p, "ByteProperty", 1)) p = {};
    return p.offset >= 0;
  };
  if (chain) {
    const bool a = flag("HasArrived", f.arrived), b = flag("bMovementIsFrozen", f.frozen),
               c = flag("bManualSteeringMode", f.manual);
    f.steer = a && b && c && f.accel.offset >= 0 && rf::FindProp(f.movement_cls, "TargetLocation", f.target) &&
              IsType(f.target, "StructProperty", 12);
    // The gait part: every field, or none.
    const bool g1 = flag("bManageSmartCombatTrackPedalMoveType", f.manage),
               g2 = flag("IsOverridingDesiredMovementType", f.overriding),
               g3 = enum_byte("DesiredMovementIntention", f.intent), g4 = enum_byte("DesiredMovementType", f.move),
               g5 = enum_byte("OverrideDesiredMovementType", f.move_override),
               g6 = enum_byte("DesiredPedalType", f.pedal), g7 = enum_byte("ActualPedalType", f.pedal_actual);
    f.gait = f.arrived.ok() && g1 && g2 && g3 && g4 && g5 && g6 && g7;
    // ManualSteeringModeDestination: an XFloatingPosition {LocalVector, SectionIndex}.
    if (rf::FindProp(f.movement_cls, "ManualSteeringModeDestination", f.manual_dest) &&
        IsType(f.manual_dest, "StructProperty", 16)) {
      Prop vec, sec;
      const uintptr_t st = rf::StructOf(f.manual_dest);
      if (st && rf::FindProp(st, "LocalVector", vec) && IsType(vec, "StructProperty", 12) && vec.offset + 12 <= 16 &&
          rf::FindProp(st, "SectionIndex", sec) && IsType(sec, "IntProperty", 4) && sec.offset + 4 <= 16) {
        f.dest_vec = vec.offset;
        f.dest_section = sec.offset;
        f.dest = f.steer;
      }
    }
  }
  // Trackers.
  if (chain && f.tracker_cls && rf::FindStructArray(f.tracker_cls, "TrackTargetEntries", f.entries)) {
    auto tracker = [&](const char* name, Prop& p) {
      if (!rf::FindProp(f.action_model_cls, name, p) || !IsType(p, "ObjectProperty", 4)) p = {};
      return p.offset >= 0;
    };
    const bool has_face = tracker("FaceTracker", f.face), has_aim = tracker("AimTracker", f.aim),
               has_look = tracker("LookTracker", f.look);
    Prop target, actor_prop, threshold, handle;
    if (rf::FindProp(f.entries.elem, "TrackTarget", target) && target.offset >= 0) {
      const uintptr_t st = rf::StructOf(target);
      if (st && rf::FindProp(st, "TrackTargetActor", actor_prop) && IsType(actor_prop, "ObjectProperty", 4) &&
          target.offset + actor_prop.offset + 4 <= f.entries.elem_size)
        f.entry_actor = target.offset + actor_prop.offset;
    }
    if (rf::FindProp(f.entries.elem, "TurnToThresholdOverride", threshold) &&
        IsType(threshold, "FloatProperty", 4) && threshold.offset + 4 <= f.entries.elem_size)
      f.entry_threshold = threshold.offset;
    if (rf::FindProp(f.entries.elem, "Handle", handle) && handle.offset >= 0 && handle.elem_size == 4 &&
        handle.offset + 4 <= f.entries.elem_size)
      f.entry_handle = handle.offset;
    f.face_part = has_face && f.entry_actor >= 0;
    f.threshold_part = (has_aim || has_look) && f.entry_threshold >= 0;
  }
  // The turn action.
  f.turn = f.turn_cls && rf::FindProp(f.turn_cls, "MoveDirectionTurnTresholdDeg", f.turn_threshold) &&
           IsType(f.turn_threshold, "FloatProperty", 4);

  std::string parts;
  auto part = [&](bool on, const char* name) {
    if (!parts.empty()) parts += ' ';
    if (!on) parts += "NO-";
    parts += name;
  };
  part(f.steer, "steer");
  part(f.gait, "gait");
  part(f.dest, "manual-dest");
  part(f.face_part, "face-tracker");
  part(f.threshold_part, "turn-thresholds");
  part(f.turn, "turn-action");
  part(f.crouch, "crouch");
  part(f.section.offset >= 0, "section");
  LOG_INFO("[steer] resolved: %s", parts.c_str());
  LOG_INFO("[steer]   XPawn.ActionModel +0x%X, XActionModel.MovementModel +0x%X FaceTracker +0x%X AimTracker "
           "+0x%X LookTracker +0x%X",
           f.action_model.offset, f.movement.offset, f.face.offset, f.aim.offset, f.look.offset);
  LOG_INFO("[steer]   XAIMovementModel: HasArrived +0x%X/0x%X bMovementIsFrozen 0x%X bManualSteeringMode 0x%X "
           "manage 0x%X overriding 0x%X, TargetLocation +0x%X, ManualSteeringModeDestination +0x%X (vector +%d, "
           "section +%d), intent +0x%X move +0x%X/+0x%X pedal +0x%X/+0x%X",
           f.arrived.p.offset, f.arrived.mask, f.frozen.mask, f.manual.mask, f.manage.mask, f.overriding.mask,
           f.target.offset, f.manual_dest.offset, f.dest_vec, f.dest_section, f.intent.offset, f.move.offset,
           f.move_override.offset, f.pedal.offset, f.pedal_actual.offset);
  LOG_INFO("[steer]   TrackTargetEntries +0x%X (entry %d bytes: actor +0x%X, TurnToThresholdOverride +0x%X, "
           "Handle +0x%X), XAction_TurnTo.MoveDirectionTurnTresholdDeg +0x%X",
           f.entries.array.offset, f.entries.elem_size, f.entry_actor, f.entry_threshold, f.entry_handle,
           f.turn_threshold.offset);
  LOG_INFO("[steer]   Actor.Acceleration +0x%X XFloatingSectionIndex +0x%X, Pawn.AccelRate +0x%X bIsCrouched "
           "+0x%X/0x%X CrouchHeight +0x%X CylinderComponent +0x%X, CollisionHeight +0x%X",
           f.accel.offset, f.section.offset, f.accel_rate.offset, f.crouched.p.offset, f.crouched.mask,
           f.crouch_height.offset, f.cylinder.offset, f.collision_height.offset);
  g_f = f;
  g_parts = parts;
  g_state.store(1, std::memory_order_release);
}

// ---- guarded access ---------------------------------------------------------------------------
uintptr_t Off(uintptr_t base, int offset) { return base + static_cast<uintptr_t>(offset); }

// The object `p` of `o` points to, if it is a live object of class `cls` (or a subclass).
uintptr_t ObjField(uintptr_t o, const Prop& p, uintptr_t cls) {
  if (p.offset < 0 || !cls) return 0;
  uintptr_t v = 0;
  if (!core::SafeRead(Off(o, p.offset), v) || !v || !obj::IsValid(v) || !rf::IsA(obj::ClassOf(v), cls)) return 0;
  return v;
}

uintptr_t ActionModel(uintptr_t pawn) { return ObjField(pawn, g_f.action_model, g_f.action_model_cls); }
uintptr_t MovementModel(uintptr_t am) { return ObjField(am, g_f.movement, g_f.movement_cls); }

bool ReadBit(uintptr_t base, const Bit& b, bool& out) {
  uint32_t word = 0;
  if (!b.ok() || !core::SafeRead(Off(base, b.p.offset), word)) return false;
  out = (word & b.mask) != 0;
  return true;
}

// Several bool fields of one object, written with one read and at most one write per word
// (the movement model's bools all share one word on this build).
class Bits {
 public:
  void Add(const Bit& b, bool on) {
    if (!b.ok()) return;
    for (int i = 0; i < n_; ++i)
      if (w_[i].offset == b.p.offset) return Set(w_[i], b.mask, on);
    if (n_ == kMax) return;
    w_[n_].offset = b.p.offset;
    Set(w_[n_++], b.mask, on);
  }
  void Write(uintptr_t base) const {
    for (int i = 0; i < n_; ++i) {
      uint32_t v = 0;
      if (!core::SafeRead(Off(base, w_[i].offset), v)) continue;
      const uint32_t w = (v | w_[i].set) & ~w_[i].clear;
      if (w != v) core::SafeWrite(Off(base, w_[i].offset), w);
    }
  }

 private:
  struct Word {
    int offset = 0;
    uint32_t set = 0, clear = 0;
  };
  static void Set(Word& w, uint32_t mask, bool on) { (on ? w.set : w.clear) |= mask; }
  static constexpr int kMax = 6;
  Word w_[kMax];
  int n_ = 0;
};

void WriteByte(uintptr_t base, const Prop& p, uint8_t v) {
  uint8_t cur = 0;
  if (p.offset >= 0 && core::SafeRead(Off(base, p.offset), cur) && cur != v) core::SafeWrite(Off(base, p.offset), v);
}

void WriteVec(uintptr_t at, const float v[3]) {
  float cur[3] = {};
  if (core::SafeCopy(cur, reinterpret_cast<const void*>(at), sizeof(cur)) && std::memcmp(cur, v, sizeof(cur)) == 0)
    return;
  core::SafeWriteBytes(reinterpret_cast<void*>(at), v, 3 * sizeof(float));
}

bool ReadModel(uintptr_t mm, gait::Model& m) {
  const Fields& f = g_f;
  return f.gait && core::SafeRead(Off(mm, f.intent.offset), m.intent) &&
         core::SafeRead(Off(mm, f.move.offset), m.move) &&
         core::SafeRead(Off(mm, f.move_override.offset), m.move_override) &&
         core::SafeRead(Off(mm, f.pedal.offset), m.pedal) &&
         core::SafeRead(Off(mm, f.pedal_actual.offset), m.pedal_actual) && ReadBit(mm, f.arrived, m.arrived) &&
         ReadBit(mm, f.manage, m.manage) && ReadBit(mm, f.overriding, m.overriding);
}

void WriteModelBytes(uintptr_t mm, const gait::Model& m) {
  const Fields& f = g_f;
  WriteByte(mm, f.intent, m.intent);
  WriteByte(mm, f.move, m.move);
  WriteByte(mm, f.move_override, m.move_override);
  WriteByte(mm, f.pedal, m.pedal);
  WriteByte(mm, f.pedal_actual, m.pedal_actual);
}

// The entries of `tracker` (a live XAnimationTrackerBase): their address and count.
bool Entries(uintptr_t tracker, uintptr_t& data, uint32_t& num) {
  ue::TArrayRaw a{};
  if (!core::SafeRead(Off(tracker, g_f.entries.array.offset), a) || !a.data || a.num == 0 || a.num > a.max) return false;
  data = a.data;
  num = std::min(a.num, kMaxEntries);
  return true;
}

// ---- game-thread state ---------------------------------------------------------------------------
struct Frame {
  int steered = 0, idle = 0;
  uint32_t with_gait = 0;
};
Frame g_frame;                    // this frame so far (game thread)
uint64_t g_last_apply = 0;        // game thread
uint32_t g_starts = 0, g_stops = 0, g_face_cleared = 0;  // game thread
uint64_t g_turn_pass_at = 0;      // game thread
struct TurnSaved {
  ident::Ref ref;
  float original = 0;
};
std::unordered_map<uintptr_t, TurnSaved> g_turn_saved;  // game thread: actions we set to 180

std::mutex g_mu;                  // guards the three below
std::vector<ident::Ref> g_turn_actions;  // found by the sampler
Stats g_stats;
std::unordered_set<uint32_t> g_gaits_seen;
std::atomic<bool> g_want_turn_scan{false};

// Sampler thread: every live XAction_TurnTo (the class default object keeps its value).
void ScanTurnActions() {
  static std::unordered_map<uintptr_t, bool> is_turn;
  if (is_turn.size() > 8192) is_turn.clear();
  std::vector<ident::Ref> found;
  for (const uintptr_t o : obj::Snapshot()) {
    if (!o) continue;
    const uintptr_t c = obj::ClassOf(o);
    if (!c) continue;
    auto it = is_turn.find(c);
    if (it == is_turn.end()) it = is_turn.emplace(c, rf::IsA(c, g_f.turn_cls)).first;
    if (!it->second) continue;
    if (obj::NameOf(o).rfind("Default__", 0) == 0) continue;
    const ident::Ref ref = ident::Capture(o);
    if (ref.ptr) found.push_back(ref);
    if (found.size() >= kMaxTurnActions) break;
  }
  static size_t last = static_cast<size_t>(-1);
  if (found.size() != last) {
    last = found.size();
    LOG_INFO("[steer] %zu XAction_TurnTo object(s) for the turn block", found.size());
    for (size_t i = 0; i < found.size() && i < 8; ++i) LOG_INFO("[steer]   %s", obj::PathOf(found[i].ptr).c_str());
    if (found.size() > 8) LOG_INFO("[steer]   ... and %zu more", found.size() - 8);
  }
  std::lock_guard lock(g_mu);
  g_turn_actions = std::move(found);
}

// Game thread: no XAction_TurnTo turns a walking enemy on the spot while copies are steered.
void TurnBlock(bool on, uint64_t now) {
  const Fields& f = g_f;
  if (!on) {
    if (g_turn_saved.empty()) return;
    int restored = 0;
    for (const auto& [ptr, s] : g_turn_saved) {
      float cur = 0;
      if (!ident::Live(s.ref) || !rf::IsA(obj::ClassOf(ptr), f.turn_cls)) continue;
      // Only if it still holds our value: never undo a change that is not ours.
      if (core::SafeRead(Off(ptr, f.turn_threshold.offset), cur) && cur == kTurnBlockDeg &&
          core::SafeWrite(Off(ptr, f.turn_threshold.offset), s.original))
        ++restored;
    }
    LOG_INFO("[steer] turn block off: %d of %zu XAction_TurnTo restored", restored, g_turn_saved.size());
    g_turn_saved.clear();
    std::lock_guard lock(g_mu);
    g_stats.turn_actions = 0;
    return;
  }
  if (now - g_turn_pass_at < kTurnPassMs) return;
  g_turn_pass_at = now;
  std::vector<ident::Ref> actions;
  {
    std::lock_guard lock(g_mu);
    actions = g_turn_actions;
  }
  for (const ident::Ref& r : actions) {
    if (!ident::Live(r) || !rf::IsA(obj::ClassOf(r.ptr), f.turn_cls)) continue;
    float cur = 0;
    if (!core::SafeRead(Off(r.ptr, f.turn_threshold.offset), cur) || !std::isfinite(cur) || cur == kTurnBlockDeg)
      continue;
    auto it = g_turn_saved.find(r.ptr);
    if (it == g_turn_saved.end() || !ident::SameRef(it->second.ref, r)) {
      if (cur < 0.f || cur > 360.f) continue;  // not a threshold in degrees: leave it alone
      g_turn_saved[r.ptr] = TurnSaved{r, cur};
      static int logged = 0;  // the first few say what the game's own value is
      if (logged < 8 && ++logged)
        LOG_INFO("[steer] turn block on: %s MoveDirectionTurnTresholdDeg %.0f -> %.0f", obj::NameOf(r.ptr).c_str(),
                 cur, kTurnBlockDeg);
    }
    core::SafeWrite(Off(r.ptr, f.turn_threshold.offset), kTurnBlockDeg);
  }
  std::lock_guard lock(g_mu);
  g_stats.turn_actions = static_cast<int>(g_turn_saved.size());
}

// Game thread: the trackers of one steered copy.
void Trackers(uintptr_t am, State& st) {
  const Fields& f = g_f;
  uintptr_t data = 0;
  uint32_t num = 0;
  if (f.face_part) {
    const uintptr_t face = ObjField(am, f.face, f.tracker_cls);
    if (face && Entries(face, data, num)) {
      for (uint32_t i = 0; i < num; ++i) {
        const uintptr_t e = data + i * static_cast<uintptr_t>(f.entries.elem_size);
        uintptr_t actor = 0;
        if (!core::SafeRead(Off(e, f.entry_actor), actor) || !actor) continue;
        int32_t handle = static_cast<int32_t>(i);
        if (f.entry_handle >= 0) core::SafeRead(Off(e, f.entry_handle), handle);
        // Only a live actor is taken out (and can be put back): anything else there is not
        // what this code expects, and is left alone.
        const ident::Ref ref = ident::Capture(actor);
        if (!ref.ptr || !rf::IsA(ref.cls, f.actor_cls) || !core::SafeWrite(Off(e, f.entry_actor), uintptr_t{0}))
          continue;
        ++g_face_cleared;
        auto known = std::find_if(st.face.begin(), st.face.end(),
                                  [&](const State::FaceTarget& t) { return t.handle == handle; });
        if (known != st.face.end()) known->actor = ref;
        else if (st.face.size() < kMaxFace) st.face.push_back({handle, ref});
      }
    }
  }
  if (f.threshold_part) {
    for (const Prop* p : {&f.aim, &f.look}) {
      const uintptr_t t = ObjField(am, *p, f.tracker_cls);
      if (!t || !Entries(t, data, num)) continue;
      for (uint32_t i = 0; i < num; ++i) {
        const uintptr_t at = Off(data + i * static_cast<uintptr_t>(f.entries.elem_size), f.entry_threshold);
        float cur = 0;
        // Only over the game's own "not set" (-1, the value everywhere per the notes).
        if (core::SafeRead(at, cur) && cur == kNoOverride && core::SafeWrite(at, kTurnBlockDeg)) st.thresholds = true;
      }
    }
  }
}

void ReleaseTrackers(uintptr_t am, State& st) {
  const Fields& f = g_f;
  uintptr_t data = 0;
  uint32_t num = 0;
  if (st.thresholds && f.threshold_part) {
    for (const Prop* p : {&f.aim, &f.look}) {
      const uintptr_t t = ObjField(am, *p, f.tracker_cls);
      if (!t || !Entries(t, data, num)) continue;
      for (uint32_t i = 0; i < num; ++i) {
        const uintptr_t at = Off(data + i * static_cast<uintptr_t>(f.entries.elem_size), f.entry_threshold);
        float cur = 0;
        if (core::SafeRead(at, cur) && cur == kTurnBlockDeg) core::SafeWrite(at, kNoOverride);
      }
    }
  }
  st.thresholds = false;
  if (!st.face.empty() && f.face_part) {
    const uintptr_t face = ObjField(am, f.face, f.tracker_cls);
    if (face && Entries(face, data, num)) {
      for (uint32_t i = 0; i < num; ++i) {
        const uintptr_t e = data + i * static_cast<uintptr_t>(f.entries.elem_size);
        uintptr_t actor = 0;
        if (!core::SafeRead(Off(e, f.entry_actor), actor) || actor) continue;  // the AI set a target since
        int32_t handle = static_cast<int32_t>(i);
        if (f.entry_handle >= 0) core::SafeRead(Off(e, f.entry_handle), handle);
        for (const State::FaceTarget& t : st.face)
          if (t.handle == handle && ident::Live(t.actor)) core::SafeWrite(Off(e, f.entry_actor), t.actor.ptr);
      }
    }
  }
  st.face.clear();
}

void NoteGait(const proto::Gait& g) {
  const uint32_t key = g.flags | (g.pedal << 8) | (g.move << 16) | (static_cast<uint32_t>(g.intent) << 24);
  std::lock_guard lock(g_mu);
  if (g_gaits_seen.size() >= 64 || !g_gaits_seen.insert(key).second) return;
  gait::Model m;
  if (gait::UnpackModel(g, m))
    LOG_INFO("[steer] gait seen here: %s%s| intent %u, move %u (override %u%s), pedal %u (actual %u)%s%s",
             (g.flags & proto::kGaitAccel) ? "" : "no-accel-read ", (g.flags & proto::kGaitBraking) ? "braking " : "",
             m.intent, m.move, m.move_override, m.overriding ? ", on" : "", m.pedal, m.pedal_actual,
             m.arrived ? ", arrived" : "", m.manage ? ", managed" : "");
  else
    LOG_INFO("[steer] gait seen here: flags 0x%02X (no movement model)", g.flags);
}

}  // namespace

int Options() {
  int o = g_options.load(std::memory_order_relaxed);
  if (o < 0) {
    const std::wstring ini = core::paths::SelfDir() + L"\\InfiniteTogether.ini";
    o = static_cast<int>(GetPrivateProfileIntW(L"Combat", L"CopySteer", kOptAll, ini.c_str())) & kOptAll;
    g_options.store(o, std::memory_order_relaxed);
    LOG_INFO("[steer] options: CopySteer=%d (1 gait, 2 trackers, 4 turn block, 8 manual destination, 16 crouch)", o);
  }
  return o;
}

void SetOptions(int mask) {
  g_options.store(mask & kOptAll, std::memory_order_relaxed);
  LOG_INFO("[steer] options: CopySteer=%d (not saved)", mask & kOptAll);
}

void Tick() {
  Options();  // reads the ini here, not on the game thread
  Resolve();
  if (!Ready()) return;
  static ULONGLONG next_scan = 0;
  const ULONGLONG now = GetTickCount64();
  if (g_f.turn && g_want_turn_scan.load(std::memory_order_relaxed) && now >= next_scan) {
    next_scan = now + kTurnScanMs;
    g_want_turn_scan.store(false, std::memory_order_relaxed);
    ScanTurnActions();
  }
}

Walk Read(uintptr_t pawn, bool own_ai) {
  Walk w;
  if (!Ready()) return w;
  const Fields& f = g_f;
  w.section = SectionOf(pawn);
  ReadBit(pawn, f.crouched, w.crouched);
  if (!own_ai) return w;  // a copy we steer: its gait is what we wrote
  float a[3] = {};
  if (f.accel.offset >= 0 && core::SafeCopy(a, reinterpret_cast<const void*>(Off(pawn, f.accel.offset)), sizeof(a)) &&
      std::isfinite(a[0]) && std::isfinite(a[1]) && std::isfinite(a[2])) {
    w.gait.flags |= proto::kGaitAccel;
    if (a[0] * a[0] + a[1] * a[1] + a[2] * a[2] < 1.f) w.gait.flags |= proto::kGaitBraking;
  }
  if (f.gait) {
    const uintptr_t am = ActionModel(pawn);
    const uintptr_t mm = am ? MovementModel(am) : 0;
    gait::Model m;
    if (mm && ReadModel(mm, m)) gait::PackModel(m, w.gait);
  }
  NoteGait(w.gait);
  return w;
}

void Apply(uintptr_t pawn, State& st, const Input& in, uint64_t now_ms) {
  if (!Ready()) return;
  const Fields& f = g_f;
  const int opt = Options();
  const gait::Ahead ah = gait::SteerAhead(in.loc, in.vel, in.yaw);
  const bool was_idle = st.decider.idle;
  const bool idle = gait::Idle(st.decider, in.gait.flags, ah.speed, now_ms);
  ++g_frame.steered;
  if (idle) ++g_frame.idle;
  if (in.gait.flags) ++g_frame.with_gait;
  if (st.begun && idle != was_idle) ++(idle ? g_stops : g_starts);
  if (!f.steer) return;
  g_last_apply = now_ms;  // the turn block follows it (EndFrame)
  const uintptr_t am = ActionModel(pawn);
  const uintptr_t mm = am ? MovementModel(am) : 0;
  if (!st.begun) {
    st.begun = true;
    float rate = 0;
    st.accel_rate = f.accel_rate.offset >= 0 && core::SafeRead(Off(pawn, f.accel_rate.offset), rate) &&
                            std::isfinite(rate) && rate >= 100.f && rate <= 20000.f
                        ? rate
                        : 2048.f;  // UE3's usual AccelRate
    st.model_saved = mm && ReadModel(mm, st.saved_model);
    if (!st.logged) {
      st.logged = true;
      LOG_INFO("[steer] %s: steered (%s, the other PC %s its gait)", obj::NameOf(pawn).c_str(),
               mm ? "movement model found" : "NO movement model: it slides",
               in.gait.flags ? "sends" : "does not send");
    }
  }
  float a[3] = {0.f, 0.f, 0.f};
  if (!idle) {
    a[0] = ah.dir[0] * st.accel_rate;
    a[1] = ah.dir[1] * st.accel_rate;
  }
  WriteVec(Off(pawn, f.accel.offset), a);
  if (mm) {
    gait::Model m;
    const bool model = (opt & kOptGait) && f.gait && gait::UnpackModel(in.gait, m);
    Bits b;
    b.Add(f.manual, !idle);
    b.Add(f.arrived, idle);
    b.Add(f.frozen, idle);
    if (!idle && model) {
      b.Add(f.manage, m.manage);
      b.Add(f.overriding, m.overriding);
    }
    b.Write(mm);
    if (!idle) {
      WriteVec(Off(mm, f.target.offset), ah.target);
      if ((opt & kOptManualDest) && f.dest) {
        // The section `in.loc` is in: the one the copy was just moved into. The pawn's own index
        // can already say 0 again (the engine takes a moved pawn out of a moving section).
        const int32_t section = in.section >= 0 ? in.section : std::max(SectionOf(pawn), 0);
        int32_t cur = -1;
        WriteVec(Off(mm, f.manual_dest.offset + f.dest_vec), ah.target);
        if (core::SafeRead(Off(mm, f.manual_dest.offset + f.dest_section), cur) && cur != section)
          core::SafeWrite(Off(mm, f.manual_dest.offset + f.dest_section), section);
      }
      if (model) WriteModelBytes(mm, m);
    }
  }
  if ((opt & kOptTrackers) && am && now_ms - st.trackers_at >= kTrackerPassMs) {
    st.trackers_at = now_ms;
    Trackers(am, st);
  }
}

void Release(uintptr_t pawn, State& st) {
  if (!Ready()) {
    st = State{};
    return;
  }
  const Fields& f = g_f;
  const bool logged = st.logged;
  if (f.accel.offset >= 0) {
    const float zero[3] = {0.f, 0.f, 0.f};
    WriteVec(Off(pawn, f.accel.offset), zero);
  }
  const uintptr_t am = ActionModel(pawn);
  const uintptr_t mm = am && f.steer ? MovementModel(am) : 0;
  if (mm) {
    // It stops where it is, and its movement model goes back to the AI as the AI left it.
    Bits b;
    b.Add(f.manual, false);
    b.Add(f.frozen, false);
    b.Add(f.arrived, true);
    if (st.model_saved) {
      b.Add(f.manage, st.saved_model.manage);
      b.Add(f.overriding, st.saved_model.overriding);
    }
    b.Write(mm);
    if (st.model_saved) WriteModelBytes(mm, st.saved_model);
  }
  if (am) ReleaseTrackers(am, st);
  st = State{};
  st.logged = logged;
}

void EndFrame(uint64_t now_ms) {
  if (!Ready()) return;
  const bool active = g_last_apply != 0 && now_ms - g_last_apply < kTurnHoldMs;
  const bool block = active && g_f.turn && (Options() & kOptTurnBlock);
  if (block && now_ms - g_turn_pass_at >= kTurnPassMs) g_want_turn_scan.store(true, std::memory_order_relaxed);
  TurnBlock(block, now_ms);
  std::lock_guard lock(g_mu);
  g_stats.steered = g_frame.steered;
  g_stats.idle = g_frame.idle;
  g_stats.with_gait = g_frame.with_gait;
  g_stats.starts = g_starts;
  g_stats.stops = g_stops;
  g_stats.face_cleared = g_face_cleared;
  g_frame = Frame{};
}

float CrouchLift(uintptr_t pawn, float sender_crouch) {
  if (!(sender_crouch > 0.f) || !Ready() || !g_f.crouch || !(Options() & kOptCrouch)) return 0.f;
  const Fields& f = g_f;
  bool crouched = false;
  if (!ReadBit(pawn, f.crouched, crouched) || crouched) return 0.f;
  const uintptr_t cyl = ObjField(pawn, f.cylinder, f.cylinder_cls);
  float standing = 0, crouching = 0;
  if (!cyl || !core::SafeRead(Off(cyl, f.collision_height.offset), standing) ||
      !core::SafeRead(Off(pawn, f.crouch_height.offset), crouching))
    return 0.f;
  return gait::CrouchLift(true, false, standing, crouching) * std::min(sender_crouch, 1.f);
}

int SectionOf(uintptr_t pawn) {
  if (!Ready() || g_f.section.offset < 0) return -1;
  int32_t s = -1;
  if (!core::SafeRead(Off(pawn, g_f.section.offset), s) || s < 0 || s > 1 << 20) return -1;
  return s;
}

Stats GetStats() {
  std::lock_guard lock(g_mu);
  Stats s = g_stats;
  s.resolved = Ready();
  if (s.resolved) s.parts = g_parts;
  return s;
}

}  // namespace it::game::steer
