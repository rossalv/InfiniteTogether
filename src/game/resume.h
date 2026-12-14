#pragma once
#include <algorithm>
#include <cstdint>
#include <deque>
#include <unordered_map>
#include <vector>

#include "net/protocol.h"

// Picking a fight up again after the link dropped (0.11.0, protocol 9). Pure logic, no game or
// network access: unit-tested (tests/resume_test.cpp) and shared with tools/fakepeer.
//
// Before 0.11.0 both PCs forgot everything the moment the link dropped: the host its enemy
// ids, the client its copies. A rejoin started over with new ids, and whatever was in flight
// when the line went dead was lost: in the two-PC run of 2026-12-12 the client's last kill
// never reached the host, and the two games stayed one enemy apart.
//
// Now the network layer says when the SAME player is expected back (net::Status::down_ms) and
// when a new connection continues the old session (net::Status::resumed; proto::Link). While
// one side waits it keeps what it knows:
//   - the host keeps its enemies and their ids, and goes on fighting them alone;
//   - the client keeps its copies, held as they were, and remembers every hit of its own that
//     the host has not answered yet (HitLog).
// When the link is back:
//   - the host sends its list of live enemies (proto::Roster) and announces each one again
//     under its old id; a copy whose id is not on the list died meanwhile (RosterDiff);
//   - the client sends its unanswered hits again, in order; the host takes each hit once
//     (SeqFilter), whichever connection it came on.
namespace it::game::resume {

// How long each side keeps what it knows while the link is down. The client's time is a
// little more than the network layer keeps trying by itself (60 s by default, plus one try):
// its copies stand still all that time, so it must not be long. The host's enemies just go on
// fighting the host, so it can afford to remember their ids longer (a late Rejoin still gets
// the same ids, and no enemy twice).
inline constexpr uint64_t kHostKeepMs = 180000;
inline constexpr uint64_t kClientKeepMs = 75000;

enum class Link : uint8_t {
  Off,      // no session, and nobody is expected back: nothing is kept
  Live,     // connected
  Waiting,  // the link is down and the same player is expected back: keep, send nothing
};
// `down_ms`: net::Status::down_ms (0 = nobody is expected back).
inline Link Judge(bool connected, uint32_t down_ms, uint64_t keep_ms) {
  if (connected) return Link::Live;
  return down_ms > 0 && down_ms < keep_ms ? Link::Waiting : Link::Off;
}

// ---- client: its own hits, until the host has answered them ---------------------------------
struct SentHit {
  uint32_t seq = 0;
  uint16_t id = 0;
  float health_damage = 0, shield_damage = 0;
  uint8_t flags = 0;
};

// Every Hit the client sent that the host has not answered yet (the host's enemy state carries
// the newest hit seq it has taken for that enemy, applied or refused). After a rejoin they are
// sent again in the order they were made. Not thread-safe: the caller locks.
class HitLog {
 public:
  static constexpr size_t kMax = 512;
  void Sent(const SentHit& h) {
    if (q_.size() >= kMax) q_.pop_front();  // more than the host can be owed in any real fight
    q_.push_back(h);
  }
  // The host has taken every hit on `id` up to `seq`.
  void Acked(uint16_t id, uint32_t seq) {
    std::erase_if(q_, [&](const SentHit& h) { return h.id == id && h.seq <= seq; });
  }
  // The enemy is gone for good (the host announced its death, or the copy was dropped).
  void Forget(uint16_t id) {
    std::erase_if(q_, [&](const SentHit& h) { return h.id == id; });
  }
  void Clear() { q_.clear(); }
  size_t Size() const { return q_.size(); }
  std::vector<SentHit> Unanswered() const { return {q_.begin(), q_.end()}; }

 private:
  std::deque<SentHit> q_;
};

// ---- host: every hit once -------------------------------------------------------------------
// The client numbers its hits with one counter and the reliable channel keeps their order, so
// for one enemy a hit that is not newer than the newest one RECEIVED is a repeat (sent again
// after a rejoin). Received, not applied: a hit can wait here for the wave to run (the wave
// gate) and must not be taken twice meanwhile. Kept over a rejoin of the same client; cleared
// for a new one (it numbers from 1 again).
class SeqFilter {
 public:
  // True: a hit not seen before (take it). False: a repeat (answer it, do not apply it).
  bool Fresh(uint16_t id, uint32_t seq) {
    uint32_t& top = seen_[id];
    if (seq <= top) return false;
    top = seq;
    return true;
  }
  void Forget(uint16_t id) { seen_.erase(id); }
  template <class Pred>
  void KeepIf(Pred alive) {  // drop the ids `alive` does not know any more
    std::erase_if(seen_, [&](const auto& kv) { return !alive(kv.first); });
  }
  void Clear() { seen_.clear(); }
  size_t Size() const { return seen_.size(); }

 private:
  std::unordered_map<uint16_t, uint32_t> seen_;
};

// ---- the host's list of live enemies --------------------------------------------------------
// Host: the roster as messages (at most proto::kMaxRosterIds ids each, the last one flagged).
inline std::vector<net::proto::Roster> MakeRoster(const std::vector<uint16_t>& live, uint16_t epoch) {
  std::vector<net::proto::Roster> out;
  size_t at = 0;
  do {
    net::proto::Roster r;
    r.epoch = epoch;
    const size_t n = std::min(live.size() - at, net::proto::kMaxRosterIds);
    r.ids.assign(live.begin() + static_cast<ptrdiff_t>(at), live.begin() + static_cast<ptrdiff_t>(at + n));
    at += n;
    r.flags = at >= live.size() ? net::proto::kRosterLast : 0;
    out.push_back(std::move(r));
  } while (at < live.size());
  return out;
}

// Client: collects the parts of one roster. Add() returns true when it is complete.
class RosterIn {
 public:
  bool Add(const net::proto::Roster& r) {
    if (done_ || r.epoch != epoch_) {  // a new roster starts
      ids_.clear();
      done_ = false;
      epoch_ = r.epoch;
    }
    ids_.insert(ids_.end(), r.ids.begin(), r.ids.end());
    if (ids_.size() > 4096) ids_.resize(4096);  // nothing real is this long
    done_ = (r.flags & net::proto::kRosterLast) != 0;
    return done_;
  }
  const std::vector<uint16_t>& Ids() const { return ids_; }
  uint16_t Epoch() const { return epoch_; }

 private:
  std::vector<uint16_t> ids_;
  uint16_t epoch_ = 0;
  bool done_ = true;
};

// Client: what a complete roster means for the copies it holds. `held`: the ids of its copies
// the host has not declared dead. `known_epoch`: the epoch of the last roster it took (-1 =
// none yet).
struct RosterDiff {
  bool replaced = false;       // the host's list was replaced since (a restart, a new map): drop
                               // every copy, nothing died
  std::vector<uint16_t> died;  // else: these copies' enemies died while the link was down
};
inline RosterDiff ReadRoster(const std::vector<uint16_t>& held, const std::vector<uint16_t>& roster,
                             uint16_t epoch, int known_epoch) {
  RosterDiff d;
  if (known_epoch >= 0 && static_cast<uint16_t>(known_epoch) != epoch) {
    d.replaced = !held.empty();
    return d;
  }
  for (const uint16_t id : held)
    if (std::find(roster.begin(), roster.end(), id) == roster.end()) d.died.push_back(id);
  return d;
}

}  // namespace it::game::resume
