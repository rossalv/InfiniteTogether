#pragma once
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>

#include "net/protocol.h"

// The lobby (0.10.0, protocol 8): the two players go through Clash in the Clouds together and
// the host leads. Pure logic, no game access: unit-tested (tests/lobby_test.cpp). The game
// side is game/side.cpp.
//
// What the game gives us to work with (class and object lists of this exe, hub, 2026-12-12):
//   - The main menu is the map XEntry_P. The hub and every arena are ONE map, DLCA_Master_P;
//     what is loaded inside it changes: the hub is DLCA_HUB_P and DLCA_Hub_* levels, an arena
//     is DLCA_<X>_Game and friends (X = ZEP, BW, EMP, TWN; their *_Transition levels are
//     part of the hub). So where a player is can be read from the loaded levels.
//   - An arena is entered by holding Use on its painting. The controller knows what it is
//     using (XPlayerController.ButtonUseTarget, bIsUsingButtonUseTarget), and a painting is a
//     placed actor: its full path is the same on both PCs.
// So nothing about the paintings is written into the mod. Each PC LEARNS them: whenever its
// own player goes from the hub into an arena, the last thing it used is that arena's painting
// (kept in the ini). The host tells the joiner which painting it took and from where; the
// joiner's mod puts its player on the same spot and holds Use on the same painting.
namespace it::game::lobby {

namespace proto = net::proto;

inline constexpr const char* kMenuMap = "XEntry_P";
inline constexpr const char* kCitcMap = "DLCA_Master_P";

struct Where {
  proto::PlaceKind kind = proto::PlaceKind::Unknown;
  std::string arena;  // Arena: "ZEP", ...
  bool operator==(const Where& o) const { return kind == o.kind && arena == o.arena; }
  bool operator!=(const Where& o) const { return !(*this == o); }
};

inline std::string Upper(std::string s) {
  for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}

// ---- the four arenas (0.11.0) ---------------------------------------------------------------
// From the game's packages (static recon, docs/recon/arenas_0.11.0.md, 2026-12-14; not seen in
// the running game except The O.P.S. Zeal): each arena is a sub-persistent map DLCA_<X>_P that
// DLCA_Master_P swaps in, with a game level DLCA_<X>_Game (streamed in later by Kismet in EMP
// and TWN). Its painting in the hub is an invisible GO TO button in DLCA_<X>_Transition; BW, EMP
// and TWN also have an UNLOCK button a few units away, and their GO TO button stays disabled
// (XReactiveActor.bUseDisabled) until it is bought. Nothing of this is needed to find an arena
// (the paintings are still learned, see below): it names them for the player, and tells the
// joiner's mod which button would only work once the arena is unlocked in that player's game.
struct ArenaInfo {
  const char* code;    // "ZEP": the <X> of its level names
  const char* name;    // as its painting says it ("GO TO THE OPS ZEAL")
  int price;           // to unlock it in the hub, in Silver Eagles (0 = opened by the starter items)
  const char* go;      // full path of its GO TO button (what a player uses to enter it)
  const char* unlock;  // full path of its UNLOCK button ("" = none)
  float button[3];     // where its GO TO button is (XPrivateLocalLocation; the hub has no floating section)
};
inline constexpr ArenaInfo kArenas[] = {
    {"ZEP", "The O.P.S. Zeal", 0, "DLCA_ZEP_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_3", "",
     {49652.0f, -16720.8f, 5532.0f}},
    {"BW", "Duke and Dimwit Theater", 250, "DLCA_BW_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_0",
     "DLCA_BW_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_3", {49660.0f, -17020.9f, 5532.0f}},
    {"EMP", "Emporia Arcade", 1000, "DLCA_EMP_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_2",
     "DLCA_EMP_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_1", {49676.1f, -18261.7f, 5544.0f}},
    {"TWN", "Raven's Dome", 500, "DLCA_TWN_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_0",
     "DLCA_TWN_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_2", {49662.0f, -17991.9f, 5548.0f}},
};
inline const ArenaInfo* FindArena(const std::string& code) {
  const std::string u = Upper(code);
  for (const ArenaInfo& a : kArenas)
    if (u == a.code) return &a;
  return nullptr;
}
// "Duke and Dimwit Theater (BW)", or the code alone for an arena the table does not know.
inline std::string ArenaLabel(const std::string& code) {
  const ArenaInfo* a = FindArena(code);
  return a ? std::string(a->name) + " (" + a->code + ")" : code;
}

// "DLCA_ZEP_Game" -> "ZEP"; "" for a level that is not an arena's game level (the hub's own
// DLCA_Hub_Game, DLCA_HUB_Gallery_Game and DLCA_Hub_LutLab_Game included). 0.11.0: also an
// arena's own map, "DLCA_EMP_P" -> "EMP", for the four arenas of kArenas only (the hub's
// DLCA_HUB_P, DLCA_Master_P and the restart hop DLCA_RESET_LEVEL_P are not arenas). The map is
// in before the game level: EMP and TWN stream their game level in later.
inline std::string ArenaOfLevel(const std::string& level) {
  const std::string u = Upper(level);
  if (u.size() >= 8 && u.compare(0, 5, "DLCA_") == 0 && u.compare(u.size() - 2, 2, "_P") == 0) {
    const std::string mid = u.substr(5, u.size() - 7);
    return FindArena(mid) ? mid : "";
  }
  if (u.size() < 11 || u.compare(0, 5, "DLCA_") != 0 || u.compare(u.size() - 5, 5, "_GAME") != 0) return "";
  const std::string mid = u.substr(5, u.size() - 10);
  if (mid.empty() || mid.find("HUB") != std::string::npos || mid.find('_') != std::string::npos) return "";
  return mid;
}

// Where a player is, from its map and the level packages loaded on that PC.
inline Where Classify(bool has_pc, const std::string& map, const std::vector<std::string>& levels) {
  Where w;
  if (!has_pc) {
    w.kind = proto::PlaceKind::Loading;
    return w;
  }
  if (map == kMenuMap) {
    w.kind = proto::PlaceKind::Menu;
    return w;
  }
  if (map != kCitcMap) return w;  // the campaign or something else: unknown
  bool hub = false;
  std::string arena;
  int arenas = 0;
  for (const std::string& l : levels) {
    if (Upper(l) == "DLCA_HUB_P") hub = true;
    const std::string a = ArenaOfLevel(l);
    if (!a.empty() && a != arena) {
      arena = a;
      ++arenas;
    }
  }
  if (arenas == 1) {
    w.kind = proto::PlaceKind::Arena;
    w.arena = arena;
  } else if (hub && arenas == 0) {
    w.kind = proto::PlaceKind::Hub;
  } else {
    w.kind = proto::PlaceKind::Loading;  // between the two, or nothing recognised yet
  }
  return w;
}

inline std::string Describe(const Where& w, int wave = 0, int waves = 0) {
  switch (w.kind) {
    case proto::PlaceKind::Menu: return "in the main menu";
    case proto::PlaceKind::Hub: return "in the hub";
    case proto::PlaceKind::Arena: {
      std::string s = "in arena " + w.arena;
      if (wave > 0) s += ", wave " + std::to_string(wave) + (waves > 0 ? " of " + std::to_string(waves) : "");
      return s;
    }
    case proto::PlaceKind::Loading: return "loading";
    default: return "somewhere else";
  }
}
// The same for the player (overlay, lobby panel): the arena by its name.
inline std::string Label(const Where& w, int wave = 0, int waves = 0) {
  if (w.kind != proto::PlaceKind::Arena) return Describe(w, wave, waves);
  std::string s = "in " + ArenaLabel(w.arena);
  if (wave > 0) s += ", wave " + std::to_string(wave) + (waves > 0 ? " of " + std::to_string(waves) : "");
  return s;
}

// ---- the paintings, as learned -------------------------------------------------------------
struct Spot {
  int8_t section = -1;
  float loc[3] = {};
  int32_t pitch = 0, yaw = 0;
};
struct Painting {
  std::string arena;   // "ZEP"
  std::string target;  // full path of the actor
  Spot spot;           // where a player stood and looked when using it
  bool guessed = false;  // from the arena table (GuessPainting), not seen used yet on this PC
};

inline bool SameSpot(const Spot& a, const Spot& b) {
  const auto close_to = [](float x, float y) { return x - y < 1.0f && y - x < 1.0f; };
  const auto turn = [](int32_t x, int32_t y) { return x - y < 182 && y - x < 182; };  // one degree
  return a.section == b.section && close_to(a.loc[0], b.loc[0]) && close_to(a.loc[1], b.loc[1]) &&
         close_to(a.loc[2], b.loc[2]) &&
         turn(a.pitch, b.pitch) && turn(a.yaw, b.yaw);
}

// An arena's painting before anyone used it on this PC (0.11.0). The button is the table's; the
// spot is a guess for all but the Zeal: the four GO TO buttons hang on one gallery wall (x about
// 49650), and the Zeal's was used in game from 138 units in front of it (+x), 152 below it,
// looking along -x (2026-12-11: 49790 -16721 5380, yaw 32768). Following only presses Use when
// the game itself offers that button, so a wrong guess fails with "did not come into reach";
// the spot a player really used replaces it (Learn).
inline Painting GuessPainting(const ArenaInfo& a) {
  Painting p;
  p.arena = a.code;
  p.target = a.go;
  p.spot.section = 0;
  p.spot.loc[0] = a.button[0] + 138.0f;
  p.spot.loc[1] = a.button[1];
  p.spot.loc[2] = a.button[2] - 152.0f;
  p.spot.pitch = 0;
  p.spot.yaw = 32768;
  p.guessed = true;
  return p;
}

struct Paintings {
  std::vector<Painting> list;
  const Painting* ByArena(const std::string& arena) const {
    for (const auto& p : list)
      if (p.arena == arena) return &p;
    return nullptr;
  }
  const Painting* ByTarget(const std::string& target) const {
    if (target.empty()) return nullptr;
    for (const auto& p : list)
      if (p.target == target) return &p;
    return nullptr;
  }
  // True if this changed what is known (worth saving). A guess only fills a gap.
  bool Learn(const Painting& p) {
    if (p.arena.empty() || p.target.empty()) return false;
    if (p.guessed && (ByArena(p.arena) || ByTarget(p.target))) return false;
    // One target leads to one arena: a stale entry for the same target goes.
    std::erase_if(list, [&](const Painting& o) { return o.target == p.target && o.arena != p.arena; });
    for (auto& o : list) {
      if (o.arena != p.arena) continue;
      const bool same = o.target == p.target && o.guessed == p.guessed && SameSpot(o.spot, p.spot);
      o = p;
      return !same;
    }
    list.push_back(p);
    return true;
  }
};

// 2026-12-14: a painting's GO TO button lies in its arena's transition level, e.g.
// "DLCA_ZEP_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_3" for ZEP (seen in the
// game). Checked before a use target is learned as an arena's painting.
inline bool IsTransitionOf(const std::string& target, const std::string& arena) {
  if (arena.empty()) return false;
  const std::string want = "DLCA_" + arena + "_Transition.";
  if (target.size() < want.size()) return false;
  for (size_t i = 0; i < want.size(); ++i) {
    char a = target[i], b = want[i];
    if (a >= 'a' && a <= 'z') a = static_cast<char>(a - 'a' + 'A');
    if (b >= 'a' && b <= 'z') b = static_cast<char>(b - 'a' + 'A');
    if (a != b) return false;
  }
  return true;
}

// The ini value of a painting: "target|section|x|y|z|pitch|yaw".
inline std::string ToIni(const Painting& p) {
  char buf[96];
  std::snprintf(buf, sizeof(buf), "|%d|%.1f|%.1f|%.1f|%d|%d", p.spot.section, p.spot.loc[0], p.spot.loc[1],
                p.spot.loc[2], p.spot.pitch, p.spot.yaw);
  return p.target + buf;
}
inline bool FromIni(const std::string& arena, const std::string& value, Painting& out) {
  const size_t bar = value.find('|');
  if (arena.empty() || bar == std::string::npos || bar == 0 || bar > proto::kMaxStr) return false;
  Painting p;
  p.arena = arena;
  p.target = value.substr(0, bar);
  for (char c : p.target)
    if (c < 0x21 || c > 0x7E) return false;
  int section = 0;
#ifdef _MSC_VER
  // sscanf_s: same arguments here (no %s/%c/%[), and no C4996 under /W4.
  if (sscanf_s(value.c_str() + bar, "|%d|%f|%f|%f|%d|%d", &section, &p.spot.loc[0], &p.spot.loc[1],
               &p.spot.loc[2], &p.spot.pitch, &p.spot.yaw) != 6 ||
#else
  if (std::sscanf(value.c_str() + bar, "|%d|%f|%f|%f|%d|%d", &section, &p.spot.loc[0], &p.spot.loc[1],
                  &p.spot.loc[2], &p.spot.pitch, &p.spot.yaw) != 6 ||
#endif
      section < -1 || section > 127)
    return false;
  p.spot.section = static_cast<int8_t>(section);
  out = p;
  return true;
}

// ---- the joiner may not lead -----------------------------------------------------------------
// Our player (the joiner) is about to use `target`. Stopped when it is a known painting and
// the host is not already in that painting's arena (then using it is how we get there).
inline bool BlockUse(bool lock_on, bool connected_as_joiner, const Paintings& known, const std::string& target,
                     const Where& host, std::string* arena = nullptr) {
  if (!lock_on || !connected_as_joiner) return false;
  const Painting* p = known.ByTarget(target);
  if (!p) return false;
  if (arena) *arena = p->arena;
  return !(host.kind == proto::PlaceKind::Arena && host.arena == p->arena);
}

// The host went to `arena`, and in the joiner's game its GO TO button is still disabled
// (XReactiveActor.bUseDisabled). The mod never buys an arena for the player.
inline std::string LockedNotice(const std::string& arena) {
  const ArenaInfo* a = FindArena(arena);
  std::string s = "The host went to " + ArenaLabel(arena) + ". It is still locked in your game: ";
  if (a && a->price > 0)
    s += "unlock it at its painting in the hub ($" + std::to_string(a->price) + ")";
  else
    s += "take the starter items in the hub to open it";
  return s + ", then the mod takes you there";
}

// ---- following the host through a painting -------------------------------------------------
inline constexpr uint32_t kAimMs = 2500;     // how long the painting may take to come into reach
inline constexpr uint32_t kHoldMs = 3000;    // Use is held this long (the game needs about 1.6 s)
inline constexpr uint32_t kArriveMs = 60000; // the arena has this long to load
inline constexpr int kMoveTries = 2;

enum class Step : uint8_t { Idle, Aim, Hold, Arrive, Done, Failed };
enum class Cmd : uint8_t { None, Move, Press, Release };

struct Follow {
  Step step = Step::Idle;
  Painting goal;
  uint32_t since_ms = 0;
  int moves = 0;
  bool pressed = false;
  std::string why;  // Failed: what to tell the player

  bool Busy() const { return step == Step::Aim || step == Step::Hold || step == Step::Arrive; }

  // The host went through `goal`. Returns the first command (Move), or None if there is
  // nothing to do from where we are (`why` then says so, unless we are already there).
  Cmd Start(const Painting& g, const Where& own, uint32_t now_ms) {
    *this = Follow{};
    goal = g;
    since_ms = now_ms;
    if (own.kind == proto::PlaceKind::Arena && own.arena == g.arena) {
      step = Step::Done;
      return Cmd::None;
    }
    if (own.kind != proto::PlaceKind::Hub) return Fail("you are not in the hub");
    if (g.target.empty() || g.spot.section < 0) return Fail("the host's painting is not known");
    step = Step::Aim;
    moves = 1;
    return Cmd::Move;
  }

  // Every tick while Busy(): where we are, what our controller could use right now (the full
  // path of its ButtonUseTarget, "" = nothing). Returns what the game thread is to do.
  Cmd Tick(const Where& own, const std::string& focus, uint32_t now_ms) {
    if (!Busy()) return Cmd::None;
    const uint32_t age = now_ms - since_ms;
    if (own.kind == proto::PlaceKind::Arena) {
      const bool right = own.arena == goal.arena;
      step = right ? Step::Done : Step::Failed;
      if (!right) why = "you are in another arena (" + own.arena + ")";
      return Let();
    }
    switch (step) {
      case Step::Aim:
        if (own.kind != proto::PlaceKind::Hub) return Fail("you left the hub");
        if (focus == goal.target) {
          step = Step::Hold;
          since_ms = now_ms;
          pressed = true;
          return Cmd::Press;
        }
        if (age < kAimMs) return Cmd::None;
        if (moves < kMoveTries) {
          ++moves;
          since_ms = now_ms;
          return Cmd::Move;
        }
        return Fail("the painting did not come into reach: take it yourself");
      case Step::Hold:
        if (age < kHoldMs) return Cmd::None;
        step = Step::Arrive;
        since_ms = now_ms;
        return Let();
      case Step::Arrive:
        if (age < kArriveMs) return Cmd::None;
        return Fail("the arena did not load: take the painting yourself");
      default: return Cmd::None;
    }
  }

  // The link dropped or following was switched off.
  Cmd Cancel(const char* reason) {
    if (!Busy()) return Cmd::None;
    return Fail(reason);
  }

 private:
  Cmd Let() {
    const bool was = pressed;
    pressed = false;
    return was ? Cmd::Release : Cmd::None;
  }
  Cmd Fail(const char* reason) {
    step = Step::Failed;
    why = reason;
    return Let();
  }
};

}  // namespace it::game::lobby
