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
  bool pod_or_str = true;  // every non-POD parameter is a StrProperty (see InvokeWithStrings)
  // UFunction::iNative: >0 = a numbered native (stock UE3 "native(N)"). Those read their
  // parameters from the script bytecode stream, not from the ProcessEvent buffer, so calling
  // them this way passes garbage: Invoke refuses them. -1 = header layout not verified.
  int native_index = -1;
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
  // By position (declaration order), for functions whose parameter names we do not know.
  template <typename T>
  bool SetAt(size_t index, const T& v) {
    if (index >= f_->params.size()) return false;
    const Param& p = f_->params[index];
    if (p.size < static_cast<int>(sizeof(T))) return false;
    std::memcpy(buf_.data() + p.offset, &v, sizeof(T));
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

// Like Invoke, but also allows StrProperty parameters (and nothing else non-POD). For
// developer tools only (devcmd "console"). Input strings must point at caller memory that
// outlives the call (the engine copies them); an FString the engine writes back (e.g. a
// ReturnValue) is engine-allocated and deliberately leaked: never free it with our allocator.
bool InvokeWithStrings(uintptr_t obj, Params& p);

// PlayerController.ConsoleCommand(command) on `pc` (ASCII command, e.g. "LoadCheckpoint").
// GAME THREAD ONLY. Logs the outcome; false if the call was refused or not possible.
bool ConsoleCommand(uintptr_t pc, const std::string& command);

}  // namespace it::game::call
