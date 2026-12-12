// Tests for the bounded kill table (src/game/killers.h).
#include <cstdio>

#include "game/killers.h"

using it::game::Killers;

static int g_fail = 0;
#define CHECK(c)                                                  \
  do {                                                            \
    if (!(c)) {                                                   \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);    \
      ++g_fail;                                                   \
    }                                                             \
  } while (0)

int main() {
  {
    Killers k;
    CHECK(k.Size() == 0 && !k.Has(0x1000) && k.Get(0x1000) == 0 && !k.Erase(0x1000));
    k.Put(0x1000, 0xAAAA, 100);
    k.Put(0x2000, 0, 200);  // the game named no killer (fell off the map)
    CHECK(k.Size() == 2 && k.Has(0x1000) && k.Get(0x1000) == 0xAAAA);
    CHECK(k.Has(0x2000) && k.Get(0x2000) == 0);
    k.Put(0x1000, 0xBBBB, 300);  // a new pawn at a reused address
    CHECK(k.Size() == 2 && k.Get(0x1000) == 0xBBBB);
    CHECK(k.Erase(0x1000) && !k.Has(0x1000) && k.Size() == 1);
    k.Clear();
    CHECK(k.Size() == 0);
  }
  {
    // Full of old entries: they all go when a new kill needs room.
    Killers k;
    for (size_t i = 0; i < Killers::kMax; ++i) k.Put(0x10000 + i * 16, 1, 1000 + i);
    CHECK(k.Size() == Killers::kMax);
    k.Put(0x1000, 0xAAAA, 1000 + Killers::kMax);  // 256 ms later: nothing is old yet, the oldest goes
    CHECK(k.Size() == Killers::kMax && k.Has(0x1000) && !k.Has(0x10000) && k.Has(0x10010));
    k.Put(0x2000, 0xBBBB, 1000 + Killers::kMaxAgeMs + 1000);  // 31 s later: every old one goes
    CHECK(k.Has(0x2000) && k.Has(0x1000) == false && k.Size() == 1);
  }
  {
    // The case the old "clear everything at 256" lost: a fresh kill of a tracked pawn survives
    // any number of untracked kills that come after it within the age limit... as long as fewer
    // than kMax fresher ones arrive.
    Killers k;
    k.Put(0xDEAD0, 0xAAAA, 50000);
    for (size_t i = 0; i < Killers::kMax - 1; ++i) k.Put(0x10000 + i * 16, 1, 40000 + i);  // older ones
    CHECK(k.Size() == Killers::kMax);
    for (size_t i = 0; i < 100; ++i) k.Put(0x90000 + i * 16, 1, 50001 + i);  // 100 more, newer
    CHECK(k.Size() == Killers::kMax);
    CHECK(k.Has(0xDEAD0) && k.Get(0xDEAD0) == 0xAAAA);  // the 100 oldest went instead
    CHECK(!k.Has(0x10000) && !k.Has(0x10000 + 99 * 16) && k.Has(0x10000 + 100 * 16));
    // Overwriting an entry never evicts.
    k.Put(0xDEAD0, 0xCCCC, 50200);
    CHECK(k.Size() == Killers::kMax && k.Get(0xDEAD0) == 0xCCCC);
  }
  if (g_fail) {
    std::printf("%d check(s) failed\n", g_fail);
    return 1;
  }
  std::printf("killers: all checks passed\n");
  return 0;
}
