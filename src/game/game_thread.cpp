#include "game/game_thread.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <set>
#include <vector>

#include "core/hooks.h"
#include "core/log.h"
#include "core/pattern.h"
#include "core/safe_read.h"
#include "ue/objects.h"

namespace it::game::gt {
namespace {

namespace obj = ue::objects;

// ---- state shared between threads -------------------------------------------------------

using ProcessEventFn = void(__thiscall*)(void* self, void* function, void* parms, void* result);
ProcessEventFn g_original = nullptr;

std::atomic<uint32_t> g_game_tid{0};  // first thread that called ProcessEvent
std::atomic<uint64_t> g_calls{0};
std::atomic<uint64_t> g_foreign{0};
std::atomic<uint64_t> g_tasks_run{0};
std::atomic<bool> g_pending{false};  // fast check so the hot path never takes the lock

std::mutex g_queue_mutex;
std::vector<std::function<void()>> g_queue;

// First distinct UFunctions seen, logged once by Tick() as a sanity check that the hooked
// function really is ProcessEvent. Written only by the game thread while g_seen_n < kSeen.
constexpr int kSeen = 24;
std::atomic<uintptr_t> g_seen[kSeen];
std::atomic<int> g_seen_n{0};

thread_local int t_depth = 0;  // ProcessEvent nesting on this thread

std::mutex g_stats_mutex;  // guards the non-atomic Stats fields
Stats g_stats;

// ---- the detour (hot path: called thousands of times per frame) -------------------------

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
  g_calls.fetch_add(1, std::memory_order_relaxed);
  const uint32_t tid = GetCurrentThreadId();
  uint32_t game = g_game_tid.load(std::memory_order_relaxed);
  if (!game) {
    g_game_tid.compare_exchange_strong(game, tid);
    game = g_game_tid.load(std::memory_order_relaxed);
  }
  if (tid != game) {
    g_foreign.fetch_add(1, std::memory_order_relaxed);
    g_original(self, function, parms, result);
    return;
  }

  RecordSeen(reinterpret_cast<uintptr_t>(function));
  ++t_depth;
  g_original(self, function, parms, result);
  --t_depth;
  // Run queued work only at the outermost level, so tasks never interleave with a
  // half-finished script call on this thread. Drain() posts can re-enter ProcessEvent;
  // the depth counter keeps them from draining recursively.
  if (t_depth == 0 && g_pending.load(std::memory_order_acquire)) {
    ++t_depth;
    Drain();
    --t_depth;
  }
}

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

// Derivation (tools/recon/find_processevent.py, docs/signatures.md): no RTTI in this exe, so
// ProcessEvent is identified by behaviour. It is the UObject vtable slot whose function
//   (a) calls the MSVC stack probe (_alloca_probe: FFrame locals are sized at runtime),
//   (b) returns with `ret 0Ch` (thiscall, 3 stack args: Function, Parms, Result),
//   (c) is overridden in the AActor vtable by a function that calls the UObject one
//       (UE3 AActor::ProcessEvent filters events, then calls Super).
// Verified on CL 29795: exactly one match, slot 31 (+0x7C), RVA 0x27A920.
uintptr_t Resolve(int& slot_out) {
  HMODULE exe = GetModuleHandleW(nullptr);
  const auto sec = core::pattern::Section(exe, ".text");
  const Text text{sec.start, sec.size};

  const auto probes = core::pattern::FindAll(
      exe, "51 8D 4C 24 04 2B C8 1B C0 F7 D0 23 C8 8B C4 25 00 F0 FF FF", ".text", 4);
  if (probes.size() != 1) {
    SetStatus("stack probe: %zu matches (need 1)", probes.size());
    return 0;
  }
  const uintptr_t probe = probes[0];

  std::vector<uintptr_t> vobj, vact;
  if (!ReadVtable(obj::FindByPath("Core.Default__Object"), text, vobj) ||
      !ReadVtable(obj::FindByPath("Engine.Default__Actor"), text, vact)) {
    SetStatus("Default__Object / Default__Actor vtable not readable");
    return 0;
  }

  uintptr_t found = 0;
  int matches = 0;
  for (size_t i = 0; i < vobj.size() && i < vact.size(); ++i) {
    const uintptr_t fo = vobj[i], fa = vact[i];
    if (fa == fo || !Calls(text, fo).count(probe)) continue;
    const auto b = Body(text, fo);
    if (b.size() < 3 || b[b.size() - 3] != 0xC2 || b[b.size() - 2] != 0x0C || b[b.size() - 1] != 0x00)
      continue;
    if (!Calls(text, fa).count(fo)) continue;
    ++matches;
    found = fo;
    slot_out = static_cast<int>(i);
  }
  if (matches != 1) {
    SetStatus("ProcessEvent: %d candidates (need exactly 1)", matches);
    return 0;
  }
  return found;
}

}  // namespace

bool Install() {
  {
    std::lock_guard lock(g_stats_mutex);
    if (g_stats.installed) return true;
  }
  static bool attempted = false;  // only the sampler thread calls Install()
  if (attempted) return false;
  attempted = true;

  int slot = -1;
  const uintptr_t pe = Resolve(slot);
  if (!pe) {
    LOG_ERROR("Game-thread hook disabled: %s", GetStats().status.c_str());
    return false;
  }
  const auto rva = static_cast<unsigned>(pe - reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)));
  LOG_INFO("ProcessEvent: UObject vtable slot %d (+0x%X) @%p (RVA 0x%X)", slot, slot * 4,
           reinterpret_cast<void*>(pe), rva);

  if (!core::hooks::Init() ||
      !core::hooks::Install(reinterpret_cast<void*>(pe), reinterpret_cast<void*>(&ProcessEventDetour),
                            reinterpret_cast<void**>(&g_original), "UObject::ProcessEvent")) {
    SetStatus("MinHook failed (see log)");
    return false;
  }
  std::lock_guard lock(g_stats_mutex);
  g_stats.installed = true;
  g_stats.vtable_slot = slot;
  g_stats.process_event = pe;
  g_stats.status = "active";
  return true;
}

void Post(std::function<void()> task) {
  {
    std::lock_guard lock(g_queue_mutex);
    g_queue.push_back(std::move(task));
  }
  g_pending.store(true, std::memory_order_release);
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
  static uint64_t last_calls = 0;
  static bool logged_seen = false;

  const ULONGLONG now = GetTickCount64();
  if (now - last_ms >= 1000) {
    const uint64_t c = g_calls.load(std::memory_order_relaxed);
    const auto rate = last_ms ? static_cast<uint32_t>((c - last_calls) * 1000 / (now - last_ms)) : 0;
    last_ms = now;
    last_calls = c;
    std::lock_guard lock(g_stats_mutex);
    g_stats.calls_per_sec = rate;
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
