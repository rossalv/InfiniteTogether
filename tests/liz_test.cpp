// Elizabeth's throws (game/liz.h).
#include <cstdio>
#include <cstdlib>

#include "game/liz.h"

namespace liz = it::game::liz;
namespace proto = it::net::proto;
using proto::TossKind;
using proto::TossStage;

static int g_failed = 0;
#define CHECK(c)                                         \
  do {                                                   \
    if (!(c)) {                                          \
      std::printf("FAILED line %d: %s\n", __LINE__, #c); \
      ++g_failed;                                        \
    }                                                    \
  } while (0)

static liz::Reading R(uint8_t state, uint8_t type, uint8_t mode = 0, uint8_t ctype = 0, bool there = true) {
  liz::Reading r;
  r.there = there;
  r.toss_state = state;
  r.toss_type = type;
  r.catch_mode = mode;
  r.catch_type = ctype;
  return r;
}

int main() {
  CHECK(liz::KindOf(1) == TossKind::Ammo && liz::KindOf(2) == TossKind::Salts && liz::KindOf(3) == TossKind::Health &&
        liz::KindOf(4) == TossKind::Money && liz::KindOf(0) == TossKind::Unknown && liz::KindOf(9) == TossKind::Unknown);
  {  // Salts in a fight: she covers with them, our player asks, they fly, the catch.
    liz::Tracker t;
    uint32_t ms = 1000;
    CHECK(t.Step(R(0, 0), ms).empty());
    CHECK(t.Step(R(1, 0), ms += 50).empty());  // InitialCovering: nothing to see yet
    auto e = t.Step(R(7, 2), ms += 50);
    CHECK(e.size() == 1 && e[0].stage == TossStage::Offered && e[0].kind == TossKind::Salts && e[0].seq == 1);
    CHECK(t.Step(R(7, 2), ms += 50).empty());
    CHECK(t.Step(R(7, 2, 1, 2), ms += 50).empty());  // RequestCatch
    CHECK(t.Step(R(8, 2, 2, 2), ms += 50).empty());  // in flight, PendingCatch
    e = t.Step(R(8, 2, 3, 2), ms += 50);
    CHECK(e.size() == 1 && e[0].stage == TossStage::Caught && e[0].kind == TossKind::Salts && e[0].seq == 1);
    CHECK(t.Step(R(0, 2, 3, 2), ms += 50).empty());  // still catching
    CHECK(t.Step(R(0, 0, 0, 0), ms += 50).empty());  // over: no Lost after a catch
    CHECK(!t.open);
    CHECK(t.Step(R(0, 0), ms += 5000).empty());
  }
  {  // Offered, never taken: lost once the grace time is over.
    liz::Tracker t;
    uint32_t ms = 0;
    auto e = t.Step(R(7, 3), ms += 50);
    CHECK(e.size() == 1 && e[0].kind == TossKind::Health);
    CHECK(t.Step(R(9, 3), ms += 50).empty());           // DroppingItem: not offering any more
    CHECK(t.Step(R(0, 0), ms += 1000).empty());          // within the grace time
    e = t.Step(R(0, 0), ms += liz::kGraceMs);
    CHECK(e.size() == 1 && e[0].stage == TossStage::Lost && e[0].kind == TossKind::Health && e[0].seq == 1);
    CHECK(!t.open && t.Step(R(0, 0), ms += 50).empty());
    // The next throw has its own seq.
    e = t.Step(R(3, 1), ms += 50);
    CHECK(e.size() == 1 && e[0].seq == 2 && e[0].kind == TossKind::Ammo);
  }
  {  // A gap shorter than the grace time is the same throw.
    liz::Tracker t;
    uint32_t ms = 0;
    CHECK(t.Step(R(7, 2), ms += 50).size() == 1);
    CHECK(t.Step(R(6, 2), ms += 50).empty());  // a state between two of hers
    CHECK(t.Step(R(7, 2), ms += 300).empty());
    auto e = t.Step(R(8, 2, 3, 2), ms += 50);
    CHECK(e.size() == 1 && e[0].stage == TossStage::Caught && e[0].seq == 1);
  }
  {  // A catch seen without the offer before it (fast, or no Elizabeth controller read): both stages at once.
    liz::Tracker t;
    auto e = t.Step(R(0, 0, 3, 3, false), 100);
    CHECK(e.size() == 2 && e[0].stage == TossStage::Offered && e[1].stage == TossStage::Caught &&
          e[1].kind == TossKind::Health && e[0].seq == e[1].seq);
  }
  {  // The kind learnt late (her type read only once the item flies).
    liz::Tracker t;
    auto e = t.Step(R(7, 0), 100);
    CHECK(e.size() == 1 && e[0].kind == TossKind::Unknown);
    e = t.Step(R(8, 0, 3, 1), 150);
    CHECK(e.size() == 1 && e[0].stage == TossStage::Caught && e[0].kind == TossKind::Ammo);
  }
  {  // No Elizabeth: nothing.
    liz::Tracker t;
    CHECK(t.Step(R(7, 2, 0, 0, false), 100).empty());
  }
  {  // The lines the other player reads.
    proto::Toss m;
    m.kind = TossKind::Salts;
    m.stage = TossStage::Caught;
    m.amount = 75;
    CHECK(liz::OtherLine(m) == "Elizabeth threw the other player salts (+75)");
    m.amount = 0;
    m.kind = TossKind::Unknown;
    CHECK(liz::OtherLine(m) == "Elizabeth threw the other player something");
    m.stage = TossStage::Lost;
    m.kind = TossKind::Health;
    CHECK(liz::OtherLine(m) == "The other player missed Elizabeth's health");
    m.stage = TossStage::Offered;
    CHECK(liz::OtherLine(m).empty());
  }
  if (g_failed) {
    std::printf("liz_test: %d check(s) FAILED\n", g_failed);
    return EXIT_FAILURE;
  }
  std::printf("liz_test: all checks passed\n");
  return EXIT_SUCCESS;
}
