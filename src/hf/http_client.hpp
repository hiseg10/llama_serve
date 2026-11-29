#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "hf/cancel.hpp"

namespace llama_serve::hf {

struct HttpResponse {
  int status = 0;
  std::string body;
};

// Minimal WinHTTP client for api.huggingface.co / huggingface.co.
class HttpClient {
 public:
  using ProgressFn =
      std::function<void(std::uint64_t done, std::uint64_t total)>;
  using HeaderFn = std::function<void(int status, std::string_view etag,
                                      std::string_view last_modified)>;

  // GET with short timeouts; nullopt only on transport error (HTTP errors
  // are returned in HttpResponse::status).
  std::optional<HttpResponse> Get(std::string_view url,
                                  CancelFn cancel = nullptr);

  // Streams url into dest (bytes_done counts bytes written in this call).
  bool Download(std::string_view url, const std::filesystem::path& dest,
                std::uint64_t* bytes_done = nullptr,
                 std::uint64_t* bytes_total = nullptr,
                 ProgressFn progress = nullptr, CancelFn cancel = nullptr);

  // Range request for resume; validator is sent as If-Range (ETag or
  // Last-Modified). Progress values are cumulative from offset.
  bool DownloadRange(std::string_view url, const std::filesystem::path& dest,
                     std::uint64_t offset, std::string_view validator,
                     std::uint64_t* bytes_done = nullptr,
                     std::uint64_t* bytes_total = nullptr,
                     ProgressFn progress = nullptr, CancelFn cancel = nullptr);

  bool DownloadRange(std::string_view url, const std::filesystem::path& dest,
                     std::uint64_t offset,
                     std::uint64_t* bytes_done = nullptr,
                     std::uint64_t* bytes_total = nullptr,
                     ProgressFn progress = nullptr,
                     CancelFn cancel = nullptr) {
    return DownloadRange(url, dest, offset, {}, bytes_done, bytes_total,
                         std::move(progress), std::move(cancel));
  }

  // Invoked as soon as headers arrive (before reading the body), so callers
  // can persist a resume validator without waiting for the whole download.
  void OnHeaders(HeaderFn fn) { on_headers_ = std::move(fn); }

  int last_status() const { return last_status_; }
  const std::string& last_error() const { return last_error_; }
  const std::string& last_etag() const { return last_etag_; }
  const std::string& last_modified() const { return last_modified_; }
  const std::string& last_content_range() const { return last_content_range_; }

 private:
  bool Request(std::string_view url, const std::filesystem::path* dest,
               std::uint64_t offset, std::string_view validator,
                std::string* body, std::uint64_t* bytes_done,
                std::uint64_t* bytes_total, ProgressFn progress,
                CancelFn cancel);

  HeaderFn on_headers_;
  int last_status_ = 0;
  std::string last_error_;
  std::string last_etag_;
  std::string last_modified_;
  std::string last_content_range_;
};

}  // namespace llama_serve::hf
