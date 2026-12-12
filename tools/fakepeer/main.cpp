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
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "core/version.h"
#include "net/net.h"

namespace {

void Usage() {
  std::puts(
      "usage: fakepeer host [port]\n"
      "       fakepeer join <ip> [port]\n"
      "options: --hash <sha256>  --seconds <n>  --still  --tour  --bind <ip> (host)");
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
  std::string bind;  // host only: "" = all interfaces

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
    else if (!std::strcmp(argv[i], "--tour")) tour = true;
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
  for (;;) {
    const ULONGLONG now = GetTickCount64();
    const float t = still ? 0.0f : static_cast<float>(now - start) / 1000.0f * 1.9f;
    net::proto::State s;
    s.has_pawn = true;
    s.map = "DLCA_Master_P";
    s.section = 0;
    s.time_ms = net::NowMs();
    s.loc[0] = cx + r * std::cos(t);
    s.loc[1] = cy + r * std::sin(t);
    s.loc[2] = cz;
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
