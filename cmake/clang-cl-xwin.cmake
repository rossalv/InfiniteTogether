# Cross-compile the mod on Linux with clang-cl + lld-link against the MSVC CRT and
# Windows SDK downloaded by xwin (https://github.com/Jake-Shadle/xwin).
#
#   xwin --accept-license --arch x86 splat --output ~/.local/share/xwin
#   cmake -S . -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/clang-cl-xwin.cmake
#   cmake --build build-linux
#   (cd build-linux && ctest --output-on-failure)   # tests run under Wine (32-bit)
#
# The Visual Studio build on Windows stays the reference build; this file is
# only used when passed explicitly and changes nothing for MSVC.

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_VERSION 10.0)
set(CMAKE_SYSTEM_PROCESSOR X86)

if(NOT XWIN_DIR)
  if(DEFINED ENV{XWIN_DIR})
    set(XWIN_DIR "$ENV{XWIN_DIR}")
  else()
    set(XWIN_DIR "$ENV{HOME}/.local/share/xwin")
  endif()
endif()
set(XWIN_DIR "${XWIN_DIR}" CACHE PATH "xwin splat output (crt/ and sdk/)")

find_program(CLANG_CL NAMES clang-cl clang-cl-19 clang-cl-18 PATHS /usr/lib/llvm-19/bin /usr/lib/llvm-18/bin REQUIRED)
find_program(LLD_LINK NAMES lld-link REQUIRED)
find_program(LLVM_LIB NAMES llvm-lib REQUIRED)
find_program(LLVM_RC  NAMES llvm-rc REQUIRED)
find_program(LLVM_MT  NAMES llvm-mt)

set(CMAKE_C_COMPILER   "${CLANG_CL}")
set(CMAKE_CXX_COMPILER "${CLANG_CL}")
set(CMAKE_C_COMPILER_TARGET   i686-pc-windows-msvc)
set(CMAKE_CXX_COMPILER_TARGET i686-pc-windows-msvc)
set(CMAKE_LINKER "${LLD_LINK}")
set(CMAKE_AR     "${LLVM_LIB}")
set(CMAKE_RC_COMPILER "${LLVM_RC}")
if(LLVM_MT)
  set(CMAKE_MT "${LLVM_MT}")
endif()

set(_xwin_inc
  "/imsvc${XWIN_DIR}/crt/include"
  "/imsvc${XWIN_DIR}/sdk/include/ucrt"
  "/imsvc${XWIN_DIR}/sdk/include/um"
  "/imsvc${XWIN_DIR}/sdk/include/shared")
string(JOIN " " _xwin_inc_str ${_xwin_inc})
# MSVC-like behaviour: report as a recent MSVC, keep the standard library's
# version check quiet, and do not treat clang's own extra warnings as noise.
# -Wshadow: MSVC /W4 reports a local hiding a local (C4456) or a global (C4459); clang-cl's /W4
# does not, so without it those warnings only showed in the MSVC build (0.14.0). MSVC's C4706
# (assignment in a condition, even in double parentheses) has no clang equivalent.
set(_cl_flags "${_xwin_inc_str} -fms-compatibility-version=19.38 -Wno-unused-command-line-argument -Wshadow")
# MinHook uses __stosb/__movsb, which MSVC declares implicitly.
set(CMAKE_C_FLAGS_INIT   "${_cl_flags} /FIintrin.h")
set(CMAKE_CXX_FLAGS_INIT "${_cl_flags} /EHsc")

set(_xwin_lib
  "/libpath:${XWIN_DIR}/crt/lib/x86"
  "/libpath:${XWIN_DIR}/sdk/lib/um/x86"
  "/libpath:${XWIN_DIR}/sdk/lib/ucrt/x86")
string(JOIN " " _xwin_lib_str ${_xwin_lib})
set(CMAKE_EXE_LINKER_FLAGS_INIT    "${_xwin_lib_str}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${_xwin_lib_str}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${_xwin_lib_str}")

# Run the 32-bit test programs under Wine.
find_program(WINE NAMES wine)
if(WINE)
  set(CMAKE_CROSSCOMPILING_EMULATOR "${WINE}")
endif()

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
