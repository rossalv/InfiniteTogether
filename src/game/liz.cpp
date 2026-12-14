#include "game/liz.h"

#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>

#include "core/log.h"
#include "core/safe_read.h"
#include "game/steer.h"
#include "net/net.h"
#include "ue/mem.h"
#include "ue/objects.h"
#include "ue/reflection.h"

// 0.11.0: Elizabeth's throws on this PC, told to the other one; the other one's, shown here.
// Sampler thread only (read-only: guarded reads, no game calls, no writes).
namespace it::game::liz {
namespace {

namespace obj = ue::objects;
namespace rf = ue::reflection;
using rf::Prop;

// ---- reflection (resolved once; every field optional, the feature switches itself off) --------
// Names from this exe's class list (CL 29795; docs/recon/classes_0.11.0.md, read statically).
struct Res {
  bool tried = false, ok = false;
  int tries = 0;
  uintptr_t pc_cls = 0, liz_cls = 0, pawn_cls = 0;
  Prop world_info;                    // Actor.WorldInfo
  Prop active_ctrl, active_pawn;      // XWorldInfo.ActiveElizabethController / ActiveElizabethPawn
  Prop toss_state, toss_type;         // XAIElizabethController.ItemTossState / ItemToTossType
  Prop catch_mode, catch_type;        // XPlayerController.CurrentActiveCatchItemMode / TypeOfSpawnedItemToCatch
  Prop loc, rot, vel;                 // Actor.XPrivateLocalLocation / XPrivateLocalRotation / Velocity
} r;

bool Resolve() {
  if (r.ok) return true;
  static ULONGLONG next = 0;
  const ULONGLONG tick = GetTickCount64();
  if (r.tries >= 20 || tick < next) return false;
  next = tick + 3000;
  ++r.tries;
  const uintptr_t actor = obj::FindByPath("Engine.Actor", "Class");
  const uintptr_t world = obj::FindByPath("XCore.XWorldInfo", "Class");
  r.pc_cls = obj::FindByPath("XCore.XPlayerController", "Class");
  r.liz_cls = obj::FindByPath("XCore.XAIElizabethController", "Class");
  r.pawn_cls = obj::FindByPath("XCore.XPawn", "Class");
  if (!actor || !world || !r.pc_cls || !r.liz_cls || !r.pawn_cls) return false;
  const auto typed = [](uintptr_t cls, const char* name, const char* type, Prop& p) {
    if (!rf::FindProp(cls, name, p) || p.offset <= 0 || (type && p.type != type)) {
      p = Prop{};
      return false;
    }
    return true;
  };
  bool ok = typed(actor, "WorldInfo", "ObjectProperty", r.world_info);
  ok = typed(world, "ActiveElizabethController", "ObjectProperty", r.active_ctrl) && ok;
  typed(world, "ActiveElizabethPawn", "ObjectProperty", r.active_pawn);
  ok = typed(r.liz_cls, "ItemTossState", "ByteProperty", r.toss_state) && ok;
  typed(r.liz_cls, "ItemToTossType", "ByteProperty", r.toss_type);
  const bool catch_ok = typed(r.pc_cls, "CurrentActiveCatchItemMode", "ByteProperty", r.catch_mode);
  typed(r.pc_cls, "TypeOfSpawnedItemToCatch", "ByteProperty", r.catch_type);
  typed(actor, "XPrivateLocalLocation", nullptr, r.loc);
  typed(actor, "XPrivateLocalRotation", nullptr, r.rot);
  if (!typed(actor, "Velocity", "StructProperty", r.vel)) r.vel = Prop{};
  r.tried = true;
  // Her state alone, or our player's catch alone, is enough to see a throw (liz::Tracker).
  r.ok = ok || catch_ok;
  LOG_INFO("[liz] resolved: WorldInfo %s, ActiveElizabethController %s, ItemTossState %s, ItemToTossType %s, "
           "CurrentActiveCatchItemMode %s, TypeOfSpawnedItemToCatch %s => throws %s",
           r.world_info.offset > 0 ? "ok" : "missing", r.active_ctrl.offset > 0 ? "ok" : "missing",
           r.toss_state.offset > 0 ? "ok" : "missing", r.toss_type.offset > 0 ? "ok" : "missing",
           r.catch_mode.offset > 0 ? "ok" : "missing", r.catch_type.offset > 0 ? "ok" : "missing",
           r.ok ? (ok ? "readable" : "readable from our side only") : "NOT readable");
  return r.ok;
}

template <typename T>
T Field(uintptr_t o, const Prop& p) {
  T v{};
  if (o && p.offset > 0) core::SafeRead(o + static_cast<uintptr_t>(p.offset), v);
  return v;
}

// Her controller and pawn in our game (0 = none).
void Find(uintptr_t pc, uintptr_t& ctrl, uintptr_t& pawn) {
  ctrl = pawn = 0;
  if (r.world_info.offset <= 0 || r.active_ctrl.offset <= 0) return;
  const uintptr_t world = Field<uintptr_t>(pc, r.world_info);
  if (!world || !obj::IsValid(world)) return;
  const uintptr_t c = Field<uintptr_t>(world, r.active_ctrl);
  if (c && obj::IsValid(c) && rf::IsA(obj::ClassOf(c), r.liz_cls)) ctrl = c;
  const uintptr_t p = r.active_pawn.offset > 0 ? Field<uintptr_t>(world, r.active_pawn) : 0;
  if (p && obj::IsValid(p) && rf::IsA(obj::ClassOf(p), r.pawn_cls)) pawn = p;
}

// ---- state ----------------------------------------------------------------------------------
std::mutex g_mu;  // guards g_status
Status g_status;

Tracker g_tracker;
uint32_t g_session = 0;
// A catch is told once its throw is over (or 2 s after the catch), with what our health gained.
struct Pending {
  bool any = false;
  proto::Toss msg;
  uint32_t caught_at = 0;
  float health_low = 0;
  bool health_known = false;
} g_pending;
float g_health_low = 0;  // our lowest health since the open throw began
bool g_health_low_known = false;
uint32_t g_next_companion = 0;
int g_last_state = -1, g_last_mode = -1;

void Send(const proto::Toss& t, bool connected) {
  if (connected) net::SendGame(proto::Encode(t), true);
}

void SetOwn(const std::string& line) {
  std::lock_guard lock(g_mu);
  g_status.own_line = line;
  g_status.own_tick = GetTickCount64();
}

void TakeMessages(uint32_t now_ms) {
  for (const auto& m : net::TakeCompanion()) {
    const auto type = proto::PeekType(m.data(), m.size());
    if (!type) continue;
    if (*type == proto::Type::Companion) {
      proto::Companion c;
      if (!proto::Decode(m.data(), m.size(), c)) continue;
      std::lock_guard lock(g_mu);
      g_status.other_known = true;
      g_status.other_there = (c.flags & proto::kCompanionThere) != 0;
      g_status.other_busy = (c.flags & proto::kCompanionBusy) != 0;
      std::memcpy(g_status.other_loc, c.loc, sizeof(c.loc));
      g_status.other_section = c.section;
      g_status.other_at_ms = now_ms;
    } else if (*type == proto::Type::Toss) {
      proto::Toss t;
      if (!proto::Decode(m.data(), m.size(), t)) continue;
      const std::string line = OtherLine(t);
      LOG_INFO("[liz] the other player's Elizabeth: throw %u %s, %s%s", t.seq, KindName(t.kind),
               t.stage == proto::TossStage::Offered ? "offered" : t.stage == proto::TossStage::Caught ? "caught" : "lost",
               t.stage == proto::TossStage::Caught && t.amount > 0 ? (" (+" + std::to_string(t.amount) + ")").c_str() : "");
      std::lock_guard lock(g_mu);
      ++g_status.other_throws[static_cast<int>(t.stage)];
      if (!line.empty()) {
        g_status.other_line = line;
        g_status.other_tick = GetTickCount64();
      }
    }
  }
}

}  // namespace

void Tick(const PlayerSnapshot& s) {
  const net::Status ns = net::GetStatus();
  const bool connected = ns.phase == net::Phase::Connected;
  const uint32_t now_ms = net::NowMs();
  if (!connected || ns.session != g_session) {
    if (connected) g_session = ns.session;
    g_next_companion = 0;
  }
  TakeMessages(now_ms);
  if (!s.has_pc || !Resolve()) return;

  Reading rd;
  uintptr_t ctrl = 0, pawn = 0;
  Find(s.pc, ctrl, pawn);
  rd.there = ctrl != 0;
  if (ctrl) {
    rd.toss_state = Field<uint8_t>(ctrl, r.toss_state);
    rd.toss_type = Field<uint8_t>(ctrl, r.toss_type);
  }
  rd.catch_mode = Field<uint8_t>(s.pc, r.catch_mode);
  rd.catch_type = Field<uint8_t>(s.pc, r.catch_type);
  if (rd.catch_mode > kCatchPerform) rd.catch_mode = kCatchNone;  // not what the enum allows: ignore
  if (rd.toss_state != g_last_state || rd.catch_mode != g_last_mode) {
    if (g_last_state >= 0)
      LOG_INFO("[liz] her toss state %d -> %u (type %u), our catch mode %d -> %u (type %u)", g_last_state,
               rd.toss_state, rd.toss_type, g_last_mode, rd.catch_mode, rd.catch_type);
    g_last_state = rd.toss_state;
    g_last_mode = rd.catch_mode;
  }

  // Our lowest health during an open throw: what a caught health item gave is the rise from it.
  if (g_tracker.open && s.has_health) {
    if (!g_health_low_known || s.health < g_health_low) g_health_low = s.health;
    g_health_low_known = true;
  }
  for (const Event& e : g_tracker.Step(rd, now_ms)) {
    proto::Toss t;
    t.seq = e.seq;
    t.kind = e.kind;
    t.stage = e.stage;
    t.time_ms = now_ms;
    {
      std::lock_guard lock(g_mu);
      ++g_status.own_throws[static_cast<int>(e.stage)];
    }
    switch (e.stage) {
      case proto::TossStage::Offered:
        g_health_low = s.health;
        g_health_low_known = s.has_health;
        LOG_INFO("[liz] our Elizabeth offers %s (throw %u)", KindName(e.kind), e.seq);
        Send(t, connected);
        break;
      case proto::TossStage::Caught:
        g_pending.any = true;
        g_pending.msg = t;
        g_pending.caught_at = now_ms;
        g_pending.health_low = g_health_low;
        g_pending.health_known = g_health_low_known;
        break;
      case proto::TossStage::Lost:
        LOG_INFO("[liz] our Elizabeth's %s was not caught (throw %u)", KindName(e.kind), e.seq);
        SetOwn(std::string("You missed Elizabeth's ") + KindName(e.kind));
        Send(t, connected);
        break;
    }
  }
  if (g_pending.any && (!g_tracker.open || now_ms - g_pending.caught_at >= 2000)) {
    proto::Toss t = g_pending.msg;
    if (t.kind == proto::TossKind::Health && g_pending.health_known && s.has_health && s.health > g_pending.health_low)
      t.amount = static_cast<int32_t>(std::lround(s.health - g_pending.health_low));
    g_pending.any = false;
    LOG_INFO("[liz] our player caught Elizabeth's %s (throw %u%s)", KindName(t.kind), t.seq,
             t.amount > 0 ? (", +" + std::to_string(t.amount) + " health").c_str() : "");
    SetOwn(std::string("You caught Elizabeth's ") + KindName(t.kind));
    Send(t, connected);
  }

  // Where she is, twice a second (unreliable): the other PC shows it.
  if (connected && static_cast<int32_t>(now_ms - g_next_companion) >= 0) {
    g_next_companion = now_ms + 500;
    proto::Companion c;
    c.time_ms = now_ms;
    if (pawn) {
      c.flags |= proto::kCompanionThere;
      float loc[3] = {};
      int32_t rot[3] = {};
      float vel[3] = {};
      if (r.loc.offset > 0) core::SafeRead(pawn + static_cast<uintptr_t>(r.loc.offset), loc);
      if (r.rot.offset > 0) core::SafeRead(pawn + static_cast<uintptr_t>(r.rot.offset), rot);
      if (r.vel.offset > 0) core::SafeRead(pawn + static_cast<uintptr_t>(r.vel.offset), vel);
      for (int i = 0; i < 3; ++i) {
        c.loc[i] = std::isfinite(loc[i]) ? loc[i] : 0.f;
        c.vel[i] = std::isfinite(vel[i]) ? vel[i] : 0.f;
      }
      c.yaw = rot[1];
      const int sec = steer::SectionOf(pawn);
      c.section = static_cast<int8_t>(sec >= 0 && sec <= proto::kMaxSection ? sec : -1);
    }
    if (g_tracker.open) c.flags |= proto::kCompanionBusy;
    net::SendGame(proto::Encode(c), false);
  }
  std::lock_guard lock(g_mu);
  g_status.readable = r.ok;
  g_status.own_there = rd.there;
  g_status.own_busy = g_tracker.open;
  if (pawn && s.has_pawn && r.loc.offset > 0) {
    float loc[3] = {};
    if (core::SafeRead(pawn + static_cast<uintptr_t>(r.loc.offset), loc)) {
      const float dx = loc[0] - s.location[0], dy = loc[1] - s.location[1], dz = loc[2] - s.location[2];
      g_status.own_dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    }
  } else {
    g_status.own_dist = -1.f;
  }
  if (!connected) g_status.other_known = false;
}

Status GetStatus() {
  std::lock_guard lock(g_mu);
  Status st = g_status;
  if (st.other_known) st.other_age_ms = net::NowMs() - st.other_at_ms;
  return st;
}

}  // namespace it::game::liz
