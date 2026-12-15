#include "game/menu.h"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/crash.h"
#include "core/log.h"
#include "core/safe_read.h"
#include "game/call.h"
#include "game/game_thread.h"
#include "ue/mem.h"
#include "ue/names.h"
#include "ue/objects.h"
#include "ue/reflection.h"

namespace it::game::menu {
namespace {

namespace obj = ue::objects;
namespace rf = ue::reflection;
using rf::Prop;
using ready::Cmd;
using ready::Step;

constexpr const char* kMenuMap = "XEntry_P";
// Clash in the Clouds' UniqueDLCID: DLC\DLCA\DLCA__XEngine.ini, [XCore.XGameEngine]
// +DLCBundleData=(DLCName="DLCA",...,UniqueDLCID=1,FirstMapName="DLCA_Master_P",...,
// AutoLoadLastCheckpointIfExists=true) (docs/recon/arenas_0.11.0.md, "Starting Clash in the
// Clouds from the menu").
constexpr uint8_t kCitcDlcId = 1;
constexpr ULONGLONG kScanMs = 300;  // a walk re-scans the screens this often (an object scan is ~0.1 s)

struct Bool {
  Prop p;
  uint32_t mask = 0;
};

// Every name is from this exe's script classes (pkg.py on XCore, 2026-12-15) and was seen in the
// ProcessEvent trace of the game's own menu path (2026-12-14).
struct Res {
  int state = 0;  // 0 not tried yet, 1 ok, -1 given up
  int tries = 0;
  std::string missing;
  uintptr_t movie_cls = 0;  // XCore.XGFXMovie: every screen
  uintptr_t main_cls = 0;   // XCore.XMainMenu
  uintptr_t dlc_cls = 0;    // XCore.XDLCMissionsScreen
  uintptr_t list_cls = 0;   // XCore.XClikDataProviderList: a screen's list (its Outer is the screen)
  uintptr_t modal_cls = 0;  // XCore.XModalDialog: the game's message boxes
  Bool on_stack, loaded, moving, blocked;  // XGFXMovie.bIsOnMovieStack / bIsLoadedAndReady /
                                           // bIsTransitioningBetweenViews / bBlockInputProcessing
  Prop sel;         // XClikDataProviderList.CurrentSelectedIndex
  Prop dlc_ids;     // XDLCMissionsScreen.UniqueDLCIDs (TArray<byte>, one per entry of its list)
  Prop dlc_sub;     // XDLCMissionsScreen.CurrentScreenInstance (a screen of its own: play, load, difficulty)
  Prop main_state;  // XMainMenu.MainMenuState (EXMainMenuState)
  uint8_t dlc_entry = 3;                // EMainMenuSelection.EMMS_DLCMissions
  std::vector<uint8_t> blocked_states;  // EXMainMenuState values that mean a log-in, error or promo is up
  std::vector<std::string> state_names;
  const call::Function* nav_up = nullptr;    // XGFXMovie.NavigateUp
  const call::Function* nav_down = nullptr;  // XGFXMovie.NavigateDown
  const call::Function* accept = nullptr;    // XSequentialMenu.AcceptOrSelect
  const call::Function* to_index = nullptr;  // XMainMenu.ConvertEnumToIndex
} r;

// The names of a UEnum (UEnum.Names, the TArray<FName> after UField: docs/offsets.md).
std::vector<std::string> EnumNames(const char* path) {
  std::vector<std::string> out;
  const uintptr_t type = obj::FindByPath(path, "Enum");
  ue::TArrayRaw names{};
  if (!obj::IsValid(type) || !core::SafeRead(type + 0x2C, names) || !names.data || names.num > 255 ||
      names.max < names.num)
    return out;
  for (uint32_t i = 0; i < names.num; ++i) out.push_back(ue::names::Get(ue::RI32(names.data + i * 8u)));
  return out;
}

const call::Function* Callable(const char* path, std::string& missing) {
  const call::Function* f = call::Describe(path);
  if (!f || f->native_index != 0 || !f->pod_only) {
    if (missing.empty()) missing = std::string(path) + (f ? " (not callable)" : "");
    return nullptr;
  }
  return f;
}

bool Resolve() {
  if (r.state) return r.state > 0;
  static ULONGLONG next = 0;
  const ULONGLONG now = GetTickCount64();
  if (now < next) return false;
  next = now + 2000;
  std::string missing;
  r.movie_cls = obj::FindByPath("XCore.XGFXMovie", "Class");
  r.main_cls = obj::FindByPath("XCore.XMainMenu", "Class");
  r.dlc_cls = obj::FindByPath("XCore.XDLCMissionsScreen", "Class");
  r.list_cls = obj::FindByPath("XCore.XClikDataProviderList", "Class");
  r.modal_cls = obj::FindByPath("XCore.XModalDialog", "Class");
  const auto need_bool = [&](const char* name, Bool& b) {
    if (r.movie_cls && rf::FindBool(r.movie_cls, name, b.p, b.mask) && b.p.offset > 0 && b.mask) return;
    if (missing.empty()) missing = std::string("XGFXMovie.") + name;
  };
  const auto need = [&](uintptr_t cls, const char* name, const char* type, Prop& p) {
    if (cls && rf::FindProp(cls, name, p) && p.offset > 0 && p.type == type) return;
    if (missing.empty()) missing = name;
  };
  if (!r.movie_cls) missing = "XCore.XGFXMovie";
  else if (!r.main_cls) missing = "XCore.XMainMenu";
  else if (!r.dlc_cls) missing = "XCore.XDLCMissionsScreen";
  else if (!r.list_cls) missing = "XCore.XClikDataProviderList";
  else if (!r.modal_cls) missing = "XCore.XModalDialog";
  need_bool("bIsOnMovieStack", r.on_stack);
  need_bool("bIsLoadedAndReady", r.loaded);
  need_bool("bIsTransitioningBetweenViews", r.moving);
  need_bool("bBlockInputProcessing", r.blocked);
  need(r.list_cls, "CurrentSelectedIndex", "IntProperty", r.sel);
  need(r.dlc_cls, "UniqueDLCIDs", "ArrayProperty", r.dlc_ids);
  need(r.dlc_cls, "CurrentScreenInstance", "ObjectProperty", r.dlc_sub);
  need(r.main_cls, "MainMenuState", "ByteProperty", r.main_state);
  r.nav_up = Callable("XCore.XGFXMovie.NavigateUp", missing);
  r.nav_down = Callable("XCore.XGFXMovie.NavigateDown", missing);
  r.accept = Callable("XCore.XSequentialMenu.AcceptOrSelect", missing);
  r.to_index = Callable("XCore.XMainMenu.ConvertEnumToIndex", missing);
  if (r.to_index && !r.to_index->Find("ReturnValue")) missing = "XMainMenu.ConvertEnumToIndex.ReturnValue";
  // EMMS_DLCMissions = 3 in this exe's enum; looked up by name all the same.
  const std::vector<std::string> sel = EnumNames("XCore.XMainMenu.EMainMenuSelection");
  for (size_t i = 0; i < sel.size(); ++i)
    if (sel[i] == "EMMS_DLCMissions") r.dlc_entry = static_cast<uint8_t>(i);
  if (missing.empty() && (sel.empty() || sel[r.dlc_entry] != "EMMS_DLCMissions"))
    missing = "XMainMenu.EMainMenuSelection.EMMS_DLCMissions";
  r.state_names = EnumNames("XCore.XMainMenu.EXMainMenuState");
  r.blocked_states.clear();
  for (size_t i = 0; i < r.state_names.size(); ++i)
    for (const char* bad : {"XMMS_DisplayFrontEndError", "XMMS_PendingLogin", "XMMS_PendingLoginForSeasonPass",
                            "XMMS_LegalDocList", "XMMS_Promo", "XMMS_SonyEULA"})
      if (r.state_names[i] == bad) r.blocked_states.push_back(static_cast<uint8_t>(i));
  if (!missing.empty()) {
    r.missing = missing;
    if (++r.tries >= 10) {
      r.state = -1;
      LOG_WARN("[menu] %s not found: the lobby's Play cannot start Clash in the Clouds here (start it from the "
               "game's menu)", missing.c_str());
    }
    return false;
  }
  r.missing.clear();
  r.state = 1;
  LOG_INFO("[menu] resolved: screens (on stack +0x%X/%X, ready +0x%X/%X, changing +0x%X/%X), list selection +0x%X, "
           "DLC ids +0x%X, DLC sub-screen +0x%X, main menu state +0x%X (%zu states hold the walk), DLC entry %u",
           r.on_stack.p.offset, r.on_stack.mask, r.loaded.p.offset, r.loaded.mask, r.moving.p.offset, r.moving.mask,
           r.sel.offset, r.dlc_ids.offset, r.dlc_sub.offset, r.main_state.offset, r.blocked_states.size(),
           r.dlc_entry);
  return true;
}

bool Bit(uintptr_t o, const Bool& b) {
  uint32_t v = 0;
  return b.mask && core::SafeRead(o + static_cast<uintptr_t>(b.p.offset), v) && (v & b.mask);
}

// The screens the walk works with, from an object scan (sampler thread).
struct Screens {
  uintptr_t main = 0, main_list = 0;
  uintptr_t dlc = 0, dlc_list = 0;
  int mains = 0, dlcs = 0;
  std::vector<uintptr_t> modals;
  std::string stack;  // the class of every screen on the movie stack, for the log
};

Screens Scan() {
  Screens out;
  enum Kind : int { kOther = 0, kMovie, kMain, kDlc, kModal, kList };
  static std::unordered_map<uintptr_t, int> kinds;  // class -> Kind (classes live as long as the game)
  std::vector<std::pair<uintptr_t, uintptr_t>> lists;  // (outer, list)
  for (const uintptr_t o : obj::Snapshot()) {
    if (!o) continue;
    const uintptr_t cls = obj::ClassOf(o);
    if (!cls) continue;
    auto it = kinds.find(cls);
    if (it == kinds.end()) {
      int k = kOther;
      if (rf::IsA(cls, r.list_cls)) k = kList;
      else if (rf::IsA(cls, r.main_cls)) k = kMain;
      else if (rf::IsA(cls, r.dlc_cls)) k = kDlc;
      else if (rf::IsA(cls, r.modal_cls)) k = kModal;
      else if (rf::IsA(cls, r.movie_cls)) k = kMovie;
      it = kinds.emplace(cls, k).first;
    }
    const int k = it->second;
    if (k == kOther) continue;
    if (k == kList) {
      lists.emplace_back(obj::OuterOf(o), o);
      continue;
    }
    if (!Bit(o, r.on_stack) || obj::NameOf(o).compare(0, 9, "Default__") == 0) continue;
    out.stack += (out.stack.empty() ? "" : ", ") + obj::NameOf(cls);
    if (k == kMain) {
      ++out.mains;
      if (!out.main) out.main = o;
    } else if (k == kDlc) {
      ++out.dlcs;
      if (!out.dlc) out.dlc = o;
    } else if (k == kModal) {
      out.modals.push_back(o);
    }
  }
  for (const auto& [outer, list] : lists) {
    if (out.main && outer == out.main && !out.main_list) out.main_list = list;
    if (out.dlc && outer == out.dlc && !out.dlc_list) out.dlc_list = list;
  }
  return out;
}

bool Alive(uintptr_t o, uintptr_t cls) { return o && obj::IsValid(o) && rf::IsA(obj::ClassOf(o), cls); }

int ReadSel(uintptr_t list) {
  if (!list || !obj::IsValid(list)) return -1;
  int32_t v = -1;
  return core::SafeRead(list + static_cast<uintptr_t>(r.sel.offset), v) && v >= 0 && v < 64 ? v : -1;
}

// The DLC screen's list of DLC ids: Clash in the Clouds' place in it (-1 = not filled yet,
// -2 = not in it) and its size.
void ReadDlcIds(uintptr_t dlc, int& target, int& count, std::string* text = nullptr) {
  target = -1;
  count = -1;
  ue::TArrayRaw a{};
  if (!core::SafeRead(dlc + static_cast<uintptr_t>(r.dlc_ids.offset), a) || a.num > 32 || a.max < a.num) return;
  count = static_cast<int>(a.num);
  if (!a.num || !a.data) return;
  uint8_t ids[32] = {};
  if (!core::SafeCopy(ids, reinterpret_cast<const void*>(static_cast<uintptr_t>(a.data)), a.num)) {
    count = -1;
    return;
  }
  target = -2;
  for (uint32_t i = 0; i < a.num; ++i) {
    if (text) *text += (text->empty() ? "" : " ") + std::to_string(ids[i]);
    if (ids[i] == kCitcDlcId && target < 0) target = static_cast<int>(i);
  }
}

std::string StateName(uint8_t v) {
  return v < r.state_names.size() ? r.state_names[v] : std::to_string(v);
}

// ---- the walk ---------------------------------------------------------------------------------
std::mutex g_mu;
Status g_status;            // guarded by g_mu
std::string g_request;      // guarded by g_mu: a walk asked for (its reason), "" = none
std::string g_cancel;       // guarded by g_mu: a stop asked for
ready::Walk g_walk;         // sampler thread
Screens g_screens;          // sampler thread: the last scan
ULONGLONG g_scan_at = 0;    // sampler thread
ready::BusyHold g_busy;     // sampler thread: the main menu's state, flips not counted (ready.h)
uint32_t g_flips_told = 0;  // sampler thread: g_busy.flips when that was last logged
std::atomic<int> g_main_target{-1};  // the DLC entry's place in the main menu (game thread writes)

void SetStatus() {
  std::lock_guard lock(g_mu);
  if (g_status.step != g_walk.step) g_status.changed_tick = GetTickCount64();
  g_status.busy = g_walk.Busy();
  g_status.step = g_walk.step;
  g_status.why = g_walk.why;
  g_status.message = g_walk.message;
}

// Game thread: one of the walk's calls on the screen `target`.
void Exec(Cmd c, uintptr_t target, uintptr_t cls) {
  const call::Function* f = c == Cmd::AskTarget                           ? r.to_index
                            : c == Cmd::MainUp || c == Cmd::DlcUp         ? r.nav_up
                            : c == Cmd::MainDown || c == Cmd::DlcDown     ? r.nav_down
                                                                          : r.accept;
  if (!f || !target) return;
  gt::Post([c, target, cls, f] {
    core::crash::last = "menu.walk";
    if (!Alive(target, cls)) {
      LOG_WARN("[menu] %s: the screen is gone", ready::CmdName(c));
      return;
    }
    call::Params p(*f);
    if (c == Cmd::AskTarget && !p.Set("MainMenuSelection", r.dlc_entry) && !p.SetAt(0, r.dlc_entry)) {
      LOG_WARN("[menu] ConvertEnumToIndex: no parameter for the entry");
      return;
    }
    const bool ok = call::Invoke(target, p);
    if (c == Cmd::AskTarget) {
      int32_t index = -1;
      if (ok && p.Get("ReturnValue", index)) g_main_target = index >= 0 && index < 64 ? index : -2;
      LOG_INFO("[menu] the DLC entry (%u) is entry %d of the main menu%s", r.dlc_entry, index, ok ? "" : ": CALL REFUSED");
    } else {
      LOG_INFO("[menu] %s%s", ready::CmdName(c), ok ? "" : ": CALL REFUSED");
    }
  });
}

ready::View Look(const PlayerSnapshot& s, bool rescan, ULONGLONG now) {
  if (rescan || now - g_scan_at >= kScanMs || (g_screens.main && !Alive(g_screens.main, r.main_cls)) ||
      (g_screens.dlc && !Alive(g_screens.dlc, r.dlc_cls))) {
    const std::string before = g_screens.stack;
    g_screens = Scan();
    g_scan_at = now;
    if (g_screens.stack != before)
      LOG_INFO("[menu] screens on the stack: %s", g_screens.stack.empty() ? "(none)" : g_screens.stack.c_str());
  }
  ready::View v;
  v.at_menu = s.has_pc && s.map == kMenuMap;
  v.loading = !v.at_menu;
  for (const uintptr_t m : g_screens.modals)
    if (Alive(m, r.modal_cls) && Bit(m, r.on_stack)) v.modal = true;
  const uintptr_t main = g_screens.main;
  bool busy = false;
  if (Alive(main, r.main_cls) && Bit(main, r.on_stack)) {
    v.main = Bit(main, r.loaded) && !Bit(main, r.moving);
    uint8_t st = 0xFF;
    if (core::SafeRead(main + static_cast<uintptr_t>(r.main_state.offset), st))
      for (const uint8_t b : r.blocked_states) busy |= st == b;
    v.main_sel = ReadSel(g_screens.main_list);
    v.main_target = g_main_target;
  }
  v.main_blocked = g_busy.Update(busy, now);
  const uintptr_t dlc = g_screens.dlc;
  if (Alive(dlc, r.dlc_cls) && Bit(dlc, r.on_stack)) {
    v.dlc = Bit(dlc, r.loaded) && !Bit(dlc, r.moving);
    v.dlc_sel = ReadSel(g_screens.dlc_list);
    ReadDlcIds(dlc, v.dlc_target, v.dlc_count);
    v.dlc_sub = ue::RPtr(dlc + static_cast<uintptr_t>(r.dlc_sub.offset)) != 0;
  }
  return v;
}

std::string ViewText(const ready::View& v) {
  char buf[256];
  std::snprintf(buf, sizeof(buf),
                "menu level %d, message box %d | main menu %d%s, selected %d, DLC entry %d | DLC screen %d, selected "
                "%d, Clash in the Clouds %d of %d%s",
                v.at_menu, v.modal, v.main, v.main_blocked ? " (busy: log-in/promo/error)" : "", v.main_sel,
                v.main_target, v.dlc, v.dlc_sel, v.dlc_target, v.dlc_count, v.dlc_sub ? ", own sub-screen open" : "");
  return buf;
}

}  // namespace

void Start(const char* why) {
  std::lock_guard lock(g_mu);
  g_request = why && *why ? why : "asked";
  g_cancel.clear();
}

void Cancel(const char* why) {
  std::lock_guard lock(g_mu);
  g_request.clear();
  g_cancel = why && *why ? why : "stopped";
}

void Tick(const PlayerSnapshot& s) {
  std::string request, cancel;
  {
    std::lock_guard lock(g_mu);
    request.swap(g_request);
    cancel.swap(g_cancel);
    g_status.available = r.state > 0;
    g_status.missing = r.state > 0 ? "" : r.missing.empty() ? "not resolved yet" : r.missing;
  }
  if (!request.empty() || g_walk.Busy()) Resolve();
  const ULONGLONG now = GetTickCount64();
  if (!cancel.empty() && g_walk.Busy()) {
    g_walk.Cancel(cancel.c_str());
    LOG_INFO("[menu] walk stopped: %s", cancel.c_str());
    SetStatus();
  }
  if (!request.empty()) {
    if (g_walk.Busy()) {
      LOG_INFO("[menu] asked again (%s): the walk is under way already", request.c_str());
    } else if (r.state <= 0) {
      g_walk = ready::Walk{};
      g_walk.step = Step::Failed;
      g_walk.why = "the mod cannot use the game's menu here (" + (r.missing.empty() ? "not ready" : r.missing) +
                   "): start Clash in the Clouds from the game's menu";
      LOG_WARN("[menu] walk asked (%s) but %s", request.c_str(), g_walk.why.c_str());
      SetStatus();
    } else if (!(s.has_pc && s.map == kMenuMap)) {
      g_walk = ready::Walk{};
      g_walk.step = Step::Failed;
      g_walk.why = "not in the game's main menu";
      LOG_INFO("[menu] walk asked (%s) but we are not in the main menu", request.c_str());
      SetStatus();
    } else {
      g_main_target = -1;
      g_busy = ready::BusyHold{};
      g_flips_told = 0;
      g_walk.Start(now);
      {
        std::lock_guard lock(g_mu);
        ++g_status.walks;
      }
      const ready::View v = Look(s, true, now);
      LOG_INFO("[menu] walk to Clash in the Clouds started (%s). Screens on the stack: %s; %s", request.c_str(),
               g_screens.stack.empty() ? "(none)" : g_screens.stack.c_str(), ViewText(v).c_str());
      SetStatus();
    }
  }
  if (!g_walk.Busy()) return;
  core::crash::last = "menu.tick";
  const ready::View v = Look(s, false, now);
  static std::string last_view;
  const std::string text = ViewText(v);
  if (text != last_view) {
    last_view = text;
    LOG_INFO("[menu] %s: %s", ready::StepName(g_walk.step), text.c_str());
  }
  if (g_busy.flips && !g_flips_told) {
    g_flips_told = g_busy.flips;
    LOG_INFO("[menu] the main menu's state flips to log-in/promotion and back within %llu ms: not counted as busy",
             static_cast<unsigned long long>(ready::kBusyHoldMs));
  }
  const Step before = g_walk.step;
  const Cmd c = g_walk.Tick(v, now);
  if (c != Cmd::None) {
    const bool on_dlc = c == Cmd::DlcUp || c == Cmd::DlcDown || c == Cmd::DlcAccept;
    Exec(c, on_dlc ? g_screens.dlc : g_screens.main, on_dlc ? r.dlc_cls : r.main_cls);
  }
  if (g_walk.step != before) {
    if (g_walk.step == Step::Done)
      LOG_INFO("[menu] walk done: the game is loading Clash in the Clouds (%.1f s; the main menu's state flipped %u "
               "times)",
               static_cast<double>(now - g_walk.start_ms) / 1000.0, g_busy.flips);
    else if (g_walk.step == Step::Failed)
      LOG_WARN("[menu] walk stopped at the %s: %s", ready::StepName(before), g_walk.why.c_str());
    else
      LOG_INFO("[menu] on to the %s", ready::StepName(g_walk.step));
    SetStatus();
  }
}

Status GetStatus() {
  std::lock_guard lock(g_mu);
  return g_status;
}

void LogScreens() {
  if (!Resolve()) {
    LOG_INFO("[menu] screens: not resolved (%s)", r.missing.empty() ? "not tried yet" : r.missing.c_str());
    return;
  }
  const Screens sc = Scan();
  LOG_INFO("[menu] screens on the stack: %s (main menus %d, DLC screens %d, message boxes %zu)",
           sc.stack.empty() ? "(none)" : sc.stack.c_str(), sc.mains, sc.dlcs, sc.modals.size());
  if (sc.main) {
    uint8_t st = 0xFF;
    core::SafeRead(sc.main + static_cast<uintptr_t>(r.main_state.offset), st);
    LOG_INFO("[menu]   main menu %s: ready %d, changing views %d, input blocked %d, state %s, list %s selected %d",
             obj::PathOf(sc.main).c_str(), Bit(sc.main, r.loaded), Bit(sc.main, r.moving), Bit(sc.main, r.blocked),
             StateName(st).c_str(), sc.main_list ? obj::PathOf(sc.main_list).c_str() : "(none)", ReadSel(sc.main_list));
  }
  if (sc.dlc) {
    int target = -1, count = -1;
    std::string ids;
    ReadDlcIds(sc.dlc, target, count, &ids);
    LOG_INFO("[menu]   DLC screen %s: ready %d, changing views %d, input blocked %d, DLC ids [%s] (Clash in the "
             "Clouds at %d of %d), sub-screen %s, list %s selected %d",
             obj::PathOf(sc.dlc).c_str(), Bit(sc.dlc, r.loaded), Bit(sc.dlc, r.moving), Bit(sc.dlc, r.blocked),
             ids.c_str(), target, count,
             ue::RPtr(sc.dlc + static_cast<uintptr_t>(r.dlc_sub.offset)) ? "open" : "none",
             sc.dlc_list ? obj::PathOf(sc.dlc_list).c_str() : "(none)", ReadSel(sc.dlc_list));
  }
  for (const uintptr_t m : sc.modals) LOG_INFO("[menu]   message box %s", obj::FullName(m).c_str());
}

}  // namespace it::game::menu
