#pragma once
#include <atomic>
#include <cstdint>

namespace it::core::crash {

// Published outside the handler. Only static string literals may be recorded.
inline std::atomic<uint32_t> game{}, render{}, sampler{}, network{}, init{};
inline std::atomic<const char*> last{"startup"};
static_assert(decltype(last)::is_always_lock_free && decltype(game)::is_always_lock_free);

// The DLL is pinned. The synchronous log handle must remain open for process lifetime.
bool Install(void* file);

}  // namespace it::core::crash
