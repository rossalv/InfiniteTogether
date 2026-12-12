#include "core/crash.h"
#include "game/game_thread.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <set>
#include <vector>

#include "core/hooks.h"
#include "core/log.h"
#include "core/pattern.h"
#include "core/safe_read.h"
#include "ue/layout.h"
#include "ue/names.h"
#include "ue/objects.h"
#include "ui/d3d11_hook.h"

namespace it::game::gt {
namespace {

namespace obj = ue::objects;

// ---- state shared between threads -------------------------------------------------------

using ProcessEventFn = void(__thiscall*)(void* self, void* function, void* parms, void* result);
ProcessEventFn g_original = nullptr;

// The game thread = the thread that owns the game window (UE3 runs its loop on the thread
// that created the viewport window). Set by Tick() from the D3D11 hook's HWND, never from
// "whoever calls first" (review finding #0). 0 = not known yet: the detour only passes through.
std::atomic<uint32_t> g_game_tid{0};

// Counted only on the game thread, so relaxed load+store (no lock prefix) is enough (#2).
std::atomic<uint32_t> g_calls{0};
std::atomic<uint32_t> g_foreign{0};  // calls on other threads while g_game_tid is known
std::atomic<uint64_t> g_tasks_run{0};

// Queue. Drained once per frame at the drain point below, never at arbitrary depth-0 calls (#1).
constexpr size_t kMaxQueue = 1024;
std::atomic<bool> g_pending{false};  // fast check so the hot path never takes the lock
std::mutex g_queue_mutex;
std::vector<std::function<void()>> g_queue;
std::atomic<uint32_t> g_dropped{0};
constexpr int kFrameCbs = 4;
std::atomic<void (*)()> g_frame_cb[kFrameCbs] = {};
std::atomic<bool> g_any_frame_cb{false};

// Drain point: a per-frame script event, called natively (depth 0) once per frame on the game
// thread. Candidates are matched by FName (subclass overrides are distinct UFunctions with the
// same name); Tick() measures each one's depth-0 rate and picks the first that looks per-frame.
constexpr const char* kDrainCandidates[] = {"PlayerInput", "PlayerTick"};
constexpr int kCand = 2;
int g_name_off = -1;                       // UObject::Name offset (calibrated layout)
int g_cand_name[kCand] = {-1, -1};         // FName index of each candidate (set before hooking)
std::atomic<uint32_t> g_cand_calls[kCand];  // depth-0 calls, written by the game thread only
std::atomic<int> g_drain_name{-1};          // chosen candidate's FName index, -1 = none yet

// First distinct UFunctions seen on the game thread, logged once as a sanity check.
constexpr int kSeen = 24;
std::atomic<uintptr_t> g_seen[kSeen];
std::atomic<int> g_seen_n{0};

thread_local int t_depth = 0;  // ProcessEvent nesting on this thread (game thread only)

// Functions currently inside ProcessEvent on the game thread, by depth (recon stack).
constexpr int kStack = 64;
uintptr_t g_stack[kStack];

// ---- event hooks (Phase 5) -----------------------------------------------------------------
constexpr int kHooks = 16;
struct HookSlot {
  std::atomic<int> name{-1};
  std::atomic<EventHook> fn{nullptr};
};
HookSlot g_hooks[kHooks];
std::atomic<int> g_hook_count{0};  // slots in use (high-water mark), fast check

// ---- recon probes ----------------------------------------------------------------------------
std::atomic<bool> g_trace_on{false};
constexpr int kTraceSlots = 8192;  // open addressing; written by the game thread only
struct TraceSlot {
  uintptr_t fn, cls;
  uint32_t count, first;
  int min_depth;
};
TraceSlot g_trace[kTraceSlots];
uint32_t g_trace_n = 0;

constexpr int kWatchNames = 8;
std::atomic<int> g_watch_names[kWatchNames] = {-1, -1, -1, -1, -1, -1, -1, -1};
std::atomic<bool> g_watch_on{false};
std::mutex g_watch_mutex;
std::vector<WatchHit> g_watch_hits;  // capped

void TraceRecord(uintptr_t fn, uintptr_t self, int depth) {
  uintptr_t cls = 0;
  core::SafeRead(self + ue::L().obj_class, cls);
  size_t h = ((fn >> 4) * 2654435761u ^ (cls >> 4) * 40503u) & (kTraceSlots - 1);
  for (int probe = 0; probe < kTraceSlots; ++probe, h = (h + 1) & (kTraceSlots - 1)) {
    TraceSlot& t = g_trace[h];
    if (t.fn == fn && t.cls == cls) {
      ++t.count;
      if (depth < t.min_depth) t.min_depth = depth;
      return;
    }
    if (!t.fn) {
      t = {fn, cls, 1, g_trace_n++, depth};
      return;
    }
  }
}

void WatchRecord(uintptr_t self, uintptr_t fn, void* parms, int depth, WatchHit& hit) {
  hit.tick = GetTickCount();
  hit.self = self;
  hit.fn = fn;
  hit.depth = depth;
  for (int i = 0; i < 8 && depth - 1 - i >= 0; ++i) hit.stack[i] = g_stack[depth - 1 - i];
  if (parms) core::SafeCopy(hit.pre, parms, sizeof(hit.pre));
}

// Out of line so the hot path never builds a WatchHit (it is large).
__declspec(noinline) void WatchedCall(void* self, void* function, void* parms, void* result) {
  auto hit = std::make_unique<WatchHit>();
  WatchRecord(reinterpret_cast<uintptr_t>(self), reinterpret_cast<uintptr_t>(function), parms,
              t_depth, *hit);
  ++t_depth;
  g_original(self, function, parms, result);
  --t_depth;
  if (parms) core::SafeCopy(hit->post, parms, sizeof(hit->post));
  std::lock_guard lock(g_watch_mutex);
  if (g_watch_hits.size() < 512) g_watch_hits.push_back(*hit);
}

bool IsWatched(int name) {
  for (auto& w : g_watch_names)
    if (w.load(std::memory_order_relaxed) == name) return true;
  return false;
}

std::mutex g_stats_mutex;  // guards the non-atomic Stats fields
Stats g_stats;

inline void Bump(std::atomic<uint32_t>& c) {  // single-writer increment, no lock prefix
  c.store(c.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
}

// ---- the detour (hot path: thousands of calls per frame) ---------------------------------

void RecordSeen(uintptr_t fn) {
  const int n = g_seen_n.load(std::memory_order_relaxed);
  if (n >= kSeen) return;
  for (int i = 0; i < n; ++i)
    if (g_seen[i].load(std::memory_order_relaxed) == fn) return;
  g_seen[n].store(fn, std::memory_order_relaxed);
  g_seen_n.store(n + 1, std::memory_order_release);
}

void Drain() {
  std::vector<std::function<void()>> tasks;
  {
    std::lock_guard lock(g_queue_mutex);
    tasks.swap(g_queue);
    g_pending.store(false, std::memory_order_relaxed);
  }
  for (auto& t : tasks) {
    try {
      t();
    } catch (...) {
      LOG_ERROR("Game-thread task threw a C++ exception (ignored)");
    }
    g_tasks_run.fetch_add(1, std::memory_order_relaxed);
  }
}

// __fastcall with a dummy EDX parameter has the same ABI as __thiscall.
void __fastcall ProcessEventDetour(void* self, void* /*edx*/, void* function, void* parms,
                                   void* result) {
  const uint32_t game = g_game_tid.load(std::memory_order_relaxed);
  if (!game || GetCurrentThreadId() != game) {
    if (game) Bump(g_foreign);  // racy across threads, diagnostic only
    g_original(self, function, parms, result);
    return;
  }

  Bump(g_calls);
  RecordSeen(reinterpret_cast<uintptr_t>(function));
  // `function` is a live UFunction the engine itself dereferenced at the start of
  // ProcessEvent (FunctionFlags test), and nothing frees UObjects during the call, so this
  // plain read of its FName cannot fault.
  const int name = *reinterpret_cast<const int*>(static_cast<const char*>(function) + g_name_off);
  const auto fn_addr = reinterpret_cast<uintptr_t>(function);
  const auto self_addr = reinterpret_cast<uintptr_t>(self);
  const int hooks = g_hook_count.load(std::memory_order_acquire);
  for (int i = 0; i < hooks; ++i) {
    if (g_hooks[i].name.load(std::memory_order_relaxed) != name) continue;
    const EventHook h = g_hooks[i].fn.load(std::memory_order_acquire);
    bool allow = true;
    if (h) {
      try {
        allow = h(self_addr, fn_addr, parms);
      } catch (...) {
        LOG_ERROR("Event hook threw a C++ exception (ignored)");
      }
    }
    if (!allow) return;  // skipped: an event the mod suppresses (e.g. client-side AI spawns)
  }
  if (g_trace_on.load(std::memory_order_relaxed)) TraceRecord(fn_addr, self_addr, t_depth);
  if (t_depth < kStack) g_stack[t_depth] = fn_addr;
  if (g_watch_on.load(std::memory_order_relaxed) && IsWatched(name)) {
    WatchedCall(self, function, parms, result);
  } else {
    ++t_depth;
    g_original(self, function, parms, result);
    --t_depth;
  }
  if (t_depth != 0) return;

  // Outermost call on the game thread.
  for (int i = 0; i < kCand; ++i)
    if (name == g_cand_name[i]) Bump(g_cand_calls[i]);
  if (name != g_drain_name.load(std::memory_order_relaxed)) return;
  const bool any_cb = g_any_frame_cb.load(std::memory_order_acquire);
  const bool pending = g_pending.load(std::memory_order_acquire);
  if (!any_cb && !pending) return;
  ++t_depth;  // tasks that call ProcessEvent must not drain recursively
  for (auto& slot : g_frame_cb) {
    const auto frame_cb = slot.load(std::memory_order_acquire);
    if (!frame_cb) continue;
    try {
      frame_cb();
    } catch (...) {
      LOG_ERROR("Game-thread frame callback threw a C++ exception (ignored)");
    }
  }
  if (pending) Drain();
  --t_depth;
}

}  // namespace

bool CallProcessEvent(uintptr_t obj, uintptr_t function, void* parms) {
  if (!g_original || !IsGameThread()) return false;
  ++t_depth;  // never let a nested outermost call drain the queue from inside a task
  g_original(reinterpret_cast<void*>(obj), reinterpret_cast<void*>(function), parms, nullptr);
  --t_depth;
  return true;
}

namespace {

// ---- resolution --------------------------------------------------------------------------

constexpr int kMaxSlots = 160;
constexpr size_t kMaxBody = 0x600;

struct Text {
  uintptr_t start = 0;
  size_t size = 0;
  bool Contains(uintptr_t a) const { return a >= start && a < start + size; }
};

// Function bytes up to the first int3 padding (MSVC pads between functions with CC).
std::vector<uint8_t> Body(const Text& text, uintptr_t fn) {
  std::vector<uint8_t> b;
  if (!text.Contains(fn)) return b;
  const size_t n = (std::min)(kMaxBody, text.start + text.size - fn);
  b.resize(n);
  if (!core::SafeCopy(b.data(), reinterpret_cast<const void*>(fn), n)) return {};
  for (size_t i = 1; i < b.size(); ++i)
    if (b[i - 1] == 0xCC && b[i] == 0xCC) {
      b.resize(i - 1);
      break;
    }
  return b;
}

// Targets of direct call/jmp rel32 (E8/E9) in a body. Byte-level, so it can include some
// false positives; the intersection tests below are what make the result reliable.
std::set<uintptr_t> Calls(const Text& text, uintptr_t fn) {
  std::set<uintptr_t> out;
  const auto b = Body(text, fn);
  for (size_t i = 0; i + 5 <= b.size(); ++i) {
    if (b[i] != 0xE8 && b[i] != 0xE9) continue;
    int32_t rel;
    std::memcpy(&rel, &b[i + 1], 4);
    out.insert(fn + i + 5 + rel);
  }
  return out;
}

bool ReadVtable(uintptr_t object, const Text& text, std::vector<uintptr_t>& out) {
  uintptr_t vt = 0;
  if (!object || !core::SafeRead(object, vt)) return false;
  uintptr_t slots[kMaxSlots];
  if (!core::SafeCopy(slots, reinterpret_cast<const void*>(vt), sizeof(slots))) return false;
  out.clear();
  for (uintptr_t s : slots) {
    if (!text.Contains(s)) break;
    out.push_back(s);
  }
  return !out.empty();
}

void SetStatus(const char* fmt, ...) {
  char buf[256];
  va_list ap;
  va_start(ap, fmt);
  std::vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  std::lock_guard lock(g_stats_mutex);
  g_stats.status = buf;
}

enum class Res { kOk, kRetry, kFatal };

// Derivation (tools/recon/find_processevent.py, docs/signatures.md): no RTTI in this exe, so
// ProcessEvent is identified by behaviour. It is the UObject vtable slot whose function
//   (a) calls the MSVC stack probe (_alloca_probe: FFrame locals are sized at runtime),
//   (b) returns with `ret 0Ch` (thiscall, 3 stack args: Function, Parms, Result),
//   (c) is overridden in the AActor vtable by a function that calls the UObject one
//       (UE3 AActor::ProcessEvent filters events, then calls Super).
// Verified on exe SHA-256 BFE69D10...88CA876C4 (CL 29795): exactly one match, slot 31 (+0x7C),
// RVA 0x27A920; the probe is unique at RVA 0xD90250.
Res Resolve(uintptr_t& fn_out, int& slot_out) {
  HMODULE exe = GetModuleHandleW(nullptr);
  const auto sec = core::pattern::Section(exe, ".text");
  const Text text{sec.start, sec.size};

  const auto probes = core::pattern::FindAll(
      exe, "51 8D 4C 24 04 2B C8 1B C0 F7 D0 23 C8 8B C4 25 00 F0 FF FF", ".text", 4);
  if (probes.size() != 1) {
    SetStatus("stack probe: %zu matches (need 1)", probes.size());
    return Res::kFatal;
  }
  const uintptr_t probe = probes[0];

  // Engine.u may still be loading when ue::Ready() first turns true: retryable (#3).
  std::vector<uintptr_t> vobj, vact;
  if (!ReadVtable(obj::FindByPath("Core.Default__Object"), text, vobj) ||
      !ReadVtable(obj::FindByPath("Engine.Default__Actor"), text, vact)) {
    SetStatus("waiting for Default__Object / Default__Actor");
    return Res::kRetry;
  }

  int matches = 0;
  for (size_t i = 0; i < vobj.size() && i < vact.size(); ++i) {
    const uintptr_t fo = vobj[i], fa = vact[i];
    if (fa == fo || !Calls(text, fo).count(probe)) continue;
    const auto b = Body(text, fo);
    if (b.size() < 3 || b[b.size() - 3] != 0xC2 || b[b.size() - 2] != 0x0C || b[b.size() - 1] != 0x00)
      continue;
    if (!Calls(text, fa).count(fo)) continue;
    ++matches;
    fn_out = fo;
    slot_out = static_cast<int>(i);
  }
  if (matches != 1) {
    SetStatus("ProcessEvent: %d candidates (need exactly 1)", matches);
    return Res::kFatal;
  }
  return Res::kOk;
}

int FindNameIndex(const char* s) {
  const int n = ue::names::Count();
  for (int i = 0; i < n; ++i)
    if (ue::names::Get(i) == s) return i;
  return -1;
}

void ArmGameThread() {
  if (g_game_tid.load(std::memory_order_relaxed)) return;
  HWND hwnd = ui::d3d11::GameWindow();
  if (!hwnd) return;
  const DWORD tid = GetWindowThreadProcessId(hwnd, nullptr);
  if (!tid) return;
  core::crash::game = tid;
  g_game_tid.store(tid, std::memory_order_relaxed);
  LOG_INFO("Game thread = owner of HWND %p: thread %lu", static_cast<void*>(hwnd), tid);
}

void PickDrainPoint(const uint32_t (&rate)[kCand]) {
  if (g_drain_name.load(std::memory_order_relaxed) >= 0) return;
  for (int i = 0; i < kCand; ++i) {
    // Per-frame: at least ~15 fps, at most a few calls per frame at high frame rates.
    if (g_cand_name[i] >= 0 && rate[i] >= 15 && rate[i] <= 500) {
      g_drain_name.store(g_cand_name[i], std::memory_order_relaxed);
      LOG_INFO("Game-thread drain point: %s (%u depth-0 calls/s)", kDrainCandidates[i], rate[i]);
      SetStatus("active (drains on %s)", kDrainCandidates[i]);
      return;
    }
  }
}

}  // namespace

bool Install() {
  {
    std::lock_guard lock(g_stats_mutex);
    if (g_stats.installed) return true;
  }
  // Only the sampler thread calls Install(): plain statics are fine.
  static bool fatal = false;
  static int tries = 0;
  static ULONGLONG next_try = 0;
  if (fatal || GetTickCount64() < next_try) return false;
  next_try = GetTickCount64() + 2000;

  uintptr_t pe = 0;
  int slot = -1;
  switch (Resolve(pe, slot)) {
    case Res::kOk:
      break;
    case Res::kRetry:
      if (++tries < 30) return false;
      SetStatus("Default__Actor not found after %d tries", tries);
      [[fallthrough]];
    case Res::kFatal:
      fatal = true;
      LOG_ERROR("Game-thread hook disabled: %s", GetStats().status.c_str());
      return false;
  }
  const auto rva = static_cast<unsigned>(pe - reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)));
  LOG_INFO("ProcessEvent: UObject vtable slot %d (+0x%X) @%p (RVA 0x%X)", slot, slot * 4,
           reinterpret_cast<void*>(pe), rva);

  // Everything the detour reads must be set before the hook goes live.
  g_name_off = ue::L().obj_name;
  for (int i = 0; i < kCand; ++i) g_cand_name[i] = FindNameIndex(kDrainCandidates[i]);
  if (g_name_off < 0) {
    fatal = true;
    SetStatus("UObject::Name offset unknown");
    return false;
  }

  if (!core::hooks::Init() ||
      !core::hooks::Install(reinterpret_cast<void*>(pe), reinterpret_cast<void*>(&ProcessEventDetour),
                            reinterpret_cast<void**>(&g_original), "UObject::ProcessEvent")) {
    fatal = true;
    SetStatus("MinHook failed (see log)");
    return false;
  }
  std::lock_guard lock(g_stats_mutex);
  g_stats.installed = true;
  g_stats.vtable_slot = slot;
  g_stats.process_event = pe;
  g_stats.status = "active (waiting for a per-frame drain point)";
  return true;
}

void Post(std::function<void()> task) {
  {
    std::lock_guard lock(g_queue_mutex);
    if (g_queue.size() >= kMaxQueue) {
      g_dropped.fetch_add(1, std::memory_order_relaxed);
      return;  // hook inactive or no drain point yet: never grow without bound
    }
    g_queue.push_back(std::move(task));
  }
  g_pending.store(true, std::memory_order_release);
}

int AddEventHook(int name_index, EventHook fn) {
  static std::mutex m;
  std::lock_guard lock(m);
  const int n = g_hook_count.load(std::memory_order_relaxed);
  for (int i = 0; i < n; ++i) {  // reuse a freed slot
    if (g_hooks[i].fn.load() == nullptr && g_hooks[i].name.load() == -1) {
      g_hooks[i].name.store(name_index, std::memory_order_relaxed);
      g_hooks[i].fn.store(fn, std::memory_order_release);
      return i;
    }
  }
  if (n >= kHooks || name_index < 0) return -1;
  g_hooks[n].name.store(name_index, std::memory_order_relaxed);
  g_hooks[n].fn.store(fn, std::memory_order_release);
  g_hook_count.store(n + 1, std::memory_order_release);
  return n;
}

void RemoveEventHook(int handle) {
  if (handle < 0 || handle >= kHooks) return;
  g_hooks[handle].fn.store(nullptr, std::memory_order_release);
  g_hooks[handle].name.store(-1, std::memory_order_release);
}

void StartTrace() {
  // The detour only writes g_trace while g_trace_on; clear it first (we are not tracing).
  g_trace_on.store(false);
  Sleep(50);
  std::memset(g_trace, 0, sizeof(g_trace));
  g_trace_n = 0;
  g_trace_on.store(true);
}

std::vector<TraceHit> StopTrace() {
  g_trace_on.store(false);
  Sleep(100);  // let an in-flight TraceRecord on the game thread finish
  std::vector<TraceHit> out;
  for (const auto& t : g_trace)
    if (t.fn) out.push_back({t.fn, t.cls, t.count, t.first, t.min_depth});
  std::sort(out.begin(), out.end(), [](const TraceHit& a, const TraceHit& b) { return a.first < b.first; });
  return out;
}

void SetWatch(const std::vector<int>& names) {
  g_watch_on.store(false);
  for (int i = 0; i < kWatchNames; ++i)
    g_watch_names[i].store(i < static_cast<int>(names.size()) ? names[i] : -1);
  g_watch_on.store(!names.empty());
}

std::vector<WatchHit> TakeWatchHits() {
  std::lock_guard lock(g_watch_mutex);
  std::vector<WatchHit> out;
  out.swap(g_watch_hits);
  return out;
}

void AddFrameCallback(void (*fn)()) {
  static std::mutex m;
  std::lock_guard lock(m);
  for (auto& slot : g_frame_cb)
    if (slot.load() == fn) return;
  for (auto& slot : g_frame_cb) {
    if (!slot.load()) {
      slot.store(fn, std::memory_order_release);
      g_any_frame_cb.store(true, std::memory_order_release);
      return;
    }
  }
  LOG_ERROR("No free game-thread frame callback slot");
}

bool IsGameThread() {
  const uint32_t g = g_game_tid.load(std::memory_order_relaxed);
  return g && g == GetCurrentThreadId();
}

Stats GetStats() {
  std::lock_guard lock(g_stats_mutex);
  Stats s = g_stats;
  s.game_thread_id = g_game_tid.load(std::memory_order_relaxed);
  s.foreign_calls = g_foreign.load(std::memory_order_relaxed);
  s.tasks_run = g_tasks_run.load(std::memory_order_relaxed);
  return s;
}

void Tick() {
  static ULONGLONG last_ms = 0;
  static uint32_t last_calls = 0, last_cand[kCand] = {};
  static bool logged_seen = false;
  static uint32_t last_dropped = 0;

  ArmGameThread();

  const ULONGLONG now = GetTickCount64();
  if (now - last_ms >= 1000) {
    const auto dt = static_cast<uint32_t>(now - last_ms);
    const uint32_t c = g_calls.load(std::memory_order_relaxed);
    uint32_t rate[kCand] = {};
    for (int i = 0; i < kCand; ++i) {
      const uint32_t v = g_cand_calls[i].load(std::memory_order_relaxed);
      rate[i] = last_ms ? (v - last_cand[i]) * 1000 / dt : 0;  // uint32 wrap-safe
      last_cand[i] = v;
    }
    const uint32_t per_sec = last_ms ? (c - last_calls) * 1000 / dt : 0;
    last_calls = c;
    const bool first = last_ms == 0;
    last_ms = now;
    if (!first && GetStats().installed) PickDrainPoint(rate);
    std::lock_guard lock(g_stats_mutex);
    g_stats.calls_per_sec = per_sec;
  }

  const uint32_t dropped = g_dropped.load(std::memory_order_relaxed);
  if (dropped != last_dropped) {
    LOG_WARN("Game-thread queue full: %u task(s) dropped so far", dropped);
    last_dropped = dropped;
  }

  if (!logged_seen && g_seen_n.load(std::memory_order_acquire) >= kSeen) {
    logged_seen = true;
    std::string list;
    for (int i = 0; i < kSeen; ++i) {
      const uintptr_t fn = g_seen[i].load(std::memory_order_relaxed);
      if (i) list += ", ";
      list += obj::IsValid(fn) ? obj::PathOf(fn) : "<invalid>";
    }
    LOG_INFO("ProcessEvent: game thread %u, first functions: %s", g_game_tid.load(), list.c_str());
  }
}

}  // namespace it::game::gt
