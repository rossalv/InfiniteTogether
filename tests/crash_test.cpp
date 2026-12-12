#include <windows.h>
#include <fstream>
#include <string>
#include "core/crash.h"
#include "core/log.h"

namespace {
bool RaiseTestException() {
  __try {
    RaiseException(0xE1234567, 0, 0, nullptr);
  } __except (GetExceptionCode() == 0xE1234567 ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
    return true;
  }
  return false;
}
}

int main() {
  using namespace it::core;
  log::Init(L"crash_test.log");
  crash::game = GetCurrentThreadId();
  crash::last = "test";
  bool caught = false;
  log::ForEach([&](const log::Line&) { caught = RaiseTestException(); });
  LOG_INFO("after test");
  std::ifstream file("crash_test.log");
  std::string start, record, end;
  std::getline(file, start);
  std::getline(file, record);
  std::getline(file, end);
  return caught && record.find("role=game code=0xE1234567 address=0x") != std::string::npos &&
         record.find("+0x") != std::string::npos && record.find("last=test") != std::string::npos &&
         end.find("after test") != std::string::npos ? 0 : 1;
}
