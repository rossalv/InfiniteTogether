#include "ui/overlay.h"

#include <imgui.h>
#include <windows.h>

#include <cstdio>
#include <cmath>
#include <string>
#include <vector>

#include "core/copy.h"
#include "core/log.h"
#include "core/paths.h"
#include "core/version.h"
#include "game/call.h"
#include "game/combat.h"
#include "game/game_thread.h"
#include "game/gate.h"
#include "game/liz.h"
#include "game/turrets.h"
#include "game/player.h"
#include "game/puppet.h"
#include "game/side.h"
#include "game/steer.h"
#include "net/net.h"

namespace it::ui {
namespace {

// " (copy 2 on this PC)" for a second copy of the game on one PC (core/copy.h), "" for the usual
// single copy. A tester with two windows can tell them apart by it. Constant for the process.
const std::string& CopyTag() {
  static const std::string tag = [] {
    const int c = core::copy::Index();
    if (c == 1) return std::string{};
    if (c > 1) return " (copy " + std::to_string(c) + " on this PC)";
    return std::string{" (an extra copy on this PC)"};
  }();
  return tag;
}
Status g_status;
std::atomic<bool> g_visible{false};
bool g_autoscroll = true;

ImVec4 LevelColor(core::log::Level l) {
  switch (l) {
    case core::log::Level::Debug: return {0.6f, 0.6f, 0.6f, 1.f};
    case core::log::Level::Info: return {0.9f, 0.9f, 0.9f, 1.f};
    case core::log::Level::Warn: return {1.f, 0.8f, 0.3f, 1.f};
    case core::log::Level::Error: return {1.f, 0.35f, 0.35f, 1.f};
  }
  return {1, 1, 1, 1};
}

void DrawHashLine() {
  if (!g_status.hash_done) {
    ImGui::TextUnformatted("Exe hash: checking...");
  } else if (g_status.hash_ok) {
    ImGui::TextColored({0.4f, 1.f, 0.4f, 1.f}, "Exe hash OK (%s)", core::kExpectedBuildDesc);
  } else {
    ImGui::TextColored({1.f, 0.35f, 0.35f, 1.f}, "Exe hash MISMATCH: game was patched?");
    ImGui::TextWrapped("Expected %s", core::kExpectedExeSha256);
    ImGui::TextWrapped("Got      %s",
                       g_status.exe_hash.empty() ? "(unreadable)" : g_status.exe_hash.c_str());
  }
}

// Always-on, tiny corner badge (only shown when something needs attention or briefly at start).
void DrawBadge() {
  const bool mismatch = g_status.hash_done && !g_status.hash_ok;
  const bool startup = ImGui::GetTime() < 10.0;
  // The lobby's news is for a player who has the overlay closed: where the other player went,
  // and what following the host is doing. Each line shows for a while after it changed.
  const game::side::Status side = game::side::GetStatus();
  const ULONGLONG tick = GetTickCount64();
  const bool notice = side.connected && !side.notice.empty() && tick - side.notice_tick < 15000;
  const bool follow = side.connected && !side.follow.empty() && tick - side.follow_tick < 15000;
  // 0.11.0: what the other player's Elizabeth threw (8 s).
  const game::liz::Status liz = game::liz::GetStatus();
  const bool liz_news = side.connected && !liz.other_line.empty() && tick - liz.other_tick < 8000;
  // 0.12.0: Play (while the game is on its way, and 15 s after), and the armory ready-up.
  const bool play_news = !side.play.empty() && (side.walking || tick - side.play_tick < 15000);
  const char* armory_hint = side.armory == 1 ? "Ready for the next wave. Waiting for the other player to use their "
                                               "armory door (use yours again to start without them)"
                            : side.armory == 2 ? "The other player is ready for the next wave: use the armory door"
                            : side.armory == 3 ? "Both players are ready: the next wave starts"
                                               : "";
  // Waves start per player: say when one of the two is waiting for the other.
  // Only while both are in an arena, and only once it has lasted (a wave ends on both PCs within
  // a moment of each other).
  // "Runs" as the wave gate means it (game/gate.h): the counter says active WITH enemies left. At
  // "Prepare for battle" the game already says "wave 1, active, 0 left" (two-PC run, 2026-12-12).
  // The wave numbers are shown because the two counters are each game's own.
  char wave_hint[160] = "";
  {
    static int held = 0;          // 1 = their wave runs and ours does not, 2 = the other way round
    static ULONGLONG since = 0;
    static int own_ran = 0, other_ran = 0;  // the last wave number seen running here / there
    int now_state = 0;
    game::arena::GameWave own, other;
    bool both = false;
    if (side.connected && side.own_kind == net::proto::PlaceKind::Arena &&
        side.other_kind == net::proto::PlaceKind::Arena) {
      const auto cs = game::combat::GetStatus();
      if (cs.role != "off" && cs.game.known && cs.other_game.known) {
        both = true;
        own = cs.game;
        other = cs.other_game;
        const bool we_run = game::gate::Running(true, own.active, own.left);
        const bool they_run = game::gate::Running(true, other.active, other.left);
        // A wave number that goes down is a restart: what ran before does not count any more.
        if (own.wave < own_ran) own_ran = 0;
        if (other.wave < other_ran) other_ran = 0;
        if (we_run) own_ran = own.wave;
        if (they_run) other_ran = other.wave;
        if (we_run != they_run) now_state = they_run ? 1 : 2;
      }
    }
    if (!both) own_ran = other_ran = 0;
    if (now_state != held) {
      held = now_state;
      since = tick;
    }
    // A wave that ran here already and is over ("not active", game/gate.h) is not one to start:
    // the two games are apart (one counts an enemy the other does not), and the line says so
    // instead of "start it". After a restart the box says "active, 0 left" again: start it.
    if (held == 1 && tick - since >= 1500 && own_ran >= other.wave && !own.active)
      std::snprintf(wave_hint, sizeof(wave_hint),
                    "Your wave %d is over. The other player's wave %d still has %d left", own_ran, other.wave,
                    other.left);
    else if (held == 1 && tick - since >= 1500)
      std::snprintf(wave_hint, sizeof(wave_hint),
                    "The other player's wave %d is running (%d left) and yours is not: start it (Enter on the "
                    "box, or F at the armory door)", other.wave, other.left);
    else if (held == 2 && tick - since >= 1500 && other_ran >= own.wave && !other.active)
      std::snprintf(wave_hint, sizeof(wave_hint),
                    "The other player's wave %d is over. Your wave %d still has %d left", other_ran, own.wave,
                    own.left);
    else if (held == 2 && tick - since >= 1500)
      std::snprintf(wave_hint, sizeof(wave_hint),
                    "Your wave %d is running. The other player's is not: they have to start it", own.wave);
  }
  // 0.11.0: the link. While it is down, say what happens with it; for a moment after it came
  // back, say that the session went on.
  char link_hint[200] = "";
  bool link_bad = false;
  {
    static uint32_t seen_session = 0;
    static ULONGLONG back_tick = 0;
    const net::Status ns = net::GetStatus();
    if (ns.phase == net::Phase::Connected && ns.session != seen_session) {
      seen_session = ns.session;
      back_tick = ns.resumed ? tick : 0;
    }
    if (ns.phase != net::Phase::Connected && ns.down_ms > 0) {
      link_bad = true;
      if (ns.hosting)
        std::snprintf(link_hint, sizeof(link_hint),
                      "The other player's link dropped (%u s ago). Waiting for them; your fight goes on",
                      ns.down_ms / 1000);
      else if (ns.reconnecting)
        std::snprintf(link_hint, sizeof(link_hint), "Link lost. Connecting again (try %d, %u s left)...",
                      ns.retry + 1, ns.retry_left_ms / 1000);
      else
        std::snprintf(link_hint, sizeof(link_hint),
                      "Link lost. Press F8 and Rejoin (Net tab) to go on where you were");
    } else if (back_tick && tick - back_tick < 8000) {
      std::snprintf(link_hint, sizeof(link_hint), "Connected again: the session continues");
    }
  }
  if (!mismatch && !startup && !notice && !follow && !wave_hint[0] && !link_hint[0] && !liz_news && !play_news &&
      !armory_hint[0])
    return;
  ImGui::SetNextWindowPos({10, 10});
  ImGui::SetNextWindowBgAlpha(0.6f);
  ImGui::Begin("##it_badge", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                   ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav);
  if (mismatch)
    ImGui::TextColored({1.f, 0.35f, 0.35f, 1.f}, "InfiniteTogether: exe hash mismatch (F8)");
  else if (startup)
    ImGui::Text("InfiniteTogether loaded%s - F8 for overlay", CopyTag().c_str());
  if (notice) ImGui::TextColored({1.f, 0.8f, 0.3f, 1.f}, "Co-op: %s", side.notice.c_str());
  if (follow) ImGui::Text("Co-op: %s", side.follow.c_str());
  if (play_news) ImGui::Text("Co-op: %s", side.play.c_str());
  if (armory_hint[0]) ImGui::TextColored({0.4f, 1.f, 0.4f, 1.f}, "Co-op: %s", armory_hint);
  if (wave_hint[0]) ImGui::TextColored({1.f, 0.8f, 0.3f, 1.f}, "Co-op: %s", wave_hint);
  if (liz_news) ImGui::Text("Co-op: %s", liz.other_line.c_str());
  if (link_hint[0])
    ImGui::TextColored(link_bad ? ImVec4{1.f, 0.8f, 0.3f, 1.f} : ImVec4{0.4f, 1.f, 0.4f, 1.f}, "Co-op: %s", link_hint);
  ImGui::End();
}

float ToDegrees(int ue_rot) { return static_cast<float>(ue_rot & 0xFFFF) * (360.0f / 65536.0f); }

std::string Trimmed(const char* s) {
  std::string t(s);
  const auto b = t.find_first_not_of(" \t\r\n");
  if (b == std::string::npos) return {};
  return t.substr(b, t.find_last_not_of(" \t\r\n") - b + 1);
}

// 0.10.0: the players themselves. Where each one is (the lobby), what each one holds and
// does, and the money.
void DrawSideSection() {
  namespace side = game::side;
  namespace proto = net::proto;
  const side::Status st = side::GetStatus();
  const ImVec4 yellow{1.f, 0.8f, 0.3f, 1.f};
  const ULONGLONG tick = GetTickCount64();

  // Lobby.
  ImGui::Text("You: %s", st.own_place.empty() ? "?" : st.own_place.c_str());
  if (st.connected) {
    ImGui::SameLine();
    ImGui::Text(" |  Other player (%s): %s", st.hosting ? "joined you" : "the host",
                st.other_place.empty() ? "not told yet" : st.other_place.c_str());
  }
  if (!st.notice.empty() && tick - st.notice_tick < 60000) ImGui::TextColored(yellow, "  %s", st.notice.c_str());
  if (!st.follow.empty() && tick - st.follow_tick < 60000) ImGui::TextWrapped("  %s", st.follow.c_str());
  bool follow = side::Follow();
  if (ImGui::Checkbox("When I join: go where the host goes (take the painting the host took)", &follow))
    side::SetFollow(follow);
  bool lock = side::LockPaintings();
  if (ImGui::Checkbox("When I join: my own arena paintings only ask the host to go there", &lock))
    side::SetLockPaintings(lock);
  bool wave_ready = side::WaveReady();
  if (ImGui::Checkbox("Armory: the next wave starts once both players have used the armory door", &wave_ready))
    side::SetWaveReady(wave_ready);
  if (!st.play.empty() && tick - st.play_tick < 60000) ImGui::TextWrapped("  Play: %s", st.play.c_str());
  ImGui::TextDisabled("  Arena paintings this PC knows: %s", st.paintings_known ? st.paintings.c_str()
                                                                              : "none yet (learned when the host "
                                                                                "first takes one)");

  // What each player holds and does.
  bool show = side::ShowActions();
  if (ImGui::Checkbox("Show what the other player holds and does (gun in hand, moves)", &show))
    side::SetShowActions(show);
  if (!st.sampling) {
    ImGui::TextDisabled("  Your weapons: not read (no body right now)");
  } else {
    ImGui::Text("  You hold: %s%s%s  |  sent %u shots, %u other actions", st.own[0].empty() ? "nothing" : st.own[0].c_str(),
                st.own[1].empty() ? "" : " + ", st.own[1].c_str(), st.sent_fires, st.sent_other);
  }
  if (st.connected) {
    const auto ps = game::puppet::GetStatus();
    ImGui::Text("  Other player holds: %s%s%s%s%s  |  %u actions received",
                st.other[0].empty() ? "nothing told" : st.other[0].c_str(), st.other[1].empty() ? "" : " + ",
                st.other[1].c_str(), st.other_doing.empty() ? "" : "  |  now: ", st.other_doing.c_str(),
                st.recv_actions);
    if (!ps.gear.empty()) ImGui::TextDisabled("  On the stand-in: %s", ps.gear.c_str());
    if (!ps.rail.empty())
      ImGui::TextDisabled("  Skyline: %s  |  frames exact %u, smoothed %u", ps.rail.c_str(), ps.rail_exact_frames,
                          ps.rail_smoothed_frames);
    if (!ps.ride.empty()) ImGui::TextDisabled("  Skyline clip: %s", ps.ride.c_str());
  }

  // Money.
  int mode = side::MoneyMode();
  ImGui::TextUnformatted("Silver Eagles:");
  ImGui::SameLine();
  bool changed = ImGui::RadioButton("shared income (what one earns, both get)", &mode, proto::kMoneySharedIncome);
  ImGui::SameLine();
  changed |= ImGui::RadioButton("separate", &mode, proto::kMoneySeparate);
  if (changed) side::SetMoneyMode(static_cast<uint8_t>(mode));
  if (st.mode_from_host)
    ImGui::TextColored(yellow, "  The host's setting rules while you are joined: %s",
                       st.mode == proto::kMoneySharedIncome ? "shared income" : "separate");
  if (!st.wallet_known) {
    ImGui::TextDisabled("  Your wallet: not read yet");
  } else {
    char other[48] = "";
    if (st.connected && st.other_wallet >= 0) std::snprintf(other, sizeof(other), "  |  other player: %d", st.other_wallet);
    ImGui::Text("  Your wallet: %d%s", st.wallet, other);
    if (st.connected && st.mode == proto::kMoneySharedIncome) {
      ImGui::Text("  Since you connected: you earned %lld, got %lld from the other player's income (%lld counted once: "
                  "both games paid it)",
                  static_cast<long long>(st.own_gained), static_cast<long long>(st.mirrored),
                  static_cast<long long>(st.matched));
      if (st.refused)
        ImGui::TextColored(yellow, "  %lld reported by the other PC was not added (over the limits)",
                           static_cast<long long>(st.refused));
      if (st.last_added && st.last_added_age_ms < 20000)
        ImGui::TextColored({0.4f, 1.f, 0.4f, 1.f}, "  +%d from the other player's income (the game's own counter "
                           "shows it at its next change)", st.last_added);
    }
  }
  if (!st.last.empty()) ImGui::TextWrapped("  %s", st.last.c_str());

  // 0.11.0: Elizabeth. Each game has its own; what each one throws is told to the other PC.
  const game::liz::Status lz = game::liz::GetStatus();
  ImGui::Text("Elizabeth");
  if (!lz.readable) {
    ImGui::TextDisabled("  Her throws cannot be read in this game version (see the log)");
  } else {
    char dist[48] = "";
    if (lz.own_there && lz.own_dist >= 0.f) std::snprintf(dist, sizeof(dist), ", %.0f units from you", lz.own_dist);
    ImGui::Text("  Yours: %s%s%s  |  throws offered %u, caught %u, missed %u", lz.own_there ? "here" : "not here",
                lz.own_busy ? ", throwing" : "", dist, lz.own_throws[1], lz.own_throws[2], lz.own_throws[3]);
    if (!lz.own_line.empty() && tick - lz.own_tick < 20000) ImGui::Text("  %s", lz.own_line.c_str());
  }
  if (st.connected) {
    if (!lz.other_known)
      ImGui::TextDisabled("  The other player's: not told yet (a mod before 0.11.0 does not tell)");
    else
      ImGui::Text("  The other player's: %s%s  |  throws offered %u, caught %u, missed %u",
                  lz.other_there ? "with them" : "not there", lz.other_busy ? ", throwing" : "", lz.other_throws[1],
                  lz.other_throws[2], lz.other_throws[3]);
    if (!lz.other_line.empty() && tick - lz.other_tick < 20000) ImGui::Text("  %s", lz.other_line.c_str());
  }

  // 0.13.0: the placed turrets and gun balloons, kept in step with the other game.
  const game::turrets::Status tu = game::turrets::GetStatus();
  if (tu.readable && (tu.ours || tu.other_known)) {
    ImGui::Text("Turrets and gun balloons");
    ImGui::Text("  Here: %d (%d destroyed, %d on your side, %d holding fire)  |  other game: %d told (%d destroyed, "
                "%d on their side)",
                tu.ours, tu.dead, tu.ally, tu.silenced, tu.other_known, tu.other_dead, tu.other_ally);
    if (!tu.last.empty()) ImGui::TextWrapped("  %s", tu.last.c_str());
  }
}

void DrawPlayerTab() {
  const game::PlayerSnapshot s = game::GetSnapshot();
  ImGui::TextColored(s.ue_ready ? ImVec4{0.4f, 1.f, 0.4f, 1.f} : ImVec4{1.f, 0.8f, 0.3f, 1.f},
                     "UE: %s", s.ue_status.c_str());
  if (!s.ue_ready) return;

  bool tap = game::TapUse();
  if (ImGui::Checkbox("Tap F for pickups (CitC hub)", &tap)) {
    game::SetTapUse(tap);
    if (!WritePrivateProfileStringW(L"Input", L"TapUse", tap ? L"1" : L"0",
                                    core::paths::IniPath().c_str()))
      LOG_WARN("Input: could not save TapUse");
  }
  ImGui::Text("Map:   %s", s.has_pc ? s.map.c_str() : "(no player controller)");
  if (s.has_pc) ImGui::TextWrapped("PC:    %s", s.pc_name.c_str());
  if (!s.has_pawn) {
    ImGui::TextUnformatted("Pawn:  (none - in a menu or loading?)");
  } else {
    ImGui::TextWrapped("Pawn:  %s", s.pawn_name.c_str());
    ImGui::TextWrapped("Class: %s", s.pawn_class_chain.c_str());
    ImGui::Text("Base:  %s   floating section %d", s.base.empty() ? "(world)" : s.base.c_str(),
                s.floating_section);
    ImGui::Text("Position: X %10.1f  Y %10.1f  Z %10.1f", s.location[0], s.location[1],
                s.location[2]);
    ImGui::Text("Rotation: Pitch %6.1f  Yaw %6.1f  Roll %6.1f  (raw %d %d %d)",
                ToDegrees(s.rotation[0]), ToDegrees(s.rotation[1]), ToDegrees(s.rotation[2]),
                s.rotation[0], s.rotation[1], s.rotation[2]);
    if (s.stats.empty()) ImGui::TextUnformatted("Health: (no health-like properties on pawn)");
    if (!s.stats.empty() && ImGui::BeginTable("##stats", 2, ImGuiTableFlags_BordersInnerV)) {
      for (const auto& [name, value] : s.stats) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(name.c_str());
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(value.c_str());
      }
      ImGui::EndTable();
    }
  }

  ImGui::Separator();
  const game::gt::Stats g = game::gt::GetStats();
  ImGui::TextColored(g.installed ? ImVec4{0.4f, 1.f, 0.4f, 1.f} : ImVec4{1.f, 0.8f, 0.3f, 1.f},
                     "Game-thread hook: %s", g.status.empty() ? "waiting for UE" : g.status.c_str());
  if (g.installed) {
    ImGui::Text("ProcessEvent: slot %d @%p  thread %u  %u calls/s  tasks %llu  foreign %llu",
                g.vtable_slot, reinterpret_cast<void*>(g.process_event), g.game_thread_id,
                g.calls_per_sec, static_cast<unsigned long long>(g.tasks_run),
                static_cast<unsigned long long>(g.foreign_calls));
    if (ImGui::Button("Test game-thread task")) {
      // Read-only: proves queued work runs on the game thread.
      game::gt::Post([] {
        LOG_INFO("Game-thread task ran: on game thread=%d, thread %lu",
                 game::gt::IsGameThread() ? 1 : 0, GetCurrentThreadId());
      });
    }
    ImGui::SameLine();
    if (ImGui::Button("Test script call") && s.pc) {
      // Read-only queries on the controller via unnumbered natives (the kind Actor.Spawn is).
      // Numbered natives are NOT callable this way (they read params from the bytecode
      // stream); call::Invoke refuses them. Also logs Actor.Spawn's reflected signature.
      const uintptr_t pc = s.pc;
      game::gt::Post([pc] {
        namespace call = game::call;
        call::Describe("Engine.Actor.Spawn");
        uint32_t r1 = 7, r2 = 7, r3 = 7;
        bool ok1 = false, ok2 = false, ok3 = false;
        if (const call::Function* f = call::Describe("Engine.PlayerController.IsLocalPlayerController")) {
          call::Params p(*f);
          ok1 = call::Invoke(pc, p) && p.Get("ReturnValue", r1);
        }
        if (const call::Function* f = call::Describe("Engine.Actor.IsBasedOn")) {
          call::Params p(*f);
          ok2 = p.Set("TestActor", pc) && call::Invoke(pc, p) && p.Get("ReturnValue", r2);
          call::Params q(*f);  // TestActor = None
          ok3 = call::Invoke(pc, q) && q.Get("ReturnValue", r3);
        }
        // Numbered natives (Core.Object.Abs = native(186), Actor.Destroy = 279) must be
        // detected from the UFunction header and refused by Invoke.
        for (const char* path : {"Core.Object.Abs", "Engine.Actor.Destroy"}) {
          const call::Function* f = call::Describe(path);
          LOG_INFO("Numbered-native check: %s native_index=%d (expect >0, calls refused)", path,
                   f ? f->native_index : -2);
        }
        LOG_INFO("Script calls on the controller: IsLocalPlayerController ok=%d ret=%u (expect 1), "
                 "IsBasedOn(self) ok=%d ret=%u (expect 1), IsBasedOn(None) ok=%d ret=%u (expect 0)",
                 ok1, r1 & 1, ok2, r2 & 1, ok3, r3 & 1);
      });
    }
  }

  ImGui::Separator();
  {
    // Phase 5: co-op combat.
    const auto cs = game::combat::GetStatus();
    if (cs.role == "host")
      ImGui::Text("Combat (host): %d enemies alive | sent %u spawns, %u deaths | client hits %u applied, "
                  "%u refused, %u kills", cs.alive, cs.spawns_sent, cs.deaths_sent, cs.hits_applied,
                  cs.hits_refused, cs.kills_by_client);
    else if (cs.role == "client")
      ImGui::Text("Combat (client): host enemies %d alive, %u paired | local %d | hits sent %u | "
                  "deaths %u (%u ours) | shots blocked %u", cs.alive, cs.spawns_sent, cs.tracked,
                  cs.hits_applied, cs.deaths_sent, cs.kills_by_client, cs.fire_blocked);
    else
      ImGui::TextUnformatted("Combat: off (not connected)");
    // 0.11.0: a dropped link (game/resume.h).
    if (cs.role == "host" && cs.link_waiting)
      ImGui::TextColored(ImVec4(1.f, 0.8f, 0.2f, 1.f),
                         "  Link down: your enemies keep their numbers for the other player for %u s more",
                         cs.keep_left_ms / 1000);
    if (cs.role == "client" && cs.link_waiting)
      ImGui::TextColored(ImVec4(1.f, 0.8f, 0.2f, 1.f),
                         "  Link down: the host's enemies stand still here for up to %u s more; your hits are kept "
                         "for the host (%u so far)", cs.keep_left_ms / 1000, cs.hits_owed);
    if (cs.role == "host" && cs.resumes > 0)
      ImGui::TextDisabled("  Link picked up again %u time(s) | hits that came twice: %u", cs.resumes, cs.hits_repeated);
    if (cs.role == "client" && cs.resumes > 0)
      ImGui::TextDisabled("  Link picked up again %u time(s) | hits sent again: %u | enemies that died meanwhile: %u",
                          cs.resumes, cs.hits_resent, cs.roster_died);
    if (cs.role == "client" && cs.wave > 0)
      ImGui::Text("  Host's wave %d: %s, %d enemies left", cs.wave,
                  cs.wave_phase == 1 ? "fighting" : cs.wave_phase == 2 ? "cleared" : "-", cs.wave_left);
    // The game's own wave counter on both PCs (protocol 7).
    if (cs.role != "off" && (cs.game.known || cs.other_game.known)) {
      char here[64] = "not in an arena", there[64] = "not in an arena";
      if (cs.game.known)
        std::snprintf(here, sizeof(here), "wave %d of %d%s, %d left", cs.game.wave, cs.game.waves,
                      cs.game.active ? "" : " (not started)", cs.game.left);
      if (cs.other_game.known)
        std::snprintf(there, sizeof(there), "wave %d of %d%s, %d left", cs.other_game.wave, cs.other_game.waves,
                      cs.other_game.active ? "" : " (not started)", cs.other_game.left);
      const bool differ = cs.game.known && cs.other_game.known && cs.game.wave != cs.other_game.wave;
      const ImVec4 col = differ ? ImVec4(1.f, 0.8f, 0.2f, 1.f) : ImGui::GetStyleColorVec4(ImGuiCol_Text);
      ImGui::TextColored(col, "  Game's wave here: %s | other PC: %s", here, there);
    }
    // 0.9.3, the wave gate: what waits until this game's own wave runs.
    if (cs.role != "off" && cs.game.known) {
      const ImVec4 wait_col(1.f, 0.8f, 0.2f, 1.f);
      if (cs.role == "host" && cs.waiting > 0)
        ImGui::TextColored(wait_col, "  %d hits of the other player wait until your wave runs", cs.waiting);
      if (cs.role == "client" && cs.waiting > 0)
        ImGui::TextColored(wait_col, "  %d enemies the host killed fall here once your wave runs", cs.waiting);
      if (cs.role == "host" && cs.handover_wait == 1)
        ImGui::TextUnformatted("  Enemies stay with you until your wave runs (start it, or unpause)");
      if (cs.role == "host" && cs.handover_wait == 2)
        ImGui::TextUnformatted("  Enemies stay with you until the other player has started the wave");
      if (cs.gate_valve)
        ImGui::TextUnformatted("  The game's wave counter is not used here (it showed no wave during a fight)");
    }
    if (cs.role != "off" && cs.dmg_hits > 0) {
      ImGui::Text("  Hits on you: %u (%u from enemies fighting you, %u melee)", cs.dmg_hits, cs.dmg_ours, cs.dmg_melee);
      if (cs.dmg_held > 0) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.f, 0.4f, 0.3f, 1.f), "%u from held copies (a bug: see the log)", cs.dmg_held);
      }
    }
    if (!cs.notice.empty() && GetTickCount64() - cs.notice_ms < 20000)
      ImGui::TextColored(ImVec4(1.f, 0.8f, 0.2f, 1.f), "  %s", cs.notice.c_str());
    if (!cs.last.empty()) ImGui::TextWrapped("  %s", cs.last.c_str());
    // How the other PC's enemies are held on this screen (Phase 6; 1 and 2 are experiments).
    // Mode 1 (frozen + velocity) is no longer offered: a pawn's legs do not follow its Velocity
    // (the notes cited in game/steer.h); an ini that still says 1 keeps working.
    int mode = game::combat::CopyMode();
    ImGui::TextUnformatted("Other PC's enemies here:");
    ImGui::SameLine();
    bool changed = ImGui::RadioButton("frozen (slide)", &mode, 0);
    ImGui::SameLine();
    changed |= ImGui::RadioButton("walking (experimental)", &mode, 2);
    if (changed) game::combat::SetCopyMode(mode);
    if (mode == 2) {
      const auto st = game::steer::GetStats();
      if (!st.resolved)
        ImGui::TextDisabled("  walking copies: waiting for the game's movement fields");
      else
        ImGui::TextDisabled("  walking copies: %d (%d standing, %u with the other PC's gait) | starts %u, stops %u | "
                            "turn actions blocked %d",
                            st.steered, st.idle, st.with_gait, st.starts, st.stops, st.turn_actions);
    }
    // Restarts in sync (Phase 6): one button restarts the arena here and on the other PC.
    if (ImGui::Button("Restart the arena on both PCs")) game::combat::RequestRestartBoth();
    ImGui::SameLine();
    ImGui::TextDisabled("(\"Restart room from wave 1\" here and there)");
    bool ar = game::combat::AutoRestart();
    if (ImGui::Checkbox("Restart here when the other player presses it", &ar)) game::combat::SetAutoRestart(ar);
    bool fr = game::combat::FollowRestarts();
    if (ImGui::Checkbox("Experimental: also restart when the other player's arena restarts by itself", &fr))
      game::combat::SetFollowRestarts(fr);
  }

  ImGui::Separator();
  DrawSideSection();

  ImGui::Separator();
  {
    // Phase 4: the other player's puppet, and a test puppet in front of the player.
    static game::puppet::SpawnSpec spec;
    static char mesh_buf[160] = "DLCA_Toasty.DLCA_MaleBody_Toasty";
    static char head_buf[160] = "DLCA_Toasty.DLCA_MaleHead_Toasty";
    const auto ps = game::puppet::GetStatus();
    bool follow = game::puppet::FollowNet();
    if (ImGui::Checkbox("Show the other player (while connected)", &follow)) {
      game::puppet::SetFollowNet(follow);
      if (!WritePrivateProfileStringW(L"Puppet", L"ShowOtherPlayer", follow ? L"1" : L"0",
                                      core::paths::IniPath().c_str()))
        LOG_WARN("Puppet: could not save ShowOtherPlayer");
    }
    ImGui::TextUnformatted("Test puppet (animated mesh body + head, no AI):");
    ImGui::SetNextItemWidth(420);
    ImGui::InputText("Body mesh", mesh_buf, sizeof(mesh_buf));
    ImGui::SetNextItemWidth(420);
    ImGui::InputText("Head mesh (optional)", head_buf, sizeof(head_buf));
    ImGui::BeginDisabled(!s.has_pawn || ps.alive);
    if (ImGui::Button("Spawn")) {
      spec.body_mesh = Trimmed(mesh_buf);
      spec.head_mesh = Trimmed(head_buf);
      game::puppet::RequestSpawn(spec);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!ps.alive || ps.net);
    if (ImGui::Button("Nudge")) game::puppet::RequestNudge();
    ImGui::SameLine();
    if (ImGui::Button("Remove")) game::puppet::RequestRemove();
    ImGui::SameLine();
    if (ImGui::Button("Walk")) game::puppet::RequestWalkTest();
    ImGui::EndDisabled();
    ImGui::SameLine();
    float walk_speed = game::puppet::WalkTestSpeed();
    ImGui::SetNextItemWidth(160);
    if (ImGui::SliderFloat("Walk test speed", &walk_speed, 50.f, 900.f, "%.0f u/s"))
      game::puppet::SetWalkTestSpeed(walk_speed);
    float clip[3] = {game::puppet::ClipSpeed(1), game::puppet::ClipSpeed(2), game::puppet::ClipSpeed(3)};
    ImGui::SetNextItemWidth(320);
    if (ImGui::DragFloat3("Clip speeds walk/run/sprint", clip, 2.f, 20.f, 3000.f, "%.0f")) {
      for (int i = 0; i < 3; ++i) game::puppet::SetClipSpeed(i + 1, clip[i]);
    }
    ImGui::SameLine();
    bool probe = game::puppet::FootProbe();
    if (ImGui::Checkbox("Foot probe (log)", &probe)) game::puppet::SetFootProbe(probe);
    ImGui::TextWrapped("%s%s%s%s%s", ps.net ? "[other player] " : "", ps.hidden ? "[hidden] " : "",
                       ps.alive ? ps.actor.c_str() : "(none)",
                       ps.anim.empty() ? "" : ("  |  " + ps.anim).c_str(),
                       ps.last.empty() ? "" : ("  |  " + ps.last).c_str());
  }
  ImGui::Separator();
  ImGui::TextUnformatted("Dumps (written next to dinput8.dll):");
  if (ImGui::Button("Dump names")) game::RequestDump(game::DumpKind::Names);
  ImGui::SameLine();
  if (ImGui::Button("Dump objects")) game::RequestDump(game::DumpKind::Objects);
  ImGui::SameLine();
  if (ImGui::Button("Dump classes")) game::RequestDump(game::DumpKind::Classes);
  if (!s.last_dump.empty()) ImGui::Text("Last: %s", s.last_dump.c_str());
}

constexpr ImVec4 kGreen{0.4f, 1.f, 0.4f, 1.f}, kYellow{1.f, 0.8f, 0.3f, 1.f},
    kRed{1.f, 0.35f, 0.35f, 1.f};

void DrawAddresses() {
  static std::vector<net::LocalAddr> addrs;
  static double next_refresh = 0;
  if (ImGui::GetTime() >= next_refresh) {  // cheap, but no need to query every frame
    addrs = net::LocalIPv4();
    next_refresh = ImGui::GetTime() + 5.0;
  }
  ImGui::TextUnformatted("This PC's addresses (give one to the other player):");
  if (addrs.empty()) ImGui::TextUnformatted("  (none found)");
  for (const auto& a : addrs) {
    const char* ip = a.ip.c_str();
    const char* ad = a.adapter.c_str();
    if (a.tailscale_adapter && !a.cgnat)  // typically 169.254.x while Tailscale is down
      ImGui::TextColored(kYellow, "  %-15s  %s   <- no 100.x address: is Tailscale connected?",
                         ip, ad);
    else if (a.link_local)
      ImGui::TextDisabled("  %-15s  %s   (no network address assigned: not usable)", ip, ad);
    else if (!a.reply_from.empty())
      ImGui::TextDisabled("  %-15s  %s   (this PC answers from %s on that network: give that "
                          "one)", ip, ad, a.reply_from.c_str());
    else if (a.tailscale_adapter && a.cgnat)
      ImGui::TextColored(kGreen, "  %-15s  %s   <- Tailscale: use this for internet play", ip, ad);
    else if (a.cgnat)
      ImGui::TextColored(kYellow, "  %-15s  %s   <- carrier NAT (ISP/hotspot): not reachable "
                         "from the internet, use Tailscale", ip, ad);
    else
      ImGui::Text("  %-15s  %s", ip, ad);
  }
}


// Last Host/Join settings, kept in InfiniteTogether.ini next to the DLL (render thread only).
std::wstring IniPath() { return core::paths::IniPath(); }

void LoadNetSettings(char* host, size_t host_size, int& port) {
  wchar_t buf[128] = {};
  GetPrivateProfileStringW(L"Net", L"JoinHost", L"", buf, 128, IniPath().c_str());
  if (buf[0]) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, buf, -1, host, static_cast<int>(host_size),
                                      nullptr, nullptr);
    if (n <= 0) host[0] = 0;
  }
  const UINT p = GetPrivateProfileIntW(L"Net", L"Port", net::kDefaultPort, IniPath().c_str());
  port = (p >= 1 && p <= 65535) ? static_cast<int>(p) : net::kDefaultPort;
}

void SaveNetSettings(const char* host, int port) {
  wchar_t whost[128] = {};
  MultiByteToWideChar(CP_UTF8, 0, host, -1, whost, 127);
  const std::wstring ini = IniPath();
  WritePrivateProfileStringW(L"Net", L"JoinHost", whost, ini.c_str());
  WritePrivateProfileStringW(L"Net", L"Port", std::to_wstring(port).c_str(), ini.c_str());
}

void OpenLobbyByHand();  // below, with the lobby panel

// The Host/Join boxes, shared by the Net tab and the lobby panel (render thread only).
char g_host_buf[128] = "";
int g_port = net::kDefaultPort;
void EnsureNetSettings() {
  static bool loaded = false;
  if (loaded) return;
  loaded = true;
  LoadNetSettings(g_host_buf, sizeof(g_host_buf), g_port);
}

// Host / address / Join / Disconnect, as one row group.
void DrawHostJoin(const net::Status& st) {
  char* host_buf = g_host_buf;
  int& port = g_port;
  const bool idle = st.phase == net::Phase::Idle || st.phase == net::Phase::Error;
  ImGui::BeginDisabled(!idle);
  ImGui::SetNextItemWidth(220);
  ImGui::InputText("Host IP or name", host_buf, sizeof(g_host_buf));
  ImGui::SameLine();
  ImGui::SetNextItemWidth(90);
  if (ImGui::InputInt("Port", &port, 0)) port = port < 1 ? 1 : (port > 65535 ? 65535 : port);
  if (ImGui::Button("Host")) {
    SaveNetSettings(host_buf, port);
    net::Host(static_cast<uint16_t>(port));
  }
  ImGui::SameLine();
  const std::string join_host = Trimmed(host_buf);
  ImGui::BeginDisabled(join_host.empty());
  if (ImGui::Button("Join")) {
    SaveNetSettings(join_host.c_str(), port);
    net::Join(join_host, static_cast<uint16_t>(port));
  }
  ImGui::EndDisabled();
  ImGui::EndDisabled();
  ImGui::SameLine();
  // Disconnect is harmless in any state; it also clears a stale Error.
  ImGui::BeginDisabled(st.phase == net::Phase::Idle);
  if (ImGui::Button("Disconnect")) net::Disconnect();
  ImGui::EndDisabled();
  // 0.11.0: a dropped link. The joiner goes back to the same host as the same player; while
  // the mod is still trying by itself the button only saves the wait.
  if (st.down_ms > 0 && st.phase != net::Phase::Connected) {
    if (st.hosting) {
      ImGui::TextColored(kYellow, "The other player's link dropped %u s ago. Their place is kept: they can join "
                         "again without anything starting over.", st.down_ms / 1000);
    } else {
      if (ImGui::Button("Rejoin")) net::Rejoin();
      ImGui::SameLine();
      if (st.reconnecting)
        ImGui::TextColored(kYellow, "Link lost %u s ago: trying again by itself (try %d, %u s left)",
                           st.down_ms / 1000, st.retry + 1, st.retry_left_ms / 1000);
      else
        ImGui::TextColored(kYellow, "Link lost %u s ago: Rejoin goes back to %s:%u as the same player",
                           st.down_ms / 1000, st.last_host.c_str(), st.last_port);
    }
  }
}

void DrawNetTab() {
  EnsureNetSettings();
  const net::Status st = net::GetStatus();

  const ImVec4 col = st.phase == net::Phase::Connected ? kGreen
                     : st.phase == net::Phase::Error   ? kRed
                     : st.phase == net::Phase::Idle    ? ImVec4{0.9f, 0.9f, 0.9f, 1.f}
                                                       : kYellow;
  ImGui::TextColored(col, "State: %s", net::PhaseName(st.phase));
  if (!st.detail.empty()) ImGui::TextWrapped("%s", st.detail.c_str());
  ImGui::Separator();

  DrawHostJoin(st);
  ImGui::SameLine();
  if (ImGui::Button("Open the lobby panel")) OpenLobbyByHand();
  ImGui::TextDisabled("Host listens on all interfaces (Windows may ask to allow the game "
                      "through the firewall once).");
  {
    int secs = static_cast<int>(net::AutoReconnect());
    ImGui::SetNextItemWidth(90);
    if (ImGui::InputInt("seconds: after a dropped link, try again by itself this long (0 = never)", &secs, 0)) {
      secs = secs < 0 ? 0 : (secs > 600 ? 600 : secs);
      net::SetAutoReconnect(static_cast<uint32_t>(secs));
      if (!WritePrivateProfileStringW(L"Net", L"AutoReconnect", std::to_wstring(secs).c_str(), IniPath().c_str()))
        LOG_WARN("Net: could not save AutoReconnect");
    }
  }
  ImGui::Separator();

  if (st.phase == net::Phase::Connected || st.phase == net::Phase::Handshake) {
    ImGui::Text("Peer: %s  mod %s", st.peer.c_str(),
                st.peer_mod_version.empty() ? "?" : st.peer_mod_version.c_str());
    ImGui::Text("Ping: %u ms   state packets sent %u / received %u", st.ping_ms, st.sent,
                st.received);
  }
  if (st.phase == net::Phase::Connected && st.resumed)
    ImGui::TextDisabled("This session continues the one before the link dropped (session %u).", st.session);
  if (st.phase == net::Phase::Connected) {
    if (!st.has_remote) {
      ImGui::TextUnformatted("Other player: (no state yet)");
    } else {
      const auto& r = st.remote;
      ImGui::TextColored(st.remote_age_ms > 1000 ? kYellow : kGreen,
                         "Other player (seq %u, %u ms ago):", r.seq, st.remote_age_ms);
      ImGui::Text("  Map:  %s", r.map.empty() ? "(none)" : r.map.c_str());
      if (!r.has_pawn) {
        ImGui::TextUnformatted("  Pawn: (none - menu or loading)");
      } else {
        ImGui::Text("  Base: %s", r.base.empty() ? "(world)" : r.base.c_str());
        ImGui::Text("  Position: X %10.1f  Y %10.1f  Z %10.1f", r.loc[0], r.loc[1], r.loc[2]);
        ImGui::Text("  Rotation: Pitch %6.1f  Yaw %6.1f  Roll %6.1f", ToDegrees(r.rot[0]),
                    ToDegrees(r.rot[1]), ToDegrees(r.rot[2]));
        ImGui::Text("  Health: %.0f / %.0f", r.health, r.health_max);
      }
      const game::PlayerSnapshot me = game::GetSnapshot();
      if (me.has_pawn && r.has_pawn && me.map == r.map && me.base == r.base) {
        const float dx = r.loc[0] - me.location[0], dy = r.loc[1] - me.location[1],
                    dz = r.loc[2] - me.location[2];
        ImGui::Text("  Distance to you: %.0f units", std::sqrt(dx * dx + dy * dy + dz * dz));
      }
    }
  }
  ImGui::Separator();
  DrawAddresses();
}

// ---- the lobby panel (0.10.0) -----------------------------------------------------------------
// The mod's own lobby, drawn like the overlay, which opens by itself at the game's main menu:
// Host and Join with the remembered address, both players with their names, and Ready. While
// it is open it has the mouse and the keyboard, exactly like the overlay (ui::IsVisible), so
// the game's menu waits behind it until it is closed.
std::atomic<bool> g_lobby{false};
bool g_lobby_by_hand = false;  // render thread: the player opened it from the overlay; it stays until closed
// Esc seen by the window procedure while the panel was up; consumed by DrawLobbyPanel. Set from
// the window message itself, so a click that left an ImGui item active (or the key's owner set)
// cannot swallow the first press.
std::atomic<bool> g_lobby_esc{false};

void SetLobbyOpen(bool open) {
  if (g_lobby == open) return;
  g_lobby = open;
  g_lobby_esc = false;  // an Esc from before the panel opened does not close it
  ImGui::GetIO().MouseDrawCursor = g_visible || g_lobby;
  LOG_INFO("Lobby panel %s", open ? "shown" : "hidden");
}

void OpenLobbyByHand() {  // from the overlay: the panel takes its place
  g_visible = false;
  SetLobbyOpen(true);
  g_lobby_by_hand = true;
}

const char* PlaceText(net::proto::PlaceKind kind) {
  switch (kind) {
    case net::proto::PlaceKind::Menu: return "in the main menu";
    case net::proto::PlaceKind::Hub: return "in the Clash in the Clouds hub";
    case net::proto::PlaceKind::Arena: return "in an arena";
    case net::proto::PlaceKind::Loading: return "loading";
    default: return "";
  }
}

// Opens the panel once per arrival at the main menu; closes it when the game leaves the menu.
void UpdateLobbyPanel(const game::side::Status& st) {
  static bool was_up = false, walked = false;
  if (!g_lobby) g_lobby_by_hand = false;
  // 0.12.0: Play took the game out of the menu: the panel goes, also if it was opened by hand.
  // While the walk runs the panel stays: it keeps stray keys away from the game's menu.
  if (st.walking) walked = true;
  if (walked && !st.menu_up) {
    walked = false;
    if (g_lobby) SetLobbyOpen(false);
  }
  if (!st.menu_up) {
    if (g_lobby && !g_lobby_by_hand) SetLobbyOpen(false);
  } else if (!was_up && !g_visible && game::side::LobbyPanel()) {
    SetLobbyOpen(true);  // once per arrival: after the player closed it, it stays closed
  }
  was_up = st.menu_up;
}

void DrawLobbyPanel(const game::side::Status& side) {
  namespace gs = game::side;
  EnsureNetSettings();
  const net::Status st = net::GetStatus();
  const bool connected = st.phase == net::Phase::Connected;
  const ImGuiViewport* vp = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos({vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y * 0.5f},
                          ImGuiCond_Appearing, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({640, 0}, ImGuiCond_Appearing);
  bool open = true;
  static const std::string title = "InfiniteTogether - co-op lobby" + CopyTag();
  if (ImGui::Begin(title.c_str(), &open,
                   ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings)) {
    // Our name (typed here; nothing is read from an account).
    static char name_buf[32] = "";
    static bool name_loaded = false;
    if (!name_loaded) {
      name_loaded = true;
      std::snprintf(name_buf, sizeof(name_buf), "%s", gs::PlayerName().c_str());
    }
    ImGui::SetNextItemWidth(220);
    ImGui::InputText("Your name (shown to the other player)", name_buf, sizeof(name_buf));
    if (ImGui::IsItemDeactivatedAfterEdit()) {
      gs::SetPlayerName(name_buf);
      std::snprintf(name_buf, sizeof(name_buf), "%s", gs::PlayerName().c_str());
    }
    ImGui::Separator();

    // Host or join.
    const ImVec4 col = connected                         ? kGreen
                       : st.phase == net::Phase::Error   ? kRed
                       : st.phase == net::Phase::Idle    ? ImVec4{0.9f, 0.9f, 0.9f, 1.f}
                                                         : kYellow;
    ImGui::TextColored(col, "%s", st.phase == net::Phase::Idle ? "Not connected: one player hosts, the other joins"
                                                               : net::PhaseName(st.phase));
    if (!st.detail.empty()) ImGui::TextWrapped("%s", st.detail.c_str());
    DrawHostJoin(st);
    if (!connected) {
      ImGui::TextDisabled("To host: press Host and give the other player one of the addresses below.");
      ImGui::TextDisabled("To join: type the host's address (it is remembered) and press Join.");
      DrawAddresses();
    }
    ImGui::Separator();

    // The two players.
    const bool we_host = st.hosting;
    const std::string me = side.own_name.empty() ? std::string("(no name)") : side.own_name;
    if (ImGui::BeginTable("##players", 4, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(!connected ? "You" : we_host ? "Host (you)" : "Joiner (you)");
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(me.c_str());
      ImGui::TableNextColumn();
      ImGui::TextColored(side.own_ready ? kGreen : kYellow, "%s", side.own_ready ? "ready" : "not ready");
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(PlaceText(side.own_kind));
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(!connected ? "Other player" : we_host ? "Joiner" : "Host");
      ImGui::TableNextColumn();
      if (!connected)
        ImGui::TextDisabled("not connected");
      else
        ImGui::TextUnformatted(!side.other_player_known ? "..." : side.other_name.empty() ? "(no name)"
                                                                                           : side.other_name.c_str());
      ImGui::TableNextColumn();
      if (connected)
        ImGui::TextColored(side.other_ready ? kGreen : kYellow, "%s", side.other_ready ? "ready" : "not ready");
      ImGui::TableNextColumn();
      if (connected) ImGui::TextUnformatted(PlaceText(side.other_kind));
      ImGui::EndTable();
    }
    ImGui::BeginDisabled(!connected || side.walking);
    if (ImGui::Button(side.own_ready ? "Not ready" : "Ready", {120, 0})) gs::SetReady(!side.own_ready);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (!connected) {
      ImGui::TextDisabled("Ready can be pressed once you are connected.");
    } else if (side.own_ready && side.other_ready) {
      ImGui::TextColored(kGreen, "Both players are ready.");
    } else {
      ImGui::TextUnformatted(side.own_ready ? "Waiting for the other player to be ready." : "Press Ready when you are.");
    }
    // 0.12.0: the host's Play takes both games into Clash in the Clouds; a joiner who comes
    // later goes to the host with one button.
    if (connected && we_host) {
      ImGui::BeginDisabled(!side.play_blocked.empty() || side.walking);
      if (ImGui::Button("Play Clash in the Clouds", {220, 0})) gs::Play();
      ImGui::EndDisabled();
      ImGui::SameLine();
      if (side.walking)
        ImGui::TextUnformatted("Starting...");
      else if (!side.play_blocked.empty())
        ImGui::TextDisabled("Play: %s.", side.play_blocked.c_str());
      else
        ImGui::TextColored(kGreen, "Press Play: both games start Clash in the Clouds.");
      ImGui::TextDisabled("In the hub the other player follows you into every arena you take.");
    } else if (connected && side.can_go_to_host) {
      ImGui::BeginDisabled(side.walking);
      if (ImGui::Button("Go to the host", {220, 0})) gs::GoToHost();
      ImGui::EndDisabled();
      ImGui::SameLine();
      ImGui::TextWrapped("The host is in Clash in the Clouds already: this starts it in your game too.");
    } else if (connected) {
      ImGui::TextWrapped(side.own_ready && side.other_ready
                             ? "When the host presses Play, your game starts Clash in the Clouds by itself. From the "
                               "hub on, you follow the host into every arena."
                             : "When both players are ready, the host presses Play and both games start Clash in the "
                               "Clouds.");
    }
    if (connected && !side.walk_available)
      ImGui::TextColored(kYellow, "The mod cannot use the game's menu here: start Clash in the Clouds from the "
                                  "game's menu.");
    if (!side.play.empty() && (side.walking || GetTickCount64() - side.play_tick < 60000))
      ImGui::TextWrapped("%s", side.play.c_str());
    // Two copies on one PC share one save (docs/two_copies.md): a copy that starts Clash in the
    // Clouds after the other copy entered the hub can be offered to start a new game over it.
    static bool copies = false;
    static ULONGLONG copies_at = 0;
    if (GetTickCount64() - copies_at > 1000) {
      copies_at = GetTickCount64();
      copies = core::copy::Index() > 1 || core::copy::OthersRunning();
    }
    if (copies && connected)
      ImGui::TextColored(kYellow, "Two copies on this PC: if the game says \"Failed to Load Game\", press Esc, "
                                  "never Enter.");
    if (!side.notice.empty()) ImGui::TextColored(kYellow, "%s", side.notice.c_str());
    ImGui::Separator();

    bool panel = gs::LobbyPanel();
    if (ImGui::Checkbox("Show this lobby at the main menu", &panel)) gs::SetLobbyPanel(panel);
    ImGui::SameLine();
    if (ImGui::Button("Close and use the game's menu")) open = false;
    ImGui::TextDisabled("Esc closes this too. F8 opens the mod's full overlay (everything else is there).");
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsAnyItemActive()) open = false;
  }
  ImGui::End();
  if (g_lobby_esc.exchange(false)) open = false;  // one press, also right after a click (see OnEscapeDown)
  if (!open) SetLobbyOpen(false);
}

void DrawLogTab() {
  ImGui::Text("Log (%zu lines)", core::log::Count());
  ImGui::SameLine();
  ImGui::Checkbox("Auto-scroll", &g_autoscroll);
  if (ImGui::BeginChild("##log", {0, 0}, ImGuiChildFlags_Borders,
                        ImGuiWindowFlags_HorizontalScrollbar)) {
    core::log::ForEach([](const core::log::Line& l) {
      ImGui::PushStyleColor(ImGuiCol_Text, LevelColor(l.level));
      ImGui::TextUnformatted(l.text.c_str());
      ImGui::PopStyleColor();
    });
    if (g_autoscroll && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 20)
      ImGui::SetScrollHereY(1.0f);
  }
  ImGui::EndChild();
}

}  // namespace

Status& GetStatus() { return g_status; }
bool IsVisible() { return g_visible || g_lobby; }
void OnEscapeDown() {
  if (g_lobby && !g_visible) g_lobby_esc = true;
}
void Toggle() {  // F8
  if (g_lobby) {  // from the lobby panel: on to the full overlay
    g_lobby = false;
    g_visible = true;
  } else {
    g_visible = !g_visible;
  }
  ImGui::GetIO().MouseDrawCursor = g_visible || g_lobby;
}

void Draw() {
  {
    const game::side::Status side = game::side::GetStatus();
    UpdateLobbyPanel(side);
    if (!g_visible && g_lobby) {
      DrawLobbyPanel(side);
      return;
    }
  }
  if (!g_visible) {
    DrawBadge();
    return;
  }

  ImGui::SetNextWindowSize({720, 480}, ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowPos({20, 20}, ImGuiCond_FirstUseEver);
  if (ImGui::Begin("InfiniteTogether")) {
    ImGui::Text("Co-op mod loaded - %s %s%s", core::kModName, core::kModVersion, CopyTag().c_str());
    DrawHashLine();
    ImGui::Text("Renderer: %s  %ux%u  |  %.0f FPS", g_status.renderer.c_str(),
                g_status.backbuffer_w, g_status.backbuffer_h, ImGui::GetIO().Framerate);
    ImGui::Separator();

    if (ImGui::BeginTabBar("##tabs")) {
      if (ImGui::BeginTabItem("Player")) {
        DrawPlayerTab();
        ImGui::EndTabItem();
      }
      if (ImGui::BeginTabItem("Net")) {
        DrawNetTab();
        ImGui::EndTabItem();
      }
      if (ImGui::BeginTabItem("Log")) {
        DrawLogTab();
        ImGui::EndTabItem();
      }
      ImGui::EndTabBar();
    }
  }
  ImGui::End();
}

}  // namespace it::ui
