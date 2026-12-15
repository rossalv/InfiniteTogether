// Round-trip and malformed-input tests for the wire protocol (src/net/protocol.*).
#include <cmath>
#include <cstdio>
#include <limits>

#include "net/protocol.h"

using namespace it::net::proto;

static int g_fail = 0;
#define CHECK(c)                                                  \
  do {                                                            \
    if (!(c)) {                                                   \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);    \
      ++g_fail;                                                   \
    }                                                             \
  } while (0)

template <class M>
static bool Truncations(const std::vector<uint8_t>& b) {  // every shorter prefix must fail
  for (size_t n = 0; n < b.size(); ++n) {
    M m;
    if (Decode(b.data(), n, m)) return false;
  }
  std::vector<uint8_t> longer = b;
  longer.push_back(0);  // trailing byte must fail too
  M m;
  return !Decode(longer.data(), longer.size(), m);
}

int main() {
  {
    EnemySpawn a;
    a.id = 7;
    a.archetype = "DLCA_Arc_Gun.DLCA_Gun_Pawn";
    a.order = 3;
    a.section = 0;
    a.loc[0] = -6475;
    a.loc[1] = 884.5f;
    a.loc[2] = 11815;
    a.yaw = -16384;
    a.health_max = 294;
    const auto b = Encode(a);
    EnemySpawn c;
    CHECK(PeekType(b.data(), b.size()) == Type::EnemySpawn);
    CHECK(Decode(b.data(), b.size(), c));
    CHECK(c.id == 7 && c.archetype == a.archetype && c.order == 3 && c.section == 0);
    CHECK(c.loc[1] == 884.5f && c.yaw == -16384 && c.health_max == 294);
    // Protocol 9: nothing read about what spawned it.
    CHECK(c.spawner.empty() && c.level.empty() && c.rank == 0 && c.faction == 255);
    CHECK(Truncations<EnemySpawn>(b));
    a.spawner = "XAISpawner_12";
    a.level = "DLCA_ZEP_Game";
    a.rank = 4;
    a.faction = 3;
    const auto b9 = Encode(a);
    CHECK(Decode(b9.data(), b9.size(), c) && c.spawner == "XAISpawner_12" && c.level == "DLCA_ZEP_Game" &&
          c.rank == 4 && c.faction == 3 && c.id == 7 && c.health_max == 294);
    CHECK(Truncations<EnemySpawn>(b9));
  }
  {
    EnemyStates a;
    a.time_ms = 123456;
    for (uint16_t i = 0; i < 40; ++i) {  // more than fit: the encoder caps
      EnemyEntry e;
      e.id = i;
      e.loc[0] = i * 10.0f;
      e.yaw = -100 * i;
      e.vel[0] = 150.0f;
      e.vel[1] = -2.5f * i;
      e.health = 540.0f - static_cast<float>(i);
      e.flags = i % 2 ? (kEnemyAlive | kEnemyTargetsClient) : kEnemyAlive;
      e.last_hit_seq = 1000u + i;
      e.gait.flags = static_cast<uint8_t>(i % 2 ? (kGaitAccel | kGaitBraking) : (kGaitAccel | kGaitModel | kGaitManage));
      e.gait.pedal = static_cast<uint8_t>(0x20 | (i % 3));
      e.gait.move = static_cast<uint8_t>(i % 5);
      e.gait.intent = static_cast<uint8_t>(i % 4);
      e.section = static_cast<int8_t>(i % 2 ? -1 : i);
      a.enemies.push_back(e);
    }
    const auto b = Encode(a);
    CHECK(b.size() < 1200);
    static_assert(kEnemyEntryWireBytes == 48, "EnemyEntry is 48 bytes on the wire");
    CHECK(b.size() == 10 + kMaxEnemiesPerPacket * kEnemyEntryWireBytes);  // header + 24 full entries
    EnemyStates c;
    CHECK(Decode(b.data(), b.size(), c));
    CHECK(c.time_ms == 123456 && c.enemies.size() == kMaxEnemiesPerPacket);
    CHECK(c.enemies[23].id == 23 && c.enemies[23].health == 517 && c.enemies[23].last_hit_seq == 1023);
    CHECK(c.enemies[23].yaw == -2300 && c.enemies[23].vel[0] == 150 && c.enemies[23].vel[1] == -57.5f &&
          c.enemies[23].vel[2] == 0);
    CHECK(c.enemies[23].flags == 3 && c.enemies[22].flags == 1);
    // Protocol 7: gait and section.
    CHECK(c.enemies[23].gait.flags == (kGaitAccel | kGaitBraking) && c.enemies[23].section == -1);
    CHECK(c.enemies[22].gait.flags == (kGaitAccel | kGaitModel | kGaitManage) && c.enemies[22].section == 22);
    CHECK(c.enemies[22].gait.pedal == 0x21 && c.enemies[22].gait.move == 2 && c.enemies[22].gait.intent == 2);
    CHECK(Truncations<EnemyStates>(b));
    // Count over the limit is rejected (hand-patch the u8 count, then append a 25th entry).
    std::vector<uint8_t> over = b;
    over[9] = static_cast<uint8_t>(kMaxEnemiesPerPacket + 1);
    over.insert(over.end(), b.end() - 48, b.end());
    CHECK(!Decode(over.data(), over.size(), c));
    // A default entry says "nothing read": no gait, section unknown.
    {
      EnemyStates one;
      one.enemies.push_back(EnemyEntry{});
      const auto b1 = Encode(one);
      CHECK(Decode(b1.data(), b1.size(), c) && c.enemies.size() == 1 && c.enemies[0].gait.flags == 0 &&
            c.enemies[0].section == -1);
      // Unknown gait flag bits and a section below -1 are malformed (the entry's last 5 bytes
      // are gait flags, pedal, move, intent, section).
      std::vector<uint8_t> bad = b1;
      bad[bad.size() - 5] = 0x40;
      CHECK(!Decode(bad.data(), bad.size(), c));
      bad = b1;
      bad[bad.size() - 5] = kGaitKnownFlags;
      CHECK(Decode(bad.data(), bad.size(), c) && c.enemies[0].gait.flags == kGaitKnownFlags);
      bad = b1;
      bad.back() = 0xFE;  // section -2
      CHECK(!Decode(bad.data(), bad.size(), c));
      bad.back() = 127;
      CHECK(Decode(bad.data(), bad.size(), c) && c.enemies[0].section == 127);
    }
    // Protocol 9: riding and friendly are flags too; a bit nobody knows is malformed.
    {
      EnemyStates one;
      one.enemies.push_back(EnemyEntry{});
      one.enemies[0].flags = kEnemyAlive | kEnemyRiding | kEnemyFriendly;
      auto b1 = Encode(one);
      CHECK(Decode(b1.data(), b1.size(), c) && c.enemies[0].flags == (kEnemyAlive | kEnemyRiding | kEnemyFriendly));
      one.enemies[0].flags = static_cast<uint8_t>(kEnemyKnownFlags + 1);
      b1 = Encode(one);
      CHECK(!Decode(b1.data(), b1.size(), c));
    }
    // Non-finite velocity is rejected.
    EnemyStates nf;
    nf.enemies.push_back(EnemyEntry{});
    nf.enemies[0].vel[2] = std::numeric_limits<float>::infinity();
    const auto bnf = Encode(nf);
    CHECK(!Decode(bnf.data(), bnf.size(), c));
    EnemyStates empty;
    const auto b0 = Encode(empty);
    CHECK(Decode(b0.data(), b0.size(), c) && c.enemies.empty());
  }
  {
    EnemyDeath a{9, 1, "XDamageType_Pistol"};
    const auto b = Encode(a);
    EnemyDeath c;
    CHECK(Decode(b.data(), b.size(), c) && c.id == 9 && c.killer == 1 && c.damage_type == a.damage_type);
    CHECK(Truncations<EnemyDeath>(b));
    a.killer = 3;  // out of range
    const auto bad = Encode(a);
    CHECK(!Decode(bad.data(), bad.size(), c));
  }
  {
    WaveState a{"DLCA_BW", 1, 1, 5};
    const auto b = Encode(a);
    WaveState c;
    c.game_known = c.game_active = true;  // must be overwritten
    CHECK(Decode(b.data(), b.size(), c) && c.arena == "DLCA_BW" && c.wave == 1 && c.phase == 1 && c.enemies_left == 5);
    CHECK(!c.game_known && !c.game_active && c.game_wave == 0 && c.game_waves == 0 && c.game_left == 0);
    CHECK(Truncations<WaveState>(b));
    // Protocol 7: the game's own counter.
    a.game_known = true;
    a.game_active = true;
    a.game_wave = 7;
    a.game_waves = 15;
    a.game_left = 3;
    const auto b7 = Encode(a);
    CHECK(Decode(b7.data(), b7.size(), c) && c.game_known && c.game_active && c.game_wave == 7 &&
          c.game_waves == 15 && c.game_left == 3 && c.wave == 1);
    a.game_active = false;
    const auto b7b = Encode(a);
    CHECK(Decode(b7b.data(), b7b.size(), c) && c.game_known && !c.game_active);
    CHECK(Truncations<WaveState>(b7));
    // The game byte (after arena, wave, phase, left): only bits 0 and 1.
    std::vector<uint8_t> bad = b7;
    bad[bad.size() - 13] = 4;
    CHECK(!Decode(bad.data(), bad.size(), c));
    bad[bad.size() - 13] = 3;
    CHECK(Decode(bad.data(), bad.size(), c));
    bad = b7;
    bad[5 + 1 + 7 + 4] = 3;  // phase out of range (header, arena string, wave)
    CHECK(!Decode(bad.data(), bad.size(), c));
  }
  {
    Fire a{42, "XWeapon_Pistol", 0};
    const auto b = Encode(a);
    Fire c;
    CHECK(Decode(b.data(), b.size(), c) && c.time_ms == 42 && c.weapon == a.weapon);
    CHECK(Truncations<Fire>(b));
  }
  {
    Hit a{77, 3, 104.5f, 0, 1};
    const auto b = Encode(a);
    Hit c;
    CHECK(Decode(b.data(), b.size(), c) && c.seq == 77 && c.id == 3 && c.health_damage == 104.5f && c.flags == 1);
    CHECK(Truncations<Hit>(b));
    a.health_damage = -5;  // a hit never heals
    auto bad = Encode(a);
    CHECK(!Decode(bad.data(), bad.size(), c));
    a.health_damage = std::numeric_limits<float>::infinity();
    bad = Encode(a);
    CHECK(!Decode(bad.data(), bad.size(), c));
    a.health_damage = std::nanf("");
    bad = Encode(a);
    CHECK(!Decode(bad.data(), bad.size(), c));
  }
  {
    // Cross-type: a Hit packet is not a Fire.
    const auto b = Encode(Hit{1, 1, 1, 0, 0});
    Fire f;
    CHECK(!Decode(b.data(), b.size(), f));
    const uint8_t junk[] = {0x49, 0x54, 0x43, 0x4F, 99};
    CHECK(!PeekType(junk, sizeof(junk)));
  }
  {
    OwnedStates a;
    a.time_ms = 98765;
    for (uint16_t i = 0; i < 30; ++i) {  // more than fit: the encoder caps
      OwnedEntry e;
      e.id = static_cast<uint16_t>(100 + i);
      e.loc[0] = -6475.0f + i;
      e.loc[1] = 884.5f;
      e.loc[2] = 11815;
      e.yaw = 16384 + i;
      e.vel[0] = -150.0f;
      e.vel[2] = 0.25f * i;
      e.flags = i % 2 ? kEnemyCrouched : 0;
      e.gait.flags = kGaitAccel | kGaitModel | kGaitArrived | kGaitOverride;
      e.gait.pedal = 0x02;
      e.gait.move = 0x31;
      e.gait.intent = 1;
      e.section = static_cast<int8_t>(i % 3);
      a.enemies.push_back(e);
    }
    const auto b = Encode(a);
    CHECK(b.size() < 1200);
    static_assert(kOwnedEntryWireBytes == 36, "OwnedEntry is 36 bytes on the wire");
    CHECK(b.size() == 10 + kMaxEnemiesPerPacket * kOwnedEntryWireBytes);
    OwnedStates c;
    CHECK(PeekType(b.data(), b.size()) == Type::OwnedStates);
    CHECK(Decode(b.data(), b.size(), c));
    CHECK(c.time_ms == 98765 && c.enemies.size() == kMaxEnemiesPerPacket);
    CHECK(c.enemies[23].id == 123 && c.enemies[23].loc[0] == -6452 && c.enemies[23].loc[1] == 884.5f);
    CHECK(c.enemies[23].yaw == 16407 && c.enemies[23].vel[0] == -150 && c.enemies[23].vel[2] == 5.75f);
    CHECK(c.enemies[23].flags == kEnemyCrouched && c.enemies[22].flags == 0);
    CHECK(c.enemies[23].gait.flags == (kGaitAccel | kGaitModel | kGaitArrived | kGaitOverride) &&
          c.enemies[23].gait.pedal == 2 && c.enemies[23].gait.move == 0x31 && c.enemies[23].gait.intent == 1 &&
          c.enemies[23].section == 2);
    CHECK(Truncations<OwnedStates>(b));
    std::vector<uint8_t> over = b;
    over[9] = static_cast<uint8_t>(kMaxEnemiesPerPacket + 1);
    over.insert(over.end(), b.end() - 36, b.end());
    CHECK(!Decode(over.data(), over.size(), c));
    {
      // Only crouch and riding are valid in an owned entry (its last 6 bytes: flags, gait, section).
      OwnedStates one;
      one.enemies.push_back(OwnedEntry{});
      auto b1 = Encode(one);
      CHECK(Decode(b1.data(), b1.size(), c) && c.enemies[0].flags == 0 && c.enemies[0].section == -1);
      b1[b1.size() - 6] = kEnemyAlive;
      CHECK(!Decode(b1.data(), b1.size(), c));
      b1[b1.size() - 6] = kEnemyFriendly;
      CHECK(!Decode(b1.data(), b1.size(), c));
      b1[b1.size() - 6] = kEnemyCrouched;
      CHECK(Decode(b1.data(), b1.size(), c) && c.enemies[0].flags == kEnemyCrouched);
      b1[b1.size() - 6] = kEnemyCrouched | kEnemyRiding;
      CHECK(Decode(b1.data(), b1.size(), c) && c.enemies[0].flags == kOwnedKnownFlags);
      b1[b1.size() - 5] = 0x80;  // unknown gait flag
      CHECK(!Decode(b1.data(), b1.size(), c));
    }
    OwnedStates empty;
    const auto b0 = Encode(empty);
    CHECK(Decode(b0.data(), b0.size(), c) && c.enemies.empty());
    OwnedStates nf;
    nf.enemies.push_back(OwnedEntry{});
    nf.enemies[0].loc[1] = std::nanf("");
    const auto bnf = Encode(nf);
    CHECK(!Decode(bnf.data(), bnf.size(), c));
    // An EnemyStates packet is not an OwnedStates.
    EnemyStates es;
    const auto bes = Encode(es);
    CHECK(!Decode(bes.data(), bes.size(), c));
  }
  {
    PlayerEvent a{PlayerEventKind::WaveRestart, 3, "DLCA_Master_P"};
    const auto b = Encode(a);
    PlayerEvent c;
    CHECK(PeekType(b.data(), b.size()) == Type::PlayerEvent);
    CHECK(Decode(b.data(), b.size(), c) && c.kind == PlayerEventKind::WaveRestart && c.wave == 3 &&
          c.map == "DLCA_Master_P");
    CHECK(Truncations<PlayerEvent>(b));
    PlayerEvent d{PlayerEventKind::Died, 0, ""};
    const auto bd = Encode(d);
    CHECK(Decode(bd.data(), bd.size(), c) && c.kind == PlayerEventKind::Died && c.wave == 0 && c.map.empty());
    // Bad kinds: 0 and one past the last.
    std::vector<uint8_t> bad = b;
    bad[5] = 0;
    CHECK(!Decode(bad.data(), bad.size(), c));
    bad[5] = static_cast<uint8_t>(kLastPlayerEventKind + 1);
    CHECK(!Decode(bad.data(), bad.size(), c));
    bad[5] = 2;  // Respawned is valid
    CHECK(Decode(bad.data(), bad.size(), c) && c.kind == PlayerEventKind::Respawned);
    // Protocol 6 kinds round-trip.
    for (PlayerEventKind k : {PlayerEventKind::RestartRequest, PlayerEventKind::EnemiesReset}) {
      const auto bk = Encode(PlayerEvent{k, 2, "DLCA_Master_P"});
      CHECK(Decode(bk.data(), bk.size(), c) && c.kind == k && c.wave == 2);
    }
  }
  {  // Protocol 8: what the players do.
    Action a;
    a.kind = ActionKind::Fire;
    a.hand = kHandRight;
    a.flags = kActionHasEnd;
    a.time_ms = 123456;
    a.weapon = "PreCoalescedItemAssets.PistolFounder";
    a.section = 1;
    a.end[0] = 1.5f;
    a.end[1] = -2.5f;
    a.end[2] = 5380.f;
    const auto b = Encode(a);
    Action c;
    CHECK(PeekType(b.data(), b.size()) == Type::Action);
    CHECK(Decode(b.data(), b.size(), c) && c.kind == ActionKind::Fire && c.hand == kHandRight &&
          c.flags == kActionHasEnd && c.time_ms == 123456 && c.weapon == a.weapon && c.section == 1 &&
          c.end[0] == 1.5f && c.end[1] == -2.5f && c.end[2] == 5380.f);
    CHECK(Truncations<Action>(b));
    // Every kind round-trips; an empty hand is an empty weapon.
    for (ActionKind k : {ActionKind::Equip, ActionKind::Reload, ActionKind::Melee, ActionKind::Vigor}) {
      Action e;
      e.kind = k;
      e.hand = kHandMelee;
      const auto be = Encode(e);
      CHECK(Decode(be.data(), be.size(), c) && c.kind == k && c.hand == kHandMelee && c.weapon.empty() &&
            c.section == -1 && c.flags == 0);
    }
    // Bad kind, hand, flag, section, and a float that is not a number.
    std::vector<uint8_t> bad = b;
    bad[5] = 0;
    CHECK(!Decode(bad.data(), bad.size(), c));
    bad[5] = static_cast<uint8_t>(kLastActionKind + 1);
    CHECK(!Decode(bad.data(), bad.size(), c));
    bad = b;
    bad[6] = static_cast<uint8_t>(kLastHand + 1);
    CHECK(!Decode(bad.data(), bad.size(), c));
    bad = b;
    bad[7] = 0x80;
    CHECK(!Decode(bad.data(), bad.size(), c));
    Action sec = a;
    sec.section = -2;
    const auto bsec = Encode(sec);
    CHECK(!Decode(bsec.data(), bsec.size(), c));
    Action nf = a;
    nf.end[1] = std::nanf("");
    const auto bnf = Encode(nf);
    CHECK(!Decode(bnf.data(), bnf.size(), c));
    // An Action is nothing else, and the old Fire message is not an Action.
    Money m0;
    CHECK(!Decode(b.data(), b.size(), m0));
    const auto bf = Encode(Fire{});
    CHECK(!Decode(bf.data(), bf.size(), c));
  }
  {  // Protocol 8: money.
    Money a;
    a.seq = 41;
    a.mode = kMoneySharedIncome;
    a.delta = -250;
    a.balance = 1234;
    const auto b = Encode(a);
    Money c;
    CHECK(PeekType(b.data(), b.size()) == Type::Money);
    CHECK(Decode(b.data(), b.size(), c) && c.seq == 41 && c.mode == kMoneySharedIncome && c.delta == -250 &&
          c.balance == 1234);
    CHECK(Truncations<Money>(b));
    Money u = a;
    u.balance = -1;  // "could not be read"
    const auto bu = Encode(u);
    CHECK(Decode(bu.data(), bu.size(), c) && c.balance == -1);
    u.balance = -2;
    const auto bu2 = Encode(u);
    CHECK(!Decode(bu2.data(), bu2.size(), c));
    std::vector<uint8_t> bad = b;
    bad[9] = static_cast<uint8_t>(kLastMoneyMode + 1);
    CHECK(!Decode(bad.data(), bad.size(), c));
  }
  {  // Protocol 8: where a player is.
    Place a{PlaceKind::Arena, "DLCA_ZEP_Game", 3};
    const auto b = Encode(a);
    Place c;
    CHECK(PeekType(b.data(), b.size()) == Type::Place);
    CHECK(Decode(b.data(), b.size(), c) && c.kind == PlaceKind::Arena && c.arena == "DLCA_ZEP_Game" && c.wave == 3);
    CHECK(Truncations<Place>(b));
    const auto bh = Encode(Place{PlaceKind::Hub, "", 0});
    CHECK(Decode(bh.data(), bh.size(), c) && c.kind == PlaceKind::Hub && c.arena.empty() && c.wave == 0);
    std::vector<uint8_t> bad = b;
    bad[5] = static_cast<uint8_t>(kLastPlaceKind + 1);
    CHECK(!Decode(bad.data(), bad.size(), c));
    const auto bw = Encode(Place{PlaceKind::Arena, "X", -1});
    CHECK(!Decode(bw.data(), bw.size(), c));
    // The three player types are the "side" types; every combat type is below them.
    CHECK(Type::Action == kFirstSideType && Type::PlayerEvent < kFirstSideType && Type::Place > kFirstSideType);
    std::vector<uint8_t> past = b;
    past[4] = static_cast<uint8_t>(kLastType + 1);
    CHECK(!PeekType(past.data(), past.size()));
  }
  {  // Protocol 8: a player in the lobby.
    Player a{"Booker", kPlayerReady};
    const auto b = Encode(a);
    Player c;
    CHECK(PeekType(b.data(), b.size()) == Type::Player);
    CHECK(Decode(b.data(), b.size(), c) && c.name == "Booker" && c.flags == kPlayerReady);
    CHECK(Truncations<Player>(b));
    const auto none = Encode(Player{});
    CHECK(Decode(none.data(), none.size(), c) && c.name.empty() && c.flags == 0);
    // A longer name is cut when it is sent; one that arrives longer is refused.
    const auto cut = Encode(Player{std::string(40, 'x'), 0});
    CHECK(Decode(cut.data(), cut.size(), c) && c.name == std::string(kMaxPlayerName, 'x'));
    std::vector<uint8_t> longer = cut;
    longer[5] = static_cast<uint8_t>(kMaxPlayerName + 1);
    longer.insert(longer.begin() + 6, 'x');
    CHECK(!Decode(longer.data(), longer.size(), c));
    // Unknown flag bits are refused; control characters in a name arrive as '?'.
    std::vector<uint8_t> bad = b;
    bad.back() = 2;
    CHECK(!Decode(bad.data(), bad.size(), c));
    const auto odd = Encode(Player{std::string("A\x01" "B"), 0});
    CHECK(Decode(odd.data(), odd.size(), c) && c.name == "A?B");
    CHECK(Type::Player > kFirstSideType && static_cast<uint8_t>(Type::Player) < kLastType);
  }
  {  // Protocol 8: going to an arena together.
    Lobby a;
    a.kind = LobbyKind::Going;
    a.arena = "ZEP";
    a.target = "DLCA_HUB_Gallery_Game.TheWorld.PersistentLevel.XReactiveInterpActor_12";
    a.section = 0;
    a.loc[0] = 49790.f;
    a.loc[1] = -16721.f;
    a.loc[2] = 5380.f;
    a.pitch = -300;
    a.yaw = 32768;
    const auto b = Encode(a);
    Lobby c;
    CHECK(PeekType(b.data(), b.size()) == Type::Lobby);
    CHECK(Decode(b.data(), b.size(), c) && c.kind == LobbyKind::Going && c.arena == "ZEP" && c.target == a.target &&
          c.section == 0 && c.loc[0] == 49790.f && c.loc[1] == -16721.f && c.loc[2] == 5380.f && c.pitch == -300 &&
          c.yaw == 32768);
    CHECK(Truncations<Lobby>(b));
    Lobby ask;
    ask.kind = LobbyKind::Ask;
    ask.arena = "BW";
    const auto ba = Encode(ask);
    CHECK(Decode(ba.data(), ba.size(), c) && c.kind == LobbyKind::Ask && c.arena == "BW" && c.target.empty());
    std::vector<uint8_t> bad = b;
    bad[5] = 0;
    CHECK(!Decode(bad.data(), bad.size(), c));
    bad[5] = static_cast<uint8_t>(kLastLobbyKind + 1);
    CHECK(!Decode(bad.data(), bad.size(), c));
    Lobby nf = a;
    nf.loc[2] = std::nanf("");
    const auto bnf = Encode(nf);
    CHECK(!Decode(bnf.data(), bnf.size(), c));
    CHECK(Type::Lobby > kFirstSideType && static_cast<uint8_t>(Type::Lobby) < kLastType);
  }
  {  // Protocol 10: the lobby's Play and the armory's ready-up.
    static_assert(kVersion == 11, "protocol 11");  // a CHECK of a constant is MSVC warning C4127 at /W4
    Lobby start;
    start.kind = LobbyKind::Start;
    const auto bs = Encode(start);
    Lobby c;
    CHECK(Decode(bs.data(), bs.size(), c) && c.kind == LobbyKind::Start && c.arena.empty() && c.wave == 0);
    CHECK(Truncations<Lobby>(bs));
    Lobby ready;
    ready.kind = LobbyKind::WaveReady;
    ready.arena = "EMP";
    ready.wave = 7;
    const auto br = Encode(ready);
    CHECK(Decode(br.data(), br.size(), c) && c.kind == LobbyKind::WaveReady && c.arena == "EMP" && c.wave == 7);
    CHECK(Truncations<Lobby>(br));
    // The wave is the last field: out of range either way is refused.
    Lobby big = ready;
    big.wave = kMaxLobbyWave + 1;
    const auto bb = Encode(big);
    CHECK(!Decode(bb.data(), bb.size(), c));
    Lobby neg = ready;
    neg.wave = -1;
    const auto bn = Encode(neg);
    CHECK(!Decode(bn.data(), bn.size(), c));
    big.wave = kMaxLobbyWave;
    const auto bm = Encode(big);
    CHECK(Decode(bm.data(), bm.size(), c) && c.wave == kMaxLobbyWave);
    // A protocol 9 Lobby (no wave at its end) is short now.
    std::vector<uint8_t> old9 = br;
    old9.resize(old9.size() - 4);
    CHECK(!Decode(old9.data(), old9.size(), c));
  }
  {  // Protocol 9: a link that can be picked up again.
    Link a{0xC0FFEE01u};
    const auto b = Encode(a);
    Link c;
    CHECK(PeekType(b.data(), b.size()) == Type::Link);
    CHECK(Decode(b.data(), b.size(), c) && c.link == 0xC0FFEE01u);
    CHECK(Truncations<Link>(b));
    const auto none = Encode(Link{});
    CHECK(Decode(none.data(), none.size(), c) && c.link == 0);
  }
  {  // Protocol 9: every enemy alive on the host.
    Roster a;
    a.epoch = 3;
    a.ids = {1, 2, 7, 300};
    const auto b = Encode(a);
    Roster c;
    CHECK(PeekType(b.data(), b.size()) == Type::Roster);
    CHECK(Decode(b.data(), b.size(), c) && c.flags == kRosterLast && c.epoch == 3 && c.ids == a.ids);
    CHECK(Truncations<Roster>(b));
    const auto none = Encode(Roster{});
    CHECK(Decode(none.data(), none.size(), c) && c.ids.empty() && c.epoch == 0 && c.flags == kRosterLast);
    // More ids than fit are cut by the encoder; an id of 0 and unknown flags are malformed.
    Roster big;
    for (uint16_t i = 1; i <= 300; ++i) big.ids.push_back(i);
    const auto bb = Encode(big);
    CHECK(Decode(bb.data(), bb.size(), c) && c.ids.size() == kMaxRosterIds && c.ids.back() == kMaxRosterIds);
    Roster zero;
    zero.ids = {4, 0};
    const auto bz = Encode(zero);
    CHECK(!Decode(bz.data(), bz.size(), c));
    std::vector<uint8_t> bad = b;
    bad[5] = 2;
    CHECK(!Decode(bad.data(), bad.size(), c));
    bad[5] = 0;  // "more follows"
    CHECK(Decode(bad.data(), bad.size(), c) && c.flags == 0);
  }
  {  // Protocol 9: where Elizabeth is.
    Companion a;
    a.time_ms = 4242;
    a.flags = kCompanionThere | kCompanionBusy;
    a.section = 1;
    a.loc[0] = -6452;
    a.loc[1] = 884.5f;
    a.loc[2] = 11815;
    a.yaw = -16384;
    a.vel[0] = 300;
    a.vel[2] = -5.5f;
    const auto b = Encode(a);
    Companion c;
    CHECK(PeekType(b.data(), b.size()) == Type::Companion);
    CHECK(Decode(b.data(), b.size(), c) && c.time_ms == 4242 && c.flags == 3 && c.section == 1 &&
          c.loc[0] == -6452 && c.loc[1] == 884.5f && c.loc[2] == 11815 && c.yaw == -16384 && c.vel[0] == 300 &&
          c.vel[1] == 0 && c.vel[2] == -5.5f);
    CHECK(Truncations<Companion>(b));
    const auto none = Encode(Companion{});
    CHECK(Decode(none.data(), none.size(), c) && c.flags == 0 && c.section == -1);
    Companion odd = a;
    odd.flags = static_cast<uint8_t>(kCompanionKnownFlags + 1);
    const auto bo = Encode(odd);
    CHECK(!Decode(bo.data(), bo.size(), c));
    odd = a;
    odd.section = -2;
    const auto bs = Encode(odd);
    CHECK(!Decode(bs.data(), bs.size(), c));
    odd = a;
    odd.loc[1] = std::nanf("");
    const auto bn = Encode(odd);
    CHECK(!Decode(bn.data(), bn.size(), c));
    odd = a;
    odd.vel[0] = std::numeric_limits<float>::infinity();
    const auto bv = Encode(odd);
    CHECK(!Decode(bv.data(), bv.size(), c));
  }
  {  // Protocol 9: what Elizabeth threw.
    Toss a;
    a.seq = 12;
    a.kind = TossKind::Salts;
    a.stage = TossStage::Caught;
    a.amount = 50;
    a.time_ms = 777;
    const auto b = Encode(a);
    Toss c;
    CHECK(PeekType(b.data(), b.size()) == Type::Toss);
    CHECK(Decode(b.data(), b.size(), c) && c.seq == 12 && c.kind == TossKind::Salts && c.stage == TossStage::Caught &&
          c.amount == 50 && c.time_ms == 777);
    CHECK(Truncations<Toss>(b));
    Toss odd = a;
    odd.kind = static_cast<TossKind>(kLastTossKind + 1);
    const auto bk = Encode(odd);
    CHECK(!Decode(bk.data(), bk.size(), c));
    odd = a;
    odd.stage = static_cast<TossStage>(0);
    const auto b0 = Encode(odd);
    CHECK(!Decode(b0.data(), b0.size(), c));
    odd.stage = static_cast<TossStage>(kLastTossStage + 1);
    const auto b4 = Encode(odd);
    CHECK(!Decode(b4.data(), b4.size(), c));
    odd = a;
    odd.kind = TossKind::Unknown;  // "she threw something the mod could not name" is allowed
    const auto bu = Encode(odd);
    CHECK(Decode(bu.data(), bu.size(), c) && c.kind == TossKind::Unknown);
  }
  {  // Protocol 9: how the player moves.
    State a;
    a.seq = 5;
    a.map = "DLCA_Master_P";
    a.has_pawn = true;
    a.loc[2] = 5380;
    a.physics = 4;
    a.move = kMoveRail | kMoveHook;
    const auto b = Encode(a);
    State c;
    CHECK(Decode(b.data(), b.size(), c) && c.seq == 5 && c.physics == 4 && c.move == (kMoveRail | kMoveHook) &&
          c.loc[2] == 5380);
    CHECK(Truncations<State>(b));
    const auto plain = Encode(State{});
    CHECK(Decode(plain.data(), plain.size(), c) && c.physics == 255 && c.move == 0);
    a.move = static_cast<uint8_t>(kMoveKnownFlags + 1);
    const auto bad = Encode(a);
    CHECK(!Decode(bad.data(), bad.size(), c));
  }
  {  // Which reader gets what.
    CHECK(QueueOf(Type::Hello) == Queue::None && QueueOf(Type::State) == Queue::None &&
          QueueOf(Type::Link) == Queue::None && QueueOf(Type::Reject) == Queue::None);
    CHECK(QueueOf(Type::EnemySpawn) == Queue::Combat && QueueOf(Type::Roster) == Queue::Combat &&
          QueueOf(Type::Hit) == Queue::Combat && QueueOf(Type::PlayerEvent) == Queue::Combat);
    CHECK(QueueOf(Type::Action) == Queue::Side && QueueOf(Type::Money) == Queue::Side &&
          QueueOf(Type::Place) == Queue::Side && QueueOf(Type::Lobby) == Queue::Side &&
          QueueOf(Type::Player) == Queue::Side);
    CHECK(QueueOf(Type::Companion) == Queue::Companion && QueueOf(Type::Toss) == Queue::Companion);
    CHECK(QueueOf(Type::EnemyAct) == Queue::Combat && QueueOf(Type::Turret) == Queue::World);
    static_assert(Type::Turret == static_cast<Type>(kLastType));
  }
  {  // Protocol 11: the rail spot rides on State, only with a rail.
    State a;
    a.seq = 9;
    a.has_pawn = true;
    a.move = kMoveRail;
    a.rail = "DLCA_ZEP_Skylines.TheWorld.PersistentLevel.XTBarSplineLoftNode_17";
    a.rail_dist = 812.5f;
    a.rail_speed = 1460.f;
    a.rail_section = 0;
    a.rail_point[0] = 49000.f;
    a.rail_point[2] = 6100.f;
    const auto b = Encode(a);
    State c;
    CHECK(Decode(b.data(), b.size(), c) && c.rail == a.rail && c.rail_dist == 812.5f && c.rail_speed == 1460.f &&
          c.rail_section == 0 && c.rail_point[0] == 49000.f && c.rail_point[2] == 6100.f);
    CHECK(Truncations<State>(b));
    // No rail: one byte more than protocol 10 (the empty string), and the fields stay default.
    State d;
    d.rail_dist = 5;  // not on the wire without a rail
    const auto e = Encode(d);
    State f;
    CHECK(Decode(e.data(), e.size(), f) && f.rail.empty() && f.rail_dist == 0 && f.rail_section == -1);
    CHECK(Truncations<State>(e));
    a.rail_section = -2;
    const auto bad = Encode(a);
    CHECK(!Decode(bad.data(), bad.size(), c));
    a.rail_section = 0;
    a.rail_point[1] = std::numeric_limits<float>::infinity();
    const auto inf = Encode(a);
    CHECK(!Decode(inf.data(), inf.size(), c));
  }
  {  // Protocol 11: possession on the joiner's game.
    EnemyAct a;
    a.kind = EnemyActKind::Released;
    a.id = 42;
    a.time_ms = 123456;
    const auto b = Encode(a);
    EnemyAct c;
    CHECK(PeekType(b.data(), b.size()) == Type::EnemyAct);
    CHECK(Decode(b.data(), b.size(), c) && c.kind == EnemyActKind::Released && c.id == 42 && c.time_ms == 123456);
    CHECK(Truncations<EnemyAct>(b));
    a.id = 0;
    const auto zero = Encode(a);
    CHECK(!Decode(zero.data(), zero.size(), c));
    a.id = 1;
    a.kind = static_cast<EnemyActKind>(kLastEnemyActKind + 1);
    const auto odd = Encode(a);
    CHECK(!Decode(odd.data(), odd.size(), c));
    a.kind = static_cast<EnemyActKind>(0);
    const auto none = Encode(a);
    CHECK(!Decode(none.data(), none.size(), c));
  }
  {  // Protocol 11: turrets.
    Turret a;
    a.path = "DLCA_BW_Balloon_A.TheWorld.PersistentLevel.XTurret_0";
    a.life = 3;
    a.damage = 250.5f;
    a.health = 749.5f;
    a.health_max = 1000.f;
    a.flags = kTurretDead | kTurretAlly;
    const auto b = Encode(a);
    Turret c;
    CHECK(PeekType(b.data(), b.size()) == Type::Turret);
    CHECK(Decode(b.data(), b.size(), c) && c.path == a.path && c.life == 3 && c.damage == 250.5f &&
          c.health == 749.5f && c.health_max == 1000.f && c.flags == (kTurretDead | kTurretAlly));
    CHECK(Truncations<Turret>(b));
    Turret bad = a;
    bad.damage = -1;
    auto bb = Encode(bad);
    CHECK(!Decode(bb.data(), bb.size(), c));
    bad = a;
    bad.flags = kTurretKnownFlags + 1;
    bb = Encode(bad);
    CHECK(!Decode(bb.data(), bb.size(), c));
    bad = a;
    bad.path.clear();
    bb = Encode(bad);
    CHECK(!Decode(bb.data(), bb.size(), c));
    bad = a;
    bad.health_max = -5;
    bb = Encode(bad);
    CHECK(!Decode(bb.data(), bb.size(), c));
  }
  {
    Hello h;
    CHECK(h.version == 11);
  }
  if (g_fail) {
    std::printf("%d check(s) failed\n", g_fail);
    return 1;
  }
  std::printf("protocol: all checks passed\n");
  return 0;
}
