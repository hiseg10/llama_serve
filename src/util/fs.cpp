#include "util/fs.hpp"

#include <windows.h>

namespace llama_serve::fs {

std::filesystem::path ExeDir() {
  wchar_t buffer[MAX_PATH]{};
  const DWORD len = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
  if (len == 0 || len >= MAX_PATH) {
    return std::filesystem::current_path();
  }
  return std::filesystem::path(buffer).parent_path();
}

bool EnsureDir(const std::filesystem::path& path) {
  std::error_code ec;
  if (std::filesystem::exists(path, ec)) return true;
  return std::filesystem::create_directories(path, ec) && !ec;
}

}  // namespace llama_serve::fs
