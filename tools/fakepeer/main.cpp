// fakepeer: a stand-alone fake co-op player for testing the mod's networking with one game.
// It speaks the same protocol (src/net) and walks in a circle in the Clash in the Clouds hub.
//
//   fakepeer host [port]                  listen like a hosting player
//   fakepeer join <ip> [port]             connect to a host (e.g. the game on this PC)
//   options: --hash <sha256>  pretend to run a different exe (tests the rejection)
//            --seconds <n>    quit after n seconds (default: run until Ctrl+C)
//            --still          stand still instead of walking
//            --tour           stand, walk, stand, run back, stand, sprint a circle (tests the
//                             puppet's idle/walk/run/sprint clips and turning), repeating,
//                             600 units in front of where the other player looked, walking
//                             across their view; centred again when they move 4000+ units
//                             (hub to arena)
//            --bind <ip>      host only: listen on this address (127.0.0.1 = this PC only)
//            --shoot <dmg>    join only (Phase 5): act as the client shooting the host's enemies:
//                             every --every ms send a Hit of <dmg> health damage on the alive
//                             enemy with the lowest net id; prints the host's enemy table
//            --every <ms>     time between hits (default 700)
//            --enemies <Archetype:n,...>   host only (Phase 5): act as the host of a wave with
//                             these enemies (archetype paths as the game logs them). They appear
//                             once the joined player has a pawn: the first stands still 350
//                             units in front of where that player looked (shoot it), the others
//                             walk circles 900 units ahead. Client hits are applied and acked;
//                             lethal ones kill. --hp <n> sets their health (default 300)
//            --kill-every <s> host only: the host kills one alive enemy every s seconds
//                             (the first enemy, the shooting target, last)
//            --target-client <n> host only: the first n enemies are given to the client
//                             (kEnemyTargetsClient; protocol 5: the client OWNS them). While the
//                             client streams OwnedStates for one, its position comes from the
//                             client instead of the circle (printed as "owner" switches)
//            --restart-after <s> host only: s seconds after the wave starts, send PlayerEvent
//                             WaveRestart and announce a fresh wave (all enemies, new net ids)
//            --die-after <s>  join only: after s seconds send PlayerEvent Died, Respawned 5 s later
//            --request-restart-after <s>  either mode (protocol 6): after s seconds send
//                             PlayerEvent RestartRequest, as if our player pressed "Restart the
//                             arena on both PCs" (the game should run its RestartCommand); in
//                             host mode the fake wave then starts over like --restart-after
//            In host mode a RestartRequest or WaveRestart from the client restarts the fake
//            wave the way the real host does after following it: EnemiesReset, then the same
//            wave again with fresh net ids.
//            --at <x,y,z>     stand still at this point (e.g. next to the host's enemies)
//            --stop-go        host only (protocol 7): the circling enemies walk 4 s, brake (0.4 s,
//                             still moving) and stand 1.6 s, each on its own clock, so a copy's
//                             stops and starts can be judged
//            --crouch         host only (protocol 7): the standing enemy crouches 3 s of every 6
//                             (flag kEnemyCrouched, its centre 60 units lower)
//            --no-gait        either mode: send no Gait (all zero, like a peer that cannot read
//                             it): the receiver must go by the speed alone
//            --section <n>    host only (protocol 7): the fake enemies say they are in floating
//                             section n (default 0 = the level itself). The O.P.S. Zeal's enemies
//                             ride section 1, so "--section 1" is what a real host sends there.
//                             In join mode an owned enemy is reported in the section the host
//                             gave for it.
//            --player-section <n|same>  either mode (0.9.3): the floating section our fake PLAYER
//                             says it stands in (default 0). A real player on the Zeal's deck
//                             says 1. "same": whatever section the other player reports, so with
//                             --tour (or --at) the fake player stands on the same floor as the
//                             real one and its stand-in must be drawn there.
//   Protocol 8 (0.10.0), the players' own side; all of it in either mode unless it says so:
//            --weapon <archetype>  our fake player holds this weapon (sent as Equip when a
//                             session starts), e.g. PreCoalescedItemAssets.MachineGunFounder
//            --vigor <archetype>   and this vigor in the left hand
//            --fire <n>       n shots a second (Fire actions, with an end point 1000 units ahead)
//            --reload-every <s> --melee-every <s> --cast-every <s>   the other actions
//            --wallet <n>     our fake wallet (default 500)
//            --money-mode <0|1>   our own money setting: 0 separate, 1 shared income (default)
//            --earn <n> --earn-every <s>   our fake game pays us n every s seconds
//            --echo-income    our fake game pays the same as the other PC's game whenever that
//                             reports income (an event both games pay by themselves): the real
//                             game must then add nothing
//            --place <menu|hub|loading|arena:XXX>   where our fake player is (default hub)
//            --place-then <s>:<place>   it changes to this after s seconds
//            --going <target|section|x|y|z|pitch|yaw>   host only: the painting we "took", sent
//                             as Lobby Going whenever our place is an arena (a real host sends it
//                             once it has learned that painting; the format is the ini's)
//            --follow <s>     join only: s seconds after the host's Going, our place becomes
//                             that arena (a joiner that followed); 0 = never (default 4)
//            --ask <XXX> --ask-after <s>   join only: ask the host for arena XXX after s seconds
//            --name <text>    our player's name in the lobby (sent as Player when a session starts)
//            --ready-after <s>  press Ready s seconds after connecting (default: never)
//   Protocol 10 (0.12.0, game/ready.h):
//            --start-after <s>  host only: s seconds after connecting, press Play (Lobby Start);
//                             with --follow, our place goes menu -> loading -> hub as a real
//                             game's would. A joiner that gets Start while its place is the menu
//                             does the same (--follow seconds after it).
//            --wave-ready <n> --wave-ready-after <s>   either: s seconds after connecting our
//                             player uses the armory door with the game's counter at n (WaveReady)
//            --answer-ready <s>  either: s seconds after the other player said it is ready for a
//                             wave, ours is too, with the same counter (0 = never, the default)
//   What the other PC says on that side is printed: "action", "money", "place", "lobby" and
//   "player" lines.
//            --wave-wait <s>  either mode (0.9.3): for the first s seconds after connecting our
//                             fake game's own wave counter says "wave 0 of 0, not active" (a
//                             player still at the "Prepare for battle" box). A real host gives
//                             such a client no enemies; join mode also holds its --shoot hits
//                             back that long.
//   Protocol 9 (0.11.0), a link that can be picked up again (game/resume.h):
//            --drop-after <s> either mode: s seconds after the first session began, forget the
//                             other side once without telling it, as a dead line would
//                             (net::TestDropLink). A joiner then connects again by itself, as
//                             the game does; a host goes on with its wave alone and waits.
//            --away <s>       join only, with --drop-after: do not try again by itself; stay
//                             away s seconds, then Rejoin (the lobby panel's button)
//            --repeat-every <n>  join only, with --shoot: every n-th hit is sent twice (the
//                             same number), as after a rejoin when the host had taken it but
//                             its answer was lost: the host must apply it once
//   Host mode sends its list of live enemies (Roster) at every session start, announces the
//   living ones again under their old ids after a rejoin, and takes each hit once ("repeated"
//   lines). Join mode remembers every hit the host has not answered, sends those again after a
//   rejoin ("resent" lines), and marks the copies dead whose ids the roster does not list.
//
// 0.11.0 Elizabeth (either mode): with --toss-every <s> our fake Elizabeth is there (Companion
//   twice a second) and throws every s seconds: Offered, then 1 s later Caught (salts +75,
//   health +400, ammo) or, every third throw, Lost. Both modes print what the other PC's
//   Elizabeth does ("liz" lines, and the line the overlay would show).
// 0.11.0 behaviour (protocol 9 fields):
//   host mode announces each fake enemy with a spawner, the way a real host reads it from the
//   pawn: level "DCLA_FAKE_Wave1", spawner "XAIRandomAppearanceGroupSpawner_<idx % 2>", and its
//   rank at that spawner (--no-spawner leaves them out). --friendly <n>: the n enemies after the
//   first --target-client ones are flagged kEnemyFriendly (the host player's allies) and never
//   given to the client. Join mode prints the spawner with every spawn, and "friend" lines when an
//   enemy becomes or stops being the host's ally; it never takes a friendly enemy as its own.
// 0.11.0 skylines (protocol 9 State.move, kEnemyRiding): --rail <s> (either mode): our fake player
//   stands 3 s, rides a skyline s seconds (State.move kMoveRail, 250 units higher), falls 1 s
//   (kMoveAir, physics 2 = PHYS_Falling) and lands, over and over. Both modes print the other
//   player's move changes ("move" lines). --riding <n> (host): enemies #1..#n of the wave (idx 1..n)
//   ride a skyline 4 s of every 8 (kEnemyRiding, 250 units higher). The join prints "riding"
//   lines and, for an enemy it owns, says in its OwnedStates that its copy rides too; the host
//   prints what the client says.
// 0.13.0 (protocol 11):
//   --rail-piece <path> (either, with --rail): while our fake player rides, its State names that
//   rail piece and a spot on it (distance growing 1000 u/s from 0, the rail point 90 units above
//   our player). A real game finds no such piece, or finds that it does not agree, and logs that
//   its stand-in follows the smoothed position: the fallback. Both modes print the other player's
//   rail spot ("rail" lines: the piece, the distance, the offset from the rail point).
// 0.14.0: --rail-drop (either, with --rail): our fake player's State carries the physics values
//   CL 29795 has (16 PHYS_XTBar on the rail, 17 PHYS_XTBarToGround for the first 0.5 s of the
//   fall, then 2), so a game watching it plays the skyline clips' dismount. Both modes print a
//   "still in the air (physics N)" line when the other player's physics changes in the air.
//   --possess <s> (join): s seconds after the first enemy is ours, our player "possesses" it
//   (EnemyAct Possessed), and 10 s later the possession ends (Released). Host mode prints every
//   EnemyAct ("possess" lines) and keeps a possessed enemy with the client, flagged friendly.
//   --turret <path> (either): our game has that placed turret (1000 health). --turret-hit <s>:
//   every s seconds our player takes 250 off it, until it is destroyed (kTurretDead); it comes
//   back 10 s later as a new instance. Both modes print the other game's Turret messages
//   ("turret" lines) and what they would mean for ours.
// Protocol 7 behaviour:
//   every enemy entry carries a Gait: kGaitAccel, plus kGaitBraking while the fake enemy is not
//   walking (no movement-model part: fakepeer has no pedal or move type), and the floating
//   section given with --section (default 0). Both modes send a WaveState with a fake "game's
//   own" wave counter (wave 1 of 15) and print the peer's; join mode prints "gait" lines when a
//   host enemy starts or stops braking, host mode when a client-driven one does.
// Protocol 5 behaviour:
//   host mode (--enemies) sends each enemy's velocity in EnemyStates and a WaveState (wave 1,
//   phase 1 while any enemy lives, 2 once all are dead) when the wave starts, on every change and
//   on a rejoin.
//   join mode owns every enemy the host flags kEnemyTargetsClient: it walks each one toward its
//   own position at 150 u/s (stopping 150 units short) and sends OwnedStates at 20 Hz.
//   Both modes print received WaveStates and PlayerEvents.
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <algorithm>

#include "core/version.h"
#include "game/liz.h"
#include "game/lobby.h"
#include "game/money.h"
#include "game/resume.h"
#include "game/turrets.h"
#include "net/net.h"

namespace {

void Usage() {
  std::puts(
      "usage: fakepeer host [port]\n"
      "       fakepeer join <ip> [port]\n"
      "options: --hash <sha256>  --seconds <n>  --still  --tour  --bind <ip> (host)\n"
      "         --shoot <dmg> --every <ms> (join: hit the host's enemies)\n"
      "         --die-after <s> (join: die, respawn 5 s later)  --request-restart-after <s> (either)\n"
      "         --enemies <Arch:n,...> --hp <n> --kill-every <s> --target-client <n> --restart-after <s>\n"
      "         (host: run a fake wave)  --stop-go --crouch (host: walk/brake/stand, crouching)\n"
      "         --no-gait (either: send no gait)  --section <n> (host: the enemies' floating section)\n"
      "         --player-section <n|same> (either: our player's floating section)\n"
      "         --wave-wait <s> (either: our game's wave counter says \"not started\" this long)\n"
      "protocol 8: --weapon <archetype> --vigor <archetype> --fire <n per s> --reload-every <s>\n"
      "         --melee-every <s> --cast-every <s> (what our player holds and does)\n"
      "         --wallet <n> --money-mode <0|1> --earn <n> --earn-every <s> --echo-income (money)\n"
      "         --place <menu|hub|loading|arena:XXX> --place-then <s>:<place> (where our player is)\n"
      "         --going <target|section|x|y|z|pitch|yaw> (host: the painting we took)\n"
      "         --follow <s> (join: follow the host's Going after s seconds; 0 = never)\n"
      "         --ask <XXX> --ask-after <s> (join: ask the host for an arena)\n"
      "         --name <text> --ready-after <s> (the lobby panel: our name, and Ready)\n"
      "protocol 10: --start-after <s> (host: press Play) --wave-ready <n> --wave-ready-after <s>\n"
      "         --answer-ready <s> (either: the armory ready-up)\n"
      "protocol 9: --drop-after <s> (either: cut the link once, as a dead line would)\n"
      "         --away <s> (join, with --drop-after: stay away s seconds, then Rejoin)\n"
      "         --repeat-every <n> (join, with --shoot: every n-th hit is sent twice)\n"
      "0.11.0:  --friendly <n> (host: n enemies after the client's are the host's allies)\n"
      "         --no-spawner (host: announce enemies without their spawner, like 0.10.0)\n"
      "         --toss-every <s> (either: our Elizabeth throws salts, health, ammo in turn; every\n"
      "         third one is missed)\n"
      "         --rail <s> (either: our player rides a skyline s seconds, falls, stands, again)\n"
      "         --riding <n> (host: enemies 1..n ride a skyline 4 s of every 8)\n"
      "0.13.0:  --rail-piece <path> (either, with --rail: the rail piece and spot our player rides)\n"
      "         --possess <s> (join: possess our first enemy s seconds after it is ours, 10 s long)\n"
      "         --turret <path> --turret-hit <s> (either: our placed turret, and our player's hits on it)\n"
      "0.14.0:  --rail-drop (either, with --rail: physics 16 while riding, 17 = the drop for the\n"
      "         first 0.5 s of the fall, then 2)");
}

// ---- protocol 8: the players' own side --------------------------------------------------------
// What a real 0.10.0 game says about its player (game/side.cpp), and the same money rules
// (game/money.h), with a fake wallet.
struct SideOpts {
  std::string weapon, vigor;
  float fire_per_s = 0;
  int reload_every = 0, melee_every = 0, cast_every = 0;
  int wallet = 500;
  int money_mode = it::net::proto::kMoneySharedIncome;
  int earn = 0, earn_every = 0;
  bool echo_income = false;
  std::string place = "hub", place_then;
  int place_after = 0;
  std::string going;
  int follow_s = 4;
  std::string ask;
  int ask_after = 0;
  std::string name;
  int ready_after = -1;
  int toss_every = 0;  // 0.11.0: our fake Elizabeth throws every n seconds (0 = she is not there)
  int start_after = -1;     // 0.12.0, host: press Play after s seconds (-1 = never)
  int wave_ready = 0, wave_ready_after = 0;  // our player's armory door, with this counter
  int answer_ready = 0;     // be ready s seconds after the other player (0 = never)
};

bool ParsePlace(const std::string& text, it::game::lobby::Where& out) {
  namespace p = it::net::proto;
  it::game::lobby::Where w;
  if (text == "menu") w.kind = p::PlaceKind::Menu;
  else if (text == "hub") w.kind = p::PlaceKind::Hub;
  else if (text == "loading") w.kind = p::PlaceKind::Loading;
  else if (text.compare(0, 6, "arena:") == 0 && text.size() > 6) {
    w.kind = p::PlaceKind::Arena;
    w.arena = it::game::lobby::Upper(text.substr(6));
  } else {
    return false;
  }
  out = w;
  return true;
}

class SideSim {
 public:
  SideSim(const SideOpts& o, bool hosting) : o_(o), hosting_(hosting), wallet_(o.wallet) {
    ParsePlace(o.place, own_);
  }

  const it::game::lobby::Where& own() const { return own_; }

  // Once per loop. `fresh`: a session just began. `loc`/`yaw`: our fake player.
  void Tick(ULONGLONG now, ULONGLONG start, bool connected, bool fresh, const float loc[3], int32_t yaw) {
    namespace p = it::net::proto;
    namespace lobby = it::game::lobby;
    namespace money = it::game::money;
    const uint32_t now_ms = it::net::NowMs();
    // Where we are (also while not connected: a real player moves on regardless).
    if (!moved_ && o_.place_after > 0 && now - start >= static_cast<ULONGLONG>(o_.place_after) * 1000) {
      moved_ = true;
      lobby::Where next;
      if (ParsePlace(o_.place_then, next)) SetPlace(next, connected, "--place-then");
    }
    if (follow_at_ && now >= follow_at_) {
      follow_at_ = 0;
      lobby::Where next;
      next.kind = p::PlaceKind::Arena;
      next.arena = follow_arena_;
      SetPlace(next, connected, "followed the host");
    }
    if (!connected) {
      was_connected_ = false;
      return;
    }
    if (fresh || !was_connected_) {
      was_connected_ = true;
      session_start_ = now;
      ledger_.Clear();
      host_mode_known_ = false;
      next_fire_ = now + 3000;
      next_reload_ = o_.reload_every ? now + 3000 + static_cast<ULONGLONG>(o_.reload_every) * 1000 : 0;
      next_melee_ = o_.melee_every ? now + 3000 + static_cast<ULONGLONG>(o_.melee_every) * 1000 : 0;
      next_cast_ = o_.cast_every ? now + 3000 + static_cast<ULONGLONG>(o_.cast_every) * 1000 : 0;
      next_earn_ = o_.earn_every ? now + static_cast<ULONGLONG>(o_.earn_every) * 1000 : 0;
      next_toss_ = o_.toss_every ? now + static_cast<ULONGLONG>(o_.toss_every) * 1000 : 0;
      next_companion_ = now;
      asked_ = false;
      ready_ = false;
      started_ = false;
      wave_ready_sent_ = false;
      answer_at_ = 0;
      SendPlayer();
      // What a real game says when a session starts: what it holds, where it is, its wallet.
      SendAction(p::ActionKind::Equip, p::kHandRight, o_.weapon, nullptr, 0, true);
      SendAction(p::ActionKind::Equip, p::kHandLeft, o_.vigor, nullptr, 0, true);
      std::printf("side   sent: we hold %s%s%s\n", o_.weapon.empty() ? "(nothing)" : o_.weapon.c_str(),
                  o_.vigor.empty() ? "" : " + ", o_.vigor.c_str());
      SendPlace();
      SendMoney(0);
      if (hosting_ && own_.kind == p::PlaceKind::Arena) SendGoing();
    }
    // 0.11.0: our fake Elizabeth (--toss-every): where she is, and a throw every n seconds in the
    // order salts, health, ammo; every third one is missed. Each throw: Offered, then 1 s later
    // Caught (with what it gave) or Lost.
    Elizabeth(now, now_ms);
    // What the other PC says.
    for (const auto& m : it::net::TakeSide()) {
      const auto type = p::PeekType(m.data(), m.size());
      if (type == p::Type::Action) {
        p::Action a;
        if (!p::Decode(m.data(), m.size(), a)) continue;
        if (a.kind == p::ActionKind::Fire) {
          ++fires_seen_;
          continue;  // counted, printed once a second below
        }
        std::printf("action the other player %s %s (hand %u)\n",
                    a.kind == p::ActionKind::Equip    ? "holds"
                    : a.kind == p::ActionKind::Reload ? "reloads"
                    : a.kind == p::ActionKind::Melee  ? "swings"
                                                      : "casts",
                    a.weapon.empty() ? "(nothing)" : a.weapon.c_str(), a.hand);
      } else if (type == p::Type::Money) {
        p::Money mm;
        if (!p::Decode(m.data(), m.size(), mm)) continue;
        if (!hosting_ && (!host_mode_known_ || host_mode_ != mm.mode)) {
          host_mode_known_ = true;
          host_mode_ = mm.mode;
          std::printf("money  the host's setting rules: %s\n", money::ModeName(mm.mode));
        }
        std::printf("money  the other player's wallet %d (change %+d, their setting %s)\n", mm.balance, mm.delta,
                    money::ModeName(mm.mode));
        if (mm.delta == 0) continue;
        if (Mode() == p::kMoneySharedIncome) ledger_.Remote(mm.delta, m.recv_ms);
        if (o_.echo_income && mm.delta > 0) Earn(mm.delta, now_ms, "--echo-income: our game paid the same");
      } else if (type == p::Type::Place) {
        p::Place pl;
        if (!p::Decode(m.data(), m.size(), pl)) continue;
        other_ = lobby::Where{pl.kind, pl.arena};
        std::printf("place  the other player is %s\n", lobby::Describe(other_, pl.wave).c_str());
      } else if (type == p::Type::Player) {
        p::Player pl;
        if (!p::Decode(m.data(), m.size(), pl)) continue;
        std::printf("player the other player is called '%s' and is %s\n", pl.name.c_str(),
                    (pl.flags & p::kPlayerReady) ? "ready" : "not ready");
      } else if (type == p::Type::Lobby) {
        p::Lobby l;
        if (!p::Decode(m.data(), m.size(), l)) continue;
        if (l.kind == p::LobbyKind::Ask) {
          std::printf("lobby  the other player asks for arena %s%s\n", l.arena.c_str(),
                      hosting_ ? "" : " (ignored: we are not the host)");
        } else if (l.kind == p::LobbyKind::Start) {
          std::printf("lobby  the host pressed Play%s\n", hosting_ ? " (ignored: we are the host)" : "");
          if (!hosting_) PlayFollow(now, connected, "the host pressed Play");
        } else if (l.kind == p::LobbyKind::WaveReady) {
          std::printf("lobby  the other player is %s (arena %s, wave counter %d)\n",
                      l.wave ? "ready for the next wave" : "not ready for a wave", l.arena.empty() ? "-" : l.arena.c_str(),
                      l.wave);
          if (l.wave > 0 && o_.answer_ready > 0) {
            answer_at_ = now + static_cast<ULONGLONG>(o_.answer_ready) * 1000;
            answer_wave_ = l.wave;
          }
        } else {
          std::printf("lobby  the host is going to arena %s through %s at section %d (%.0f, %.0f, %.0f) pitch %d "
                      "yaw %d%s\n",
                      l.arena.c_str(), l.target.empty() ? "(painting not known)" : l.target.c_str(), l.section,
                      l.loc[0], l.loc[1], l.loc[2], l.pitch, l.yaw, hosting_ ? " (ignored: we are the host)" : "");
          if (!hosting_ && o_.follow_s > 0 && own_.kind == p::PlaceKind::Hub) {
            follow_at_ = now + static_cast<ULONGLONG>(o_.follow_s) * 1000;
            follow_arena_ = l.arena;
          }
        }
      }
    }
    // What our fake player does.
    if (o_.fire_per_s > 0 && now >= next_fire_) {
      next_fire_ = now + static_cast<ULONGLONG>(1000.f / o_.fire_per_s);
      const float a = static_cast<float>(yaw & 0xFFFF) / 65536.f * 6.28318f;
      const float end[3] = {loc[0] + 1000.f * std::cos(a), loc[1] + 1000.f * std::sin(a), loc[2]};
      SendAction(p::ActionKind::Fire, p::kHandRight, o_.weapon, end, now_ms, false);
      ++fires_sent_;
    }
    Timed(now, next_reload_, o_.reload_every, p::ActionKind::Reload, p::kHandRight, o_.weapon, "we reload", now_ms);
    Timed(now, next_melee_, o_.melee_every, p::ActionKind::Melee, p::kHandMelee, "", "we swing", now_ms);
    Timed(now, next_cast_, o_.cast_every, p::ActionKind::Vigor, p::kHandLeft, o_.vigor, "we cast", now_ms);
    // Money.
    if (next_earn_ && now >= next_earn_) {
      next_earn_ = now + static_cast<ULONGLONG>(o_.earn_every) * 1000;
      Earn(o_.earn, now_ms, "--earn: our game paid");
    }
    if (Mode() == p::kMoneySharedIncome) {
      if (const int32_t due = ledger_.Due(now_ms); due > 0) {
        wallet_ += due;
        std::printf("money  +%d from the other player's income (our wallet %d; matched so far %lld)\n", due, wallet_,
                    static_cast<long long>(ledger_.matched));
        SendMoney(0);  // a real game does not report its own additions as income
      }
    }
    // Lobby.
    if (!ready_ && o_.ready_after >= 0 && now - session_start_ >= static_cast<ULONGLONG>(o_.ready_after) * 1000 &&
        own_.kind == p::PlaceKind::Menu) {
      ready_ = true;
      SendPlayer();
    }
    // Protocol 10: Play, and the armory ready-up.
    if (hosting_ && !started_ && o_.start_after >= 0 &&
        now - session_start_ >= static_cast<ULONGLONG>(o_.start_after) * 1000) {
      started_ = true;
      p::Lobby l;
      l.kind = p::LobbyKind::Start;
      it::net::SendGame(p::Encode(l), true);
      std::printf("lobby  sent: we pressed Play\n");
      PlayFollow(now, connected, "we pressed Play");
    }
    if (play_step_ == 1 && now >= play_at_) {
      play_step_ = 2;
      play_at_ = now + 3000;
      lobby::Where next;
      next.kind = p::PlaceKind::Loading;
      SetPlace(next, connected, "Play: our game loads");
    } else if (play_step_ == 2 && now >= play_at_) {
      play_step_ = 0;
      lobby::Where next;
      next.kind = p::PlaceKind::Hub;
      SetPlace(next, connected, "Play: our game is in the hub");
    }
    if (!wave_ready_sent_ && o_.wave_ready > 0 &&
        now - session_start_ >= static_cast<ULONGLONG>(o_.wave_ready_after) * 1000) {
      wave_ready_sent_ = true;
      SendWaveReady(o_.wave_ready, "--wave-ready");
    }
    if (answer_at_ && now >= answer_at_) {
      answer_at_ = 0;
      SendWaveReady(answer_wave_, "--answer-ready");
    }
    if (!hosting_ && !asked_ && !o_.ask.empty() && now - session_start_ >= static_cast<ULONGLONG>(o_.ask_after) * 1000) {
      asked_ = true;
      p::Lobby l;
      l.kind = p::LobbyKind::Ask;
      l.arena = lobby::Upper(o_.ask);
      it::net::SendGame(p::Encode(l), true);
      std::printf("lobby  sent: we ask the host for arena %s\n", l.arena.c_str());
    }
    if (now >= next_report_) {
      next_report_ = now + 1000;
      if (fires_seen_ != fires_reported_) {
        std::printf("action the other player fired %u shots (%u in all)\n", fires_seen_ - fires_reported_, fires_seen_);
        fires_reported_ = fires_seen_;
      }
    }
  }

  void Elizabeth(ULONGLONG now, uint32_t now_ms) {
    namespace p = it::net::proto;
    namespace liz = it::game::liz;
    for (const auto& m : it::net::TakeCompanion()) {
      const auto type = p::PeekType(m.data(), m.size());
      if (type == p::Type::Companion) {
        p::Companion c;
        if (!p::Decode(m.data(), m.size(), c)) continue;
        const bool there = (c.flags & p::kCompanionThere) != 0;
        ++companions_seen_;
        if (there != other_liz_there_ || companions_seen_ == 1) {
          other_liz_there_ = there;
          std::printf("liz    the other player's Elizabeth is %s\n", there ? "there" : "not there");
        }
      } else if (type == p::Type::Toss) {
        p::Toss t;
        if (!p::Decode(m.data(), m.size(), t)) continue;
        const char* stage = t.stage == p::TossStage::Offered ? "offered" : t.stage == p::TossStage::Caught ? "caught" : "lost";
        const std::string plus = t.stage == p::TossStage::Caught && t.amount > 0 ? " (+" + std::to_string(t.amount) + ")" : "";
        std::printf("liz    the other player's Elizabeth: throw %u %s %s%s\n", t.seq, liz::KindName(t.kind), stage,
                    plus.c_str());
        const std::string line = liz::OtherLine(t);
        if (!line.empty()) std::printf("liz    line: %s\n", line.c_str());
      }
    }
    if (!o_.toss_every) return;
    if (now >= next_companion_) {
      next_companion_ = now + 500;
      p::Companion c;
      c.time_ms = now_ms;
      c.flags = static_cast<uint8_t>(p::kCompanionThere | (toss_open_ ? p::kCompanionBusy : 0));
      c.section = 0;
      it::net::SendGame(p::Encode(c), false);
    }
    if (toss_open_ && now >= toss_end_) {
      toss_open_ = false;
      p::Toss t;
      t.seq = toss_seq_;
      t.kind = toss_kind_;
      const bool missed = toss_seq_ % 3 == 0;
      t.stage = missed ? p::TossStage::Lost : p::TossStage::Caught;
      t.amount = missed ? 0 : toss_kind_ == p::TossKind::Salts ? 75 : toss_kind_ == p::TossKind::Health ? 400 : 0;
      t.time_ms = now_ms;
      it::net::SendGame(p::Encode(t), true);
      std::printf("liz    sent: throw %u %s %s\n", t.seq, liz::KindName(t.kind), missed ? "lost" : "caught");
    }
    if (next_toss_ && now >= next_toss_ && !toss_open_) {
      next_toss_ = now + static_cast<ULONGLONG>(o_.toss_every) * 1000;
      static const p::TossKind kinds[] = {p::TossKind::Salts, p::TossKind::Health, p::TossKind::Ammo};
      toss_kind_ = kinds[toss_seq_ % 3];
      ++toss_seq_;
      toss_open_ = true;
      toss_end_ = now + 1000;
      p::Toss t;
      t.seq = toss_seq_;
      t.kind = toss_kind_;
      t.stage = p::TossStage::Offered;
      t.time_ms = now_ms;
      it::net::SendGame(p::Encode(t), true);
      std::printf("liz    sent: throw %u %s offered\n", t.seq, liz::KindName(t.kind));
    }
  }

  void PrintTotals() const {
    std::printf("side   totals: shots sent %u, shots seen %u, wallet %d, income matched %lld, mirrored %lld, refused "
                "%lld, we are %s\n",
                fires_sent_, fires_seen_, wallet_, static_cast<long long>(ledger_.matched),
                static_cast<long long>(ledger_.mirrored), static_cast<long long>(ledger_.refused),
                it::game::lobby::Describe(own_).c_str());
  }

 private:
  uint8_t Mode() const {
    return it::game::money::EffectiveMode(hosting_, static_cast<uint8_t>(o_.money_mode), host_mode_known_, host_mode_);
  }
  void SendAction(it::net::proto::ActionKind kind, uint8_t hand, const std::string& weapon, const float* end,
                  uint32_t now_ms, bool reliable) {
    it::net::proto::Action a;
    a.kind = kind;
    a.hand = hand;
    a.weapon = weapon;
    a.time_ms = now_ms;
    if (end) {
      a.flags = it::net::proto::kActionHasEnd;
      a.section = 0;
      std::memcpy(a.end, end, sizeof(a.end));
    }
    it::net::SendGame(it::net::proto::Encode(a), reliable);
  }
  void Timed(ULONGLONG now, ULONGLONG& next, int every, it::net::proto::ActionKind kind, uint8_t hand,
             const std::string& weapon, const char* what, uint32_t now_ms) {
    if (!next || now < next) return;
    next = now + static_cast<ULONGLONG>(every) * 1000;
    SendAction(kind, hand, weapon, nullptr, now_ms, true);
    std::printf("side   sent: %s %s\n", what, weapon.c_str());
  }
  void SendMoney(int32_t delta) {
    it::net::proto::Money m;
    m.seq = ++money_seq_;
    m.mode = static_cast<uint8_t>(o_.money_mode);
    m.delta = delta;
    m.balance = wallet_;
    it::net::SendGame(it::net::proto::Encode(m), true);
  }
  // Our own (fake) game changed our wallet.
  void Earn(int32_t amount, uint32_t now_ms, const char* why) {
    wallet_ += amount;
    const bool shared = Mode() == it::net::proto::kMoneySharedIncome;
    std::printf("money  %s %d (our wallet %d)%s\n", why, amount, wallet_, shared ? "" : "; not shared");
    if (!shared) return;
    ledger_.Local(amount, now_ms);
    SendMoney(amount);
  }
  void SendPlayer() {
    it::net::proto::Player pl;
    pl.name = o_.name;
    pl.flags = ready_ ? it::net::proto::kPlayerReady : 0;
    it::net::SendGame(it::net::proto::Encode(pl), true);
    std::printf("player sent: we are '%s', %s\n", o_.name.c_str(), ready_ ? "ready" : "not ready");
  }
  void SendPlace() {
    it::net::proto::Place pl;
    pl.kind = own_.kind;
    pl.arena = own_.arena;
    pl.wave = 0;
    it::net::SendGame(it::net::proto::Encode(pl), true);
    std::printf("place  sent: we are %s\n", it::game::lobby::Describe(own_).c_str());
  }
  void SendGoing() {
    namespace lobby = it::game::lobby;
    it::net::proto::Lobby l;
    l.kind = it::net::proto::LobbyKind::Going;
    l.arena = own_.arena;
    lobby::Painting painting;
    if (!o_.going.empty() && lobby::FromIni(own_.arena, o_.going, painting)) {
      l.target = painting.target;
      l.section = painting.spot.section;
      std::memcpy(l.loc, painting.spot.loc, sizeof(l.loc));
      l.pitch = painting.spot.pitch;
      l.yaw = painting.spot.yaw;
    } else if (!o_.going.empty()) {
      std::printf("lobby  --going could not be read (target|section|x|y|z|pitch|yaw): sent without a painting\n");
    }
    it::net::SendGame(it::net::proto::Encode(l), true);
    std::printf("lobby  sent: we are going to arena %s through %s\n", l.arena.c_str(),
                l.target.empty() ? "(painting not known)" : l.target.c_str());
  }
  // 0.12.0: Play took our fake game out of the menu (only from the menu, and with --follow).
  void PlayFollow(ULONGLONG now, bool connected, const char* why) {
    (void)connected;
    if (own_.kind != it::net::proto::PlaceKind::Menu || o_.follow_s <= 0) {
      std::printf("lobby  %s: our place stays %s\n", why, it::game::lobby::Describe(own_).c_str());
      return;
    }
    play_step_ = 1;
    play_at_ = now + static_cast<ULONGLONG>(o_.follow_s) * 1000;
  }
  void SendWaveReady(int wave, const char* why) {
    it::net::proto::Lobby l;
    l.kind = it::net::proto::LobbyKind::WaveReady;
    l.arena = own_.kind == it::net::proto::PlaceKind::Arena ? own_.arena : std::string();
    l.wave = wave;
    it::net::SendGame(it::net::proto::Encode(l), true);
    std::printf("lobby  sent: we are ready for the next wave (arena %s, wave counter %d; %s)\n",
                l.arena.empty() ? "-" : l.arena.c_str(), wave, why);
  }
  void SetPlace(const it::game::lobby::Where& next, bool connected, const char* why) {
    if (next == own_) return;
    own_ = next;
    std::printf("place  we are %s now (%s)\n", it::game::lobby::Describe(own_).c_str(), why);
    const bool was_ready = ready_;
    if (own_.kind != it::net::proto::PlaceKind::Menu) ready_ = false;  // Ready is the lobby's
    if (!connected) return;
    if (was_ready != ready_) SendPlayer();
    SendPlace();
    if (hosting_ && own_.kind == it::net::proto::PlaceKind::Arena) SendGoing();
  }

  SideOpts o_;
  bool hosting_;
  int32_t wallet_;
  it::game::lobby::Where own_, other_;
  it::game::money::Ledger ledger_;
  bool host_mode_known_ = false;
  uint8_t host_mode_ = 0;
  bool was_connected_ = false, moved_ = false, asked_ = false, ready_ = false;
  ULONGLONG session_start_ = 0, next_fire_ = 0, next_reload_ = 0, next_melee_ = 0, next_cast_ = 0, next_earn_ = 0;
  ULONGLONG next_toss_ = 0, next_companion_ = 0, toss_end_ = 0;  // 0.11.0: our fake Elizabeth
  uint32_t toss_seq_ = 0, companions_seen_ = 0;
  bool toss_open_ = false, other_liz_there_ = false;
  it::net::proto::TossKind toss_kind_ = it::net::proto::TossKind::Unknown;
  ULONGLONG follow_at_ = 0, next_report_ = 0;
  std::string follow_arena_;
  bool started_ = false, wave_ready_sent_ = false;  // protocol 10
  int play_step_ = 0, answer_wave_ = 0;
  ULONGLONG play_at_ = 0, answer_at_ = 0;
  uint32_t money_seq_ = 0, fires_sent_ = 0, fires_seen_ = 0, fires_reported_ = 0;
};

}  // namespace

int main(int argc, char** argv) {
  using namespace it;
  // Unbuffered, so a test run can read the prints live from a redirected file. stderr too: the
  // net log ("[net INF] Hosting: waiting ...") goes there, and the UCRT (MSVC, clang-cl builds)
  // buffers a redirected stderr fully, so it would only reach the file when fakepeer ends.
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  std::setvbuf(stderr, nullptr, _IONBF, 0);
  if (argc < 2) {
    Usage();
    return 2;
  }
  const std::string mode = argv[1];
  std::string ip;
  uint16_t port = net::kDefaultPort;
  std::string hash = core::kExpectedExeSha256;
  int seconds = 0;
  bool still = false, tour = false;
  bool has_at = false;
  float at[3] = {};
  float shoot = 0;
  int every_ms = 700;
  std::string bind;  // host only: "" = all interfaces
  std::string enemy_spec;
  float enemy_hp = 300;
  int kill_every = 0;
  int target_client = 0;
  int restart_after = 0;  // host: seconds after the wave starts
  int die_after = 0;      // join: seconds after start
  int request_restart_after = 0;  // either: seconds after start (protocol 6 RestartRequest)
  bool stop_go = false, crouch = false, no_gait = false;  // protocol 7
  int section = 0;  // --section: the floating section our fake enemies say they are in
  int player_section = 0;        // --player-section: our fake player's own floating section
  bool player_section_same = false;  // --player-section same: the other player's
  int wave_wait = 0;             // --wave-wait: seconds our fake game's wave counter says "not started"
  SideOpts side_opts;            // protocol 8: what our fake player holds, does, has and where it is
  int drop_after = 0;            // protocol 9: seconds after the first session began; 0 = never
  int away = 0;                  // protocol 9, join: seconds away before Rejoin; 0 = retry by itself
  int repeat_every = 0;          // protocol 9, join: every n-th hit goes out twice
  int friendly = 0;              // 0.11.0, host: this many enemies (after the client's) are our allies
  bool no_spawner = false;       // 0.11.0, host: announce enemies without a spawner
  int rail = 0;                  // 0.11.0, either: our player rides a skyline this many seconds a cycle
  int riding = 0;                // 0.11.0, host: enemies idx 1..riding ride a skyline 4 s of every 8
  std::string rail_piece;        // 0.13.0, either: the rail piece our player rides (with --rail)
  bool rail_drop = false;        // 0.14.0, either: real skyline physics values and the drop (with --rail)
  int possess = 0;               // 0.13.0, join: seconds after the first owned enemy, possess it
  std::string turret_path;       // 0.13.0, either: our placed turret
  int turret_hit = 0;            // 0.13.0, either: seconds between our player's hits on it

  int i = 2;
  if (mode == "join") {
    if (argc < 3) {
      Usage();
      return 2;
    }
    ip = argv[i++];
  } else if (mode != "host") {
    Usage();
    return 2;
  }
  if (i < argc && argv[i][0] != '-') port = static_cast<uint16_t>(std::atoi(argv[i++]));
  for (; i < argc; ++i) {
    if (!std::strcmp(argv[i], "--hash") && i + 1 < argc) hash = argv[++i];
    else if (!std::strcmp(argv[i], "--bind") && i + 1 < argc) bind = argv[++i];
    else if (!std::strcmp(argv[i], "--seconds") && i + 1 < argc) seconds = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--still")) still = true;
    else if (!std::strcmp(argv[i], "--at") && i + 1 < argc &&
             sscanf_s(argv[++i], "%f,%f,%f", &at[0], &at[1], &at[2]) == 3) has_at = true;
    else if (!std::strcmp(argv[i], "--tour")) tour = true;
    else if (!std::strcmp(argv[i], "--shoot") && i + 1 < argc) shoot = static_cast<float>(std::atof(argv[++i]));
    else if (!std::strcmp(argv[i], "--every") && i + 1 < argc) every_ms = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--enemies") && i + 1 < argc) enemy_spec = argv[++i];
    else if (!std::strcmp(argv[i], "--hp") && i + 1 < argc) enemy_hp = static_cast<float>(std::atof(argv[++i]));
    else if (!std::strcmp(argv[i], "--kill-every") && i + 1 < argc) kill_every = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--target-client") && i + 1 < argc) target_client = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--restart-after") && i + 1 < argc) restart_after = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--die-after") && i + 1 < argc) die_after = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--request-restart-after") && i + 1 < argc)
      request_restart_after = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--stop-go")) stop_go = true;
    else if (!std::strcmp(argv[i], "--crouch")) crouch = true;
    else if (!std::strcmp(argv[i], "--no-gait")) no_gait = true;
    else if (!std::strcmp(argv[i], "--section") && i + 1 < argc) section = std::clamp(std::atoi(argv[++i]), 0, 127);
    else if (!std::strcmp(argv[i], "--player-section") && i + 1 < argc) {
      ++i;
      if (!std::strcmp(argv[i], "same")) player_section_same = true;
      else player_section = std::clamp(std::atoi(argv[i]), 0, 127);
    } else if (!std::strcmp(argv[i], "--wave-wait") && i + 1 < argc) wave_wait = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--weapon") && i + 1 < argc) side_opts.weapon = argv[++i];
    else if (!std::strcmp(argv[i], "--vigor") && i + 1 < argc) side_opts.vigor = argv[++i];
    else if (!std::strcmp(argv[i], "--fire") && i + 1 < argc)
      side_opts.fire_per_s = std::clamp(static_cast<float>(std::atof(argv[++i])), 0.f, 30.f);
    else if (!std::strcmp(argv[i], "--reload-every") && i + 1 < argc) side_opts.reload_every = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--melee-every") && i + 1 < argc) side_opts.melee_every = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--cast-every") && i + 1 < argc) side_opts.cast_every = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--wallet") && i + 1 < argc) side_opts.wallet = std::clamp(std::atoi(argv[++i]), 0, 9999999);
    else if (!std::strcmp(argv[i], "--money-mode") && i + 1 < argc) side_opts.money_mode = std::atoi(argv[++i]) == 0 ? 0 : 1;
    else if (!std::strcmp(argv[i], "--earn") && i + 1 < argc) side_opts.earn = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--earn-every") && i + 1 < argc) side_opts.earn_every = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--echo-income")) side_opts.echo_income = true;
    else if (!std::strcmp(argv[i], "--going") && i + 1 < argc) side_opts.going = argv[++i];
    else if (!std::strcmp(argv[i], "--follow") && i + 1 < argc) side_opts.follow_s = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--ask") && i + 1 < argc) side_opts.ask = argv[++i];
    else if (!std::strcmp(argv[i], "--ask-after") && i + 1 < argc) side_opts.ask_after = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--drop-after") && i + 1 < argc) drop_after = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--away") && i + 1 < argc) away = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--repeat-every") && i + 1 < argc) repeat_every = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--friendly") && i + 1 < argc) friendly = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--no-spawner")) no_spawner = true;
    else if (!std::strcmp(argv[i], "--rail") && i + 1 < argc) rail = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--riding") && i + 1 < argc) riding = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--rail-piece") && i + 1 < argc) rail_piece = argv[++i];
    else if (!std::strcmp(argv[i], "--rail-drop")) rail_drop = true;
    else if (!std::strcmp(argv[i], "--possess") && i + 1 < argc) possess = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--turret") && i + 1 < argc) turret_path = argv[++i];
    else if (!std::strcmp(argv[i], "--turret-hit") && i + 1 < argc) turret_hit = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--name") && i + 1 < argc) side_opts.name = argv[++i];
    else if (!std::strcmp(argv[i], "--ready-after") && i + 1 < argc) side_opts.ready_after = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--toss-every") && i + 1 < argc) side_opts.toss_every = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--start-after") && i + 1 < argc) side_opts.start_after = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--wave-ready") && i + 1 < argc)
      side_opts.wave_ready = std::clamp(std::atoi(argv[++i]), 0, static_cast<int>(it::net::proto::kMaxLobbyWave));
    else if (!std::strcmp(argv[i], "--wave-ready-after") && i + 1 < argc) side_opts.wave_ready_after = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--answer-ready") && i + 1 < argc) side_opts.answer_ready = std::max(0, std::atoi(argv[++i]));
    else if (!std::strcmp(argv[i], "--place") && i + 1 < argc) {
      it::game::lobby::Where w;
      side_opts.place = argv[++i];
      if (!ParsePlace(side_opts.place, w)) {
        Usage();
        return 2;
      }
    } else if (!std::strcmp(argv[i], "--place-then") && i + 1 < argc) {
      const std::string v = argv[++i];
      const size_t colon = v.find(':');
      it::game::lobby::Where w;
      if (colon == std::string::npos || !ParsePlace(v.substr(colon + 1), w)) {
        Usage();
        return 2;
      }
      side_opts.place_after = std::max(1, std::atoi(v.c_str()));
      side_opts.place_then = v.substr(colon + 1);
    }
    else {
      Usage();
      return 2;
    }
  }

  static_assert(std::char_traits<char>::length(core::kModVersion) <= it::net::proto::kMaxStr,
                "Hello carries the mod version: keep it within proto::kMaxStr");
  if (!net::Start({core::kModVersion, hash})) {
    std::fprintf(stderr, "ENet failed to initialize\n");
    return 1;
  }
  if (mode == "join" && drop_after > 0 && away > 0) net::SetAutoReconnect(0);  // we Rejoin ourselves
  if (mode == "host") net::Host(port, bind);
  else net::Join(ip, port);
  SideSim side(side_opts, mode == "host");

  // Walk a 400-unit circle around a point in the CitC hub, ~3.3 s per lap.
  float cx = 52119.2f, cy = -18276.6f, cz = 5380.5f;
  const float r = 400.0f;
  bool centred = false;
  float tour_ref[3] = {};  // where the other player stood when the tour was centred
  float tour_turn = 0.0f;  // radians: the tour's straight part runs this way (across their view)
  const ULONGLONG start = GetTickCount64();
  ULONGLONG next_print = start + 1000;
  int exit_code = 0;
  // --shoot: the host's enemies as last reported.
  struct Seen {
    std::string archetype;
    float health = 0, health_max = 0, loc[3] = {};
    bool alive = true;
    uint32_t acked = 0;
    // Protocol 5: the host gave this enemy to us (kEnemyTargetsClient); we move it.
    bool owned = false;
    float own_loc[3] = {}, own_vel[3] = {};
    int32_t own_yaw = 0;
    int braking = -1;  // protocol 7: the host's gait for it (-1 not seen, 0 walking, 1 braking)
    bool crouched = false;
    int section = -1;  // protocol 7: the floating section the host says it is in (-1 not said)
    bool friendly = false;  // 0.11.0: kEnemyFriendly
    bool riding = false;    // 0.11.0: kEnemyRiding
    bool possessed = false; // 0.13.0: our player possessed it (EnemyAct sent)
    ULONGLONG owned_since = 0;
  };
  std::map<uint16_t, Seen> enemies;
  // 0.13.0 --possess: the enemy we possessed (0 = none yet), and when it ends.
  uint16_t possessed_id = 0;
  ULONGLONG possess_end = 0;
  bool possess_done = false;
  uint32_t hit_seq = 0, hits_sent = 0, deaths = 0;
  // Protocol 9 (game/resume.h), join mode: our hits the host has not answered, and its roster.
  game::resume::HitLog hit_log;
  game::resume::RosterIn roster_in;
  int roster_epoch = -1;
  uint32_t hits_resent = 0, roster_died = 0, sessions = 0, resumes = 0;
  // Host mode: every hit once, and how often our enemy list was replaced.
  game::resume::SeqFilter seq_filter;
  uint16_t epoch = 0;
  uint32_t hits_repeated = 0, roster_session = 0;
  // --drop-after / --away.
  ULONGLONG first_session_at = 0, rejoin_at = 0;
  bool dropped = false, link_was_up = false;
  ULONGLONG next_hit = start + 3000;
  ULONGLONG next_owned = 0, last_owned_tick = 0;
  int remote_move = -1;  // 0.11.0: the other player's State.move we printed last (-1 = none)
  float my_loc[3] = {};  // the State we sent last (owned enemies walk toward it)
  int32_t last_wave = 0;  // from the host's WaveState
  // --die-after: 0 alive, 1 dead (Respawned due at respawn_at), 2 respawned.
  int death_phase = 0;
  ULONGLONG respawn_at = 0;
  // --enemies: our own fake wave (host mode).
  struct Fake {
    uint16_t id = 0;
    size_t idx = 0;  // position in the wave: #0 stands still, the first --target-client are the client's
    std::string archetype;
    uint16_t order = 0;
    std::string spawner;  // 0.11.0: "" with --no-spawner
    uint16_t rank = 0;
    float health = 0, loc[3] = {}, vel[3] = {};
    int32_t yaw = 0;
    uint32_t acked = 0;
    bool alive = true;
    // Ownership flip (protocol 5): the client's last OwnedStates entry for this enemy.
    bool client_driven = false;
    ULONGLONG owned_at = 0;  // when it arrived (0 = never)
    float owned_loc[3] = {}, owned_vel[3] = {};
    int32_t owned_yaw = 0;
    int owned_braking = -1;  // protocol 7: the client's gait for it
    int owned_riding = -1;   // 0.11.0: the client's copy rides (kEnemyRiding in OwnedStates)
    bool riding = false;     // 0.11.0: --riding, what we said last
    bool client_possessed = false;  // 0.13.0: the client's player possessed it (EnemyAct)
  };
  // Protocol 7: a fake enemy's gait: it "accelerates" unless it is not walking.
  auto fake_gait = [&](bool walking) {
    net::proto::Gait g;
    if (!no_gait) g.flags = static_cast<uint8_t>(net::proto::kGaitAccel | (walking ? 0 : net::proto::kGaitBraking));
    return g;
  };
  // 0.11.0: what a host enemy is announced with (spawner, rank).
  auto spawn_msg = [&](const Fake& f) {
    net::proto::EnemySpawn e;
    e.id = f.id;
    e.archetype = f.archetype;
    e.order = f.order;
    std::memcpy(e.loc, f.loc, sizeof(e.loc));
    e.yaw = f.yaw;
    e.health_max = enemy_hp;
    e.section = section;
    if (!f.spawner.empty()) {
      e.level = "DCLA_FAKE_Wave1";
      e.spawner = f.spawner;
      e.rank = f.rank;
    }
    const bool ally = f.idx >= static_cast<size_t>(target_client) &&
                      f.idx < static_cast<size_t>(target_client) + static_cast<size_t>(friendly);
    e.faction = ally ? 1 : 6;  // Mesmerized / 'Founders - Assasins'
    return e;
  };
  // The fake "game's own" wave counter we sent last (WaveState, both modes).
  int32_t game_left_sent = -2;
  uint32_t game_session_sent = 0;
  std::vector<Fake> wave;
  bool wave_started = false;
  float wave_c[3] = {}, wave_front[3] = {}, wave_face = 0;
  uint32_t wave_session = 0;
  ULONGLONG next_states = 0, next_kill = 0, restart_at = 0;
  bool restarted = false;
  bool peer_restart = false;      // host: the client restarted / asked us to: start the wave over
  bool restart_requested = false;  // --request-restart-after sent
  const int32_t kWaveNumber = 1;
  // The WaveState we sent last (resend on change or on a new session).
  bool wave_state_sent = false;
  uint8_t sent_phase = 0;
  int32_t sent_left = -1;
  uint32_t sent_session = 0;
  uint32_t owned_ignored = 0;
  // --wave-wait: our fake game's wave counter says "not started" until this long after connecting.
  ULONGLONG connected_since = 0;
  uint32_t connected_session = 0;
  int sent_waiting = -1;
  if (!enemy_spec.empty()) {
    std::map<std::string, uint16_t> order, spawner_rank;
    size_t pos = 0;
    while (pos < enemy_spec.size()) {
      size_t end = enemy_spec.find(',', pos);
      if (end == std::string::npos) end = enemy_spec.size();
      const std::string item = enemy_spec.substr(pos, end - pos);
      const size_t colon = item.rfind(':');
      const std::string arch = item.substr(0, colon);
      const int n = colon == std::string::npos ? 1 : std::atoi(item.c_str() + colon + 1);
      for (int k = 0; k < n; ++k) {
        Fake f;
        f.id = static_cast<uint16_t>(wave.size() + 1);
        f.idx = wave.size();
        f.archetype = arch;
        f.order = order[arch]++;
        if (!no_spawner) {
          f.spawner = "XAIRandomAppearanceGroupSpawner_" + std::to_string(f.idx % 2);
          f.rank = spawner_rank[f.spawner]++;
        }
        f.health = enemy_hp;
        wave.push_back(f);
      }
      pos = end + 1;
    }
    std::printf("fake wave: %zu enemies, %.0f hp each\n", wave.size(), enemy_hp);
  }
  for (;;) {
    const ULONGLONG now = GetTickCount64();
    bool fresh_session = false, resumed_session = false;
    {
      const net::Status stw = net::GetStatus();
      if (stw.phase != net::Phase::Connected) {
        connected_since = 0;
        if (link_was_up) {
          link_was_up = false;
          std::printf("link   down: %s\n", stw.down_ms ? "the same player is expected back, everything is kept"
                                                        : "nobody is expected back");
        }
      } else if (!connected_since || stw.session != connected_session) {
        connected_since = now;
        connected_session = stw.session;
        fresh_session = true;
        resumed_session = stw.resumed;
        link_was_up = true;
        ++sessions;
        if (resumed_session) ++resumes;
        if (!first_session_at) first_session_at = now;
        std::printf("link   session %u %s\n", stw.session,
                    resumed_session ? "continues the one before (resumed)" : "is a new one");
      }
      // --drop-after: once, s seconds after the first session began.
      if (drop_after > 0 && !dropped && first_session_at && stw.phase == net::Phase::Connected &&
          now - first_session_at >= static_cast<ULONGLONG>(drop_after) * 1000) {
        dropped = true;
        net::TestDropLink();
        std::printf("link   --drop-after: we cut the link%s\n",
                    mode == "join" ? (away > 0 ? "; Rejoin follows (--away)" : "; the network layer tries again by itself")
                                   : "; we wait for the other player");
        if (mode == "join" && away > 0) rejoin_at = now + static_cast<ULONGLONG>(away) * 1000;
      }
      if (rejoin_at && now >= rejoin_at) {
        rejoin_at = 0;
        net::Rejoin();
        std::printf("link   Rejoin\n");
      }
    }
    if (mode == "join" && fresh_session) {
      // What the real client does (game/combat.cpp ClientTick). A session that does not continue
      // the last one: another host run, so what we held is void. One that does: send the hits
      // again that the host has not answered, in the order they were made.
      namespace p = net::proto;
      if (!resumed_session) {
        if (sessions > 1 && !enemies.empty()) {
          enemies.clear();
          std::printf("link   a new session: enemy table cleared\n");
        }
        hit_log.Clear();
        roster_epoch = -1;
        roster_in = game::resume::RosterIn{};
      } else {
        for (const auto& h : hit_log.Unanswered()) {
          p::Hit again;
          again.seq = h.seq;
          again.id = h.id;
          again.health_damage = h.health_damage;
          again.shield_damage = h.shield_damage;
          again.flags = h.flags;
          net::SendGame(p::Encode(again), true);
          ++hits_resent;
          std::printf("hit    #%u on #%u resent (not answered before the link dropped)\n", h.seq, h.id);
        }
      }
    }
    const bool wave_waiting = wave_wait > 0 && connected_since &&
                              now - connected_since < static_cast<ULONGLONG>(wave_wait) * 1000;
    for (const auto& m : net::TakeGame()) {
      namespace p = net::proto;
      const auto type = p::PeekType(m.data(), m.size());
      if (type == p::Type::EnemySpawn) {
        p::EnemySpawn e;
        if (!p::Decode(m.data(), m.size(), e)) continue;
        Seen& x = enemies[e.id];
        x.archetype = e.archetype;
        x.health_max = e.health_max;
        x.alive = true;
        std::memcpy(x.loc, e.loc, sizeof(x.loc));
        x.section = e.section;
        std::printf("spawn  #%u %s (#%u) at (%.0f, %.0f, %.0f) section %d max %.0f\n", e.id, e.archetype.c_str(),
                    e.order, e.loc[0], e.loc[1], e.loc[2], e.section, e.health_max);
        if (!e.spawner.empty())
          std::printf("origin #%u spawner %s|%s rank %u faction %u\n", e.id, e.level.c_str(), e.spawner.c_str(),
                      e.rank, e.faction);
      } else if (type == p::Type::EnemyStates) {
        p::EnemyStates b;
        if (!p::Decode(m.data(), m.size(), b)) continue;
        for (const auto& e : b.enemies) {
          auto known = enemies.find(e.id);
          if (known == enemies.end()) continue;  // not announced (e.g. a late state after a reset)
          Seen& x = known->second;
          if (x.health != e.health || x.acked != e.last_hit_seq)
            std::printf("state  #%u health %.0f shield %.0f acked hit %u\n", e.id, e.health, e.shield,
                        e.last_hit_seq);
          x.health = e.health;
          x.acked = e.last_hit_seq;
          hit_log.Acked(e.id, e.last_hit_seq);
          std::memcpy(x.loc, e.loc, sizeof(x.loc));
          if (e.section != x.section) {
            if (e.section >= 0 && x.section >= 0)
              std::printf("section #%u moved from section %d to %d\n", e.id, x.section, e.section);
            x.section = e.section;
          }
          // Protocol 7: the host's gait, crouch and section for it.
          const int braking = !(e.gait.flags & p::kGaitAccel) ? -1 : (e.gait.flags & p::kGaitBraking) ? 1 : 0;
          if (braking != x.braking) {
            x.braking = braking;
            std::printf("gait   #%u %s (flags 0x%02X, section %d, speed %.0f)\n", e.id,
                        braking < 0 ? "none sent" : braking ? "braking" : "walking", e.gait.flags, e.section,
                        std::sqrt(e.vel[0] * e.vel[0] + e.vel[1] * e.vel[1]));
          }
          const bool ally = (e.flags & p::kEnemyFriendly) != 0;
          if (ally != x.friendly) {
            x.friendly = ally;
            std::printf("friend #%u is %s\n", e.id, ally ? "the host's ally (stays with the host)" : "an enemy again");
          }
          const bool rides = (e.flags & p::kEnemyRiding) != 0;
          if (rides != x.riding) {
            x.riding = rides;
            std::printf("riding #%u %s at z %.0f%s\n", e.id, rides ? "rides a skyline" : "is off the skyline",
                        e.loc[2], x.owned ? " (ours)" : "");
          }
          const bool crouched = (e.flags & p::kEnemyCrouched) != 0;
          if (crouched != x.crouched) {
            x.crouched = crouched;
            std::printf("crouch #%u %s at z %.0f\n", e.id, crouched ? "crouches" : "stands", e.loc[2]);
          }
          // Ownership flip: the host gives us this enemy; we run it from where the host had it.
          const bool ours = (e.flags & p::kEnemyAlive) && x.alive &&
                            (((e.flags & p::kEnemyTargetsClient) && !ally) || x.possessed);
          if (ours && !x.owned) {
            x.owned = true;
            if (!x.owned_since) x.owned_since = now;
            std::memcpy(x.own_loc, e.loc, sizeof(x.own_loc));
            std::memset(x.own_vel, 0, sizeof(x.own_vel));
            x.own_yaw = e.yaw;
            std::printf("owner  #%u is ours now (client-driven) at (%.0f, %.0f, %.0f) vel (%.0f, %.0f, %.0f)\n",
                        e.id, e.loc[0], e.loc[1], e.loc[2], e.vel[0], e.vel[1], e.vel[2]);
          } else if (!ours && x.owned) {
            x.owned = false;
            std::printf("owner  #%u back to the host\n", e.id);
          }
        }
      } else if (type == p::Type::EnemyDeath) {
        p::EnemyDeath d;
        if (!p::Decode(m.data(), m.size(), d)) continue;
        enemies[d.id].alive = false;
        hit_log.Forget(d.id);
        if (enemies[d.id].owned) {
          enemies[d.id].owned = false;
          std::printf("owner  #%u released (dead)\n", d.id);
        }
        ++deaths;
        std::printf("death  #%u killer %s\n", d.id, d.killer == 1 ? "client (us)" : d.killer == 0 ? "host" : "other");
      } else if (type == p::Type::Roster && mode == "join") {
        // Protocol 9: the host's live enemies. A copy we hold that is not listed died while the
        // link was down; another epoch means the list was replaced (nothing died).
        p::Roster roster;
        if (!p::Decode(m.data(), m.size(), roster) || !roster_in.Add(roster)) continue;
        std::vector<uint16_t> held;
        for (const auto& [id, x] : enemies)
          if (x.alive) held.push_back(id);
        const auto diff = game::resume::ReadRoster(held, roster_in.Ids(), roster_in.Epoch(), roster_epoch);
        roster_epoch = roster_in.Epoch();
        std::printf("roster epoch %u, %zu alive on the host; we held %zu\n", roster_in.Epoch(), roster_in.Ids().size(),
                    held.size());
        if (diff.replaced) {
          enemies.clear();
          hit_log.Clear();
          std::printf("roster the host's list was replaced: enemy table cleared\n");
        }
        for (const uint16_t id : diff.died) {
          Seen& x = enemies[id];
          x.alive = false;
          x.owned = false;
          hit_log.Forget(id);
          ++roster_died;
          ++deaths;
          std::printf("roster #%u died while the link was down\n", id);
        }
      } else if (type == p::Type::EnemyAct) {  // 0.13.0, host: the client possessed one of ours
        p::EnemyAct act;
        if (!p::Decode(m.data(), m.size(), act)) continue;
        const bool on = act.kind == p::EnemyActKind::Possessed;
        bool known = false;
        for (Fake& f : wave)
          if (f.id == act.id) {
            known = true;
            f.client_possessed = on;
          }
        std::printf("possess #%u %s%s\n", act.id,
                    on ? "possessed by the client's player: it stays with the client, flagged friendly"
                       : "released by the client's player: back to the usual sharing",
                    known ? "" : " (not one of ours)");
      } else if (type == p::Type::Hit && !wave.empty()) {
        p::Hit h;
        if (!p::Decode(m.data(), m.size(), h)) continue;
        if (!seq_filter.Fresh(h.id, h.seq)) {  // sent again after a rejoin: answered, not applied
          ++hits_repeated;
          std::printf("hit    #%u on #%u repeated: not applied again\n", h.seq, h.id);
          continue;
        }
        for (Fake& f : wave) {
          if (f.id != h.id) continue;
          f.acked = std::max(f.acked, h.seq);
          if (!f.alive) {
            std::printf("hit    #%u on #%u refused: dead\n", h.seq, h.id);
            break;
          }
          f.health -= h.health_damage + h.shield_damage;
          std::printf("hit    #%u on #%u: %.0f + %.0f shield -> health %.0f\n", h.seq, h.id,
                      h.health_damage, h.shield_damage, f.health);
          if (f.health <= 0) {
            f.alive = false;
            p::EnemyDeath d;
            d.id = f.id;
            d.killer = 1;
            net::SendGame(p::Encode(d), true);
            std::printf("death  #%u killed by the client\n", f.id);
          }
          break;
        }
      } else if (type == p::Type::WaveState) {
        p::WaveState w;
        if (p::Decode(m.data(), m.size(), w)) {
          if (mode == "join") last_wave = w.wave;
          char game[80] = "no game counter";
          if (w.game_known)
            std::snprintf(game, sizeof(game), "game wave %d of %d %s left %d", w.game_wave, w.game_waves,
                          w.game_active ? "active" : "not active", w.game_left);
          std::printf("wave   %s %d phase %u left %d | %s\n", w.arena.c_str(), w.wave, w.phase, w.enemies_left, game);
        }
      } else if (type == p::Type::PlayerEvent) {
        p::PlayerEvent ev;
        if (!p::Decode(m.data(), m.size(), ev)) continue;
        const char* kind = ev.kind == p::PlayerEventKind::Died             ? "Died"
                           : ev.kind == p::PlayerEventKind::Respawned      ? "Respawned"
                           : ev.kind == p::PlayerEventKind::WaveRestart    ? "WaveRestart"
                           : ev.kind == p::PlayerEventKind::RestartRequest ? "RestartRequest"
                                                                           : "EnemiesReset";
        std::printf("event  peer %s (wave %d, map %s)\n", kind, ev.wave, ev.map.c_str());
        if (ev.kind != p::PlayerEventKind::Died && ev.kind != p::PlayerEventKind::Respawned) {
          if (mode == "join") {  // the host starts over or resets its list: drop our copies
            enemies.clear();
            hit_log.Clear();
            std::printf("event  enemy table cleared\n");
          } else if (ev.kind != p::PlayerEventKind::EnemiesReset) {
            peer_restart = true;  // host: follow it (below), like the real host would
          }
        }
      } else if (type == p::Type::OwnedStates && !wave.empty()) {
        p::OwnedStates o;
        if (!p::Decode(m.data(), m.size(), o)) continue;
        for (const auto& e : o.enemies) {
          Fake* f = nullptr;
          for (Fake& c : wave)
            if (c.id == e.id) f = &c;
          // Only enemies we gave to the client and that still live may be client-driven.
          if (!f || !f->alive || f->idx >= static_cast<size_t>(target_client)) {
            ++owned_ignored;
            continue;
          }
          f->owned_at = now;
          std::memcpy(f->owned_loc, e.loc, sizeof(f->owned_loc));
          std::memcpy(f->owned_vel, e.vel, sizeof(f->owned_vel));
          f->owned_yaw = e.yaw;
          const int braking = !(e.gait.flags & p::kGaitAccel) ? -1 : (e.gait.flags & p::kGaitBraking) ? 1 : 0;
          if (braking != f->owned_braking) {
            f->owned_braking = braking;
            std::printf("gait   #%u (client-driven) %s (flags 0x%02X, section %d)\n", f->id,
                        braking < 0 ? "none sent" : braking ? "braking" : "walking", e.gait.flags, e.section);
          }
          const int rides = (e.flags & p::kEnemyRiding) ? 1 : 0;
          if (rides != f->owned_riding) {
            f->owned_riding = rides;
            std::printf("riding #%u (client-driven): the client's copy %s\n", f->id,
                        rides ? "rides a skyline" : "is off the skyline");
          }
        }
      }
    }
    if (!wave.empty()) {
      namespace p = net::proto;
      const net::Status st = net::GetStatus();
      const bool connected = st.phase == net::Phase::Connected;
      if (connected && st.session != roster_session) {
        // Protocol 9: a session begins (or is picked up again): our live enemies first, so the
        // client can tell which of its copies died meanwhile. A client that is not the one we
        // had numbers its hits from 1 again.
        roster_session = st.session;
        if (!st.resumed) seq_filter.Clear();
        std::vector<uint16_t> live;
        if (wave_started)
          for (const Fake& f : wave)
            if (f.alive) live.push_back(f.id);
        for (const auto& part : game::resume::MakeRoster(live, epoch)) net::SendGame(p::Encode(part), true);
        std::printf("roster sent: epoch %u, %zu alive (%s)\n", epoch, live.size(),
                    st.resumed ? "the session continues" : "a new session");
      }
      if (connected && st.session != wave_session && wave_started) {  // a rejoin: announce again
        wave_session = st.session;
        for (const Fake& f : wave) {
          if (!f.alive) continue;
          net::SendGame(p::Encode(spawn_msg(f)), true);
        }
      }
      if (connected && !wave_started && st.has_remote && st.remote.has_pawn) {
        wave_started = true;
        if (restart_after > 0) restart_at = now + static_cast<ULONGLONG>(restart_after) * 1000;
        wave_session = st.session;
        wave_face = static_cast<float>(st.remote.rot[1] & 0xFFFF) / 65536.0f * 6.28318f;
        for (int k = 0; k < 3; ++k) wave_front[k] = wave_c[k] = st.remote.loc[k];
        wave_front[0] += 350.0f * std::cos(wave_face);
        wave_front[1] += 350.0f * std::sin(wave_face);
        wave_c[0] += 900.0f * std::cos(wave_face);
        wave_c[1] += 900.0f * std::sin(wave_face);
        for (Fake& f : wave) {
          std::memcpy(f.loc, f.idx == 0 ? wave_front : wave_c, sizeof(f.loc));
          net::SendGame(p::Encode(spawn_msg(f)), true);
          std::printf("spawn  #%u %s #%u\n", f.id, f.archetype.c_str(), f.order);
        }
        next_kill = now + static_cast<ULONGLONG>(kill_every) * 1000;
      }
      if (wave_started && connected && now >= next_states) {
        next_states = now + 50;
        p::EnemyStates b;
        b.time_ms = net::NowMs();
        const float tt = static_cast<float>(now - start) / 1000.0f;
        for (Fake& f : wave) {
          if (!f.alive) continue;
          const bool to_client = f.idx < static_cast<size_t>(target_client) || f.client_possessed;
          // Client-driven while the client's OwnedStates for it are fresh (< 1 s old).
          const bool driven = to_client && f.owned_at != 0 && now - f.owned_at < 1000;
          if (driven != f.client_driven) {
            f.client_driven = driven;
            if (driven)
              std::printf("owner  #%u client-driven at (%.0f, %.0f, %.0f)\n", f.id, f.owned_loc[0],
                          f.owned_loc[1], f.owned_loc[2]);
            else
              std::printf("owner  #%u back to host-driven (no OwnedStates for 1 s)\n", f.id);
          }
          bool walking = false, crouched = false;
          if (driven) {  // the ownership flip: the client's copy decides where it is
            std::memcpy(f.loc, f.owned_loc, sizeof(f.loc));
            std::memcpy(f.vel, f.owned_vel, sizeof(f.vel));
            f.yaw = f.owned_yaw;
            walking = f.owned_braking == 0;
          } else if (f.idx == 0) {  // stands still, facing the player
            std::memcpy(f.loc, wave_front, sizeof(f.loc));
            std::memset(f.vel, 0, sizeof(f.vel));
            f.yaw = static_cast<int32_t>((wave_face + 3.14159f) / 6.28318f * 65536.0f) & 0xFFFF;
            // --crouch: 3 s of every 6, its centre 60 units lower (as the game does, see gait.h).
            crouched = crouch && std::fmod(tt, 6.0f) >= 3.0f;
            if (crouched) f.loc[2] -= 60.0f;
          } else {  // circles of 250 units at 150 u/s (250 * 0.6 rad/s), spread around
            // --stop-go: a 6 s cycle on the enemy's own clock: 4 s walking, 0.4 s braking (the
            // speed falls to 0, as a real enemy's does once it stops accelerating), 1.6 s
            // standing. `w` = the angular speed now, `turned` = its integral over the cycle.
            float w = 0.6f, turned = tt * 0.6f;
            walking = true;
            if (stop_go) {
              const float local = tt + static_cast<float>(f.idx) * 1.7f;
              const float cycle = std::floor(local / 6.0f), in = local - cycle * 6.0f;
              const float brake = std::min(std::max(in - 4.0f, 0.0f), 0.4f);
              walking = in < 4.0f;
              w = walking ? 0.6f : in < 4.4f ? 0.6f * (1.0f - brake / 0.4f) : 0.0f;
              turned = cycle * 2.52f + 0.6f * (std::min(in, 4.0f) + brake - brake * brake / 0.8f);
            }
            const float a = turned + static_cast<float>(f.idx + 1) * 1.3f;
            f.loc[0] = wave_c[0] + 250.0f * std::cos(a);
            f.loc[1] = wave_c[1] + 250.0f * std::sin(a);
            f.loc[2] = wave_c[2];
            f.vel[0] = -250.0f * w * std::sin(a);  // d/dt of the position above
            f.vel[1] = 250.0f * w * std::cos(a);
            f.vel[2] = 0.0f;
            f.yaw = static_cast<int32_t>((a + 1.5708f) / 6.28318f * 65536.0f) & 0xFFFF;
          }
          p::EnemyEntry en;
          en.id = f.id;
          std::memcpy(en.loc, f.loc, sizeof(en.loc));
          en.yaw = f.yaw;
          std::memcpy(en.vel, f.vel, sizeof(en.vel));
          en.health = f.health;
          en.flags = p::kEnemyAlive;
          if (to_client) en.flags |= p::kEnemyTargetsClient;
          if (crouched) en.flags |= p::kEnemyCrouched;
          // --riding: idx 1..n ride a skyline 4 s of every 8 (250 units up), on the host's clock.
          // A client-driven one keeps the client's position; the client echoes the flag in its
          // OwnedStates (printed above as "the client's copy rides").
          const bool rides = f.idx >= 1 && f.idx <= static_cast<size_t>(riding) && std::fmod(tt, 8.0f) >= 4.0f;
          if (rides && !driven) en.loc[2] += 250.0f;
          if (rides) en.flags |= p::kEnemyRiding;
          if (rides != f.riding) {
            f.riding = rides;
            std::printf("riding #%u %s (we say)\n", f.id, rides ? "rides a skyline" : "is off the skyline");
          }
          if ((f.idx >= static_cast<size_t>(target_client) &&
               f.idx < static_cast<size_t>(target_client) + static_cast<size_t>(friendly)) ||
              f.client_possessed)
            en.flags |= p::kEnemyFriendly;
          en.last_hit_seq = f.acked;
          en.gait = fake_gait(walking);
          en.section = static_cast<int8_t>(section);
          b.enemies.push_back(en);
          if (b.enemies.size() == p::kMaxEnemiesPerPacket) {  // more = several packets
            net::SendGame(p::Encode(b), false);
            b.enemies.clear();
          }
        }
        if (!b.enemies.empty()) net::SendGame(p::Encode(b), false);
      }
      if (wave_started && kill_every > 0 && now >= next_kill) {
        next_kill = now + static_cast<ULONGLONG>(kill_every) * 1000;
        // The first is the shooting target: it dies last, once the others are dead (2026-12-14:
        // skipping it for good left wave 1 at "1 enemy remaining" in verify_0.9.3 step 19).
        const bool others_alive =
            std::any_of(wave.begin(), wave.end(), [](const Fake& o) { return o.alive && o.idx != 0; });
        for (Fake& f : wave) {
          if (!f.alive || (f.idx == 0 && others_alive)) continue;
          f.alive = false;
          p::EnemyDeath d;
          d.id = f.id;
          d.killer = 0;
          net::SendGame(p::Encode(d), true);
          std::printf("death  #%u killed by the host\n", f.id);
          break;
        }
      }
      // Protocol 6: our own player pressed the restart button (RestartRequest), or the client
      // restarted / asked (we follow: EnemiesReset, as the real host does when its own reset is
      // the echo of a restart already under way).
      bool restart_now = false;
      p::PlayerEventKind restart_kind = p::PlayerEventKind::WaveRestart;
      if (wave_started && connected && request_restart_after > 0 && !restart_requested &&
          now - start >= static_cast<ULONGLONG>(request_restart_after) * 1000) {
        restart_requested = true;
        restart_now = true;
        restart_kind = p::PlayerEventKind::RestartRequest;
      }
      if (wave_started && connected && peer_restart) {
        peer_restart = false;
        restart_now = true;
        restart_kind = p::PlayerEventKind::EnemiesReset;
      }
      if (wave_started && connected && restart_at != 0 && !restarted && now >= restart_at) {
        restarted = true;
        restart_now = true;
      }
      if (restart_now) {
        // Tell the client, then the same wave again with fresh net ids (ids are never reused
        // within a map).
        p::PlayerEvent ev;
        ev.kind = restart_kind;
        ev.wave = kWaveNumber;
        ev.map = "DLCA_Master_P";
        net::SendGame(p::Encode(ev), true);
        std::printf("event  sent %s (wave %d)\n",
                    restart_kind == p::PlayerEventKind::WaveRestart      ? "WaveRestart"
                    : restart_kind == p::PlayerEventKind::RestartRequest ? "RestartRequest"
                                                                         : "EnemiesReset",
                    kWaveNumber);
        // Protocol 9: our list is replaced, not killed: a new epoch, told before the new wave.
        ++epoch;
        seq_filter.Clear();
        for (const auto& part : game::resume::MakeRoster({}, epoch)) net::SendGame(p::Encode(part), true);
        const uint16_t id_base = static_cast<uint16_t>(wave.size());
        for (Fake& f : wave) {
          f.id = static_cast<uint16_t>(f.id + id_base);
          f.health = enemy_hp;
          f.alive = true;
          f.acked = 0;
          f.client_driven = false;
          f.owned_at = 0;
          std::memcpy(f.loc, f.idx == 0 ? wave_front : wave_c, sizeof(f.loc));
          net::SendGame(p::Encode(spawn_msg(f)), true);
          std::printf("spawn  #%u %s #%u (restarted wave)\n", f.id, f.archetype.c_str(), f.order);
        }
        wave_state_sent = false;  // announce the fresh wave below
      }
      if (wave_started && connected) {  // WaveState on start, on change and on a rejoin
        int32_t left = 0;
        for (const Fake& f : wave) left += f.alive ? 1 : 0;
        const uint8_t phase = left > 0 ? 1 : 2;
        if (!wave_state_sent || phase != sent_phase || left != sent_left || st.session != sent_session ||
            sent_waiting != (wave_waiting ? 1 : 0)) {
          wave_state_sent = true;
          sent_phase = phase;
          sent_left = left;
          sent_session = st.session;
          sent_waiting = wave_waiting ? 1 : 0;
          p::WaveState ws;
          ws.arena = "DLCA_BW";
          ws.wave = kWaveNumber;
          ws.phase = phase;
          ws.enemies_left = left;
          // Protocol 7: a fake "game's own" counter, as a real host in an arena sends it.
          ws.game_known = true;
          ws.game_active = left > 0 && !wave_waiting;
          ws.game_wave = wave_waiting ? 0 : kWaveNumber;
          ws.game_waves = wave_waiting ? 0 : 15;
          ws.game_left = wave_waiting ? 0 : left;
          net::SendGame(p::Encode(ws), true);
          std::printf("wave   sent wave %d phase %u left %d%s\n", ws.wave, ws.phase, ws.enemies_left,
                      wave_waiting ? " (our game's counter: not started, --wave-wait)" : "");
        }
      }
    }
    if (!enemies.empty() && now >= next_owned) {
      // Join mode, protocol 5: we own the enemies the host flags kEnemyTargetsClient. Walk each
      // toward our own position at 150 u/s (stop 150 units short) and report them at 20 Hz.
      namespace p = net::proto;
      next_owned = now + 50;
      const float dt = last_owned_tick ? static_cast<float>(now - last_owned_tick) / 1000.0f : 0.0f;
      last_owned_tick = now;
      p::OwnedStates o;
      o.time_ms = net::NowMs();
      for (auto& [id, x] : enemies) {
        if (!x.owned || !x.alive) continue;
        const float dx = my_loc[0] - x.own_loc[0], dy = my_loc[1] - x.own_loc[1];
        const float dist = std::sqrt(dx * dx + dy * dy);
        x.own_vel[0] = x.own_vel[1] = x.own_vel[2] = 0.0f;
        // Its height comes to ours at up to 300 u/s (0.9.0 kept the spawn height, so the host's
        // held pawn hung in the air when the enemy had spawned on another level of the map).
        // Only with --at: without it our position is the hub circle, no height for an arena.
        // 2026-12-14: --tour once centred is a real place too (it stands where the player does).
        if (has_at || centred) x.own_loc[2] += std::clamp(my_loc[2] - x.own_loc[2], -300.0f * dt, 300.0f * dt);
        if (dist > 1.0f) {
          x.own_yaw = static_cast<int32_t>(std::atan2(dy, dx) / 6.28318f * 65536.0f) & 0xFFFF;
          if (dist > 150.0f) {
            const float step = std::min(150.0f * dt, dist - 150.0f);
            x.own_loc[0] += dx / dist * step;
            x.own_loc[1] += dy / dist * step;
            x.own_vel[0] = dx / dist * 150.0f;
            x.own_vel[1] = dy / dist * 150.0f;
          }
        }
        p::OwnedEntry e;
        e.id = id;
        std::memcpy(e.loc, x.own_loc, sizeof(e.loc));
        e.yaw = x.own_yaw;
        std::memcpy(e.vel, x.own_vel, sizeof(e.vel));
        e.gait = fake_gait(dist > 150.0f);  // protocol 7: walking until it is 150 units from us
        if (x.riding) e.flags |= p::kEnemyRiding;  // 0.11.0: our copy rides with the host's
        // Its position stays in the floating section the host has it in (0.9.1 always said 0,
        // though The O.P.S. Zeal's enemies ride section 1).
        e.section = static_cast<int8_t>(std::clamp(x.section, -1, 127));
        o.enemies.push_back(e);
        if (o.enemies.size() == p::kMaxEnemiesPerPacket) {
          net::SendGame(p::Encode(o), false);
          o.enemies.clear();
        }
      }
      if (!o.enemies.empty()) net::SendGame(p::Encode(o), false);
    }
    if (mode == "join" && net::GetStatus().phase == net::Phase::Connected) {
      // Protocol 7: our fake game's own wave counter goes to the host (on a change, and to a new
      // host), as the real client sends it.
      namespace p = net::proto;
      int32_t left = 0;
      for (const auto& [id, x] : enemies) left += x.alive ? 1 : 0;
      const uint32_t session = net::GetStatus().session;
      if (left != game_left_sent || session != game_session_sent || sent_waiting != (wave_waiting ? 1 : 0)) {
        game_left_sent = left;
        game_session_sent = session;
        sent_waiting = wave_waiting ? 1 : 0;
        p::WaveState ws;
        ws.arena = "DLCA_Master_P";
        ws.game_known = true;
        ws.game_active = left > 0 && !wave_waiting;
        ws.game_wave = wave_waiting ? 0 : 1;
        ws.game_waves = wave_waiting ? 0 : 15;
        ws.game_left = wave_waiting ? 0 : left;
        net::SendGame(p::Encode(ws), true);
        if (wave_waiting) std::printf("wave   sent our game wave 0 of 0, not active (--wave-wait)\n");
        else std::printf("wave   sent our game wave 1 of 15, left %d\n", left);
      }
    }
    // 0.13.0 turrets (either mode): the other game's Turret messages, and our --turret.
    {
      namespace p = net::proto;
      const net::Status tst = net::GetStatus();
      const bool linked = tst.phase == net::Phase::Connected;
      static uint32_t turret_session = 0;
      static game::turrets::Track turret;
      static float turret_h = 1000.0f;
      static bool turret_firing = true;
      static ULONGLONG next_turret_hit = 0, turret_back_at = 0, next_turret_look = 0;
      if (linked && tst.session != turret_session) {
        turret_session = tst.session;
        turret.Resend();
      }
      for (const auto& m : net::TakeWorld()) {
        if (p::PeekType(m.data(), m.size()) != p::Type::Turret) continue;
        p::Turret t;
        if (!p::Decode(m.data(), m.size(), t)) continue;
        std::printf("turret the other game's %s: life %u, its side's damage %.0f, health %.0f of %.0f%s%s%s\n",
                    t.path.c_str(), t.life, t.damage, t.health, t.health_max,
                    (t.flags & p::kTurretDead) ? ", destroyed" : "", (t.flags & p::kTurretAlly) ? ", on its players' side" : "",
                    (t.flags & p::kTurretGone) ? ", not in that game (gone)" : "");
        if (t.path == turret_path) turret.OnRemote(t);
      }
      if (!turret_path.empty() && now >= next_turret_look) {
        next_turret_look = now + 200;
        if (turret_h <= 0.0f && turret_back_at && now >= turret_back_at) {
          turret_h = 1000.0f;  // the arena brings it back: a new instance
          turret_back_at = 0;
          if (turret_hit > 0) next_turret_hit = now + static_cast<ULONGLONG>(turret_hit) * 1000;
          turret_firing = true;
          std::printf("turret ours is back (a new instance)\n");
        }
        if (turret_hit > 0 && turret_h > 0.0f && now >= next_turret_hit) {
          if (next_turret_hit) {
            turret_h = std::max(turret_h - 250.0f, 0.0f);
            std::printf("turret our player hit ours: %.0f left%s\n", turret_h, turret_h <= 0.0f ? " (destroyed)" : "");
            if (turret_h <= 0.0f) turret_back_at = now + 10000;
          }
          next_turret_hit = now + static_cast<ULONGLONG>(turret_hit) * 1000;
        }
        game::turrets::Look l;
        l.there = true;
        l.health = turret_h;
        l.health_max = 1000.0f;
        l.dead = turret_h <= 0.0f;
        l.firing = turret_firing;
        const game::turrets::Act a = turret.Step(l, net::NowMs());
        if (a.write_health) {
          std::printf("turret the other player's damage: ours %.0f -> %.0f\n", turret_h, a.health);
          turret_h = a.health;
        }
        if (a.set_firing) {
          turret_firing = a.firing;
          std::printf("turret ours %s (%s)\n", a.firing ? "fires again" : "holds its fire", a.why);
        }
        if (a.send && linked) net::SendGame(p::Encode(turret.Message(turret_path)), true);
      }
    }
    // 0.13.0 --possess (join): our player possesses the first enemy that has been ours for
    // `possess` seconds, for 10 s (EnemyAct Possessed, then Released).
    if (mode == "join" && possess > 0 && !possess_done && net::GetStatus().phase == net::Phase::Connected) {
      namespace p = net::proto;
      if (!possessed_id) {
        for (auto& [id, x] : enemies) {
          if (!x.owned || !x.alive || !x.owned_since || now - x.owned_since < static_cast<ULONGLONG>(possess) * 1000)
            continue;
          p::EnemyAct act;
          act.kind = p::EnemyActKind::Possessed;
          act.id = id;
          act.time_ms = net::NowMs();
          net::SendGame(p::Encode(act), true);
          x.possessed = true;
          possessed_id = id;
          possess_end = now + 10000;
          std::printf("possess #%u possessed by our player (EnemyAct sent): ours whatever the host says, 10 s\n", id);
          break;
        }
      } else if (now >= possess_end) {
        p::EnemyAct act;
        act.kind = p::EnemyActKind::Released;
        act.id = possessed_id;
        act.time_ms = net::NowMs();
        net::SendGame(p::Encode(act), true);
        enemies[possessed_id].possessed = false;
        std::printf("possess #%u released (EnemyAct sent)\n", possessed_id);
        possess_done = true;
      }
    }
    if (mode == "join" && request_restart_after > 0 && !restart_requested &&
        net::GetStatus().phase == net::Phase::Connected &&
        now - start >= static_cast<ULONGLONG>(request_restart_after) * 1000) {
      namespace p = net::proto;
      restart_requested = true;
      net::SendGame(p::Encode(p::PlayerEvent{p::PlayerEventKind::RestartRequest, last_wave, "DLCA_Master_P"}),
                    true);
      enemies.clear();  // we restart too: the host's fresh wave follows
      std::printf("event  sent RestartRequest (wave %d); enemy table cleared\n", last_wave);
    }
    if (mode == "join" && die_after > 0 && net::GetStatus().phase == net::Phase::Connected) {
      namespace p = net::proto;
      if (death_phase == 0 && now - start >= static_cast<ULONGLONG>(die_after) * 1000) {
        death_phase = 1;
        respawn_at = now + 5000;
        net::SendGame(p::Encode(p::PlayerEvent{p::PlayerEventKind::Died, last_wave, "DLCA_Master_P"}), true);
        std::printf("event  sent Died (wave %d); Respawned in 5 s\n", last_wave);
      } else if (death_phase == 1 && now >= respawn_at) {
        death_phase = 2;
        net::SendGame(p::Encode(p::PlayerEvent{p::PlayerEventKind::Respawned, last_wave, "DLCA_Master_P"}),
                      true);
        std::printf("event  sent Respawned (wave %d)\n", last_wave);
      }
    }
    if (shoot > 0 && now >= next_hit && !wave_waiting) {
      next_hit = now + static_cast<ULONGLONG>(every_ms > 50 ? every_ms : 50);
      for (auto& [id, x] : enemies) {
        if (!x.alive) continue;
        net::proto::Hit h;
        h.seq = ++hit_seq;
        h.id = id;
        h.health_damage = shoot;
        h.flags = x.health > 0 && x.health <= shoot ? 1 : 0;
        // Remembered until the host answers it; while the link is down it is only remembered
        // (the real client holds its hits back then) and sent after the rejoin.
        hit_log.Sent({h.seq, h.id, h.health_damage, h.shield_damage, h.flags});
        const bool up = net::GetStatus().phase == net::Phase::Connected;
        if (up) net::SendGame(net::proto::Encode(h), true);
        if (up && repeat_every > 0 && h.seq % static_cast<uint32_t>(repeat_every) == 0) {
          net::SendGame(net::proto::Encode(h), true);
          std::printf("hit    #%u on #%u sent twice (--repeat-every)\n", h.seq, id);
        }
        ++hits_sent;
        std::printf("hit    #%u on #%u for %.0f (host showed %.0f)%s\n", h.seq, id, shoot, x.health,
                    up ? "" : " (link down: kept for the rejoin)");
        break;
      }
    }
    const float t = still ? 0.0f : static_cast<float>(now - start) / 1000.0f * 1.9f;
    net::proto::State s;
    s.has_pawn = true;
    s.map = "DLCA_Master_P";
    s.section = static_cast<int8_t>(player_section);
    if (player_section_same) {
      const net::Status st1 = net::GetStatus();
      if (st1.has_remote && st1.remote.has_pawn && st1.remote.section >= 0) {
        if (st1.remote.section != player_section)
          std::printf("player our player is in floating section %d now (the other player's)\n", st1.remote.section);
        player_section = st1.remote.section;
        s.section = st1.remote.section;
      }
    }
    s.time_ms = net::NowMs();
    s.loc[0] = cx + r * std::cos(t);
    s.loc[1] = cy + r * std::sin(t);
    s.loc[2] = cz;
    if (has_at) std::memcpy(s.loc, at, sizeof(s.loc));
    // Face along the circle: yaw = angle + 90 deg, in UE units.
    s.rot[1] = static_cast<int32_t>((t + 1.5708f) / 6.28318f * 65536.0f) & 0xFFFF;
    if (tour) {
      const net::Status st0 = net::GetStatus();
      if (st0.has_remote && st0.remote.has_pawn) {
        const float dx = st0.remote.loc[0] - tour_ref[0], dy = st0.remote.loc[1] - tour_ref[1],
                    dz = st0.remote.loc[2] - tour_ref[2];
        // 2026-12-14: joined in the hub, the tour stayed there when the player went to an arena.
        if (centred && dx * dx + dy * dy + dz * dz > 4000.0f * 4000.0f) {
          centred = false;
          std::printf("tour the other player moved far (another place): centring again\n");
        }
        if (!centred) {
          const float a = static_cast<float>(st0.remote.rot[1] & 0xFFFF) / 65536.0f * 6.28318f;
          std::memcpy(tour_ref, st0.remote.loc, sizeof(tour_ref));
          cx = st0.remote.loc[0] + 600.0f * std::cos(a);
          cy = st0.remote.loc[1] + 600.0f * std::sin(a);
          cz = st0.remote.loc[2];
          tour_turn = a + 1.5708f;  // the straight part runs to the player's right
          centred = true;
          std::printf("tour centred at (%.0f, %.0f, %.0f), walking across the other player's view\n", cx, cy, cz);
        }
      }
    }
    if (tour) {
      // 2 s stand, 3 s walk at 180 u/s, 1 s stand, 1.2 s run back at 450 u/s (to the start),
      // 1 s stand, then one 400-unit circle at 750 u/s (3.35 s). Yaw = look direction.
      // Local frame: +lx = across the other player's view (to their right), +ly = away from them;
      // the straight part is centred on the point in front, the circle lies beyond it.
      const float tt = std::fmod(static_cast<float>(now - start) / 1000.0f, 11.55f);
      float lx = -270.0f, ly = 0.0f;
      float yaw_local = 90.0f;  // degrees, in the local frame (0 = +lx)
      if (tt < 2.0f) {
      } else if (tt < 5.0f) {
        lx += 180.0f * (tt - 2.0f); yaw_local = 0.0f;
      } else if (tt < 6.0f) {
        lx += 540.0f; yaw_local = 0.0f;
      } else if (tt < 7.2f) {
        lx += 540.0f - 450.0f * (tt - 6.0f); yaw_local = 180.0f;
      } else if (tt < 8.2f) {
        yaw_local = 180.0f;
      } else {  // centre (-270, r): starts at the walk's start, counter-clockwise
        const float a = -1.5708f + (tt - 8.2f) * 750.0f / r;
        lx = -270.0f + r * std::cos(a); ly = r + r * std::sin(a);
        yaw_local = a * 57.2958f + 90.0f;
      }
      // Local +ly is the player's forward = tour_turn - 90 deg.
      const float ct = std::cos(tour_turn), st = std::sin(tour_turn);
      s.loc[0] = cx + lx * ct + ly * st;
      s.loc[1] = cy + lx * st - ly * ct;
      s.loc[2] = cz;
      const float yaw_deg = yaw_local + tour_turn * 57.2958f;
      // The local frame is mirrored (ly runs to the clockwise side of lx), so local turns flip.
      const float mirrored = tour_turn * 57.2958f * 2.0f - yaw_deg;
      s.rot[1] = static_cast<int32_t>(mirrored / 360.0f * 65536.0f) & 0xFFFF;
    }
    // 0.11.0 --rail: 3 s standing (PHYS_Walking), `rail` s on a skyline 250 units up (kMoveRail;
    // the physics a real skyline ride reads is not known yet, so 255 = not read), then 1 s falling
    // back down (kMoveAir, PHYS_Falling), again.
    // 0.14.0 --rail-drop: the values CL 29795's EPhysics has (2026-12-14, M37-M39: the enum list
    // read in game, and 16 seen on a hook; 17 itself was never seen, a hook drop read 2):
    // 16 PHYS_XTBar while riding, 17 PHYS_XTBarToGround for the first 0.5 s of the fall (the
    // drop: the watcher's stand-in plays the dismount clip), then 2.
    if (rail > 0) {
      namespace p = net::proto;
      const float cycle = 4.0f + static_cast<float>(rail);
      const float u = std::fmod(static_cast<float>(now - start) / 1000.0f, cycle);
      if (u < 3.0f) {
        s.physics = 1;
      } else if (u < 3.0f + static_cast<float>(rail)) {
        s.physics = rail_drop ? 16 : 255;
        s.move = p::kMoveRail;
        s.loc[2] += 250.0f;
        if (!rail_piece.empty()) {  // 0.13.0 --rail-piece: the spot on the rail
          s.rail = rail_piece.substr(0, p::kMaxStr);
          s.rail_dist = 1000.0f * (u - 3.0f);
          s.rail_speed = 1000.0f;
          s.rail_section = static_cast<int8_t>(s.section);
          s.rail_point[0] = s.loc[0];
          s.rail_point[1] = s.loc[1];
          s.rail_point[2] = s.loc[2] + 90.0f;
        }
      } else {
        s.physics = rail_drop && u < 3.5f + static_cast<float>(rail) ? 17 : 2;
        s.move = p::kMoveAir;
        s.loc[2] += 250.0f * (cycle - u);
      }
    }
    {  // 0.11.0: the other player's move changes (skyline, air, ground)
      const net::Status sm = net::GetStatus();
      const int now_move = sm.has_remote && sm.remote.has_pawn ? sm.remote.move : -1;
      static unsigned air_physics = 255;  // 0.14.0: the physics value last printed in the air
      if (now_move != remote_move && now_move >= 0) {
        namespace p = net::proto;
        const char* what = (now_move & p::kMoveRail)   ? "rides a skyline"
                           : (now_move & p::kMoveHook) ? "hangs from a hook"
                           : (now_move & p::kMoveAir)  ? "is in the air"
                                                       : "is on the ground";
        std::printf("move   the other player %s%s (physics %u)\n", what,
                    (now_move & p::kMoveCrouched) ? ", crouched" : "", static_cast<unsigned>(sm.remote.physics));
        air_physics = sm.remote.physics;
      } else if (now_move >= 0 && (now_move & net::proto::kMoveAir) && sm.remote.physics != air_physics) {
        // 0.14.0: still in the air with another physics value (the drop, 17 PHYS_XTBarToGround,
        // turning into a plain fall, 2).
        air_physics = sm.remote.physics;
        std::printf("move   the other player is still in the air (physics %u)\n", air_physics);
      }
      remote_move = now_move;
      // 0.13.0: the other player's spot on a skyline (protocol 11), when the piece changes and
      // once a second while on it.
      static std::string remote_rail;
      static ULONGLONG next_rail_print = 0;
      const std::string rail_now = sm.has_remote && sm.remote.has_pawn ? sm.remote.rail : std::string();
      if (rail_now != remote_rail || (!rail_now.empty() && now >= next_rail_print)) {
        if (!rail_now.empty())
          std::printf("rail   the other player rides %s at %.0f (speed %.0f, section %d), %.0f units under the rail\n",
                      rail_now.c_str(), sm.remote.rail_dist, sm.remote.rail_speed, sm.remote.rail_section,
                      sm.remote.rail_point[2] - sm.remote.loc[2]);
        else
          std::printf("rail   the other player is off the rail piece\n");
        remote_rail = rail_now;
        next_rail_print = now + 1000;
      }
    }
    s.health = s.health_max = 1600.0f;
    if (death_phase == 1) s.health = 0.0f;  // --die-after: dead until Respawned
    std::memcpy(my_loc, s.loc, sizeof(my_loc));
    // Protocol 8: where our fake player is decides what its State says (a player in the main
    // menu or on a loading screen has no body).
    side.Tick(now, start, connected_since != 0, fresh_session, s.loc, s.rot[1]);
    if (side.own().kind == net::proto::PlaceKind::Menu) s.map = game::lobby::kMenuMap;
    if (side.own().kind == net::proto::PlaceKind::Menu || side.own().kind == net::proto::PlaceKind::Loading)
      s.has_pawn = false;
    net::SetLocalState(s);

    if (now >= next_print) {
      next_print += 1000;
      const net::Status st = net::GetStatus();
      std::printf("[%5.1fs] %-10s %s | ping %u ms | sent %u recv %u",
                  static_cast<double>(now - start) / 1000.0, net::PhaseName(st.phase),
                  st.detail.c_str(), st.ping_ms, st.sent, st.received);
      if (st.has_remote)
        std::printf(" | remote %s pos (%.0f, %.0f, %.0f) section %d yaw %.0f hp %.0f/%.0f age %u ms",
                    st.remote.map.c_str(), st.remote.loc[0], st.remote.loc[1], st.remote.loc[2],
                    static_cast<int>(st.remote.section), (st.remote.rot[1] & 0xFFFF) * 360.0 / 65536.0,
                    st.remote.health, st.remote.health_max, st.remote_age_ms);
      if (shoot > 0 || !enemies.empty()) {
        size_t owned = 0;
        for (const auto& [id, x] : enemies) owned += x.owned ? 1 : 0;
        std::printf(" | enemies %zu (owned %zu), deaths %u, hits sent %u", enemies.size(), owned, deaths,
                    hits_sent);
      }
      if (!wave.empty()) {
        size_t driven = 0;
        for (const Fake& f : wave) driven += f.client_driven ? 1 : 0;
        std::printf(" | client-driven %zu, ignored owned %u", driven, owned_ignored);
      }
      if (drop_after > 0 || repeat_every > 0 || sessions > 1)
        std::printf(" | sessions %u (resumed %u), hits resent %u repeated %u, roster deaths %u, unanswered %zu",
                    sessions, resumes, hits_resent, hits_repeated, roster_died, hit_log.Size());
      std::printf("\n");
      std::fflush(stdout);
      // A join that ENDS in Error exits 3 (one that was in Error and came back, e.g. --away, 0).
      exit_code = st.phase == net::Phase::Error && mode == "join" ? 3 : 0;
    }
    if (seconds && now - start >= static_cast<ULONGLONG>(seconds) * 1000) break;
    Sleep(10);
  }
  side.PrintTotals();
  std::fflush(stdout);
  net::Shutdown();
  return exit_code;
}
