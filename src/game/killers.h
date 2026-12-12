#pragma once
#include <cstddef>
#include <cstdint>
#include <unordered_map>

// Who killed which pawn, as XGameInfo.Killed reported it (game/combat.cpp), until the pawn's
// death has been sent. Kills of pawns nobody asks about (not tracked: the player, Elizabeth's
// summons) would pile up, so the table is bounded: when full, entries older than kMaxAgeMs go,
// and if that frees nothing, the oldest one. A fresh kill is therefore never lost to make room
// (before 0.9.0 the whole table was cleared at 256 entries, which could drop the kill of a pawn
// destroyed in the same tick and make its death look like a vanish). Pure: tests/killers_test.cpp.
namespace it::game {

class Killers {
 public:
  static constexpr size_t kMax = 256;
  static constexpr uint64_t kMaxAgeMs = 30000;

  // An address can be reused by a new pawn: a second kill at the same address overwrites.
  void Put(uintptr_t pawn, uintptr_t killer, uint64_t now_ms) {
    auto it = map_.find(pawn);
    if (it != map_.end()) {
      it->second = {killer, now_ms};
      return;
    }
    if (map_.size() >= kMax) MakeRoom(now_ms);
    map_.emplace(pawn, Entry{killer, now_ms});
  }
  bool Has(uintptr_t pawn) const { return map_.find(pawn) != map_.end(); }
  // The killer (0 if the game named none, or the pawn is not in the table: ask Has first).
  uintptr_t Get(uintptr_t pawn) const {
    const auto it = map_.find(pawn);
    return it == map_.end() ? 0 : it->second.killer;
  }
  bool Erase(uintptr_t pawn) { return map_.erase(pawn) != 0; }
  void Clear() { map_.clear(); }
  size_t Size() const { return map_.size(); }

 private:
  struct Entry {
    uintptr_t killer = 0;
    uint64_t t = 0;
  };
  void MakeRoom(uint64_t now_ms) {
    for (auto it = map_.begin(); it != map_.end();) {
      if (now_ms - it->second.t > kMaxAgeMs) it = map_.erase(it);
      else ++it;
    }
    if (map_.size() < kMax) return;
    auto oldest = map_.begin();
    for (auto it = map_.begin(); it != map_.end(); ++it)
      if (it->second.t < oldest->second.t) oldest = it;
    map_.erase(oldest);
  }
  std::unordered_map<uintptr_t, Entry> map_;
};

}  // namespace it::game
