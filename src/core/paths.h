#pragma once
#include <windows.h>

#include <string>

namespace it::core::paths {

void SetModule(HMODULE self);
HMODULE Self();
std::wstring SelfDir();      // folder containing our dinput8.dll (no trailing slash)
std::wstring HostExePath();  // full path of the process exe
std::wstring HostExeName();  // file name only, e.g. BioShockInfinite.exe

// The mod's own files, next to the DLL. A second copy of the game on this PC (core/copy.h)
// gets a log and a command file of its own (InfiniteTogether.2.log, InfiniteTogether.2.cmd).
// Not for DllMain (they ask which copy we are).
std::wstring LogPath();  // empty for a copy without a slot: it runs without a log file
std::wstring CmdPath();  // the developer command file (game/devcmd.h); empty without a slot
// The settings. Every copy shares InfiniteTogether.ini, unless copy N has a file of its own,
// InfiniteTogether.N.ini, at its first read: then it reads and writes only that one.
std::wstring IniPath();

std::string Narrow(const std::wstring& w);  // UTF-16 -> UTF-8

}  // namespace it::core::paths
