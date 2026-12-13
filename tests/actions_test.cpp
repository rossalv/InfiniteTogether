// Tests for game/actions.h (what a player does with its weapons, told to the other PC).
#include <cstdint>
#include <cstdio>
#include <string>

#include "game/actions.h"

namespace {
int g_failed = 0;
void Check(bool ok, const char* what, int line) {
  if (ok) return;
  ++g_failed;
  std::printf("FAIL line %d: %s\n", line, what);
}
#define CHECK(x) Check((x), #x, __LINE__)

namespace ac = it::game::actions;
namespace pr = it::net::proto;

const char* kPistol = "PreCoalescedItemAssets.PistolFounder";
const char* kCrows = "PreCoalescedItemAssets.Plasmid_MurderOfCrowsFounder";
const char* kHook = "PreCoalescedItemAssets.SkyhookMelee";

ac::Sample Armed() {
  ac::Sample s;
  s.valid = true;
  s.hand[pr::kHandRight] = {true, kPistol, 10.f, 12};
  s.hand[pr::kHandLeft] = {true, kCrows, 3.f, 4};
  s.hand[pr::kHandMelee] = {true, kHook, 0.f, -1};
  return s;
}
int Count(const std::vector<ac::Detector::Out>& v, pr::ActionKind k) {
  int n = 0;
  for (const auto& o : v) n += o.action.kind == k;
  return n;
}
}  // namespace

int main() {
  {  // The first sample tells what every hand holds, and nothing else.
    ac::Detector d;
    auto out = d.Update(Armed(), 1000);
    CHECK(out.size() == 3 && Count(out, pr::ActionKind::Equip) == 3);
    CHECK(out[0].reliable && out[0].action.hand == pr::kHandRight && out[0].action.weapon == kPistol);
    CHECK(out[1].action.hand == pr::kHandLeft && out[1].action.weapon == kCrows);
    CHECK(d.Update(Armed(), 1050).empty());  // nothing changed

    // A shot: LastFiredTime moves, the ammo drops, and the trace end goes along.
    ac::Sample s = Armed();
    s.hand[0].last_fired = 11.f;
    s.hand[0].ammo = 11;
    s.hand[0].has_end = true;
    s.hand[0].end[0] = 100;
    s.hand[0].section = 1;
    out = d.Update(s, 1100);
    CHECK(out.size() == 1 && out[0].action.kind == pr::ActionKind::Fire && !out[0].reliable);
    CHECK(out[0].action.weapon == kPistol && (out[0].action.flags & pr::kActionHasEnd) &&
          out[0].action.end[0] == 100 && out[0].action.section == 1 && out[0].action.time_ms == 1100);
    CHECK(d.Update(s, 1150).empty());

    // Only the ammo drops (a weapon whose LastFiredTime we cannot trust): still one shot.
    s.hand[0].ammo = 10;
    CHECK(Count(d.Update(s, 1200), pr::ActionKind::Fire) == 1);
    // Two changes 20 ms apart: the second is within the minimum gap and is not sent.
    s.hand[0].last_fired = 11.5f;
    CHECK(d.Update(s, 1220).empty());
    s.hand[0].last_fired = 11.6f;
    CHECK(Count(d.Update(s, 1260), pr::ActionKind::Fire) == 1);

    // A reload begins (the ammo then goes UP: not a shot).
    s.hand[0].reloading = true;
    out = d.Update(s, 2000);
    CHECK(out.size() == 1 && out[0].action.kind == pr::ActionKind::Reload && out[0].reliable);
    s.hand[0].ammo = 12;
    CHECK(d.Update(s, 2500).empty());
    s.hand[0].reloading = false;
    CHECK(d.Update(s, 2600).empty());

    // A vigor cast with the left hand.
    s.hand[1].last_fired = 4.f;
    s.hand[1].ammo = 3;
    out = d.Update(s, 3000);
    CHECK(out.size() == 1 && out[0].action.kind == pr::ActionKind::Vigor && out[0].action.hand == pr::kHandLeft &&
          out[0].action.weapon == kCrows && out[0].reliable);

    // A swing with the melee weapon: its state leaves rest, later returns.
    s.hand[2].state = 2;
    out = d.Update(s, 4000);
    CHECK(out.size() == 1 && out[0].action.kind == pr::ActionKind::Melee && out[0].action.hand == pr::kHandMelee);
    s.hand[2].state = 3;
    CHECK(d.Update(s, 4100).empty());  // still the same swing
    s.hand[2].state = 0;
    CHECK(d.Update(s, 4500).empty());
    // The gun's own melee flag counts as a swing, not as a shot.
    s.hand[0].melee = true;
    s.hand[0].last_fired = 20.f;
    out = d.Update(s, 5000);
    CHECK(out.size() == 1 && out[0].action.kind == pr::ActionKind::Melee && out[0].action.hand == pr::kHandRight);
    s.hand[0].melee = false;
    CHECK(d.Update(s, 5400).empty());

    // A switch of weapons is an Equip; the new weapon's counters are not a shot.
    s.hand[0].archetype = "PreCoalescedItemAssets.ShotgunFounder";
    s.hand[0].last_fired = 0.f;
    s.hand[0].ammo = 4;
    out = d.Update(s, 6000);
    CHECK(out.size() == 1 && out[0].action.kind == pr::ActionKind::Equip &&
          out[0].action.weapon == "PreCoalescedItemAssets.ShotgunFounder");
    CHECK(d.Update(s, 6050).empty());

    // A new session: every hand is told again, once.
    d.Reannounce();
    CHECK(Count(d.Update(s, 7000), pr::ActionKind::Equip) == 3);
    CHECK(d.Update(s, 7050).empty());

    // No pawn (death, a loading screen): the hands are empty; back again: told again.
    out = d.Update(ac::Sample{}, 8000);
    CHECK(out.size() == 3 && Count(out, pr::ActionKind::Equip) == 3 && out[0].action.weapon.empty());
    CHECK(d.Update(ac::Sample{}, 8050).empty());
    CHECK(Count(d.Update(s, 9000), pr::ActionKind::Equip) == 3);
  }

  {  // The receiving side.
    ac::Shown sh;
    CHECK(sh.At(1000) == ac::Doing::Nothing);
    pr::Action a;
    a.kind = pr::ActionKind::Equip;
    a.hand = pr::kHandRight;
    a.weapon = kPistol;
    sh.Apply(a, 1000);
    CHECK(sh.weapon[0] == kPistol && sh.version == 1 && sh.At(1001) == ac::Doing::Nothing);
    a.kind = pr::ActionKind::Fire;
    a.flags = pr::kActionHasEnd;
    a.end[2] = 7;
    sh.Apply(a, 2000);
    CHECK(sh.fires == 1 && sh.has_end && sh.end[2] == 7);
    CHECK(sh.At(2000) == ac::Doing::Firing && sh.At(2000 + ac::kFireShowMs - 1) == ac::Doing::Firing);
    CHECK(sh.At(2000 + ac::kFireShowMs) == ac::Doing::Nothing);
    // The newest action wins while both are within their time.
    a.kind = pr::ActionKind::Reload;
    a.flags = 0;
    sh.Apply(a, 2100);
    CHECK(sh.At(2150) == ac::Doing::Reloading);
    a.kind = pr::ActionKind::Fire;
    sh.Apply(a, 2200);
    CHECK(sh.At(2250) == ac::Doing::Firing && !sh.has_end);
    CHECK(sh.At(2200 + ac::kFireShowMs + 10) == ac::Doing::Reloading);
    // An action for a hand nobody told us about fills that hand in.
    a.kind = pr::ActionKind::Vigor;
    a.hand = pr::kHandLeft;
    a.weapon = kCrows;
    sh.Apply(a, 9000);
    CHECK(sh.weapon[1] == kCrows && sh.vigors == 1 && sh.At(9100) == ac::Doing::Casting);
    a.kind = pr::ActionKind::Melee;
    a.hand = pr::kHandMelee;
    a.weapon.clear();
    sh.Apply(a, 9200);
    CHECK(sh.At(9300) == ac::Doing::Melee && sh.weapon[2].empty());
    // The clock wraps like any uint32 clock.
    ac::Shown w;
    a.kind = pr::ActionKind::Fire;
    w.Apply(a, 0xFFFFFFF0u);
    CHECK(w.At(0x10u) == ac::Doing::Firing);
    // A hand outside the three is ignored.
    a.hand = 9;
    const uint32_t v = w.version;
    w.Apply(a, 1);
    CHECK(w.version == v);
  }

  CHECK(ac::ShortName("PreCoalescedItemAssets.PistolFounder") == "Pistol");
  CHECK(ac::ShortName("PreCoalescedItemAssets.Plasmid_MurderOfCrowsFounder") == "Murder Of Crows");
  CHECK(ac::ShortName("PreCoalescedItemAssets.MachineGunVP") == "Machine Gun (Vox)");
  CHECK(ac::ShortName("Arc_XPistol.Weapons.PistolBase") == "Pistol");
  CHECK(ac::ShortName("PreCoalescedItemAssets.RPGFounder") == "RPG");
  CHECK(ac::ShortName("PreCoalescedItemAssets.SkyhookMelee") == "Skyhook Melee");
  CHECK(ac::ShortName("").empty());
  CHECK(std::string(ac::DoingName(ac::Doing::Reloading)) == "reloading");

  if (g_failed) {
    std::printf("%d check(s) failed\n", g_failed);
    return 1;
  }
  std::printf("actions_test: all checks passed\n");
  return 0;
}
