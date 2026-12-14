// Tests for picking a fight up again after a dropped link (src/game/resume.h).
#include <cstdio>

#include "game/resume.h"

using namespace it::game::resume;
namespace proto = it::net::proto;

static int g_fail = 0;
#define CHECK(c)                                                  \
  do {                                                            \
    if (!(c)) {                                                   \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);    \
      ++g_fail;                                                   \
    }                                                             \
  } while (0)

int main() {
  // ---- what to do with a link ----------------------------------------------------------------
  CHECK(Judge(true, 0, kClientKeepMs) == Link::Live);
  CHECK(Judge(true, 5000, kClientKeepMs) == Link::Live);  // connected wins
  CHECK(Judge(false, 0, kClientKeepMs) == Link::Off);     // nobody is expected back
  CHECK(Judge(false, 1, kClientKeepMs) == Link::Waiting);
  CHECK(Judge(false, static_cast<uint32_t>(kClientKeepMs - 1), kClientKeepMs) == Link::Waiting);
  CHECK(Judge(false, static_cast<uint32_t>(kClientKeepMs), kClientKeepMs) == Link::Off);
  CHECK(Judge(false, static_cast<uint32_t>(kClientKeepMs), kHostKeepMs) == Link::Waiting);  // the host keeps longer
  static_assert(kHostKeepMs > kClientKeepMs && kClientKeepMs > 60000);

  // ---- the client's unanswered hits ----------------------------------------------------------
  {
    HitLog log;
    // Hits 1..6 on enemies 7 and 9; the two-PC run's case: the line dies after hit 3 arrived.
    log.Sent({1, 7, 90, 0, 0});
    log.Sent({2, 9, 100, 0, 0});
    log.Sent({3, 7, 95, 0, 0});
    log.Sent({4, 7, 110, 0, 1});  // the kill that was lost on 2026-12-12
    log.Sent({5, 9, 100, 30, 0});
    log.Acked(7, 3);  // the host's last state: enemy 7 up to hit 3, enemy 9 up to hit 2
    log.Acked(9, 2);
    const auto u = log.Unanswered();
    CHECK(u.size() == 2 && u[0].seq == 4 && u[0].id == 7 && u[0].flags == 1 && u[0].health_damage == 110);
    CHECK(u[1].seq == 5 && u[1].id == 9 && u[1].shield_damage == 30);
    // An ack never touches another enemy's hits, and an old ack changes nothing.
    log.Acked(7, 3);
    log.Acked(8, 100);
    CHECK(log.Size() == 2);
    log.Acked(7, 4);
    CHECK(log.Size() == 1 && log.Unanswered()[0].id == 9);
    log.Forget(9);  // it died on the host
    CHECK(log.Size() == 0);
    // Bounded: the oldest go first.
    for (uint32_t i = 1; i <= HitLog::kMax + 10; ++i) log.Sent({i, 1, 1, 0, 0});
    CHECK(log.Size() == HitLog::kMax && log.Unanswered().front().seq == 11);
    log.Clear();
    CHECK(log.Size() == 0 && log.Unanswered().empty());
  }

  // ---- the host takes every hit once ---------------------------------------------------------
  {
    SeqFilter f;
    CHECK(f.Fresh(7, 1) && f.Fresh(9, 2) && f.Fresh(7, 3));
    // After the rejoin the client sends 4 and 5 (never arrived) and, if its last ack was older
    // than what the host had received, 3 again.
    CHECK(!f.Fresh(7, 3));  // a repeat
    CHECK(f.Fresh(7, 4));
    CHECK(f.Fresh(9, 5));
    CHECK(!f.Fresh(7, 4) && !f.Fresh(9, 5) && !f.Fresh(9, 2));
    // Per enemy: a later-numbered hit on one enemy does not hide an earlier one on another
    // (a pre-kill and a normal hit are numbered by two threads and can cross on the wire).
    CHECK(f.Fresh(11, 9));
    CHECK(f.Fresh(12, 8));
    CHECK(f.Size() == 4);
    f.KeepIf([](uint16_t id) { return id != 7; });
    CHECK(f.Size() == 3 && f.Fresh(7, 1));  // forgotten: an id is never reused for another enemy
    f.Forget(9);
    CHECK(f.Fresh(9, 1));
    f.Clear();  // a new client numbers from 1 again
    CHECK(f.Size() == 0 && f.Fresh(11, 1));
  }

  // ---- the roster ----------------------------------------------------------------------------
  {
    // One part, also when nothing is alive (the client must still learn that).
    const auto none = MakeRoster({}, 3);
    CHECK(none.size() == 1 && none[0].ids.empty() && none[0].flags == proto::kRosterLast && none[0].epoch == 3);
    const auto few = MakeRoster({4, 5, 9}, 3);
    CHECK(few.size() == 1 && few[0].ids.size() == 3 && few[0].flags == proto::kRosterLast);
    // More than one message carries.
    std::vector<uint16_t> many;
    for (uint16_t i = 1; i <= 2 * proto::kMaxRosterIds + 7; ++i) many.push_back(i);
    const auto parts = MakeRoster(many, 1);
    CHECK(parts.size() == 3 && parts[0].ids.size() == proto::kMaxRosterIds && parts[0].flags == 0 &&
          parts[1].flags == 0 && parts[2].ids.size() == 7 && parts[2].flags == proto::kRosterLast);
    RosterIn in;
    CHECK(!in.Add(parts[0]) && !in.Add(parts[1]) && in.Add(parts[2]));
    CHECK(in.Ids() == many && in.Epoch() == 1);
    // The next roster starts from nothing; each part survives the wire.
    for (const auto& part : MakeRoster({4, 5, 9}, 2)) {
      const auto bytes = proto::Encode(part);
      proto::Roster back;
      CHECK(proto::Decode(bytes.data(), bytes.size(), back));
      CHECK(in.Add(back));
    }
    CHECK((in.Ids() == std::vector<uint16_t>{4, 5, 9}) && in.Epoch() == 2);
    // A roster cut off by a new one (another epoch) does not mix the two.
    RosterIn cut;
    CHECK(!cut.Add(parts[0]));
    CHECK(cut.Add(MakeRoster({8}, 9)[0]) && (cut.Ids() == std::vector<uint16_t>{8}));
  }
  {
    // The same list as before the drop: the copies whose ids are missing died meanwhile.
    const RosterDiff a = ReadRoster({4, 5, 9, 12}, {4, 9, 13}, 6, 6);
    CHECK(!a.replaced && (a.died == std::vector<uint16_t>{5, 12}));
    // Nothing held (the client dropped its copies, or just joined): nothing to do.
    const RosterDiff b = ReadRoster({}, {4, 9}, 6, 6);
    CHECK(!b.replaced && b.died.empty());
    // The wave was cleared while the link was down: every copy dies, so the client's wave ends too.
    const RosterDiff c = ReadRoster({4, 5}, {}, 6, 6);
    CHECK(!c.replaced && c.died.size() == 2);
    // The host's list was replaced (it restarted the arena): nothing died, drop the copies.
    const RosterDiff d = ReadRoster({4, 5}, {20, 21}, 7, 6);
    CHECK(d.replaced && d.died.empty());
    // The first roster ever is taken as it is.
    const RosterDiff e = ReadRoster({4, 5}, {4}, 7, -1);
    CHECK(!e.replaced && (e.died == std::vector<uint16_t>{5}));
    // Replaced with nothing held is nothing to do.
    CHECK(!ReadRoster({}, {20}, 7, 6).replaced);
  }

  if (g_fail) {
    std::printf("%d check(s) failed\n", g_fail);
    return 1;
  }
  std::printf("resume: all checks passed\n");
  return 0;
}
