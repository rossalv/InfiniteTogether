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
    CHECK(Truncations<EnemySpawn>(b));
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
      a.enemies.push_back(e);
    }
    const auto b = Encode(a);
    CHECK(b.size() < 1200);
    CHECK(b.size() == 10 + kMaxEnemiesPerPacket * 43);  // header + 24 full entries
    EnemyStates c;
    CHECK(Decode(b.data(), b.size(), c));
    CHECK(c.time_ms == 123456 && c.enemies.size() == kMaxEnemiesPerPacket);
    CHECK(c.enemies[23].id == 23 && c.enemies[23].health == 517 && c.enemies[23].last_hit_seq == 1023);
    CHECK(c.enemies[23].yaw == -2300 && c.enemies[23].vel[0] == 150 && c.enemies[23].vel[1] == -57.5f &&
          c.enemies[23].vel[2] == 0);
    CHECK(c.enemies[23].flags == 3 && c.enemies[22].flags == 1);
    CHECK(Truncations<EnemyStates>(b));
    // Count over the limit is rejected (hand-patch the u8 count, then append a 25th entry).
    std::vector<uint8_t> over = b;
    over[9] = static_cast<uint8_t>(kMaxEnemiesPerPacket + 1);
    over.insert(over.end(), b.end() - 43, b.end());
    CHECK(!Decode(over.data(), over.size(), c));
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
    CHECK(Decode(b.data(), b.size(), c) && c.arena == "DLCA_BW" && c.wave == 1 && c.phase == 1 && c.enemies_left == 5);
    CHECK(Truncations<WaveState>(b));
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
      a.enemies.push_back(e);
    }
    const auto b = Encode(a);
    CHECK(b.size() < 1200);
    CHECK(b.size() == 10 + kMaxEnemiesPerPacket * 30);
    OwnedStates c;
    CHECK(PeekType(b.data(), b.size()) == Type::OwnedStates);
    CHECK(Decode(b.data(), b.size(), c));
    CHECK(c.time_ms == 98765 && c.enemies.size() == kMaxEnemiesPerPacket);
    CHECK(c.enemies[23].id == 123 && c.enemies[23].loc[0] == -6452 && c.enemies[23].loc[1] == 884.5f);
    CHECK(c.enemies[23].yaw == 16407 && c.enemies[23].vel[0] == -150 && c.enemies[23].vel[2] == 5.75f);
    CHECK(Truncations<OwnedStates>(b));
    std::vector<uint8_t> over = b;
    over[9] = static_cast<uint8_t>(kMaxEnemiesPerPacket + 1);
    over.insert(over.end(), b.end() - 30, b.end());
    CHECK(!Decode(over.data(), over.size(), c));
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
  {
    Hello h;
    CHECK(h.version == 6);
  }
  if (g_fail) {
    std::printf("%d check(s) failed\n", g_fail);
    return 1;
  }
  std::printf("protocol: all checks passed\n");
  return 0;
}
