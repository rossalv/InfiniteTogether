// Tests for game/lobby.h (where a player is, the paintings as learned, following the host).
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "game/lobby.h"

namespace {
int g_failed = 0;
void Check(bool ok, const char* what, int line) {
  if (ok) return;
  ++g_failed;
  std::printf("FAIL line %d: %s\n", line, what);
}
#define CHECK(x) Check((x), #x, __LINE__)

namespace lb = it::game::lobby;
using PK = it::net::proto::PlaceKind;

// The level packages loaded in the hub (object list of 2026-12-12).
const std::vector<std::string> kHub = {
    "DLCA_HUB_P", "DLCA_Master_P", "DLCA_Hub_LutLab_Liz", "DLCA_Achievements", "DLCA_Hub_LutLab_Game",
    "DLCA_EMP_LutLab_Sound", "DLCA_HUB_LutLab_Geo", "DLCA_Hub_Liz", "DLCA_Office_Geo", "DLCA_Museum_Geo",
    "DLCA_Hub_SoundProp", "DLCA_Hub_Sound", "DLCA_ZEP_Transition", "DLCA_EMP_Transition", "DLCA_TWN_Transition",
    "DLCA_BW_Transition", "DLCA_HUB_Gallery_Game", "DLCA_Hub_Kyn", "DLCA_Hub_Game", "DLCA_CashAwards",
    "Elizabeth_Base", "AIVO"};
const std::vector<std::string> kZeal = {"DLCA_Master_P", "DLCA_ZEP_Game", "DLCA_ZEP_Tear_Ext", "DLCA_ZEP_Geo",
                                        "DLCA_Achievements", "DLCA_CashAwards", "Elizabeth_Base"};

lb::Painting Zeal() {
  lb::Painting p;
  p.arena = "ZEP";
  p.target = "DLCA_HUB_Gallery_Game.TheWorld.PersistentLevel.XReactiveInterpActor_12";
  p.spot = {0, {49790.f, -16721.f, 5380.f}, -120, 32768};
  return p;
}
lb::Where At(PK k, const char* arena = "") { return lb::Where{k, arena}; }
}  // namespace

int main() {
  // A use target is learned as an arena's painting only from that arena's transition level.
  CHECK(lb::IsTransitionOf("DLCA_ZEP_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_3", "ZEP"));
  CHECK(lb::IsTransitionOf("dlca_bw_transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_0", "BW"));
  CHECK(!lb::IsTransitionOf("DLCA_ZEP_Transition.TheWorld.PersistentLevel.XReactiveStaticMeshActor_3", "EMP"));
  CHECK(!lb::IsTransitionOf("DLCA_HUB_Game.TheWorld.PersistentLevel.XVendingMachine_2", "ZEP"));
  CHECK(!lb::IsTransitionOf("DLCA_ZEP", "ZEP"));
  CHECK(!lb::IsTransitionOf("DLCA_ZEP_Transition.X", ""));
  CHECK(lb::ArenaOfLevel("DLCA_ZEP_Game") == "ZEP");
  CHECK(lb::ArenaOfLevel("DLCA_BW_Game") == "BW");
  CHECK(lb::ArenaOfLevel("dlca_emp_game") == "EMP");
  CHECK(lb::ArenaOfLevel("DLCA_Hub_Game").empty());
  CHECK(lb::ArenaOfLevel("DLCA_HUB_Gallery_Game").empty());
  CHECK(lb::ArenaOfLevel("DLCA_Hub_LutLab_Game").empty());
  CHECK(lb::ArenaOfLevel("DLCA_ZEP_Transition").empty());
  CHECK(lb::ArenaOfLevel("DLCA_ZEP_Tear_Ext").empty());
  CHECK(lb::ArenaOfLevel("DLCA__Game").empty() && lb::ArenaOfLevel("").empty() && lb::ArenaOfLevel("S_Game").empty());
  // 0.11.0: an arena's own map counts too (four known arenas only), in any letter case.
  CHECK(lb::ArenaOfLevel("DLCA_Zep_p") == "ZEP" && lb::ArenaOfLevel("DLCA_BW_P") == "BW" &&
        lb::ArenaOfLevel("DLCA_Emp_p") == "EMP" && lb::ArenaOfLevel("DLCA_TWN_P") == "TWN");
  CHECK(lb::ArenaOfLevel("DLCA_HUB_P").empty() && lb::ArenaOfLevel("DLCA_Master_P").empty() &&
        lb::ArenaOfLevel("DLCA_RESET_LEVEL_P").empty() && lb::ArenaOfLevel("DLCA_XYZ_P").empty() &&
        lb::ArenaOfLevel("DLCA__P").empty());
  CHECK(lb::ArenaOfLevel("DLCA_TWN_Game") == "TWN");
  CHECK(lb::ArenaOfLevel("DLCA_BW_Game2").empty() && lb::ArenaOfLevel("DLCA_EMP_GameB").empty() &&
        lb::ArenaOfLevel("DLCA_BW_Armory_Game").empty());
  // The arena table.
  CHECK(lb::FindArena("bw") && lb::FindArena("bw")->price == 250 && lb::FindArena("TWN")->price == 500 &&
        lb::FindArena("EMP")->price == 1000 && lb::FindArena("ZEP")->price == 0 && !lb::FindArena("HUB"));
  CHECK(lb::ArenaLabel("EMP") == "Emporia Arcade (EMP)" && lb::ArenaLabel("XYZ") == "XYZ");
  CHECK(std::string(lb::FindArena("ZEP")->unlock).empty() && !std::string(lb::FindArena("BW")->unlock).empty());
  {  // The table's guesses: the Zeal's is the spot measured in game (2026-12-11).
    const lb::Painting z = lb::GuessPainting(*lb::FindArena("ZEP"));
    CHECK(z.guessed && z.arena == "ZEP" && z.target == lb::FindArena("ZEP")->go && z.spot.section == 0);
    CHECK(z.spot.loc[0] > 49789.f && z.spot.loc[0] < 49791.f && z.spot.loc[1] > -16722.f && z.spot.loc[1] < -16720.f &&
          z.spot.loc[2] > 5379.f && z.spot.loc[2] < 5381.f && z.spot.yaw == 32768 && z.spot.pitch == 0);
    for (const lb::ArenaInfo& a : lb::kArenas) {
      const lb::Painting g = lb::GuessPainting(a);
      CHECK(g.spot.loc[0] > a.button[0] && g.spot.loc[2] < a.button[2] && g.target == a.go);
    }
    // A guess only fills a gap; a used spot replaces a guess and is worth saving; a new spot for
    // the same button is worth saving too.
    lb::Paintings k;
    CHECK(k.Learn(z) && k.list.size() == 1 && k.ByArena("ZEP")->guessed);
    CHECK(!k.Learn(z));
    lb::Painting used = z;
    used.guessed = false;
    used.spot.pitch = -120;
    CHECK(k.Learn(used) && !k.ByArena("ZEP")->guessed && k.list.size() == 1);
    CHECK(!k.Learn(z) && !k.ByArena("ZEP")->guessed);  // a guess never replaces a used spot
    CHECK(!k.Learn(used));
    used.spot.loc[0] += 40.f;
    CHECK(k.Learn(used) && k.ByArena("ZEP")->spot.loc[0] > 49820.f);
    lb::Spot a{}, b{};
    a.loc[0] = 1.f;
    b.loc[0] = 1.5f;
    b.yaw = 100;
    CHECK(lb::SameSpot(a, b));
    b.yaw = 200;
    CHECK(!lb::SameSpot(a, b));
  }
  {  // A locked arena: what the joiner is told.
    CHECK(lb::LockedNotice("EMP") == "The host went to Emporia Arcade (EMP). It is still locked in your game: unlock "
                                     "it at its painting in the hub ($1000), then the mod takes you there");
    CHECK(lb::LockedNotice("ZEP").find("starter items") != std::string::npos);
    CHECK(lb::Label(At(PK::Arena, "TWN"), 2, 15) == "in Raven's Dome (TWN), wave 2 of 15" &&
          lb::Label(At(PK::Hub)) == "in the hub");
  }

  CHECK(lb::Classify(false, "", {}).kind == PK::Loading);
  CHECK(lb::Classify(true, "XEntry_P", {}).kind == PK::Menu);
  CHECK(lb::Classify(true, "DLCA_Master_P", kHub).kind == PK::Hub);
  CHECK(lb::Classify(true, "DLCA_Master_P", kZeal) == At(PK::Arena, "ZEP"));
  CHECK(lb::Classify(true, "DLCA_Master_P", {"DLCA_Master_P"}).kind == PK::Loading);  // nothing streamed in yet
  {  // Hub and arena both loaded (the moment of the change): the arena counts.
    auto both = kHub;
    both.push_back("DLCA_BW_Game");
    CHECK(lb::Classify(true, "DLCA_Master_P", both) == At(PK::Arena, "BW"));
    both.push_back("DLCA_ZEP_Game");  // two arenas at once: not a place
    CHECK(lb::Classify(true, "DLCA_Master_P", both).kind == PK::Loading);
  }
  CHECK(lb::Classify(true, "S_Lighthouse_P", kHub).kind == PK::Unknown);  // the campaign
  {
    // 0.11.0: the other three arenas, as their maps stream in (docs/recon/arenas_0.11.0.md).
    // EMP and TWN stream their game level in later: the map alone already says which arena.
    CHECK(lb::Classify(true, "DLCA_Master_P", {"DLCA_Master_P", "DLCA_Emp_p", "DLCA_EMP_Transition",
                                               "DLCA_Critical"}) == At(PK::Arena, "EMP"));
    CHECK(lb::Classify(true, "DLCA_Master_P", {"DLCA_Master_P", "DLCA_EMP_P", "DLCA_EMP_Game", "DLCA_EMP_GameB",
                                               "DLCA_EMP_Transition"}) == At(PK::Arena, "EMP"));
    CHECK(lb::Classify(true, "DLCA_Master_P", {"DLCA_Master_P", "DLCA_Twn_p", "DLCA_TWN_Game",
                                               "DLCA_TWN_Geo_Rooftops"}) == At(PK::Arena, "TWN"));
    CHECK(lb::Classify(true, "DLCA_Master_P", {"DLCA_Master_P", "DLCA_Bw_p", "DLCA_BW_Game", "DLCA_BW_Game2",
                                               "DLCA_BW_Armory_Game"}) == At(PK::Arena, "BW"));
    // The restart hop between two tries of an arena: loading.
    CHECK(lb::Classify(true, "DLCA_Master_P", {"DLCA_Master_P", "DLCA_RESET_LEVEL_P", "Elizabeth_Base"}).kind ==
          PK::Loading);
    // The hub has all four Transition levels loaded: still the hub.
    CHECK(lb::Classify(true, "DLCA_Master_P", kHub).kind == PK::Hub);
  }
  CHECK(lb::Describe(At(PK::Arena, "ZEP"), 3, 15) == "in arena ZEP, wave 3 of 15");
  CHECK(lb::Describe(At(PK::Hub)) == "in the hub" && lb::Describe(At(PK::Menu)) == "in the main menu");

  {  // Learning the paintings.
    lb::Paintings k;
    CHECK(k.Learn(Zeal()) && k.list.size() == 1);
    CHECK(!k.Learn(Zeal()));  // nothing new
    CHECK(k.ByArena("ZEP") && k.ByArena("ZEP")->target == Zeal().target && !k.ByArena("BW"));
    CHECK(k.ByTarget(Zeal().target) && !k.ByTarget("") && !k.ByTarget("X"));
    lb::Painting bw = Zeal();
    bw.arena = "BW";
    bw.target = "DLCA_HUB_Gallery_Game.TheWorld.PersistentLevel.XReactiveInterpActor_13";
    CHECK(k.Learn(bw) && k.list.size() == 2);
    // The same arena through another actor replaces the old entry; a target that now leads
    // elsewhere drops its stale entry.
    lb::Painting z2 = Zeal();
    z2.target = "DLCA_HUB_Gallery_Game.TheWorld.PersistentLevel.XReactiveInterpActor_99";
    CHECK(k.Learn(z2) && k.list.size() == 2 && k.ByArena("ZEP")->target == z2.target);
    lb::Painting moved = bw;
    moved.arena = "EMP";
    CHECK(k.Learn(moved) && k.list.size() == 2 && !k.ByArena("BW") && k.ByArena("EMP"));
    lb::Painting none;
    CHECK(!k.Learn(none));
    // The ini form round-trips.
    lb::Painting back;
    CHECK(lb::FromIni("ZEP", lb::ToIni(Zeal()), back) && back.arena == "ZEP" && back.target == Zeal().target &&
          back.spot.section == 0 && back.spot.loc[0] == 49790.f && back.spot.loc[2] == 5380.f &&
          back.spot.pitch == -120 && back.spot.yaw == 32768);
    CHECK(!lb::FromIni("ZEP", "", back) && !lb::FromIni("ZEP", "no bars", back) && !lb::FromIni("", "a|0|1|2|3|4|5", back));
    CHECK(!lb::FromIni("ZEP", "a|0|1|2", back) && !lb::FromIni("ZEP", "a b|0|1|2|3|4|5", back) &&
          !lb::FromIni("ZEP", "a|999|1|2|3|4|5", back));
  }

  {  // The joiner may not lead.
    lb::Paintings k;
    k.Learn(Zeal());
    std::string arena;
    CHECK(lb::BlockUse(true, true, k, Zeal().target, At(PK::Hub), &arena) && arena == "ZEP");
    CHECK(lb::BlockUse(true, true, k, Zeal().target, At(PK::Arena, "BW")));   // the host is elsewhere
    CHECK(!lb::BlockUse(true, true, k, Zeal().target, At(PK::Arena, "ZEP"))); // the host is there: go
    CHECK(!lb::BlockUse(true, true, k, "Some.Vending.Machine", At(PK::Hub)));
    CHECK(!lb::BlockUse(false, true, k, Zeal().target, At(PK::Hub)));  // switched off
    CHECK(!lb::BlockUse(true, false, k, Zeal().target, At(PK::Hub)));  // the host, or not connected
  }

  {  // Following the host: move, wait for the painting to be in reach, hold Use, arrive.
    lb::Follow f;
    CHECK(f.Start(Zeal(), At(PK::Hub), 1000) == lb::Cmd::Move && f.Busy() && f.step == lb::Step::Aim);
    CHECK(f.Tick(At(PK::Hub), "", 1100) == lb::Cmd::None);
    CHECK(f.Tick(At(PK::Hub), "Other.Thing", 1200) == lb::Cmd::None);
    CHECK(f.Tick(At(PK::Hub), Zeal().target, 1300) == lb::Cmd::Press && f.step == lb::Step::Hold);
    CHECK(f.Tick(At(PK::Hub), Zeal().target, 1300 + lb::kHoldMs - 1) == lb::Cmd::None);
    CHECK(f.Tick(At(PK::Loading), "", 1300 + lb::kHoldMs) == lb::Cmd::Release && f.step == lb::Step::Arrive);
    CHECK(f.Tick(At(PK::Loading), "", 20000) == lb::Cmd::None && f.Busy());
    CHECK(f.Tick(At(PK::Arena, "ZEP"), "", 25000) == lb::Cmd::None && f.step == lb::Step::Done && !f.Busy());
    CHECK(f.Tick(At(PK::Arena, "ZEP"), "", 26000) == lb::Cmd::None);
  }
  {  // The arena shows up while Use is still held: let go, done.
    lb::Follow f;
    f.Start(Zeal(), At(PK::Hub), 0);
    CHECK(f.Tick(At(PK::Hub), Zeal().target, 100) == lb::Cmd::Press);
    CHECK(f.Tick(At(PK::Arena, "ZEP"), "", 900) == lb::Cmd::Release && f.step == lb::Step::Done);
  }
  {  // The painting never comes into reach: one more move, then give up with a reason.
    lb::Follow f;
    f.Start(Zeal(), At(PK::Hub), 0);
    CHECK(f.Tick(At(PK::Hub), "", lb::kAimMs) == lb::Cmd::Move && f.Busy());
    CHECK(f.Tick(At(PK::Hub), "", lb::kAimMs + 100) == lb::Cmd::None);
    CHECK(f.Tick(At(PK::Hub), "", 2 * lb::kAimMs) == lb::Cmd::None && f.step == lb::Step::Failed && !f.why.empty());
  }
  {  // Starts that cannot work, and the ways out.
    lb::Follow f;
    CHECK(f.Start(Zeal(), At(PK::Arena, "ZEP"), 0) == lb::Cmd::None && f.step == lb::Step::Done && f.why.empty());
    CHECK(f.Start(Zeal(), At(PK::Menu), 0) == lb::Cmd::None && f.step == lb::Step::Failed && !f.why.empty());
    CHECK(f.Start(Zeal(), At(PK::Arena, "BW"), 0) == lb::Cmd::None && f.step == lb::Step::Failed);
    lb::Painting unknown;
    unknown.arena = "TWN";
    CHECK(f.Start(unknown, At(PK::Hub), 0) == lb::Cmd::None && f.step == lb::Step::Failed);
    // The arena never loads.
    f.Start(Zeal(), At(PK::Hub), 0);
    f.Tick(At(PK::Hub), Zeal().target, 10);
    f.Tick(At(PK::Hub), Zeal().target, 10 + lb::kHoldMs);
    CHECK(f.Tick(At(PK::Hub), "", 10 + lb::kHoldMs + lb::kArriveMs) == lb::Cmd::None && f.step == lb::Step::Failed);
    // We end up in another arena.
    f.Start(Zeal(), At(PK::Hub), 0);
    f.Tick(At(PK::Hub), Zeal().target, 10);
    CHECK(f.Tick(At(PK::Arena, "BW"), "", 500) == lb::Cmd::Release && f.step == lb::Step::Failed);
    // The link drops while Use is held: let go.
    f.Start(Zeal(), At(PK::Hub), 0);
    f.Tick(At(PK::Hub), Zeal().target, 10);
    CHECK(f.Cancel("the connection ended") == lb::Cmd::Release && f.step == lb::Step::Failed);
    CHECK(f.Cancel("again") == lb::Cmd::None);
    // Leaving the hub some other way while aiming.
    f.Start(Zeal(), At(PK::Hub), 0);
    CHECK(f.Tick(At(PK::Menu), "", 100) == lb::Cmd::None && f.step == lb::Step::Failed);
  }

  if (g_failed) {
    std::printf("%d check(s) failed\n", g_failed);
    return 1;
  }
  std::printf("lobby_test: all checks passed\n");
  return 0;
}
