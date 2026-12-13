#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "net/protocol.h"

// What a player does with the weapons it holds (0.10.0, protocol 8): told to the other PC so
// its stand-in for that player can show it. Pure logic, no game access: unit-tested
// (tests/actions_test.cpp). The game side is game/actions.cpp.
//
// The sender does not hook anything for this. It reads, every sampler tick, what the game
// itself keeps on the player's pawn and weapons (XPawn.CurrentRHWeapon / CurrentLHWeapon /
// CurrentDedicatedMeleeWeapon, XWeapon.LastFiredTime, AmmoCount, bHasBegunReloading, ...;
// names from this exe's class dump) and turns the changes into Action messages.
namespace it::game::actions {

namespace proto = net::proto;

// One weapon slot of our own player, as read this tick.
struct WeaponSample {
  bool present = false;    // the slot holds a live weapon
  std::string archetype;   // full path of its archetype
  float last_fired = 0;    // XWeapon.LastFiredTime (game seconds: changes with a shot)
  int32_t ammo = -1;       // XWeapon.AmmoCount (-1 = not read)
  bool firing = false;     // bIsInTheProcessOfFiring
  bool reloading = false;  // bHasBegunReloading
  bool melee = false;      // bFiringMeleeAttack
  uint8_t state = 0;       // XWeaponDedicatedMelee.MeleeState (melee slot; 0 = at rest)
  bool has_end = false;    // TraceShotEndLocation was read
  float end[3] = {};
  int8_t section = -1;
};
struct Sample {
  bool valid = false;  // our player has a pawn and its weapon slots were read
  WeaponSample hand[3];  // proto::kHandRight, kHandLeft, kHandMelee
};

inline constexpr uint32_t kMinFireGapMs = 45;    // at most ~22 Fire messages a second
inline constexpr uint32_t kMinVigorGapMs = 200;
inline constexpr uint32_t kMinMeleeGapMs = 300;
inline constexpr uint32_t kMinReloadGapMs = 300;

// Turns successive samples into the messages to send.
class Detector {
 public:
  struct Out {
    proto::Action action;
    bool reliable = true;
  };

  // The messages for the change from the previous sample to `s`.
  std::vector<Out> Update(const Sample& s, uint32_t now_ms) {
    std::vector<Out> out;
    for (uint8_t h = 0; h <= proto::kLastHand; ++h) {
      const WeaponSample cur = s.valid ? s.hand[h] : WeaponSample{};
      WeaponSample& old = prev_.hand[h];
      const std::string held = cur.present ? cur.archetype : std::string();
      const std::string was = old.present ? old.archetype : std::string();
      if (held != was || !told_[h]) {
        // A switch: the new weapon's counters are a new baseline, not a shot.
        out.push_back({Make(proto::ActionKind::Equip, h, held, now_ms), true});
        told_[h] = true;
        old = cur;
        continue;
      }
      if (!cur.present) {
        old = cur;
        continue;
      }
      const bool shot = cur.last_fired != old.last_fired ||
                        (cur.ammo >= 0 && old.ammo >= 0 && cur.ammo < old.ammo && !old.reloading) ||
                        (cur.firing && !old.firing);
      const bool swing = (cur.melee && !old.melee) || (cur.state != 0 && old.state == 0);
      if (h == proto::kHandRight) {
        if (swing) {
          Emit(out, proto::ActionKind::Melee, h, cur, now_ms, last_melee_, kMinMeleeGapMs, true);
        } else if (shot && !cur.melee) {
          Emit(out, proto::ActionKind::Fire, h, cur, now_ms, last_fire_, kMinFireGapMs, false);
        }
        if (cur.reloading && !old.reloading)
          Emit(out, proto::ActionKind::Reload, h, cur, now_ms, last_reload_, kMinReloadGapMs, true);
      } else if (h == proto::kHandLeft) {
        if (shot) Emit(out, proto::ActionKind::Vigor, h, cur, now_ms, last_vigor_, kMinVigorGapMs, true);
      } else {
        if (swing || shot) Emit(out, proto::ActionKind::Melee, h, cur, now_ms, last_melee_, kMinMeleeGapMs, true);
      }
      old = cur;
    }
    prev_.valid = s.valid;
    return out;
  }

  // What each hand holds, again (the other PC just connected).
  void Reannounce() { told_[0] = told_[1] = told_[2] = false; }

 private:
  static proto::Action Make(proto::ActionKind kind, uint8_t hand, const std::string& weapon, uint32_t now_ms) {
    proto::Action a;
    a.kind = kind;
    a.hand = hand;
    a.time_ms = now_ms;
    a.weapon = weapon;
    return a;
  }
  static void Emit(std::vector<Out>& out, proto::ActionKind kind, uint8_t hand, const WeaponSample& w,
                   uint32_t now_ms, uint32_t& last_ms, uint32_t min_gap_ms, bool reliable) {
    if (last_ms && now_ms - last_ms < min_gap_ms) return;
    last_ms = now_ms ? now_ms : 1;
    proto::Action a = Make(kind, hand, w.archetype, now_ms);
    if (kind == proto::ActionKind::Fire && w.has_end) {
      a.flags |= proto::kActionHasEnd;
      a.section = w.section;
      std::memcpy(a.end, w.end, sizeof(a.end));
    }
    out.push_back({std::move(a), reliable});
  }

  Sample prev_;
  bool told_[3] = {};
  uint32_t last_fire_ = 0, last_vigor_ = 0, last_melee_ = 0, last_reload_ = 0;
};

// ---- the receiving side -------------------------------------------------------------------

// How long an action is "what that player is doing" after its message arrived.
inline constexpr uint32_t kFireShowMs = 350, kReloadShowMs = 1600, kMeleeShowMs = 800, kVigorShowMs = 900;

enum class Doing : uint8_t { Nothing = 0, Firing, Reloading, Melee, Casting };
inline const char* DoingName(Doing d) {
  switch (d) {
    case Doing::Firing: return "firing";
    case Doing::Reloading: return "reloading";
    case Doing::Melee: return "melee";
    case Doing::Casting: return "casting";
    default: return "";
  }
}

// What the other player holds and last did, from its Action messages. Times are OUR clock at
// arrival (net::NowMs); the counters only ever go up, so a reader sees every new action once.
struct Shown {
  std::string weapon[3];  // by hand; "" = empty or not told yet
  uint32_t fires = 0, reloads = 0, melees = 0, vigors = 0;
  uint32_t fire_ms = 0, reload_ms = 0, melee_ms = 0, vigor_ms = 0;
  bool has_end = false;  // of the newest Fire
  float end[3] = {};
  int8_t section = -1;
  uint32_t version = 0;  // +1 with every message applied

  void Apply(const proto::Action& a, uint32_t recv_ms) {
    if (a.hand > proto::kLastHand) return;
    ++version;
    switch (a.kind) {
      case proto::ActionKind::Equip:
        weapon[a.hand] = a.weapon;
        return;
      case proto::ActionKind::Fire:
        ++fires;
        fire_ms = recv_ms;
        has_end = (a.flags & proto::kActionHasEnd) != 0;
        std::memcpy(end, a.end, sizeof(end));
        section = a.section;
        break;
      case proto::ActionKind::Reload:
        ++reloads;
        reload_ms = recv_ms;
        break;
      case proto::ActionKind::Melee:
        ++melees;
        melee_ms = recv_ms;
        break;
      case proto::ActionKind::Vigor:
        ++vigors;
        vigor_ms = recv_ms;
        break;
    }
    // An action also says what is in that hand (an Equip may have been before our time).
    if (!a.weapon.empty()) weapon[a.hand] = a.weapon;
  }

  // The newest action that is still within its show time.
  Doing At(uint32_t now_ms) const {
    Doing best = Doing::Nothing;
    uint32_t best_age = UINT32_MAX;
    const auto consider = [&](uint32_t count, uint32_t at, uint32_t show, Doing d) {
      const uint32_t age = now_ms - at;
      if (count && age < show && age < best_age) {
        best = d;
        best_age = age;
      }
    };
    consider(fires, fire_ms, kFireShowMs, Doing::Firing);
    consider(reloads, reload_ms, kReloadShowMs, Doing::Reloading);
    consider(melees, melee_ms, kMeleeShowMs, Doing::Melee);
    consider(vigors, vigor_ms, kVigorShowMs, Doing::Casting);
    return best;
  }
};

// "PreCoalescedItemAssets.Plasmid_MurderOfCrowsFounder" -> "Murder Of Crows": the last part of
// the path without the game's prefixes and suffixes, split at capitals. For the overlay only.
inline std::string ShortName(const std::string& archetype) {
  std::string s = archetype.substr(archetype.rfind('.') == std::string::npos ? 0 : archetype.rfind('.') + 1);
  const auto strip_front = [&](const char* p) {
    const size_t n = std::strlen(p);
    if (s.size() > n && s.compare(0, n, p) == 0) s.erase(0, n);
  };
  const auto strip_back = [&](const char* p) {
    const size_t n = std::strlen(p);
    if (s.size() > n && s.compare(s.size() - n, n, p) == 0) {
      s.erase(s.size() - n);
      return true;
    }
    return false;
  };
  strip_front("Plasmid_");
  bool vox = false;
  for (bool again = true; again;) {
    again = strip_back("Founder") || strip_back("Base");
    if (strip_back("VP")) vox = again = true;
  }
  std::string out;
  for (size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    const bool upper = c >= 'A' && c <= 'Z';
    const bool prev_lower = i > 0 && s[i - 1] >= 'a' && s[i - 1] <= 'z';
    if (c == '_') {
      out += ' ';
      continue;
    }
    if (upper && prev_lower) out += ' ';
    out += c;
  }
  if (vox) out += " (Vox)";
  return out;
}

}  // namespace it::game::actions
