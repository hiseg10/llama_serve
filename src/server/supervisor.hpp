#pragma once

#include <filesystem>
#include <string>

#include "app/config.hpp"
#include "server/process.hpp"

namespace llama_serve {

enum class ServerState { Stopped, Starting, Running, Error };

// UI label for the state (PT-BR).
const char* ToString(ServerState state);

// Largest *.gguf inside models_dir; empty path when there is none.
std::filesystem::path PickLocalGguf(const std::filesystem::path& models_dir);
std::filesystem::path ResolveLocalModel(const Config& config,
                                        const std::filesystem::path& exe_dir);

// Supervises llama.exe: start/stop + /health polling.
// Not thread-safe: drive it from one thread (the tray UI thread in Fase 4).
class Supervisor {
 public:
  explicit Supervisor(Config config);

  bool Start();
  void Stop();

  // Replaces config.json data after the models dialog changes the default.
  void SetConfig(Config config);

  ServerState state() const { return state_; }
  const Config& config() const { return config_; }
  const std::string& last_error() const { return last_error_; }

  // Polls http://host:port/health (Fase 3). Call it ~1x per second.
  void PollHealth();

 private:
  Config config_;
  ServerProcess process_;
  ServerState state_ = ServerState::Stopped;
  std::string last_error_;
};

}  // namespace llama_serve
