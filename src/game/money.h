#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

#include "net/protocol.h"

// Money (Silver Eagles) between the two players (0.10.0, protocol 8). Pure logic, no game
// access: unit-tested (tests/money_test.cpp). The game side is game/actions.cpp.
//
// Each PC is its own game with its own wallet and its own purchases, so there is no single
// wallet to copy. Two settings ([Money] Share in the ini, a checkbox in the overlay; the
// host's setting rules the session):
//   0  separate       nothing is sent or changed.
//   1  shared income  whatever one player's game pays out (a kill, a wave, a pick-up), the
//                     other player gets as well. Spending stays each player's own.
//
// Some income both games pay out by themselves (both count the same kill or the same wave).
// Mirroring that as well would pay it twice, and which income that is depends on the game's
// rules, which the mod does not know. So income is MATCHED: a report from the other PC is
// held for a moment (kGraceMs); if our own game pays the same amount within kMatchWindowMs
// (before or after), the two are the same event and nothing is added. Only what stays
// unmatched is added to our wallet.
namespace it::game::money {

inline constexpr uint32_t kMatchWindowMs = 3000;
inline constexpr uint32_t kGraceMs = 2000;
inline constexpr int32_t kMaxOne = 5000;         // a single reported gain above this is refused
inline constexpr int32_t kMaxPerMinute = 30000;  // more mirrored income than this in a minute is refused
inline constexpr int32_t kMaxBalance = 9999999;  // a wallet outside 0..this was not read right

inline bool PlausibleBalance(int32_t b) { return b >= 0 && b <= kMaxBalance; }

struct Ledger {
  struct Entry {
    int32_t amount = 0;
    uint32_t at_ms = 0;
  };
  std::vector<Entry> local;    // our own recent gains, not matched with a report yet
  std::vector<Entry> pending;  // reported gains waiting out the grace time
  std::vector<Entry> paid;     // what we added in the last minute (for kMaxPerMinute)
  // Totals since the session began (overlay, log).
  int64_t own_gained = 0, own_spent = 0, mirrored = 0, matched = 0, refused = 0;

  void Clear() { *this = Ledger{}; }

  // Our own game changed our wallet by `delta` (never the mod's own additions).
  void Local(int32_t delta, uint32_t now_ms) {
    if (delta < 0) {
      own_spent -= delta;
      return;
    }
    if (delta == 0) return;
    own_gained += delta;
    Prune(now_ms);
    for (auto it = pending.begin(); it != pending.end(); ++it) {
      if (it->amount == delta) {  // the other game paid the same: one event, paid on both
        matched += delta;
        pending.erase(it);
        return;
      }
    }
    local.push_back({delta, now_ms});
  }

  // The other player's game changed that player's wallet by `delta`.
  void Remote(int32_t delta, uint32_t now_ms) {
    if (delta <= 0) return;  // spending is that player's own
    if (delta > kMaxOne) {
      refused += delta;
      return;
    }
    Prune(now_ms);
    for (auto it = local.begin(); it != local.end(); ++it) {
      if (it->amount == delta) {
        matched += delta;
        local.erase(it);
        return;
      }
    }
    pending.push_back({delta, now_ms});
  }

  // What is to be added to our wallet now: reports whose grace time is over. 0 = nothing.
  int32_t Due(uint32_t now_ms) {
    Prune(now_ms);
    int32_t minute = 0;
    for (const Entry& e : paid) minute += e.amount;
    int32_t due = 0;
    for (auto it = pending.begin(); it != pending.end();) {
      if (now_ms - it->at_ms < kGraceMs) {
        ++it;
        continue;
      }
      if (minute + due + it->amount > kMaxPerMinute) {
        refused += it->amount;
      } else {
        due += it->amount;
      }
      it = pending.erase(it);
    }
    if (due > 0) {
      paid.push_back({due, now_ms});
      mirrored += due;
    }
    return due;
  }

  // Due() said `amount`, but it could not be added (no wallet right now): not counted.
  void Unpay(int32_t amount) {
    mirrored -= amount;
    if (!paid.empty()) paid.pop_back();
  }

 private:
  void Prune(uint32_t now_ms) {
    std::erase_if(local, [now_ms](const Entry& e) { return now_ms - e.at_ms > kMatchWindowMs; });
    std::erase_if(paid, [now_ms](const Entry& e) { return now_ms - e.at_ms > 60000; });
  }
};

// The setting that rules: the host's own, and on the client the host's once it is known.
inline uint8_t EffectiveMode(bool we_host, uint8_t own, bool host_known, uint8_t host_mode) {
  const uint8_t m = we_host || !host_known ? own : host_mode;
  return m <= net::proto::kLastMoneyMode ? m : net::proto::kMoneySeparate;
}

inline const char* ModeName(uint8_t mode) {
  return mode == net::proto::kMoneySharedIncome ? "shared income" : "separate";
}

}  // namespace it::game::money
