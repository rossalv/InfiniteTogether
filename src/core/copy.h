#pragma once
#include <string>
#include <string_view>

// Which copy of the game on this PC we are (0.11.2). The game itself lets a second copy start
// with -AllowMultipleInstances on its command line (its own switch, see PLAN.md "Two copies on
// one PC"). Both copies then load the same dinput8.dll from the same folder, so each copy needs
// files of its own: copy 1 keeps the plain names, copy 2 gets InfiniteTogether.2.log and so on.
//
// This is a test set-up for one person on one PC. Nothing here touches the game: the copy
// number comes from a named mutex of our own.
namespace it::core::copy {

// Copies that get files of their own. A copy beyond that runs without a log and without the
// developer command file (as every second copy did before 0.11.2). scripts/common.ps1 lists
// the same file names for the uninstaller: keep the two in step.
inline constexpr int kMaxCopies = 4;

// Pure. The file name of one of the mod's files for a copy: ("log", 1) -> InfiniteTogether.log,
// ("log", 2) -> InfiniteTogether.2.log. Empty for a copy without a slot (0 or > kMaxCopies).
inline std::wstring FileName(int copy, std::wstring_view ext) {
  if (copy < 1 || copy > kMaxCopies || ext.empty()) return {};
  std::wstring name = L"InfiniteTogether.";
  if (copy > 1) {
    name += static_cast<wchar_t>(L'0' + copy);
    name += L'.';
  }
  name += ext;
  return name;
}

// Pure. The name of the mutex that marks a running copy.
inline std::wstring MutexName(int copy) {
  if (copy < 1 || copy > kMaxCopies) return {};
  std::wstring name = L"InfiniteTogether.Copy.";
  name += static_cast<wchar_t>(L'0' + copy);
  return name;
}

// 1 for the first copy of the game running on this PC, 2 for the second, up to kMaxCopies;
// 0 when every slot is taken. Decided at the first call and kept for the life of the process
// (a slot is free again when its copy exits). Not for DllMain: call it from the init thread on.
int Index();

// Another copy of the game with the mod is running on this PC right now. Cheap (a few
// OpenMutex calls): fine once a second, not per frame.
bool OthersRunning();

}  // namespace it::core::copy
