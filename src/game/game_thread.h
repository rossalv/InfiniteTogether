#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Game-thread access via a hook on UObject::ProcessEvent (Phase 3).
// Everything that CALLS game code or WRITES UObject memory must run through Post().
namespace it::game::gt {

// Resolves ProcessEvent and hooks it. Needs ue::Ready(). Idempotent; fails soft (logs and
// leaves the feature disabled). Call from the sampler thread.
bool Install();

// Queues `task` to run on the game thread, once per frame, right after the per-frame drain
// event (PlayerInput or PlayerTick, measured at runtime) returns at the outermost level. Tasks
// run in order and must be short and non-blocking. They do NOT run during loading screens
// (no per-frame events then). Pointers captured earlier may be stale: re-validate them inside
// the task. The queue is capped (1024); excess tasks are dropped and logged.
void Post(std::function<void()> task);

bool IsGameThread();

// `fn` runs on the game thread once per frame at the drain point, before queued tasks, for
// as long as the hook lives (not during loading screens). Up to 4 callbacks, run in the order
// added; adding one twice is a no-op. Each must be short, must not block and must
// re-validate every game pointer it uses.
void AddFrameCallback(void (*fn)());

// Calls the ORIGINAL UObject::ProcessEvent (no detour bookkeeping). Game thread only, from a
// Post() task; callers validate obj/function first (see game/call.h). False if not installed.
bool CallProcessEvent(uintptr_t obj, uintptr_t function, void* parms);

// ---- event hooks (Phase 5) ----------------------------------------------------------------
// `fn` runs on the game thread BEFORE every ProcessEvent call (any depth) of a UFunction whose
// FName index is `name_index` (subclass overrides share the name). Return false to SKIP the
// call (the engine sees it return with the params untouched). Keep it cheap: it runs inside
// game code. Must re-validate pointers; must not block. Up to 16 hooks; returns a handle >= 0.
using EventHook = bool (*)(uintptr_t self, uintptr_t function, void* parms);
int AddEventHook(int name_index, EventHook fn);
void RemoveEventHook(int handle);

// ---- recon probes (dev commands, tools only) -------------------------------------------------
// Trace: counts every distinct (UFunction, class of self) seen by ProcessEvent on the game
// thread, at any depth, until StopTrace.
struct TraceHit {
  uintptr_t fn = 0, cls = 0;
  uint32_t count = 0, first = 0;  // first = order of first appearance
  int min_depth = 0;
};
void StartTrace();
std::vector<TraceHit> StopTrace();
// Watch: records calls of functions whose FName index is in `names` (max 8; empty = off):
// self, the enclosing ProcessEvent stack, and the parameter block before and after the call.
struct WatchHit {
  uint32_t tick = 0;  // GetTickCount
  uintptr_t self = 0, fn = 0;
  int depth = 0;
  uintptr_t stack[8] = {};  // enclosing functions, innermost first
  uint8_t pre[256] = {}, post[256] = {};
};
void SetWatch(const std::vector<int>& names);
std::vector<WatchHit> TakeWatchHits();

struct Stats {
  bool installed = false;
  std::string status;           // human-readable state / failure reason
  int vtable_slot = -1;         // ProcessEvent slot in the UObject vtable
  uintptr_t process_event = 0;  // absolute address
  uint32_t game_thread_id = 0;
  uint32_t calls_per_sec = 0;
  uint64_t foreign_calls = 0;   // ProcessEvent calls seen on other threads (expected 0)
  uint64_t tasks_run = 0;
};
Stats GetStats();

// Called periodically by the sampler thread: updates calls/s and logs one-time diagnostics.
void Tick();

}  // namespace it::game::gt
