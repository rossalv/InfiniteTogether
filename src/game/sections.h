#pragma once
#include <atomic>
#include <cstdint>
#include <string>

#include "net/protocol.h"

// The floating sections this game has shown since the map was loaded: bit n = section n.
//
// Positions on the wire are relative to the floating section the actor rides (0 = the level
// itself; The O.P.S. Zeal's deck is section 1 and bobs at its own phase in each game). An
// actor of ours that stands in for one on the other PC (an enemy copy, the other player's
// puppet) is moved into the sender's section, but only into a section that exists here:
// moving an actor into one that does not can crash the game. A section counts as existing
// once the player's own pawn or one of this game's enemies was in it ("seen").
//
// The map's name does not change between the Clash in the Clouds hub and an arena (the arena
// streams in under DLCA_Master_P), and the only way out of an arena is a full reload, which
// passes through another map: so within one name the set only grows, and a section seen once
// is still there.
//
// Set from the sampler thread and the game thread; cleared by the sampler on a map change.
namespace it::game::sections {

inline std::atomic<uint32_t> g_seen[net::proto::kMaxSection / 32 + 1] = {};

inline void See(int s) {
  if (s >= 0 && s <= net::proto::kMaxSection)
    g_seen[s / 32].fetch_or(1u << (s % 32), std::memory_order_relaxed);
}

inline bool Seen(int s) {
  return s >= 0 && s <= net::proto::kMaxSection &&
         ((g_seen[s / 32].load(std::memory_order_relaxed) >> (s % 32)) & 1u) != 0;
}

inline void Forget() {
  for (auto& w : g_seen) w.store(0, std::memory_order_relaxed);
}

// Sampler thread only, every sample: a new map forgets the old map's sections; the section the
// player's own pawn is in counts as seen.
inline void NotePlayer(const std::string& map, bool has_pawn, int section) {
  static std::string last_map;
  if (map != last_map) {
    last_map = map;
    Forget();
  }
  if (has_pawn) See(section);
}

}  // namespace it::game::sections
