// Friend or foe, spawner keys and pairing passes (game/foe.h).
#include <cstdio>
#include <cstdlib>

#include "game/foe.h"

namespace foe = it::game::foe;
using foe::Side;

static int g_failed = 0;
#define CHECK(c)                                                    \
  do {                                                              \
    if (!(c)) {                                                     \
      std::printf("FAILED line %d: %s\n", __LINE__, #c);            \
      ++g_failed;                                                   \
    }                                                               \
  } while (0)

int main() {
  // Names and ids of the one faction table Clash in the Clouds uses.
  CHECK(foe::OfName("Players") == Side::Ally && foe::OfName("Mesmerized") == Side::Ally &&
        foe::OfName("PlayerAllies") == Side::Ally && foe::OfName("Elizabeth") == Side::Ally &&
        foe::OfName("Vox Populi - PlayerAllied") == Side::Ally);
  CHECK(foe::OfName("Founders - Assasins") == Side::Enemy && foe::OfName("Vox Populi") == Side::Enemy &&
        foe::OfName("Founders") == Side::Enemy && foe::OfName("Neutral Assassins") == Side::Enemy);
  CHECK(foe::OfName("Catatonic") == Side::Neutral && foe::OfName("True Neutral") == Side::Neutral);
  CHECK(foe::OfName("") == Side::Unknown && foe::OfName("None") == Side::Unknown && foe::OfName("Martians") == Side::Unknown);
  for (int id : {0, 1, 2, 5, 9, 15}) CHECK(foe::OfId(id) == Side::Ally);
  for (int id : {3, 6, 7, 10, 13}) CHECK(foe::OfId(id) == Side::Enemy);
  for (int id : {4, 8, 11, 12, 14}) CHECK(foe::OfId(id) == Side::Neutral);
  CHECK(foe::OfId(255) == Side::Unknown && foe::OfId(-1) == Side::Unknown && foe::OfId(16) == Side::Unknown);

  // A wave enemy of the Zeal.
  foe::Sample s;
  s.level_read = true;
  s.faction = "Founders - Assasins";
  s.faction_id = 6;
  s.mesmerized_faction = "None";
  s.mesmerized_id = 255;
  CHECK(foe::Judge(s) == Side::Enemy && !foe::Mesmerized(s));
  // Possessed: the faction stays, the mesmerized one counts.
  s.mesmerized_level = 1.f;
  s.mesmerized_faction = "Mesmerized";
  s.mesmerized_id = 1;
  CHECK(foe::Mesmerized(s) && foe::Judge(s) == Side::Ally);
  // Shooting itself after a possession (EPS_Suiciding), level back to 0: still the possessor's.
  s.mesmerized_level = 0.f;
  s.suiciding = true;
  CHECK(foe::Judge(s) == Side::Ally);
  s.suiciding = false;
  CHECK(foe::Judge(s) == Side::Enemy);
  // Names not readable: the ids decide.
  foe::Sample ids;
  ids.faction_id = 7;
  CHECK(foe::Judge(ids) == Side::Enemy);
  ids.level_read = true;
  ids.mesmerized_level = 0.5f;
  ids.mesmerized_id = 1;
  CHECK(foe::Judge(ids) == Side::Ally);
  // Possessed, but neither name nor id of the possessor read: an ally all the same.
  foe::Sample bare;
  bare.level_read = true;
  bare.mesmerized_level = 2.f;
  CHECK(foe::Judge(bare) == Side::Ally);
  CHECK(foe::Judge(foe::Sample{}) == Side::Unknown);
  // The tear Patriot: its spawner made it Mesmerized and possessed for good.
  foe::Sample tear;
  tear.faction = "Mesmerized";
  tear.faction_id = 1;
  CHECK(foe::Judge(tear) == Side::Ally);
  CHECK(std::string(foe::Name(Side::Ally)) == "ally" && std::string(foe::Name(Side::Unknown)) == "unknown");

  // Spawner keys.
  CHECK(foe::Key("DCLA_ZEP_Wave3", "XAIRandomAppearanceGroupSpawner_2") == "DCLA_ZEP_Wave3|XAIRandomAppearanceGroupSpawner_2");
  CHECK(foe::Key("", "X").empty() && foe::Key("L", "").empty() && foe::Key("L", "None").empty());
  std::string level, spawner;
  CHECK(foe::SplitActorPath("DCLA_ZEP_Wave3.TheWorld.PersistentLevel.XAIRandomAppearanceGroupSpawner_2", level, spawner) &&
        level == "DCLA_ZEP_Wave3" && spawner == "XAIRandomAppearanceGroupSpawner_2");
  CHECK(!foe::SplitActorPath("Arc_XAIBase.XAI_HumanBase_Pawn", level, spawner));
  CHECK(!foe::SplitActorPath("NoDots", level, spawner) && !foe::SplitActorPath("A.PersistentLevel.", level, spawner));
  foe::Ranks ranks;
  CHECK(ranks.Take("a|b") == 0 && ranks.Take("a|b") == 1 && ranks.Take("a|c") == 0 && ranks.Take("a|b") == 2);
  CHECK(ranks.Take("") == 0 && ranks.Take("") == 0);
  ranks.Clear();
  CHECK(ranks.Take("a|b") == 0);

  // Pairing passes.
  const foe::Who h{"DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn", 2, "W3|S_1", 0};
  foe::Who l = h;
  CHECK(foe::Matches(h, l, 0) && foe::Matches(h, l, 1) && foe::Matches(h, l, 2) && foe::Matches(h, l, 3));
  l.order = 5;  // the archetype counted in another order here (two spawners at once)
  CHECK(foe::Matches(h, l, 0) && !foe::Matches(h, l, 1) && !foe::Matches(h, l, 2) && foe::Matches(h, l, 3));
  l = h;
  l.key = "W3|S_2";  // another spawner, same order of the archetype
  CHECK(!foe::Matches(h, l, 0) && !foe::Matches(h, l, 1) && foe::Matches(h, l, 2));
  l = h;
  l.key.clear();  // not read here: the order decides, as before
  CHECK(!foe::Matches(h, l, 0) && foe::Matches(h, l, 1));
  l = h;
  l.rank = 1;
  CHECK(!foe::Matches(h, l, 0) && foe::Matches(h, l, 1));
  l = h;
  l.archetype = "DLCA_Arc_Melee.DLCA_Melee_Pawn";
  for (int pass = 0; pass < foe::kPasses; ++pass) CHECK(!foe::Matches(h, l, pass));
  CHECK(!foe::Matches(h, h, foe::kPasses));

  if (g_failed) {
    std::printf("foe_test: %d check(s) FAILED\n", g_failed);
    return EXIT_FAILURE;
  }
  std::printf("foe_test: all checks passed\n");
  return EXIT_SUCCESS;
}
