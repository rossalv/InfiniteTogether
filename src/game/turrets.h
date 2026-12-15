#pragma once
#include <algorithm>
#include <cstdint>
#include <string>

#include "game/player.h"
#include "net/protocol.h"

// 0.13.0 (protocol 11): the placed turrets of a map (XTurret actors: the gun balloons over the
// arenas and the sandbag machine guns and rocket launchers), kept in step between the two
// games. Pure logic, no game or network dependencies, so tests/turrets_test.cpp can exercise it.
//
// Turrets are not pawns: no AI controller, no wave spawner, so the enemy sync (game/combat.cpp)
// never sees them. Each game runs its own copy of every turret, and each copy fires at its own
// player only. Without this, a turret the host destroyed kept shooting the joiner.
//
// What each side tells the other, per turret (by its actor path, the same in both games):
//  - `damage`: all the health its own side took off its copy in this instance (its player's
//    shots, its allies' shots: every drop the mod did not write itself);
//  - whether its copy is destroyed (kTurretDead) or fights for the players (kTurretAlly:
//    possessed or hacked);
//  - `life`: which instance (a new number each time its game shows a new copy: the map loaded
//    again, the arena restarted it).
// What each side does with the other's:
//  - the other side's new damage comes off our copy too, but never below kFloorHealth: a write
//    cannot run the game's death (explosion, loot, the arena's counters), so the last shot
//    stays with a player;
//  - while the other side's copy is destroyed, or fights for the players, and ours still fights
//    against them, ours holds its fire (XTurret.bFiringEnabled = 0; the value it had comes back
//    when that ends). [World] TurretRemoteKill=1 also asks the game to destroy ours (an
//    experiment, off by default: see game/turrets.cpp).
namespace it::game::turrets {

namespace proto = net::proto;

inline constexpr float kFloorHealth = 1.f;      // our write never takes a turret below this
inline constexpr float kMinDrop = 0.05f;        // smaller changes are float noise
inline constexpr uint32_t kKeepAliveMs = 5000;  // each known turret is told again this often

// One look at our own copy of a turret (game thread).
struct Look {
  bool there = false;    // our game has it now (loaded, not being destroyed)
  bool fresh = false;    // another actor than at the last look (the map was loaded again)
  float health = 0, health_max = 0;
  bool dead = false;     // destroyed (the caller decides: its state says Dead, or 0 health in play)
  bool ally = false;     // it fights for our player (its FactionID is on our side)
  bool firing = true;    // XTurret.bFiringEnabled now
};

// What the game thread does after a look.
struct Act {
  bool write_health = false;
  float health = 0;
  bool set_firing = false;
  bool firing = true;
  bool kill = false;     // [World] TurretRemoteKill: ask the game to destroy ours
  bool send = false;     // tell the other side (Message)
  const char* why = "";  // for the log: why the health or the fire changed
};

struct Track {
  // Ours.
  bool seen = false, there = false;
  uint32_t life = 0;
  float last_h = 0, health_max = 0;
  float dealt = 0;  // our side's damage to this instance
  bool dead = false, ally = false;
  // Theirs.
  bool other_known = false;
  uint32_t other_life = 0;
  float other_damage = 0, other_health = 0, other_max = 0;
  bool other_dead = false, other_ally = false;
  float applied = 0;  // how much of other_damage is already off our copy (or was never meant for it)
  // Our copy's fire.
  bool silenced = false, firing_saved = true, kill_tried = false;
  // Sending.
  bool dirty = true;
  uint32_t sent_ms = 0;
  bool sent_gone = true;  // the last thing told was "not here" (nothing told counts too)

  // The other side's message about this turret.
  void OnRemote(const proto::Turret& t) {
    if (t.flags & proto::kTurretGone) {
      other_known = other_dead = other_ally = false;
      other_damage = other_health = other_max = applied = 0;
      return;
    }
    if (!other_known || t.life != other_life) {
      // A new instance there: its damage counts from 0 again.
      other_known = true;
      other_life = t.life;
      applied = 0;
    }
    other_damage = std::max(t.damage, 0.f);
    applied = std::min(applied, other_damage);
    other_health = t.health;
    other_max = t.health_max;
    other_dead = (t.flags & proto::kTurretDead) != 0;
    other_ally = (t.flags & proto::kTurretAlly) != 0;
  }

  // Our copy must hold its fire: the other side's copy is out of the fight against the players
  // (destroyed, or on their side) while ours is still in it.
  bool WantSilent() const {
    return there && !dead && !ally && other_known && (other_dead || other_ally);
  }

  // One look at our copy, `now_ms` on any steady clock. `remote_kill`: [World] TurretRemoteKill.
  Act Step(const Look& l, uint32_t now_ms, bool remote_kill = false) {
    Act a;
    if (!l.there) {
      if (there) {
        there = false;
        silenced = false;  // gone with its actor
        dirty = true;
      }
    } else if (l.fresh || !seen || !there) {
      // A new actor here (the first look, or the map loaded again).
      if (seen) ++life;
      seen = there = true;
      NewInstance(l);
      silenced = false;  // a new actor: its fire is its own
      firing_saved = l.firing;
      last_h = l.health;
      health_max = l.health_max;
      dead = l.dead;
      ally = l.ally;
    } else {
      if (dead && !l.dead) {
        // Back from destroyed: the arena restarted it. A new instance of the same actor.
        ++life;
        NewInstance(l);
      } else if (l.health_max > 0.f && l.health > last_h + std::max(0.25f * l.health_max, 1.f)) {
        // A big rise we did not write: restarted in place, or just come into play.
        ++life;
        NewInstance(l);
      } else if (last_h - l.health > kMinDrop) {
        dealt += last_h - std::max(l.health, 0.f);  // our side's shots
        dirty = true;
      }
      last_h = l.health;
      health_max = l.health_max;
      if (l.dead != dead) {
        dead = l.dead;
        dirty = true;
      }
      if (l.ally != ally) {
        ally = l.ally;
        dirty = true;
      }
    }
    if (there && l.there) {
      // The other side's new damage, down to the floor at most.
      const float pending = other_known ? other_damage - applied : 0.f;
      if (pending > kMinDrop) {
        applied = other_damage;
        if (!dead && l.health > kFloorHealth) {
          a.write_health = true;
          a.health = std::max(l.health - pending, kFloorHealth);
          a.why = "the other player's damage";
          last_h = a.health;
        }
      }
      // Its fire.
      const bool want = WantSilent();
      if (want) {
        if (!silenced) {
          silenced = true;
          firing_saved = l.firing;
          if (l.firing) {
            a.set_firing = true;
            a.firing = false;
            a.why = other_dead ? "destroyed in the other game" : "on the players' side in the other game";
          }
        } else if (l.firing) {
          // The game turned it on again (a script): hold it, and give that back later.
          firing_saved = true;
          a.set_firing = true;
          a.firing = false;
          a.why = "fire held again";
        }
        if (remote_kill && other_dead && !kill_tried) {
          kill_tried = true;
          a.kill = true;
        }
      } else if (silenced) {
        // Given back also when ours was destroyed meanwhile: the arena may bring the same actor
        // back, and it must not come back silent.
        silenced = false;
        if (!l.firing && firing_saved) {
          a.set_firing = true;
          a.firing = true;
          a.why = "back in the fight";
        }
      }
    }
    // Tell the other side on every change, and every kKeepAliveMs while we have it.
    if (there) {
      if (dirty || sent_gone || now_ms - sent_ms >= kKeepAliveMs) {
        a.send = true;
        dirty = sent_gone = false;
        sent_ms = now_ms;
      }
    } else if (seen && !sent_gone) {
      a.send = true;  // "not here any more"
      sent_gone = true;
      dirty = false;
      sent_ms = now_ms;
    }
    return a;
  }

  // A new instance of our turret: our damage counts from 0 again, and the other side's damage
  // so far was done to the old one, so only what comes from now on counts for this one. Whether
  // it holds its fire is decided again right after (an actor we held stays held while it must).
  void NewInstance(const Look& l) {
    (void)l;
    dealt = 0;
    applied = other_known ? other_damage : 0.f;
    kill_tried = false;
    dirty = true;
  }

  // What we tell the other side now.
  proto::Turret Message(const std::string& path) const {
    proto::Turret t;
    t.path = path;
    t.life = life;
    if (!there) {
      t.flags = proto::kTurretGone;
      return t;
    }
    t.damage = std::max(dealt, 0.f);
    t.health = std::max(last_h, 0.f);
    t.health_max = std::max(health_max, 0.f);
    if (dead) t.flags |= proto::kTurretDead;
    if (ally) t.flags |= proto::kTurretAlly;
    return t;
  }

  // A new session: everything is told again.
  void Resend() {
    dirty = true;
    if (!there) sent_gone = !seen;  // a turret seen and gone is told as gone once more
  }
};

// Placed turrets only: those are the same actor (path) in both games. A turret spawned at run
// time (an Elizabeth tear's, a weapon's) has a name the other game does not share.
inline bool IsPlaced(const std::string& path) {
  return path.find(".TheWorld.PersistentLevel.") != std::string::npos;
}

// ---- the running game (game/turrets.cpp) ------------------------------------------------------
// Finds the placed turrets on the sampler thread (guarded reads), looks at them and writes on
// the game thread (about 5 times a second), and talks to the other PC.
void Tick(const PlayerSnapshot& s);

struct Status {
  bool readable = false;  // the fields could be found
  int ours = 0;           // placed turrets in our game now
  int dead = 0, ally = 0, silenced = 0;
  int other_known = 0, other_dead = 0, other_ally = 0;
  uint32_t writes = 0, holds = 0, kills = 0, sent = 0, received = 0;
  std::string last;  // newest notable event
};
Status GetStatus();

}  // namespace it::game::turrets
