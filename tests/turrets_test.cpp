// Turrets and gun balloons kept in step (game/turrets.h).
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "game/turrets.h"

namespace tu = it::game::turrets;
namespace proto = it::net::proto;

static int g_failed = 0;
#define CHECK(c)                                         \
  do {                                                   \
    if (!(c)) {                                          \
      std::printf("FAILED line %d: %s\n", __LINE__, #c); \
      ++g_failed;                                        \
    }                                                    \
  } while (0)

static tu::Look L(float h, float max = 1000.f, bool firing = true, bool ally = false, bool fresh = false) {
  tu::Look l;
  l.there = true;
  l.fresh = fresh;
  l.health = h;
  l.health_max = max;
  l.dead = !(h > 0.f);
  l.ally = ally;
  l.firing = firing;
  return l;
}

static proto::Turret R(uint32_t life, float damage, uint8_t flags = 0, float h = 1000.f) {
  proto::Turret t;
  t.path = "DLCA_BW_Balloon_A.TheWorld.PersistentLevel.XTurret_0";
  t.life = life;
  t.damage = damage;
  t.health = h;
  t.health_max = 1000.f;
  t.flags = flags;
  return t;
}

static bool Near(float a, float b) { return std::fabs(a - b) < 0.01f; }

int main() {
  const std::string path = "DLCA_BW_Balloon_A.TheWorld.PersistentLevel.XTurret_0";
  CHECK(tu::IsPlaced(path));
  CHECK(!tu::IsPlaced("Arc_TearPrefabs.Turret_Sandbags_RPG.Turret_Sandbags_RPG_7Arc0"));
  CHECK(!tu::IsPlaced("XTurret_12"));

  {  // First look: told at once; our own shots count as our damage; keep-alive every 5 s.
    tu::Track t;
    tu::Act a = t.Step(L(1000), 0);
    CHECK(a.send && !a.write_health && !a.set_firing);
    proto::Turret m = t.Message(path);
    CHECK(m.life == 0 && m.damage == 0 && m.health_max == 1000.f && m.flags == 0);
    a = t.Step(L(1000), 100);
    CHECK(!a.send);
    a = t.Step(L(700), 200);  // our player hit it
    CHECK(a.send && !a.write_health);
    CHECK(Near(t.Message(path).damage, 300) && Near(t.Message(path).health, 700));
    a = t.Step(L(700), 300);
    CHECK(!a.send);
    a = t.Step(L(700), 300 + tu::kKeepAliveMs);
    CHECK(a.send);
  }
  {  // The other side's damage comes off ours, once, never below the floor; our writes are not
     // counted as our own damage.
    tu::Track t;
    t.Step(L(1000), 0);
    t.OnRemote(R(0, 250));
    tu::Act a = t.Step(L(1000), 100);
    CHECK(a.write_health && Near(a.health, 750));
    a = t.Step(L(750), 200);  // the write took
    CHECK(!a.write_health && Near(t.dealt, 0));
    t.OnRemote(R(0, 250));  // the same total again: nothing new
    a = t.Step(L(750), 300);
    CHECK(!a.write_health);
    a = t.Step(L(600), 400);  // our own shot
    CHECK(Near(t.dealt, 150) && !a.write_health);
    t.OnRemote(R(0, 2000));  // the other side took off far more than is left
    a = t.Step(L(600), 500);
    CHECK(a.write_health && Near(a.health, tu::kFloorHealth));
    a = t.Step(L(tu::kFloorHealth), 600);
    CHECK(!a.write_health && Near(t.dealt, 150));
    // A dead one is never written.
    t.OnRemote(R(0, 2500));
    a = t.Step(L(0), 700);
    CHECK(!a.write_health && t.dead && (t.Message(path).flags & proto::kTurretDead));
  }
  {  // Destroyed in the other game: ours holds its fire, and gets it back on a new instance there.
    tu::Track t;
    t.Step(L(1000), 0);
    t.OnRemote(R(0, 1000, proto::kTurretDead, 0));
    tu::Act a = t.Step(L(1000), 100);
    CHECK(a.write_health && Near(a.health, tu::kFloorHealth));
    CHECK(a.set_firing && !a.firing && t.silenced);
    a = t.Step(L(tu::kFloorHealth, 1000.f, false), 200);
    CHECK(!a.set_firing);
    // A script turned it on again: held again.
    a = t.Step(L(tu::kFloorHealth, 1000.f, true), 300);
    CHECK(a.set_firing && !a.firing);
    // The arena restarted it there (new life, no damage, alive): ours fights again.
    t.OnRemote(R(1, 0, 0));
    a = t.Step(L(tu::kFloorHealth, 1000.f, false), 400);
    CHECK(a.set_firing && a.firing && !t.silenced);
  }
  {  // A turret that was off before we held it stays off afterwards.
    tu::Track t;
    t.Step(L(1000, 1000.f, false), 0);
    t.OnRemote(R(0, 0, proto::kTurretAlly));
    tu::Act a = t.Step(L(1000, 1000.f, false), 100);
    CHECK(t.silenced && !a.set_firing);
    t.OnRemote(R(0, 0, 0));
    a = t.Step(L(1000, 1000.f, false), 200);
    CHECK(!t.silenced && !a.set_firing);
  }
  {  // The players' side here: never held; the remote-kill experiment asks once.
    tu::Track t;
    t.Step(L(1000, 1000.f, true, true), 0);
    t.OnRemote(R(0, 0, proto::kTurretDead));
    tu::Act a = t.Step(L(1000, 1000.f, true, true), 100);
    CHECK(!a.set_firing && !a.kill && (t.Message(path).flags & proto::kTurretAlly));
    tu::Track k;
    k.Step(L(1000), 0);
    k.OnRemote(R(0, 1000, proto::kTurretDead));
    a = k.Step(L(1000), 100, true);
    CHECK(a.kill);
    a = k.Step(L(tu::kFloorHealth), 200, true);
    CHECK(!a.kill);
  }
  {  // Our instance changes: the other side's old damage is not applied to the new one; theirs
     // changing resets what we applied.
    tu::Track t;
    t.Step(L(1000), 0);
    t.OnRemote(R(0, 400));
    t.Step(L(1000), 100);  // 600 now
    tu::Act a = t.Step(L(1000, 1000.f, true, false, true), 200);  // map loaded again
    CHECK(t.life == 1 && !a.write_health && a.send && Near(t.dealt, 0));
    t.OnRemote(R(0, 450));  // 50 more on their old instance: it still comes off
    a = t.Step(L(1000), 300);
    CHECK(a.write_health && Near(a.health, 950));
    t.OnRemote(R(1, 100));  // their new instance: 100 so far
    a = t.Step(L(950), 400);
    CHECK(a.write_health && Near(a.health, 850));
    // Back from destroyed here: a new instance too.
    t.Step(L(0), 500);
    CHECK(t.dead);
    a = t.Step(L(1000), 600);
    CHECK(t.life == 2 && !t.dead && a.send && !a.write_health);
    // A big rise we did not write (restarted in place): a new instance.
    t.Step(L(300), 700);
    a = t.Step(L(1000), 800);
    CHECK(t.life == 3 && Near(t.dealt, 0));
  }
  {  // Gone here: told once; the other side forgets a gone turret.
    tu::Track t;
    t.Step(L(1000), 0);
    tu::Look gone;
    tu::Act a = t.Step(gone, 100);
    CHECK(a.send && (t.Message(path).flags & proto::kTurretGone));
    a = t.Step(gone, 100 + 2 * tu::kKeepAliveMs);
    CHECK(!a.send);
    t.Resend();
    a = t.Step(gone, 100 + 3 * tu::kKeepAliveMs);
    CHECK(a.send);
    tu::Track never;
    a = never.Step(gone, 0);
    CHECK(!a.send);
    tu::Track o;
    o.Step(L(1000), 0);
    o.OnRemote(R(0, 300, proto::kTurretDead));
    o.OnRemote(R(0, 0, proto::kTurretGone));
    CHECK(!o.other_known && !o.WantSilent());
    a = o.Step(L(1000), 100);
    CHECK(!a.write_health && !a.set_firing);
  }
  {  // Held, then destroyed here: its fire is given back (the arena may bring the same actor
     // back), and an in-place restart while held keeps it held while the other side's is down.
    tu::Track t;
    t.Step(L(1000), 0);
    t.OnRemote(R(0, 0, proto::kTurretAlly));
    t.Step(L(1000), 100);
    CHECK(t.silenced);
    tu::Act a = t.Step(L(0, 1000.f, false), 200);  // our player destroyed it
    CHECK(!t.silenced && a.set_firing && a.firing);
    tu::Track h;
    h.Step(L(500), 0);
    h.OnRemote(R(0, 0, proto::kTurretDead));
    h.Step(L(500), 100);
    CHECK(h.silenced);
    a = h.Step(L(1000, 1000.f, false), 200);  // restarted in place, the other side's still down
    CHECK(h.life == 1 && h.silenced && !a.set_firing);
    h.OnRemote(R(1, 0, 0));
    a = h.Step(L(1000, 1000.f, false), 300);
    CHECK(!h.silenced && a.set_firing && a.firing);
  }
  {  // Not in play (0 health, not destroyed): nothing counted, nothing written; coming into play
     // is a new instance.
    tu::Track t;
    tu::Look idle = L(0);
    idle.dead = false;
    t.Step(idle, 0);
    CHECK(!t.dead && !(t.Message(path).flags & proto::kTurretDead));
    t.OnRemote(R(0, 300));
    tu::Act a = t.Step(idle, 100);
    CHECK(!a.write_health);
    a = t.Step(L(1000), 200);
    CHECK(t.life == 1 && Near(t.dealt, 0) && !a.write_health);
  }
  {  // A new session tells everything again.
    tu::Track t;
    t.Step(L(1000), 0);
    tu::Act a = t.Step(L(1000), 100);
    CHECK(!a.send);
    t.Resend();
    a = t.Step(L(1000), 200);
    CHECK(a.send);
  }
  if (g_failed) {
    std::printf("turrets_test: %d check(s) FAILED\n", g_failed);
    return EXIT_FAILURE;
  }
  std::printf("turrets_test: all checks passed\n");
  return EXIT_SUCCESS;
}
