#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "doctest/doctest.h"
#include "hf/api.hpp"
#include "hf/downloader.hpp"
#include "hf/http_client.hpp"

using namespace llama_serve;

namespace {

constexpr const char* kPayload = "abcdefghijklmnop";

class LocalServer {
 public:
  LocalServer() {
    WSADATA wsa{};
    Check(WSAStartup(MAKEWORD(2, 2), &wsa) == 0, "WSAStartup falhou");
    listen_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    Check(listen_ != INVALID_SOCKET, "socket falhou");

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(0);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    Check(bind(listen_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0,
          "bind falhou");
    Check(::listen(listen_, 4) == 0, "listen falhou");

    sockaddr_in bound{};
    int bound_size = sizeof(bound);
    Check(getsockname(listen_, reinterpret_cast<sockaddr*>(&bound),
                      &bound_size) == 0,
          "getsockname falhou");
    port_ = ntohs(bound.sin_port);
    thread_ = std::thread([this] { Loop(); });
  }

  ~LocalServer() {
    stop_ = true;
    if (thread_.joinable()) thread_.join();
    closesocket(listen_);
    WSACleanup();
  }

  int port() const { return port_; }
  std::string Url(const std::string& path) const {
    return "http://127.0.0.1:" + std::to_string(port_) + path;
  }
  void HonorRange(bool value) { honor_range_ = value; }
  void Validator(const std::string& value) { validator_ = value; }
  void BadRange(bool value) { bad_range_ = value; }
  void NoLength(bool value) { no_length_ = value; }

 private:
  void Check(bool ok, const char* message) {
    if (ok) return;
    if (listen_ != INVALID_SOCKET) closesocket(listen_);
    WSACleanup();
    throw std::runtime_error(message);
  }

  void Loop() {
    while (!stop_) {
      fd_set ready;
      FD_ZERO(&ready);
      FD_SET(listen_, &ready);
      timeval timeout{};
      timeout.tv_usec = 100000;
      if (select(0, &ready, nullptr, nullptr, &timeout) <= 0 ||
          !FD_ISSET(listen_, &ready)) {
        continue;
      }
      const SOCKET client = accept(listen_, nullptr, nullptr);
      if (client == INVALID_SOCKET) continue;
      Handle(client);
      closesocket(client);
    }
  }

  void Handle(SOCKET client) {
    std::string request;
    std::array<char, 4096> buffer{};
    while (request.find("\r\n\r\n") == std::string::npos) {
      const int read = recv(client, buffer.data(),
                            static_cast<int>(buffer.size()), 0);
      if (read <= 0) return;
      request.append(buffer.data(), static_cast<size_t>(read));
      if (request.size() > 65536) return;
    }

    std::istringstream lines(request);
    std::string method;
    std::string path;
    std::string version;
    lines >> method >> path >> version;

    std::string lowered = request;
    std::transform(lowered.begin(), lowered.end(), lowered.begin(),
                   [](unsigned char c) {
                     return static_cast<char>(std::tolower(c));
                   });
    const size_t range_pos = lowered.find("range: bytes=");
    bool has_range = range_pos != std::string::npos && honor_range_;
    std::uint64_t offset = 0;
    if (range_pos != std::string::npos) {
      try {
        offset = std::stoull(request.substr(range_pos + 13));
      } catch (const std::exception&) {
        has_range = false;
      }
    }

    const size_t if_pos = lowered.find("if-range: ");
    if (if_pos != std::string::npos) {
      const size_t begin = if_pos + std::strlen("if-range: ");
      const size_t end = request.find("\r\n", begin);
      const std::string given = request.substr(begin, end - begin);
      if (given != validator_) has_range = false;
    }

    int status = 200;
    std::string body;
    if (path.rfind("/api/models?", 0) == 0) {
      body = R"([{"id":"org/model","downloads":10,"likes":2,"lastModified":"2026-01-01"}])";
    } else if (path.rfind("/tree", 0) == 0) {
      body = R"([{"path":"model.Q8_0.gguf"},{"path":"README.md"},{"path":"model.Q4_K_M.gguf"}])";
    } else if (path == "/data.bin") {
      body = kPayload;
      if (has_range) {
        status = 206;
        body = body.substr(static_cast<size_t>(offset));
      }
    } else {
      status = 404;
      body = "not found";
    }

    std::ostringstream headers;
    headers << "HTTP/1.1 " << status << " "
            << (status == 200 ? "OK" : status == 206 ? "Partial Content" : "Not Found")
            << "\r\n";
    if (!no_length_) {
      headers << "Content-Length: " << body.size() << "\r\n";
    }
    if (path == "/data.bin") {
      headers << "ETag: " << validator_ << "\r\n";
    }
    if (status == 206 && offset < std::strlen(kPayload)) {
      const std::uint64_t first = bad_range_ ? 0 : offset;
      headers << "Content-Range: bytes " << first << "-"
              << offset + body.size() - 1 << "/" << std::strlen(kPayload)
              << "\r\n";
    }
    headers << "Connection: close\r\n\r\n";
    std::string response = headers.str() + body;

    size_t sent = 0;
    while (sent < response.size()) {
      const int written = send(client, response.data() + sent,
                              static_cast<int>(response.size() - sent), 0);
      if (written <= 0) return;
      sent += static_cast<size_t>(written);
    }
  }

  SOCKET listen_ = INVALID_SOCKET;
  int port_ = 0;
  std::atomic<bool> stop_{false};
  std::atomic<bool> honor_range_{true};
  std::atomic<bool> bad_range_{false};
  std::atomic<bool> no_length_{false};
  std::string validator_ = "\"v1\"";
  std::thread thread_;
};

struct TempDir {
  std::filesystem::path path;
  TempDir() {
    const auto stamp = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    path = std::filesystem::temp_directory_path() /
           ("llama_serve_hf_" + std::to_string(GetCurrentProcessId()) + "_" +
            std::to_string(stamp));
    std::filesystem::create_directories(path);
  }
  ~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }
};

}  // namespace

TEST_CASE("hf search url builder") {
  const std::string url = hf::BuildSearchUrl("meu modelo", 7);
  REQUIRE(url.find("search=meu%20modelo") != std::string::npos);
  REQUIRE(url.find("filter=gguf") != std::string::npos);
  REQUIRE(url.find("limit=7") != std::string::npos);
  REQUIRE(hf::BuildSearchUrl("x", -1).find("limit=1") != std::string::npos);
}

TEST_CASE("hf tree and resolve url builders") {
  REQUIRE(hf::BuildTreeUrl("org/repo") ==
          "https://huggingface.co/api/models/org/repo/tree/main");
  REQUIRE(hf::BuildResolveUrl("org/repo", "model Q8.gguf") ==
          "https://huggingface.co/org/repo/resolve/main/model%20Q8.gguf");
  REQUIRE(hf::BuildResolveUrl("org/repo", "sub/model.gguf") ==
          "https://huggingface.co/org/repo/resolve/main/sub/model.gguf");
}

TEST_CASE("hf parse search results") {
  const auto models = hf::ParseSearchResults(
      R"([{"id":"a/b","downloads":12,"likes":3,"lastModified":"2026-01-01"},{"path":"ignored"}])");
  REQUIRE(models.size() == 1);
  REQUIRE(models[0].id == "a/b");
  REQUIRE(models[0].downloads == 12);
  REQUIRE(models[0].likes == 3);
  REQUIRE(models[0].last_modified == "2026-01-01");
  REQUIRE(hf::ParseSearchResults("not json").empty());
}

TEST_CASE("hf parse gguf files") {
  const auto files = hf::ParseGgufFiles(
      R"([{"path":"a.Q8_0.gguf"},{"path":"README.md"},{"path":"b.GGUF"},{"type":"directory","path":"dir.gguf"}])");
  REQUIRE(files.size() == 2);
  REQUIRE(files[0] == "a.Q8_0.gguf");
  REQUIRE(files[1] == "b.GGUF");
}

TEST_CASE("hf http get json") {
  LocalServer server;
  hf::HttpClient client;

  const auto response = client.Get(server.Url("/api/models?search=q"));
  REQUIRE(response.has_value());
  REQUIRE(response->status == 200);
  REQUIRE(response->body.find("org/model") != std::string::npos);

  const auto missing = client.Get(server.Url("/notfound"));
  REQUIRE(missing.has_value());
  REQUIRE(missing->status == 404);
}

TEST_CASE("hf downloader writes the final file") {
  LocalServer server;
  TempDir temp;
  const auto dest = temp.path / "model.gguf";

  hf::Downloader downloader;
  REQUIRE(downloader.Fetch(server.Url("/data.bin"), dest));
  REQUIRE(std::filesystem::exists(dest));
  REQUIRE_FALSE(std::filesystem::exists(dest.string() + ".part"));

  std::ifstream in(dest, std::ios::binary);
  const std::string content((std::istreambuf_iterator<char>(in)),
                            std::istreambuf_iterator<char>());
  REQUIRE(content == kPayload);
}

TEST_CASE("hf downloader resumes a partial file") {
  LocalServer server;
  TempDir temp;
  const auto dest = temp.path / "model.gguf";
  const auto part = std::filesystem::path(dest.string() + ".part");
  {
    std::ofstream out(part, std::ios::binary);
    out << "abcdef";
  }
  {
    std::ofstream out(dest.string() + ".part.meta");
    out << "\"v1\"";
  }

  std::vector<std::uint64_t> progress;
  hf::Downloader downloader;
  REQUIRE(downloader.Fetch(server.Url("/data.bin"), dest,
                           [&](std::uint64_t done, std::uint64_t total) {
                             if (progress.empty() || progress.back() != done) {
                               progress.push_back(done);
                             }
                             REQUIRE(total == std::strlen(kPayload));
                           }));
  REQUIRE_FALSE(std::filesystem::exists(part));

  std::ifstream in(dest, std::ios::binary);
  const std::string content((std::istreambuf_iterator<char>(in)),
                            std::istreambuf_iterator<char>());
  REQUIRE(content == kPayload);
  REQUIRE_FALSE(progress.empty());
  REQUIRE(progress.back() == std::strlen(kPayload));
}

TEST_CASE("hf downloader restarts when the server ignores range") {
  LocalServer server;
  server.HonorRange(false);
  TempDir temp;
  const auto dest = temp.path / "model.gguf";
  const auto part = std::filesystem::path(dest.string() + ".part");
  {
    std::ofstream out(part, std::ios::binary);
    out << "lixo";
  }

  hf::Downloader downloader;
  REQUIRE(downloader.Fetch(server.Url("/data.bin"), dest));
  std::ifstream in(dest, std::ios::binary);
  const std::string content((std::istreambuf_iterator<char>(in)),
                            std::istreambuf_iterator<char>());
  REQUIRE(content == kPayload);
}

TEST_CASE("hf downloader discards a partial file with a stale validator") {
  LocalServer server;
  server.Validator("\"v1\"");
  TempDir temp;
  const auto dest = temp.path / "model.gguf";
  const auto part = std::filesystem::path(dest.string() + ".part");
  const auto meta = std::filesystem::path(dest.string() + ".part.meta");
  {
    std::ofstream out(part, std::ios::binary);
    out << "abcdef";
  }
  {
    std::ofstream out(meta);
    out << "\"old\"";
  }

  hf::Downloader downloader;
  REQUIRE(downloader.Fetch(server.Url("/data.bin"), dest));
  REQUIRE_FALSE(std::filesystem::exists(meta));
  std::ifstream in(dest, std::ios::binary);
  const std::string content((std::istreambuf_iterator<char>(in)),
                            std::istreambuf_iterator<char>());
  REQUIRE(content == kPayload);
}

TEST_CASE("hf http download range rejects an ignored range") {
  LocalServer server;
  server.HonorRange(false);
  TempDir temp;
  const auto part = temp.path / "model.gguf.part";
  {
    std::ofstream out(part, std::ios::binary);
    out << "abcdef";
  }

  hf::HttpClient client;
  std::uint64_t done = 0;
  std::uint64_t total = 0;
  REQUIRE_FALSE(client.DownloadRange(server.Url("/data.bin"), part, 6,
                                     "\"v1\"", &done, &total));
  REQUIRE(client.last_status() == 200);
  REQUIRE(client.last_error().find("Range ignorado") != std::string::npos);
}

TEST_CASE("hf downloader rejects a divergent content range") {
  LocalServer server;
  server.BadRange(true);
  TempDir temp;
  const auto dest = temp.path / "model.gguf";
  const auto part = std::filesystem::path(dest.string() + ".part");
  {
    std::ofstream out(part, std::ios::binary);
    out << "abcdef";
  }
  {
    std::ofstream out(dest.string() + ".part.meta");
    out << "\"v1\"";
  }

  hf::Downloader downloader;
  REQUIRE(downloader.Fetch(server.Url("/data.bin"), dest));
  std::ifstream in(dest, std::ios::binary);
  const std::string content((std::istreambuf_iterator<char>(in)),
                            std::istreambuf_iterator<char>());
  REQUIRE(content == kPayload);
}

TEST_CASE("hf downloader handles a missing content length") {
  LocalServer server;
  server.NoLength(true);
  TempDir temp;
  const auto dest = temp.path / "model.gguf";

  hf::Downloader downloader;
  REQUIRE(downloader.Fetch(server.Url("/data.bin"), dest));
  std::ifstream in(dest, std::ios::binary);
  const std::string content((std::istreambuf_iterator<char>(in)),
                            std::istreambuf_iterator<char>());
  REQUIRE(content == kPayload);
}

TEST_CASE("hf downloader accepts a unicode destination path") {
  LocalServer server;
  TempDir temp;
  const auto dest = temp.path / "mödel.gguf";

  hf::Downloader downloader;
  REQUIRE(downloader.Fetch(server.Url("/data.bin"), dest));
  std::ifstream in(dest, std::ios::binary);
  const std::string content((std::istreambuf_iterator<char>(in)),
                            std::istreambuf_iterator<char>());
  REQUIRE(content == kPayload);
}

TEST_CASE("hf http get honors cancellation") {
  LocalServer server;
  hf::HttpClient client;
  const auto response = client.Get(server.Url("/api/models?x"),
                                   [] { return true; });
  REQUIRE_FALSE(response.has_value());
  REQUIRE(client.last_error() == "cancelado");
}

TEST_CASE("hf downloader cancellation preserves the partial file") {
  LocalServer server;
  TempDir temp;
  const auto dest = temp.path / "model.gguf";
  const auto part = std::filesystem::path(dest.string() + ".part");
  {
    std::ofstream out(part, std::ios::binary);
    out << "abcdef";
  }
  {
    std::ofstream out(dest.string() + ".part.meta");
    out << "\"v1\"";
  }

  hf::Downloader downloader;
  REQUIRE_FALSE(downloader.Fetch(server.Url("/data.bin"), dest, nullptr,
                                 [] { return true; }));
  REQUIRE(downloader.last_error() == "download cancelado");
  REQUIRE(std::filesystem::exists(part));
}

TEST_CASE("hf downloader replaces an existing destination") {
  LocalServer server;
  TempDir temp;
  const auto dest = temp.path / "model.gguf";
  {
    std::ofstream out(dest, std::ios::binary);
    out << "modelo antigo";
  }

  hf::Downloader downloader;
  REQUIRE(downloader.Fetch(server.Url("/data.bin"), dest));
  std::ifstream in(dest, std::ios::binary);
  const std::string content((std::istreambuf_iterator<char>(in)),
                            std::istreambuf_iterator<char>());
  REQUIRE(content == kPayload);
}
