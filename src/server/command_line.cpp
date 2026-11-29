#include "server/command_line.hpp"

#include "util/str.hpp"

namespace llama_serve {

namespace {

// Portable roots and model names may contain spaces; llama-server parses
// each flag as a single argv entry, so quote only when needed.
std::string QuoteIfNeeded(const std::string& value) {
  if (value.find_first_of(" \t\"") == std::string::npos) return value;
  std::string out = "\"";
  out += value;
  out += '"';
  return out;
}

}  // namespace

std::string BuildArgs(const ServeArgs& args) {
  std::string out = "serve";

  if (!args.repo.empty()) {
    out += " -hf " + args.repo;
  } else if (!args.model_file.empty()) {
    out += " -m " + QuoteIfNeeded(args.model_file);
  }

  out += " --host " + args.host;
  out += " --port " + std::to_string(args.port);
  out += " --ctx-size " + std::to_string(args.context);

  if (args.jinja) out += " --jinja";
  if (args.gpu_layers >= 0) {
    out += " -ngl " + std::to_string(args.gpu_layers);
  }
  return out;
}

std::wstring BuildCommandLine(const ServeArgs& args, const std::wstring& exe) {
  std::wstring cmd;
  cmd.reserve(exe.size() + 64);
  cmd += L'"';
  cmd += exe;
  cmd += L'"';
  cmd += L' ';
  cmd += str::Utf8ToWide(BuildArgs(args));
  return cmd;
}

}  // namespace llama_serve
