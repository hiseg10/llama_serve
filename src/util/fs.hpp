#pragma once

#include <filesystem>

namespace llama_serve::fs {

// Directory containing the running executable (portable root).
std::filesystem::path ExeDir();

// Creates the directory (and parents) if missing. Returns true if it exists.
bool EnsureDir(const std::filesystem::path& path);

}  // namespace llama_serve::fs
