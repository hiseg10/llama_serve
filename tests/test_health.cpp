#include <doctest/doctest.h>

#include <winsock2.h>
#include <ws2tcpip.h>

#include <atomic>
#include <cstring>
#include <string>
#include <thread>

#include "server/health.hpp"

using llama_serve::health::HealthPath;
using llama_serve::health::IsHealthyStatus;
using llama_serve::health::Probe;

namespace {

// Minimal loopback HTTP server (one request) so the WinHTTP success path is
// exercised without any external service or internet access.
class LocalHealthServer {
 public:
  explicit LocalHealthServer(int status, const char* reason = "OK") {
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);

    socket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket_ == INVALID_SOCKET) return;

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;  // any free port
    if (bind(socket_, reinterpret_cast<sockaddr*>(&address),
             sizeof(address)) != 0) {
      return;
    }
    int address_size = sizeof(address);
    getsockname(socket_, reinterpret_cast<sockaddr*>(&address), &address_size);
    port_ = ntohs(address.sin_port);

    if (listen(socket_, 1) != 0) {
      port_ = 0;
      return;
    }

    response_ = "HTTP/1.1 " + std::to_string(status) + " " + reason +
                "\r\nContent-Length: 2\r\nConnection: close\r\n\r\nok";
    worker_ = std::thread([this] { ServeOnce(); });
  }

  ~LocalHealthServer() {
    stop_ = true;
    if (worker_.joinable()) worker_.join();
    if (socket_ != INVALID_SOCKET) closesocket(socket_);
    WSACleanup();
  }

  int port() const { return port_; }

 private:
  void ServeOnce() {
    while (!stop_) {
      fd_set readable;
      FD_ZERO(&readable);
      FD_SET(socket_, &readable);
      TIMEVAL timeout{0, 100000};  // 100 ms: join() must not block
      if (select(0, &readable, nullptr, nullptr, &timeout) <= 0) continue;
      if (stop_) break;
      const SOCKET client = accept(socket_, nullptr, nullptr);
      if (client == INVALID_SOCKET) return;
      char buffer[1024];
      recv(client, buffer, sizeof(buffer), 0);
      send(client, response_.data(), static_cast<int>(response_.size()), 0);
      closesocket(client);
      return;
    }
  }

  SOCKET socket_ = INVALID_SOCKET;
  int port_ = 0;
  std::string response_;
  std::atomic<bool> stop_{false};
  std::thread worker_;
};

}  // namespace

TEST_CASE("health path is /health") {
  REQUIRE(HealthPath() == "/health");
}

TEST_CASE("health status accepts only 2xx") {
  REQUIRE(IsHealthyStatus(200));
  REQUIRE(IsHealthyStatus(204));
  REQUIRE_FALSE(IsHealthyStatus(0));
  REQUIRE_FALSE(IsHealthyStatus(301));
  REQUIRE_FALSE(IsHealthyStatus(404));
  REQUIRE_FALSE(IsHealthyStatus(503));  // llama-server: model still loading
}

TEST_CASE("health probe accepts a ready local server") {
  LocalHealthServer server(200);
  REQUIRE(server.port() > 0);

  std::string error;
  REQUIRE(Probe("127.0.0.1", server.port(), 2000, &error));
  REQUIRE(error.empty());
}

TEST_CASE("health probe reports a busy local server as not ready") {
  // llama-server answers 503 while the model is still loading.
  LocalHealthServer server(503, "Service Unavailable");
  REQUIRE(server.port() > 0);

  std::string error;
  REQUIRE_FALSE(Probe("127.0.0.1", server.port(), 2000, &error));
  REQUIRE(error == "HTTP 503");
}

TEST_CASE("health probe fails fast on a closed port") {
  std::string error;
  // Port 1 (tcpmux) is effectively never open on a dev machine: the probe
  // must return false through the connection-refused path, within the
  // timeout, without touching the internet.
  REQUIRE_FALSE(Probe("127.0.0.1", 1, 500, &error));
  REQUIRE_FALSE(error.empty());
}

TEST_CASE("health probe rejects invalid endpoints") {
  std::string error;
  REQUIRE_FALSE(Probe("", 8009, 500, &error));
  REQUIRE_FALSE(Probe("127.0.0.1", 0, 500, &error));
  REQUIRE_FALSE(Probe("127.0.0.1", 70000, 500, &error));
}
