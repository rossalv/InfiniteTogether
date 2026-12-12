// fakepeer: a stand-alone fake co-op player for testing the mod's networking with one game.
// It speaks the same protocol (src/net) and walks in a circle in the Clash in the Clouds hub.
//
//   fakepeer host [port]                  listen like a hosting player
//   fakepeer join <ip> [port]             connect to a host (e.g. the game on this PC)
//   options: --hash <sha256>  pretend to run a different exe (tests the rejection)
//            --seconds <n>    quit after n seconds (default: run until Ctrl+C)
//            --still          stand still instead of walking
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
      "options: --hash <sha256>  --seconds <n>  --still  --bind <ip> (host)");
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
  bool still = false;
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
  const float cx = 52119.2f, cy = -18276.6f, cz = 5380.5f, r = 400.0f;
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
