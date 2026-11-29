#include "util/log.hpp"

#include <cstdio>
#include <mutex>

namespace llama_serve::log {
namespace {

Level g_level = Level::Info;
std::mutex g_mutex;

const char* LevelName(Level level) {
  switch (level) {
    case Level::Debug: return "DEBUG";
    case Level::Info: return "INFO ";
    case Level::Warn: return "WARN ";
    case Level::Error: return "ERROR";
  }
  return "?????";
}

}  // namespace

void SetLevel(Level level) { g_level = level; }

void Write(Level level, const std::string& message) {
  if (static_cast<int>(level) < static_cast<int>(g_level)) return;
  std::lock_guard<std::mutex> lock(g_mutex);
  std::fprintf(stderr, "[%s] %s\n", LevelName(level), message.c_str());
}

void Debug(const std::string& message) { Write(Level::Debug, message); }
void Info(const std::string& message) { Write(Level::Info, message); }
void Warn(const std::string& message) { Write(Level::Warn, message); }
void Error(const std::string& message) { Write(Level::Error, message); }

}  // namespace llama_serve::log
