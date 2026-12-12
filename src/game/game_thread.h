#pragma once
#include <cstdint>
#include <functional>
#include <string>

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
// as long as the hook lives (not during loading screens). One callback; nullptr clears it.
// It must be short, must not block and must re-validate every game pointer it uses.
void SetFrameCallback(void (*fn)());

// Calls the ORIGINAL UObject::ProcessEvent (no detour bookkeeping). Game thread only, from a
// Post() task; callers validate obj/function first (see game/call.h). False if not installed.
bool CallProcessEvent(uintptr_t obj, uintptr_t function, void* parms);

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
