#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

// Phase 6: which player each AI enemy is "given to" in co-op. Pure logic, no game or network
// dependencies, so tests/assign_test.cpp can exercise it.
//
// The game's AI only knows its own local player. The host runs every enemy and gives each one
// to the host player or to the client player; an enemy given to the client is run by the
// client's game (it fights the client) and mirrored on the host.
//
// Rules, applied by Update() once per send tick:
//  1. Dead enemies are ignored (never counted, never changed).
//  2. Client not ok (disconnected, other map, dead, stale): every enemy goes to the host at
//     once, without hold time. Their since_ms is reset, so once the client is ok again the
//     normal rules below apply after the hold time.
//  3. Distance with hysteresis: an enemy goes to the other player only when that one is
//     clearly nearer (effective distance below switch_ratio times the current owner's).
//  4. Aggro: the player who hit the enemy most recently, within aggro_ms, has their effective
//     distance scaled by aggro_factor, so shooting an enemy tends to make it fight you.
//  5. Balance: with n live enemies, a player may hold at most ceil(n/2)+1 of them. Extras go to
//     the other player, nearest to that player first; enemies leaning toward their current
//     owner by aggro stay. Distance switches (rule 3) that would push a player over that cap
//     are not made, so balance and distance never undo each other. Aggro switches may exceed
//     the cap; balance then hands one of the owner's other enemies over instead.
//  6. Every change (except rules 2 and 7) waits until the enemy's last change is hold_ms old.
//  7. 0.11.0: a pinned enemy (the host player's ally: possessed, or a tear's) stays with the
//     host. One at the client comes back at once, without hold time; pinned enemies are not
//     counted for the balance rule.
//  7b. 0.13.0: a client-pinned enemy (possessed by the client's player in the client's game, so
//     the client's copy fights for the players and the host's pawn follows it) stays with the
//     client. One at the host goes to the client at once, without hold time; client-pinned
//     enemies are not counted for the balance rule either. Rule 2 still takes it back when the
//     client is not ok, and a host pin (rule 7) wins over it.
//  8. 0.11.0: a kept enemy (riding a skyline, on whichever PC leads it) does not change hands
//     while it is kept: a copy let go in mid-air would fall. It still counts for the balance.
//  9. 0.13.0: while Players::calm is set (a player just came back from the death screen, or the
//     waves just started running on both PCs), no enemy goes TO the client. Enemies may still
//     come back to the host. Seen 2026-12-14: an enemy of the old wave was handed over in the
//     moment between the death screen and the arena's restart being recognised.
//
// Deterministic: time is passed in, enemies are handled in vector order, ties break by id.
namespace it::game::assign {

struct Params {
  float switch_ratio = 0.75f;  // switch only when the other player is this much nearer
  uint64_t hold_ms = 3000;     // minimum time between two changes of one enemy
  uint64_t aggro_ms = 4000;    // a hit leans the enemy toward the shooter for this long
  float aggro_factor = 0.6f;   // the shooter's effective distance is scaled by this
  bool balance = true;
};

struct Enemy {
  uint16_t id = 0;
  float loc[3] = {};
  bool alive = true;
  // Current state, updated in place by Update(). A new enemy starts with to_client = false
  // and since_ms = the time it was first seen (or 0 to allow an immediate first choice).
  bool to_client = false;
  uint64_t since_ms = 0;
  // Time of the last hit by each player; 0 = never.
  uint64_t last_hit_by_host_ms = 0;
  uint64_t last_hit_by_client_ms = 0;
  bool pinned = false;  // rule 7: stays with the host
  bool pinned_client = false;  // rule 7b: stays with the client
  bool keep = false;    // rule 8: no change of hands now (rule 2 still applies)
};

struct Players {
  float host[3] = {};
  float client[3] = {};
  bool client_ok = false;
  bool calm = false;  // rule 9: no hand-over to the client now
};

namespace detail {
inline float Dist2(const float a[3], const float b[3]) {
  float d = 0;
  for (int i = 0; i < 3; ++i) d += (a[i] - b[i]) * (a[i] - b[i]);
  return d;
}
inline bool Recent(uint64_t hit_ms, uint64_t now_ms, uint64_t window_ms) {
  return hit_ms != 0 && hit_ms <= now_ms && now_ms - hit_ms <= window_ms;
}
// Who the enemy leans toward by aggro: -1 none, 0 host, 1 client. The latest hit wins.
inline int AggroSide(const Enemy& e, uint64_t now_ms, const Params& prm) {
  const bool h = Recent(e.last_hit_by_host_ms, now_ms, prm.aggro_ms);
  const bool c = Recent(e.last_hit_by_client_ms, now_ms, prm.aggro_ms);
  if (h && c) return e.last_hit_by_client_ms > e.last_hit_by_host_ms ? 1 : 0;
  return h ? 0 : (c ? 1 : -1);
}
inline bool HoldOver(const Enemy& e, uint64_t now_ms, const Params& prm) {
  return now_ms >= e.since_ms && now_ms - e.since_ms >= prm.hold_ms;
}
}  // namespace detail

// The most enemies one player may hold when n are alive (balance rule).
inline int Cap(int n) { return (n + 1) / 2 + 1; }

// Updates e.to_client / e.since_ms in place; returns the ids that changed, in change order.
inline std::vector<uint16_t> Update(std::vector<Enemy>& enemies, const Players& p,
                                    uint64_t now_ms, const Params& prm = {}) {
  std::vector<uint16_t> changed;
  auto set = [&](Enemy& e, bool to_client) {
    e.to_client = to_client;
    e.since_ms = now_ms;
    changed.push_back(e.id);
  };

  if (!p.client_ok) {
    for (Enemy& e : enemies)
      if (e.alive && e.to_client) set(e, false);
    return changed;
  }
  for (Enemy& e : enemies)
    if (e.alive && e.pinned && !e.keep && e.to_client) set(e, false);
  for (Enemy& e : enemies)
    if (e.alive && e.pinned_client && !e.pinned && !e.keep && !e.to_client) set(e, true);
  const auto pinned = [](const Enemy& e) { return e.pinned || e.pinned_client; };

  int n = 0, at_client = 0;
  for (const Enemy& e : enemies)
    if (e.alive && (!pinned(e) || (e.keep && e.to_client))) {
      ++n;
      if (e.to_client) ++at_client;
    }
  if (n == 0) return changed;
  const int cap = Cap(n);
  auto count = [&](bool client) { return client ? at_client : n - at_client; };

  // Distance + aggro, with hysteresis.
  const float k2 = prm.switch_ratio * prm.switch_ratio;
  const float a2 = prm.aggro_factor * prm.aggro_factor;
  for (Enemy& e : enemies) {
    if (!e.alive || pinned(e) || e.keep || !detail::HoldOver(e, now_ms, prm)) continue;
    const int aggro = detail::AggroSide(e, now_ms, prm);
    float dh = detail::Dist2(e.loc, p.host), dc = detail::Dist2(e.loc, p.client);
    if (aggro == 0) dh *= a2;
    if (aggro == 1) dc *= a2;
    const bool want = e.to_client ? !(dh < k2 * dc) : (dc < k2 * dh);
    if (want == e.to_client) continue;
    if (want && p.calm) continue;  // rule 9
    // A plain distance switch must not overload the receiving player; an aggro switch may.
    const bool by_aggro = aggro == (want ? 1 : 0);
    if (prm.balance && !by_aggro && count(want) + 1 > cap) continue;
    at_client += want ? 1 : -1;
    set(e, want);
  }

  // Balance: move the extras of an overloaded player to the other one, nearest first.
  if (prm.balance) {
    for (int side = 0; side < 2; ++side) {
      const bool from_client = side == 1;
      if (!from_client && p.calm) continue;  // rule 9: the host keeps its extras for now
      int extra = count(from_client) - cap;
      if (extra <= 0) continue;
      const float* to = from_client ? p.host : p.client;
      std::vector<Enemy*> cand;
      for (Enemy& e : enemies) {
        if (!e.alive || pinned(e) || e.keep || e.to_client != from_client || !detail::HoldOver(e, now_ms, prm)) continue;
        if (detail::AggroSide(e, now_ms, prm) == (from_client ? 1 : 0)) continue;
        cand.push_back(&e);
      }
      std::sort(cand.begin(), cand.end(), [&](const Enemy* a, const Enemy* b) {
        const float da = detail::Dist2(a->loc, to), db = detail::Dist2(b->loc, to);
        return da != db ? da < db : a->id < b->id;
      });
      for (Enemy* e : cand) {
        if (extra-- <= 0) break;
        at_client += from_client ? -1 : 1;
        set(*e, !from_client);
      }
    }
  }
  return changed;
}

}  // namespace it::game::assign
