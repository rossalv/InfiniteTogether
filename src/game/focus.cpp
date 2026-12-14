#include "game/focus.h"

#include <windows.h>

#include <atomic>
#include <mutex>

#include "core/copy.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/safe_read.h"
#include "game/game_thread.h"
#include "ue/objects.h"
#include "ue/reflection.h"

namespace it::game::focus {
namespace {

namespace obj = ue::objects;
using ue::reflection::Prop;

std::mutex g_mutex;  // guards g_status.engine (a string); the rest is atomic
Status g_status;
std::atomic<int> g_mode{-1};  // -1: not read from the ini yet
std::atomic<bool> g_others{false}, g_applied{false}, g_posted{false};
std::atomic<int> g_original{-1}, g_current{-1};
std::atomic<ULONGLONG> g_posted_at{0};

// Resolved once (sampler thread): the engine object and where its bit is.
uintptr_t g_engine = 0;
Prop g_prop;
uint32_t g_mask = 0;

// The live engine object: the one instance of a class derived from Engine.Engine that is not a
// class default object (in game: Transient.XGameEngine_0). One pass over the object table,
// repeated every few seconds only until it is found.
bool Resolve() {
  if (g_engine) return obj::IsValid(g_engine);
  const uintptr_t cls = obj::FindByPath("Engine.Engine", "Class");
  if (!cls) return false;
  Prop prop;
  uint32_t mask = 0;
  if (!ue::reflection::FindBool(cls, "bPauseOnLossOfFocus", prop, mask)) {
    static bool said = false;
    if (!said) LOG_WARN("[focus] Engine.bPauseOnLossOfFocus not found: a copy in the background will pause");
    said = true;
    return false;
  }
  for (uintptr_t o : obj::Snapshot()) {
    if (!o || !ue::reflection::IsA(obj::ClassOf(o), cls)) continue;
    if (obj::NameOf(o).rfind("Default__", 0) == 0) continue;
    g_engine = o;
    g_prop = prop;
    g_mask = mask;
    const std::string name = obj::FullName(o);
    LOG_INFO("[focus] engine object %s, bPauseOnLossOfFocus at +0x%X mask 0x%X", name.c_str(), prop.offset, mask);
    std::lock_guard lock(g_mutex);
    g_status.engine = name;
    return true;
  }
  return false;
}

// Game thread. Clears the bit (off = true) or puts the value we found back.
void Apply(bool off) {
  g_posted = false;
  uint32_t word = 0;
  if (!obj::IsValid(g_engine) || !core::SafeRead(g_engine + g_prop.offset, word)) return;
  const int now = (word & g_mask) ? 1 : 0;
  if (off) {
    if (g_original.load() < 0) g_original = now;
    if (now && !core::SafeWrite(g_engine + g_prop.offset, word & ~g_mask)) return;
    g_current = 0;
    if (!g_applied.exchange(true))
      LOG_INFO("[focus] another copy of the game runs on this PC (or KeepRunning=1): the game no longer "
               "pauses when its window loses the focus (bPauseOnLossOfFocus %d -> 0)", now);
  } else {
    const int back = g_original.load() > 0 ? 1 : 0;
    if (back != now && !core::SafeWrite(g_engine + g_prop.offset, back ? (word | g_mask) : (word & ~g_mask))) return;
    g_current = back;
    if (g_applied.exchange(false))
      LOG_INFO("[focus] alone on this PC again: bPauseOnLossOfFocus back to %d", back);
  }
}

}  // namespace

void SetMode(int mode) {
  g_mode = (mode == kNever || mode == kAlways) ? mode : kAuto;
  LOG_INFO("[focus] KeepRunning=%d (0 never, 1 always, 2 while another copy runs on this PC)", g_mode.load());
}

void Tick() {
  static ULONGLONG next = 0;
  const ULONGLONG now = GetTickCount64();
  if (now < next) return;
  next = now + 1000;
  if (g_mode.load() < 0) {
    const int m = static_cast<int>(GetPrivateProfileIntW(L"Dev", L"KeepRunning", kAuto, core::paths::IniPath().c_str()));
    g_mode = (m == kNever || m == kAlways) ? m : kAuto;
  }
  const bool others = core::copy::OthersRunning();
  if (others != g_others.exchange(others))
    LOG_INFO("[focus] %s", others ? "another copy of the game is running on this PC"
                                  : "no other copy of the game runs on this PC any more");
  const bool want = Want(g_mode.load(), others);
  if (want == g_applied.load()) return;
  // Already on its way to the game thread. Tasks wait during a loading screen; after 15 s we
  // assume this one was dropped (the queue is capped) and send it again: Apply is idempotent.
  if (g_posted.load() && now - g_posted_at.load() < 15000) return;
  if (!Resolve()) {
    next = now + 3000;
    return;
  }
  g_posted = true;
  g_posted_at = now;
  gt::Post([want] { Apply(want); });
}

Status GetStatus() {
  std::lock_guard lock(g_mutex);
  Status s = g_status;
  s.mode = g_mode.load() < 0 ? kAuto : g_mode.load();
  s.others = g_others.load();
  s.found = g_engine != 0;
  s.applied = g_applied.load();
  s.original = g_original.load();
  s.current = g_current.load();
  return s;
}

}  // namespace it::game::focus
