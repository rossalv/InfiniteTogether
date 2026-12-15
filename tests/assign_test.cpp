// Tests for game/assign.h (which player each enemy is given to).
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <vector>

#include "game/assign.h"

namespace {
int g_failed = 0;
void Check(bool ok, const char* what, int line) {
  if (ok) return;
  ++g_failed;
  std::printf("FAIL line %d: %s\n", line, what);
}
#define CHECK(x) Check((x), #x, __LINE__)

namespace as = it::game::assign;

as::Enemy E(uint16_t id, float x, float y = 0, bool to_client = false, uint64_t since = 0) {
  as::Enemy e;
  e.id = id;
  e.loc[0] = x;
  e.loc[1] = y;
  e.to_client = to_client;
  e.since_ms = since;
  return e;
}
// Host at x = 0, client at x = cx.
as::Players P(float cx, bool ok = true, float hx = 0) {
  as::Players p;
  p.host[0] = hx;
  p.client[0] = cx;
  p.client_ok = ok;
  return p;
}
int AtClient(const std::vector<as::Enemy>& v) {
  int n = 0;
  for (const auto& e : v) n += e.alive && e.to_client;
  return n;
}
}  // namespace

int main() {
  const uint64_t t0 = 100000;  // well past any hold time from since_ms = 0
  {
    // Nearer player wins.
    std::vector<as::Enemy> v{E(1, 900), E(2, 100), E(3, 600, 0, true)};
    const auto ch = as::Update(v, P(1000), t0);
    CHECK(v[0].to_client && v[0].since_ms == t0);
    CHECK(!v[1].to_client);
    CHECK(v[2].to_client);  // already there
    CHECK(ch.size() == 1 && ch[0] == 1);
  }
  {
    // Hysteresis: client distance 450 vs host 550 (ratio 0.82 > 0.75): stays with the host.
    std::vector<as::Enemy> v{E(1, 550), E(2, 450, 0, true)};
    // Enemy 2 is with the client at 550 from it and 450 from the host: also stays.
    CHECK(as::Update(v, P(1000), t0).empty());
    CHECK(!v[0].to_client && v[1].to_client);
    // Just past the band: 420 vs 580 (ratio 0.724) switches.
    v[0].loc[0] = 580;
    const auto ch = as::Update(v, P(1000), t0 + 1);
    CHECK(ch.size() == 1 && ch[0] == 1 && v[0].to_client);
  }
  {
    // Hold time blocks quick flips.
    std::vector<as::Enemy> v{E(1, 900)};
    CHECK(as::Update(v, P(1000), t0).size() == 1 && v[0].to_client);
    v[0].loc[0] = 100;  // now clearly nearer the host
    CHECK(as::Update(v, P(1000), t0 + 2999).empty() && v[0].to_client);
    CHECK(as::Update(v, P(1000), t0 + 3000).size() == 1 && !v[0].to_client);
    CHECK(v[0].since_ms == t0 + 3000);
    // since_ms in the future (clock confusion) counts as held, not as a huge age.
    std::vector<as::Enemy> w{E(2, 900, 0, false, t0 + 50)};
    CHECK(as::Update(w, P(1000), t0).empty());
  }
  {
    // Client not ok: everything goes to the host immediately, despite hold time.
    std::vector<as::Enemy> v{E(1, 900, 0, true, t0), E(2, 950, 0, true, t0), E(3, 100)};
    const auto ch = as::Update(v, P(1000, false), t0 + 10);
    CHECK(ch.size() == 2 && AtClient(v) == 0);
    CHECK(v[0].since_ms == t0 + 10 && v[2].since_ms == 0);
    // Client ok again: hold time applies before enemies go back.
    CHECK(as::Update(v, P(1000), t0 + 20).empty());
    CHECK(as::Update(v, P(1000), t0 + 10 + 3000).size() == 2 && AtClient(v) == 2);
  }
  {
    // Aggro: an enemy the client shot leans toward the client. At x = 450 it is 450 from the
    // host and 550 from the client: by distance alone it stays with the host.
    std::vector<as::Enemy> v{E(1, 450)};
    CHECK(as::Update(v, P(1000), t0).empty());
    v[0].last_hit_by_client_ms = t0 + 100;  // 550 * 0.6 = 330 < 0.75 * 450 = 337.5
    CHECK(as::Update(v, P(1000), t0 + 200).size() == 1 && v[0].to_client);
    // Aggro expires: after aggro_ms (and hold) the enemy returns to the nearer host.
    CHECK(as::Update(v, P(1000), t0 + 100 + 4000).empty());  // still leaning (<= aggro_ms)
    // After it, hysteresis keeps it with the client until the host is clearly nearer.
    CHECK(as::Update(v, P(1000), t0 + 100 + 4001).empty() && v[0].to_client);
    v[0].loc[0] = 400;  // 400 < 0.75 * 600
    CHECK(as::Update(v, P(1000), t0 + 100 + 4002).size() == 1 && !v[0].to_client);
    // The host shooting a client enemy pulls it back; the latest hitter wins.
    std::vector<as::Enemy> u{E(1, 550, 0, true)};
    u[0].last_hit_by_client_ms = t0;
    u[0].last_hit_by_host_ms = t0 + 500;  // 550 * 0.6 = 330 < 0.75 * 450
    CHECK(as::Update(u, P(1000), t0 + 600).size() == 1 && !u[0].to_client);
    // The client shoots it again: hold time still applies to aggro switches.
    u[0].last_hit_by_client_ms = t0 + 1000;
    CHECK(as::Update(u, P(1000), t0 + 1100).empty());
    CHECK(as::Update(u, P(1000), t0 + 3599).empty());
    CHECK(as::Update(u, P(1000), t0 + 3600).size() == 1 && u[0].to_client);
    // A hit stamped in the future (clock confusion) is ignored.
    std::vector<as::Enemy> w{E(1, 450)};
    w[0].last_hit_by_client_ms = t0 + 9999;
    CHECK(as::Update(w, P(1000), t0).empty());
  }
  {
    // Balance: 6 enemies all near the host. Cap = ceil(6/2)+1 = 4, so 2 go to the client,
    // the two nearest the client first.
    std::vector<as::Enemy> v{E(1, 10), E(2, 50), E(3, 20), E(4, 40), E(5, 30), E(6, 0)};
    const auto ch = as::Update(v, P(1000), t0);
    CHECK(AtClient(v) == 2);
    CHECK(ch.size() == 2 && v[1].to_client && v[3].to_client);  // x = 50 and 40
    // No oscillation: repeated updates over a minute change nothing.
    int changes = 0;
    for (uint64_t t = t0; t < t0 + 60000; t += 50) changes += static_cast<int>(as::Update(v, P(1000), t).size());
    CHECK(changes == 0 && AtClient(v) == 2);
    // A balance-moved enemy is protected by hold time too.
    std::vector<as::Enemy> w{E(1, 0), E(2, 0), E(3, 0), E(4, 0, 0, false, t0)};
    CHECK(as::Update(w, P(1000), t0 + 1).size() == 1);  // cap(4) = 3: one moves
    CHECK(w[3].to_client == false);                     // the held one was skipped
    // Balance off: nobody moves.
    std::vector<as::Enemy> x{E(1, 10), E(2, 20), E(3, 30), E(4, 40), E(5, 50)};
    as::Params prm;
    prm.balance = false;
    CHECK(as::Update(x, P(1000), t0, prm).empty());
    // 3 enemies: cap = 3, so no balancing.
    std::vector<as::Enemy> y{E(1, 10), E(2, 20), E(3, 30)};
    CHECK(as::Update(y, P(1000), t0).empty());
  }
  {
    // Balance on the client side, and an enemy the client shot stays with the client.
    std::vector<as::Enemy> v;
    for (uint16_t i = 1; i <= 6; ++i) v.push_back(E(i, 1000.f - i, 0, true));
    v[5].last_hit_by_client_ms = t0;  // id 6, x = 994: nearest the host but aggro'd
    CHECK(as::Update(v, P(1000), t0).size() == 2 && AtClient(v) == 4);
    CHECK(v[5].to_client && !v[4].to_client && !v[3].to_client);  // ids 5 and 4 moved
  }
  {
    // A distance switch that would overload a player is not made, so balance and
    // distance do not fight. 4 enemies: cap 3; host holds 3, a 4th walks up to the host.
    std::vector<as::Enemy> v{E(1, 0), E(2, 0), E(3, 0), E(4, 900, 0, true)};
    CHECK(as::Update(v, P(1000), t0).empty());
    v[3].loc[0] = 50;
    CHECK(as::Update(v, P(1000), t0 + 5000).empty() && v[3].to_client);
    // Unless the host shoots it: aggro may exceed the cap. The shot enemy comes to the host,
    // and balance hands one of the others (not the shot one; tie at x = 0 -> lowest id) over.
    v[3].last_hit_by_host_ms = t0 + 5000;
    const auto ch = as::Update(v, P(1000), t0 + 5000);
    CHECK(ch.size() == 2 && ch[0] == 4 && ch[1] == 1);
    CHECK(!v[3].to_client && v[0].to_client && AtClient(v) == 1);
    // Stable afterwards, also once the aggro has expired.
    int changes = 0;
    for (uint64_t t = t0 + 5000; t < t0 + 30000; t += 50)
      changes += static_cast<int>(as::Update(v, P(1000), t).size());
    CHECK(changes == 0 && AtClient(v) == 1);
  }
  {
    // Dead enemies are ignored: not changed, not counted. 3 live enemies at the host is
    // within cap(3) = 3; counting the dead one would make 4 > cap(4) = 3.
    std::vector<as::Enemy> v{E(1, 900), E(2, 0), E(3, 0), E(4, 0)};
    v[0].alive = false;
    CHECK(as::Update(v, P(1000), t0).empty() && !v[0].to_client);
  }
  {
    std::vector<as::Enemy> v{E(1, 900, 0, true), E(2, 900), E(3, 0), E(4, 0)};
    v[0].alive = false;
    v[1].alive = false;
    CHECK(as::Update(v, P(1000), t0).empty());
    CHECK(v[0].to_client && !v[1].to_client);
    // Even when the client is not ok, a dead enemy keeps its state.
    CHECK(as::Update(v, P(1000, false), t0).empty() && v[0].to_client);
  }
  {
    // 0 and 1 enemies.
    std::vector<as::Enemy> none;
    CHECK(as::Update(none, P(1000), t0).empty());
    CHECK(as::Update(none, P(1000, false), t0).empty());
    std::vector<as::Enemy> one{E(7, 0)};
    CHECK(as::Update(one, P(1000), t0).empty());
    one[0].loc[0] = 1000;
    CHECK(as::Update(one, P(1000), t0).size() == 1 && one[0].to_client);  // cap(1) = 2
    // Both players on the same spot: no switch either way.
    std::vector<as::Enemy> same{E(8, 300)};
    CHECK(as::Update(same, P(0), t0).empty());
  }
  {
    // 60 s simulation: players circle around, 8 enemies scattered, 20 Hz ticks.
    std::vector<as::Enemy> v;
    for (uint16_t i = 0; i < 8; ++i) {
      as::Enemy e = E(i, static_cast<float>(i) * 300.f - 1000.f, static_cast<float>((i * 7) % 5) * 200.f);
      e.since_ms = t0;
      v.push_back(e);
    }
    std::vector<int> per(8, 0);
    int total = 0;
    bool capped = true;
    for (uint64_t t = t0; t <= t0 + 60000; t += 50) {
      const float s = static_cast<float>(t - t0) / 1000.f;
      as::Players p;
      p.client_ok = !(t >= t0 + 30000 && t < t0 + 32000);  // the client dies for 2 s
      p.host[0] = 1500.f * std::cos(s * 0.3f);
      p.host[1] = 1500.f * std::sin(s * 0.3f);
      p.client[0] = -1200.f * std::cos(s * 0.5f);
      p.client[1] = 800.f * std::sin(s * 0.7f);
      for (auto& e : v) {  // enemies drift slowly; one gets shot now and then
        e.loc[0] += 2.f * std::sin(s + e.id);
        if ((t / 50) % 97 == e.id) (e.id % 2 ? e.last_hit_by_client_ms : e.last_hit_by_host_ms) = t;
      }
      for (uint16_t id : as::Update(v, p, t)) {
        ++per[id];
        ++total;
      }
      if (p.client_ok) {
        // Balance holds each side to the cap, except for enemies it may not move yet: held
        // (changed less than hold_ms ago) or leaning toward their owner by aggro.
        int c = 0, stuck_h = 0, stuck_c = 0;
        for (const auto& e : v) {
          c += e.to_client;
          const bool stuck = !it::game::assign::detail::HoldOver(e, t, {}) ||
                             it::game::assign::detail::AggroSide(e, t, {}) == (e.to_client ? 1 : 0);
          (e.to_client ? stuck_c : stuck_h) += stuck;
        }
        const int cap = as::Cap(static_cast<int>(v.size()));
        if (c - cap > stuck_c || static_cast<int>(v.size()) - c - cap > stuck_h) capped = false;
      } else if (AtClient(v) != 0) {
        capped = false;
      }
    }
    // Hold time bounds each enemy to at most 60000 / 3000 + 1 changes, plus the forced
    // return to the host; in practice far fewer.
    int worst = 0;
    for (int n : per) worst = n > worst ? n : worst;
    std::printf("sim: %d switches total, worst enemy %d\n", total, worst);
    CHECK(capped);
    CHECK(worst <= 22);
    CHECK(total <= 60);
    CHECK(total >= 4);  // the players do cross the field, so something must change
  }
  {
    // 0.11.0, rule 7: a pinned enemy (the host's ally, or a skyline rider) stays with the host,
    // even right next to the client; one at the client comes back at once; it is not counted
    // for the balance.
    std::vector<as::Enemy> v{E(1, 990), E(2, 980, 0, true, t0 - 10), E(3, 970), E(4, 960)};
    v[0].pinned = true;
    v[1].pinned = true;
    const auto ch = as::Update(v, P(1000), t0);
    CHECK(!v[0].to_client && !v[1].to_client);
    CHECK(v[2].to_client && v[3].to_client);  // two others alive: cap 2, both may go
    CHECK(std::find(ch.begin(), ch.end(), 2) != ch.end() && v[1].since_ms == t0);
    CHECK(std::find(ch.begin(), ch.end(), 1) == ch.end());
    v[0].pinned = false;  // possession wore off: the normal rules again (and the cap of 3 alive)
    as::Update(v, P(1000), t0 + 10);
    CHECK(AtClient(v) == 3 && v[0].to_client && !v[1].to_client);
  }
  {
    // Rule 8: a kept enemy (on a skyline) does not change hands either way, but counts.
    std::vector<as::Enemy> v{E(1, 990, 0, false), E(2, 10, 0, true), E(3, 980), E(4, 970)};
    v[0].keep = true;  // at the host, right next to the client
    v[1].keep = true;  // at the client, right next to the host
    as::Update(v, P(1000), t0);
    CHECK(!v[0].to_client && v[1].to_client);
    CHECK(AtClient(v) == 3);  // 4 alive: cap 3; #2 counts, so #3 and #4 fill it
    // Kept and pinned (a possessed rider): it stays where it is until it is down.
    v[1].pinned = true;
    as::Update(v, P(1000), t0 + 5000);
    CHECK(v[1].to_client);
    v[1].keep = false;  // down again: now it comes back
    as::Update(v, P(1000), t0 + 5010);
    CHECK(!v[1].to_client);
    // The client goes away: every enemy comes back, kept or not (rule 2).
    as::Update(v, P(1000, false), t0 + 6000);
    CHECK(AtClient(v) == 0);
  }
  {
    // Rule 9 (0.13.0): calm, right after the death screen or the start of both waves. Nothing
    // goes to the client, by distance or by balance; enemies still come back to the host.
    std::vector<as::Enemy> v{E(1, 990), E(2, 980), E(3, 10, 0, true)};
    as::Players p = P(1000);
    p.calm = true;
    const auto ch = as::Update(v, p, t0);
    CHECK(AtClient(v) == 0);  // #3 came back (nearer the host), #1 and #2 stayed
    CHECK(ch.size() == 1 && ch[0] == 3);
    // Balance would give the client 2 of 4 (cap 3 at the host): not while calm.
    std::vector<as::Enemy> w{E(1, 10), E(2, 20), E(3, 30), E(4, 40), E(5, 50)};
    as::Update(w, p, t0);
    CHECK(AtClient(w) == 0);
    // Calm over: the normal rules at once (the hold time is not restarted by calm).
    p.calm = false;
    as::Update(v, p, t0 + 1);
    CHECK(v[0].to_client && v[1].to_client && !v[2].to_client);  // #3 is held (it just changed)
    as::Update(w, p, t0 + 1);
    CHECK(AtClient(w) == 1 && w[4].to_client);  // 5 alive: cap 4 at the host; the nearest extra goes
  }
  {
    // Rule 7b (0.13.0): possessed in the client's game. It goes to the client at once (no hold),
    // stays there whatever the distances, and is not counted for the balance.
    std::vector<as::Enemy> v{E(1, 10, 0, false, t0), E(2, 20), E(3, 30), E(4, 40)};
    v[0].pinned_client = true;  // right next to the host, changed just now
    auto ch = as::Update(v, P(1000), t0 + 1);
    CHECK(v[0].to_client && ch.size() == 1 && ch[0] == 1);
    CHECK(!v[1].to_client && !v[2].to_client && !v[3].to_client);  // 3 counted: cap 3 at the host
    ch = as::Update(v, P(1000), t0 + 10000);
    CHECK(v[0].to_client && ch.empty());
    // A host pin wins (both players possessed it, each in their own game).
    v[0].pinned = true;
    as::Update(v, P(1000), t0 + 10001);
    CHECK(!v[0].to_client);
    v[0].pinned = false;
    as::Update(v, P(1000), t0 + 10002);
    CHECK(v[0].to_client);
    // The client goes away: it comes back like every other (rule 2).
    as::Update(v, P(1000, false), t0 + 10003);
    CHECK(!v[0].to_client);
    // Kept (riding) and client-pinned at the host: it stays until it is down.
    v[0].keep = true;
    as::Update(v, P(1000), t0 + 20000);
    CHECK(!v[0].to_client);
    v[0].keep = false;
    as::Update(v, P(1000), t0 + 20001);
    CHECK(v[0].to_client);
    // Calm (rule 9) does not hold a client pin back: it is the client's player's doing.
    std::vector<as::Enemy> w{E(1, 10)};
    w[0].pinned_client = true;
    as::Players p = P(1000);
    p.calm = true;
    as::Update(w, p, t0);
    CHECK(w[0].to_client);
  }
  if (g_failed) return 1;
  std::puts("assign: all checks passed");
  return 0;
}
