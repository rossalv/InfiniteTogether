#!/usr/bin/env bash
# tools/linux/installer_test.sh: what scripts/install.ps1 and uninstall.ps1 do to a game folder,
# checked on a fake one under PowerShell for Linux (the Windows-only commands are stand-ins, see
# installer_test.ps1). No game and no Windows needed.
#
#   tools/linux/installer_test.sh            every case
#
# PowerShell: $PWSH, or pwsh on the PATH, or /tmp/pwsh/bin/pwsh. Without one the test is skipped
# (exit 0 with a SKIP line): fetch powershell-7.x-linux-x64.tar.gz from the PowerShell project's
# releases and unpack it to /tmp/pwsh/bin.
# What is NOT covered here: Windows PowerShell 5.1 itself (the scripts avoid newer syntax), the
# registry, the real firewall commands and Compress-Archive in package.ps1.
set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/lib.sh"

PW="${PWSH:-}"
[[ -z $PW ]] && command -v pwsh >/dev/null 2>&1 && PW=pwsh
[[ -z $PW && -x /tmp/pwsh/bin/pwsh ]] && PW=/tmp/pwsh/bin/pwsh
if [[ -z $PW ]]; then
  result SKIP "installer" "no PowerShell here (see the top of $0)"
  summary
  exit 0
fi

T="$OUT/installer"
rm -rf "$T"
mkdir -p "$T"
OUTTXT="$T/out.txt"
RC=0

ok() { result PASS "installer: $1" "${2:-}"; }
bad() { result FAIL "installer: $1" "${2:-}"; }
expect() {  # regex what
  if grep -qE -- "$1" "$OUTTXT"; then ok "$2" "$(grep -m1 -E -- "$1" "$OUTTXT" | cut -c1-80)"
  else bad "$2" "no output line matches /$1/; got: $(head -c 300 "$OUTTXT" | tr '\n' '|')"; fi
}
expect_rc() { if ((RC == $1)); then ok "$2 (exit $1)"; else bad "$2" "exit $RC, want $1"; fi; }
is_file() { if [[ -f $1 ]]; then ok "$2"; else bad "$2" "missing: $1"; fi; }
no_file() { if [[ ! -e $1 ]]; then ok "$2"; else bad "$2" "still there: $1"; fi; }
same() { if cmp -s "$1" "$2"; then ok "$3"; else bad "$3" "$1 and $2 differ"; fi; }
listing() { (cd "$1" && find . -type f -exec sha256sum {} + | sort -k2); }  # every file with its hash

# new_game <name>: a fake game folder; sets G (the folder), B (Binaries/Win32) and its listing.
new_game() {
  G="$T/$1/steamapps/common/BioShock Infinite"
  B="$G/Binaries/Win32"
  mkdir -p "$B" "$G/XGame/CookedPCConsole_FR"
  printf 'MZ fake game exe %s' "$1" >"$B/BioShockInfinite.exe"
  printf 'a game file' >"$B/binkw32.dll"
  printf 'package' >"$G/XGame/CookedPCConsole_FR/Core.xxx"
  listing "$G" >"$T/$1.before"
}
# new_pkg <name> <version>: an unzipped release folder; sets P.
new_pkg() {
  P="$T/$1"
  mkdir -p "$P"
  cp "$REPO"/scripts/{common,install,uninstall,firewall,second_copy}.ps1 "$P/"
  printf 'MZ this is InfiniteTogether %s, a fake dll' "$2" >"$P/dinput8.dll"
  printf 'pdb %s' "$2" >"$P/dinput8.pdb"
  local dll exe
  dll=$(sha256sum "$P/dinput8.dll" | cut -d' ' -f1 | tr a-f A-F)
  exe=$(sha256sum "$B/BioShockInfinite.exe" | cut -d' ' -f1 | tr a-f A-F)
  printf '{ "version": "%s", "dllSha256": "%s", "exeSha256": "%s" }\n' "$2" "$dll" "${3:-$exe}" >"$P/InfiniteTogether.build.json"
}
run() {  # script-in-package args...
  local s=$1
  shift
  RC=0
  "$PW" -NoLogo -NoProfile -File "$IT_LINUX_DIR/installer_test.ps1" "$P/$s" "$@" >"$OUTTXT" 2>&1 || RC=$?
}
restored() {  # name what: the game folder is exactly as new_game made it
  if diff -q <(listing "$G") "$T/$1.before" >/dev/null; then ok "$2"
  else bad "$2" "$(diff <(listing "$G") "$T/$1.before" | head -5 | tr '\n' '|')"; fi
}

head1 "installer: a plain install, an update and an uninstall"
new_game plain
new_pkg pkg1 0.11.0
run install.ps1 -Check -GameDir "$G"
expect_rc 0 "Check on a clean game"
expect '^Mod +: not installed' "Check says the mod is not installed"
expect '^Game build +: OK' "Check says the game build is the right one"
restored plain "Check changed nothing"
run install.ps1 -GameDir "$G"
expect_rc 0 "install"
expect '^InfiniteTogether 0\.11\.0 installed\.$' "install says what it installed"
expect '^Mod +: installed, 0\.11\.0 \(the same file as in this folder\)' "the report after the install"
expect '^NEXT: start BioShock Infinite from Steam' "install says what to do next"
same "$B/dinput8.dll" "$P/dinput8.dll" "dinput8.dll is in the game folder"
is_file "$B/dinput8.pdb" "its pdb too"
is_file "$B/InfiniteTogether.install.json" "the install record is written"
same "$B/BioShockInfinite.exe" <(printf 'MZ fake game exe plain') "the game exe is untouched"
# The mod writes its own files while the game runs; settings must survive an update.
printf '[Net]\nJoinHost=100.64.1.2\nPort=7777\n[Lobby]\nName=Booker\n[Dev]\nCommands=1\n[Combat]\nCopyMode=2\n' >"$B/InfiniteTogether.ini"
printf '2026-12-14 INF hello\n2026-12-14 ERR something failed\n' >"$B/InfiniteTogether.log"
printf 'god\n' >"$B/InfiniteTogether.cmd"
# A second copy of the game on the same PC writes files of its own (src/core/copy.h).
printf 'log of copy 2\n' >"$B/InfiniteTogether.2.log"
printf 'link\n' >"$B/InfiniteTogether.2.cmd"
printf '[Lobby]\nName=Elizabeth\n' >"$B/InfiniteTogether.2.ini"
printf 'log of copy 4\n' >"$B/InfiniteTogether.4.log"
new_pkg pkg2 0.11.1
run install.ps1 -GameDir "$G"
expect_rc 0 "update"
expect '^Updated InfiniteTogether from 0\.11\.0 to 0\.11\.1 \(your settings are kept\)' "update says from what to what"
same "$B/dinput8.dll" "$P/dinput8.dll" "the new dinput8.dll is in place"
if grep -q 'Name=Booker' "$B/InfiniteTogether.ini"; then ok "the settings survived the update"; else bad "the settings survived the update"; fi
run install.ps1 -Check -GameDir "$G"
expect "name 'Booker', last host address 100\.64\.1\.2" "Check shows the settings"
expect 'Dev\] Commands=1: developer commands are ON' "Check warns about developer commands left on"
expect 'Combat\] CopyMode=2: an experimental setting' "Check warns about an experimental copy mode"
expect 'Tailscale +: address 100\.101\.102\.103' "Check finds the Tailscale address"
expect '1 error line\(s\)' "Check counts the error lines of the last log"
P="$T/pkg1"
run install.ps1 -Check -GameDir "$G"
expect 'NOT the file in this folder: run Install\.cmd to update' "Check from an older folder says the installed file differs"
P="$T/pkg2"
run uninstall.ps1 -GameDir "$G"
expect_rc 0 "uninstall"
expect '^InfiniteTogether is removed\.' "uninstall says so"
restored plain "the game folder is exactly as before the install"
run uninstall.ps1 -GameDir "$G"
expect_rc 0 "uninstall when nothing is installed"
expect 'is not installed in .* Nothing to do' "it says there is nothing to do"

head1 "installer: another mod's dinput8.dll is kept"
new_game chained
printf 'MZ some other mod loader' >"$B/dinput8.dll"
listing "$G" >"$T/chained.before"
new_pkg pkg3 0.11.0
run install.ps1 -GameDir "$G"
expect_rc 0 "install next to another mod"
expect "Another mod's dinput8\.dll was found" "install says it keeps the other mod"
same "$B/dinput8.dll" "$P/dinput8.dll" "our dinput8.dll is the one the game loads"
same "$B/dinput8_chain.dll" <(printf 'MZ some other mod loader') "the other mod's DLL is chained"
same "$B/dinput8.dll.infinitetogether.bak" <(printf 'MZ some other mod loader') "and backed up"
run install.ps1 -GameDir "$G"
expect_rc 0 "install again next to another mod"
same "$B/dinput8_chain.dll" <(printf 'MZ some other mod loader') "the chained DLL is still the other mod's (not ours)"
run uninstall.ps1 -GameDir "$G"
expect_rc 0 "uninstall next to another mod"
expect 'Restored the dinput8\.dll that was there before' "uninstall says it put the other mod back"
restored chained "the game folder is exactly as before, the other mod's DLL included"

head1 "installer: things that must stop it"
new_game stops
new_pkg pkg4 0.11.0
printf 'cut off' >"$P/dinput8.dll"
run install.ps1 -GameDir "$G"
expect_rc 1 "a damaged dinput8.dll"
expect '^NOT DONE: dinput8\.dll in this folder is not the file this package was made with' "it says the download is damaged"
restored stops "nothing was touched"
new_pkg pkg5 0.11.0
IT_TEST_GAME_RUNNING=1 run install.ps1 -GameDir "$G"
expect_rc 1 "the game is running"
expect '^NOT DONE: BioShock Infinite is running\. Close the game first' "it says to close the game"
restored stops "nothing was touched"
rm "$P/dinput8.dll"
run install.ps1 -GameDir "$G"
expect_rc 1 "started without the DLL next to it (from inside the zip)"
expect '^NOT DONE: dinput8\.dll is not in this folder\. If you started this from inside the zip' "it says to unzip first"
new_pkg pkg6 0.11.0
run install.ps1 -GameDir "$T/nowhere"
expect_rc 1 "a wrong -GameDir"
expect '^NOT DONE: BioShockInfinite\.exe not found under' "it says the game is not there"
new_pkg pkg7 0.11.0 0000000000000000000000000000000000000000000000000000000000000000
run install.ps1 -GameDir "$G"
expect_rc 0 "another game build installs anyway"
expect '^Game build +: DIFFERENT from the one this mod version was checked on' "but it warns about the game build"
run uninstall.ps1 -GameDir "$G"
restored stops "and uninstalls cleanly"

head1 "installer: finding the game, older installs, options"
new_game found
new_pkg pkg8 0.11.0
mkdir -p "$T/steam/steamapps"
printf '"libraryfolders"\n{\n\t"0"\n\t{\n\t\t"path"\t\t"%s"\n\t}\n\t"1"\n\t{\n\t\t"path"\t\t"%s"\n\t}\n}\n' "$T/steam" "$T/found" >"$T/steam/steamapps/libraryfolders.vdf"
IT_TEST_STEAM="$T/steam" run install.ps1
expect_rc 0 "install without -GameDir (a second Steam library from libraryfolders.vdf)"
same "$B/dinput8.dll" "$P/dinput8.dll" "it found the game there"
run install.ps1 -Check
expect_rc 1 "without a Steam path and without -GameDir"
expect 'NOT DONE: BioShock Infinite was not found in any Steam library' "it says how to give the folder"
run install.ps1 -Check -GameDir "$B"
expect_rc 0 "-GameDir may be the Binaries/Win32 folder itself"
expect '^Mod +: installed, 0\.11\.0' "and the mod is found there"
# A record written by 0.10.0: no version, and it does not list InfiniteTogether.cmd.
printf '{ "installedUtc": "2026-12-13T00:00:00Z", "chained": false, "files": ["dinput8.dll", "dinput8.pdb", "InfiniteTogether.log", "InfiniteTogether.ini", "NameDump.txt", "ObjectDump.txt", "ClassDump.txt"] }\n' >"$B/InfiniteTogether.install.json"
printf 'god\n' >"$B/InfiniteTogether.cmd"
printf '[Lobby]\nName=Liz\n' >"$B/InfiniteTogether.ini"
printf 'log\n' >"$B/InfiniteTogether.log"
printf '[Lobby]\nName=Elizabeth\n' >"$B/InfiniteTogether.2.ini"
printf 'log of copy 2\n' >"$B/InfiniteTogether.2.log"
IT_TEST_FIREWALL=1 run uninstall.ps1 -GameDir "$G" -KeepSettings
expect_rc 0 "uninstall of an install made by 0.10.0, keeping the settings"
expect 'the firewall rule added by Firewall\.cmd is still there' "it points at the firewall rule"
no_file "$B/InfiniteTogether.cmd" "the command file of a test session is removed too"
no_file "$B/dinput8.dll" "the DLL is removed"
is_file "$B/InfiniteTogether.ini" "the settings are kept, as asked"
is_file "$B/InfiniteTogether.2.ini" "and those of a second copy of the game"
no_file "$B/InfiniteTogether.2.log" "the log of a second copy is removed"
rm "$B/InfiniteTogether.ini" "$B/InfiniteTogether.2.ini"
restored found "and nothing else is left"
# No record at all (the DLL was copied by hand): uninstall still removes it.
cp "$P/dinput8.dll" "$B/dinput8.dll"
run uninstall.ps1 -GameDir "$G"
expect_rc 0 "uninstall without an install record"
restored found "the hand-copied DLL is removed"

head1 "installer: one more copy of the game on the same PC (second_copy.ps1)"
new_game copies
new_pkg pkgc 0.11.2
C="$T/copies-config"  # the game's own settings folder (Documents\My Games\...\Config)
K="$T/copies-kept"    # where second_copy.ps1 keeps the display settings
mkdir -p "$C"
printf 'ResX=1920\nDisplayMode=2\n' >"$C/XUserOptions.ini"
printf 'engine\n' >"$C/XEngine.ini"
printf 'game\n' >"$C/XGame.ini"
printf 'keys\n' >"$C/XInput.ini"
listing "$C" >"$T/copies-config.before"
settings_back() { if diff -q <(listing "$C") "$T/copies-config.before" >/dev/null; then ok "$1"; else bad "$1" "$(diff <(listing "$C") "$T/copies-config.before" | head -4 | tr '\n' '|')"; fi; }
S="$T/copies-saves"   # where it keeps copies of the saves
mkdir -p "$T/copies-steam/userdata/111/8870/remote" "$T/copies-steam/userdata/111/220" "$T/copies-steam/userdata/222/8870"
printf 'clash save' >"$T/copies-steam/userdata/111/8870/remote/DLCA_Save-1.sav"
printf 'profile' >"$T/copies-steam/userdata/222/8870/profile.bin"
printf 'another game' >"$T/copies-steam/userdata/111/220/x.sav"
export IT_TEST_STEAM="$T/copies-steam"
copy() { run second_copy.ps1 "$@" -ConfigDir "$C" -BackupDir "$K" -SaveCopyDir "$S"; }
copy -GameDir "$G"
expect_rc 1 "one more copy without the mod installed"
expect 'NOT DONE: InfiniteTogether is not installed in this game' "it says to install first"
run install.ps1 -GameDir "$G"
copy -GameDir "$G"
expect_rc 0 "a copy when none runs"
expect 'STARTED .*BioShockInfinite\.exe \| in .*Binaries.Win32 \| -AllowMultipleInstances$' "the exe starts in its own folder with the game's own switch"
expect '^Started copy 1 of the game' "it is counted as the first copy"
expect 'this is the first one' "it says so"
expect 'ONLY THEN run this again for the second copy' "and to enter the hub before the second copy starts"
expect 'press Esc,$' "it warns about the game's 'Failed to Load Game' box"
no_file "$K/saved.json" "no display settings are kept without -Window"
expect '^Kept a copy of your saves in ' "a copy of the saves is kept first"
one=$(find "$S" -mindepth 1 -maxdepth 1 -type d | head -1)
same "$one/111/8870/remote/DLCA_Save-1.sav" "$T/copies-steam/userdata/111/8870/remote/DLCA_Save-1.sav" "the Clash save is in it"
same "$one/222/8870/profile.bin" "$T/copies-steam/userdata/222/8870/profile.bin" "and a second Steam user's saves"
no_file "$one/111/220" "other games' saves are not copied"
IT_TEST_GAME_RUNNING=1 copy -GameDir "$G"
expect '^Started copy 2 of the game \(process 4242\)' "with the game running it is the second copy"
expect 'click Join with the address 127\.0\.0\.1' "it says how to connect the two"
copy -GameDir "$G" -Window 960x540@960,40 -NoWait
expect_rc 0 "a copy in a window"
expect 'STARTED .* \| -AllowMultipleInstances -windowed -ResX=960 -ResY=540 -PosX=960 -PosY=40$' "the window size and place go on the command line"
expect 'Kept a copy of your display settings \(XUserOptions\.ini, XEngine\.ini, XGame\.ini\)' "the display settings are kept first"
expect 'run this again with -Restore' "with -NoWait it says how to put them back"
is_file "$K/saved.json" "the record of the kept settings is written"
printf 'ResX=960\nDisplayMode=0\n' >"$C/XUserOptions.ini"  # what the game does with -ResX
printf 'engine 960\n' >"$C/XEngine.ini"
copy -GameDir "$G" -Window 1280x720 -NoWait
expect 'already kept from an earlier start' "a second windowed start does not overwrite the kept settings"
IT_TEST_GAME_RUNNING=1 copy -Restore
expect_rc 1 "putting the settings back while the game runs"
expect 'The game is still running' "it says to close every copy first"
is_file "$K/saved.json" "and the kept settings stay"
copy -Restore
expect_rc 0 "putting the settings back"
expect 'Your display settings are back as they were' "it says so"
settings_back "the settings folder is exactly as before"
no_file "$K/saved.json" "nothing is kept any more"
copy -Restore
expect_rc 0 "-Restore with nothing kept"
expect 'No kept display settings to put back' "it says there is nothing to do"
copy -GameDir "$G" -Window 1280x720
expect_rc 0 "a copy in a window, waiting for the game to close"
expect 'Leave this window open' "it says to leave the window open"
expect 'Your display settings are back as they were' "the settings are put back once no copy runs"
settings_back "the settings folder is as before again"
copy -GameDir "$G" -Window huge
expect_rc 1 "a -Window that is not a size"
expect "NOT DONE: -Window 'huge' is not a size" "it says how to write one"
n=$(find "$S" -mindepth 1 -maxdepth 1 -type d | wc -l)
if ((n == 5)); then ok "only the newest 5 copies of the saves are kept"; else bad "only the newest 5 copies of the saves are kept" "$n folders in $S"; fi
mkdir -p "$S/my own folder"
copy -GameDir "$G" -NoSaveCopy
expect_rc 0 "a start with -NoSaveCopy"
if grep -q 'Kept a copy of your saves' "$OUTTXT"; then bad "-NoSaveCopy keeps no copy"; else ok "-NoSaveCopy keeps no copy"; fi
copy -GameDir "$G"
if [[ -d "$S/my own folder" ]]; then ok "a folder it did not make is never removed"; else bad "a folder it did not make is never removed"; fi
IT_TEST_STEAM="$T/no-steam-here" copy -GameDir "$G"
expect_rc 0 "a start when the saves are not found"
expect 'Your saves were not found' "it says no copy was kept and starts anyway"
unset IT_TEST_STEAM
printf 'log of copy 2\n' >"$B/InfiniteTogether.2.log"
printf 'link\n' >"$B/InfiniteTogether.3.cmd"
run uninstall.ps1 -GameDir "$G"
expect_rc 0 "uninstall after a two-copy session"
restored copies "the files of the other copies are removed too"

head1 "installer: the package (package.ps1 -NoBuild on a fake build)"
K="$T/pkgrepo"
mkdir -p "$K/scripts" "$K/src/core" "$K/docs" "$K/build/Release" "$K/build/_deps/minhook-src" \
  "$K/build/_deps/imgui-src" "$K/build/_deps/enet-src"
cp "$REPO"/scripts/*.ps1 "$REPO"/scripts/*.cmd "$REPO"/scripts/README-package.txt "$K/scripts/"
cp "$REPO/src/core/version.h" "$K/src/core/"
cp "$REPO/docs/two_pc_test.md" "$K/docs/"
cp "$REPO/LICENSE" "$K/"
printf 'MZ fake dll' >"$K/build/Release/dinput8.dll"
printf 'pdb' >"$K/build/Release/dinput8.pdb"
printf 'MinHook license text\n' >"$K/build/_deps/minhook-src/LICENSE.txt"
printf 'Dear ImGui license text\n' >"$K/build/_deps/imgui-src/LICENSE.txt"
printf 'ENet license text\n' >"$K/build/_deps/enet-src/LICENSE"
VER=$(grep -oE 'kModVersion\s*=\s*"[0-9.]+' -z "$REPO/src/core/version.h" | tr -d '\0' | grep -oE '[0-9]+\.[0-9]+\.[0-9]+' | head -n1)
RC=0
"$PW" -NoLogo -NoProfile -File "$K/scripts/package.ps1" -NoBuild >"$OUTTXT" 2>&1 || RC=$?
expect_rc 0 "package.ps1 -NoBuild"
expect "^Package: .*InfiniteTogether-$VER\.zip\$" "the zip is named for version.h's version ($VER)"
KS="$K/dist/InfiniteTogether-$VER"
for f in dinput8.dll dinput8.pdb Install.cmd Uninstall.cmd Check.cmd Firewall.cmd SecondCopy.cmd install.ps1 \
         uninstall.ps1 common.ps1 README.txt TWO-PC-TEST.md LICENSE.txt THIRD-PARTY-NOTICES.txt \
         InfiniteTogether.build.json; do
  is_file "$KS/$f" "the package has $f"
done
is_file "$K/dist/InfiniteTogether-$VER.zip" "the zip is there"
if grep -q "\"version\": *\"$VER\"" "$KS/InfiniteTogether.build.json"; then ok "build.json names the version"
else bad "build.json names the version" "$(tr -d '\n' <"$KS/InfiniteTogether.build.json")"; fi
for l in MinHook 'Dear ImGui' ENet; do
  if grep -q "^$l license text" "$KS/THIRD-PARTY-NOTICES.txt"; then ok "the notices carry $l's license"
  else bad "the notices carry $l's license"; fi
done
if grep -q "^InfiniteTogether $VER - " "$KS/README.txt"; then ok "README.txt names the version"; else bad "README.txt names the version"; fi
rm -f "$K/build/_deps/enet-src/LICENSE"
RC=0
"$PW" -NoLogo -NoProfile -File "$K/scripts/package.ps1" -NoBuild >"$OUTTXT" 2>&1 || RC=$?
if ((RC != 0)); then ok "no package without a library's license (exit $RC)"; else bad "no package without a library's license"; fi
expect 'The license of ENet .* was not found' "it says which license is missing"

summary
((FAILS == 0))
