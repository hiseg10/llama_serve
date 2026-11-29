#pragma once

#include <string>

namespace llama_serve::log {

enum class Level { Debug, Info, Warn, Error };

void SetLevel(Level level);
void Write(Level level, const std::string& message);
void Debug(const std::string& message);
void Info(const std::string& message);
void Warn(const std::string& message);
void Error(const std::string& message);

}  // namespace llama_serve::log
