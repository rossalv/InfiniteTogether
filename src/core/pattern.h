#pragma once
#include <windows.h>

#include <cstdint>
#include <vector>

// IDA-style byte signatures ("8B 0D ?? ?? ?? ?? 85 C9"), scanned relative to a module
// (the exe has ASLR, so never store absolute addresses).
// Every signature used by the mod is documented in docs/signatures.md.
namespace it::core::pattern {

// All matches inside the named section (e.g. ".text"), at most `limit`.
std::vector<uintptr_t> FindAll(HMODULE module, const char* signature, const char* section = ".text",
                               size_t limit = 8);

// The single match, or 0 if there are none or more than one (ambiguous = unsafe).
uintptr_t FindUnique(HMODULE module, const char* signature, const char* section = ".text");

// Matches `signature` everywhere in the section and reads the 4-byte absolute address at
// `operand_offset` of each match. Returns that address only if EVERY match agrees (inlined
// copies of the same code are fine), else 0.
uintptr_t ResolveAbsOperand(HMODULE module, const char* signature, int operand_offset,
                            const char* section = ".text");

// Follows a rel32 displacement located at `at` (e.g. the operand of E8/E9): returns target.
uintptr_t ResolveRel32(uintptr_t at);

// Returns [start, size) of a PE section, or {0,0}.
struct Range {
  uintptr_t start = 0;
  size_t size = 0;
};
Range Section(HMODULE module, const char* name);

}  // namespace it::core::pattern
