// Skylines, hooks, jumps and falls (game/rails.h).
#include <cstdio>
#include <cstdlib>

#include "game/rails.h"

namespace rails = it::game::rails;
namespace proto = it::net::proto;
using rails::Pose;

static int g_failed = 0;
#define CHECK(c)                                         \
  do {                                                   \
    if (!(c)) {                                          \
      std::printf("FAILED line %d: %s\n", __LINE__, #c); \
      ++g_failed;                                        \
    }                                                    \
  } while (0)

int main() {
  // What the sender judges.
  CHECK(rails::MoveOf("PHYS_Walking", "", false) == 0);
  CHECK(rails::MoveOf("PHYS_Walking", "", true) == proto::kMoveCrouched);
  CHECK(rails::MoveOf("PHYS_Falling", "", false) == proto::kMoveAir);
  CHECK(rails::MoveOf("PHYS_Falling", "", true) == (proto::kMoveAir | proto::kMoveCrouched));
  CHECK(rails::MoveOf("PHYS_SkyLine", "", false) == proto::kMoveRail);
  CHECK(rails::MoveOf("PHYS_TBar", "", true) == proto::kMoveRail);  // no crouch on a rail
  CHECK(rails::MoveOf("PHYS_Rail", "", false) == proto::kMoveRail);
  CHECK(rails::MoveOf("PHYS_FreightHook", "", false) == proto::kMoveHook);
  CHECK(rails::MoveOf("PHYS_Custom", "XTBarSpline_3", false) == proto::kMoveRail);  // by what it hangs from
  CHECK(rails::MoveOf("PHYS_Interpolating", "XFreightHook_12", false) == proto::kMoveHook);
  CHECK(rails::MoveOf("PHYS_Walking", "Railing_7", false) == 0);  // a railing is not a rail
  CHECK(rails::MoveOf("PHYS_Walking", "StaticMeshActor_120", false) == 0);
  CHECK(rails::MoveOf("", "", false) == 0 && rails::MoveOf("?", "", false) == 0);

  {  // A ride: on, a gap of one odd sample, off into the air, landing.
    rails::PoseFilter f;
    uint32_t t = 0;
    CHECK(f.Step(0, t) == Pose::Ground);
    CHECK(f.Step(proto::kMoveRail, t += 50) == Pose::Hang);  // at once
    CHECK(f.Step(0, t += 50) == Pose::Hang);                 // one odd sample: kept
    CHECK(f.Step(proto::kMoveRail, t += 50) == Pose::Hang);
    CHECK(f.Step(proto::kMoveAir, t += 50) == Pose::Hang);   // dropping off (t = 200)
    CHECK(f.Step(proto::kMoveAir, t += 50) == Pose::Hang);
    CHECK(f.Step(proto::kMoveAir, t += 60) == Pose::Hang);   // 110 ms off the rail
    CHECK(f.Step(proto::kMoveAir, t += 50) == Pose::Fall);   // 160 ms: falling at once (no kAirMs wait)
    CHECK(f.Step(proto::kMoveAir, t += 500) == Pose::Fall);
    CHECK(f.Step(0, t += 50) == Pose::Fall);                 // landed...
    CHECK(f.Step(0, t += 50) == Pose::Fall);
    CHECK(f.Step(0, t += 60) == Pose::Fall);                 // 110 ms
    CHECK(f.Step(0, t += 50) == Pose::Ground);               // ...for kLeaveMs (160 ms)
  }
  {  // A hop stays a walk; a longer jump falls after kAirMs.
    rails::PoseFilter f;
    uint32_t t = 1000;
    CHECK(f.Step(proto::kMoveAir, t) == Pose::Ground);
    CHECK(f.Step(proto::kMoveAir, t += 200) == Pose::Ground);
    CHECK(f.Step(0, t += 50) == Pose::Ground);
    CHECK(f.Step(proto::kMoveAir, t += 50) == Pose::Ground);  // a new jump: its own clock
    CHECK(f.Step(proto::kMoveAir, t += 200) == Pose::Ground);
    CHECK(f.Step(proto::kMoveAir, t += 60) == Pose::Fall);
  }
  {  // From a fall onto a rail (a jump onto a skyline): at once.
    rails::PoseFilter f;
    uint32_t t = 0;
    f.Step(proto::kMoveAir, t);
    CHECK(f.Step(proto::kMoveAir, t += 300) == Pose::Fall);
    CHECK(f.Step(proto::kMoveRail, t += 50) == Pose::Hang);
    CHECK(f.Step(proto::kMoveHook, t += 50) == Pose::Hang);   // rail to hook: still hanging
    CHECK(f.Step(proto::kMoveCrouched, t += 50) == Pose::Hang);
    CHECK(f.Step(proto::kMoveCrouched, t += 200) == Pose::Ground);  // off and crouched: ground
  }
  CHECK(std::string(rails::PoseName(Pose::Hang)).find("skyline") != std::string::npos);

  if (g_failed) {
    std::printf("rails_test: %d check(s) FAILED\n", g_failed);
    return EXIT_FAILURE;
  }
  std::printf("rails_test: all checks passed\n");
  return EXIT_SUCCESS;
}
