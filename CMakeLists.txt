cmake_minimum_required(VERSION 3.24)
project(InfiniteTogether LANGUAGES C CXX)

# BioShockInfinite.exe (Legacy Edition) is 32-bit: the DLL must be too.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "Configure for 32-bit: cmake -S . -B build -A Win32")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Static CRT so the DLL has no runtime dependency of its own.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# ---------------------------------------------------------------------------
# Third-party (pinned tags). Populated manually so we control what gets built.
# ---------------------------------------------------------------------------
include(FetchContent)
if(POLICY CMP0169)
  cmake_policy(SET CMP0169 OLD) # allow FetchContent_Populate
endif()

FetchContent_Declare(minhook
  GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
  GIT_TAG        v1.3.3
  GIT_SHALLOW    TRUE)
FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG        v1.91.5
  GIT_SHALLOW    TRUE)

FetchContent_GetProperties(minhook)
if(NOT minhook_POPULATED)
  FetchContent_Populate(minhook)
endif()
FetchContent_GetProperties(imgui)
if(NOT imgui_POPULATED)
  FetchContent_Populate(imgui)
endif()

add_library(minhook STATIC
  ${minhook_SOURCE_DIR}/src/buffer.c
  ${minhook_SOURCE_DIR}/src/hook.c
  ${minhook_SOURCE_DIR}/src/trampoline.c
  ${minhook_SOURCE_DIR}/src/hde/hde32.c)
target_include_directories(minhook PUBLIC ${minhook_SOURCE_DIR}/include)

add_library(imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)

# ---------------------------------------------------------------------------
# The mod: built as dinput8.dll (proxy).
# ---------------------------------------------------------------------------
add_library(infinitetogether SHARED
  src/loader/dllmain.cpp
  src/loader/proxy.cpp
  src/core/log.cpp
  src/core/paths.cpp
  src/core/sha256.cpp
  src/core/hooks.cpp
  src/core/pattern.cpp
  src/core/safe_read.cpp
  src/ui/d3d11_hook.cpp
  src/ui/overlay.cpp
  src/ue/names.cpp
  src/ue/objects.cpp
  src/ue/reflection.cpp
  src/ue/ue.cpp
  src/game/player.cpp
    src/game/game_thread.cpp)

set_target_properties(infinitetogether PROPERTIES OUTPUT_NAME dinput8)
target_include_directories(infinitetogether PRIVATE src)
target_compile_definitions(infinitetogether PRIVATE
  WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_compile_options(infinitetogether PRIVATE /W4 /permissive- /utf-8 /Zi)
target_link_options(infinitetogether PRIVATE /DEBUG /OPT:REF /OPT:ICF)
target_link_libraries(infinitetogether PRIVATE minhook imgui bcrypt d3dcompiler)
