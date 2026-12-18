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

FetchContent_Declare(enet
  GIT_REPOSITORY https://github.com/lsalzman/enet.git
  GIT_TAG        v1.3.18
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

FetchContent_GetProperties(enet)
if(NOT enet_POPULATED)
  FetchContent_Populate(enet)
endif()
add_library(enet STATIC
  ${enet_SOURCE_DIR}/callbacks.c
  ${enet_SOURCE_DIR}/compress.c
  ${enet_SOURCE_DIR}/host.c
  ${enet_SOURCE_DIR}/list.c
  ${enet_SOURCE_DIR}/packet.c
  ${enet_SOURCE_DIR}/peer.c
  ${enet_SOURCE_DIR}/protocol.c
  ${enet_SOURCE_DIR}/win32.c)
target_include_directories(enet PUBLIC ${enet_SOURCE_DIR}/include)
target_compile_definitions(enet PRIVATE _WINSOCK_DEPRECATED_NO_WARNINGS)
target_link_libraries(enet PUBLIC ws2_32 winmm)

# ---------------------------------------------------------------------------
# Networking (Phase 3): game-independent, shared by the DLL and tools/fakepeer.
# ---------------------------------------------------------------------------
add_library(itnet STATIC
  src/net/protocol.cpp
  src/net/net.cpp)
target_include_directories(itnet PUBLIC src)
target_compile_definitions(itnet PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(itnet PRIVATE /W4 /permissive- /utf-8 /Zi)
target_link_libraries(itnet PUBLIC enet iphlpapi)

enable_testing()
add_executable(crash_test tests/crash_test.cpp src/core/log.cpp src/core/crash.cpp)
target_include_directories(crash_test PRIVATE src)
target_compile_options(crash_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME crash_logging COMMAND crash_test)
set_tests_properties(crash_logging PROPERTIES TIMEOUT 10)

add_executable(interp_test tests/interp_test.cpp)
target_include_directories(interp_test PRIVATE src)
target_compile_options(interp_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME interp COMMAND interp_test)
set_tests_properties(interp PROPERTIES TIMEOUT 10)

add_executable(assign_test tests/assign_test.cpp)
target_include_directories(assign_test PRIVATE src)
target_compile_options(assign_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME assign COMMAND assign_test)
set_tests_properties(assign PROPERTIES TIMEOUT 10)

add_executable(gait_test tests/gait_test.cpp)
target_include_directories(gait_test PRIVATE src)
target_compile_options(gait_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME gait COMMAND gait_test)
set_tests_properties(gait PROPERTIES TIMEOUT 10)

add_executable(killers_test tests/killers_test.cpp)
target_include_directories(killers_test PRIVATE src)
target_compile_options(killers_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME killers COMMAND killers_test)
set_tests_properties(killers PROPERTIES TIMEOUT 10)

add_executable(gate_test tests/gate_test.cpp)
target_include_directories(gate_test PRIVATE src)
target_compile_options(gate_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME gate COMMAND gate_test)
set_tests_properties(gate PROPERTIES TIMEOUT 10)

add_executable(copy_test tests/copy_test.cpp)
target_include_directories(copy_test PRIVATE src)
target_compile_options(copy_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME copy COMMAND copy_test)
set_tests_properties(copy PROPERTIES TIMEOUT 10)

add_executable(actions_test tests/actions_test.cpp)
target_include_directories(actions_test PRIVATE src)
target_compile_options(actions_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME actions COMMAND actions_test)
set_tests_properties(actions PROPERTIES TIMEOUT 10)

add_executable(money_test tests/money_test.cpp)
target_include_directories(money_test PRIVATE src)
target_compile_options(money_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME money COMMAND money_test)
set_tests_properties(money PROPERTIES TIMEOUT 10)

add_executable(lobby_test tests/lobby_test.cpp)
target_include_directories(lobby_test PRIVATE src)
target_compile_options(lobby_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME lobby COMMAND lobby_test)
set_tests_properties(lobby PROPERTIES TIMEOUT 10)

add_executable(ready_test tests/ready_test.cpp)
target_include_directories(ready_test PRIVATE src)
target_compile_options(ready_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME ready COMMAND ready_test)
set_tests_properties(ready PROPERTIES TIMEOUT 10)

add_executable(resume_test tests/resume_test.cpp src/net/protocol.cpp)
target_include_directories(resume_test PRIVATE src)
target_compile_options(resume_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME resume COMMAND resume_test)
set_tests_properties(resume PROPERTIES TIMEOUT 10)

add_executable(foe_test tests/foe_test.cpp)
target_include_directories(foe_test PRIVATE src)
target_compile_options(foe_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME foe COMMAND foe_test)
set_tests_properties(foe PROPERTIES TIMEOUT 10)

add_executable(liz_test tests/liz_test.cpp)
target_include_directories(liz_test PRIVATE src)
target_compile_options(liz_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME liz COMMAND liz_test)
set_tests_properties(liz PROPERTIES TIMEOUT 10)

add_executable(rails_test tests/rails_test.cpp)
target_include_directories(rails_test PRIVATE src)
target_compile_options(rails_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME rails COMMAND rails_test)
set_tests_properties(rails PROPERTIES TIMEOUT 10)

# 0.14.0: the skyline clips (game/rails.h RideAnim).
add_executable(ride_test tests/ride_test.cpp)
target_include_directories(ride_test PRIVATE src)
target_compile_options(ride_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME ride COMMAND ride_test)
set_tests_properties(ride PROPERTIES TIMEOUT 10)

add_executable(turrets_test tests/turrets_test.cpp)
target_include_directories(turrets_test PRIVATE src)
target_compile_options(turrets_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME turrets COMMAND turrets_test)
set_tests_properties(turrets PROPERTIES TIMEOUT 10)

add_executable(protocol_test tests/protocol_test.cpp src/net/protocol.cpp)
target_include_directories(protocol_test PRIVATE src)
target_compile_options(protocol_test PRIVATE /W4 /permissive- /utf-8)
add_test(NAME protocol COMMAND protocol_test)
set_tests_properties(protocol PROPERTIES TIMEOUT 10)

add_executable(fakepeer tools/fakepeer/main.cpp)
target_compile_definitions(fakepeer PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(fakepeer PRIVATE /W4 /permissive- /utf-8 /Zi)
target_link_libraries(fakepeer PRIVATE itnet)

# ---------------------------------------------------------------------------
# The mod: built as dinput8.dll (proxy).
# ---------------------------------------------------------------------------
add_library(infinitetogether SHARED
  src/loader/dllmain.cpp
  src/loader/proxy.cpp
  src/core/log.cpp
  src/core/crash.cpp
  src/core/copy.cpp
  src/core/paths.cpp
  src/core/sha256.cpp
  src/core/hooks.cpp
  src/core/pattern.cpp
  src/core/safe_read.cpp
  src/ui/d3d11_hook.cpp
  src/ui/overlay.cpp
  src/ui/input_block.cpp
  src/ue/names.cpp
  src/ue/objects.cpp
  src/ue/reflection.cpp
  src/ue/ue.cpp
  src/game/player.cpp
  src/game/game_thread.cpp
  src/game/focus.cpp
  src/game/call.cpp
  src/game/puppet.cpp
  src/game/devcmd.cpp
  src/game/combat.cpp
  src/game/kismet.cpp
  src/game/menu.cpp
  src/game/steer.cpp
  src/game/arena.cpp
  src/game/side.cpp
  src/game/liz.cpp
  src/game/turrets.cpp)

set_target_properties(infinitetogether PROPERTIES OUTPUT_NAME dinput8)
target_include_directories(infinitetogether PRIVATE src)
target_compile_definitions(infinitetogether PRIVATE
  WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_compile_options(infinitetogether PRIVATE /W4 /permissive- /utf-8 /Zi)
target_link_options(infinitetogether PRIVATE /DEBUG /OPT:REF /OPT:ICF)
target_link_libraries(infinitetogether PRIVATE minhook imgui itnet bcrypt d3dcompiler)
