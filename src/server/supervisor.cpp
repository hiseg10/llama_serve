#include "server/supervisor.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <system_error>
#include <utility>

#include "server/command_line.hpp"
#include "server/health.hpp"
#include "util/fs.hpp"
#include "util/log.hpp"
#include "util/str.hpp"

namespace llama_serve {

namespace {

constexpr int kProbeTimeoutMs = 500;

// Portable roots may hold non-ASCII names: always UTF-8 internally.
std::string ToUtf8(const std::filesystem::path& path) {
  const auto u8 = path.u8string();
  return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

bool HasGgufExtension(const std::filesystem::path& path) {
  std::string ext = ToUtf8(path.extension());
  std::transform(ext.begin(), ext.end(), ext.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return ext == ".gguf";
}

ServeArgs MakeServeArgs(const Config& config,
                        const std::filesystem::path& local) {
  ServeArgs args;
  if (!local.empty()) {
    args.model_file = ToUtf8(local);
  } else {
    args.repo = config.default_repo;
  }
  args.host = config.host;
  args.port = config.port;
  args.context = config.context_size;
  args.jinja = config.jinja;
  args.gpu_layers = config.gpu_layers;
  return args;
}

}  // namespace

void Supervisor::SetConfig(Config config) { config_ = std::move(config); }

const char* ToString(ServerState state) {
  switch (state) {
    case ServerState::Stopped:
      return "parado";
    case ServerState::Starting:
      return "iniciando";
    case ServerState::Running:
      return "rodando";
    case ServerState::Error:
      return "erro";
  }
  return "desconhecido";
}

std::filesystem::path PickLocalGguf(const std::filesystem::path& models_dir) {
  std::error_code ec;
  if (!std::filesystem::is_directory(models_dir, ec)) return {};

  std::filesystem::path best;
  std::uintmax_t best_size = 0;
  std::filesystem::directory_iterator it(models_dir, ec), end;
  for (; !ec && it != end; it.increment(ec)) {
    std::error_code entry_ec;
    if (!it->is_regular_file(entry_ec) || entry_ec) continue;
    if (!HasGgufExtension(it->path())) continue;
    const std::uintmax_t size = it->file_size(entry_ec);
    if (entry_ec) continue;
    if (best.empty() || size > best_size) {
      best = it->path();
      best_size = size;
    }
  }
  return best;
}

std::filesystem::path ResolveLocalModel(const Config& config,
                                        const std::filesystem::path& exe_dir) {
  if (config.local_model.empty()) return {};
  std::filesystem::path path(str::Utf8ToWide(config.local_model));
  if (path.is_relative()) path = exe_dir / path;
  if (!HasGgufExtension(path)) return {};
  std::error_code ec;
  if (!std::filesystem::is_regular_file(path, ec) || ec) return {};
  return path;
}

Supervisor::Supervisor(Config config) : config_(std::move(config)) {}

bool Supervisor::Start() {
  if (state_ == ServerState::Starting || state_ == ServerState::Running) {
    return true;
  }
  last_error_.clear();

  const std::filesystem::path exe_dir = fs::ExeDir();
  const auto local = ResolveLocalModel(config_, exe_dir);
  if (!config_.local_model.empty() && local.empty()) {
    last_error_ = "modelo local invalido ou nao encontrado: " +
                  config_.local_model;
    log::Error(last_error_);
    state_ = ServerState::Error;
    return false;
  }

  const std::filesystem::path exe_path =
      exe_dir / std::filesystem::path(str::Utf8ToWide(config_.llama_exe));
  std::error_code ec;
  if (!std::filesystem::exists(exe_path, ec)) {
    last_error_ = "llama.exe nao encontrado: " + ToUtf8(exe_path);
    log::Error(last_error_);
    state_ = ServerState::Error;
    return false;
  }

  ServeArgs args = MakeServeArgs(config_, local);
  if (args.repo.empty() && args.model_file.empty()) {
    const auto models_dir =
        exe_dir / std::filesystem::path(str::Utf8ToWide(config_.models_dir));
    const auto model = PickLocalGguf(models_dir);
    if (model.empty()) {
      last_error_ = "nenhum modelo .gguf em " + ToUtf8(models_dir);
      log::Error(last_error_);
      state_ = ServerState::Error;
      return false;
    }
    args.model_file = ToUtf8(model);
  }

  const std::wstring cmd = BuildCommandLine(args, exe_path.wstring());
  if (!process_.Start(cmd, exe_dir.wstring())) {
    last_error_ = "falha ao iniciar o llama.exe (veja o log)";
    log::Error(last_error_);
    state_ = ServerState::Error;
    return false;
  }

  state_ = ServerState::Starting;
  log::Info("supervisando http://" + config_.host + ":" +
            std::to_string(config_.port) + health::HealthPath());
  return true;
}

void Supervisor::Stop() {
  const bool was_running =
      state_ == ServerState::Starting || state_ == ServerState::Running;
  process_.Stop();
  state_ = ServerState::Stopped;
  last_error_.clear();
  if (was_running) log::Info("llama.exe parado");
}

void Supervisor::PollHealth() {
  if (state_ == ServerState::Stopped || state_ == ServerState::Error) return;

  if (!process_.Running()) {
    last_error_ =
        "llama.exe saiu com código " + std::to_string(process_.ExitCode());
    log::Error(last_error_);
    state_ = ServerState::Error;
    return;
  }

  std::string probe_error;
  if (health::Probe(config_.host, config_.port, kProbeTimeoutMs,
                    &probe_error)) {
    if (state_ == ServerState::Starting) {
      state_ = ServerState::Running;
      last_error_.clear();
      log::Info("servidor pronto em http://" + config_.host + ":" +
                std::to_string(config_.port) + health::HealthPath());
    }
    return;
  }

  // Still loading (503) or a transient failure: walk back so the UI shows
  // "iniciando" instead of pretending the server is up.
  if (state_ == ServerState::Running) {
    state_ = ServerState::Starting;
    log::Warn("servidor deixou de responder (" + probe_error + ")");
  }
}

}  // namespace llama_serve
