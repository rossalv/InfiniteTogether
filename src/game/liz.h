#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "game/player.h"
#include "net/protocol.h"

// 0.11.0: Elizabeth's throws, as each game's mod sees them. Pure logic, no game or network
// dependencies, so tests/liz_test.cpp can exercise it.
//
// Each game has its own Elizabeth, and she looks after her own player only. The whole toss
// system is native (docs/recon/classes_0.11.0.md, "Elizabeth tossing supplies"): no script
// function offers, throws or catches, so a ProcessEvent hook sees nothing. The mod reads, about
// 20 times a second:
//  - her controller (XWorldInfo.ActiveElizabethController, class XAIElizabethController):
//    ItemTossState (EXLizItemTossState: 3 NonCombatHoldingItem, 4 NonCombatTossingItem,
//    7 CoveringWithItem = she holds it up, 8 TossingItem = in flight, 9 DroppingItem) and
//    ItemToTossType (EXLizItemToTossType: 1 Weapon, 2 VigorAmmo, 3 Health, 4 Coin);
//  - our player's controller: CurrentActiveCatchItemMode (EXItemCatchMode: 1 RequestCatch,
//    2 PendingCatch, 3 PerformCatch) and TypeOfSpawnedItemToCatch.
// Tracker turns those into the stages of proto::Toss (Offered, Caught, Lost) for the other PC.
// Clash in the Clouds sets her coin throws to 0 coins (LizCoinTossAmountRange 0..0), so Money
// is only ever seen as an offer there.
namespace it::game::liz {

namespace proto = net::proto;

enum : uint8_t {
  kTossNone = 0,
  kTossNonCombatHolding = 3,
  kTossNonCombatTossing = 4,
  kTossCoveringWithItem = 7,
  kTossTossing = 8,
  kTossDropping = 9,
};
enum : uint8_t { kCatchNone = 0, kCatchRequest = 1, kCatchPending = 2, kCatchPerform = 3 };

inline proto::TossKind KindOf(uint8_t toss_type) {
  switch (toss_type) {
    case 1: return proto::TossKind::Ammo;    // a weapon, for its ammunition
    case 2: return proto::TossKind::Salts;   // VigorAmmo
    case 3: return proto::TossKind::Health;
    case 4: return proto::TossKind::Money;   // Coin
    default: return proto::TossKind::Unknown;
  }
}

inline const char* KindName(proto::TossKind k) {
  switch (k) {
    case proto::TossKind::Health: return "health";
    case proto::TossKind::Salts: return "salts";
    case proto::TossKind::Ammo: return "ammo";
    case proto::TossKind::Money: return "money";
    default: return "something";
  }
}

// One read of both controllers. `there`: our game has an Elizabeth right now.
struct Reading {
  bool there = false;
  uint8_t toss_state = 0, toss_type = 0;   // hers
  uint8_t catch_mode = 0, catch_type = 0;  // our player's
};

struct Event {
  proto::TossStage stage = proto::TossStage::Offered;
  proto::TossKind kind = proto::TossKind::Unknown;
  uint32_t seq = 0;
};

inline constexpr uint32_t kGraceMs = 1500;  // an offer that ended this long without a catch is lost

// Offered: she holds an item up, or one flies to our player, or our player starts to catch one.
// Caught: our player performs the catch. Lost: the offer ended (she dropped it, put it away, or
// was interrupted) and no catch followed within kGraceMs. Each throw gets its own seq; its
// stages share it, and each stage is reported once.
struct Tracker {
  uint32_t seq = 0;
  bool open = false, caught = false;
  proto::TossKind kind = proto::TossKind::Unknown;
  uint32_t ended_at = 0;  // when the offer stopped showing (0 = it still shows)
  bool ended = false;

  static bool Offering(const Reading& r) {
    return r.there && (r.toss_state == kTossNonCombatHolding || r.toss_state == kTossNonCombatTossing ||
                       r.toss_state == kTossCoveringWithItem || r.toss_state == kTossTossing);
  }
  static bool Catching(const Reading& r) { return r.catch_mode == kCatchPending || r.catch_mode == kCatchPerform; }

  std::vector<Event> Step(const Reading& r, uint32_t now_ms) {
    std::vector<Event> out;
    const bool offering = Offering(r), catching = Catching(r);
    const proto::TossKind now_kind = KindOf(r.catch_type ? r.catch_type : r.toss_type);
    if (!open && (offering || catching)) {
      open = true;
      caught = false;
      ended = false;
      ++seq;
      kind = now_kind;
      out.push_back({proto::TossStage::Offered, kind, seq});
    }
    if (!open) return out;
    if (kind == proto::TossKind::Unknown) kind = now_kind;
    if (!caught && r.catch_mode == kCatchPerform) {
      caught = true;
      out.push_back({proto::TossStage::Caught, kind, seq});
    }
    if (offering || catching) {
      ended = false;
      return out;
    }
    if (!ended) {
      ended = true;
      ended_at = now_ms;
    }
    if (caught || now_ms - ended_at >= kGraceMs) {
      if (!caught) out.push_back({proto::TossStage::Lost, kind, seq});
      open = false;
      ended = false;
    }
    return out;
  }
};

// The line a player reads about the other player's Elizabeth ("" = nothing worth a line).
inline std::string OtherLine(const proto::Toss& t) {
  const std::string what = t.kind == proto::TossKind::Unknown ? "something" : KindName(t.kind);
  switch (t.stage) {
    case proto::TossStage::Offered: return "";
    case proto::TossStage::Caught:
      return "Elizabeth threw the other player " + what +
             (t.amount > 0 ? " (+" + std::to_string(t.amount) + ")" : "");
    case proto::TossStage::Lost: return "The other player missed Elizabeth's " + what;
    default: return "";
  }
}

// ---- the running game (game/liz.cpp, sampler thread) ------------------------------------------
// Reads our Elizabeth and our player's catch every sampler tick, tells the other PC every
// stage of a throw (Toss) and where she is twice a second (Companion), and takes the other
// PC's. Read-only: nothing in the game is written or called.
void Tick(const PlayerSnapshot& s);

struct Status {
  bool readable = false;           // the fields could be found (else nothing below is ours)
  bool own_there = false, own_busy = false;
  float own_dist = -1.f;           // how far she is from our player (-1 = not known)
  uint32_t own_throws[4] = {};     // by proto::TossStage (index 1 Offered, 2 Caught, 3 Lost)
  std::string own_line;            // "You caught Elizabeth's salts"
  uint64_t own_tick = 0;           // GetTickCount64 when it was set
  bool other_known = false, other_there = false, other_busy = false;
  float other_loc[3] = {};
  int other_section = -1;
  uint32_t other_at_ms = 0, other_age_ms = 0;
  uint32_t other_throws[4] = {};
  std::string other_line;          // "Elizabeth threw the other player salts"
  uint64_t other_tick = 0;
};
Status GetStatus();

}  // namespace it::game::liz
