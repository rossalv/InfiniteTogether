// Tests for game/money.h (income shared between the two players without paying twice).
#include <cstdint>
#include <cstdio>

#include "game/money.h"

namespace {
int g_failed = 0;
void Check(bool ok, const char* what, int line) {
  if (ok) return;
  ++g_failed;
  std::printf("FAIL line %d: %s\n", line, what);
}
#define CHECK(x) Check((x), #x, __LINE__)

namespace mn = it::game::money;
namespace pr = it::net::proto;
}  // namespace

int main() {
  {  // The other player picks something up that our game did not pay: added after the grace time.
    mn::Ledger l;
    l.Remote(25, 1000);
    CHECK(l.Due(1000) == 0 && l.Due(1000 + mn::kGraceMs - 1) == 0);
    CHECK(l.Due(1000 + mn::kGraceMs) == 25);
    CHECK(l.Due(1000 + mn::kGraceMs + 50) == 0);  // once
    CHECK(l.mirrored == 25 && l.matched == 0);
  }
  {  // Both games pay the same kill: ours first, the report after. Nothing is added.
    mn::Ledger l;
    l.Local(10, 1000);
    l.Remote(10, 1300);
    CHECK(l.Due(1300 + mn::kGraceMs + 10) == 0 && l.matched == 10 && l.own_gained == 10 && l.mirrored == 0);
  }
  {  // The report first, our own game a second later: still one event.
    mn::Ledger l;
    l.Remote(10, 1000);
    l.Local(10, 2000);
    CHECK(l.Due(1000 + mn::kGraceMs + 10) == 0 && l.matched == 10);
  }
  {  // Two kills of the same worth close together, each paid on both PCs: both matched.
    mn::Ledger l;
    l.Local(10, 1000);
    l.Local(10, 1200);
    l.Remote(10, 1250);
    l.Remote(10, 1400);
    CHECK(l.Due(9000) == 0 && l.matched == 20);
    // A third report has nothing left to match: it is income only the other game paid.
    l.Remote(10, 9000);
    CHECK(l.Due(9000 + mn::kGraceMs) == 10);
  }
  {  // Different amounts never match; an old gain of ours no longer matches a new report.
    mn::Ledger l;
    l.Local(10, 1000);
    l.Remote(15, 1100);
    CHECK(l.Due(1100 + mn::kGraceMs) == 15);
    l.Remote(10, 1000 + mn::kMatchWindowMs + 1);
    CHECK(l.Due(1000 + mn::kMatchWindowMs + 1 + mn::kGraceMs) == 10);
  }
  {  // Spending is each player's own; zero and negative reports change nothing.
    mn::Ledger l;
    l.Local(-250, 1000);
    l.Remote(-250, 1000);
    l.Remote(0, 1000);
    l.Local(0, 1000);
    CHECK(l.Due(9000) == 0 && l.own_spent == 250 && l.own_gained == 0 && l.pending.empty() && l.local.empty());
  }
  {  // Limits: one absurd report, and more than the cap in a minute.
    mn::Ledger l;
    l.Remote(mn::kMaxOne + 1, 1000);
    CHECK(l.Due(9000) == 0 && l.refused == mn::kMaxOne + 1);
    int64_t got = 0;
    uint32_t now = 10000;
    for (int i = 0; i < 10; ++i) {
      l.Remote(mn::kMaxOne, now);
      now += mn::kGraceMs;
      got += l.Due(now);
    }
    CHECK(got == mn::kMaxPerMinute);  // 6 x 5000, the rest refused
    CHECK(l.refused == mn::kMaxOne + 1 + 4 * static_cast<int64_t>(mn::kMaxOne));
    // A minute later the cap is free again.
    now += 61000;
    l.Remote(100, now);
    CHECK(l.Due(now + mn::kGraceMs) == 100);
    // An addition that could not be made is not counted.
    const int64_t before = l.mirrored;
    l.Remote(40, now + 10000);
    const int32_t due = l.Due(now + 10000 + mn::kGraceMs);
    CHECK(due == 40);
    l.Unpay(due);
    CHECK(l.mirrored == before);
  }
  {  // The clock wraps like any uint32 clock.
    mn::Ledger l;
    l.Remote(5, 0xFFFFFF00u);
    CHECK(l.Due(0xFFFFFF00u + mn::kGraceMs - 1) == 0);
    CHECK(l.Due(0xFFFFFF00u + mn::kGraceMs) == 5);
  }

  CHECK(mn::EffectiveMode(true, pr::kMoneySharedIncome, true, pr::kMoneySeparate) == pr::kMoneySharedIncome);
  CHECK(mn::EffectiveMode(false, pr::kMoneySharedIncome, true, pr::kMoneySeparate) == pr::kMoneySeparate);
  CHECK(mn::EffectiveMode(false, pr::kMoneySeparate, true, pr::kMoneySharedIncome) == pr::kMoneySharedIncome);
  CHECK(mn::EffectiveMode(false, pr::kMoneySharedIncome, false, pr::kMoneySeparate) == pr::kMoneySharedIncome);
  CHECK(mn::EffectiveMode(true, 9, false, 0) == pr::kMoneySeparate);
  CHECK(mn::PlausibleBalance(0) && mn::PlausibleBalance(1234) && !mn::PlausibleBalance(-1) &&
        !mn::PlausibleBalance(mn::kMaxBalance + 1));

  if (g_failed) {
    std::printf("%d check(s) failed\n", g_failed);
    return 1;
  }
  std::printf("money_test: all checks passed\n");
  return 0;
}
