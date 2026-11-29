#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "hf/cancel.hpp"

namespace llama_serve::hf {

// Search result from https://huggingface.co/api/models?filter=gguf
struct RemoteModel {
  std::string id;          // e.g. "unsloth/Qwen3.5-2B-GGUF"
  int downloads = 0;
  int likes = 0;
  std::string last_modified;
};

// Pure helpers (also used by the tests).
std::string BuildSearchUrl(std::string_view query, int limit);
std::string BuildTreeUrl(std::string_view repo_id);
std::string BuildResolveUrl(std::string_view repo_id,
                            std::string_view filename);
std::vector<RemoteModel> ParseSearchResults(std::string_view body);
std::vector<std::string> ParseGgufFiles(std::string_view body);

// Searches GGUF models via GET /api/models?search=...&filter=gguf.
std::vector<RemoteModel> SearchGguf(std::string_view query, int limit = 20,
                                    CancelFn cancel = nullptr);

// Lists gguf files of a repo via /api/models/{id}/tree/main.
std::vector<std::string> ListGgufFiles(std::string_view repo_id,
                                       CancelFn cancel = nullptr);

}  // namespace llama_serve::hf
