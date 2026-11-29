#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>

#include "hf/cancel.hpp"

namespace llama_serve::hf {

// Downloads a file with .part + resume support (Fase 5).
class Downloader {
 public:
  using ProgressFn =
      std::function<void(std::uint64_t done, std::uint64_t total)>;

  // dest is the final path; a sibling .part file is used while downloading.
  bool Fetch(const std::string& url, const std::filesystem::path& dest,
             ProgressFn progress = nullptr, CancelFn cancel = nullptr);

  const std::string& last_error() const { return last_error_; }

 private:
  std::string last_error_;
};

}  // namespace llama_serve::hf
