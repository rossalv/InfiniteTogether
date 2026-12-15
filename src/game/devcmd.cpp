#include "game/devcmd.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <vector>

#include "core/log.h"
#include "core/paths.h"
#include "core/safe_read.h"
#include "game/call.h"
#include "game/combat.h"
#include "game/focus.h"
#include "game/liz.h"
#include "game/turrets.h"
#include "game/game_thread.h"
#include "game/menu.h"
#include "game/side.h"
#include "game/steer.h"
#include "net/net.h"
#include "ue/layout.h"
#include "ue/mem.h"
#include "ue/names.h"
#include "ue/objects.h"
#include "ue/reflection.h"

namespace it::game::devcmd {
namespace {

namespace obj = ue::objects;
using ue::reflection::Prop;

constexpr uintptr_t kParmsSizeOff = 0x82;  // UFunction::ParmsSize (see call.cpp)

std::vector<std::string> Split(const std::string& s, char sep) {
  std::vector<std::string> out;
  std::string cur;
  for (char ch : s) {
    if (ch == sep) {
      if (!cur.empty()) out.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(ch);
    }
  }
  if (!cur.empty()) out.push_back(cur);
  return out;
}

std::vector<std::string> Words(const std::string& line) {
  std::vector<std::string> out;
  std::istringstream in(line);
  std::string w;
  while (in >> w) out.push_back(w);
  return out;
}

uintptr_t ClassByName(const std::string& name) {
  for (uintptr_t o : obj::Snapshot()) {
    if (o && obj::NameOf(o) == name && obj::NameOf(obj::ClassOf(o)) == "Class") return o;
  }
  return 0;
}

bool ActorLocation(uintptr_t a, float out[3]) {
  static Prop loc;
  if (loc.offset < 0) {
    const uintptr_t actor = obj::FindByPath("Engine.Actor", "Class");
    if (!actor || !ue::reflection::FindProp(actor, "XPrivateLocalLocation", loc)) return false;
  }
  return core::SafeCopy(out, reinterpret_cast<const void*>(a + loc.offset), 12);
}

// Live, non-default instances of `cls` (IsA), nearest to `from` first.
std::vector<std::pair<float, uintptr_t>> Instances(uintptr_t cls, const float* from) {
  std::vector<std::pair<float, uintptr_t>> out;
  for (uintptr_t o : obj::Snapshot()) {
    if (!o || !ue::reflection::IsA(obj::ClassOf(o), cls)) continue;
    if (obj::NameOf(o).rfind("Default__", 0) == 0) continue;
    float d = 0;
    float l[3];
    if (from && ActorLocation(o, l))
      d = std::sqrt((l[0] - from[0]) * (l[0] - from[0]) + (l[1] - from[1]) * (l[1] - from[1]) +
                    (l[2] - from[2]) * (l[2] - from[2]));
    out.emplace_back(d, o);
  }
  std::sort(out.begin(), out.end());
  return out;
}

std::string Hex(const uint8_t* b, int n) {
  std::string s;
  char t[4];
  for (int i = 0; i < n; ++i) {
    std::snprintf(t, sizeof(t), "%02X", b[i]);
    s += t;
  }
  return s;
}

std::string FormatValue(const Prop& p, const uint8_t* b, int avail) {
  char buf[160];
  const int size = p.elem_size;
  if (size <= 0 || size > avail) return "?";
  int32_t i32;
  float f;
  std::memcpy(&i32, b, 4 <= avail ? 4 : 0);
  std::memcpy(&f, b, 4 <= avail ? 4 : 0);
  if (p.type == "IntProperty") {
    std::snprintf(buf, sizeof(buf), "%d", i32);
  } else if (p.type == "FloatProperty") {
    std::snprintf(buf, sizeof(buf), "%g", f);
  } else if (p.type == "ByteProperty") {
    std::snprintf(buf, sizeof(buf), "%u", b[0]);
  } else if (p.type == "BoolProperty") {
    // A BoolProperty is one bit of a shared DWORD (UBoolProperty::BitMask, docs/offsets.md):
    // print that bit, then the whole word. Without a readable single-bit mask, the word only.
    constexpr uintptr_t kBoolMask = 0x58;
    uint32_t mask = 0;
    if (obj::IsValid(p.ptr) && core::SafeRead(p.ptr + kBoolMask, mask) && mask && !(mask & (mask - 1)))
      std::snprintf(buf, sizeof(buf), "%d (bit 0x%X of 0x%X)", (static_cast<uint32_t>(i32) & mask) ? 1 : 0, mask,
                    static_cast<unsigned>(i32));
    else
      std::snprintf(buf, sizeof(buf), "0x%X (bit mask not readable)", static_cast<unsigned>(i32));
  } else if (p.type == "ObjectProperty" || p.type == "ClassProperty" ||
             p.type == "ComponentProperty") {
    const auto o = static_cast<uintptr_t>(static_cast<uint32_t>(i32));
    return !o ? "None" : obj::IsValid(o) ? obj::FullName(o) : "<invalid>";
  } else if (p.type == "InterfaceProperty") {
    const auto o = static_cast<uintptr_t>(static_cast<uint32_t>(i32));
    return !o ? "None" : obj::IsValid(o) ? obj::FullName(o) : "<invalid>";
  } else if (p.type == "NameProperty") {
    int32_t num = 0;
    if (avail >= 8) std::memcpy(&num, b + 4, 4);
    std::string n = ue::names::Get(i32);
    if (num) n += "_" + std::to_string(num - 1);
    return n;
  } else if (p.type == "StructProperty" && size == 12) {
    float v[3];
    int32_t r[3];
    std::memcpy(v, b, 12);
    std::memcpy(r, b, 12);
    std::snprintf(buf, sizeof(buf), "(%g, %g, %g | %d, %d, %d)", v[0], v[1], v[2], r[0], r[1], r[2]);
  } else {
    return "[" + p.type + " " + Hex(b, std::min(size, 32)) + "]";
  }
  return buf;
}

// Parameter properties of a UFunction (children within ParmsSize).
std::vector<Prop> ParamsOf(uintptr_t fn) {
  std::vector<Prop> out;
  uint16_t parms_size = 0;
  core::SafeRead(fn + kParmsSizeOff, parms_size);
  ue::reflection::ForEachProp(fn, false, [&](const Prop& p) {
    if (p.offset >= 0 && p.offset + p.elem_size <= parms_size) out.push_back(p);
    return out.size() < 48;
  });
  return out;
}

std::string FormatParams(uintptr_t fn, const uint8_t* buf, int size) {
  std::string s;
  for (const Prop& p : ParamsOf(fn)) {
    if (p.offset + p.elem_size > size) continue;
    if (!s.empty()) s += ", ";
    s += p.name + "=" + FormatValue(p, buf + p.offset, size - p.offset);
  }
  return s;
}

// ---- trace / watch scheduling (sampler thread) ---------------------------------------------
ULONGLONG g_trace_until = 0;
ULONGLONG g_watch_until = 0;

void FinishTrace() {
  const auto hits = gt::StopTrace();
  LOG_INFO("[dev] trace: %zu distinct (function, class) pairs", hits.size());
  for (const auto& h : hits) {
    LOG_INFO("[dev]   %6u d%-2d %-32s %s", h.count, h.min_depth,
             obj::IsValid(h.cls) ? obj::NameOf(h.cls).c_str() : "?",
             obj::IsValid(h.fn) ? obj::PathOf(h.fn).c_str() : "<invalid>");
  }
  LOG_INFO("[dev] trace end");
}

void FlushWatch() {
  for (const auto& h : gt::TakeWatchHits()) {
    std::string stack;
    for (uintptr_t f : h.stack) {
      if (!f) break;
      stack += " < " + (obj::IsValid(f) ? obj::NameOf(f) : std::string("?"));
    }
    LOG_INFO("[dev] watch t=%u d%d %s :: %s%s", h.tick, h.depth,
             obj::IsValid(h.self) ? obj::FullName(h.self).c_str() : "<invalid>",
             obj::IsValid(h.fn) ? obj::PathOf(h.fn).c_str() : "?", stack.c_str());
    if (obj::IsValid(h.fn)) {
      LOG_INFO("[dev]     in : %s", FormatParams(h.fn, h.pre, sizeof(h.pre)).c_str());
      LOG_INFO("[dev]     out: %s", FormatParams(h.fn, h.post, sizeof(h.post)).c_str());
    }
  }
}

// ---- values ----------------------------------------------------------------------------------
bool ParseValue(const std::string& type, int size, const std::string& v, const PlayerSnapshot& s,
                std::vector<uint8_t>& out) {
  out.assign(static_cast<size_t>(std::max(size, 4)), 0);
  if (type == "IntProperty" || type == "BoolProperty") {
    const int32_t x = static_cast<int32_t>(std::strtol(v.c_str(), nullptr, 0));
    std::memcpy(out.data(), &x, 4);
  } else if (type == "FloatProperty") {
    const float x = std::strtof(v.c_str(), nullptr);
    std::memcpy(out.data(), &x, 4);
  } else if (type == "ByteProperty") {
    out[0] = static_cast<uint8_t>(std::strtol(v.c_str(), nullptr, 0));
  } else if (type == "ObjectProperty" || type == "ClassProperty" || type == "ComponentProperty") {
    const uintptr_t o = v == "none" ? 0 : ResolveTarget(v, s);
    if (v != "none" && !o) return false;
    const auto x = static_cast<uint32_t>(o);
    std::memcpy(out.data(), &x, 4);
  } else if (type == "NameProperty") {
    const std::string n = v.rfind("n:", 0) == 0 ? v.substr(2) : v;
    const int32_t idx = ue::names::IndexOf(n.c_str());
    if (idx < 0) return false;
    out.assign(8, 0);
    std::memcpy(out.data(), &idx, 4);
  } else if (type == "StructProperty" && (size == 12 || size == 16) && v.size() > 2 && v[1] == ':') {
    // Vector/Rotator, or Infinite's 16-byte floating location (vector + section index, which
    // stays 0 = the main section).
    const auto parts = Split(v.substr(2), ',');
    if (parts.size() != 3) return false;
    for (int i = 0; i < 3; ++i) {
      if (v[0] == 'v') {
        const float x = std::strtof(parts[i].c_str(), nullptr);
        std::memcpy(out.data() + 4 * i, &x, 4);
      } else {
        const int32_t x = static_cast<int32_t>(std::strtol(parts[i].c_str(), nullptr, 0));
        std::memcpy(out.data() + 4 * i, &x, 4);
      }
    }
  } else {
    return false;
  }
  return true;
}

// ---- commands --------------------------------------------------------------------------------
void CmdCall(const std::vector<std::string>& w, const PlayerSnapshot& s) {
  if (w.size() < 3) return LOG_WARN("[dev] usage: call <target> <Pkg.Class.Func> [p=v ...]");
  const uintptr_t target = ResolveTarget(w[1], s);
  const call::Function* f = call::Describe(w[2].c_str());
  if (!target || !f) return LOG_WARN("[dev] call: target '%s' or function '%s' not found", w[1].c_str(), w[2].c_str());
  auto params = std::make_shared<call::Params>(*f);
  for (size_t i = 3; i < w.size(); ++i) {
    const auto eq = w[i].find('=');
    if (eq == std::string::npos) return LOG_WARN("[dev] call: bad argument '%s'", w[i].c_str());
    const std::string name = w[i].substr(0, eq), val = w[i].substr(eq + 1);
    const call::Param* p = f->Find(name.c_str());
    std::vector<uint8_t> bytes;
    if (!p || !ParseValue(p->type, p->size, val, s, bytes))
      return LOG_WARN("[dev] call: cannot set %s=%s", name.c_str(), val.c_str());
    std::memcpy(static_cast<uint8_t*>(params->Data()) + p->offset, bytes.data(),
                std::min<size_t>(bytes.size(), static_cast<size_t>(p->size)));
  }
  const std::string path = w[2];
  const auto fn = f->ptr;
  gt::Post([=] {
    if (!obj::IsValid(target)) return LOG_WARN("[dev] call: target gone");
    const bool ok = call::Invoke(target, *params);
    LOG_INFO("[dev] call %s on %s -> %s", path.c_str(), obj::FullName(target).c_str(),
             ok ? "called" : "REFUSED");
    if (ok)
      LOG_INFO("[dev]     out: %s",
               FormatParams(fn, static_cast<const uint8_t*>(params->Data()),
                            params->Func().buffer_size).c_str());
  });
}

void CmdSet(const std::vector<std::string>& w, const PlayerSnapshot& s) {
  if (w.size() < 4) return LOG_WARN("[dev] usage: set <target> <Property> <value>");
  const uintptr_t target = ResolveTarget(w[1], s);
  Prop p;
  if (!target || !ue::reflection::FindProp(obj::ClassOf(target), w[2].c_str(), p))
    return LOG_WARN("[dev] set: target or property not found");
  std::vector<uint8_t> bytes;
  if (p.type == "BoolProperty") {  // bitfield: flip only this property's bit
    constexpr uintptr_t kBoolMask = 0x58;  // UBoolProperty::BitMask (docs/offsets.md)
    uint32_t mask = 0;
    if (!obj::IsValid(p.ptr) || !core::SafeRead(p.ptr + kBoolMask, mask) || !mask)
      return LOG_WARN("[dev] set: no bitmask for %s", w[2].c_str());
    const bool on = w[3] == "1" || w[3] == "true";
    const std::string name = w[2];
    gt::Post([=] {
      uint32_t v = 0;
      if (!obj::IsValid(target) || !core::SafeRead(target + p.offset, v)) return;
      v = on ? (v | mask) : (v & ~mask);
      const bool ok = core::SafeWrite(target + p.offset, v);
      LOG_INFO("[dev] set %s.%s = %d (mask 0x%X) -> %s", obj::FullName(target).c_str(), name.c_str(),
               on ? 1 : 0, mask, ok ? "ok" : "FAILED");
    });
    return;
  }
  if (!ParseValue(p.type, p.elem_size, w[3], s, bytes)) return LOG_WARN("[dev] set: bad value");
  bytes.resize(static_cast<size_t>(p.elem_size));
  const std::string name = w[2];
  gt::Post([=] {
    if (!obj::IsValid(target)) return;
    const bool ok = core::SafeWriteBytes(reinterpret_cast<void*>(target + p.offset), bytes.data(), bytes.size());
    LOG_INFO("[dev] set %s.%s = %s -> %s", obj::FullName(target).c_str(), name.c_str(),
             w[3].c_str(), ok ? "ok" : "FAILED");
  });
}

void CmdGet(const std::vector<std::string>& w, const PlayerSnapshot& s) {
  if (w.size() < 3) return LOG_WARN("[dev] usage: get <target> <Prop>[,<Prop>...]");
  const uintptr_t target = ResolveTarget(w[1], s);
  if (!target) return LOG_WARN("[dev] get: target not found");
  for (const auto& name : Split(w[2], ',')) {
    Prop p;
    if (!ue::reflection::FindProp(obj::ClassOf(target), name.c_str(), p)) {
      LOG_INFO("[dev] get %s: no such property", name.c_str());
      continue;
    }
    uint8_t buf[64] = {};
    const int n = std::min(p.elem_size, 64);
    core::SafeCopy(buf, reinterpret_cast<const void*>(target + p.offset), n);
    LOG_INFO("[dev] get %s.%s (%s @+0x%X/%d) = %s", obj::NameOf(target).c_str(), name.c_str(),
             p.type.c_str(), p.offset, p.elem_size, FormatValue(p, buf, n).c_str());
  }
}

void CmdList(const std::vector<std::string>& w, const PlayerSnapshot& s) {
  if (w.size() < 2) return LOG_WARN("[dev] usage: list <ClassName> [max]");
  const uintptr_t cls = ClassByName(w[1]);
  if (!cls) return LOG_WARN("[dev] list: class %s not loaded", w[1].c_str());
  const int max = w.size() > 2 ? std::atoi(w[2].c_str()) : 30;
  const auto inst = Instances(cls, s.has_pawn ? s.location : nullptr);
  LOG_INFO("[dev] list %s: %zu live", w[1].c_str(), inst.size());
  int n = 0;
  for (const auto& [d, o] : inst) {
    if (n++ >= max) break;
    LOG_INFO("[dev]   #%d %-60s dist %.0f", ue::RI32(o + ue::L().obj_index), obj::FullName(o).c_str(), d);
  }
}

// ---- test helpers: god mode, AI switch ------------------------------------------------------
// god: the player's XHealth/XShield are refilled every frame (tests without dying).
std::atomic<uintptr_t> g_god_pawn{0};
Prop g_god_health, g_god_health_max, g_god_shield, g_god_shield_max;

void GodFrame() {
  const uintptr_t p = g_god_pawn.load();
  if (!p || !obj::IsValid(p)) return;
  float hm = 0, sm = 0;
  if (core::SafeRead(p + g_god_health_max.offset, hm) && hm > 0) core::SafeWrite(p + g_god_health.offset, hm);
  if (g_god_shield_max.offset >= 0 && core::SafeRead(p + g_god_shield_max.offset, sm) && sm > 0)
    core::SafeWrite(p + g_god_shield.offset, sm);
}

void CmdGod(const std::vector<std::string>& w, const PlayerSnapshot& s) {
  const bool on = w.size() < 2 || w[1] != "off";
  if (on) {
    const uintptr_t xpawn = obj::FindByPath("XCore.XPawn", "Class");
    if (!xpawn || !ue::reflection::FindProp(xpawn, "XHealth", g_god_health) ||
        !ue::reflection::FindProp(xpawn, "XHealthMax", g_god_health_max) ||
        !ue::reflection::FindProp(xpawn, "XShield", g_god_shield))
      return LOG_WARN("[dev] god: XPawn fields not found");
    if (!ue::reflection::FindProp(xpawn, "XShieldMax", g_god_shield_max)) g_god_shield_max = {};
    g_god_pawn = obj::IsValid(s.pawn) ? s.pawn : 0;
    gt::AddFrameCallback(&GodFrame);
  } else {
    g_god_pawn = 0;
  }
  LOG_INFO("[dev] god %s", on ? "on" : "off");
}

// ai off <tick|freeze|both> | ai on: switch every AI enemy's brain off (or back on), and keep
// re-applying it every second (new spawns, respawns) until 'ai on'. Test of PLAN.md step 5.
int g_ai_mode = 0;  // 0 on, 1 tick, 2 freeze, 3 both
ULONGLONG g_ai_next = 0;

void ApplyAi(const PlayerSnapshot& s, int mode) {
  static uintptr_t xpawn = 0, ai = 0, liz = 0;
  static Prop ctrl;
  static const call::Function *tick_fn = nullptr, *freeze_fn = nullptr;
  if (!xpawn) {
    xpawn = obj::FindByPath("XCore.XPawn", "Class");
    ai = obj::FindByPath("XCore.XAIController", "Class");
    liz = obj::FindByPath("XCore.XAIElizabethController", "Class");
    if (xpawn) ue::reflection::FindProp(xpawn, "Controller", ctrl);
    tick_fn = call::Describe("Engine.Actor.SetTickIsDisabled");
    freeze_fn = call::Describe("XCore.XPawn.FreezePawn");
  }
  if (!xpawn || !ai || ctrl.offset < 0 || !tick_fn || !freeze_fn) return LOG_WARN("[dev] ai: lookup failed");
  std::vector<std::pair<uintptr_t, uintptr_t>> targets;  // pawn, controller
  for (const auto& [d, o] : Instances(xpawn, nullptr)) {
    if (o == s.pawn || obj::NameOf(obj::Outermost(o)) != s.map) continue;
    const uintptr_t c = ue::RPtr(o + ctrl.offset);
    if (!c || !obj::IsValid(c)) continue;
    const uintptr_t cc = obj::ClassOf(c);
    if (!ue::reflection::IsA(cc, ai) || (liz && ue::reflection::IsA(cc, liz))) continue;
    targets.emplace_back(o, c);
  }
  const bool off = mode != 0;
  gt::Post([=] {
    int n = 0;
    for (const auto& [pawn, c] : targets) {
      if (!obj::IsValid(pawn) || !obj::IsValid(c)) continue;
      if (!off || (mode & 1)) {
        call::Params pr(*tick_fn);
        pr.Set("bInDisabled", static_cast<uint32_t>(off ? 1 : 0));
        call::Invoke(c, pr);
      }
      if (!off || (mode & 2)) {
        call::Params pr(*freeze_fn);
        pr.Set("bEnabled", static_cast<uint32_t>(off ? 1 : 0));
        call::Invoke(pawn, pr);
      }
      ++n;
    }
    static int last_n = -1;
    if (n != last_n) LOG_INFO("[dev] ai %s (mode %d): %d enemies", off ? "off" : "on", mode, n);
    last_n = n;
  });
}

void TickAi(const PlayerSnapshot& s) {
  if (!g_ai_mode) return;
  const ULONGLONG now = GetTickCount64();
  if (now < g_ai_next) return;
  g_ai_next = now + 1000;
  ApplyAi(s, g_ai_mode);
}

// console <command...>: PlayerController.ConsoleCommand on the game thread, e.g.
// "open DLCA_Master_P" to travel without the menus. The FString points at our own buffer for
// the duration of the call (an input parameter: the engine copies it).
void CmdConsole(const std::string& line, const PlayerSnapshot& s) {
  const size_t at = line.find("console") + 7;
  std::string text = line.substr(at);
  while (!text.empty() && text.front() == ' ') text.erase(text.begin());
  if (text.empty()) return LOG_WARN("[dev] usage: console <command>");
  const uintptr_t pc = s.pc;
  gt::Post([=] { call::ConsoleCommand(pc, text); });
}

void Run(const std::string& line, const PlayerSnapshot& s) {
  const auto w = Words(line);
  if (w.empty() || w[0][0] == '#') return;
  LOG_INFO("[dev] > %s", line.c_str());
  if (w[0] == "trace" && w.size() > 1 && w[1] == "stop") {
    if (g_trace_until) {  // print what was gathered so far (a closed game loses it)
      g_trace_until = 0;
      FinishTrace();
    }
  } else if (w[0] == "trace") {
    gt::StartTrace();
    g_trace_until = GetTickCount64() + 1000ull * (w.size() > 1 ? std::atoi(w[1].c_str()) : 3);
  } else if (w[0] == "watch" && w.size() >= 3) {
    std::vector<int> names;
    for (const auto& n : Split(w[2], ',')) {
      const int idx = ue::names::IndexOf(n.c_str());
      if (idx < 0) LOG_WARN("[dev] watch: no FName '%s'", n.c_str());
      else names.push_back(idx);
    }
    gt::SetWatch(names);
    g_watch_until = GetTickCount64() + 1000ull * std::atoi(w[1].c_str());
  } else if (w[0] == "call") {
    CmdCall(w, s);
  } else if (w[0] == "set") {
    CmdSet(w, s);
  } else if (w[0] == "get") {
    CmdGet(w, s);
  } else if (w[0] == "list") {
    CmdList(w, s);
  } else if (w[0] == "host") {  // tests: listen on this PC only (no firewall prompt)
    net::Host(static_cast<uint16_t>(w.size() > 1 ? std::atoi(w[1].c_str()) : net::kDefaultPort),
              "127.0.0.1");
  } else if (w[0] == "join" && w.size() > 1) {
    net::Join(w[1], static_cast<uint16_t>(w.size() > 2 ? std::atoi(w[2].c_str()) : net::kDefaultPort));
  } else if (w[0] == "disconnect") {
    net::Disconnect();
  } else if (w[0] == "droplink") {  // tests (0.11.0): the link dies without a goodbye
    net::TestDropLink();
  } else if (w[0] == "rejoin") {
    net::Rejoin();
  } else if (w[0] == "autoreconnect" && w.size() > 1) {
    net::SetAutoReconnect(static_cast<uint32_t>(std::max(0, std::atoi(w[1].c_str()))));
    LOG_INFO("[dev] a dropped link is tried again for %u s", net::AutoReconnect());
  } else if (w[0] == "link") {
    const net::Status n = net::GetStatus();
    const combat::Status c = combat::GetStatus();
    LOG_INFO("[dev] link: %s (%s) | session %u%s | down %u ms%s, try %d, %u ms left | combat %s%s, %u ms kept "
             "| resumes %u, hits owed %u, resent %u, repeated %u, died while away %u",
             net::PhaseName(n.phase), n.detail.c_str(), n.session, n.resumed ? " (continues the one before)" : "",
             n.down_ms, n.reconnecting ? " (trying again)" : "", n.retry, n.retry_left_ms, c.role.c_str(),
             c.link_waiting ? " (waiting for the link)" : "", c.keep_left_ms, c.resumes, c.hits_owed, c.hits_resent,
             c.hits_repeated, c.roster_died);
  } else if (w[0] == "liz") {
    const liz::Status z = liz::GetStatus();
    LOG_INFO("[dev] liz: readable %d | ours %s%s, %.0f units away, offered %u caught %u missed %u | the other "
             "player's %s%s, %u ms old, offered %u caught %u missed %u | last: %s / %s",
             z.readable, z.own_there ? "here" : "not here", z.own_busy ? " (throwing)" : "", z.own_dist,
             z.own_throws[1], z.own_throws[2], z.own_throws[3],
             !z.other_known ? "not told" : z.other_there ? "there" : "not there", z.other_busy ? " (throwing)" : "",
             z.other_age_ms, z.other_throws[1], z.other_throws[2], z.other_throws[3],
             z.own_line.empty() ? "-" : z.own_line.c_str(), z.other_line.empty() ? "-" : z.other_line.c_str());
  } else if (w[0] == "turrets") {  // 0.13.0: placed turrets and gun balloons
    const turrets::Status t = turrets::GetStatus();
    LOG_INFO("[dev] turrets: readable %d | here %d (destroyed %d, ours %d, holding fire %d) | other game told %d "
             "(destroyed %d, theirs %d) | health writes %u, holds %u, remote kills %u, sent %u, received %u | last: %s",
             t.readable, t.ours, t.dead, t.ally, t.silenced, t.other_known, t.other_dead, t.other_ally, t.writes,
             t.holds, t.kills, t.sent, t.received, t.last.empty() ? "-" : t.last.c_str());
  } else if (w[0] == "menu") {  // 0.12.0: what the menu walk sees now
    menu::LogScreens();
    const menu::Status m = menu::GetStatus();
    LOG_INFO("[dev] menu walk: %s%s%s, step %s%s%s, %u walks", m.available ? "usable" : "not usable",
             m.available ? "" : ": ", m.missing.c_str(), ready::StepName(m.step), m.why.empty() ? "" : ": ",
             m.why.c_str(), m.walks);
  } else if (w[0] == "menuwalk") {  // the walk alone, without the lobby (no message to the other PC)
    menu::Start("dev command");
  } else if (w[0] == "menucancel") {
    menu::Cancel("dev command");
  } else if (w[0] == "ready") {  // the lobby panel's Ready (ready 0: not ready)
    side::SetReady(w.size() < 2 || w[1] != "0");
  } else if (w[0] == "play") {  // the lobby panel's Play (host) / Go to the host (joiner)
    if (net::GetStatus().hosting) side::Play();
    else side::GoToHost();
  } else if (w[0] == "lobby") {
    const side::Status st = side::GetStatus();
    LOG_INFO("[dev] lobby: %s, menu up %d, ready %d/%d (other known %d) | play %s | go to host %d | walking %d | "
             "%s | armory: ready-up %s, state %d",
             !st.connected ? "not connected" : st.hosting ? "host" : "joiner", st.menu_up, st.own_ready,
             st.other_ready, st.other_player_known, st.play_blocked.empty() ? "can be pressed" : st.play_blocked.c_str(),
             st.can_go_to_host, st.walking, st.play.empty() ? "-" : st.play.c_str(), st.armory_on ? "on" : "off",
             st.armory);
  } else if (w[0] == "console") {
    CmdConsole(line, s);
  } else if (w[0] == "god") {
    CmdGod(w, s);
  } else if (w[0] == "restart") {
    combat::RequestRestartBoth();
  } else if (w[0] == "killwave") {  // 0.12.0, tests: the host's live enemies die (combat.h)
    combat::TestKillWave();
  } else if (w[0] == "focus") {  // two copies on one PC: the pause on loss of focus (game/focus.h)
    if (w.size() > 1) focus::SetMode(std::atoi(w[1].c_str()));
    const focus::Status f = focus::GetStatus();
    HWND fg = GetForegroundWindow();
    DWORD fg_pid = 0;
    if (fg) GetWindowThreadProcessId(fg, &fg_pid);
    LOG_INFO("[dev] focus: KeepRunning %d | another copy on this PC %s | engine %s | bPauseOnLossOfFocus now %d, "
             "was %d | %s | our window %s the focus",
             f.mode, f.others ? "yes" : "no", f.found ? f.engine.c_str() : "(not found yet)", f.current, f.original,
             f.applied ? "pause on loss of focus is OFF" : "pause on loss of focus is as the game set it",
             fg_pid == GetCurrentProcessId() ? "has" : "does not have");
  } else if (w[0] == "copymode" && w.size() > 1) {
    combat::SetCopyMode(std::atoi(w[1].c_str()));
  } else if (w[0] == "steer" && w.size() > 1) {
    steer::SetOptions(std::atoi(w[1].c_str()));
  } else if (w[0] == "combat") {
    const combat::Status c = combat::GetStatus();
    const steer::Stats st = steer::GetStats();
    LOG_INFO("[dev] combat %s: tracked %d alive %d | wave (mod) %d phase %d left %d | game wave %s%d of %d, "
             "%s, %d left | other PC %s%d of %d, %s, %d left",
             c.role.c_str(), c.tracked, c.alive, c.wave, c.wave_phase, c.wave_left, c.game.known ? "" : "(none) ",
             c.game.wave, c.game.waves, c.game.active ? "active" : "not active", c.game.left,
             c.other_game.known ? "" : "(none) ", c.other_game.wave, c.other_game.waves,
             c.other_game.active ? "active" : "not active", c.other_game.left);
    LOG_INFO("[dev] combat hits on us %u: %u by enemies we run, %u by held copies, %u melee | deaths seen: %u "
             "dead pawn, %u gone after a kill, %u gone | shots blocked %u",
             c.dmg_hits, c.dmg_ours, c.dmg_held, c.dmg_melee, c.deaths_seen_dead, c.deaths_gone_killed,
             c.deaths_gone, c.fire_blocked);
    LOG_INFO("[dev] steer: copy mode %d, options %d, %s | steered %d (%d standing, %u with a gait) | starts %u "
             "stops %u | face targets cleared %u | turn actions blocked %d",
             combat::CopyMode(), steer::Options(), st.resolved ? st.parts.c_str() : "not resolved", st.steered,
             st.idle, st.with_gait, st.starts, st.stops, st.face_cleared, st.turn_actions);
  } else if (w[0] == "ai" && w.size() > 1) {
    if (w[1] == "on") {
      g_ai_mode = 0;
      ApplyAi(s, 0);
    } else {
      const std::string m = w.size() > 2 ? w[2] : "both";
      g_ai_mode = m == "tick" ? 1 : m == "freeze" ? 2 : 3;
      g_ai_next = 0;
    }
  } else {
    LOG_WARN("[dev] unknown command");
  }
}

}  // namespace

uintptr_t ResolveTarget(const std::string& spec, const PlayerSnapshot& s) {
  if (spec == "pc") return obj::IsValid(s.pc) ? s.pc : 0;
  if (spec == "pawn") return obj::IsValid(s.pawn) ? s.pawn : 0;
  if (spec == "weapon") {
    Prop p;
    if (!obj::IsValid(s.pawn) || !ue::reflection::FindProp(obj::ClassOf(s.pawn), "Weapon", p)) return 0;
    const uintptr_t wpn = ue::RPtr(s.pawn + p.offset);
    return obj::IsValid(wpn) ? wpn : 0;
  }
  if (!spec.empty() && spec[0] == '=') return obj::FindByPath(spec.c_str() + 1);
  if (!spec.empty() && spec[0] == '#') {
    const uintptr_t o = obj::At(std::atoi(spec.c_str() + 1));
    return obj::IsValid(o) ? o : 0;
  }
  const bool by_dist = spec.rfind("near:", 0) == 0, first = spec.rfind("first:", 0) == 0;
  if (by_dist || first) {
    const uintptr_t cls = ClassByName(spec.substr(by_dist ? 5 : 6));
    if (!cls) return 0;
    const auto inst = Instances(cls, by_dist && s.has_pawn ? s.location : nullptr);
    for (const auto& [d, o] : inst)
      if (o != s.pawn) return o;
    return 0;
  }
  return 0;
}

bool GodOn() { return g_god_pawn.load(std::memory_order_relaxed) != 0; }

void Tick(const PlayerSnapshot& s) {
  static int enabled = -1;
  static std::wstring path;
  static ULONGLONG next_poll = 0;
  if (enabled < 0) {
    enabled = GetPrivateProfileIntW(L"Dev", L"Commands", 0, core::paths::IniPath().c_str());
    // A second copy of the game on this PC reads its own file (InfiniteTogether.2.cmd), so a
    // test can talk to each copy; a copy without a slot (core/copy.h) takes no commands.
    path = core::paths::CmdPath();
    if (path.empty()) enabled = 0;
    if (enabled)
      LOG_INFO("[dev] developer commands enabled (%s)",
               core::paths::Narrow(path.substr(path.find_last_of(L'\\') + 1)).c_str());
  }
  if (!enabled) return;
  if (g_god_pawn && s.pawn != g_god_pawn && obj::IsValid(s.pawn)) g_god_pawn = s.pawn;  // respawn
  TickAi(s);
  const ULONGLONG now = GetTickCount64();
  if (g_trace_until && now >= g_trace_until) {
    g_trace_until = 0;
    FinishTrace();
  }
  if (g_watch_until && now >= g_watch_until) {
    g_watch_until = 0;
    gt::SetWatch({});
  }
  FlushWatch();
  if (now < next_poll) return;
  next_poll = now + 250;
  if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) return;
  std::vector<std::string> lines;
  {
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
      while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
      lines.push_back(line);
    }
  }
  DeleteFileW(path.c_str());
  for (const auto& l : lines) Run(l, s);
}

}  // namespace it::game::devcmd
