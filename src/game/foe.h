#pragma once
#include <cstdint>
#include <map>
#include <string>

// 0.11.0: friend or foe, and which spawner made an enemy. Pure logic, no game or network
// dependencies, so tests/foe_test.cpp can exercise it.
//
// Friend or foe (docs/recon/classes_0.11.0.md, "Friend or foe"; read statically from the
// game's packages and its native faction getter, not yet seen in the running game):
//  - A pawn's faction is E = mesmerized ? MesmerizedFaction : Faction, where mesmerized =
//    XPawn.CurrentMesmerizedLevel > 0 (possessed) or PawnStateFlags bit 55 (EPS_Suiciding, a
//    possessed enemy shooting itself). Possession never changes Faction/FactionID itself.
//  - Clash in the Clouds has one faction table (Arc_XAIFactionTables.SPFactionTable_Default).
//    For the player (faction 0, Players) the allies are Players, Mesmerized, Elizabeth,
//    'Founders - PlayerAllied', 'Vox Populi - PlayerAllied' and PlayerAllies (ids 0 1 2 5 9 15);
//    the enemies are Founders, 'Founders - Assasins' (sic), 'Vox Populi',
//    'Vox Populi - Assassins' and 'Neutral Assassins' (ids 3 6 7 10 13); the rest is neutral.
//  - The name is read first (FName, the same in every build); the id (an index into the table)
//    is the fallback.
//
// Co-op use: an enemy the host's player possessed, or a tear ally (the Motorized Patriot of a
// tear), is the host's ally. It is never handed to the client player (its AI fights the host's
// enemies, not a player), and the client is told so (kEnemyFriendly). A client's own tear ally
// is not an enemy copy: the client leaves it alone (does not freeze or pair it).
namespace it::game::foe {

enum class Side : uint8_t { Unknown, Ally, Enemy, Neutral };

inline const char* Name(Side s) {
  switch (s) {
    case Side::Ally: return "ally";
    case Side::Enemy: return "enemy";
    case Side::Neutral: return "neutral";
    default: return "unknown";
  }
}

inline Side OfName(const std::string& faction) {
  if (faction.empty() || faction == "None") return Side::Unknown;
  for (const char* a : {"Players", "Mesmerized", "Elizabeth", "Founders - PlayerAllied", "Vox Populi - PlayerAllied",
                        "PlayerAllies"})
    if (faction == a) return Side::Ally;
  for (const char* e : {"Founders", "Founders - Assasins", "Founders - Assassins", "Vox Populi",
                        "Vox Populi - Assassins", "Neutral Assassins"})
    if (faction == e) return Side::Enemy;
  for (const char* n : {"Founders - Neutral", "Vox Populi - Neutral", "Vox Populi - LoneWolf", "True Neutral", "Catatonic"})
    if (faction == n) return Side::Neutral;
  return Side::Unknown;
}

inline Side OfId(int id) {
  switch (id) {
    case 0: case 1: case 2: case 5: case 9: case 15: return Side::Ally;
    case 3: case 6: case 7: case 10: case 13: return Side::Enemy;
    case 4: case 8: case 11: case 12: case 14: return Side::Neutral;
    default: return Side::Unknown;  // 255 = FACTION_INVALID (not registered yet), or not read
  }
}

// What could be read of one pawn. Missing fields stay at their defaults.
struct Sample {
  bool level_read = false;
  float mesmerized_level = 0.f;  // XPawn.CurrentMesmerizedLevel
  bool suiciding = false;        // XPawn.PawnStateFlags bit 55
  std::string faction, mesmerized_faction;  // XPawn.Faction / MesmerizedFaction (names)
  int faction_id = -1, mesmerized_id = -1;  // XPawn.FactionID / MesmerizedFactionID (-1 = not read)
};

inline bool Mesmerized(const Sample& s) { return (s.level_read && s.mesmerized_level > 0.f) || s.suiciding; }

inline Side Judge(const Sample& s) {
  const bool m = Mesmerized(s);
  const Side by_name = OfName(m ? s.mesmerized_faction : s.faction);
  if (by_name != Side::Unknown) return by_name;
  const Side by_id = OfId(m ? s.mesmerized_id : s.faction_id);
  if (by_id != Side::Unknown) return by_id;
  // A possessed pawn whose possessing faction could not be read: possession only ever makes a
  // pawn the player's ally in this game (both possessing damage types use Mesmerized).
  return m ? Side::Ally : Side::Unknown;
}

// ---- which spawner made it ---------------------------------------------------------------------
// The same placed spawner has the same name in both games (it is in a level package), and it
// spawns its enemies in the same order there. So (level, spawner, rank) names one enemy in both
// games, whatever else spawned around it. "" when either part is unknown.
inline std::string Key(const std::string& level, const std::string& spawner) {
  if (level.empty() || spawner.empty() || spawner == "None") return "";
  return level + "|" + spawner;
}

// "DCLA_ZEP_Wave3.TheWorld.PersistentLevel.XAIRandomAppearanceGroupSpawner_2" ->
// level "DCLA_ZEP_Wave3", spawner "XAIRandomAppearanceGroupSpawner_2". False if the path does
// not look like an actor placed in a level.
inline bool SplitActorPath(const std::string& path, std::string& level, std::string& spawner) {
  const size_t dot = path.find('.');
  const size_t last = path.rfind('.');
  if (dot == std::string::npos || dot == 0 || last == std::string::npos || last + 1 >= path.size()) return false;
  if (path.find(".PersistentLevel.") == std::string::npos) return false;
  level = path.substr(0, dot);
  spawner = path.substr(last + 1);
  return true;
}

// Rank of each new enemy per spawner: 0 for its first, 1 for its second... Cleared with the map
// (and when a wave restarts, like the per-archetype order).
struct Ranks {
  std::map<std::string, uint16_t> next;
  uint16_t Take(const std::string& key) {
    if (key.empty()) return 0;
    if (next.size() > 4096) next.clear();
    return next[key]++;
  }
  void Clear() { next.clear(); }
};

// ---- pairing a host enemy with a pawn of this game -----------------------------------------
struct Who {
  std::string archetype;  // ObjectArchetype path
  uint16_t order = 0;     // n-th of this archetype seen on this map
  std::string key;        // Key(level, spawner), "" = not read
  uint16_t rank = 0;      // n-th of this spawner
};

// Pairing passes, best first. The archetype always has to agree.
//  0: the same spawner and the same rank there (both games read it);
//  1: the same spawn order of the archetype, unless both spawners are known and differ;
//  2: the same spawn order of the archetype (0.10.0's first pass);
//  3: any order (0.10.0's second pass; never for an enemy that is dead already).
inline constexpr int kPasses = 4;
inline bool Matches(const Who& host, const Who& local, int pass) {
  if (host.archetype != local.archetype) return false;
  const bool both = !host.key.empty() && !local.key.empty();
  switch (pass) {
    case 0: return both && host.key == local.key && host.rank == local.rank;
    case 1: return host.order == local.order && (!both || host.key == local.key);
    case 2: return host.order == local.order;
    case 3: return true;
    default: return false;
  }
}

}  // namespace it::game::foe
