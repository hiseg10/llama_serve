#include <doctest/doctest.h>

#include <windows.h>

#include <fstream>

#include "server/supervisor.hpp"
#include "util/fs.hpp"
#include "util/str.hpp"

using llama_serve::Config;
using llama_serve::PickLocalGguf;
using llama_serve::ResolveLocalModel;
using llama_serve::ServerState;
using llama_serve::Supervisor;
using llama_serve::ToString;

namespace {

// Temp dir with fake files; removed by the guard.
class TempModelsDir {
 public:
  TempModelsDir() {
    static int counter = 0;
    path_ = std::filesystem::temp_directory_path() /
            ("llama_serve_models_" + std::to_string(GetCurrentProcessId()) +
             "_" + std::to_string(counter++));
    std::filesystem::create_directories(path_);
  }
  ~TempModelsDir() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }

  const std::filesystem::path& path() const { return path_; }

  void Write(const std::string& name, std::size_t bytes) const {
    std::ofstream out(path_ / name, std::ios::binary);
    const std::string data(bytes, 'x');
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
  }

  void WriteUtf8(const std::string& name, std::size_t bytes) const {
    std::ofstream out(path_ / std::filesystem::path(
                                  llama_serve::str::Utf8ToWide(name)),
                      std::ios::binary);
    const std::string data(bytes, 'x');
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
  }

 private:
  std::filesystem::path path_;
};

}  // namespace

TEST_CASE("pick local gguf chooses the largest") {
  TempModelsDir dir;
  dir.Write("small.gguf", 16);
  dir.Write("big.gguf", 4096);
  dir.Write("notes.txt", 100000);  // not a gguf
  dir.Write("also.gguf.bak", 100000);

  const auto picked = PickLocalGguf(dir.path());
  REQUIRE_FALSE(picked.empty());
  REQUIRE(picked.filename() == "big.gguf");
}

TEST_CASE("pick local gguf returns empty when none fits") {
  TempModelsDir dir;
  dir.Write("model.bin", 128);
  REQUIRE(PickLocalGguf(dir.path()).empty());

  REQUIRE(PickLocalGguf(dir.path() / "missing_subdir").empty());
}

TEST_CASE("resolve local model from config") {
  TempModelsDir dir;
  dir.Write("model.Q8_0.gguf", 32);
  dir.WriteUtf8("modelo ção.GGUF", 8);
  dir.Write("notes.txt", 4);

  Config config;
  config.local_model = "model.Q8_0.gguf";
  const auto resolved = ResolveLocalModel(config, dir.path());
  REQUIRE_FALSE(resolved.empty());
  REQUIRE(resolved.filename() == "model.Q8_0.gguf");

  config.local_model =
      llama_serve::str::WideToUtf8((dir.path() / "model.Q8_0.gguf").wstring());
  REQUIRE_FALSE(ResolveLocalModel(config, dir.path()).empty());

  config.local_model = "modelo ção.GGUF";
  const auto unicode_path = ResolveLocalModel(config, dir.path());
  REQUIRE_FALSE(unicode_path.empty());
  REQUIRE(llama_serve::str::WideToUtf8(unicode_path.filename().wstring()) ==
          "modelo ção.GGUF");

  config.local_model = "notes.txt";
  REQUIRE(ResolveLocalModel(config, dir.path()).empty());

  config.local_model = "missing.gguf";
  REQUIRE(ResolveLocalModel(config, dir.path()).empty());

  config.local_model.clear();
  REQUIRE(ResolveLocalModel(config, dir.path()).empty());
}

TEST_CASE("server start rejects a missing local model") {
  Config config;
  config.local_model = "models/missing.gguf";
  Supervisor supervisor(config);

  REQUIRE_FALSE(supervisor.Start());
  REQUIRE(supervisor.state() == ServerState::Error);
  REQUIRE(supervisor.last_error().find("modelo local") != std::string::npos);
}

TEST_CASE("server state labels") {
  REQUIRE(std::string(ToString(ServerState::Stopped)) == "parado");
  REQUIRE(std::string(ToString(ServerState::Starting)) == "iniciando");
  REQUIRE(std::string(ToString(ServerState::Running)) == "rodando");
  REQUIRE(std::string(ToString(ServerState::Error)) == "erro");
}

TEST_CASE("server config can be replaced") {
  Config first;
  first.default_repo = "org/antigo:Q4_K_M";
  Supervisor supervisor(first);
  REQUIRE(supervisor.config().default_repo == first.default_repo);

  Config second;
  second.default_repo = "org/novo:Q8_0";
  supervisor.SetConfig(second);
  REQUIRE(supervisor.config().default_repo == second.default_repo);
}

TEST_CASE("server state polls nothing while stopped") {
  Config config;
  config.llama_exe = "llama_serve_no_such_executable.exe";
  Supervisor supervisor(config);

  REQUIRE(supervisor.state() == ServerState::Stopped);
  supervisor.PollHealth();
  REQUIRE(supervisor.state() == ServerState::Stopped);
}

TEST_CASE("server state reports a failed start and resets on stop") {
  Config config;
  config.llama_exe = "llama_serve_no_such_executable.exe";
  Supervisor supervisor(config);

  REQUIRE_FALSE(supervisor.Start());
  REQUIRE(supervisor.state() == ServerState::Error);
  REQUIRE(supervisor.last_error().find("llama.exe") != std::string::npos);

  supervisor.Stop();
  REQUIRE(supervisor.state() == ServerState::Stopped);
  REQUIRE(supervisor.last_error().empty());
}
