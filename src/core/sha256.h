#pragma once
#include <string>

namespace it::core {

// Uppercase hex SHA-256 of a file, or empty string on failure (uses Windows CNG).
std::string Sha256File(const std::wstring& path);

}  // namespace it::core
