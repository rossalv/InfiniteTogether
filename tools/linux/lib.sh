# tools/linux/lib.sh: shared by check.sh and fakepeer_pair.sh (source it, do not run it).
# Paths, pinned third-party deps, wine set-up and result bookkeeping.
# shellcheck disable=SC2034  # the variables are used by the scripts that source this

IT_LINUX_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# The repo to check: the one holding this script, or IT_REPO (e.g. another git worktree).
REPO="$(cd "${IT_REPO:-$IT_LINUX_DIR/../..}" && pwd)"
OUT="${IT_BUILD_DIR:-/tmp/it-build}"
DEPS="${IT_DEPS_DIR:-${XDG_CACHE_HOME:-$HOME/.cache}/infinitetogether/deps}"
JOBS="${IT_JOBS:-$(nproc 2>/dev/null || echo 2)}"
mkdir -p "$OUT"

# Pinned exactly like CMakeLists.txt's FetchContent_Declare (name url tag).
IT_PINNED_DEPS=(
  "minhook https://github.com/TsudaKageyu/minhook.git v1.3.3"
  "imgui https://github.com/ocornut/imgui.git v1.91.5"
  "enet https://github.com/lsalzman/enet.git v1.3.18"
)
dep_dir() { echo "$DEPS/$1-$2"; }  # name tag
MINHOOK_DIR="$(dep_dir minhook v1.3.3)"
IMGUI_DIR="$(dep_dir imgui v1.91.5)"
ENET_DIR="$(dep_dir enet v1.3.18)"

# mingw-w64 with the posix thread model (std::mutex/std::thread need it on gcc 13).
mingw_cxx() { echo "$1-w64-mingw32-g++-posix"; }  # arch: i686 | x86_64
mingw_cc() { echo "$1-w64-mingw32-gcc-posix"; }

if [[ -t 1 ]]; then C_RED=$'\e[31m' C_GRN=$'\e[32m' C_YEL=$'\e[33m' C_BLD=$'\e[1m' C_OFF=$'\e[0m'
else C_RED='' C_GRN='' C_YEL='' C_BLD='' C_OFF=''; fi
say() { printf '%s\n' "$*"; }
head1() { printf '\n%s== %s ==%s\n' "$C_BLD" "$*" "$C_OFF"; }

# Result bookkeeping: every check adds one line; the summary prints them; FAIL makes exit 1.
RESULTS=()
FAILS=0
result() {  # status (PASS|FAIL|SKIP|WARN) name detail...
  local st="$1" name="$2"
  shift 2
  local col="$C_GRN"
  case "$st" in FAIL) col="$C_RED"; FAILS=$((FAILS + 1)) ;; SKIP|WARN) col="$C_YEL" ;; esac
  RESULTS+=("$(printf '%s%-4s%s  %-44s %s' "$col" "$st" "$C_OFF" "$name" "$*")")
  printf '%s%-4s%s  %-44s %s\n' "$col" "$st" "$C_OFF" "$name" "$*"
}
summary() {
  head1 "summary"
  local r
  for r in "${RESULTS[@]}"; do printf '%s\n' "$r"; done
  if ((FAILS)); then say "${C_RED}${FAILS} failure(s)${C_OFF}"; else say "${C_GRN}all checks passed${C_OFF}"; fi
}

need() {  # command... : true if all exist
  local c
  for c in "$@"; do command -v "$c" >/dev/null 2>&1 || return 1; done
}

fetch_deps() {  # shallow clones at the pinned tags; idempotent
  mkdir -p "$DEPS"
  local spec name url tag dir
  for spec in "${IT_PINNED_DEPS[@]}"; do
    read -r name url tag <<<"$spec"
    dir="$(dep_dir "$name" "$tag")"
    if [[ ! -d "$dir/.git" ]]; then
      say "fetching $name $tag -> $dir"
      rm -rf "$dir.tmp"
      git -c advice.detachedHead=false clone -q --depth 1 --branch "$tag" "$url" "$dir.tmp" || return 1
      mv "$dir.tmp" "$dir"
    fi
    # Refuse a cache dir that is not at the tag (e.g. edited by hand).
    if [[ "$(git -C "$dir" describe --tags --exact-match 2>/dev/null)" != "$tag" ]]; then
      say "${C_RED}$dir is not at tag $tag; delete it to re-fetch${C_OFF}"
      return 1
    fi
  done
}

# ---- wine ------------------------------------------------------------------------------------
# A private prefix under the build dir, quiet, no Mono/Gecko install prompts.
export WINEPREFIX="${IT_WINEPREFIX:-$OUT/wineprefix}"
export WINEDEBUG="${WINEDEBUG:--all}"
export WINEDLLOVERRIDES="${WINEDLLOVERRIDES:-mscoree,mshtml=}"
WINE_READY=""
wine_ready() {  # sets up the prefix once; returns 1 (with a reason on stdout) if wine cannot run
  [[ "$WINE_READY" == yes ]] && return 0
  [[ "$WINE_READY" == no ]] && return 1
  WINE_READY=no
  need wine || { say "wine is not installed (tools/linux/check.sh setup)"; return 1; }
  # Ubuntu's wine 9.0 aborts with "free(): invalid pointer" at its first start when
  # /run/user/<uid> is missing (true in containers without a login session).
  local rd
  rd="/run/user/$(id -u)"
  if [[ ! -d "$rd" ]] && ! { mkdir -p "$rd" 2>/dev/null && chmod 700 "$rd"; }; then
    say "wine needs $rd (missing and cannot create it; create it as root)"
    return 1
  fi
  if [[ ! -f "$WINEPREFIX/system.reg" ]]; then
    say "creating wine prefix $WINEPREFIX (first run, ~10 s)"
    # Debian's `wine wineboot` makes a 32-bit-only prefix (#arch=win32), in which the x86_64
    # fakepeer fails with "Bad EXE format". With the 64-bit loader installed, make it win64:
    # that prefix runs the i686 and the x86_64 programs.
    local arch="${WINEARCH:-}"
    if [[ -z "$arch" ]] && { command -v wine64 >/dev/null || [[ -x /usr/lib/wine/wine64 ]]; }; then arch=win64; fi
    env ${arch:+WINEARCH="$arch"} timeout 300 wine wineboot -i >"$OUT/wineboot.log" 2>&1 ||
      { say "wineboot failed, see $OUT/wineboot.log"; return 1; }
  fi
  WINE_READY=yes
}
