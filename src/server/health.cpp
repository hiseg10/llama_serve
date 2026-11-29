#include "server/health.hpp"

#include <windows.h>
#include <winhttp.h>

#include <string>

#include "util/str.hpp"
#include "util/win32.hpp"

namespace llama_serve::health {

namespace {

void SetError(std::string* out, const std::string& message) {
  if (out != nullptr) *out = message;
}

}  // namespace

std::string HealthPath() { return "/health"; }

bool IsHealthyStatus(int status) { return status >= 200 && status < 300; }

bool Probe(const std::string& host, int port, int timeout_ms,
           std::string* error_out) {
  SetError(error_out, "");
  if (host.empty() || port <= 0 || port > 65535) {
    SetError(error_out, "invalid endpoint");
    return false;
  }

  // NO_PROXY: the endpoint is always localhost (and the system proxy has no
  // business deciding whether 127.0.0.1 is reachable).
  win32::WinHttpHandle session(WinHttpOpen(L"llama_serve", WINHTTP_ACCESS_TYPE_NO_PROXY,
                                 WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS,
                                 0));
  if (!session.Valid()) {
    SetError(error_out, "WinHttpOpen failed: " + std::to_string(GetLastError()));
    return false;
  }
  if (!WinHttpSetTimeouts(session.Get(), timeout_ms, timeout_ms, timeout_ms,
                          timeout_ms)) {
    SetError(error_out,
             "WinHttpSetTimeouts failed: " + std::to_string(GetLastError()));
    return false;
  }

  const std::wstring host_w = str::Utf8ToWide(host);
  win32::WinHttpHandle connection(
      WinHttpConnect(session.Get(), host_w.c_str(),
                     static_cast<INTERNET_PORT>(port), 0));
  if (!connection.Valid()) {
    SetError(error_out,
             "WinHttpConnect failed: " + std::to_string(GetLastError()));
    return false;
  }

  const std::wstring path_w = str::Utf8ToWide(HealthPath());
  win32::WinHttpHandle request(WinHttpOpenRequest(connection.Get(), L"GET", path_w.c_str(),
                                         nullptr, WINHTTP_NO_REFERER,
                                         WINHTTP_DEFAULT_ACCEPT_TYPES, 0));
  if (!request.Valid()) {
    SetError(error_out,
             "WinHttpOpenRequest failed: " + std::to_string(GetLastError()));
    return false;
  }

  if (!WinHttpSendRequest(request.Get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                          WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
      !WinHttpReceiveResponse(request.Get(), nullptr)) {
    SetError(error_out,
             "request failed: " + std::to_string(GetLastError()));
    return false;
  }

  DWORD status = 0;
  DWORD status_size = sizeof(status);
  if (!WinHttpQueryHeaders(request.Get(),
                           WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                           WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size,
                           WINHTTP_NO_HEADER_INDEX)) {
    SetError(error_out,
             "WinHttpQueryHeaders failed: " + std::to_string(GetLastError()));
    return false;
  }

  if (!IsHealthyStatus(static_cast<int>(status))) {
    SetError(error_out, "HTTP " + std::to_string(status));
    return false;
  }
  return true;
}

}  // namespace llama_serve::health
