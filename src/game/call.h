#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// Calling UnrealScript functions (script or native) from our code, through ProcessEvent
// (Phase 4). The parameter layout comes from reflection: a UFunction is a UStruct whose
// children are its parameters (plus locals for script functions), each with an offset.
// Only POD parameters are supported (int, float, byte, bool, object/class pointers, FName,
// plain structs such as Vector/Rotator). FString/TArray parameters are refused: the engine
// would own/free that memory.
namespace it::game::call {

struct Param {
  std::string name;
  std::string type;  // property class, e.g. "FloatProperty"
  int offset = 0;
  int size = 0;  // ElementSize
};

struct Function {
  uintptr_t ptr = 0;  // UFunction
  std::string path;   // e.g. "Engine.Actor.Spawn"
  std::vector<Param> params;
  int buffer_size = 0;  // covers every child property, plus slack
  bool pod_only = true;
  const Param* Find(const char* name) const;
};

// Looks the function up by path ("Package.Class.Function"), cached after the first success.
// Read-only; any thread. Returns nullptr if not found or not a Function.
const Function* Describe(const char* path);

// A zero-initialized parameter block for one call.
class Params {
 public:
  explicit Params(const Function& f) : f_(&f), buf_(static_cast<size_t>(f.buffer_size), 0) {}
  template <typename T>
  bool Set(const char* name, const T& v) {
    const Param* p = f_->Find(name);
    if (!p || p->size < static_cast<int>(sizeof(T))) return false;
    std::memcpy(buf_.data() + p->offset, &v, sizeof(T));
    return true;
  }
  template <typename T>
  bool Get(const char* name, T& out) const {
    const Param* p = f_->Find(name);
    if (!p || p->size < static_cast<int>(sizeof(T))) return false;
    std::memcpy(&out, buf_.data() + p->offset, sizeof(T));
    return true;
  }
  void* Data() { return buf_.data(); }
  const Function& Func() const { return *f_; }

 private:
  const Function* f_;
  std::vector<uint8_t> buf_;
};

// Calls `f` on `obj` via the original (unhooked) ProcessEvent. GAME THREAD ONLY. Validates
// obj and the UFunction first; returns false (and logs) instead of calling on anything stale.
bool Invoke(uintptr_t obj, Params& p);

}  // namespace it::game::call
