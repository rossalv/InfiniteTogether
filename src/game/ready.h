#pragma once
#include <algorithm>
#include <cstdint>
#include <string>

#include "net/protocol.h"

// 0.12.0 (protocol 10): the two lobby steps left for 1.0 (Ross, 2026-12-15: "you ready up and
// host hits play and both come in"):
//   1. Play. In the mod's lobby panel both players press Ready, the host presses Play, and both
//      games go from the main menu into Clash in the Clouds together (the menu walk, below).
//   2. Ready-up between waves. In an arena's armory the next wave starts once both players have
//      used the armory door (Armory, below).
// Pure logic, no game or network access: unit-tested (tests/ready_test.cpp). The game side is
// game/menu.cpp (the walk) and game/side.cpp (messages, the door, the wave start).
namespace it::game::ready {

namespace proto = net::proto;

// ---- 1. the menu walk ----------------------------------------------------------------------
// How the game itself goes from the main menu into Clash in the Clouds, read from the running
// game (ProcessEvent trace at the main menu, 2026-12-14, dist\test-0.11.0\log-A9-trace.txt on
// Ross's PC). The player's keys reach the menus as XPlayerController.FlashCommand, which calls
// the top screen's own function:
//   main menu (XMainMenu): XGFXMovie.NavigateDown twice, then XSequentialMenu.AcceptOrSelect on
//     the DLC entry: the screen plays its outro and the menu's camera travels;
//   the DLC screen (XDLCMissionsScreen) opens with its list of DLCs: AcceptOrSelect on Clash in
//     the Clouds starts the loading screen, and the game loads the hub with the last Clash in
//     the Clouds checkpoint by itself (DLCA__XEngine.ini: AutoLoadLastCheckpointIfExists=true).
// The mod does the same: it calls those functions on those two screens, one step at a time, and
// checks each step in the screens' own fields (which entry is selected, which screen is up).
// It never presses anything on any other screen: a message box of the game (a modal dialog) is
// left to the player. That matters: with two copies of the game on one PC a copy can show
// "Failed to Load Game ... Start new game overwriting saved data?", where Enter would start a
// new game over the save (docs/two_copies.md, the save trap).

// What the sampler thread sees of the game's menus, once per tick.
struct View {
  bool at_menu = false;       // our controller is in the menu level (XEntry_P)
  bool loading = false;       // the game left it: no controller, or another map
  bool modal = false;         // a modal dialog of the game is on the screen stack
  bool main = false;          // the main menu screen is on the stack, loaded, not changing views
  bool main_blocked = false;  // its own state says a log-in, an error or a promotion is up
  int main_sel = -1;          // the selected entry of its list (-1 = unknown)
  int main_target = -1;       // the DLC entry's place in that list (-1 = not known yet, -2 = not in it)
  bool dlc = false;           // the DLC screen is on the stack, loaded, not changing views
  int dlc_sel = -1;           // the selected entry of its list (-1 = unknown)
  int dlc_target = -1;        // Clash in the Clouds in its list (-1 = not known yet, -2 = not in it)
  int dlc_count = -1;         // entries in that list (-1 = unknown)
  bool dlc_sub = false;       // the DLC screen opened a screen of its own (new game, load, difficulty)
};

enum class Step : uint8_t { Idle, Main, Dlc, Load, Done, Failed };
enum class Cmd : uint8_t { None, AskTarget, MainUp, MainDown, MainAccept, DlcUp, DlcDown, DlcAccept };

inline const char* StepName(Step s) {
  switch (s) {
    case Step::Idle: return "idle";
    case Step::Main: return "main menu";
    case Step::Dlc: return "DLC screen";
    case Step::Load: return "loading";
    case Step::Done: return "done";
    default: return "failed";
  }
}
inline const char* CmdName(Cmd c) {
  switch (c) {
    case Cmd::AskTarget: return "find the DLC entry";
    case Cmd::MainUp: return "main menu: up";
    case Cmd::MainDown: return "main menu: down";
    case Cmd::MainAccept: return "main menu: accept";
    case Cmd::DlcUp: return "DLC screen: up";
    case Cmd::DlcDown: return "DLC screen: down";
    case Cmd::DlcAccept: return "DLC screen: accept";
    default: return "none";
  }
}

inline constexpr uint64_t kMainWaitMs = 10000;   // the main menu has this long to be ready
inline constexpr uint64_t kTargetWaitMs = 3000;  // to say where the DLC entry is / to fill a list
inline constexpr uint64_t kDlcWaitMs = 20000;    // the DLC screen has this long to open (camera travel)
inline constexpr uint64_t kLoadWaitMs = 15000;   // after the last Accept: the DLC screen has this long to go
inline constexpr uint64_t kLoadGiveUpMs = 60000; // and the map this long to change (a load can block the game)
inline constexpr uint64_t kModalWaitMs = 5000;   // a message box before our last Accept: waited for this long
inline constexpr uint64_t kNavGapMs = 250;       // between two moves of a selection
inline constexpr uint64_t kNavStuckMs = 1500;    // a move that does not show by then is sent again
inline constexpr uint64_t kSettleMs = 400;       // screen ready and selection on the entry this long: Accept
inline constexpr int kMaxMoves = 16;
inline constexpr int kMaxRetries = 2;

// The main menu's own state (XMainMenu.MainMenuState) says a log-in, an error or a promotion is
// up: View::main_blocked. A game whose 2K badge says ACCOUNT OFFLINE (the second copy on one PC)
// flips XMMS_Promo <-> XMMS_Ready every frame or two for seconds while its menu works as usual
// (Ross's PC, 2026-12-15, dist\test-0.12.0\log-play-2.txt: 42 flips in 7 s, Ready never longer
// than 136 ms, Promo up to 1.1 s at a time). Taken as it is, that kept the walk from settling on
// the DLC entry: 7 s late, and failed once kMainWaitMs is over. Only a busy state that holds
// kBusyHoldMs counts.
inline constexpr uint64_t kBusyHoldMs = 2000;
struct BusyHold {
  bool on = false;     // the state says busy now
  uint64_t since = 0;  // since when (if on)
  uint32_t flips = 0;  // busy spells shorter than kBusyHoldMs that ended

  // `busy`: what the state says now. Returns whether the main menu counts as busy.
  bool Update(bool busy, uint64_t now) {
    if (!busy) {
      if (on && now - since < kBusyHoldMs) ++flips;
      on = false;
      return false;
    }
    if (!on) {
      on = true;
      since = now;
    }
    return now - since >= kBusyHoldMs;
  }
};

struct Walk {
  Step step = Step::Idle;
  uint64_t start_ms = 0;
  uint64_t since_ms = 0;   // when the current step began
  uint64_t seen_ms = 0;    // when the current step's screen was first seen ready (if seen)
  uint64_t stable_ms = 0;  // when its selection last moved
  uint64_t move_ms = 0;    // when the last move was sent (if moved)
  uint64_t modal_ms = 0;   // when a message box came up (if modal)
  uint64_t asked_ms = 0;   // when AskTarget was sent (if asked)
  bool seen = false, moved = false, modal = false, asked = false;
  int move_from = -1;      // the selection when the last move was sent
  bool moving = false;     // a move was sent and has not shown yet
  int moves = 0, retries = 0;
  std::string why;         // Failed: what to tell the player
  bool message = false;    // Failed because the game put up a message box after our Accept

  bool Busy() const { return step == Step::Main || step == Step::Dlc || step == Step::Load; }

  void Start(uint64_t now) {
    *this = Walk{};
    step = Step::Main;
    start_ms = since_ms = now;
  }

  // The player or the link stopped it.
  void Cancel(const char* reason) {
    if (Busy()) Fail(reason);
  }

  Cmd Tick(const View& v, uint64_t now) {
    if (!Busy()) return Cmd::None;
    if (step == Step::Load) {
      if (v.loading) {
        step = Step::Done;
        return Cmd::None;
      }
      if (v.modal) {
        message = true;
        return Fail("the game shows a message: answer it in the game (if it says \"Failed to Load Game\", "
                    "press Esc, never Enter)");
      }
      if (v.dlc_sub) return Fail("the game asks how to start Clash in the Clouds: answer in its menu");
      // The DLC screen still sits there, ready, as before the Accept: nothing happened. Once it has
      // gone (its outro, the loading screen) the map can take a while to change: UE3 loads a map
      // on the game thread, and the old one stays the map until the new one is in.
      if (v.dlc && now - since_ms > kLoadWaitMs) return Fail("Clash in the Clouds did not start loading");
      if (now - since_ms > kLoadGiveUpMs) return Fail("Clash in the Clouds did not load");
      return Cmd::None;
    }
    if (v.loading || !v.at_menu) return Fail("the game left the main menu");
    // A message box: nothing is pressed while it is up. Its time does not count for the step.
    if (v.modal) {
      if (!modal) {
        modal = true;
        modal_ms = now;
      }
      if (now - modal_ms > kModalWaitMs) return Fail("a message of the game is open: answer it, then try again");
      return Cmd::None;
    }
    if (modal) {
      since_ms += now - modal_ms;
      modal = false;
      seen = false;  // the screen settles again
    }
    if (step == Step::Main) {
      if (!v.main || v.main_blocked) {
        seen = false;
        if (now - since_ms > kMainWaitMs) return Fail("the game's main menu is not ready (a message or a log-in?)");
        return Cmd::None;
      }
      See(now);
      if (v.main_target == -2) return Fail("the game's main menu has no DLC entry");
      if (v.main_target < 0) {
        if (!asked) {
          asked = true;
          asked_ms = now;
          return Cmd::AskTarget;
        }
        if (now - asked_ms > kTargetWaitMs) return Fail("the DLC entry was not found in the game's main menu");
        return Cmd::None;
      }
      if (v.main_sel < 0) {
        if (now - seen_ms > kTargetWaitMs) return Fail("the main menu's selection could not be read");
        return Cmd::None;
      }
      const Cmd c = Steer(v.main_sel, v.main_target, now, Cmd::MainUp, Cmd::MainDown, Cmd::MainAccept);
      if (c == Cmd::MainAccept) Next(Step::Dlc, now);
      return c;
    }
    // Step::Dlc
    if (v.dlc_sub) return Fail("the game asks how to start Clash in the Clouds: answer in its menu");
    if (!v.dlc) {
      seen = false;
      if (now - since_ms > kDlcWaitMs) return Fail("the game's DLC screen did not open");
      return Cmd::None;
    }
    See(now);
    if (v.dlc_target == -2) return Fail("Clash in the Clouds is not in the game's DLC list (is it installed?)");
    int sel = v.dlc_sel;
    if (sel < 0 && v.dlc_count == 1 && v.dlc_target == 0) sel = 0;  // one entry: nothing to choose
    if (v.dlc_target < 0 || sel < 0) {
      if (now - seen_ms > kTargetWaitMs) return Fail("the game's DLC list could not be read");
      return Cmd::None;
    }
    const Cmd c = Steer(sel, v.dlc_target, now, Cmd::DlcUp, Cmd::DlcDown, Cmd::DlcAccept);
    if (c == Cmd::DlcAccept) Next(Step::Load, now);
    return c;
  }

 private:
  Cmd Fail(const char* reason) {
    step = Step::Failed;
    why = reason;
    return Cmd::None;
  }
  void See(uint64_t now) {
    if (seen) return;
    seen = true;
    seen_ms = stable_ms = now;
  }
  void Next(Step s, uint64_t now) {
    step = s;
    since_ms = now;
    seen_ms = stable_ms = move_ms = asked_ms = modal_ms = 0;
    seen = moved = modal = asked = false;
    move_from = -1;
    moving = false;
    moves = retries = 0;
  }
  // Moves the selection `sel` one entry toward `target` at a time, each move checked; Accept once
  // the selection has stayed on the target (and the screen has been ready) for kSettleMs.
  Cmd Steer(int sel, int target, uint64_t now, Cmd up, Cmd down, Cmd accept) {
    if (moving) {
      if (sel != move_from) {
        moving = false;
        stable_ms = now;
      } else if (now - move_ms >= kNavStuckMs) {
        if (++retries > kMaxRetries) return Fail("the game's menu did not move");
        moving = false;  // sent again below
      } else {
        return Cmd::None;
      }
    }
    if (sel != target) {
      if (moves >= kMaxMoves) return Fail("the game's menu did not reach the entry");
      if (moved && now - move_ms < kNavGapMs) return Cmd::None;
      moving = moved = true;
      move_from = sel;
      move_ms = now;
      ++moves;
      return sel < target ? down : up;
    }
    if (now - stable_ms < kSettleMs) return Cmd::None;
    return accept;
  }
};

// ---- the lobby panel's buttons ---------------------------------------------------------------
// The host's Play: "" when it can be pressed, else what it waits for.
inline std::string PlayBlocked(bool connected, bool hosting, bool menu_up, bool own_ready, bool other_known,
                               bool other_ready, proto::PlaceKind other) {
  if (!connected) return "connect first";
  if (!hosting) return "the host presses Play";
  if (!menu_up) return "go to the game's main menu first";
  if (!other_known) return "waiting for the other player";
  if (other != proto::PlaceKind::Menu) return "the other player is not in the main menu";
  if (!own_ready && !other_ready) return "both players press Ready first";
  if (!own_ready) return "press Ready first";
  if (!other_ready) return "waiting for the other player to press Ready";
  return "";
}
// The joiner's "Go to the host": the host is in Clash in the Clouds already, the joiner at the menu.
inline bool CanGoToHost(bool connected, bool hosting, bool menu_up, proto::PlaceKind other) {
  return connected && !hosting && menu_up && (other == proto::PlaceKind::Hub || other == proto::PlaceKind::Arena);
}

// What the joiner does with the host's Start.
enum class OnStart : uint8_t { Walk, Wait, Ignore };
inline OnStart StartAction(bool follow_on, proto::PlaceKind own, bool menu_up, bool walking) {
  if (!follow_on || walking) return OnStart::Ignore;
  if (own == proto::PlaceKind::Menu && menu_up) return OnStart::Walk;
  if (own == proto::PlaceKind::Menu || own == proto::PlaceKind::Loading || own == proto::PlaceKind::Unknown)
    return OnStart::Wait;  // the start screen, or on the way back to the menu: walk once it is up
  return OnStart::Ignore;  // in Clash in the Clouds (or the campaign) already
}
inline constexpr uint64_t kStartPendingMs = 30000;  // a Start that came too early waits this long

// ---- 2. the armory ready-up -------------------------------------------------------------------
// Between two waves each player is taken to the arena's armory, buys, and uses the armory door
// to start the next wave (docs/recon/arenas_0.11.0.md, part 2e; the same prefab in all four
// arenas). The mod stops that use while the other player is in the same arena and has not used
// theirs yet: the player is "ready" and the other PC is told. Once both are ready each mod fires
// the step the door leads to (the armory prefab's XSeqAct_ToggleReactiveActorUse_3, input 1: fade,
// teleport to the wave's start, the wave; done by hand in the game 2026-12-14, test Check O).
//
// "Ready" is tied to the game's own wave counter at that moment (each game's own), so a ready
// from an earlier wave never counts. A second use of the door, a while after the first, starts
// the wave alone (the game's own door, as without the mod): the way out when the other player
// is away. If the other player's game is already running the next wave, the door is not held.

inline constexpr uint64_t kPressGapMs = 400;  // Use calls this close together are one press (held key, nested)
inline constexpr uint64_t kAgainMs = 1500;    // a new press this long after getting ready starts the wave alone

// The armory door: an XReactiveInterpActor of the prefab DLCA_InterstitialRoom_PFB, placed in an
// arena's armory level, e.g. "DLCA_ZEP_Armory_Game.TheWorld.PersistentLevel.XReactiveInterpActor_0"
// (BW: _8) with archetype "DLCA_Prefabs.DLCA_InterstitialRoom_PFB.DLCA_InterstitialRoom_PFB_Arc0".
// Returns the arena code ("ZEP"), or "" for anything else.
inline std::string ArmoryDoorArena(const std::string& path, const std::string& class_name,
                                   const std::string& archetype) {
  if (class_name != "XReactiveInterpActor" || archetype.find("DLCA_InterstitialRoom_PFB") == std::string::npos)
    return "";
  static constexpr const char* kTail = "_Armory_Game.TheWorld.PersistentLevel.";
  const size_t at = path.find(kTail);
  if (at == std::string::npos || at <= 5 || path.compare(0, 5, "DLCA_") != 0) return "";
  const std::string arena = path.substr(5, at - 5);
  if (arena.empty() || arena.size() > 8 || arena.find('.') != std::string::npos) return "";
  return arena;
}
// The step the door leads to, in that arena's armory level.
inline std::string ArmoryStartPath(const std::string& arena) {
  return "DLCA_" + arena +
         "_Armory_Game.TheWorld.PersistentLevel.Main_Sequence.Prefabs.DLCA_InterstitialRoom_PFB_Seq."
         "XSeqAct_ToggleReactiveActorUse_3";
}
inline constexpr int32_t kArmoryStartInput = 1;

enum class Door : uint8_t {
  Pass,   // not ours to hold: the game's door works as usual
  Ready,  // held: our player is ready now (tell the other PC)
  Wait,   // held: ready already, waiting for the other player (or the start is on its way)
  Alone,  // let through: used again, so the wave starts here without waiting (tell the other PC)
};
inline const char* DoorName(Door d) {
  switch (d) {
    case Door::Ready: return "ready";
    case Door::Wait: return "wait";
    case Door::Alone: return "alone";
    default: return "pass";
  }
}

// Our game's wave counter as the armory needs it.
struct Wave {
  bool known = false;   // read from the controller
  bool active = false;  // bWaveIsActive
  int wave = 0;         // CurrentWaveNumber
  int left = 0;         // NumberOfEnemiesLeft
};
// Running as the wave gate means it (game/gate.h): active WITH enemies left. A cleared wave reads
// "active, 0 left" for a moment before "not active".
inline bool Running(const Wave& w) { return w.known && w.active && w.left > 0; }
// The other player's game already runs a wave ours has not started.
inline bool OtherAhead(const Wave& own, const Wave& other) {
  return own.known && !own.active && Running(other) && other.wave >= own.wave;
}

struct Armory {
  int own = 0;        // our game's wave counter when our player got ready (0 = not ready)
  uint64_t own_ms = 0;
  int other = 0;      // the other player's, as last told (0 = not ready)
  int fired = 0;      // the counter at which we last started the next wave (once per counter)
  uint64_t last_call_ms = 0;
  Door press = Door::Pass;  // what the current press was given

  // GAME THREAD (under the caller's lock): one of our controller's Use functions is about to
  // run, aimed at the armory door. `on`: ready-up applies (connected, the setting, the other
  // player in this arena). `ahead`: OtherAhead().
  Door Use(bool on, const Wave& w, bool ahead, uint64_t now) {
    const bool new_press = !last_call_ms || now - last_call_ms >= kPressGapMs;
    last_call_ms = now;
    if (!new_press) return press;  // the same press: the same answer
    if (!on || !w.known || w.active || w.wave <= 0 || ahead) return press = Door::Pass;
    if (own != w.wave) {
      own = w.wave;
      own_ms = now;
      return press = Door::Ready;
    }
    if (fired == w.wave || other == w.wave) return press = Door::Wait;  // both ready: the start is on its way
    if (now - own_ms < kAgainMs) return press = Door::Wait;
    own = 0;
    fired = w.wave;
    return press = Door::Alone;
  }

  // Every tick (sampler thread). True: start the next wave here now (once per counter).
  bool Tick(bool on, const Wave& w, bool ahead) {
    if (!on || !w.known || w.active || own != w.wave) {
      own = 0;  // the other player left, our wave runs, or the counter moved on (a restart)
      return false;
    }
    if (own <= 0 || fired == own) return false;
    if (other == own || ahead) {
      fired = own;
      return true;
    }
    return false;
  }

  // The other PC said so (WaveReady), or it left the arena / the session ended (0).
  void Other(int wave) { other = wave > 0 ? wave : 0; }
  // A new session or a new place: nobody is ready.
  void Reset() {
    const int f = fired;
    *this = Armory{};
    fired = f;
  }
};

}  // namespace it::game::ready
