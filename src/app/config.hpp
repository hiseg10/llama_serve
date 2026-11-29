#pragma once

#include <filesystem>
#include <string>

#include <nlohmann/json.hpp>

namespace llama_serve {

// Portable configuration stored as config.json next to the executable.
struct Config {
  std::string host = "127.0.0.1";
  int port = 8009;
  std::string llama_exe = "llama.exe";
  std::string default_repo;              // e.g. unsloth/Qwen3.5-2B-GGUF:Q8_0
  std::string local_model;               // e.g. models/model.Q8_0.gguf
  std::string models_dir = "models";
  int context_size = 4096;
  bool jinja = true;
  int gpu_layers = -1;                   // -1 = auto

  static Config FromJson(const nlohmann::json& j);
  nlohmann::json ToJson() const;

  static Config Load(const std::filesystem::path& path);
  void Save(const std::filesystem::path& path) const;
};

}  // namespace llama_serve
