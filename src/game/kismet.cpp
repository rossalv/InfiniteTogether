#include "game/kismet.h"

#include <windows.h>

#include <cstring>
#include <string>
#include <vector>

#include "core/log.h"
#include "core/safe_read.h"
#include "game/call.h"
#include "game/game_thread.h"
#include "ue/layout.h"
#include "ue/mem.h"
#include "ue/names.h"
#include "ue/objects.h"
#include "ue/reflection.h"

namespace it::game::kismet {
namespace {

namespace obj = ue::objects;
namespace rf = ue::reflection;
using rf::Prop;

// UArrayProperty::Inner and UStructProperty::Struct: the first field after UProperty, at the
// same offset as UBoolProperty::BitMask (+0x58, docs/offsets.md, used by combat.cpp). Every
// pointer read there is checked to be a live object of the expected class before use.
constexpr uintptr_t kPropTargetOff = 0x58;

// An array-of-structs property: the array field and its element struct.
struct StructArray {
  Prop array;
  uintptr_t elem = 0;  // the element's ScriptStruct
  int elem_size = 0;   // the element's size (Inner's ElementSize)
};

bool ClassNamed(uintptr_t o, const char* name) { return o && obj::IsValid(o) && obj::NameOf(obj::ClassOf(o)) == name; }

bool ResolveArray(uintptr_t owner, const char* name, StructArray& out) {
  if (!rf::FindProp(owner, name, out.array) || out.array.type != "ArrayProperty" || out.array.elem_size != 12)
    return false;
  uintptr_t inner = 0, elem = 0;
  int32_t size = 0;
  if (!core::SafeRead(out.array.ptr + kPropTargetOff, inner) || !ClassNamed(inner, "StructProperty")) return false;
  if (!core::SafeRead(inner + kPropTargetOff, elem) || !ClassNamed(elem, "ScriptStruct")) return false;
  if (ue::L().prop_elem_size < 0 || !core::SafeRead(inner + ue::L().prop_elem_size, size) || size < 8 || size > 512)
    return false;
  out.elem = elem;
  out.elem_size = size;
  return true;
}

// Fields, resolved once by name (sampler thread).
struct Fields {
  int state = 0;  // 0 not tried, 1 ok, -1 failed (logged once)
  uintptr_t seq_op = 0;      // Engine.SequenceOp
  int dialog_name = -1;      // FName index of "XSeqAct_DisplayModalDialog"
  uintptr_t dialog_cls = 0;  // that class, once seen
  StructArray outputs;       // SequenceOp.OutputLinks (SeqOpOutputLink)
  // The link's name: SeqOpOutputLink.XLinkName (FName) on this build, where the stock UE3
  // LinkDesc string is stripped (read from the running game 2026-12-12: SeqOpOutputLink is
  // 32 bytes: Links +0x0, XLinkName +0xC, bools +0x14, LinkedOp +0x18, ActivateDelay +0x1C).
  // LinkDesc (FString) is the fallback for builds that keep it.
  Prop link_name;
  bool name_is_fname = true;
  StructArray links;         // SeqOpOutputLink.Links (SeqOpOutputInputLink)
  Prop linked_op, input_idx; // SeqOpOutputInputLink.LinkedOp / InputLinkIdx
} g_f;

bool Resolve() {
  if (g_f.state) return g_f.state > 0;
  g_f.state = -1;
  const char* missing = nullptr;
  g_f.seq_op = obj::FindByPath("Engine.SequenceOp", "Class");
  g_f.dialog_name = ue::names::IndexOf("XSeqAct_DisplayModalDialog");
  if (!g_f.seq_op) missing = "Engine.SequenceOp";
  else if (g_f.dialog_name < 0) missing = "the name XSeqAct_DisplayModalDialog";
  else if (!ResolveArray(g_f.seq_op, "OutputLinks", g_f.outputs)) missing = "SequenceOp.OutputLinks";
  else if (!(rf::FindProp(g_f.outputs.elem, "XLinkName", g_f.link_name) && g_f.link_name.type == "NameProperty") &&
           !(rf::FindProp(g_f.outputs.elem, "LinkDesc", g_f.link_name) && g_f.link_name.type == "StrProperty"))
    missing = "SeqOpOutputLink.XLinkName (or LinkDesc)";
  else if (!ResolveArray(g_f.outputs.elem, "Links", g_f.links)) missing = "SeqOpOutputLink.Links";
  else if (!rf::FindProp(g_f.links.elem, "LinkedOp", g_f.linked_op) || g_f.linked_op.type != "ObjectProperty")
    missing = "SeqOpOutputInputLink.LinkedOp";
  else if (!rf::FindProp(g_f.links.elem, "InputLinkIdx", g_f.input_idx) || g_f.input_idx.type != "IntProperty")
    missing = "SeqOpOutputInputLink.InputLinkIdx";
  // Every field must lie inside its element.
  else if (g_f.link_name.offset < 0 ||
           g_f.link_name.offset + (g_f.link_name.type == "NameProperty" ? 8 : 12) > g_f.outputs.elem_size ||
           g_f.links.array.offset < 0 || g_f.links.array.offset + 12 > g_f.outputs.elem_size ||
           g_f.linked_op.offset < 0 || g_f.linked_op.offset + 4 > g_f.links.elem_size ||
           g_f.input_idx.offset < 0 || g_f.input_idx.offset + 4 > g_f.links.elem_size)
    missing = "a link field outside its struct";
  if (missing) {
    LOG_WARN("[kismet] restart step: %s not found: the restart button cannot use the arena's restart", missing);
    return false;
  }
  g_f.name_is_fname = g_f.link_name.type == "NameProperty";
  LOG_INFO("[kismet] OutputLinks +0x%X (elem %d: %s +0x%X, Links +0x%X (elem %d: LinkedOp +0x%X, "
           "InputLinkIdx +0x%X))",
           g_f.outputs.array.offset, g_f.outputs.elem_size, g_f.link_name.name.c_str(), g_f.link_name.offset,
           g_f.links.array.offset, g_f.links.elem_size, g_f.linked_op.offset, g_f.input_idx.offset);
  g_f.state = 1;
  return true;
}

// The class object named XSeqAct_DisplayModalDialog (its package is not needed).
uintptr_t DialogClass(const std::vector<uintptr_t>& all) {
  if (g_f.dialog_cls && obj::IsValid(g_f.dialog_cls)) return g_f.dialog_cls;
  g_f.dialog_cls = 0;
  const int name_off = ue::L().obj_name;
  for (const uintptr_t o : all) {
    if (!o || ue::RI32(o + name_off) != g_f.dialog_name || ue::RI32(o + name_off + 4) != 0) continue;
    if (obj::NameOf(obj::ClassOf(o)) == "Class") return g_f.dialog_cls = o;
  }
  return 0;
}

std::string ReadString(uintptr_t at) {  // an FString, ASCII only, at most 63 characters
  ue::TArrayRaw s{};
  if (!core::SafeRead(at, s) || !s.data || s.num < 1 || s.num > 64) return {};
  wchar_t buf[64] = {};
  if (!core::SafeCopy(buf, reinterpret_cast<const void*>(static_cast<uintptr_t>(s.data)), s.num * sizeof(wchar_t)))
    return {};
  std::string out;
  for (uint32_t i = 0; i < s.num && buf[i]; ++i) out.push_back(buf[i] < 0x80 ? static_cast<char>(buf[i]) : '?');
  return out;
}

// The op that `dialog`'s output named `link` leads to (its first target). `link_index` is the
// FName index of `link` (used when the link name is an FName).
bool LinkTarget(uintptr_t dialog, const char* link, int link_index, Step& out) {
  ue::TArrayRaw outs{};
  if (!core::SafeRead(dialog + g_f.outputs.array.offset, outs) || !outs.data || outs.num > 32) return false;
  for (uint32_t i = 0; i < outs.num; ++i) {
    const uintptr_t e = outs.data + i * static_cast<uintptr_t>(g_f.outputs.elem_size);
    if (g_f.name_is_fname) {
      int32_t fname[2] = {-1, -1};  // {Index, Number}
      if (!core::SafeRead(e + g_f.link_name.offset, fname) || fname[0] != link_index || fname[1] != 0) continue;
    } else if (ReadString(e + g_f.link_name.offset) != link) {
      continue;
    }
    ue::TArrayRaw targets{};
    if (!core::SafeRead(e + g_f.links.array.offset, targets) || !targets.data || targets.num < 1 || targets.num > 32)
      return false;
    const uintptr_t t = targets.data;  // the first target
    const uintptr_t op = ue::RPtr(t + g_f.linked_op.offset);
    const int32_t input = ue::RI32(t + g_f.input_idx.offset);
    if (!op || !obj::IsValid(op) || !rf::IsA(obj::ClassOf(op), g_f.seq_op) || input < 0 || input > 32) return false;
    out.op = op;
    out.cls = obj::ClassOf(op);
    out.name = obj::NameOf(op);
    out.input = input;
    out.path = obj::PathOf(op);
    return true;
  }
  return false;
}

}  // namespace

bool GamePaused(uintptr_t pc) {
  static Prop world_info, pauser;  // Actor.WorldInfo, WorldInfo.Pauser (resolved once)
  static int state = 0;
  if (!state) {
    const uintptr_t actor = obj::FindByPath("Engine.Actor", "Class");
    const uintptr_t wi_cls = obj::FindByPath("Engine.WorldInfo", "Class");
    state = actor && wi_cls && rf::FindProp(actor, "WorldInfo", world_info) &&
                    world_info.type == "ObjectProperty" && rf::FindProp(wi_cls, "Pauser", pauser) &&
                    pauser.type == "ObjectProperty"
                ? 1
                : -1;
    if (state < 0) LOG_WARN("[kismet] Actor.WorldInfo / WorldInfo.Pauser not found: pauses are not detected");
  }
  if (state < 0 || !pc || !obj::IsValid(pc)) return false;
  const uintptr_t wi = ue::RPtr(pc + world_info.offset);
  if (!wi || !obj::IsValid(wi)) return false;
  return ue::RPtr(wi + pauser.offset) != 0;
}

bool FindRestartRoom(Step& out) {
  out = Step{};
  if (!obj::Ready() || !rf::Ready() || !Resolve()) return false;
  const std::vector<uintptr_t> all = obj::Snapshot();
  const uintptr_t cls = DialogClass(all);
  if (!cls) return false;  // its package is not loaded: not in an arena
  static int restart_name = -1;  // FName index of "RestartRoom" (exists once an arena was loaded)
  if (g_f.name_is_fname && restart_name < 0) restart_name = ue::names::IndexOf("RestartRoom");
  if (g_f.name_is_fname && restart_name < 0) return false;
  for (const uintptr_t o : all) {
    if (!o || obj::ClassOf(o) != cls || !obj::IsValid(o)) continue;
    // Only ops placed in a loaded level ("<level>.TheWorld.PersistentLevel...."), not the
    // prefab's archetypes or the class default object.
    const std::string path = obj::PathOf(o);
    if (path.find(".TheWorld.") == std::string::npos) continue;
    Step s;
    if (!LinkTarget(o, "RestartRoom", restart_name, s)) continue;
    if (!out.found) {
      out = s;
      LOG_INFO("[kismet] restart step: %s -> %s input %d", path.c_str(), s.path.c_str(), s.input);
    } else {
      LOG_INFO("[kismet] restart step: also %s -> %s (not used)", path.c_str(), s.path.c_str());
    }
    ++out.found;
  }
  return out.found > 0;
}

bool Fire(const Step& s) {
  static const call::Function* fn = nullptr;
  if (!fn) fn = call::Describe("Engine.SequenceOp.ForceActivateInput");
  if (!fn || fn->native_index != 0 || !gt::IsGameThread()) {
    LOG_WARN("[kismet] SequenceOp.ForceActivateInput not callable here");
    return false;
  }
  // Found a frame or more ago on another thread: the level may have streamed out since.
  if (!s.op || !obj::IsValid(s.op) || obj::ClassOf(s.op) != s.cls || obj::NameOf(s.op) != s.name) {
    LOG_WARN("[kismet] the restart step %s is gone", s.path.c_str());
    return false;
  }
  call::Params p(*fn);
  if (!p.Set("InputIdx", s.input)) {
    LOG_WARN("[kismet] ForceActivateInput: no InputIdx parameter");
    return false;
  }
  const bool ok = call::Invoke(s.op, p);
  LOG_INFO("[kismet] %s.ForceActivateInput(%d) -> %s", s.path.c_str(), s.input, ok ? "called" : "REFUSED");
  return ok;
}

}  // namespace it::game::kismet
