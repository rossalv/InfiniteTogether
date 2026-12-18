#!/usr/bin/env bash
# tools/linux/check.sh: a Windows-free check of InfiniteTogether for Linux (cloud/overnight).
# Needs g++, git, mingw-w64 and wine (32-bit wine for the i686 builds); clang++ is optional.
#
#   tools/linux/check.sh              unit crash syntax fakepeer installer   (the default)
#   tools/linux/check.sh all          the default, then the fakepeer pair scenarios (pair)
#   tools/linux/check.sh <step>...    any of: setup deps unit crash syntax fakepeer installer pair
#
#   setup     apt-get install the toolchain (root; adds the i386 architecture for wine32)
#   deps      clone MinHook / Dear ImGui / ENet at the tags CMakeLists.txt pins (cached)
#   unit      the pure unit tests (UNIT_TESTS below) with g++ (plain, and ASan+UBSan), clang++
#             and an i686 mingw build run under wine
#   crash     tests/crash_test.cpp (Windows-only, MSVC SEH): built and run under wine if any
#             available compiler can build it, else reported as SKIP with the reason
#   syntax    -fsyntax-only on every source of the DLL target (infinitetogether) in
#             CMakeLists.txt with i686 mingw g++; clang (i686-w64-mingw32, -fms-extensions)
#             for files that g++ cannot parse because of MSVC-only constructs
#   fakepeer  cross-compile tools/fakepeer (+ src/net, ENet) to static fakepeer.exe for i686
#             and x86_64, and check that wine runs them
#   installer tools/linux/installer_test.sh (install, update and uninstall on a fake game
#             folder under PowerShell for Linux; SKIP when no pwsh is found)
#   pair      tools/linux/fakepeer_pair.sh (two fakepeers on loopback, all scenarios)
#
# Works from any directory. Environment:
#   IT_REPO       repo/worktree to check (default: the one holding this script)
#   IT_BUILD_DIR  build output and wine prefix (default /tmp/it-build)
#   IT_DEPS_DIR   cache for the third-party clones (default ~/.cache/infinitetogether/deps)
#   IT_JOBS       parallel compiles (default: nproc)
# Exit status: 0 = no failure (warnings are listed, not fatal), 1 = a failure, 2 = bad usage.
set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/lib.sh"
cd "$REPO"

# ---- configuration ---------------------------------------------------------------------------
# Pure unit tests (no <windows.h>): "test.cpp extra-sources...", as in their add_executable().
# Add a new test here; the unit step warns about any tests/*.cpp without <windows.h> not listed.
UNIT_TESTS=(
  "tests/protocol_test.cpp src/net/protocol.cpp"
  "tests/interp_test.cpp"
  "tests/assign_test.cpp"
  "tests/gait_test.cpp"
  "tests/killers_test.cpp"
  "tests/gate_test.cpp"
  "tests/actions_test.cpp"
  "tests/money_test.cpp"
  "tests/lobby_test.cpp"
  "tests/resume_test.cpp src/net/protocol.cpp"
  "tests/foe_test.cpp"
  "tests/liz_test.cpp"
  "tests/rails_test.cpp"
  "tests/ride_test.cpp"
  "tests/copy_test.cpp"
  "tests/ready_test.cpp"
  "tests/turrets_test.cpp"
)
UNIT_FLAGS=(-std=c++20 -Wall -Wextra -Wpedantic -Isrc)
# The DLL target's compile definitions (CMakeLists.txt, target infinitetogether).
DLL_DEFINES=(-DWIN32_LEAN_AND_MEAN -DNOMINMAX -DUNICODE -D_UNICODE)
# g++ errors that only mean "MSVC accepts this, mingw does not" (label|extended regex). A file
# whose every error matches one of these is retried with clang, and if clang cannot parse it
# either it is reported as "SKIP MSVC-only" instead of FAIL. Any other error is a FAIL.
# Q matches a quote: g++ in a UTF-8 locale quotes with ‘ ’, in the C locale and clang with '.
Q="['‘’]"
MSVC_ONLY=(
  "SEH __try/__except|${Q}__(try|except|finally)${Q} was not declared|use of undeclared identifier ${Q}__(try|except|finally)${Q}"
  "std::[io]fstream(std::wstring)|basic_[io]?fstream<char>::basic_[io]?fstream\((const )?std::(__cxx11::)?wstring|basic_string<wchar_t>${Q} has no member named ${Q}make_preferred${Q}|no matching constructor for initialization of ${Q}std::[io]?fstream${Q}"
)

# ---- helpers ---------------------------------------------------------------------------------
count_re() { grep -cE "$1" "$2" || true; }  # pattern file -> count (0 without failing)
show_diag() {  # file max: print warning/error lines of a compiler log, at most max of them
  local n
  n=$(count_re '(warning|error):' "$1")
  grep -E '(warning|error):' "$1" | head -n "$2" | sed 's/^/      /' || true
  ((n > $2)) && say "      ... $((n - $2)) more in $1"
  return 0
}
msvc_only_labels() {  # log -> prints the labels if EVERY error matches MSVC_ONLY, else nothing
  local log="$1" errs labels="" spec label re
  errs=$(grep -E 'error:' "$log" || true)
  [[ -z "$errs" ]] && return 0
  for spec in "${MSVC_ONLY[@]}"; do
    label="${spec%%|*}"
    re="${spec#*|}"
    if grep -qE "$re" <<<"$errs"; then
      labels+="${labels:+, }$label"
      errs=$(grep -vE "$re" <<<"$errs" || true)
    fi
  done
  [[ -z "$errs" ]] && printf '%s' "$labels"
  return 0
}

# ---- steps -----------------------------------------------------------------------------------
step_setup() {
  head1 "setup (apt)"
  local sudo=""
  [[ $(id -u) -ne 0 ]] && sudo=sudo
  $sudo dpkg --add-architecture i386
  $sudo apt-get update -q
  DEBIAN_FRONTEND=noninteractive $sudo apt-get install -y -q mingw-w64 wine wine64 wine32:i386 git g++ clang
  result PASS "setup" "mingw-w64 $(dpkg-query -W -f='${Version}' mingw-w64), $(wine --version)"
}

step_deps() {
  head1 "deps (pinned clones in $DEPS)"
  if fetch_deps; then
    local spec name url tag
    for spec in "${IT_PINNED_DEPS[@]}"; do
      read -r name url tag <<<"$spec"
      say "  $name $tag $(git -C "$(dep_dir "$name" "$tag")" rev-parse --short HEAD)"
    done
    result PASS "deps" "minhook v1.3.3, imgui v1.91.5, enet v1.3.18"
  else
    result FAIL "deps" "cannot clone the pinned third-party repos (network?)"
    return 1
  fi
}

step_unit() {
  head1 "unit tests"
  # gcc's ASan/UBSan runtimes come with g++; clang's need libclang-rt-*-dev, so clang only
  # contributes its warnings here.
  local -a compilers=("gcc|g++|-O2 -g"
    "gcc-asan-ubsan|g++|-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all")
  if need clang++; then
    compilers+=("clang|clang++|-O2 -g")
  else
    result SKIP "unit clang" "clang++ not installed"
  fi
  if need "$(mingw_cxx i686)"; then
    compilers+=("mingw32-wine|$(mingw_cxx i686)|-O2 -static")
  else
    result SKIP "unit mingw32-wine" "i686 mingw g++ not installed"
  fi
  # Pure tests that are not listed would silently never run: say so.
  local f listed spec
  for f in tests/*.cpp; do
    grep -qE '#include[[:space:]]*<windows\.h>' "$f" && continue
    listed=no
    for spec in "${UNIT_TESTS[@]}"; do [[ "${spec%% *}" == "$f" ]] && listed=yes; done
    [[ $listed == no ]] && result WARN "unit $(basename "$f" .cpp)" "not in UNIT_TESTS at the top of $0: not run"
  done
  local entry name cxx flags srcs test dir exe log run_log w rc
  for entry in "${compilers[@]}"; do
    IFS='|' read -r name cxx flags <<<"$entry"
    dir="$OUT/unit/$name"
    mkdir -p "$dir"
    for spec in "${UNIT_TESTS[@]}"; do
      read -r -a srcs <<<"$spec"
      test=$(basename "${srcs[0]}" .cpp)
      exe="$dir/$test"
      [[ $name == mingw32-wine ]] && exe+=".exe"
      log="$dir/$test.build.log"
      run_log="$dir/$test.run.log"
      # shellcheck disable=SC2086  # flags is a word list
      if ! $cxx "${UNIT_FLAGS[@]}" $flags -o "$exe" "${srcs[@]}" >"$log" 2>&1; then
        result FAIL "unit $name $test" "does not compile ($log)"
        show_diag "$log" 20
        continue
      fi
      w=$(count_re 'warning:' "$log")
      if [[ $name == mingw32-wine ]]; then
        if ! wine_ready >"$dir/wine.reason"; then
          result SKIP "unit $name $test" "built; wine cannot run it: $(cat "$dir/wine.reason")"
          continue
        fi
        rc=0; timeout 120 wine "$exe" >"$run_log" 2>&1 || rc=$?
      else
        rc=0; timeout 120 "$exe" >"$run_log" 2>&1 || rc=$?
      fi
      if ((rc == 0)); then
        result PASS "unit $name $test" "$w warning(s)"
      else
        result FAIL "unit $name $test" "exit $rc, $w warning(s) ($run_log)"
        tail -n 20 "$run_log" | sed 's/^/      /'
      fi
      ((w > 0)) && show_diag "$log" 10
    done
  done
  return 0
}

step_crash() {
  head1 "crash_test (Windows-only)"
  local dir="$OUT/crash" why="" exe="" try name cxx flags log
  mkdir -p "$dir"
  # crash.cpp casts pointers to DWORD (32-bit only), so only i686 builds are tried.
  local -a tries=("mingw-g++|$(mingw_cxx i686)|")
  need clang++ && tries+=("clang-mingw|clang++|--target=i686-w64-mingw32 -fms-extensions")
  for try in "${tries[@]}"; do
    IFS='|' read -r name cxx flags <<<"$try"
    need "$cxx" || continue
    log="$dir/$name.build.log"
    # shellcheck disable=SC2086
    if $cxx $flags -std=c++20 -O1 -Wall -Wextra "${DLL_DEFINES[@]}" -Isrc -static \
        -o "$dir/crash_test.$name.exe" tests/crash_test.cpp src/core/log.cpp src/core/crash.cpp \
        -lpsapi >"$log" 2>&1; then
      exe="$dir/crash_test.$name.exe"
      break
    fi
    why+="${why:+; }$name: $(grep -m1 -E 'error' "$log" | sed 's/^[^ ]*: //' | cut -c1-110 || true)"
  done
  if [[ -z "$exe" ]]; then
    result SKIP "crash_test" "needs MSVC SEH (__try/__except) code for x86-32, which no compiler here emits ($why)"
    return 0
  fi
  if ! wine_ready >"$dir/wine.reason"; then
    result SKIP "crash_test" "built ($exe); wine cannot run it: $(cat "$dir/wine.reason")"
    return 0
  fi
  local rc=0
  (cd "$dir" && timeout 60 wine "$exe" >run.log 2>&1) || rc=$?
  if ((rc == 0)); then result PASS "crash_test" "built with $name, ran under wine"
  else result FAIL "crash_test" "exit $rc under wine ($dir/run.log, $dir/crash_test.log)"; fi
}

step_syntax() {
  head1 "syntax check of the DLL sources (i686 mingw g++ -fsyntax-only -Wall -Wextra)"
  local gxx
  gxx=$(mingw_cxx i686)
  need "$gxx" || { result FAIL "syntax" "$gxx not installed (check.sh setup)"; return 0; }
  [[ -d "$MINHOOK_DIR" && -d "$IMGUI_DIR" && -d "$ENET_DIR" ]] || step_deps || return 0
  local -a files
  # Every .c/.cpp between "add_library(infinitetogether SHARED" and the closing parenthesis.
  mapfile -t files < <(sed -n '/add_library(infinitetogether SHARED/,/)/p' CMakeLists.txt |
                       grep -oE '[A-Za-z0-9_./-]+\.(cpp|c)\b')
  ((${#files[@]})) || { result FAIL "syntax" "no sources found for infinitetogether in CMakeLists.txt"; return 0; }
  local -a inc=(-Isrc "-I$MINHOOK_DIR/include" "-I$IMGUI_DIR" "-I$IMGUI_DIR/backends" "-I$ENET_DIR/include")
  local dir="$OUT/syntax" f log
  rm -rf "$dir"
  mkdir -p "$dir"
  # Parallel compiles; each writes <file>.gcc.log and <file>.gcc.rc.
  for f in "${files[@]}"; do
    while (($(jobs -rp | wc -l) >= JOBS)); do wait -n || true; done
    log="$dir/${f//\//_}"
    { rc=0; "$gxx" -std=c++20 -fsyntax-only -Wall -Wextra "${DLL_DEFINES[@]}" "${inc[@]}" "$f" \
        >"$log.gcc.log" 2>&1 || rc=$?; echo "$rc" >"$log.gcc.rc"; } &
  done
  wait
  local rc errs warns labels clang_ok total_w=0
  for f in "${files[@]}"; do
    log="$dir/${f//\//_}"
    if [[ ! -f "$f" ]]; then result FAIL "syntax $f" "listed in CMakeLists.txt but missing"; continue; fi
    rc=$(cat "$log.gcc.rc")
    errs=$(count_re 'error:' "$log.gcc.log")
    warns=$(count_re 'warning:' "$log.gcc.log")
    total_w=$((total_w + warns))
    if ((rc == 0)); then
      result PASS "syntax $f" "$warns warning(s)"
      ((warns > 0)) && show_diag "$log.gcc.log" 12
      continue
    fi
    labels=$(msvc_only_labels "$log.gcc.log")
    if [[ -z "$labels" ]]; then
      result FAIL "syntax $f" "$errs error(s), $warns warning(s) ($log.gcc.log)"
      show_diag "$log.gcc.log" 25
      continue
    fi
    # Only MSVC-only constructs: clang's MinGW target accepts SEH with -fms-extensions.
    clang_ok=no
    if need clang++; then
      rc=0
      clang++ --target=i686-w64-mingw32 -fms-extensions -std=c++20 -fsyntax-only -Wall -Wextra \
        "${DLL_DEFINES[@]}" "${inc[@]}" "$f" >"$log.clang.log" 2>&1 || rc=$?
      if ((rc == 0)); then
        clang_ok=yes
      elif [[ -z "$(msvc_only_labels "$log.clang.log")" ]]; then
        result FAIL "syntax $f" "clang: $(count_re 'error:' "$log.clang.log") error(s) beyond the MSVC-only ones ($log.clang.log)"
        show_diag "$log.clang.log" 25
        continue
      fi
    fi
    if [[ $clang_ok == yes ]]; then
      result PASS "syntax $f" "via clang (g++: $labels); g++ $warns, clang $(count_re 'warning:' "$log.clang.log") warning(s)"
      show_diag "$log.clang.log" 12
    else
      result SKIP "syntax $f" "MSVC-only: $labels ($errs g++ error(s), all of that kind; rest of file parsed; $warns warning(s))"
      grep -E 'error:' "$log.gcc.log" | sed 's/^/      /'
    fi
    ((warns > 0)) && show_diag "$log.gcc.log" 12
  done
  say "  ${#files[@]} files, $total_w g++ warning(s) in all; logs in $dir"
}

# fakepeer.exe = tools/fakepeer/main.cpp + src/net/{protocol,net}.cpp + ENet, static.
step_fakepeer() {
  head1 "fakepeer.exe (mingw, static)"
  [[ -d "$ENET_DIR" ]] || step_deps || return 0
  local arch cc cxx dir src obj log w ok rc
  for arch in ${IT_FAKEPEER_ARCHES:-i686 x86_64}; do
    cc=$(mingw_cc "$arch")
    cxx=$(mingw_cxx "$arch")
    need "$cc" "$cxx" || { result FAIL "fakepeer $arch" "$cxx not installed"; continue; }
    dir="$OUT/fakepeer/$arch"
    rm -rf "$dir"
    mkdir -p "$dir/obj"
    ok=yes
    for src in callbacks compress host list packet peer protocol win32; do  # ENet: no warnings shown
      "$cc" -O2 -g -w -D_WINSOCK_DEPRECATED_NO_WARNINGS "-I$ENET_DIR/include" \
        -c "$ENET_DIR/$src.c" -o "$dir/obj/enet_$src.o" >>"$dir/enet.log" 2>&1 || ok=no
    done
    [[ $ok == yes ]] || { result FAIL "fakepeer $arch" "ENet does not compile ($dir/enet.log)"; continue; }
    w=0
    for src in src/net/protocol.cpp src/net/net.cpp tools/fakepeer/main.cpp; do
      obj="$dir/obj/$(basename "$(dirname "$src")")_$(basename "$src" .cpp).o"
      log="$obj.log"
      if ! "$cxx" -std=c++20 -O2 -g -Wall -Wextra -DWIN32_LEAN_AND_MEAN -DNOMINMAX -Isrc \
          "-I$ENET_DIR/include" -c "$src" -o "$obj" >"$log" 2>&1; then
        result FAIL "fakepeer $arch $src" "does not compile ($log)"
        show_diag "$log" 25
        ok=no
        continue
      fi
      w=$((w + $(count_re 'warning:' "$log")))
      show_diag "$log" 10
    done
    [[ $ok == yes ]] || continue
    if ! "$cxx" -static -o "$dir/fakepeer.exe" "$dir"/obj/*.o -lws2_32 -lwinmm -liphlpapi >"$dir/link.log" 2>&1; then
      result FAIL "fakepeer $arch" "link failed ($dir/link.log)"
      show_diag "$dir/link.log" 25
      continue
    fi
    # Smoke test: no arguments prints the usage and exits 2.
    if wine_ready >"$dir/wine.reason"; then
      rc=0; timeout 120 wine "$dir/fakepeer.exe" >"$dir/usage.txt" 2>&1 || rc=$?
      if ((rc == 2)) && grep -q 'usage: fakepeer host' "$dir/usage.txt"; then
        result PASS "fakepeer $arch" "$dir/fakepeer.exe, $w warning(s), runs under wine"
      else
        result FAIL "fakepeer $arch" "built, but under wine: exit $rc ($dir/usage.txt)"
      fi
    else
      result WARN "fakepeer $arch" "built ($w warning(s)); wine cannot run it: $(cat "$dir/wine.reason")"
    fi
  done
}

step_installer() {
  head1 "installer scripts"
  local rc=0 out
  out=$("$IT_LINUX_DIR/installer_test.sh" 2>&1) || rc=$?
  if grep -q '^SKIP' <<<"$(sed 's/\x1b\[[0-9;]*m//g' <<<"$out")"; then
    result SKIP "installer" "no PowerShell here (tools/linux/installer_test.sh says how to get one)"
  elif ((rc == 0)); then
    result PASS "installer" "$(grep -c 'PASS' <<<"$(sed '/== summary ==/,$d' <<<"$out")") checks on a fake game folder"
  else
    sed -n '/== summary ==/,$p' <<<"$out" | grep -v 'PASS' | cut -c1-300
    result FAIL "installer" "installer_test.sh exit $rc (see above)"
  fi
}

step_pair() {
  head1 "fakepeer pair scenarios"
  local rc=0
  IT_PAIR_NESTED=1 "$IT_LINUX_DIR/fakepeer_pair.sh" || rc=$?
  if ((rc == 0)); then result PASS "pair" "all scenarios (see above)"
  else result FAIL "pair" "fakepeer_pair.sh exit $rc (see above)"; fi
}

# ---- main ------------------------------------------------------------------------------------
steps=("$@")
((${#steps[@]})) || steps=(unit crash syntax fakepeer installer)
[[ "${steps[*]}" == all ]] && steps=(unit crash syntax fakepeer installer pair)
for s in "${steps[@]}"; do
  case "$s" in setup|deps|unit|crash|syntax|fakepeer|installer|pair) ;; *)
    sed -n '2,/^set -euo/p' "$0" | sed '$d; s/^# \{0,1\}//'
    exit 2 ;;
  esac
done
say "repo $REPO ($(git -C "$REPO" rev-parse --short HEAD 2>/dev/null || echo '?')$(git -C "$REPO" diff --quiet 2>/dev/null || echo ', with local changes')), build dir $OUT"
for s in "${steps[@]}"; do "step_$s"; done
summary
((FAILS == 0))
