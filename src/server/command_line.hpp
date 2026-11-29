#pragma once

#include <string>

namespace llama_serve {

// Arguments for `llama serve`.
struct ServeArgs {
  std::string repo;       // HF repo with quant, e.g. "org/model-GGUF:Q8_0"
  std::string model_file; // local gguf path (used when repo is empty)
  std::string host = "127.0.0.1";
  int port = 8009;
  int context = 4096;
  bool jinja = true;
  int gpu_layers = -1;    // -1 = omit flag
};

// Argument string after the executable (UTF-8, for tests/logging).
std::string BuildArgs(const ServeArgs& args);

// Full command line for CreateProcessW (quoted exe + args).
std::wstring BuildCommandLine(const ServeArgs& args, const std::wstring& exe);

}  // namespace llama_serve
