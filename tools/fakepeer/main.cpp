// fakepeer: a stand-alone fake co-op player for testing the mod's networking with one game.
// It speaks the same protocol (src/net) and walks in a circle in the Clash in the Clouds hub.
//
//   fakepeer host [port]                  listen like a hosting player
//   fakepeer join <ip> [port]             connect to a host (e.g. the game on this PC)
//   options: --hash <sha256>  pretend to run a different exe (tests the rejection)
//            --seconds <n>    quit after n seconds (default: run until Ctrl+C)
//            --still          stand still instead of walking
//            --tour           stand, walk, stand, run back, stand, sprint a circle (tests the
//                             puppet's idle/walk/run/sprint clips and turning), repeating,
//                             600 units in front of where the other player first looked
//            --bind <ip>      host only: listen on this address (127.0.0.1 = this PC only)
//            --shoot <dmg>    join only (Phase 5): act as the client shooting the host's enemies:
//                             every --every ms send a Hit of <dmg> health damage on the alive
//                             enemy with the lowest net id; prints the host's enemy table
//            --every <ms>     time between hits (default 700)
//            --enemies <Archetype:n,...>   host only (Phase 5): act as the host of a wave with
//                             these enemies (archetype paths as the game logs them). They appear
//                             once the joined player has a pawn: the first stands still 350
//                             units in front of where that player looked (shoot it), the others
//                             walk circles 900 units ahead. Client hits are applied and acked;
//                             lethal ones kill. --hp <n> sets their health (default 300)
//            --kill-every <s> host only: the host kills one alive enemy every s seconds
//            --target-client <n> host only: the first n enemies target the client (may shoot it)
//            --at <x,y,z>     stand still at this point (e.g. next to the host's enemies)
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <algorithm>

#include "core/version.h"
#include "net/net.h"

namespace {

void Usage() {
  std::puts(
      "usage: fakepeer host [port]\n"
      "       fakepeer join <ip> [port]\n"
      "options: --hash <sha256>  --seconds <n>  --still  --tour  --bind <ip> (host)\n"
      "         --shoot <dmg> --every <ms> (join: hit the host's enemies)\n"
      "         --enemies <Arch:n,...> --hp <n> --kill-every <s> --target-client <n> (host: run a fake wave)");
}

}  // namespace

int main(int argc, char** argv) {
  using namespace it;
  if (argc < 2) {
    Usage();
    return 2;
  }
  const std::string mode = argv[1];
  std::string ip;
  uint16_t port = net::kDefaultPort;
  std::string hash = core::kExpectedExeSha256;
  int seconds = 0;
  bool still = false, tour = false;
  bool has_at = false;
  float at[3] = {};
  float shoot = 0;
  int every_ms = 700;
  std::string bind;  // host only: "" = all interfaces
  std::string enemy_spec;
  float enemy_hp = 300;
  int kill_every = 0;
  int target_client = 0;

  int i = 2;
  if (mode == "join") {
    if (argc < 3) {
      Usage();
      return 2;
    }
    ip = argv[i++];
  } else if (mode != "host") {
    Usage();
    return 2;
  }
  if (i < argc && argv[i][0] != '-') port = static_cast<uint16_t>(std::atoi(argv[i++]));
  for (; i < argc; ++i) {
    if (!std::strcmp(argv[i], "--hash") && i + 1 < argc) hash = argv[++i];
    else if (!std::strcmp(argv[i], "--bind") && i + 1 < argc) bind = argv[++i];
    else if (!std::strcmp(argv[i], "--seconds") && i + 1 < argc) seconds = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--still")) still = true;
    else if (!std::strcmp(argv[i], "--at") && i + 1 < argc &&
             sscanf_s(argv[++i], "%f,%f,%f", &at[0], &at[1], &at[2]) == 3) has_at = true;
    else if (!std::strcmp(argv[i], "--tour")) tour = true;
    else if (!std::strcmp(argv[i], "--shoot") && i + 1 < argc) shoot = static_cast<float>(std::atof(argv[++i]));
    else if (!std::strcmp(argv[i], "--every") && i + 1 < argc) every_ms = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--enemies") && i + 1 < argc) enemy_spec = argv[++i];
    else if (!std::strcmp(argv[i], "--hp") && i + 1 < argc) enemy_hp = static_cast<float>(std::atof(argv[++i]));
    else if (!std::strcmp(argv[i], "--kill-every") && i + 1 < argc) kill_every = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--target-client") && i + 1 < argc) target_client = std::atoi(argv[++i]);
    else {
      Usage();
      return 2;
    }
  }

  if (!net::Start({core::kModVersion, hash})) {
    std::fprintf(stderr, "ENet failed to initialize\n");
    return 1;
  }
  if (mode == "host") net::Host(port, bind);
  else net::Join(ip, port);

  // Walk a 400-unit circle around a point in the CitC hub, ~3.3 s per lap.
  float cx = 52119.2f, cy = -18276.6f, cz = 5380.5f;
  const float r = 400.0f;
  bool centred = false;
  const ULONGLONG start = GetTickCount64();
  ULONGLONG next_print = start + 1000;
  int exit_code = 0;
  // --shoot: the host's enemies as last reported.
  struct Seen {
    std::string archetype;
    float health = 0, health_max = 0, loc[3] = {};
    bool alive = true;
    uint32_t acked = 0;
  };
  std::map<uint16_t, Seen> enemies;
  uint32_t hit_seq = 0, hits_sent = 0, deaths = 0;
  ULONGLONG next_hit = start + 3000;
  // --enemies: our own fake wave (host mode).
  struct Fake {
    uint16_t id = 0;
    std::string archetype;
    uint16_t order = 0;
    float health = 0, loc[3] = {};
    int32_t yaw = 0;
    uint32_t acked = 0;
    bool alive = true;
  };
  std::vector<Fake> wave;
  bool wave_started = false;
  float wave_c[3] = {}, wave_front[3] = {}, wave_face = 0;
  uint32_t wave_session = 0;
  ULONGLONG next_states = 0, next_kill = 0;
  if (!enemy_spec.empty()) {
    std::map<std::string, uint16_t> order;
    size_t pos = 0;
    while (pos < enemy_spec.size()) {
      size_t end = enemy_spec.find(',', pos);
      if (end == std::string::npos) end = enemy_spec.size();
      const std::string item = enemy_spec.substr(pos, end - pos);
      const size_t colon = item.rfind(':');
      const std::string arch = item.substr(0, colon);
      const int n = colon == std::string::npos ? 1 : std::atoi(item.c_str() + colon + 1);
      for (int k = 0; k < n; ++k) {
        Fake f;
        f.id = static_cast<uint16_t>(wave.size() + 1);
        f.archetype = arch;
        f.order = order[arch]++;
        f.health = enemy_hp;
        wave.push_back(f);
      }
      pos = end + 1;
    }
    std::printf("fake wave: %zu enemies, %.0f hp each\n", wave.size(), enemy_hp);
  }
  for (;;) {
    const ULONGLONG now = GetTickCount64();
    for (const auto& m : net::TakeGame()) {
      namespace p = net::proto;
      const auto type = p::PeekType(m.data(), m.size());
      if (type == p::Type::EnemySpawn) {
        p::EnemySpawn e;
        if (!p::Decode(m.data(), m.size(), e)) continue;
        Seen& x = enemies[e.id];
        x.archetype = e.archetype;
        x.health_max = e.health_max;
        x.alive = true;
        std::memcpy(x.loc, e.loc, sizeof(x.loc));
        std::printf("spawn  #%u %s (#%u) at (%.0f, %.0f, %.0f) max %.0f\n", e.id, e.archetype.c_str(),
                    e.order, e.loc[0], e.loc[1], e.loc[2], e.health_max);
      } else if (type == p::Type::EnemyStates) {
        p::EnemyStates b;
        if (!p::Decode(m.data(), m.size(), b)) continue;
        for (const auto& e : b.enemies) {
          Seen& x = enemies[e.id];
          if (x.health != e.health || x.acked != e.last_hit_seq)
            std::printf("state  #%u health %.0f shield %.0f acked hit %u\n", e.id, e.health, e.shield,
                        e.last_hit_seq);
          x.health = e.health;
          x.acked = e.last_hit_seq;
          std::memcpy(x.loc, e.loc, sizeof(x.loc));
        }
      } else if (type == p::Type::EnemyDeath) {
        p::EnemyDeath d;
        if (!p::Decode(m.data(), m.size(), d)) continue;
        enemies[d.id].alive = false;
        ++deaths;
        std::printf("death  #%u killer %s\n", d.id, d.killer == 1 ? "client (us)" : d.killer == 0 ? "host" : "other");
      } else if (type == p::Type::Hit && !wave.empty()) {
        p::Hit h;
        if (!p::Decode(m.data(), m.size(), h)) continue;
        for (Fake& f : wave) {
          if (f.id != h.id) continue;
          f.acked = std::max(f.acked, h.seq);
          if (!f.alive) {
            std::printf("hit    #%u on #%u refused: dead\n", h.seq, h.id);
            break;
          }
          f.health -= h.health_damage + h.shield_damage;
          std::printf("hit    #%u on #%u: %.0f + %.0f shield -> health %.0f\n", h.seq, h.id,
                      h.health_damage, h.shield_damage, f.health);
          if (f.health <= 0) {
            f.alive = false;
            p::EnemyDeath d;
            d.id = f.id;
            d.killer = 1;
            net::SendGame(p::Encode(d), true);
            std::printf("death  #%u killed by the client\n", f.id);
          }
          break;
        }
      } else if (type == p::Type::WaveState) {
        p::WaveState w;
        if (p::Decode(m.data(), m.size(), w))
          std::printf("wave   %s %d phase %u left %d\n", w.arena.c_str(), w.wave, w.phase, w.enemies_left);
      }
    }
    if (!wave.empty()) {
      namespace p = net::proto;
      const net::Status st = net::GetStatus();
      const bool connected = st.phase == net::Phase::Connected;
      if (connected && st.session != wave_session && wave_started) {  // a rejoin: announce again
        wave_session = st.session;
        for (const Fake& f : wave) {
          if (!f.alive) continue;
          p::EnemySpawn e;
          e.id = f.id; e.archetype = f.archetype; e.order = f.order;
          std::memcpy(e.loc, f.loc, sizeof(e.loc));
          e.yaw = f.yaw; e.health_max = enemy_hp;
          net::SendGame(p::Encode(e), true);
        }
      }
      if (connected && !wave_started && st.has_remote && st.remote.has_pawn) {
        wave_started = true;
        wave_session = st.session;
        wave_face = static_cast<float>(st.remote.rot[1] & 0xFFFF) / 65536.0f * 6.28318f;
        for (int k = 0; k < 3; ++k) wave_front[k] = wave_c[k] = st.remote.loc[k];
        wave_front[0] += 350.0f * std::cos(wave_face);
        wave_front[1] += 350.0f * std::sin(wave_face);
        wave_c[0] += 900.0f * std::cos(wave_face);
        wave_c[1] += 900.0f * std::sin(wave_face);
        for (Fake& f : wave) {
          p::EnemySpawn e;
          e.id = f.id; e.archetype = f.archetype; e.order = f.order;
          std::memcpy(f.loc, f.id == 1 ? wave_front : wave_c, sizeof(f.loc));
          std::memcpy(e.loc, f.loc, sizeof(e.loc));
          e.health_max = enemy_hp;
          net::SendGame(p::Encode(e), true);
          std::printf("spawn  #%u %s #%u\n", f.id, f.archetype.c_str(), f.order);
        }
        next_kill = now + static_cast<ULONGLONG>(kill_every) * 1000;
      }
      if (wave_started && connected && now >= next_states) {
        next_states = now + 50;
        p::EnemyStates b;
        b.time_ms = net::NowMs();
        const float tt = static_cast<float>(now - start) / 1000.0f;
        for (Fake& f : wave) {
          if (!f.alive) continue;
          if (f.id == 1) {  // stands still, facing the player
            std::memcpy(f.loc, wave_front, sizeof(f.loc));
            f.yaw = static_cast<int32_t>((wave_face + 3.14159f) / 6.28318f * 65536.0f) & 0xFFFF;
          } else {  // circles of 250 units at ~150 u/s, spread around
            const float a = tt * 0.6f + static_cast<float>(f.id) * 1.3f;
            f.loc[0] = wave_c[0] + 250.0f * std::cos(a);
            f.loc[1] = wave_c[1] + 250.0f * std::sin(a);
            f.loc[2] = wave_c[2];
            f.yaw = static_cast<int32_t>((a + 1.5708f) / 6.28318f * 65536.0f) & 0xFFFF;
          }
          p::EnemyEntry en;
          en.id = f.id;
          std::memcpy(en.loc, f.loc, sizeof(en.loc));
          en.yaw = f.yaw;
          en.health = f.health;
          en.flags = p::kEnemyAlive;
          if (f.id <= target_client) en.flags |= p::kEnemyTargetsClient;
          en.last_hit_seq = f.acked;
          b.enemies.push_back(en);
        }
        if (!b.enemies.empty()) net::SendGame(p::Encode(b), false);
      }
      if (wave_started && kill_every > 0 && now >= next_kill) {
        next_kill = now + static_cast<ULONGLONG>(kill_every) * 1000;
        for (Fake& f : wave) {
          if (!f.alive || f.id == 1) continue;  // #1 is the shooting target
          f.alive = false;
          p::EnemyDeath d;
          d.id = f.id;
          d.killer = 0;
          net::SendGame(p::Encode(d), true);
          std::printf("death  #%u killed by the host\n", f.id);
          break;
        }
      }
    }
    if (shoot > 0 && now >= next_hit) {
      next_hit = now + static_cast<ULONGLONG>(every_ms > 50 ? every_ms : 50);
      for (auto& [id, x] : enemies) {
        if (!x.alive) continue;
        net::proto::Hit h;
        h.seq = ++hit_seq;
        h.id = id;
        h.health_damage = shoot;
        h.flags = x.health > 0 && x.health <= shoot ? 1 : 0;
        net::SendGame(net::proto::Encode(h), true);
        ++hits_sent;
        std::printf("hit    #%u on #%u for %.0f (host showed %.0f)\n", h.seq, id, shoot, x.health);
        break;
      }
    }
    const float t = still ? 0.0f : static_cast<float>(now - start) / 1000.0f * 1.9f;
    net::proto::State s;
    s.has_pawn = true;
    s.map = "DLCA_Master_P";
    s.section = 0;
    s.time_ms = net::NowMs();
    s.loc[0] = cx + r * std::cos(t);
    s.loc[1] = cy + r * std::sin(t);
    s.loc[2] = cz;
    if (has_at) std::memcpy(s.loc, at, sizeof(s.loc));
    // Face along the circle: yaw = angle + 90 deg, in UE units.
    s.rot[1] = static_cast<int32_t>((t + 1.5708f) / 6.28318f * 65536.0f) & 0xFFFF;
    if (tour && !centred) {
      const net::Status st0 = net::GetStatus();
      if (st0.has_remote && st0.remote.has_pawn) {
        const float a = static_cast<float>(st0.remote.rot[1] & 0xFFFF) / 65536.0f * 6.28318f;
        cx = st0.remote.loc[0] + 600.0f * std::cos(a);
        cy = st0.remote.loc[1] + 600.0f * std::sin(a) + r;  // the straight part runs through it
        cz = st0.remote.loc[2];
        centred = true;
        std::printf("tour centred at (%.0f, %.0f, %.0f)\n", cx, cy, cz);
      }
    }
    if (tour) {
      // 2 s stand, 3 s walk +X at 180 u/s, 1 s stand, 1.2 s run -X at 450 u/s (back to the
      // start), 1 s stand, then one 400-unit circle at 750 u/s (3.35 s). Yaw = look direction.
      const float tt = std::fmod(static_cast<float>(now - start) / 1000.0f, 11.55f);
      float x = cx, y = cy - r;
      float yaw_deg = 90.0f;
      if (tt < 2.0f) {
      } else if (tt < 5.0f) {
        x += 180.0f * (tt - 2.0f); yaw_deg = 0.0f;
      } else if (tt < 6.0f) {
        x += 540.0f; yaw_deg = 0.0f;
      } else if (tt < 7.2f) {
        x += 540.0f - 450.0f * (tt - 6.0f); yaw_deg = 180.0f;
      } else if (tt < 8.2f) {
        yaw_deg = 180.0f;
      } else {
        const float a = -1.5708f + (tt - 8.2f) * 750.0f / r;  // start at (cx, cy - r)
        x = cx + r * std::cos(a); y = cy + r * std::sin(a);
        yaw_deg = a * 57.2958f + 90.0f;
      }
      s.loc[0] = x - 270.0f;  // the straight part is centred on the point in front
      s.loc[1] = y;
      s.loc[2] = cz;
      s.rot[1] = static_cast<int32_t>(yaw_deg / 360.0f * 65536.0f) & 0xFFFF;
    }
    s.health = s.health_max = 1600.0f;
    net::SetLocalState(s);

    if (now >= next_print) {
      next_print += 1000;
      const net::Status st = net::GetStatus();
      std::printf("[%5.1fs] %-10s %s | ping %u ms | sent %u recv %u",
                  static_cast<double>(now - start) / 1000.0, net::PhaseName(st.phase),
                  st.detail.c_str(), st.ping_ms, st.sent, st.received);
      if (st.has_remote)
        std::printf(" | remote %s pos (%.0f, %.0f, %.0f) yaw %.0f hp %.0f/%.0f age %u ms",
                    st.remote.map.c_str(), st.remote.loc[0], st.remote.loc[1], st.remote.loc[2],
                    (st.remote.rot[1] & 0xFFFF) * 360.0 / 65536.0, st.remote.health,
                    st.remote.health_max, st.remote_age_ms);
      if (shoot > 0 || !enemies.empty())
        std::printf(" | enemies %zu, deaths %u, hits sent %u", enemies.size(), deaths, hits_sent);
      std::printf("\n");
      std::fflush(stdout);
      if (st.phase == net::Phase::Error && mode == "join") exit_code = 3;
    }
    if (seconds && now - start >= static_cast<ULONGLONG>(seconds) * 1000) break;
    Sleep(10);
  }
  net::Shutdown();
  return exit_code;
}
