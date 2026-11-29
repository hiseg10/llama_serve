#pragma once

#include <string>

#include "util/win32.hpp"

namespace llama_serve {

// Owns the llama.exe child process inside a job object so the whole tree
// dies with llama_serve (no orphans after the tray exits).
// Not thread-safe: the owner serializes Start/Stop/Running/ExitCode.
class ServerProcess {
 public:
  ServerProcess() = default;
  ~ServerProcess();

  ServerProcess(const ServerProcess&) = delete;
  ServerProcess& operator=(const ServerProcess&) = delete;

  // Starts the process. cmd_line must include the quoted executable path.
  bool Start(const std::wstring& cmd_line, const std::wstring& work_dir);

  // Terminates the job (kills llama.exe and children).
  void Stop();

  bool Running() const;
  unsigned long ExitCode() const;

 private:
  win32::Handle process_;
  win32::Handle job_;
};

}  // namespace llama_serve
