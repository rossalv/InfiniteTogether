// Tests for core/copy.h (the file names of a second copy of the game on one PC) and the pure
// part of game/focus.h (when a copy in the background keeps running).
#include <cstdio>
#include <string>

#include "core/copy.h"
#include "game/focus.h"

namespace {
int g_failed = 0;
void Check(bool ok, const char* what, int line) {
  if (ok) return;
  ++g_failed;
  std::printf("FAIL line %d: %s\n", line, what);
}
#define CHECK(x) Check((x), #x, __LINE__)

namespace cp = it::core::copy;
}  // namespace

int main() {
  // The first copy keeps the names every install has had: nothing changes for a player.
  CHECK(cp::FileName(1, L"log") == L"InfiniteTogether.log");
  CHECK(cp::FileName(1, L"ini") == L"InfiniteTogether.ini");
  CHECK(cp::FileName(1, L"cmd") == L"InfiniteTogether.cmd");
  // Further copies get files of their own.
  CHECK(cp::FileName(2, L"log") == L"InfiniteTogether.2.log");
  CHECK(cp::FileName(2, L"cmd") == L"InfiniteTogether.2.cmd");
  CHECK(cp::FileName(cp::kMaxCopies, L"ini") ==
        L"InfiniteTogether." + std::to_wstring(cp::kMaxCopies) + L".ini");
  // No slot, no file (the caller then runs without a log and without commands).
  CHECK(cp::FileName(0, L"log").empty());
  CHECK(cp::FileName(-1, L"log").empty());
  CHECK(cp::FileName(cp::kMaxCopies + 1, L"log").empty());
  CHECK(cp::FileName(1, L"").empty());
  // One digit per copy: the uninstaller lists these names one by one (scripts/common.ps1).
  CHECK(cp::kMaxCopies >= 2 && cp::kMaxCopies <= 9);

  // Each copy has its own mutex name, and they differ.
  CHECK(cp::MutexName(1) == L"InfiniteTogether.Copy.1");
  CHECK(cp::MutexName(2) == L"InfiniteTogether.Copy.2");
  CHECK(cp::MutexName(1) != cp::MutexName(2));
  CHECK(cp::MutexName(0).empty() && cp::MutexName(cp::kMaxCopies + 1).empty());

  // game/focus.h: when the game is kept running in the background.
  namespace fc = it::game::focus;
  CHECK(!fc::Want(fc::kAuto, false));   // one copy: the game pauses as it always did
  CHECK(fc::Want(fc::kAuto, true));     // two copies: the one in the background keeps running
  CHECK(!fc::Want(fc::kNever, true));   // switched off
  CHECK(fc::Want(fc::kAlways, false));  // forced on, for a test with one copy
  CHECK(!fc::Want(7, false) && !fc::Want(-1, true));  // an unknown mode changes nothing

  if (g_failed) return 1;
  std::puts("copy: all checks passed");
  return 0;
}
