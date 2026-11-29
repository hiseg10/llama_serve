#include "hf/api.hpp"

#include <algorithm>
#include <cctype>

#include <nlohmann/json.hpp>

#include "hf/http_client.hpp"
#include "util/log.hpp"

namespace llama_serve::hf {

namespace {

constexpr const char* kBaseUrl = "https://huggingface.co";

std::string UrlEncode(std::string_view value, bool keep_slash = false) {
  static constexpr char kHex[] = "0123456789ABCDEF";
  std::string out;
  out.reserve(value.size());
  for (unsigned char c : value) {
    const bool safe = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                      (c >= '0' && c <= '9') || c == '-' || c == '_' ||
                      c == '.' || c == '~' || (keep_slash && c == '/');
    if (safe) {
      out.push_back(static_cast<char>(c));
    } else {
      out.push_back('%');
      out.push_back(kHex[c >> 4]);
      out.push_back(kHex[c & 0x0F]);
    }
  }
  return out;
}

bool HasGgufExtension(const std::string& path) {
  if (path.size() < 5) return false;
  const std::string extension = path.substr(path.size() - 5);
  return std::equal(extension.begin(), extension.end(), ".gguf",
                    [](unsigned char a, unsigned char b) {
                      return std::tolower(a) == std::tolower(b);
                    });
}

}  // namespace

std::string BuildSearchUrl(std::string_view query, int limit) {
  const int safe_limit = std::clamp(limit, 1, 100);
  return std::string(kBaseUrl) + "/api/models?search=" + UrlEncode(query) +
         "&filter=gguf&sort=downloads&direction=-1&limit=" +
         std::to_string(safe_limit);
}

std::string BuildTreeUrl(std::string_view repo_id) {
  return std::string(kBaseUrl) + "/api/models/" + UrlEncode(repo_id, true) +
         "/tree/main";
}

std::string BuildResolveUrl(std::string_view repo_id,
                            std::string_view filename) {
  return std::string(kBaseUrl) + "/" + UrlEncode(repo_id, true) +
         "/resolve/main/" + UrlEncode(filename, true);
}

std::vector<RemoteModel> ParseSearchResults(std::string_view body) {
  std::vector<RemoteModel> models;
  try {
    const nlohmann::json j = nlohmann::json::parse(body);
    if (!j.is_array()) return models;
    for (const auto& item : j) {
      if (!item.is_object()) continue;
      try {
        RemoteModel model;
        model.id = item.value("id", "");
        if (model.id.empty()) continue;
        model.downloads = item.value("downloads", 0);
        model.likes = item.value("likes", 0);
        model.last_modified = item.value("lastModified", "");
        models.push_back(std::move(model));
      } catch (const nlohmann::json::exception&) {
        continue;
      }
    }
  } catch (const nlohmann::json::exception& e) {
    log::Warn(std::string("HF search JSON invalido: ") + e.what());
  }
  return models;
}

std::vector<std::string> ParseGgufFiles(std::string_view body) {
  std::vector<std::string> files;
  try {
    const nlohmann::json j = nlohmann::json::parse(body);
    if (!j.is_array()) return files;
    for (const auto& item : j) {
      if (!item.is_object()) continue;
      try {
        if (item.value("type", "file") != "file") continue;
        const std::string path = item.value("path", "");
        if (HasGgufExtension(path)) files.push_back(path);
      } catch (const nlohmann::json::exception&) {
        continue;
      }
    }
  } catch (const nlohmann::json::exception& e) {
    log::Warn(std::string("HF tree JSON invalido: ") + e.what());
  }
  return files;
}

std::vector<RemoteModel> SearchGguf(std::string_view query, int limit,
                                    CancelFn cancel) {
  HttpClient client;
  const auto response = client.Get(BuildSearchUrl(query, limit),
                                   std::move(cancel));
  if (!response) {
    log::Warn("HF search falhou: " + client.last_error());
    return {};
  }
  if (response->status < 200 || response->status >= 300) {
    log::Warn("HF search HTTP " + std::to_string(response->status));
    return {};
  }
  return ParseSearchResults(response->body);
}

std::vector<std::string> ListGgufFiles(std::string_view repo_id,
                                       CancelFn cancel) {
  HttpClient client;
  const auto response = client.Get(BuildTreeUrl(repo_id), std::move(cancel));
  if (!response) {
    log::Warn("HF tree falhou: " + client.last_error());
    return {};
  }
  if (response->status < 200 || response->status >= 300) {
    log::Warn("HF tree HTTP " + std::to_string(response->status));
    return {};
  }
  return ParseGgufFiles(response->body);
}

}  // namespace llama_serve::hf
