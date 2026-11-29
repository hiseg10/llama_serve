#include "hf/http_client.hpp"

#include <windows.h>
#include <winhttp.h>

#include <array>
#include <charconv>
#include <fstream>

#include "util/log.hpp"
#include "util/str.hpp"
#include "util/win32.hpp"

namespace llama_serve::hf {

namespace {

struct ParsedUrl {
  std::wstring host;
  std::wstring path;
  INTERNET_PORT port = 0;
  bool secure = false;
};

bool IsLoopback(const std::string& host) {
  return host == "127.0.0.1" || host == "localhost" || host == "::1";
}

bool Crack(std::string_view url, ParsedUrl* out, std::string* error) {
  const std::wstring wide = str::Utf8ToWide(url);
  std::array<wchar_t, 32> scheme{};
  std::array<wchar_t, 256> host{};
  std::array<wchar_t, 2048> path{};
  std::array<wchar_t, 1024> extra{};

  URL_COMPONENTS parts{};
  parts.dwStructSize = sizeof(parts);
  parts.lpszScheme = scheme.data();
  parts.dwSchemeLength = static_cast<DWORD>(scheme.size());
  parts.lpszHostName = host.data();
  parts.dwHostNameLength = static_cast<DWORD>(host.size());
  parts.lpszUrlPath = path.data();
  parts.dwUrlPathLength = static_cast<DWORD>(path.size());
  parts.lpszExtraInfo = extra.data();
  parts.dwExtraInfoLength = static_cast<DWORD>(extra.size());

  if (!WinHttpCrackUrl(wide.c_str(), 0, 0, &parts)) {
    *error = "WinHttpCrackUrl failed: " + win32::ErrorMessage();
    return false;
  }
  out->host = host.data();
  out->path = std::wstring(path.data()) + extra.data();
  out->port = parts.nPort;
  out->secure = parts.nScheme == INTERNET_SCHEME_HTTPS;
  if (out->host.empty()) {
    *error = "URL sem host";
    return false;
  }
  if (out->path.empty() || out->path[0] != L'/') out->path.insert(0, 1, L'/');
  return true;
}

std::string QueryStringHeader(HINTERNET request, DWORD header) {
  std::array<wchar_t, 512> buffer{};
  DWORD size = static_cast<DWORD>(buffer.size() * sizeof(wchar_t));
  if (!WinHttpQueryHeaders(request, header, WINHTTP_HEADER_NAME_BY_INDEX,
                           buffer.data(), &size, WINHTTP_NO_HEADER_INDEX)) {
    return {};
  }
  return str::WideToUtf8(buffer.data());
}

std::optional<std::uint64_t> ParseLength(const std::wstring& value) {
  const std::string text = str::WideToUtf8(value);
  std::uint64_t number = 0;
  const char* begin = text.data();
  const char* end = begin + text.size();
  const auto result = std::from_chars(begin, end, number);
  if (result.ec != std::errc{} || result.ptr != end) return std::nullopt;
  return number;
}

std::optional<std::uint64_t> QueryContentLength(HINTERNET request,
                                                bool* malformed) {
  std::array<wchar_t, 64> buffer{};
  DWORD size = static_cast<DWORD>(buffer.size() * sizeof(wchar_t));
  if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_CONTENT_LENGTH,
                           WINHTTP_HEADER_NAME_BY_INDEX, buffer.data(), &size,
                           WINHTTP_NO_HEADER_INDEX)) {
    return std::nullopt;  // absent (chunked) is not an error
  }
  auto length = ParseLength(buffer.data());
  if (!length) *malformed = true;
  return length;
}

}  // namespace

std::optional<HttpResponse> HttpClient::Get(std::string_view url,
                                            CancelFn cancel) {
  HttpResponse response;
  if (!Request(url, nullptr, 0, {}, &response.body, nullptr, nullptr, nullptr,
               std::move(cancel))) {
    return std::nullopt;
  }
  response.status = last_status_;
  return response;
}

bool HttpClient::Download(std::string_view url,
                          const std::filesystem::path& dest,
                          std::uint64_t* bytes_done,
                           std::uint64_t* bytes_total, ProgressFn progress,
                           CancelFn cancel) {
  return DownloadRange(url, dest, 0, {}, bytes_done, bytes_total,
                       std::move(progress), std::move(cancel));
}

bool HttpClient::DownloadRange(std::string_view url,
                               const std::filesystem::path& dest,
                               std::uint64_t offset,
                               std::string_view validator,
                               std::uint64_t* bytes_done,
                                std::uint64_t* bytes_total,
                                ProgressFn progress, CancelFn cancel) {
  if (!Request(url, &dest, offset, validator, nullptr, bytes_done, bytes_total,
               std::move(progress), std::move(cancel))) {
    return false;
  }
  return last_status_ >= 200 && last_status_ < 300;
}

bool HttpClient::Request(std::string_view url,
                         const std::filesystem::path* dest,
                         std::uint64_t offset, std::string_view validator,
                         std::string* body, std::uint64_t* bytes_done,
                          std::uint64_t* bytes_total, ProgressFn progress,
                          CancelFn cancel) {
  last_error_.clear();
  last_status_ = 0;
  last_etag_.clear();
  last_modified_.clear();
  last_content_range_.clear();
  if (cancel && cancel()) {
    last_error_ = "cancelado";
    return false;
  }

  ParsedUrl parsed;
  if (!Crack(url, &parsed, &last_error_)) return false;

  const bool loopback = IsLoopback(str::WideToUtf8(parsed.host));
  win32::WinHttpHandle session(
      WinHttpOpen(L"llama_serve/1.0",
                  loopback ? WINHTTP_ACCESS_TYPE_NO_PROXY
                           : WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                  WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
  if (!session.Valid()) {
    last_error_ = "WinHttpOpen failed: " + win32::ErrorMessage();
    return false;
  }
  const DWORD receive_timeout = dest != nullptr ? 60000 : 10000;
  if (!WinHttpSetTimeouts(session.Get(), 10000, 10000, 30000, receive_timeout)) {
    last_error_ = "WinHttpSetTimeouts failed: " + win32::ErrorMessage();
    return false;
  }

  win32::WinHttpHandle connection(
      WinHttpConnect(session.Get(), parsed.host.c_str(), parsed.port, 0));
  if (!connection.Valid()) {
    last_error_ = "WinHttpConnect failed: " + win32::ErrorMessage();
    return false;
  }

  const DWORD flags = parsed.secure ? WINHTTP_FLAG_SECURE : 0;
  win32::WinHttpHandle request(WinHttpOpenRequest(
      connection.Get(), L"GET", parsed.path.c_str(), nullptr,
      WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags));
  if (!request.Valid()) {
    last_error_ = "WinHttpOpenRequest failed: " + win32::ErrorMessage();
    return false;
  }

  DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
  if (!WinHttpSetOption(request.Get(), WINHTTP_OPTION_REDIRECT_POLICY,
                        &redirect, sizeof(redirect))) {
    last_error_ = "WinHttpSetOption(redirect) failed: " + win32::ErrorMessage();
    return false;
  }

  std::wstring headers;
  if (!validator.empty() && dest != nullptr) {
    headers += str::Utf8ToWide("If-Range: " + std::string(validator) + "\r\n");
  }
  if (offset > 0 && dest != nullptr) {
    headers += str::Utf8ToWide("Range: bytes=" + std::to_string(offset) + "-");
  }
  const LPCWSTR header_text =
      headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : headers.c_str();
  const DWORD header_size =
      headers.empty() ? 0 : static_cast<DWORD>(headers.size());
  if (!WinHttpSendRequest(request.Get(), header_text, header_size,
                          WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
      !WinHttpReceiveResponse(request.Get(), nullptr)) {
    last_error_ = "request failed: " + win32::ErrorMessage();
    return false;
  }

  DWORD status = 0;
  DWORD status_size = sizeof(status);
  if (!WinHttpQueryHeaders(request.Get(),
                           WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                           WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size,
                           WINHTTP_NO_HEADER_INDEX)) {
    last_error_ = "WinHttpQueryHeaders failed: " + win32::ErrorMessage();
    return false;
  }
  last_status_ = static_cast<int>(status);
  last_etag_ = QueryStringHeader(request.Get(), WINHTTP_QUERY_ETAG);
  last_modified_ =
      QueryStringHeader(request.Get(), WINHTTP_QUERY_LAST_MODIFIED);
  last_content_range_ =
      QueryStringHeader(request.Get(), WINHTTP_QUERY_CONTENT_RANGE);
  if (on_headers_) {
    on_headers_(last_status_, last_etag_, last_modified_);
  }

  if (dest != nullptr && (status < 200 || status >= 300)) {
    last_error_ = "HTTP " + std::to_string(status);
    return false;
  }
  if (dest != nullptr && offset > 0 && status != 206) {
    last_error_ = "HTTP " + std::to_string(status) + " (Range ignorado)";
    return false;
  }

  bool malformed_length = false;
  const auto length = QueryContentLength(request.Get(), &malformed_length);
  if (malformed_length) {
    last_error_ = "Content-Length invalido";
    return false;
  }
  const std::uint64_t content_length = length.value_or(0);

  std::ofstream out;
  if (dest != nullptr) {
    std::error_code ec;
    if (dest->has_parent_path()) {
      std::filesystem::create_directories(dest->parent_path(), ec);
    }
    out.open(*dest, std::ios::binary | std::ios::app);
    if (!out) {
      last_error_ = "nao foi possivel abrir " + str::WideToUtf8(dest->wstring());
      return false;
    }
  }

  const std::uint64_t base = (dest != nullptr && status == 206) ? offset : 0;
  std::uint64_t received = 0;
  std::array<char, 8192> buffer{};
  DWORD read = 0;
  for (;;) {
    if (cancel && cancel()) {
      last_error_ = "cancelado";
      return false;
    }
    if (!WinHttpReadData(request.Get(), buffer.data(),
                         static_cast<DWORD>(buffer.size()), &read)) {
      last_error_ = "WinHttpReadData failed: " + win32::ErrorMessage();
      return false;
    }
    if (read == 0) break;
    if (dest != nullptr) {
      out.write(buffer.data(), static_cast<std::streamsize>(read));
      if (!out) {
        last_error_ = "falha ao gravar " + str::WideToUtf8(dest->wstring());
        return false;
      }
    } else if (body != nullptr) {
      body->append(buffer.data(), read);
    }
    received += read;
    if (progress) {
      progress(base + received, content_length == 0 ? 0 : base + content_length);
    }
  }

  if (bytes_done != nullptr) *bytes_done = base + received;
  if (bytes_total != nullptr) {
    *bytes_total = content_length == 0 ? 0 : base + content_length;
  }
  return true;
}

}  // namespace llama_serve::hf
