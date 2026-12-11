#include "core/pattern.h"

#include <cstring>
#include <string>

namespace it::core::pattern {
namespace {

// -1 = wildcard
std::vector<int> Parse(const char* sig) {
  std::vector<int> out;
  for (const char* p = sig; *p;) {
    if (*p == ' ') {
      ++p;
      continue;
    }
    if (*p == '?') {
      out.push_back(-1);
      ++p;
      if (*p == '?') ++p;
      continue;
    }
    char byte[3] = {p[0], p[1] ? p[1] : '\0', '\0'};
    out.push_back(static_cast<int>(std::strtoul(byte, nullptr, 16)));
    p += p[1] ? 2 : 1;
  }
  return out;
}

}  // namespace

Range Section(HMODULE module, const char* name) {
  auto base = reinterpret_cast<uintptr_t>(module);
  auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
  if (dos->e_magic != IMAGE_DOS_SIGNATURE) return {};
  auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
  auto sec = IMAGE_FIRST_SECTION(nt);
  for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++sec) {
    char sname[9] = {};
    std::memcpy(sname, sec->Name, 8);
    if (std::strcmp(sname, name) == 0) return {base + sec->VirtualAddress, sec->Misc.VirtualSize};
  }
  return {};
}

std::vector<uintptr_t> FindAll(HMODULE module, const char* signature, const char* section,
                               size_t limit) {
  std::vector<uintptr_t> hits;
  const std::vector<int> pat = Parse(signature);
  const Range r = Section(module, section);
  if (pat.empty() || r.size < pat.size()) return hits;

  const auto* data = reinterpret_cast<const uint8_t*>(r.start);
  const size_t last = r.size - pat.size();
  for (size_t i = 0; i <= last; ++i) {
    size_t j = 0;
    for (; j < pat.size(); ++j)
      if (pat[j] != -1 && data[i + j] != static_cast<uint8_t>(pat[j])) break;
    if (j == pat.size()) {
      hits.push_back(r.start + i);
      if (hits.size() >= limit) break;
    }
  }
  return hits;
}

uintptr_t FindUnique(HMODULE module, const char* signature, const char* section) {
  auto hits = FindAll(module, signature, section, 2);
  return hits.size() == 1 ? hits[0] : 0;
}

uintptr_t ResolveAbsOperand(HMODULE module, const char* signature, int operand_offset,
                            const char* section) {
  const auto hits = FindAll(module, signature, section, 256);
  uintptr_t addr = 0;
  for (uintptr_t h : hits) {
    uint32_t v;
    std::memcpy(&v, reinterpret_cast<const void*>(h + operand_offset), sizeof(v));
    if (!addr)
      addr = v;
    else if (addr != v)
      return 0;  // inconsistent: signature is ambiguous
  }
  return addr;
}

uintptr_t ResolveRel32(uintptr_t at) {
  int32_t rel;
  std::memcpy(&rel, reinterpret_cast<const void*>(at), sizeof(rel));
  return at + sizeof(rel) + static_cast<intptr_t>(rel);
}

}  // namespace it::core::pattern
