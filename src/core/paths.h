#pragma once
#include <windows.h>

#include <string>

namespace it::core::paths {

void SetModule(HMODULE self);
HMODULE Self();
std::wstring SelfDir();      // folder containing our dinput8.dll (no trailing slash)
std::wstring HostExePath();  // full path of the process exe
std::wstring HostExeName();  // file name only, e.g. BioShockInfinite.exe

std::string Narrow(const std::wstring& w);  // UTF-16 -> UTF-8

}  // namespace it::core::paths
