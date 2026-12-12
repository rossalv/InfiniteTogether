#include "game/call.h"

#include <algorithm>
#include <cstdio>
#include <mutex>
#include <unordered_map>

#include "core/log.h"
#include "core/safe_read.h"
#include "game/game_thread.h"
#include "ue/objects.h"
#include "ue/reflection.h"

namespace it::game::call {
namespace {
namespace obj = ue::objects;

constexpr int kSlack = 256;

// UFunction header fields after UStruct (Infinite, exe in version.h). Derived 2026-12-11 by
// reading Engine.Actor.Spawn / SkeletalMeshComponent.SetSkeletalMesh /
// Actor.XSetLocalLocationAndMoveActor live (tools/recon, ReadProcessMemory) and matching
// them to reflection: +0x70 FunctionFlags (0x400 = FUNC_Native), +0x74 WORD iNative
// (267 = stock SetLocation's native index), +0x81 BYTE NumParms, +0x82 WORD ParmsSize,
// +0x84 WORD ReturnValueOffset. Each function re-verifies NumParms/ParmsSize against its own
// reflected parameters before iNative is trusted (see Describe).
constexpr uintptr_t kFuncFlagsOff = 0x70;
constexpr uintptr_t kINativeOff = 0x74;
constexpr uintptr_t kNumParmsOff = 0x81;
constexpr uintptr_t kParmsSizeOff = 0x82;
constexpr uint32_t kFuncNative = 0x400;

// Returns iNative, or -1 if the header does not match this function's reflected params
// (e.g. a script function, whose children also include locals).
int ReadNativeIndex(uintptr_t fn, size_t num_params, int params_end) {
  uint32_t flags = 0;
  uint8_t num = 0;
  uint16_t size = 0, inative = 0;
  if (!core::SafeRead(fn + kFuncFlagsOff, flags) || !core::SafeRead(fn + kNumParmsOff, num) ||
      !core::SafeRead(fn + kParmsSizeOff, size) || !core::SafeRead(fn + kINativeOff, inative))
    return -1;
  const int aligned_end = (params_end + 3) & ~3;
  if (num != num_params || (size != params_end && size != aligned_end)) return -1;
  if (!(flags & kFuncNative)) return 0;  // script function
  return inative;
}  // beyond the last child: covers ParmsSize padding we cannot see

std::mutex g_mutex;
std::unordered_map<std::string, Function> g_cache;  // node-based: pointers stay valid

bool IsPod(const std::string& type) {
  return type == "IntProperty" || type == "FloatProperty" || type == "ByteProperty" ||
         type == "BoolProperty" || type == "ObjectProperty" || type == "ClassProperty" ||
         type == "NameProperty" || type == "StructProperty" || type == "ComponentProperty";
}
}  // namespace

const Param* Function::Find(const char* name) const {
  for (const auto& p : params)
    if (p.name == name) return &p;
  return nullptr;
}

const Function* Describe(const char* path) {
  {
    std::lock_guard lock(g_mutex);
    auto it = g_cache.find(path);
    if (it != g_cache.end()) return &it->second;
  }
  const uintptr_t fn = obj::FindByPath(path, "Function");
  if (!fn) {
    LOG_WARN("Call: function %s not found", path);
    return nullptr;
  }
  Function f;
  f.ptr = fn;
  f.path = path;
  int end = 0;
  ue::reflection::ForEachProp(fn, false, [&](const ue::reflection::Prop& p) {
    if (p.offset < 0 || p.offset > 0x4000 || p.elem_size <= 0 || p.elem_size > 0x1000) {
      f.pod_only = f.pod_or_str = false;  // nonsense layout: refuse to call this one
      return false;
    }
    f.params.push_back({p.name, p.type, p.offset, p.elem_size});
    if (!IsPod(p.type)) {
      f.pod_only = false;
      if (p.type != "StrProperty") f.pod_or_str = false;
    }
    end = std::max(end, p.offset + p.elem_size);
    return f.params.size() < 64;
  });
  f.buffer_size = end + kSlack;
  f.native_index = ReadNativeIndex(fn, f.params.size(), end);
  std::string sig;
  for (const auto& p : f.params) {
    char buf[96];
    std::snprintf(buf, sizeof(buf), "%s%s %s@+0x%X/%d", sig.empty() ? "" : ", ",
                  p.type.c_str(), p.name.c_str(), p.offset, p.size);
    sig += buf;
  }
  char nat[64] = "";
  if (f.native_index > 0)
    std::snprintf(nat, sizeof(nat), " [numbered native %d: calls refused]", f.native_index);
  else if (f.native_index < 0)
    std::snprintf(nat, sizeof(nat), " [header unverified]");
  LOG_INFO("Call: %s @%p (%s)%s%s", path, reinterpret_cast<void*>(fn), sig.c_str(),
           f.pod_only ? "" : " [has non-POD params: calls refused]", nat);
  std::lock_guard lock(g_mutex);
  return &g_cache.emplace(path, std::move(f)).first->second;
}

namespace {
bool InvokeImpl(uintptr_t target, Params& p, bool allow_strings) {
  const Function& f = p.Func();
  if (!gt::IsGameThread()) {
    LOG_ERROR("Call: %s invoked off the game thread (refused)", f.path.c_str());
    return false;
  }
  if (!f.pod_only && !(allow_strings && f.pod_or_str)) {
    LOG_ERROR("Call: %s has non-POD params (refused)", f.path.c_str());
    return false;
  }
  if (f.native_index > 0) {
    LOG_ERROR("Call: %s is numbered native %d, not callable via ProcessEvent (refused)",
              f.path.c_str(), f.native_index);
    return false;
  }
  if (!obj::IsValid(target) || !obj::IsValid(f.ptr)) {
    LOG_WARN("Call: %s target or function no longer valid (skipped)", f.path.c_str());
    return false;
  }
  return gt::CallProcessEvent(target, f.ptr, p.Data());
}
}  // namespace

bool Invoke(uintptr_t target, Params& p) { return InvokeImpl(target, p, false); }
bool InvokeWithStrings(uintptr_t target, Params& p) { return InvokeImpl(target, p, true); }

bool ConsoleCommand(uintptr_t pc, const std::string& command) {
  static const Function* fn = nullptr;  // looked up again until found (a lookup before the
  if (!fn) fn = Describe("Engine.PlayerController.ConsoleCommand");  // engine is up can fail)
  if (!fn || fn->native_index != 0) {
    LOG_WARN("[call] PlayerController.ConsoleCommand not callable");
    return false;
  }
  // `pc` was sampled on another thread a frame or more ago: it must still be a live
  // PlayerController (a load can free it and reuse the slot for another class).
  static uintptr_t pc_cls = 0;
  if (!pc_cls) pc_cls = obj::FindByPath("Engine.PlayerController", "Class");
  if (!gt::IsGameThread() || !obj::IsValid(pc) || !pc_cls ||
      !ue::reflection::IsA(obj::ClassOf(pc), pc_cls)) {
    LOG_WARN("[call] console '%s': not on the game thread or no player controller", command.c_str());
    return false;
  }
  // The FString points at our own buffer for the duration of the call: an input parameter, the
  // engine copies it (see InvokeWithStrings). Bytes widen as unsigned (no sign extension).
  std::wstring w;
  w.reserve(command.size());
  for (const char ch : command) w.push_back(static_cast<wchar_t>(static_cast<unsigned char>(ch)));
  struct FString {
    const wchar_t* data;
    int32_t num, max;
  } str{w.c_str(), static_cast<int32_t>(w.size() + 1), static_cast<int32_t>(w.size() + 1)};
  Params pr(*fn);
  if (!pr.Set("Command", str)) {
    LOG_WARN("[call] console: no Command parameter");
    return false;
  }
  pr.Set("bWriteToLog", static_cast<uint32_t>(1));
  const bool ok = InvokeWithStrings(pc, pr);
  LOG_INFO("[call] console '%s' -> %s", command.c_str(), ok ? "called" : "REFUSED");
  return ok;
}

}  // namespace it::game::call
