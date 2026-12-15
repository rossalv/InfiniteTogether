#include "core/crash.h"
#include "game/player.h"

#include "game/game_thread.h"
#include "game/call.h"
#include "ui/d3d11_hook.h"
#include "ui/overlay.h"
#include "game/puppet.h"
#include "game/rails.h"
#include "game/side.h"
#include "game/sections.h"
#include "game/devcmd.h"
#include "game/focus.h"
#include "game/combat.h"
#include "game/liz.h"
#include "game/turrets.h"

#include <windows.h>

#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <unordered_map>

#include "core/log.h"
#include "core/paths.h"
#include "core/safe_read.h"
#include "net/net.h"
#include "ue/mem.h"
#include "ue/names.h"
#include "ue/objects.h"
#include "ue/reflection.h"
#include "ue/ue.h"

namespace it::game {
namespace {

using ue::reflection::Prop;
namespace obj = ue::objects;

std::mutex g_mutex;
PlayerSnapshot g_snap;
std::atomic<int> g_dump{0};

struct Cache {
  bool ok = false;
  uintptr_t pc_class = 0;
  Prop pawn, location, rotation;
  Prop base;  // Actor.Base (optional; offset 0 = not found)
  Prop section;  // Actor.XFloatingSectionIndex (optional)
  Prop physics;  // Actor.Physics (optional, 0.11.0)
  Prop crouched; // Pawn.bIsCrouched (optional, 0.11.0)
  Prop tbar;     // XPawn.TBarActor: the skyline or hook ridden (optional, 0.11.0)
  Prop archetype;  // Object.ObjectArchetype (to tell a hook from a skyline; optional)
  uint32_t crouched_mask = 0;
  // 0.13.0: the spot on a skyline, as offsets from the pawn (-1 = not found): XPawn.CurrentPathInfo
  // (XTBarPathInfo) .CurrentPosition (XSplinePosition) .SplineDistance / .Node / .PositionOnSpline
  // (XFloatingPosition) .LocalVector / .SectionIndex, and CurrentPathInfo.Speed.
  int rail_dist = -1, rail_node = -1, rail_vec = -1, rail_sec = -1, rail_speed = -1;
  uintptr_t rail_node_ptr = 0;  // the last rail piece seen, and its path
  std::string rail_node_path;
  std::vector<std::string> physics_names;  // Engine.Actor.EPhysics, by value (empty = not read)
  uintptr_t pc = 0;
  uintptr_t pawn_class = 0;
  std::vector<Prop> stats;
  std::unordered_map<uintptr_t, bool> is_pc_class;
  ULONGLONG next_pc_search = 0;
} c;

std::string Lower(std::string s) {
  for (auto& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  return s;
}

bool SetupCache() {
  if (c.ok) return true;
  static ULONGLONG next_try = 0;
  static bool warned = false;
  const ULONGLONG now = GetTickCount64();
  if (now < next_try) return false;  // FindByPath walks every object: rate-limit retries
  next_try = now + 5000;
  c.pc_class = obj::FindByPath("Engine.PlayerController", "Class");
  const uintptr_t actor = obj::FindByPath("Engine.Actor", "Class");
  if (!c.pc_class || !actor) return false;
  // Infinite exposes Actor.XPrivateLocalLocation/Rotation instead of stock Location/Rotation.
  const bool have_loc = ue::reflection::FindProp(actor, "Location", c.location) ||
                        ue::reflection::FindProp(actor, "XPrivateLocalLocation", c.location);
  const bool have_rot = ue::reflection::FindProp(actor, "Rotation", c.rotation) ||
                        ue::reflection::FindProp(actor, "XPrivateLocalRotation", c.rotation);
  if (!ue::reflection::FindProp(c.pc_class, "Pawn", c.pawn) || !have_loc || !have_rot) {
    if (!warned) LOG_ERROR("Player: Controller.Pawn / Actor location / rotation not found");
    warned = true;
    return false;
  }
  if (!ue::reflection::FindProp(actor, "Base", c.base) || c.base.type != "ObjectProperty") {
    LOG_WARN("Player: Actor.Base not found; positions are sent as world space");
    c.base = {};
  }
  if (!ue::reflection::FindProp(actor, "XFloatingSectionIndex", c.section)) c.section = {};
  // 0.11.0: how the pawn moves (game/rails.h). Physics is named by the game's own enum, read
  // here once (UEnum.Names is the TArray<FName> after UField, docs/offsets.md).
  if (!ue::reflection::FindProp(actor, "Physics", c.physics) || c.physics.type != "ByteProperty") c.physics = {};
  if (const uintptr_t xpawn = obj::FindByPath("XCore.XPawn", "Class");
      !xpawn || !ue::reflection::FindProp(xpawn, "TBarActor", c.tbar) || c.tbar.type != "ObjectProperty")
    c.tbar = {};
  if (const uintptr_t object = obj::FindByPath("Core.Object", "Class");
      !object || !ue::reflection::FindProp(object, "ObjectArchetype", c.archetype) || c.archetype.type != "ObjectProperty")
    c.archetype = {};
  if (const uintptr_t pawn_cls = obj::FindByPath("Engine.Pawn", "Class");
      !pawn_cls || !ue::reflection::FindBool(pawn_cls, "bIsCrouched", c.crouched, c.crouched_mask))
    c.crouched = {}, c.crouched_mask = 0;
  // 0.13.0: the spot on a skyline (game/rails.h RailTrack). Every step optional.
  if (const uintptr_t xpawn = obj::FindByPath("XCore.XPawn", "Class")) {
    namespace rf = ue::reflection;
    Prop info, pos, speed, dist, node, onspline, vec, sec;
    const uintptr_t info_s = rf::FindProp(xpawn, "CurrentPathInfo", info) ? rf::StructOf(info) : 0;
    const uintptr_t pos_s = info_s && rf::FindProp(info_s, "CurrentPosition", pos) ? rf::StructOf(pos) : 0;
    const uintptr_t fpos_s = pos_s && rf::FindProp(pos_s, "PositionOnSpline", onspline) ? rf::StructOf(onspline) : 0;
    if (pos_s && rf::FindProp(pos_s, "SplineDistance", dist) && dist.type == "FloatProperty" &&
        rf::FindProp(pos_s, "Node", node) && node.type == "ObjectProperty" && fpos_s &&
        rf::FindProp(fpos_s, "LocalVector", vec) && vec.type == "StructProperty" && vec.elem_size >= 12 &&
        rf::FindProp(fpos_s, "SectionIndex", sec) && sec.type == "IntProperty") {
      const int base = info.offset + pos.offset;
      c.rail_dist = base + dist.offset;
      c.rail_node = base + node.offset;
      c.rail_vec = base + onspline.offset + vec.offset;
      c.rail_sec = base + onspline.offset + sec.offset;
      if (rf::FindProp(info_s, "Speed", speed) && speed.type == "FloatProperty") c.rail_speed = info.offset + speed.offset;
    }
    LOG_INFO("Player: skyline spot (XPawn.CurrentPathInfo.CurrentPosition) %s%s",
             c.rail_dist > 0 ? "readable" : "NOT readable (the stand-in follows the smoothed position on a skyline)",
             c.rail_dist > 0 && c.rail_speed < 0 ? ", Speed missing" : "");
  }
  if (const uintptr_t e = obj::FindByPath("Engine.Actor.EPhysics", "Enum")) {
    ue::TArrayRaw names{};
    if (core::SafeRead(e + 0x2C, names) && names.data && names.num && names.num <= 64 && names.max >= names.num)
      for (uint32_t i = 0; i < names.num; ++i) c.physics_names.push_back(ue::names::Get(ue::RI32(names.data + i * 8u)));
  }
  {
    std::string list;
    for (size_t i = 0; i < c.physics_names.size(); ++i) list += (i ? " " : "") + std::to_string(i) + "=" + c.physics_names[i];
    LOG_INFO("Player: Actor.Physics %s, Pawn.bIsCrouched %s, XPawn.TBarActor %s; EPhysics: %s",
             c.physics.offset > 0 ? "ok" : "missing", c.crouched_mask ? "ok" : "missing",
             c.tbar.offset > 0 && c.archetype.offset > 0 ? "ok" : "missing", list.empty() ? "not read" : list.c_str());
  }
  LOG_INFO("Player: Controller.Pawn @+0x%X (%s), Actor.%s @+0x%X, Actor.%s @+0x%X",
           c.pawn.offset, c.pawn.type.c_str(), c.location.name.c_str(), c.location.offset,
           c.rotation.name.c_str(), c.rotation.offset);
  c.ok = true;
  return true;
}

bool IsPcClass(uintptr_t cls) {
  auto it = c.is_pc_class.find(cls);
  if (it != c.is_pc_class.end()) return it->second;
  const bool r = ue::reflection::IsA(cls, c.pc_class);
  c.is_pc_class.emplace(cls, r);
  return r;
}

// Picks the live (non-default) PlayerController, preferring one that has a pawn.
uintptr_t FindPc() {
  uintptr_t first = 0;
  for (uintptr_t o : obj::Snapshot()) {
    if (!o || !IsPcClass(obj::ClassOf(o))) continue;
    if (obj::NameOf(o).rfind("Default__", 0) == 0) continue;
    if (!first) first = o;
    if (obj::IsValid(ue::RPtr(o + c.pawn.offset))) return o;
  }
  return first;
}

std::string ClassChain(uintptr_t cls) {
  std::string s;
  for (int i = 0; cls && i < 12; ++i, cls = ue::reflection::SuperOf(cls)) {
    const std::string n = obj::NameOf(cls);
    if (n == "Object") break;
    if (!s.empty()) s += " > ";
    s += n;
  }
  return s;
}

std::string ReadValue(uintptr_t o, const Prop& p) {
  char buf[64];
  if (p.type == "IntProperty") {
    std::snprintf(buf, sizeof(buf), "%d", ue::RI32(o + p.offset));
  } else if (p.type == "FloatProperty") {
    float f = 0;
    core::SafeRead(o + p.offset, f);
    std::snprintf(buf, sizeof(buf), "%.2f", f);
  } else if (p.type == "ByteProperty") {
    uint8_t b = 0;
    core::SafeRead(o + p.offset, b);
    std::snprintf(buf, sizeof(buf), "%u", b);
  } else {
    std::snprintf(buf, sizeof(buf), "(%s)", p.type.c_str());
  }
  return buf;
}

void RebuildStats(uintptr_t pawn_class) {
  c.stats.clear();
  ue::reflection::ForEachProp(pawn_class, true, [](const Prop& p) {
    const std::string n = Lower(p.name);
    const bool interesting = n.find("health") != std::string::npos ||
                             n.find("shield") != std::string::npos ||
                             n.find("salt") != std::string::npos;
    const bool readable =
        p.type == "IntProperty" || p.type == "FloatProperty" || p.type == "ByteProperty";
    if (interesting && readable) c.stats.push_back(p);
    return c.stats.size() < 24;
  });
  LOG_INFO("Player: pawn class %s, %zu health-like properties",
           obj::PathOf(pawn_class).c_str(), c.stats.size());
}

// Phase 4 recon: which mesh the local pawn renders (Pawn.Mesh -> SkeletalMesh). Read-only.
void LogPawnMesh(uintptr_t pawn) {
  Prop mesh_prop, skel_prop;
  if (!ue::reflection::FindProp(obj::ClassOf(pawn), "Mesh", mesh_prop)) return;
  const uintptr_t comp = ue::RPtr(pawn + mesh_prop.offset);
  if (!obj::IsValid(comp)) {
    LOG_INFO("Player: pawn Mesh component: none");
    return;
  }
  uintptr_t skel = 0;
  if (ue::reflection::FindProp(obj::ClassOf(comp), "SkeletalMesh", skel_prop))
    skel = ue::RPtr(comp + skel_prop.offset);
  LOG_INFO("Player: pawn Mesh = %s, SkeletalMesh = %s", obj::FullName(comp).c_str(),
           obj::IsValid(skel) ? obj::FullName(skel).c_str() : "none");
}

void Sample(PlayerSnapshot& s) {
  if (!SetupCache()) return;
  const ULONGLONG now = GetTickCount64();
  if (c.pc && !obj::IsValid(c.pc)) c.pc = 0;  // destroyed (e.g. map change)
  if (now >= c.next_pc_search) {
    const uintptr_t pc = FindPc();
    if (pc != c.pc) LOG_INFO("Player: controller %s", obj::FullName(pc).c_str());
    c.pc = pc;
    c.next_pc_search = now + 2000;
  }
  if (!c.pc) return;
  s.has_pc = true;
  s.pc = c.pc;
  s.pc_name = obj::FullName(c.pc);
  s.map = obj::NameOf(obj::Outermost(c.pc));

  const uintptr_t pawn = ue::RPtr(c.pc + c.pawn.offset);
  if (!obj::IsValid(pawn)) return;
  s.has_pawn = true;
  s.pawn = pawn;
  const uintptr_t pawn_class = obj::ClassOf(pawn);
  if (pawn_class != c.pawn_class) {
    c.pawn_class = pawn_class;
    RebuildStats(pawn_class);
    LogPawnMesh(pawn);
  }
  s.pawn_name = obj::FullName(pawn);
  s.pawn_class_chain = ClassChain(pawn_class);
  s.sample_ms = net::NowMs();
  core::SafeRead(pawn + c.location.offset, s.location);
  core::SafeRead(pawn + c.rotation.offset, s.rotation);
  if (c.section.offset >= 0) s.floating_section = ue::RI32(pawn + c.section.offset);
  if (c.base.offset >= 0) {
    const uintptr_t base = ue::RPtr(pawn + c.base.offset);
    if (obj::IsValid(base)) s.base = obj::NameOf(base);
  }
  // 0.11.0: skyline, hook, air, crouch (game/rails.h). Every new physics value, and every new
  // kind of base while it is not walking, is logged once: the names the test night looks for.
  if (c.physics.offset > 0) {
    uint8_t ph = 255;
    if (core::SafeRead(pawn + static_cast<uintptr_t>(c.physics.offset), ph)) {
      s.physics = ph;
      s.physics_name = ph < c.physics_names.size() ? c.physics_names[ph] : "";
    }
  }
  if (c.crouched_mask && c.crouched.offset > 0) {
    uint32_t bits = 0;
    s.crouched = core::SafeRead(pawn + static_cast<uintptr_t>(c.crouched.offset), bits) && (bits & c.crouched_mask);
  }
  // The rail or hook ridden (XPawn.TBarActor), by its archetype's name: hooks are made from
  // Arc_XZiplines.XTBarSplineActor_Hangpoint (docs/recon/classes_0.11.0.md, 1b).
  std::string ridden;
  if (c.tbar.offset > 0 && c.archetype.offset > 0) {
    const uintptr_t tbar = ue::RPtr(pawn + static_cast<uintptr_t>(c.tbar.offset));
    if (tbar && obj::IsValid(tbar)) {
      const uintptr_t arch = ue::RPtr(tbar + static_cast<uintptr_t>(c.archetype.offset));
      ridden = arch && obj::IsValid(arch) ? obj::NameOf(arch) : obj::NameOf(tbar);
    }
  }
  s.move = rails::MoveOf(s.physics_name, s.base, s.crouched, ridden);
  // 0.13.0: the spot on the skyline, while on one.
  if ((s.move & net::proto::kMoveRail) && c.rail_dist > 0) {
    const uintptr_t node = ue::RPtr(pawn + static_cast<uintptr_t>(c.rail_node));
    if (node && obj::IsValid(node)) {
      if (node != c.rail_node_ptr) {
        c.rail_node_ptr = node;
        c.rail_node_path = obj::PathOf(node);
        LOG_INFO("Player: on skyline piece %s", c.rail_node_path.c_str());
      }
      float dist = 0, speed = 0, point[3] = {};
      int32_t sec = -1;
      if (c.rail_node_path.size() <= net::proto::kMaxStr &&
          core::SafeRead(pawn + static_cast<uintptr_t>(c.rail_dist), dist) &&
          core::SafeRead(pawn + static_cast<uintptr_t>(c.rail_vec), point) &&
          core::SafeRead(pawn + static_cast<uintptr_t>(c.rail_sec), sec) && std::isfinite(dist) &&
          std::isfinite(point[0]) && std::isfinite(point[1]) && std::isfinite(point[2]) && sec >= -1 && sec < 127) {
        if (c.rail_speed > 0) core::SafeRead(pawn + static_cast<uintptr_t>(c.rail_speed), speed);
        s.rail = c.rail_node_path;
        s.rail_dist = dist;
        s.rail_speed = std::isfinite(speed) ? speed : 0.f;
        s.rail_section = sec;
        for (int i = 0; i < 3; ++i) s.rail_point[i] = point[i];
      }
    }
  }
  {
    static uint8_t last_physics = 255, last_move = 0;
    if (s.physics != last_physics || s.move != last_move) {
      LOG_INFO("Player: physics %u (%s), base %s, rides %s, crouched %d => move 0x%02X", s.physics,
               s.physics_name.empty() ? "?" : s.physics_name.c_str(), s.base.empty() ? "none" : s.base.c_str(),
               ridden.empty() ? "nothing" : ridden.c_str(), s.crouched, s.move);
      last_physics = s.physics;
      last_move = s.move;
    }
  }
  bool have_x = false, have_xmax = false;  // Infinite's XHealth wins over Pawn.Health
  for (const auto& p : c.stats) {
    s.stats.emplace_back(p.name, ReadValue(pawn, p));
    // Infinite: XHealth / XHealthMax (verified, PLAN.md section 1); stock: Health / HealthMax.
    const std::string n = Lower(p.name);
    // Pawn.Health is a constant in Infinite (800, PLAN.md Phase 5 step 1); only XHealth moves.
    if ((n == "health" && have_x) || (n == "healthmax" && have_xmax)) continue;
    float* dst = (n == "xhealth" || n == "health")         ? &s.health
                 : (n == "xhealthmax" || n == "healthmax") ? &s.health_max
                                                           : nullptr;
    if (!dst) continue;
    if (n == "xhealth") have_x = true;
    if (n == "xhealthmax") have_xmax = true;
    if (p.type == "FloatProperty") core::SafeRead(pawn + p.offset, *dst);
    else if (p.type == "IntProperty") *dst = static_cast<float>(ue::RI32(pawn + p.offset));
    if (dst == &s.health) s.has_health = true;
  }
}

// Hands the local player to the network thread (it sends at 20 Hz while connected).
void FeedNet(const PlayerSnapshot& s) {
  static uint32_t seq = 0;
  net::proto::State st;
  st.seq = ++seq;
  st.has_pawn = s.has_pawn;
  st.map = s.map.substr(0, net::proto::kMaxStr);
  if (s.has_pawn) {
    st.base = s.base.substr(0, net::proto::kMaxStr);
    st.section = s.floating_section;
    st.time_ms = s.sample_ms;
    for (int i = 0; i < 3; ++i) {
      st.loc[i] = s.location[i];
      st.rot[i] = s.rotation[i];
    }
    st.health = s.health;
    st.health_max = s.health_max;
    st.physics = s.physics;
    st.move = s.move;
    st.rail = s.rail;  // 0.13.0: the skyline spot ("" = not on one)
    if (!st.rail.empty()) {
      st.rail_dist = s.rail_dist;
      st.rail_speed = s.rail_speed;
      st.rail_section = static_cast<int8_t>(s.rail_section);
      for (int i = 0; i < 3; ++i) st.rail_point[i] = s.rail_point[i];
    }
    // The peer drops packets with non-finite floats; never send a torn/garbage read.
    for (float* f : {&st.loc[0], &st.loc[1], &st.loc[2], &st.health, &st.health_max})
      if (!std::isfinite(*f)) *f = 0;
  }
  net::SetLocalState(st);
}

void HandleDump(std::string& last_dump) {
  const auto kind = static_cast<DumpKind>(g_dump.exchange(0));
  if (kind == DumpKind::None) return;
  const std::wstring dir = core::paths::SelfDir();
  const ULONGLONG t0 = GetTickCount64();
  int n = -1;
  const char* what = "";
  switch (kind) {
    case DumpKind::Names: n = ue::DumpNames(dir + L"\\NameDump.txt"); what = "NameDump.txt"; break;
    case DumpKind::Objects: n = ue::DumpObjects(dir + L"\\ObjectDump.txt"); what = "ObjectDump.txt"; break;
    case DumpKind::Classes: n = ue::DumpClasses(dir + L"\\ClassDump.txt"); what = "ClassDump.txt"; break;
    default: break;
  }
  char buf[160];
  if (n < 0)
    std::snprintf(buf, sizeof(buf), "%s: FAILED", what);
  else
    std::snprintf(buf, sizeof(buf), "%s: %d entries in %llu ms", what, n, GetTickCount64() - t0);
  last_dump = buf;
  LOG_INFO("Dump %s", buf);
}

std::atomic<bool> g_tap{false};
std::atomic<ULONGLONG> g_requested{0};

struct Use {
  const call::Function* start = nullptr;
  const call::Function* stop = nullptr;
  int target = -1;
} use;

void FinishUse(uintptr_t pc, uintptr_t target, ULONGLONG until) {
  if (!obj::IsValid(pc) || obj::NameOf(obj::ClassOf(pc)) != "XPlayerControllerSPChallenge") return;
  if (GetTickCount64() < until && g_tap && !ui::IsVisible() &&
      GetForegroundWindow() == ui::d3d11::GameWindow() && obj::IsValid(target) &&
      ue::RPtr(pc + use.target) == target) {
    gt::Post([=] { FinishUse(pc, target, until); });
    return;
  }
  call::Params stop(*use.stop);
  if (call::Invoke(pc, stop)) LOG_INFO("Tap F: ended interaction");
}

void HandleTap(const PlayerSnapshot& s) {
  if (!s.has_pawn || s.map != "DLCA_Master_P" || !g_tap) {
    g_requested = 0;
    return;
  }
  if (!use.start) {
    use.start = call::Describe("XCore.XPlayerController.StartUsingButtonUseTarget");
    use.stop = call::Describe("XCore.XPlayerController.StopUsingButtonUseTarget");
    ue::reflection::Prop p;
    if (obj::IsValid(s.pc) && ue::reflection::FindProp(obj::ClassOf(s.pc), "ButtonUseTarget", p) &&
        p.type == "InterfaceProperty" && p.elem_size == 8) use.target = p.offset;
  }
  const auto when = g_requested.exchange(0);
  if (!when || !use.start || !use.stop || use.start->native_index != 0 ||
      use.stop->native_index != 0 || use.target < 0 || !obj::IsValid(s.pc)) return;
  const auto pc = s.pc, target = ue::RPtr(pc + use.target);
  gt::Post([=] {
    if (!g_tap || GetTickCount64() - when > 400 || ui::IsVisible() ||
        GetForegroundWindow() != ui::d3d11::GameWindow() || !obj::IsValid(pc) ||
        obj::NameOf(obj::ClassOf(pc)) != "XPlayerControllerSPChallenge" ||
        ue::RPtr(pc + use.target) != target || !obj::IsValid(target) ||
        obj::NameOf(obj::ClassOf(target)).find("XLootContainer") != 0) return;
    call::Params start(*use.start);
    if (call::Invoke(pc, start)) {
      LOG_INFO("Tap F: started interaction");
      FinishUse(pc, target, GetTickCount64() + 850);
    }
  });
}

// 20 Hz, the rate the network thread sends at: every packet carries a fresh position.
constexpr DWORD kSampleMs = 50;

DWORD WINAPI SamplerThread(LPVOID) {
  core::crash::sampler = GetCurrentThreadId();
  LOG_INFO("Sampler thread started");
  ULONGLONG next_init = 0;
  std::string last_dump;
  for (;;) {
    PlayerSnapshot s;
    if (!ue::Ready()) {
      const ULONGLONG now = GetTickCount64();
      if (now >= next_init) {
        ue::Init();
        next_init = now + 3000;
      }
    } else {
      gt::Install();  // once; fails soft
      gt::Tick();
      HandleDump(last_dump);
      Sample(s);
      // The ticks below read it (side::Tick returns without it). It used to be set only after
      // them, so the whole side layer (weapons, money, places, following, the painting lock) never
      // ran: found in the first in-game run of 0.10.0/0.11.0, 2026-12-14.
      s.ue_ready = true;
      FeedNet(s);
      // Which floating sections exist here (game/sections.h): before anything places an actor.
      sections::NotePlayer(s.map, s.has_pawn, s.floating_section);
      puppet::Tick(s);
      combat::Tick(s);
      side::Tick(s);
      liz::Tick(s);
      turrets::Tick(s);  // 0.13.0: placed turrets and gun balloons kept in step
      focus::Tick();  // two copies on one PC: the one in the background keeps running
      devcmd::Tick(s);
    }
    HandleTap(s);
    s.ue_ready = ue::Ready();
    s.ue_status = ue::Status();
    s.last_dump = last_dump;
    {
      std::lock_guard lock(g_mutex);
      g_snap = std::move(s);
    }
    Sleep(ue::Ready() ? kSampleMs : 250);
  }
}

}  // namespace

bool TapUse() { return g_tap; }
void SetTapUse(bool enabled) { g_tap = enabled; }
void RequestTap() { if (g_tap) g_requested = GetTickCount64(); }

void StartSampler() {
  g_tap = GetPrivateProfileIntW(L"Input", L"TapUse", 1,
      core::paths::IniPath().c_str()) != 0;
  if (HANDLE t = CreateThread(nullptr, 0, SamplerThread, nullptr, 0, nullptr)) CloseHandle(t);
}

PlayerSnapshot GetSnapshot() {
  std::lock_guard lock(g_mutex);
  return g_snap;
}

void RequestDump(DumpKind kind) { g_dump = static_cast<int>(kind); }

}  // namespace it::game
