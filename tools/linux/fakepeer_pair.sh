#!/usr/bin/env bash
# tools/linux/fakepeer_pair.sh: two tools/fakepeer instances under wine on loopback (one hosts
# with --bind 127.0.0.1, one joins 127.0.0.1), each ending by itself (--seconds), with checks
# on what both print. No game and no Windows needed.
#
#   tools/linux/fakepeer_pair.sh                    every scenario
#   tools/linux/fakepeer_pair.sh wave death         only these
#   tools/linux/fakepeer_pair.sh --list             list the scenarios
#
# Scenarios:
#   connect    plain host vs join: both reach Connected, State packets flow both ways
#   wave       host --enemies (3 pistol + 2 melee) --hp 300 vs join --shoot 120 --every 300:
#              5 spawns, every hit applied and acked, all 5 die with killer = client
#   ownership  host --target-client 2 vs a plain join: the join owns #1 and #2 and sends
#              OwnedStates; the host follows them (client-driven), never the others
#   restart    host --target-client 2 --restart-after 6: WaveRestart, fresh ids, the join
#              clears its table and owns the new #6/#7
#   death      join --die-after 4 vs a 1-enemy host: Died, then Respawned 5 s later, wave 1
#   request    join --request-restart-after 6 (the client's restart button, protocol 6): the
#              host gets RestartRequest, follows with EnemiesReset and a fresh wave (#6-#10)
#   hostrequest host --request-restart-after 8: the join gets RestartRequest, clears its table
#              and sees the fresh wave (#6-#10)
#   gait       host --stop-go --crouch (protocol 7): the join sees every circling enemy walk and
#              brake, the standing one brake and crouch, all in section 0; both sides get the
#              other's "game's own" wave counter
#   nogait     host --stop-go --no-gait: no gait is sent, the join reports none
#   section    host --section 1 --target-client 2: spawns and gaits say section 1, and the join
#              reports the enemies it owns in section 1 too (not 0)
#   player     host --player-section 1 vs join --player-section same (0.9.3): the join sees the
#              host's player in floating section 1 and then says 1 itself, which the host sees
#   wavewait   join --wave-wait 5 --shoot 120 (0.9.3): its game counter says "wave 0 of 0, not
#              active" for 5 s and it sends no hit in that time; then wave 1 of 15 and the hits
#   actions    (protocol 8) host --weapon/--vigor --fire 8 with reload, melee and cast timers vs
#              join --weapon --fire 2: each sees what the other holds, its shots and its actions
#   money      host --earn 50 --earn-every 3 vs a plain join: the join adds each 50 after the
#              grace time (shared income); the host adds nothing
#   moneymatch the same host vs join --echo-income (both games pay the same event): both match
#              it and neither adds anything
#   moneysep   host --money-mode 0 vs a join that would share: the host's setting rules, nothing
#              is told or added
#   lobby      both in the main menu with names; both press Ready; the host goes on to the hub:
#              each sees the other's name, Ready and place, and Ready ends when the host leaves
#   going      host --place-then arena:zep --going <painting> vs join in the hub: the join gets
#              the painting, follows after 3 s, and the host sees it in the arena
#   ask        join --ask zep: the host is asked for the arena
#   Protocol 10 (0.12.0):
#   play       both in the main menu and Ready; the host presses Play (--start-after): the join
#              is told, and both go menu -> loading -> hub by themselves (--follow)
#   waveready  both in arena ZEP; the join uses its armory door at wave counter 3, the host
#              answers ready 2 s later (--answer-ready): each side hears the other's ready
#   reject     join --hash 000...: the exe mismatch is rejected, the host keeps listening
#   Protocol 9 (0.11.0), a link that can be picked up again:
#   resume     join --shoot --drop-after 6: its link dies, it connects again by itself within
#              seconds while the host still holds the dead connection: the session continues,
#              same enemy ids, the hits made meanwhile arrive afterwards, none is applied twice
#   resumekill host --kill-every 4 vs join --drop-after 5 --away 6: the host kills while the
#              join is away; after its Rejoin the roster tells the join which copies died
#   hostdrop   host --drop-after 6 vs join --shoot: the join shoots into a dead line until its
#              own timeout, connects again, and sends those hits again; each is applied once
#   repeat     join --shoot --repeat-every 3: every third hit arrives twice, the host applies
#              each once
#   leave      the join ends on purpose: the host says "player left" and expects nobody back; a
#              second join after it starts a NEW session and its hits (numbered from 1 again)
#              count
#   full       a second join while the first is connected is told the session is full, and the
#              first one's session is not disturbed
#   liz        0.11.0: each side's fake Elizabeth throws (--toss-every): the other side hears she is
#              there, every throw's stages in order (salts +75 caught, health +400 caught, ammo
#              lost) and gets the overlay's line for each catch and miss
#   allies     0.11.0: the host announces every enemy with its spawner and rank there; one enemy
#              is the host's ally (kEnemyFriendly): the join is told, never owns it, and the host
#              never gives it away; --no-spawner announces them as 0.10.0 did
#   skyline    0.11.0: each side's player rides a skyline, falls and lands (--rail): the other
#              side sees every change (rail, air, ground); enemies #2 and #3 ride (--riding 2):
#              the join is told, and for #2, which it owns, its OwnedStates say its copy rides
#   possess    0.13.0: the join possesses enemy #1 (--possess): the host keeps it with the join and
#              flags it friendly; the join keeps it; 10 s later it is released and an enemy again
#   turret     0.13.0: the host's player destroys a placed turret (--turret-hit): the join's copy
#              takes the same damage down to 1 health, holds its fire while the host's is destroyed
#              and fires again when the host's comes back; the host's never holds its fire
#   railspot   0.13.0: the host rides a skyline with a rail piece (--rail-piece): the join gets the
#              piece, the distance, the speed and the hang under the rail, and when it is off
#   skyclips   0.14.0: the host rides with the real physics values (--rail-drop): the join sees
#              16 on the rail, 17 for the drop, 2 in the fall and 1 on the ground, in that order
#
# Environment: IT_PAIR_ARCH (i686 = the game's bitness, default; or x86_64), IT_PAIR_PORT
# (default 7777), FAKEPEER (a fakepeer.exe to use; default: the one check.sh fakepeer builds,
# built on demand), IT_BUILD_DIR (output: <dir>/pair/<scenario>/{host,join}.txt).
# Exit status: 0 = every check passed, 1 = a check failed, 2 = bad usage or no wine.
set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/lib.sh"

SCENARIOS=(connect wave ownership restart death request hostrequest gait nogait section player wavewait
           actions money moneymatch moneysep lobby going ask play waveready reject
           resume resumekill hostdrop repeat leave full allies liz skyline possess turret railspot skyclips)
ARCH="${IT_PAIR_ARCH:-i686}"
PORT="${IT_PAIR_PORT:-7777}"
FP="${FAKEPEER:-$OUT/fakepeer/$ARCH/fakepeer.exe}"
WAVE="DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn:3,DLCA_Arc_Melee.DLCA_Melee_Pawn:2"

# ---- running a pair --------------------------------------------------------------------------
SC=""      # current scenario
D="" H="" J="" X=""  # its output dir, host and join output, a second join's
HRC=0 JRC=0 XRC=0    # exit codes
# A second join for the next run_pair only: started EXTRA_AFTER seconds after the first one,
# running EXTRA_SECONDS, with EXTRA_ARGS; its output is $X.
EXTRA_AFTER="" EXTRA_SECONDS=0
EXTRA_ARGS=()
HOST_UP=no       # the host printed "Hosting: waiting"
trap 'kill $(jobs -p) 2>/dev/null || true' EXIT  # only the fakepeers this script started

# run_pair <host seconds> <join seconds> <host args...> -- <join args...>
# The host starts first; the join starts once the host listens, and ends before the host.
run_pair() {
  local hs=$1 js=$2
  shift 2
  local -a hargs=() jargs=()
  while (($#)) && [[ $1 != -- ]]; do hargs+=("$1"); shift; done
  (($#)) && shift
  jargs=("$@")
  D="$OUT/pair/$SC"
  H="$D/host.txt"
  J="$D/join.txt"
  rm -rf "$D"
  mkdir -p "$D"
  local -a hcmd=(host "$PORT" --bind 127.0.0.1 --seconds "$hs" "${hargs[@]}")
  local -a jcmd=(join 127.0.0.1 "$PORT" --seconds "$js" "${jargs[@]}")
  printf 'wine %s %s\nwine %s %s\n' "$FP" "${hcmd[*]}" "$FP" "${jcmd[*]}" >"$D/commands.txt"
  say "  host: fakepeer ${hcmd[*]}"
  say "  join: fakepeer ${jcmd[*]}"
  HRC=0 JRC=0 XRC=0 HOST_UP=no
  X="$D/join2.txt"
  timeout $((hs + 60)) wine "$FP" "${hcmd[@]}" >"$H" 2>&1 &
  local hpid=$! waited=0
  until grep -q 'Hosting: waiting' "$H" 2>/dev/null; do
    # A host that cannot listen (port in use) prints Error but runs on and exits 0: stop it.
    if ! kill -0 "$hpid" 2>/dev/null || grep -q 'Error: ' "$H" 2>/dev/null || ((waited >= 600)); then  # 60 s for wine to start
      kill "$hpid" 2>/dev/null || true
      wait "$hpid" || HRC=$?
      JRC=-1
      return 1
    fi
    sleep 0.1
    waited=$((waited + 1))
  done
  # The line must be there while the host still runs: a fakepeer whose stderr is buffered
  # (an old UCRT build) only writes it when it ends, and a join started then finds nobody.
  if ! kill -0 "$hpid" 2>/dev/null; then
    say "  the host had already ended when 'Hosting: waiting' showed up (its output is buffered?)"
    wait "$hpid" || HRC=$?
    JRC=-1
    return 1
  fi
  HOST_UP=yes
  timeout $((js + 60)) wine "$FP" "${jcmd[@]}" >"$J" 2>&1 &
  local jpid=$! xpid=""
  if [[ -n $EXTRA_AFTER ]]; then
    local -a xcmd=(join 127.0.0.1 "$PORT" --seconds "$EXTRA_SECONDS" "${EXTRA_ARGS[@]}")
    printf 'after %s s: wine %s %s\n' "$EXTRA_AFTER" "$FP" "${xcmd[*]}" >>"$D/commands.txt"
    say "  second join, $EXTRA_AFTER s later: fakepeer ${xcmd[*]}"
    (sleep "$EXTRA_AFTER"; exec timeout $((EXTRA_SECONDS + 60)) wine "$FP" "${xcmd[@]}") >"$X" 2>&1 &
    xpid=$!
  fi
  wait "$jpid" || JRC=$?
  if [[ -n $xpid ]]; then wait "$xpid" || XRC=$?; fi
  wait "$hpid" || HRC=$?
  sed -i 's/\r$//' "$H" "$J"  # wine's console output has CRLF line ends
  [[ -n $xpid ]] && sed -i 's/\r$//' "$X"
  say "  exit codes: host $HRC, join $JRC${xpid:+, second join $XRC} (output in $D)"
  EXTRA_AFTER="" EXTRA_SECONDS=0 EXTRA_ARGS=()
}

# ---- checks ----------------------------------------------------------------------------------
SC_FAILS=0
ok() { result PASS "$SC: $1" "${2:-}"; }
bad() { result FAIL "$SC: $1" "${2:-}"; SC_FAILS=$((SC_FAILS + 1)); }
cnt() { grep -cE -- "$2" "$1" || true; }  # file regex
side() {
  if [[ $1 == "$H" ]]; then echo host; elif [[ $1 == "$X" ]]; then echo "second join"; else echo join; fi
}
expect() {  # file regex what
  if grep -qE -- "$2" "$1"; then ok "$3" "$(grep -m1 -E -- "$2" "$1" | cut -c1-90)"
  else bad "$3" "no $(side "$1") line matches /$2/"; fi
}
expect_none() {  # file regex what
  local n
  n=$(cnt "$1" "$2")
  if ((n == 0)); then ok "$3"; else bad "$3" "$n $(side "$1") line(s) match /$2/: $(grep -m1 -E -- "$2" "$1")"; fi
}
expect_num() {  # what actual op expected  (op: -eq -ge -le)
  local pass=no
  case "$3" in
    -eq) (($2 == $4)) && pass=yes ;;
    -ge) (($2 >= $4)) && pass=yes ;;
    -le) (($2 <= $4)) && pass=yes ;;
  esac
  if [[ $pass == yes ]]; then ok "$1" "$2"; else bad "$1" "got $2, want $3 $4"; fi
}
expect_rc() {  # host-rc join-rc
  expect_num "host exit code" "$HRC" -eq "$1"
  expect_num "join exit code" "$JRC" -eq "$2"
}
expect_last() {  # file regex what: the last "Connected" status line (printed every second) matches
  local l
  l=$(grep -E '^\[ *[0-9.]+s\] Connected' "$1" | tail -n 1 || true)
  if grep -qE -- "$2" <<<"$l"; then ok "$3" "${l%%Connected*}... $(grep -oE -- "$2" <<<"$l")"
  else bad "$3" "last $(side "$1") status: ${l:-none}"; fi
}
status_num() {  # file regex-with-one-group: the number in the last Connected status line
  grep -E '^\[ *[0-9.]+s\] Connected' "$1" | tail -n 1 | sed -nE "s/.*$2.*/\1/p" | grep . || echo 0
}
ids() {  # file regex: the sorted distinct "#<n>" ids (first in each matching line), space separated
  grep -E -- "$2" "$1" | sed -nE 's/^[^#]*#([0-9]+).*/\1/p' | sort -n | uniq | tr '\n' ' ' | sed 's/ $//' || true
}

# ---- scenarios -------------------------------------------------------------------------------
sc_liz() {
  run_pair 22 16 --toss-every 3 -- --toss-every 4 || return 0
  expect_rc 0 0
  expect "$J" "^liz    the other player's Elizabeth is there$" "join: the host's Elizabeth is there"
  expect "$H" "^liz    the other player's Elizabeth is there$" "host: the join's Elizabeth is there"
  expect "$J" "^liz    the other player's Elizabeth: throw 1 salts offered$" "join: host's throw 1 offered"
  expect "$J" "^liz    the other player's Elizabeth: throw 1 salts caught \(\+75\)$" "join: host's throw 1 caught, +75"
  expect "$J" "^liz    line: Elizabeth threw the other player salts \(\+75\)$" "join: the overlay's line for it"
  expect "$J" "^liz    the other player's Elizabeth: throw 2 health caught \(\+400\)$" "join: host's throw 2 (health)"
  expect "$J" "^liz    the other player's Elizabeth: throw 3 ammo lost$" "join: host's throw 3 missed"
  expect "$J" "^liz    line: The other player missed Elizabeth's ammo$" "join: the line for a miss"
  expect "$H" "^liz    the other player's Elizabeth: throw 2 health caught \(\+400\)$" "host: the join's throws too"
  # Every stage once, in order: offered before caught for each throw.
  local o c
  o=$(grep -nE "^liz    the other player's Elizabeth: throw 1 salts offered$" "$J" | head -n1 | cut -d: -f1)
  c=$(grep -nE "^liz    the other player's Elizabeth: throw 1 salts caught" "$J" | head -n1 | cut -d: -f1)
  expect_num "join: throw 1 offered before caught (lines $o, $c)" "$(( ${c:-0} > ${o:-0} ? 1 : 0 ))" -eq 1
  expect_num "join: throw 1 caught once" "$(cnt "$J" "^liz    the other player's Elizabeth: throw 1 salts caught")" -eq 1
}

sc_skyline() {
  # #1 and #2 are the client's (#1 stands; #2 circles and rides); #3 rides at the host.
  run_pair 24 18 --enemies "$WAVE" --target-client 2 --riding 2 --rail 2 -- --rail 3 || return 0
  expect_rc 0 0
  expect "$J" '^move   the other player rides a skyline \(physics 255\)$' "join: the host rides a skyline"
  expect "$J" '^move   the other player is in the air \(physics 2\)$' "join: the host falls off it"
  expect "$J" '^move   the other player is on the ground \(physics 1\)$' "join: the host lands"
  expect "$H" '^move   the other player rides a skyline \(physics 255\)$' "host: the join rides a skyline"
  expect "$H" '^move   the other player is in the air \(physics 2\)$' "host: the join falls off it"
  expect_num "join: the host's rides seen more than once" "$(cnt "$J" '^move   the other player rides a skyline')" -ge 2
  # Order: rail, then air, then ground (the first of each after the first rail).
  local r a g
  r=$(grep -nE '^move   the other player rides a skyline' "$J" | head -n1 | cut -d: -f1)
  a=$(grep -nE '^move   the other player is in the air' "$J" | head -n1 | cut -d: -f1)
  g=$(awk -v r="${r:-0}" 'NR > r && /^move   the other player is on the ground/ {print NR; exit}' "$J")
  expect_num "join: rail ($r) before air ($a) before ground ($g)" "$(( ${r:-0} < ${a:-0} && ${a:-0} < ${g:-0} ? 1 : 0 ))" -eq 1
  expect "$J" '^riding #2 rides a skyline at z [0-9-]+ \(ours\)$' "join: #2 (ours) rides"
  expect "$J" '^riding #3 rides a skyline at z ' "join: #3 (the host's) rides"
  expect "$J" '^riding #3 is off the skyline' "join: #3 gets off again"
  expect_none "$J" '^riding #[145] ' "join: no other enemy rides"
  expect "$H" '^riding #2 \(client-driven\): the client.s copy rides a skyline$' "host: the client's copy of #2 rides"
  expect "$H" '^riding #2 \(client-driven\): the client.s copy is off the skyline$' "host: and gets off"
  expect_none "$J" '^owner  #2 back to the host' "join keeps #2 while it rides"
}

sc_possess() {
  # #1 and #2 are the client's; the client possesses #1 3 s after owning it, for 10 s.
  run_pair 28 24 --enemies "$WAVE" --target-client 2 -- --possess 3 || return 0
  expect_rc 0 0
  expect "$J" '^owner  #1 is ours now \(client-driven\)' "join owns #1"
  expect "$J" '^possess #1 possessed by our player \(EnemyAct sent\)' "join possesses #1"
  expect "$H" "^possess #1 possessed by the client's player: it stays with the client, flagged friendly$" "host is told"
  expect "$J" "^friend #1 is the host's ally \(stays with the host\)$" "join: the host flags #1 friendly"
  expect_none "$J" '^owner  #1 back to the host' "join keeps #1 while possessed and after"
  expect "$J" '^possess #1 released \(EnemyAct sent\)$' "join releases #1"
  expect "$H" "^possess #1 released by the client's player: back to the usual sharing$" "host is told of the release"
  expect "$J" '^friend #1 is an enemy again$' "join: #1 is an enemy again"
  expect_none "$H" 'not one of ours' "host knows the possessed id"
  local a f
  a=$(grep -n "^possess #1 possessed" "$J" | head -n1 | cut -d: -f1)
  f=$(grep -n "^friend #1 is the host's ally" "$J" | head -n1 | cut -d: -f1)
  expect_num "join: possessed ($a) before the host's friendly flag ($f)" "$(( ${a:-0} < ${f:-0} ? 1 : 0 ))" -eq 1
}

sc_turret() {
  local tp="DLCA_BW_Balloon_A.TheWorld.PersistentLevel.XTurret_0"
  run_pair 28 24 --turret "$tp" --turret-hit 2 -- --turret "$tp" || return 0
  expect_rc 0 0
  expect "$H" '^turret our player hit ours: 0 left \(destroyed\)$' "host destroys its turret"
  expect "$J" "^turret the other game's $tp: life 0, its side's damage 1000, health 0 of 1000, destroyed$" "join hears it destroyed"
  expect_num "join: the host's damage applied in steps" "$(cnt "$J" "^turret the other player's damage: ours [0-9]+ -> [0-9]+$")" -ge 2
  expect "$J" "^turret the other player's damage: ours [0-9]+ -> 1$" "join's copy stops at 1 health"
  expect_none "$J" "^turret the other player's damage: ours [0-9]+ -> 0$" "join's copy is never killed by a write"
  expect "$J" '^turret ours holds its fire \(destroyed in the other game\)$' "join's copy holds its fire"
  expect "$H" '^turret ours is back \(a new instance\)$' "host's turret comes back"
  expect "$J" "^turret the other game's $tp: life 1, its side's damage 0, health 1000 of 1000$" "join hears the new instance"
  expect "$J" '^turret ours fires again \(back in the fight\)$' "join's copy fires again"
  expect_none "$H" 'holds its fire' "host's turret never holds its fire"
  expect "$H" "^turret the other game's $tp: life 0, its side's damage 0, health " "host hears the join's copy"
}

sc_railspot() {
  local rp="DLCA_FAKE.TheWorld.PersistentLevel.XSplineLoftActor_7"
  run_pair 20 16 --rail 3 --rail-piece "$rp" -- --rail 2 || return 0
  expect_rc 0 0
  expect "$J" "^rail   the other player rides $rp at [0-9]+ \(speed 1000, section 0\), 90 units under the rail$" "join gets the host's rail spot"
  expect_num "join: rail spot lines while riding" "$(cnt "$J" "^rail   the other player rides $rp")" -ge 3
  expect "$J" '^rail   the other player is off the rail piece$' "join: the host gets off"
  expect_none "$H" '^rail   the other player rides' "host: the join sends no rail piece (none given)"
}

sc_skyclips() {
  # The host rides 3 s with the real physics values (--rail-drop): 16 on the rail, 17 for the drop,
  # then 2, then 1 on the ground. What the watcher's stand-in plays is game-side (puppet.cpp,
  # rails.h RideAnim, tested in rails_test); this checks that the values it judges by arrive.
  run_pair 20 16 --rail 3 --rail-drop -- || return 0
  expect_rc 0 0
  expect "$J" '^move   the other player rides a skyline \(physics 16\)$' "join: the host rides (PHYS_XTBar)"
  expect "$J" '^move   the other player is in the air \(physics 17\)$' "join: the host drops (PHYS_XTBarToGround)"
  expect "$J" '^move   the other player is still in the air \(physics 2\)$' "join: the drop turns into a fall"
  expect "$J" '^move   the other player is on the ground \(physics 1\)$' "join: the host lands"
  expect_none "$J" 'physics 255' "join: every value read (none is 'not read')"
  local r a f g
  r=$(grep -nE '^move   the other player rides a skyline' "$J" | head -n1 | cut -d: -f1)
  a=$(awk -v r="${r:-0}" 'NR > r && /^move   the other player is in the air \(physics 17\)/ {print NR; exit}' "$J")
  f=$(awk -v r="${a:-0}" 'NR > r && /^move   the other player is still in the air \(physics 2\)/ {print NR; exit}' "$J")
  g=$(awk -v r="${f:-0}" 'NR > r && /^move   the other player is on the ground/ {print NR; exit}' "$J")
  expect_num "join: rail ($r), drop ($a), fall ($f), ground ($g) in order" \
    "$(( ${r:-0} > 0 && ${r:-0} < ${a:-0} && ${a:-0} < ${f:-0} && ${f:-0} < ${g:-0} ? 1 : 0 ))" -eq 1
}

sc_allies() {
  # #1 is the client's; #2 is the host's ally; #3..#5 stay with the host.
  run_pair 20 14 --enemies "$WAVE" --target-client 1 --friendly 1 -- || return 0
  expect_rc 0 0
  expect "$J" '^origin #1 spawner DCLA_FAKE_Wave1\|XAIRandomAppearanceGroupSpawner_0 rank 0 faction 6$' "join: #1's spawner and rank"
  expect "$J" '^origin #2 spawner DCLA_FAKE_Wave1\|XAIRandomAppearanceGroupSpawner_1 rank 0 faction 1$' "join: #2's spawner (an ally's faction)"
  expect "$J" '^origin #3 spawner DCLA_FAKE_Wave1\|XAIRandomAppearanceGroupSpawner_0 rank 1 faction 6$' "join: #3 is the second of spawner 0"
  expect "$J" '^origin #5 spawner DCLA_FAKE_Wave1\|XAIRandomAppearanceGroupSpawner_0 rank 2 ' "join: #5 is the third of spawner 0"
  expect "$J" "^friend #2 is the host's ally \(stays with the host\)$" "join: #2 is the host's ally"
  expect_none "$J" '^friend #[13-9]' "join: no other enemy is an ally"
  expect "$J" '^owner  #1 is ours now \(client-driven\)' "join owns #1"
  expect_none "$J" '^owner  #2 is ours now' "join never owns the host's ally"
  # Without spawners (a 0.10.0-style host): no origin lines, the rest as before.
  SC=allies-nospawner
  run_pair 14 8 --enemies "$WAVE" --no-spawner -- || return 0
  expect_rc 0 0
  expect "$J" '^spawn  #5 ' "join: the five enemies are announced"
  expect_none "$J" '^origin ' "join: no spawner without one"
  SC=allies
}

sc_connect() {
  run_pair 18 12 -- || return 0
  expect_rc 0 0
  expect "$H" '^\[net INF\] Connected: connected to 127\.0\.0\.1:[0-9]+' "host reaches Connected"
  expect "$J" "^\[net INF\] Connected: connected to 127\.0\.0\.1:$PORT" "join reaches Connected"
  # ~20 State packets a second each way for ~11 s.
  expect_num "join received host States" "$(status_num "$J" 'recv ([0-9]+)')" -ge 150
  expect_num "host received join States" "$(status_num "$H" 'recv ([0-9]+)')" -ge 150
  expect "$H" '\| remote DLCA_Master_P pos \(' "host sees the join's map and position"
  expect "$J" '\| remote DLCA_Master_P pos \(' "join sees the host's map and position"
  expect "$H" 'Hosting: player left; waiting' "host notices the join leaving, keeps listening"
}

sc_wave() {
  run_pair 22 16 --enemies "$WAVE" --hp 300 -- --shoot 120 --every 300 || return 0
  expect_rc 0 0
  expect "$H" '^fake wave: 5 enemies, 300 hp each' "host builds the wave"
  local spawned dead
  spawned=$(ids "$J" '^spawn  #[0-9]+')
  expect_num "join sees 5 spawns ($spawned)" "$(wc -w <<<"$spawned")" -eq 5
  expect_num "3 of them DLCA_PistolBeta_Pawn" "$(cnt "$J" '^spawn  #[0-9]+ DLCA_Arc_Pistol\.DLCA_PistolBeta_Pawn \(#[0-2]\) .* max 300$')" -eq 3
  expect_num "2 of them DLCA_Melee_Pawn" "$(cnt "$J" '^spawn  #[0-9]+ DLCA_Arc_Melee\.DLCA_Melee_Pawn \(#[01]\) .* max 300$')" -eq 2
  expect "$J" '^wave   DLCA_BW 1 phase 1 left 5 \| game wave 1 of 15 active left 5$' "join gets WaveState: wave 1 fighting, 5 left, and the host's game counter"
  expect "$H" '^wave   DLCA_Master_P 0 phase 0 left 0 \| game wave 1 of 15 active left 5$' "host gets the join's game counter"
  # 300 hp, 120 per hit: two hits leave 180 then 60 (acked in EnemyStates), the third kills.
  expect_num "host applies 15 hits of 120" "$(cnt "$H" '^hit    #[0-9]+ on #[0-9]+: 120 \+ 0 shield -> health')" -eq 15
  expect_none "$H" 'refused: dead' "host refuses no hit (none sent at the dead)"
  local id acked=0
  for id in $spawned; do
    grep -qE "^state  #$id health 180 shield 0 acked hit [1-9]" "$J" &&
      grep -qE "^state  #$id health 60 shield 0 acked hit [1-9]" "$J" && acked=$((acked + 1))
  done
  expect_num "join sees 180 then 60 hp, hits acked, on each enemy" "$acked" -eq 5
  dead=$(ids "$J" '^death  #[0-9]+ killer client \(us\)')
  expect_num "join sees 5 deaths, killer = client ($dead)" "$(wc -w <<<"$dead")" -eq 5
  if [[ "$dead" == "$spawned" ]]; then ok "the dead are the spawned"
  else bad "the dead are the spawned" "spawned $spawned, dead $dead"; fi
  expect_num "host: 5 killed by the client" "$(cnt "$H" '^death  #[0-9]+ killed by the client$')" -eq 5
  expect "$H" '^wave   sent wave 1 phase 2 left 0$' "host sends wave cleared"
  expect "$J" '^wave   DLCA_BW 1 phase 2 left 0 \| game wave 1 of 15 not active left 0$' "join gets wave cleared"
  expect "$H" '^wave   DLCA_Master_P 0 phase 0 left 0 \| game wave 1 of 15 not active left 0$' "host gets the join's counter at 0 left"
  expect_last "$J" 'enemies 5 \(owned 0\), deaths 5, hits sent 15' "join's final tally"
}

sc_ownership() {
  run_pair 20 14 --enemies "$WAVE" --target-client 2 -- || return 0
  expect_rc 0 0
  expect "$J" '^owner  #1 is ours now \(client-driven\)' "join owns #1"
  expect "$J" '^owner  #2 is ours now \(client-driven\)' "join owns #2"
  expect_none "$J" '^owner  #[3-9][0-9]* is ours now' "join owns no other enemy"
  expect_none "$J" '^owner  #[0-9]+ back to the host' "join keeps them"
  expect "$H" '^owner  #1 client-driven at \(' "host follows the join's OwnedStates for #1"
  expect "$H" '^owner  #2 client-driven at \(' "host follows the join's OwnedStates for #2"
  expect_none "$H" '^owner  #[3-9][0-9]* client-driven' "host drives the others itself"
  expect_none "$H" 'back to host-driven' "host never falls back while the join reports"
  expect_last "$H" 'client-driven 2, ignored owned 0$' "host at the end: 2 client-driven, 0 reports ignored"
  # Protocol 7: the join's gait for the enemies it owns reaches the host (they walk toward it).
  expect "$H" '^gait   #1 \(client-driven\) walking \(flags 0x01, section 0\)$' "host gets the join's gait for #1"
  expect "$H" '^gait   #2 \(client-driven\) walking \(flags 0x01, section 0\)$' "host gets the join's gait for #2"
  expect_last "$J" 'enemies 5 \(owned 2\)' "join at the end: 5 enemies, 2 owned"
}

sc_restart() {
  run_pair 24 16 --enemies "$WAVE" --target-client 2 --restart-after 6 -- || return 0
  expect_rc 0 0
  expect "$H" '^event  sent WaveRestart \(wave 1\)$' "host sends WaveRestart"
  expect_num "host respawns 5 with new ids" "$(cnt "$H" '^spawn  #(6|7|8|9|10) .*\(restarted wave\)$')" -eq 5
  expect_num "host announces 5 left twice (start, restart)" "$(cnt "$H" '^wave   sent wave 1 phase 1 left 5$')" -ge 2
  expect "$J" '^event  peer WaveRestart \(wave 1, map DLCA_Master_P\)$' "join gets WaveRestart"
  expect "$J" '^event  enemy table cleared$' "join clears its enemy table"
  local after
  sed -n '/^event  enemy table cleared/,$p' "$J" >"$D/join_after_restart.txt"
  after=$(ids "$D/join_after_restart.txt" '^spawn  #[0-9]+')
  if [[ "$after" == "6 7 8 9 10" ]]; then ok "join spawns #6-#10 after the clear" "$after"
  else bad "join spawns #6-#10 after the clear" "got: $after"; fi
  expect "$D/join_after_restart.txt" '^owner  #6 is ours now' "join owns the new #6"
  expect "$D/join_after_restart.txt" '^owner  #7 is ours now' "join owns the new #7"
  expect "$H" '^owner  #6 client-driven at' "host follows the join for #6"
  expect "$H" '^owner  #7 client-driven at' "host follows the join for #7"
  expect_last "$J" 'enemies 5 \(owned 2\)' "join ends with 5 enemies, 2 owned (no stale ids)"
  # OwnedStates for #1/#2 still in flight at the restart are ignored by the host: expected, few.
  say "  info: host's final 'ignored owned' count: $(status_num "$H" 'ignored owned ([0-9]+)')"
}

sc_death() {
  run_pair 20 14 --enemies "DLCA_Arc_Pistol.DLCA_PistolBeta_Pawn:1" -- --die-after 4 || return 0
  expect_rc 0 0
  expect "$J" '^event  sent Died \(wave 1\); Respawned in 5 s$' "join dies (wave 1 from WaveState)"
  expect "$J" '^event  sent Respawned \(wave 1\)$' "join respawns"
  expect "$H" '^event  peer Died \(wave 1, map DLCA_Master_P\)$' "host gets Died"
  expect "$H" '^event  peer Respawned \(wave 1, map DLCA_Master_P\)$' "host gets Respawned"
  local died resp
  died=$(grep -nE '^event  peer Died' "$H" | head -n1 | cut -d: -f1 || true)
  resp=$(grep -nE '^event  peer Respawned' "$H" | head -n1 | cut -d: -f1 || true)
  if [[ -n "$died" && -n "$resp" ]] && ((died < resp)); then ok "Died before Respawned"
  else bad "Died before Respawned" "lines $died / $resp"; fi
  # The join sends health 0 while dead; the host's status shows it, ~5 lines (one a second).
  expect_num "host shows the join at hp 0 for ~5 s" "$(cnt "$H" '\| remote .* hp 0/1600 ')" -ge 3
  local last
  last=$(grep -E '\| remote .* hp [0-9]+/1600' "$H" | tail -n1 | sed -nE 's/.* hp ([0-9]+)\/1600.*/\1/p')
  expect_num "the join's last reported health" "${last:-0}" -eq 1600
}

sc_request() {
  run_pair 24 16 --enemies "$WAVE" -- --request-restart-after 6 || return 0
  expect_rc 0 0
  expect "$J" '^event  sent RestartRequest \(wave 1\); enemy table cleared$' "join sends RestartRequest"
  expect "$H" '^event  peer RestartRequest \(wave 1, map DLCA_Master_P\)$' "host gets RestartRequest"
  expect "$H" '^event  sent EnemiesReset \(wave 1\)$' "host follows: EnemiesReset"
  expect_num "host respawns 5 with new ids" "$(cnt "$H" '^spawn  #(6|7|8|9|10) .*\(restarted wave\)$')" -eq 5
  expect "$J" '^event  peer EnemiesReset \(wave 1, map DLCA_Master_P\)$' "join gets EnemiesReset"
  local after
  sed -n '/^event  peer EnemiesReset/,$p' "$J" >"$D/join_after_reset.txt"
  after=$(ids "$D/join_after_reset.txt" '^spawn  #[0-9]+')
  if [[ "$after" == "6 7 8 9 10" ]]; then ok "join spawns #6-#10 after the reset" "$after"
  else bad "join spawns #6-#10 after the reset" "got: $after"; fi
  expect_last "$J" 'enemies 5' "join ends with the 5 new enemies only"
}

sc_hostrequest() {
  run_pair 24 18 --enemies "$WAVE" --request-restart-after 8 -- || return 0
  expect_rc 0 0
  expect "$H" '^event  sent RestartRequest \(wave 1\)$' "host sends RestartRequest"
  expect "$J" '^event  peer RestartRequest \(wave 1, map DLCA_Master_P\)$' "join gets RestartRequest"
  expect "$J" '^event  enemy table cleared$' "join clears its enemy table"
  expect_num "host respawns 5 with new ids" "$(cnt "$H" '^spawn  #(6|7|8|9|10) .*\(restarted wave\)$')" -eq 5
  local after
  sed -n '/^event  enemy table cleared/,$p' "$J" >"$D/join_after_request.txt"
  after=$(ids "$D/join_after_request.txt" '^spawn  #[0-9]+')
  if [[ "$after" == "6 7 8 9 10" ]]; then ok "join spawns #6-#10 after the request" "$after"
  else bad "join spawns #6-#10 after the request" "got: $after"; fi
}

sc_gait() {
  run_pair 24 18 --enemies "$WAVE" --stop-go --crouch -- || return 0
  expect_rc 0 0
  # The standing enemy never walks; it crouches 3 s of every 6, its centre 60 units lower.
  expect "$J" '^gait   #1 braking \(flags 0x03, section 0, speed 0\)$' "join: the standing #1 brakes (not walking)"
  expect_none "$J" '^gait   #1 walking' "join: #1 never walks"
  expect "$J" '^crouch #1 crouches at z ' "join: #1 crouches"
  expect "$J" '^crouch #1 stands at z ' "join: #1 stands up again"
  local id both=0 zc zs
  for id in 2 3 4 5; do  # each circler: 4 s walking, then braking, on its own clock
    grep -qE "^gait   #$id walking \(flags 0x01, section 0, speed 1[0-9]{2}\)$" "$J" &&
      grep -qE "^gait   #$id braking \(flags 0x03, section 0, speed [0-9]+\)$" "$J" && both=$((both + 1))
  done
  expect_num "join: each of the 4 circling enemies walks and brakes" "$both" -eq 4
  zc=$(sed -nE 's/^crouch #1 crouches at z (-?[0-9]+)$/\1/p' "$J" | head -n1)
  zs=$(sed -nE 's/^crouch #1 stands at z (-?[0-9]+)$/\1/p' "$J" | head -n1)
  # Printed with %.0f, so the difference is 60 give or take the rounding.
  expect_num "join: #1's centre is ~60 lower while it crouches (stands $zs, crouches $zc)" "$(( ${zs:-0} - ${zc:-0} ))" -ge 59
  expect_num "join: ...and not more" "$(( ${zs:-0} - ${zc:-0} ))" -le 61
  expect "$H" '^wave   DLCA_Master_P 0 phase 0 left 0 \| game wave 1 of 15 active left 5$' "host gets the join's game counter"
  expect "$J" '^wave   DLCA_BW 1 phase 1 left 5 \| game wave 1 of 15 active left 5$' "join gets the host's game counter"
}

sc_nogait() {
  run_pair 16 10 --enemies "$WAVE" --stop-go --no-gait -- || return 0
  expect_rc 0 0
  expect_num "join sees 5 spawns" "$(wc -w <<<"$(ids "$J" '^spawn  #[0-9]+')")" -eq 5
  expect_none "$J" '^gait   ' "join: no gait arrives (all zero on the wire)"
  expect_last "$J" 'enemies 5 \(owned 0\)' "join still tracks the 5 enemies"
}

sc_section() {
  run_pair 18 12 --enemies "$WAVE" --target-client 2 --section 1 -- || return 0
  expect_rc 0 0
  expect_num "join: all 5 spawns say section 1" "$(cnt "$J" '^spawn  #[0-9]+ .* section 1 max 300$')" -eq 5
  expect "$J" '^gait   #[0-9]+ (walking|braking) \(flags 0x0[13], section 1, speed [0-9]+\)$' "join: the host's gait says section 1"
  expect_none "$J" '^gait   #[0-9]+ .*section 0' "join: nothing arrives in section 0"
  expect "$H" '^gait   #1 \(client-driven\) walking \(flags 0x01, section 1\)$' "host: the join reports #1 in section 1"
  expect "$H" '^gait   #2 \(client-driven\) walking \(flags 0x01, section 1\)$' "host: the join reports #2 in section 1"
  expect_none "$H" '^gait   #[0-9]+ \(client-driven\) .*section 0' "host: no owned enemy is reported in section 0"
}

sc_player() {
  run_pair 16 10 --player-section 1 -- --player-section same || return 0
  expect_rc 0 0
  expect "$J" '\| remote DLCA_Master_P pos \([^)]*\) section 1 ' "join sees the host's player in section 1"
  expect "$J" '^player our player is in floating section 1 now' "join moves its player to that section"
  expect_last "$H" '\| remote DLCA_Master_P pos \([^)]*\) section 1 ' "host sees the join's player in section 1"
}

sc_wavewait() {
  run_pair 24 18 --enemies "$WAVE" --hp 300 -- --shoot 120 --every 300 --wave-wait 5 || return 0
  expect_rc 0 0
  expect "$J" '^wave   sent our game wave 0 of 0, not active \(--wave-wait\)$' "join says its wave has not started"
  expect "$H" '^wave   DLCA_Master_P 0 phase 0 left 0 \| game wave 0 of 0 not active left 0$' "host gets the join's counter: not started"
  expect "$J" '^wave   sent our game wave 1 of 15, left 5$' "join says its wave runs after the wait"
  expect "$H" '^wave   DLCA_Master_P 0 phase 0 left 0 \| game wave 1 of 15 active left 5$' "host gets the join's counter: running"
  # No hit before the counter said "running": the first hit line comes after that line.
  local first_hit run_line
  first_hit=$(grep -nE '^hit    #1 on ' "$J" | head -1 | cut -d: -f1)
  run_line=$(grep -nE '^wave   sent our game wave 1 of 15' "$J" | head -1 | cut -d: -f1)
  if [[ -n "$first_hit" && -n "$run_line" && "$first_hit" -gt "$run_line" ]]; then ok "join holds its hits until its wave runs"
  else bad "join holds its hits until its wave runs" "first hit at line ${first_hit:-none}, wave runs at line ${run_line:-none}"; fi
  expect_num "host: 5 killed by the client in the end" "$(cnt "$H" '^death  #[0-9]+ killed by the client$')" -eq 5
}

# ---- protocol 8: the players' own side ---------------------------------------------------------
MG="PreCoalescedItemAssets.MachineGunFounder"
PISTOL="PreCoalescedItemAssets.PistolFounder"
KISS="PreCoalescedItemAssets.Plasmid_DevilsKiss"
PAINTING='DLCA_HUB_Gallery_Game.TheWorld.PersistentLevel.XReactiveInterpActor_12|0|49790.0|-16721.0|5380.0|-300|32768'
total() {  # file regex-with-one-group: the number in the "side   totals" line
  grep -E '^side   totals: ' "$1" | tail -n 1 | sed -nE "s/.*$2.*/\1/p" | grep . || echo -1
}

sc_actions() {
  run_pair 20 14 --weapon "$MG" --vigor "$KISS" --fire 8 --reload-every 3 --melee-every 4 --cast-every 5 -- \
    --weapon "$PISTOL" --fire 2 || return 0
  expect_rc 0 0
  expect "$J" "^action the other player holds $MG \\(hand 0\\)\$" "join: the host holds the machine gun"
  expect "$J" "^action the other player holds $KISS \\(hand 1\\)\$" "join: the host holds the vigor in the left hand"
  expect "$H" "^action the other player holds $PISTOL \\(hand 0\\)\$" "host: the join holds the pistol"
  expect "$H" '^action the other player holds \(nothing\) \(hand 1\)$' "host: the join's left hand is empty"
  expect "$J" "^action the other player reloads $MG \\(hand 0\\)\$" "join sees the host reload"
  expect "$J" '^action the other player swings \(nothing\) \(hand 2\)$' "join sees the host swing"
  expect "$J" "^action the other player casts $KISS \\(hand 1\\)\$" "join sees the host cast"
  # 8 shots a second from 3 s after connecting, for about 8 s (unreliable: most arrive on loopback).
  expect_num "join: the host's shots seen" "$(total "$J" 'shots seen ([0-9]+)')" -ge 40
  expect_num "host: the join's shots seen" "$(total "$H" 'shots seen ([0-9]+)')" -ge 8
  expect_none "$J" '^(money  \+|lobby  )' "join: no money added and no lobby news in this scenario"
}

sc_money() {
  run_pair 22 16 --wallet 500 --earn 50 --earn-every 3 -- --wallet 200 || return 0
  expect_rc 0 0
  expect "$J" '^money  the other player.s wallet 500 \(change \+0, their setting shared income\)$' "join is told the host's wallet"
  expect "$H" '^money  the other player.s wallet 200 \(change \+0, their setting shared income\)$' "host is told the join's wallet"
  expect "$J" '^money  the other player.s wallet 550 \(change \+50, ' "join is told the host's income"
  expect "$J" '^money  \+50 from the other player.s income \(our wallet 250; ' "join adds it after the grace time"
  expect_num "join: mirrored in the end" "$(total "$J" 'mirrored ([0-9]+)')" -ge 150
  expect_num "join: nothing matched" "$(total "$J" 'income matched ([0-9]+)')" -eq 0
  expect_num "host: nothing mirrored (the join earned nothing)" "$(total "$H" 'mirrored ([0-9]+)')" -eq 0
  expect_none "$H" '^money  \+' "host adds nothing"
  # The join's own additions are not income: the host is told the new wallet with change 0.
  expect "$H" '^money  the other player.s wallet 250 \(change \+0, ' "host is told the join's new wallet, not as income"
}

sc_moneymatch() {
  run_pair 22 16 --wallet 500 --earn 50 --earn-every 3 -- --wallet 200 --echo-income || return 0
  expect_rc 0 0
  expect "$J" '^money  --echo-income: our game paid the same 50 \(our wallet 250\)$' "join's own game pays the same"
  expect "$H" '^money  the other player.s wallet 250 \(change \+50, ' "host is told the join's income"
  expect_num "join: matched in the end" "$(total "$J" 'income matched ([0-9]+)')" -ge 150
  expect_num "host: matched in the end" "$(total "$H" 'income matched ([0-9]+)')" -ge 150
  expect_num "join: nothing mirrored" "$(total "$J" 'mirrored ([0-9]+)')" -eq 0
  expect_num "host: nothing mirrored" "$(total "$H" 'mirrored ([0-9]+)')" -eq 0
  expect_none "$H" '^money  \+' "host adds nothing"
  expect_none "$J" '^money  \+' "join adds nothing"
}

sc_moneysep() {
  run_pair 20 14 --money-mode 0 --wallet 500 --earn 50 --earn-every 3 -- --money-mode 1 --wallet 200 --earn 30 --earn-every 3 || return 0
  expect_rc 0 0
  expect "$J" '^money  the host.s setting rules: separate$' "join takes the host's setting"
  expect "$H" '^money  --earn: our game paid 50 \(our wallet 550\); not shared$' "host's income is not shared"
  expect "$J" '^money  --earn: our game paid 30 \(our wallet 230\); not shared$' "join's income is not shared either"
  expect_none "$H" '^money  the other player.s wallet [0-9]+ \(change \+[1-9]' "host is told no income"
  expect_none "$J" '^money  the other player.s wallet [0-9]+ \(change \+[1-9]' "join is told no income"
  expect_num "host: nothing mirrored" "$(total "$H" 'mirrored ([0-9]+)')" -eq 0
  expect_num "join: nothing mirrored" "$(total "$J" 'mirrored ([0-9]+)')" -eq 0
}

sc_lobby() {
  run_pair 24 18 --place menu --name Booker --ready-after 2 --place-then 14:hub -- --place menu --name Liz --ready-after 3 || return 0
  expect_rc 0 0
  expect "$J" "^player the other player is called 'Booker' and is not ready\$" "join sees the host's name"
  expect "$H" "^player the other player is called 'Liz' and is not ready\$" "host sees the join's name"
  expect "$J" "^player the other player is called 'Booker' and is ready\$" "join sees the host press Ready"
  expect "$H" "^player the other player is called 'Liz' and is ready\$" "host sees the join press Ready"
  expect "$J" '^place  the other player is in the main menu$' "join: the host is in the main menu"
  expect "$H" '^place  the other player is in the main menu$' "host: the join is in the main menu"
  expect "$J" '\| remote XEntry_P pos ' "join: the host's State says the menu map"
  expect "$J" '^place  the other player is in the hub$' "join is told when the host goes on to the hub"
  # Ready is the lobby's: leaving the menu ends it, and the join is told.
  local ready_line gone_line
  ready_line=$(grep -nE "^player the other player is called 'Booker' and is ready" "$J" | head -1 | cut -d: -f1)
  gone_line=$(grep -nE "^player the other player is called 'Booker' and is not ready" "$J" | tail -1 | cut -d: -f1)
  if [[ -n "$ready_line" && -n "$gone_line" && "$gone_line" -gt "$ready_line" ]]; then ok "the host's Ready ends when it leaves the menu"
  else bad "the host's Ready ends when it leaves the menu" "ready at line ${ready_line:-none}, not ready at line ${gone_line:-none}"; fi
  expect_last "$J" '\| remote DLCA_Master_P pos ' "join: the host's State says the Clash in the Clouds map in the end"
}

sc_going() {
  run_pair 24 18 --place hub --place-then 8:arena:zep --going "$PAINTING" -- --place hub --follow 3 || return 0
  expect_rc 0 0
  expect "$H" '^lobby  sent: we are going to arena ZEP through DLCA_HUB_Gallery_Game\.TheWorld\.PersistentLevel\.XReactiveInterpActor_12$' "host tells its painting"
  expect "$J" '^lobby  the host is going to arena ZEP through DLCA_HUB_Gallery_Game\.TheWorld\.PersistentLevel\.XReactiveInterpActor_12 at section 0 \(49790, -16721, 5380\) pitch -300 yaw 32768$' "join gets the painting and the spot"
  expect "$J" '^place  the other player is in arena ZEP$' "join: the host is in the arena"
  expect "$J" '^place  we are in arena ZEP now \(followed the host\)$' "join follows"
  expect "$H" '^place  the other player is in arena ZEP$' "host sees the join in the arena"
  expect_none "$H" '^lobby  the (host|other player)' "host gets no lobby message"
}

sc_ask() {
  run_pair 16 10 --place hub -- --place hub --ask zep --ask-after 3 || return 0
  expect_rc 0 0
  expect "$J" '^lobby  sent: we ask the host for arena ZEP$' "join asks"
  expect "$H" '^lobby  the other player asks for arena ZEP$' "host is asked"
  expect_none "$J" '^lobby  the ' "join gets no lobby message"
}

sc_play() {
  run_pair 26 20 --place menu --name Booker --ready-after 2 --start-after 6 --follow 2 -- \
    --place menu --name Liz --ready-after 3 --follow 3 || return 0
  expect_rc 0 0
  expect "$H" '^lobby  sent: we pressed Play$' "host presses Play"
  expect "$J" '^lobby  the host pressed Play$' "join is told"
  expect "$H" '^place  we are in the hub now \(Play: our game is in the hub\)$' "host's game goes to the hub"
  expect "$J" '^place  we are loading now \(Play: our game loads\)$' "join's game loads"
  expect "$J" '^place  we are in the hub now \(Play: our game is in the hub\)$' "join's game reaches the hub"
  expect "$H" '^place  the other player is in the hub$' "host sees the join in the hub"
  expect "$J" '^place  the other player is in the hub$' "join sees the host in the hub"
  expect_none "$H" '^lobby  the host pressed Play' "host is not told its own Play"
}

sc_waveready() {
  run_pair 18 12 --place arena:zep --answer-ready 2 -- --place arena:zep --follow 0 --wave-ready 3 --wave-ready-after 3 || return 0
  expect_rc 0 0
  expect "$J" '^lobby  sent: we are ready for the next wave \(arena ZEP, wave counter 3; --wave-ready\)$' "join uses its door"
  expect "$H" '^lobby  the other player is ready for the next wave \(arena ZEP, wave counter 3\)$' "host hears it"
  expect "$H" '^lobby  sent: we are ready for the next wave \(arena ZEP, wave counter 3; --answer-ready\)$' "host answers"
  expect "$J" '^lobby  the other player is ready for the next wave \(arena ZEP, wave counter 3\)$' "join hears the host"
}

sc_reject() {
  run_pair 14 10 -- --hash 0000000000000000000000000000000000000000000000000000000000000000 || return 0
  expect_rc 0 3  # join exits 3 when it ends in Error
  expect "$H" 'Rejecting peer: different game exe \(00000000\.\.\. vs ours BFE69D10\.\.\.\)' "host rejects the other exe hash"
  expect "$J" '^\[net ERR\] Error: (rejected peer|the other player rejected us): ' "join ends in Error"
  expect "$H" 'Hosting: waiting on UDP port [0-9]+ \(last player rejected: ' "host keeps listening, shows why"
  expect_none "$H" 'Connected: ' "host never reaches Connected"
}

# ---- protocol 9: a link that can be picked up again -------------------------------------------
BIG="--hp 30000"  # nobody dies in these runs: every hit of 100 must show in the health
no_hit_twice() {  # the host applied no hit number twice
  local dup
  dup=$(grep -oE '^hit    #[0-9]+ on #[0-9]+:' "$H" | sort | uniq -d | wc -l)
  expect_num "host applies no hit twice" "$dup" -eq 0
}
hits_all_applied() {  # every hit the join made was applied by the host (the very last may be in flight)
  local made applied
  made=$(cnt "$1" '^hit    #[0-9]+ on #[0-9]+ for ')
  applied=$(cnt "$H" '^hit    #[0-9]+ on #[0-9]+: 100 \+ 0 shield')
  expect_num "host applied the join's $made hits (all, or all but the last)" "$applied" -ge $((made - 1))
  expect_num "and no more than it made" "$applied" -le "$made"
}

sc_resume() {
  run_pair 30 22 --enemies "$WAVE" $BIG -- --shoot 100 --every 300 --drop-after 6 || return 0
  expect_rc 0 0
  expect "$J" '^link   session 1 is a new one$' "join: the first session is new"
  expect "$J" '^link   --drop-after: we cut the link; the network layer tries again by itself$' "join cuts its link"
  expect "$J" '^link   down: the same player is expected back' "join: link down, everything kept"
  expect "$J" '^\[net INF\] Connecting: link lost: connecting again to 127\.0\.0\.1:[0-9]+ \(try 1\)' "join tries again by itself"
  expect "$J" '^link   session 2 continues the one before \(resumed\)$' "join: the session continues"
  expect "$H" 'A second connection from 127\.0\.0\.1:[0-9]+ while a player is connected' "host: a second connection while it still holds the dead one"
  expect "$H" 'Our player is back on a new connection' "host: it is our player, the old connection is dropped"
  expect "$H" '^link   session 2 continues the one before \(resumed\)$' "host: the session continues"
  expect "$H" '^roster sent: epoch 0, 5 alive \(the session continues\)$' "host sends its 5 live enemies"
  expect "$J" '^roster epoch 0, 5 alive on the host; we held 5$' "join: all 5 of its copies are still alive there"
  expect_none "$J" '^roster #[0-9]+ died' "join: nothing died meanwhile"
  expect_none "$J" 'enemy table cleared' "join keeps its enemy table"
  local spawned
  spawned=$(ids "$J" '^spawn  #[0-9]+')
  if [[ "$spawned" == "1 2 3 4 5" ]]; then ok "the enemies keep their ids #1-#5 over the rejoin"
  else bad "the enemies keep their ids #1-#5 over the rejoin" "got: $spawned"; fi
  expect_num "host announced them twice (start, rejoin)" "$(cnt "$J" '^spawn  #[0-9]+')" -eq 10
  expect_num "join made hits while the link was down" "$(cnt "$J" 'link down: kept for the rejoin')" -ge 2
  expect_num "join sent unanswered hits again" "$(cnt "$J" '^hit    #[0-9]+ on #[0-9]+ resent')" -ge 2
  no_hit_twice
  hits_all_applied "$J"
  expect_last "$J" 'sessions 2 \(resumed 1\)' "join's final tally: 2 sessions, 1 resumed"
  expect_last "$J" 'unanswered [0-2]$' "join: (almost) nothing unanswered at the end"
}

sc_resumekill() {
  run_pair 36 26 --enemies "$WAVE" --kill-every 4 -- --drop-after 5 --away 6 || return 0
  expect_rc 0 0
  expect "$J" '^link   --drop-after: we cut the link; Rejoin follows \(--away\)$' "join cuts its link and stays away"
  expect "$J" '^\[net ERR\] Error: link lost\. Press Rejoin to connect again' "join: no retry by itself (AutoReconnect 0)"
  expect "$J" '^link   Rejoin$' "join presses Rejoin"
  expect "$J" '^link   session 2 continues the one before \(resumed\)$' "join: the session continues"
  expect "$H" '^link   session 2 continues the one before \(resumed\)$' "host: the session continues"
  # The host killed #2 before the cut (seen by the join) and at least #3 while the join was away.
  expect "$J" '^death  #2 killer host$' "join saw the kill before the cut"
  local away rost before seen
  sed -n '1,/^link   session 2/p' "$H" >"$D/host_until_rejoin.txt"
  sed -n '1,/^link   --drop-after/p' "$J" >"$D/join_until_cut.txt"
  before=$(cnt "$D/host_until_rejoin.txt" '^death  #[0-9]+ killed by the host$')
  seen=$(cnt "$D/join_until_cut.txt" '^death  #[0-9]+ killer host$')
  away=$((before - seen))
  expect_num "host killed while the join was away ($before before the rejoin, the join saw $seen)" "$away" -ge 1
  rost=$(cnt "$J" '^roster #[0-9]+ died while the link was down$')
  expect_num "join learns those deaths from the roster" "$rost" -eq "$away"
  expect "$H" "^roster sent: epoch 0, $((5 - before)) alive \\(the session continues\\)\$" "host's roster lists who is left"
  # By the end the host has killed all five (#1, the shooting target, last: fakepeer 0.11.1);
  # the join knows every one.
  expect_num "host killed 5 in all" "$(cnt "$H" '^death  #[0-9]+ killed by the host$')" -eq 5
  expect_last "$J" 'enemies 5 \(owned 0\), deaths 5,' "join's final tally: 5 of 5 dead"
  expect_last "$J" "roster deaths $rost," "join's tally counts the roster deaths"
}

sc_hostdrop() {
  run_pair 34 26 --enemies "$WAVE" $BIG --drop-after 6 -- --shoot 100 --every 300 || return 0
  expect_rc 0 0
  expect "$H" '^link   --drop-after: we cut the link; we wait for the other player$' "host cuts the link"
  expect "$H" 'Hosting: the other player.s link dropped; waiting for them' "host waits for the same player"
  expect "$H" '^link   down: the same player is expected back' "host keeps everything"
  expect "$J" '^\[net INF\] Connecting: link lost: trying again in a moment' "join notices by its own timeout and tries again"
  expect "$J" '^link   session 2 continues the one before \(resumed\)$' "join: the session continues"
  expect "$H" '^link   session 2 continues the one before \(resumed\)$' "host: the session continues"
  expect_none "$H" 'A second connection' "host had already let the dead connection go"
  expect_num "join sent again what it shot into the dead line" "$(cnt "$J" '^hit    #[0-9]+ on #[0-9]+ resent')" -ge 5
  no_hit_twice
  hits_all_applied "$J"
  expect_last "$J" 'sessions 2 \(resumed 1\)' "join's final tally: 2 sessions, 1 resumed"
}

sc_repeat() {
  run_pair 20 14 --enemies "$WAVE" $BIG -- --shoot 100 --every 300 --repeat-every 3 || return 0
  expect_rc 0 0
  local twice rep
  twice=$(cnt "$J" '^hit    #[0-9]+ on #[0-9]+ sent twice')
  rep=$(cnt "$H" '^hit    #[0-9]+ on #[0-9]+ repeated: not applied again$')
  expect_num "join sent hits twice" "$twice" -ge 5
  expect_num "host refused each repeat" "$rep" -ge $((twice - 1))
  expect_num "and nothing else" "$rep" -le "$twice"
  no_hit_twice
  hits_all_applied "$J"
}

sc_leave() {
  EXTRA_AFTER=12 EXTRA_SECONDS=10 EXTRA_ARGS=(--shoot 100 --every 300)
  run_pair 30 8 --enemies "$WAVE" $BIG -- --shoot 100 --every 300 || return 0
  expect_rc 0 0
  expect_num "second join exit code" "$XRC" -eq 0
  expect "$H" 'Hosting: player left; waiting on UDP port' "host: the join left on purpose"
  expect "$H" '^link   down: nobody is expected back$' "host expects nobody back"
  expect "$H" '^link   session 2 is a new one$' "host: the second join starts a new session"
  expect "$X" '^link   session 1 is a new one$' "second join: a new session"
  expect "$H" '^roster sent: epoch 0, 5 alive \(a new session\)$' "host tells the new player its live enemies"
  local spawned
  spawned=$(ids "$X" '^spawn  #[0-9]+')
  if [[ "$spawned" == "1 2 3 4 5" ]]; then ok "second join gets the wave under the ids it has (#1-#5)"
  else bad "second join gets the wave under the ids it has (#1-#5)" "got: $spawned"; fi
  # Both joins number their hits from 1: the second one's must count too.
  expect_num "host applied hit #1 of both joins" "$(cnt "$H" '^hit    #1 on #1: 100 \+ 0 shield')" -eq 2
  expect_none "$H" 'repeated: not applied again' "host takes none of the second join's hits for a repeat"
  local made applied
  made=$(($(cnt "$J" '^hit    #[0-9]+ on #[0-9]+ for ') + $(cnt "$X" '^hit    #[0-9]+ on #[0-9]+ for ')))
  applied=$(cnt "$H" '^hit    #[0-9]+ on #[0-9]+: 100 \+ 0 shield')
  expect_num "host applied both joins' $made hits (all, or all but each one's last)" "$applied" -ge $((made - 2))
}

sc_full() {
  EXTRA_AFTER=5 EXTRA_SECONDS=8 EXTRA_ARGS=()
  run_pair 22 16 --enemies "$WAVE" -- || return 0
  expect_rc 0 0
  expect_num "second join exits 3 (ends in Error)" "$XRC" -eq 3
  expect "$H" 'Extra connection from 127\.0\.0\.1:[0-9]+ refused \(session full\)' "host refuses the second join"
  expect "$X" '^\[net ERR\] Error: the other player rejected us: session full' "second join is told why"
  expect_num "host had one session" "$(cnt "$H" '^link   session ')" -eq 1
  expect_num "join had one session" "$(cnt "$J" '^link   session ')" -eq 1
  expect_none "$J" '^link   down' "the first join's link was never down"
  expect_none "$H" '^link   down: the same' "host never lost its player before the end"
  expect_last "$J" 'enemies 5 ' "the first join still has its 5 enemies at the end"
}

# ---- main ------------------------------------------------------------------------------------
want=("$@")
if [[ "${want[*]-}" == --list ]]; then printf '%s\n' "${SCENARIOS[@]}"; exit 0; fi
((${#want[@]})) || want=("${SCENARIOS[@]}")
for s in "${want[@]}"; do
  [[ " ${SCENARIOS[*]} " == *" $s "* ]] || {
    sed -n '2,/^set -euo/p' "$0" | sed '$d; s/^# \{0,1\}//'
    exit 2
  }
done
if ! wine_ready >"$OUT/pair.wine.reason"; then
  say "cannot run wine: $(cat "$OUT/pair.wine.reason")"
  exit 2
fi
if [[ ! -x "$FP" && -z "${FAKEPEER:-}" ]]; then
  IT_FAKEPEER_ARCHES="$ARCH" "$IT_LINUX_DIR/check.sh" fakepeer >"$OUT/pair.build.log" 2>&1 ||
    { cat "$OUT/pair.build.log"; say "fakepeer build failed"; exit 1; }
fi
[[ -f "$FP" ]] || { say "no fakepeer.exe at $FP"; exit 1; }
say "fakepeer: $FP ($ARCH), port $PORT, outputs in $OUT/pair"
for SC in "${want[@]}"; do
  head1 "pair: $SC"
  SC_FAILS=0
  if ! "sc_$SC"; then :; fi
  if [[ $HOST_UP != yes ]]; then
    bad "host starts listening" "exit $HRC; last host output:"
    tail -n 20 "$H" | sed 's/^/      /'
  elif [[ ! -s "$J" ]]; then
    bad "join runs" "exit $JRC, no output"
  elif ((SC_FAILS)); then
    say "  --- last lines of host.txt"; tail -n 12 "$H" | sed 's/^/      /'
    say "  --- last lines of join.txt"; tail -n 12 "$J" | sed 's/^/      /'
  fi
done
summary
((FAILS == 0))
