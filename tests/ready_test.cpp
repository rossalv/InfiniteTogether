// Tests for game/ready.h (0.12.0): the menu walk behind the lobby's Play, the panel's buttons,
// and the armory ready-up.
#include <cstdint>
#include <cstdio>
#include <string>

#include "game/ready.h"

namespace {
int g_failed = 0;
void Check(bool ok, const char* what, int line) {
  if (ok) return;
  ++g_failed;
  std::printf("FAIL line %d: %s\n", line, what);
}
#define CHECK(x) Check((x), #x, __LINE__)

namespace rd = it::game::ready;
using rd::Cmd;
using rd::Step;
using PK = it::net::proto::PlaceKind;

// The main menu as the game shows it: ready, Single Player selected, the DLC entry third.
rd::View MainUp(int sel, int target = 2) {
  rd::View v;
  v.at_menu = true;
  v.main = true;
  v.main_sel = sel;
  v.main_target = target;
  return v;
}
rd::View DlcUp(int sel, int target = 0, int count = 3) {
  rd::View v;
  v.at_menu = true;
  v.dlc = true;
  v.dlc_sel = sel;
  v.dlc_target = target;
  v.dlc_count = count;
  return v;
}

void TestWalkHappy() {
  rd::Walk w;
  uint64_t t = 1000;
  w.Start(t);
  CHECK(w.Busy() && w.step == Step::Main);
  // The DLC entry is not known yet: asked once, then waited for.
  rd::View v = MainUp(0, -1);
  CHECK(w.Tick(v, t) == Cmd::AskTarget);
  CHECK(w.Tick(v, t + 50) == Cmd::None);
  // The answer: entry 2. Two moves down, each checked.
  v.main_target = 2;
  t += 100;
  CHECK(w.Tick(v, t) == Cmd::MainDown);
  CHECK(w.Tick(v, t + 50) == Cmd::None);  // not shown yet
  v.main_sel = 1;
  t += 100;
  CHECK(w.Tick(v, t) == Cmd::None);  // shown; the next move waits for kNavGapMs
  t += rd::kNavGapMs;
  CHECK(w.Tick(v, t) == Cmd::MainDown);
  v.main_sel = 2;
  t += 60;
  CHECK(w.Tick(v, t) == Cmd::None);  // on the entry: it settles first
  t += rd::kSettleMs - 10;
  CHECK(w.Tick(v, t) == Cmd::None);
  t += 20;
  CHECK(w.Tick(v, t) == Cmd::MainAccept);
  CHECK(w.step == Step::Dlc);
  // The camera travels: neither screen is up for a while.
  rd::View travel;
  travel.at_menu = true;
  t += 3000;
  CHECK(w.Tick(travel, t) == Cmd::None);
  // The DLC screen: Clash in the Clouds selected already. Accept after it settled.
  rd::View d = DlcUp(0, 0);
  t += 100;
  CHECK(w.Tick(d, t) == Cmd::None);
  t += rd::kSettleMs;
  CHECK(w.Tick(d, t) == Cmd::DlcAccept);
  CHECK(w.step == Step::Load && w.Busy());
  t += 1000;
  CHECK(w.Tick(d, t) == Cmd::None);
  rd::View gone;
  gone.loading = true;
  t += 1000;
  CHECK(w.Tick(gone, t) == Cmd::None);
  CHECK(w.step == Step::Done && !w.Busy());
}

void TestWalkMovesUp() {
  rd::Walk w;
  uint64_t t = 0;
  w.Start(t);
  rd::View v = MainUp(5, 2);  // the menu remembered a lower entry
  CHECK(w.Tick(v, t) == Cmd::MainUp);
  v.main_sel = 4;
  t += rd::kNavGapMs;
  CHECK(w.Tick(v, t) == Cmd::MainUp);
  v.main_sel = 3;
  t += rd::kNavGapMs;
  CHECK(w.Tick(v, t) == Cmd::MainUp);
  v.main_sel = 2;
  t += rd::kNavGapMs;
  CHECK(w.Tick(v, t) == Cmd::None);
  t += rd::kSettleMs;
  CHECK(w.Tick(v, t) == Cmd::MainAccept);
  // DLC screen: CitC is entry 1 of 3 and entry 0 is selected.
  rd::View d = DlcUp(0, 1);
  t += 100;
  CHECK(w.Tick(d, t) == Cmd::DlcDown);
  d.dlc_sel = 1;
  t += rd::kNavGapMs;
  CHECK(w.Tick(d, t) == Cmd::None);
  t += rd::kSettleMs;
  CHECK(w.Tick(d, t) == Cmd::DlcAccept);
}

void TestWalkStuckAndFailures() {
  {  // A move that never shows: sent again twice, then the walk gives up.
    rd::Walk w;
    uint64_t t = 0;
    w.Start(t);
    rd::View v = MainUp(0, 2);
    CHECK(w.Tick(v, t) == Cmd::MainDown);
    int downs = 1;
    for (int i = 0; i < 20 && w.Busy(); ++i) {
      t += rd::kNavStuckMs;
      if (w.Tick(v, t) == Cmd::MainDown) ++downs;
    }
    CHECK(w.step == Step::Failed && downs == 1 + rd::kMaxRetries);
    CHECK(w.why.find("did not move") != std::string::npos);
  }
  {  // No main menu at all.
    rd::Walk w;
    w.Start(0);
    rd::View v;
    v.at_menu = true;
    CHECK(w.Tick(v, 100) == Cmd::None);
    CHECK(w.Tick(v, rd::kMainWaitMs + 1) == Cmd::None && w.step == Step::Failed);
  }
  {  // A log-in or promo state of the main menu counts as not ready.
    rd::Walk w;
    w.Start(0);
    rd::View v = MainUp(0, 2);
    v.main_blocked = true;
    CHECK(w.Tick(v, 100) == Cmd::None && w.Busy());
    v.main_blocked = false;
    CHECK(w.Tick(v, 200) == Cmd::MainDown);
  }
  {  // The DLC entry is not in the main menu.
    rd::Walk w;
    w.Start(0);
    CHECK(w.Tick(MainUp(0, -2), 10) == Cmd::None && w.step == Step::Failed);
  }
  {  // The DLC entry's place never comes back.
    rd::Walk w;
    w.Start(0);
    rd::View v = MainUp(0, -1);
    CHECK(w.Tick(v, 0) == Cmd::AskTarget);
    CHECK(w.Tick(v, rd::kTargetWaitMs + 1) == Cmd::None && w.step == Step::Failed);
  }
  {  // The selection cannot be read.
    rd::Walk w;
    w.Start(0);
    rd::View v = MainUp(-1, 2);
    CHECK(w.Tick(v, 0) == Cmd::None && w.Busy());
    CHECK(w.Tick(v, rd::kTargetWaitMs + 1) == Cmd::None && w.step == Step::Failed);
  }
  {  // The game leaves the menu before our last Accept: that is not ours.
    rd::Walk w;
    w.Start(0);
    rd::View v;
    v.loading = true;
    CHECK(w.Tick(v, 10) == Cmd::None && w.step == Step::Failed);
  }
  {  // Too many moves (an entry that is never reached).
    rd::Walk w;
    uint64_t t = 0;
    w.Start(t);
    rd::View v = MainUp(0, 40);
    int sent = 0;
    for (int i = 0; i < 100 && w.Busy(); ++i) {
      if (w.Tick(v, t) == Cmd::MainDown) {
        ++sent;
        ++v.main_sel;
      }
      t += rd::kNavGapMs;
    }
    CHECK(w.step == Step::Failed && sent == rd::kMaxMoves);
  }
}

void TestWalkDlc() {
  // DLC screen never opens.
  {
    rd::Walk w;
    uint64_t t = 0;
    w.Start(t);
    rd::View v = MainUp(2, 2);
    t += rd::kSettleMs;
    CHECK(w.Tick(v, t) == Cmd::None);  // seen at t: settles from now
    t += rd::kSettleMs;
    CHECK(w.Tick(v, t) == Cmd::MainAccept);
    rd::View none;
    none.at_menu = true;
    CHECK(w.Tick(none, t + rd::kDlcWaitMs - 1) == Cmd::None && w.Busy());
    CHECK(w.Tick(none, t + rd::kDlcWaitMs + 1) == Cmd::None && w.step == Step::Failed);
  }
  // Clash in the Clouds is not listed.
  {
    rd::Walk w;
    w.Start(0);
    CHECK(w.Tick(MainUp(2, 2), 0) == Cmd::None);
    CHECK(w.Tick(MainUp(2, 2), rd::kSettleMs) == Cmd::MainAccept);
    CHECK(w.Tick(DlcUp(0, -2), 1000) == Cmd::None && w.step == Step::Failed);
    CHECK(w.why.find("installed") != std::string::npos);
  }
  // One entry and no readable selection: it is the one.
  {
    rd::Walk w;
    w.Start(0);
    CHECK(w.Tick(MainUp(2, 2), 0) == Cmd::None);
    CHECK(w.Tick(MainUp(2, 2), rd::kSettleMs) == Cmd::MainAccept);
    rd::View d = DlcUp(-1, 0, 1);
    CHECK(w.Tick(d, 1000) == Cmd::None);
    CHECK(w.Tick(d, 1000 + rd::kSettleMs) == Cmd::DlcAccept);
  }
  // Several entries and no readable selection: given up.
  {
    rd::Walk w;
    w.Start(0);
    CHECK(w.Tick(MainUp(2, 2), 0) == Cmd::None);
    CHECK(w.Tick(MainUp(2, 2), rd::kSettleMs) == Cmd::MainAccept);
    rd::View d = DlcUp(-1, 0, 3);
    CHECK(w.Tick(d, 1000) == Cmd::None && w.Busy());
    CHECK(w.Tick(d, 1000 + rd::kTargetWaitMs + 1) == Cmd::None && w.step == Step::Failed);
  }
}

void TestWalkMessages() {
  // A message box before the last Accept: nothing is pressed, and the time it was up does not count.
  {
    rd::Walk w;
    uint64_t t = 0;
    w.Start(t);
    rd::View v = MainUp(1, 2);
    v.modal = true;
    for (int i = 0; i < 40; ++i) {
      CHECK(w.Tick(v, t) == Cmd::None);
      t += 100;  // 4 s with the box up
    }
    CHECK(w.Busy());
    v.modal = false;
    CHECK(w.Tick(v, t) == Cmd::MainDown);
  }
  // ... but not forever.
  {
    rd::Walk w;
    w.Start(0);
    rd::View v = MainUp(1, 2);
    v.modal = true;
    CHECK(w.Tick(v, 0) == Cmd::None);
    CHECK(w.Tick(v, rd::kModalWaitMs + 1) == Cmd::None && w.step == Step::Failed && !w.message);
  }
  // A box after the last Accept (the save trap's "Failed to Load Game"): the walk stops, never presses.
  {
    rd::Walk w;
    w.Start(0);
    CHECK(w.Tick(MainUp(2, 2), 0) == Cmd::None);
    CHECK(w.Tick(MainUp(2, 2), rd::kSettleMs) == Cmd::MainAccept);
    CHECK(w.Tick(DlcUp(0, 0), 1000) == Cmd::None);
    CHECK(w.Tick(DlcUp(0, 0), 1000 + rd::kSettleMs) == Cmd::DlcAccept);
    rd::View box = DlcUp(0, 0);
    box.modal = true;
    CHECK(w.Tick(box, 2000) == Cmd::None && w.step == Step::Failed && w.message);
    CHECK(w.why.find("never Enter") != std::string::npos);
    CHECK(w.Tick(box, 2100) == Cmd::None);  // and stays stopped
  }
  // The DLC screen asks something of its own (new game / load / difficulty).
  {
    rd::Walk w;
    w.Start(0);
    CHECK(w.Tick(MainUp(2, 2), 0) == Cmd::None);
    CHECK(w.Tick(MainUp(2, 2), rd::kSettleMs) == Cmd::MainAccept);
    CHECK(w.Tick(DlcUp(0, 0), 1000) == Cmd::None);
    CHECK(w.Tick(DlcUp(0, 0), 1000 + rd::kSettleMs) == Cmd::DlcAccept);
    rd::View sub = DlcUp(0, 0);
    sub.dlc_sub = true;
    CHECK(w.Tick(sub, 2000) == Cmd::None && w.step == Step::Failed && !w.message);
  }
  // No load within kLoadWaitMs.
  {
    rd::Walk w;
    w.Start(0);
    CHECK(w.Tick(MainUp(2, 2), 0) == Cmd::None);
    CHECK(w.Tick(MainUp(2, 2), rd::kSettleMs) == Cmd::MainAccept);
    CHECK(w.Tick(DlcUp(0, 0), 1000) == Cmd::None);
    CHECK(w.Tick(DlcUp(0, 0), 1000 + rd::kSettleMs) == Cmd::DlcAccept);
    CHECK(w.Tick(DlcUp(0, 0), 1000 + rd::kSettleMs + rd::kLoadWaitMs + 1) == Cmd::None && w.step == Step::Failed);
  }
  // The DLC screen went (the load began) but the map has not changed yet: a load that blocks the
  // game is waited for up to kLoadGiveUpMs, and the map change still counts as done.
  {
    rd::Walk w;
    w.Start(0);
    CHECK(w.Tick(MainUp(2, 2), 0) == Cmd::None);
    CHECK(w.Tick(MainUp(2, 2), rd::kSettleMs) == Cmd::MainAccept);
    CHECK(w.Tick(DlcUp(0, 0), 1000) == Cmd::None);
    const uint64_t accept = 1000 + rd::kSettleMs;
    CHECK(w.Tick(DlcUp(0, 0), accept) == Cmd::DlcAccept);
    rd::View gone;
    gone.at_menu = true;  // still the menu level, no screen of ours on the stack
    CHECK(w.Tick(gone, accept + rd::kLoadWaitMs + 1) == Cmd::None && w.step == Step::Load);
    CHECK(w.Tick(gone, accept + rd::kLoadGiveUpMs - 1) == Cmd::None && w.step == Step::Load);
    rd::View loading;
    loading.loading = true;
    CHECK(w.Tick(loading, accept + rd::kLoadGiveUpMs - 1) == Cmd::None && w.step == Step::Done);
    rd::Walk w2;
    w2.Start(0);
    CHECK(w2.Tick(MainUp(2, 2), 0) == Cmd::None);
    CHECK(w2.Tick(MainUp(2, 2), rd::kSettleMs) == Cmd::MainAccept);
    CHECK(w2.Tick(DlcUp(0, 0), 1000) == Cmd::None);
    CHECK(w2.Tick(DlcUp(0, 0), accept) == Cmd::DlcAccept);
    CHECK(w2.Tick(gone, accept + rd::kLoadGiveUpMs + 1) == Cmd::None && w2.step == Step::Failed);
  }
  // Cancel.
  {
    rd::Walk w;
    w.Start(0);
    w.Cancel("the link dropped");
    CHECK(w.step == Step::Failed && w.why == "the link dropped");
    rd::Walk idle;
    idle.Cancel("x");
    CHECK(idle.step == Step::Idle);
  }
}

// The main menu's state flipping XMMS_Promo <-> XMMS_Ready every frame (a second copy whose 2K
// badge says ACCOUNT OFFLINE, Ross's PC 2026-12-15).
void TestBusyHold() {
  {
    rd::BusyHold b;
    uint64_t t = 0;
    for (int i = 0; i < 200; ++i, t += 50) CHECK(!b.Update(i % 2 == 0, t));
    CHECK(b.flips == 100);
  }
  {  // a state that holds counts once it has held kBusyHoldMs (also from time 0)
    rd::BusyHold h;
    CHECK(!h.Update(true, 0));
    CHECK(!h.Update(true, rd::kBusyHoldMs - 1));
    CHECK(h.Update(true, rd::kBusyHoldMs));
    CHECK(h.Update(true, rd::kBusyHoldMs + 5000));
    CHECK(!h.Update(false, rd::kBusyHoldMs + 5050) && h.flips == 0);
    CHECK(!h.Update(true, 20000));  // a new spell starts over
    CHECK(h.Update(true, 20000 + rd::kBusyHoldMs));
  }
  // The walk on the flipping menu: with BusyHold it settles and accepts at once ...
  {
    rd::Walk w;
    rd::BusyHold busy;
    w.Start(0);
    int sel = 0;
    uint64_t accept_at = 0;
    for (uint64_t t = 0; t < 10000 && !accept_at; t += 50) {
      rd::View v = MainUp(sel, 2);
      v.main_blocked = busy.Update((t / 50) % 2 == 0, t);
      const Cmd c = w.Tick(v, t);
      if (c == Cmd::MainDown) ++sel;
      if (c == Cmd::MainAccept) accept_at = t;
    }
    CHECK(accept_at > 0 && accept_at < 1500);
    CHECK(w.step == Step::Dlc);
  }
  // ... while the state taken as it is never lets it settle (0.12.0 as first built).
  {
    rd::Walk w;
    w.Start(0);
    int sel = 0;
    bool accepted = false;
    for (uint64_t t = 0; t < 9000 && w.Busy() && !accepted; t += 50) {
      rd::View v = MainUp(sel, 2);
      v.main_blocked = (t / 50) % 2 == 0;
      const Cmd c = w.Tick(v, t);
      if (c == Cmd::MainDown) ++sel;
      accepted = c == Cmd::MainAccept;
    }
    CHECK(!accepted && sel == 2);
  }
}

void TestPanel() {
  CHECK(rd::PlayBlocked(true, true, true, true, true, true, PK::Menu).empty());
  CHECK(!rd::PlayBlocked(false, true, true, true, true, true, PK::Menu).empty());
  CHECK(!rd::PlayBlocked(true, false, true, true, true, true, PK::Menu).empty());
  CHECK(!rd::PlayBlocked(true, true, false, true, true, true, PK::Menu).empty());
  CHECK(!rd::PlayBlocked(true, true, true, true, false, false, PK::Menu).empty());
  CHECK(!rd::PlayBlocked(true, true, true, true, true, true, PK::Hub).empty());
  CHECK(rd::PlayBlocked(true, true, true, false, true, false, PK::Menu) == "both players press Ready first");
  CHECK(rd::PlayBlocked(true, true, true, false, true, true, PK::Menu) == "press Ready first");
  CHECK(rd::PlayBlocked(true, true, true, true, true, false, PK::Menu) ==
        "waiting for the other player to press Ready");
  CHECK(rd::CanGoToHost(true, false, true, PK::Hub));
  CHECK(rd::CanGoToHost(true, false, true, PK::Arena));
  CHECK(!rd::CanGoToHost(true, true, true, PK::Hub));
  CHECK(!rd::CanGoToHost(true, false, false, PK::Hub));
  CHECK(!rd::CanGoToHost(true, false, true, PK::Menu));
  CHECK(!rd::CanGoToHost(false, false, true, PK::Hub));
  CHECK(rd::StartAction(true, PK::Menu, true, false) == rd::OnStart::Walk);
  CHECK(rd::StartAction(true, PK::Menu, false, false) == rd::OnStart::Wait);
  CHECK(rd::StartAction(true, PK::Loading, false, false) == rd::OnStart::Wait);
  CHECK(rd::StartAction(true, PK::Hub, false, false) == rd::OnStart::Ignore);
  CHECK(rd::StartAction(false, PK::Menu, true, false) == rd::OnStart::Ignore);
  CHECK(rd::StartAction(true, PK::Menu, true, true) == rd::OnStart::Ignore);
}

void TestDoor() {
  const std::string arc = "DLCA_Prefabs.DLCA_InterstitialRoom_PFB.DLCA_InterstitialRoom_PFB_Arc0";
  CHECK(rd::ArmoryDoorArena("DLCA_ZEP_Armory_Game.TheWorld.PersistentLevel.XReactiveInterpActor_0",
                            "XReactiveInterpActor", arc) == "ZEP");
  CHECK(rd::ArmoryDoorArena("DLCA_BW_Armory_Game.TheWorld.PersistentLevel.XReactiveInterpActor_8",
                            "XReactiveInterpActor", arc) == "BW");
  CHECK(rd::ArmoryDoorArena("DLCA_ZEP_Armory_Game.TheWorld.PersistentLevel.XReactiveStaticMeshActor_0",
                            "XReactiveStaticMeshActor", "DLCA_Prefabs.Something") == "");  // the leave button
  CHECK(rd::ArmoryDoorArena("DLCA_ZEP_Transition.TheWorld.PersistentLevel.XReactiveInterpActor_0",
                            "XReactiveInterpActor", arc) == "");
  CHECK(rd::ArmoryDoorArena("DLCA_ZEP_Armory_Game.TheWorld.PersistentLevel.XReactiveInterpActor_3",
                            "XReactiveInterpActor", "DLCA_Prefabs.OtherThing") == "");
  CHECK(rd::ArmoryStartPath("TWN") ==
        "DLCA_TWN_Armory_Game.TheWorld.PersistentLevel.Main_Sequence.Prefabs.DLCA_InterstitialRoom_PFB_Seq."
        "XSeqAct_ToggleReactiveActorUse_3");
}

rd::Wave Armory(int wave) {  // in the armory after wave `wave`: not active, nothing left
  rd::Wave w;
  w.known = true;
  w.wave = wave;
  return w;
}
rd::Wave Fighting(int wave, int left) {
  rd::Wave w;
  w.known = true;
  w.active = true;
  w.wave = wave;
  w.left = left;
  return w;
}

void TestArmory() {
  // Both use the door: whoever is second makes both start.
  {
    rd::Armory a;
    uint64_t t = 1000;
    CHECK(a.Use(true, Armory(2), false, t) == rd::Door::Ready && a.own == 2);
    CHECK(a.Use(true, Armory(2), false, t + 50) == rd::Door::Ready);   // same press: same answer
    CHECK(a.Use(true, Armory(2), false, t + 300) == rd::Door::Ready);  // held key
    CHECK(!a.Tick(true, Armory(2), false));  // waiting
    t += 1000;
    CHECK(a.Use(true, Armory(2), false, t) == rd::Door::Wait);  // a new press too soon: still waiting
    a.Other(2);
    CHECK(a.Tick(true, Armory(2), false));   // both ready: start
    CHECK(!a.Tick(true, Armory(2), false));  // once
    t += 5000;
    CHECK(a.Use(true, Armory(2), false, t) == rd::Door::Wait);  // the start is on its way
    // The wave runs: nobody is ready any more.
    CHECK(!a.Tick(true, Fighting(3, 5), false) && a.own == 0);
  }
  // The other player was ready first: our press starts it.
  {
    rd::Armory a;
    a.Other(4);
    CHECK(a.Use(true, Armory(4), false, 100) == rd::Door::Ready);
    CHECK(a.Tick(true, Armory(4), false));
  }
  // An old ready of the other player does not count.
  {
    rd::Armory a;
    a.Other(3);
    CHECK(a.Use(true, Armory(4), false, 100) == rd::Door::Ready);
    CHECK(!a.Tick(true, Armory(4), false));
  }
  // Used again a while later: alone.
  {
    rd::Armory a;
    CHECK(a.Use(true, Armory(1), false, 100) == rd::Door::Ready);
    CHECK(a.Use(true, Armory(1), false, 100 + rd::kAgainMs + rd::kPressGapMs) == rd::Door::Alone);
    CHECK(a.own == 0 && a.fired == 1);
    CHECK(a.Use(true, Armory(1), false, 100 + rd::kAgainMs + rd::kPressGapMs + 50) == rd::Door::Alone);  // same press
    a.Other(1);
    CHECK(!a.Tick(true, Armory(1), false));  // started alone already: nothing more
  }
  // Not ours to hold: off, no counter, a wave running, or the other player ahead.
  {
    rd::Armory a;
    CHECK(a.Use(false, Armory(2), false, 100) == rd::Door::Pass);
    rd::Wave unknown;
    CHECK(a.Use(true, unknown, false, 1000) == rd::Door::Pass);
    CHECK(a.Use(true, Fighting(2, 3), false, 2000) == rd::Door::Pass);
    CHECK(a.Use(true, Armory(2), true, 3000) == rd::Door::Pass);
    CHECK(a.own == 0);
  }
  // Ready, then the other player's game starts the next wave (their mod is off, or they went alone).
  {
    rd::Armory a;
    CHECK(a.Use(true, Armory(5), false, 100) == rd::Door::Ready);
    CHECK(!a.Tick(true, Armory(5), false));
    CHECK(a.Tick(true, Armory(5), true));
  }
  // The other player leaves (or the link drops): our ready ends.
  {
    rd::Armory a;
    CHECK(a.Use(true, Armory(5), false, 100) == rd::Door::Ready);
    CHECK(!a.Tick(false, Armory(5), false) && a.own == 0);
  }
  // A restart: the counter goes back, the old ready does not hold.
  {
    rd::Armory a;
    CHECK(a.Use(true, Armory(5), false, 100) == rd::Door::Ready);
    CHECK(!a.Tick(true, Armory(1), false) && a.own == 0);
  }
  // Reset keeps what was started (no second start for the same counter).
  {
    rd::Armory a;
    a.Other(2);
    CHECK(a.Use(true, Armory(2), false, 100) == rd::Door::Ready);
    CHECK(a.Tick(true, Armory(2), false));
    a.Reset();
    CHECK(a.own == 0 && a.other == 0 && a.fired == 2);
  }
  // Running / OtherAhead.
  CHECK(!rd::Running(Fighting(3, 0)));  // a cleared wave still says active for a moment
  CHECK(rd::Running(Fighting(3, 4)));
  CHECK(rd::OtherAhead(Armory(2), Fighting(3, 6)));
  CHECK(rd::OtherAhead(Armory(3), Fighting(3, 6)));  // if the armory already shows the next number
  CHECK(!rd::OtherAhead(Armory(2), Fighting(2, 0)));
  CHECK(!rd::OtherAhead(Fighting(3, 2), Fighting(3, 6)));
  CHECK(!rd::OtherAhead(Armory(4), Fighting(3, 6)));
}

}  // namespace

int main() {
  TestWalkHappy();
  TestWalkMovesUp();
  TestWalkStuckAndFailures();
  TestWalkDlc();
  TestWalkMessages();
  TestBusyHold();
  TestPanel();
  TestDoor();
  TestArmory();
  if (g_failed) {
    std::printf("%d check(s) failed\n", g_failed);
    return 1;
  }
  std::printf("ready_test: all checks passed\n");
  return 0;
}
