#include "game/arena.h"

#include <windows.h>

#include "core/log.h"
#include "core/safe_read.h"
#include "ue/objects.h"
#include "ue/reflection.h"

namespace it::game::arena {
namespace {

namespace obj = ue::objects;
namespace rf = ue::reflection;

struct Fields {
  int state = 0;  // 0 not tried, 1 ok, -1 missing (logged once)
  uintptr_t cls = 0;
  rf::Prop wave, waves, left, score, active;
  uint32_t active_mask = 0;
} g_f;

bool Resolve() {
  static int tries = 0;
  static ULONGLONG next = 0;
  if (g_f.state) return g_f.state > 0;
  const ULONGLONG now = GetTickCount64();
  if (now < next || !obj::Ready() || !rf::Ready()) return false;
  next = now + 2000;
  Fields f;
  f.cls = obj::FindByPath("XCore.XPlayerControllerSPChallenge", "Class");
  auto num = [&](const char* name, rf::Prop& p) {
    return rf::FindProp(f.cls, name, p) && p.type == "IntProperty" && p.elem_size == 4 && p.offset >= 0;
  };
  if (f.cls && num("CurrentWaveNumber", f.wave) && num("MaxWaveNumber", f.waves) &&
      num("NumberOfEnemiesLeft", f.left) && num("CurrentScore", f.score) &&
      rf::FindBool(f.cls, "bWaveIsActive", f.active, f.active_mask)) {
    f.state = 1;
    g_f = f;
    LOG_INFO("[arena] the game's wave counter: XPlayerControllerSPChallenge.CurrentWaveNumber +0x%X, "
             "MaxWaveNumber +0x%X, NumberOfEnemiesLeft +0x%X, bWaveIsActive +0x%X/0x%X",
             f.wave.offset, f.waves.offset, f.left.offset, f.active.offset, f.active_mask);
    return true;
  }
  if (++tries >= 10) {
    g_f.state = -1;
    LOG_WARN("[arena] XPlayerControllerSPChallenge's wave fields not found: the game's wave counter is not read");
  }
  return false;
}

}  // namespace

GameWave ReadGameWave(uintptr_t pc) {
  GameWave w;
  if (!pc || !Resolve() || !obj::IsValid(pc) || !rf::IsA(obj::ClassOf(pc), g_f.cls)) return w;
  int32_t wave = 0, waves = 0, left = 0, score = 0;
  uint32_t word = 0;
  const auto at = [&](const rf::Prop& p) { return pc + static_cast<uintptr_t>(p.offset); };
  if (!core::SafeRead(at(g_f.wave), wave) || !core::SafeRead(at(g_f.waves), waves) ||
      !core::SafeRead(at(g_f.left), left) || !core::SafeRead(at(g_f.score), score) ||
      !core::SafeRead(at(g_f.active), word))
    return w;
  // Anything outside what an arena can show is a controller that is going away: not known.
  if (wave < 0 || wave > 1000 || waves < 0 || waves > 1000 || left < 0 || left > 10000) return w;
  w.known = true;
  w.active = (word & g_f.active_mask) != 0;
  w.wave = wave;
  w.waves = waves;
  w.left = left;
  w.score = score;
  return w;
}

}  // namespace it::game::arena
