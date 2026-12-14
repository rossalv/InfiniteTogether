#include "core/crash.h"
#include "game/player.h"

#include "game/game_thread.h"
#include "game/call.h"
#include "ui/d3d11_hook.h"
#include "ui/overlay.h"
#include "game/puppet.h"
#include "game/side.h"
#include "game/sections.h"
#include "game/devcmd.h"
#include "game/combat.h"
#include "game/liz.h"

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
      FeedNet(s);
      // Which floating sections exist here (game/sections.h): before anything places an actor.
      sections::NotePlayer(s.map, s.has_pawn, s.floating_section);
      puppet::Tick(s);
      combat::Tick(s);
      side::Tick(s);
      liz::Tick(s);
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
      (core::paths::SelfDir() + L"\\InfiniteTogether.ini").c_str()) != 0;
  if (HANDLE t = CreateThread(nullptr, 0, SamplerThread, nullptr, 0, nullptr)) CloseHandle(t);
}

PlayerSnapshot GetSnapshot() {
  std::lock_guard lock(g_mutex);
  return g_snap;
}

void RequestDump(DumpKind kind) { g_dump = static_cast<int>(kind); }

}  // namespace it::game
