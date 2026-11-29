#include "app/app.hpp"

#include <windows.h>

#include <atomic>
#include <cstdio>
#include <string>

#include "app/config.hpp"
#include "hardware/hardware.hpp"
#include "server/supervisor.hpp"
#include "tray/commands.hpp"
#include "tray/dialogs/dialogs.hpp"
#include "tray/tray.hpp"
#include "tray/window.hpp"
#include "util/fs.hpp"
#include "util/log.hpp"
#include "util/win32.hpp"

#ifndef LLAMA_SERVE_VERSION
#define LLAMA_SERVE_VERSION "0.0.0"
#endif

namespace llama_serve {

namespace {

std::atomic<bool> g_stop{false};

BOOL WINAPI OnConsoleEvent(DWORD type) {
  switch (type) {
    case CTRL_C_EVENT:
    case CTRL_BREAK_EVENT:
    case CTRL_CLOSE_EVENT:
      g_stop = true;
      return TRUE;
    default:
      return FALSE;
  }
}

// Installed before Start() (which may scan models/) and removed on every
// exit path so Ctrl+C always reaches Supervisor::Stop().
class ConsoleHandler {
 public:
  ConsoleHandler() { SetConsoleCtrlHandler(OnConsoleEvent, TRUE); }
  ~ConsoleHandler() { SetConsoleCtrlHandler(OnConsoleEvent, FALSE); }

  ConsoleHandler(const ConsoleHandler&) = delete;
  ConsoleHandler& operator=(const ConsoleHandler&) = delete;
};

}  // namespace

int App::Run(const std::vector<std::string>& args) {
  log::Info(std::string("llama_serve ") + LLAMA_SERVE_VERSION);
  for (const auto& arg : args) {
    if (arg == "--serve") return RunServe();
    if (arg == "--status") return RunHeadless();
    if (arg == "-h" || arg == "--help") return PrintUsage();
    std::printf("opcao desconhecida: %s\n", arg.c_str());
    return 2;
  }
  return RunTray();
}

int App::PrintUsage() const {
  std::printf(
      "llama_serve [opcao]\n"
      "  (sem argumentos)  abre a bandeja (iniciar/parar/status/sair)\n"
      "  --status          imprime o status do portatil e do servidor\n"
      "  --serve           inicia o llama.exe e vigia GET /health\n"
      "                    (Ctrl+C para parar)\n"
      "  -h, --help        esta ajuda\n");
  return 0;
}

int App::RunHeadless() {
  const auto exe_dir = fs::ExeDir();
  const auto config = Config::Load(exe_dir / "config.json");
  const auto hw = DetectHardware(exe_dir);

  std::printf("portable root : %s\n", exe_dir.string().c_str());
  std::printf("server        : %s (%s:%d)\n", config.llama_exe.c_str(),
              config.host.c_str(), config.port);
  std::printf("default model : %s\n",
              config.default_repo.empty() ? "(none)" : config.default_repo.c_str());
  std::printf("cpu           : %s\n",
              hw.cpu_name.empty() ? "(unknown)" : hw.cpu_name.c_str());
  std::printf("cores         : %d physical / %d logical, avx2=%s avx512=%s\n",
              hw.cpu_physical_cores, hw.cpu_logical_threads,
              hw.avx2 ? "yes" : "no", hw.avx512 ? "yes" : "no");
  std::printf("ram           : %.1f GiB total, %.1f GiB free\n",
              hw.total_ram_bytes / (1024.0 * 1024.0 * 1024.0),
              hw.available_ram_bytes / (1024.0 * 1024.0 * 1024.0));
  for (const auto& gpu : hw.gpus) {
    std::printf("gpu           : %s (%.1f GiB dedicated)\n", gpu.name.c_str(),
                gpu.dedicated_bytes / (1024.0 * 1024.0 * 1024.0));
  }
  if (!hw.disk_path.empty()) {
    std::printf("disk          : %s %.1f GiB free of %.1f GiB\n",
                hw.disk_path.c_str(),
                hw.disk_free_bytes / (1024.0 * 1024.0 * 1024.0),
                hw.disk_total_bytes / (1024.0 * 1024.0 * 1024.0));
  }
  std::printf("tray          : implementada (sem argumentos, Fase 4)\n");
  std::printf("supervisor    : llama_serve.exe --serve (Fase 3)\n");
  return 0;
}

int App::RunTray() {
  const auto exe_dir = fs::ExeDir();
  auto config = Config::Load(exe_dir / "config.json");

  tray::MessageWindow window;
  if (!window.Create()) return 1;

  tray::TrayIcon icon;
  if (!icon.Create(window.Handle(), tray::MessageWindow::kTrayMessage)) {
    window.Quit();
    window.Run();
    window.Destroy();
    return 1;
  }

  Supervisor supervisor(config);
  const auto sync_icon = [&] {
    const ServerState state = supervisor.state();
    const int icon_state = state == ServerState::Stopped
                               ? static_cast<int>(tray::IconState::Stopped)
                           : state == ServerState::Starting
                               ? static_cast<int>(tray::IconState::Starting)
                           : state == ServerState::Running
                               ? static_cast<int>(tray::IconState::Running)
                               : static_cast<int>(tray::IconState::Error);
    icon.SetState(icon_state);
    std::string tip = std::string("llama_serve - ") + ToString(state);
    if (!supervisor.last_error().empty()) {
      tip += " - " + supervisor.last_error();
    }
    icon.SetTooltip(tip.c_str());
  };
  sync_icon();

  window.OnCommand([&](unsigned id) {
    switch (static_cast<tray::Command>(id)) {
      case tray::Command::Start:
        if (!supervisor.Start()) {
          log::Error("Start falhou: " + supervisor.last_error());
        }
        sync_icon();
        break;
      case tray::Command::Stop:
        supervisor.Stop();
        sync_icon();
        break;
      case tray::Command::Status: {
        std::string text = std::string("llama_serve ") + LLAMA_SERVE_VERSION;
        text += "\nestado: " + std::string(ToString(supervisor.state()));
        text += "\nservidor: " + config.host + ":" +
                std::to_string(config.port);
        const std::string& shown_model =
            config.default_repo.empty() ? config.local_model
                                        : config.default_repo;
        text += "\nmodelo: " + (shown_model.empty() ? std::string("(nenhum)")
                                                    : shown_model);
        if (!supervisor.last_error().empty()) {
          text += "\nerro: " + supervisor.last_error();
        }
        tray::dialogs::ShowMainPanel(window.Handle(), text.c_str());
        break;
      }
      case tray::Command::Models: {
        tray::dialogs::ModelsDialogOptions options;
        options.exe_dir = exe_dir;
        options.on_model_selected = [&](const std::string& repo) {
          config = Config::Load(exe_dir / "config.json");
          supervisor.SetConfig(config);
          sync_icon();
          log::Info("modelo selecionado: " + repo);
        };
        tray::dialogs::ShowModelsDialog(window.Handle(), options);
        config = Config::Load(exe_dir / "config.json");
        supervisor.SetConfig(config);
        sync_icon();
        break;
      }
      case tray::Command::Hardware:
        tray::dialogs::ShowHardwareDialog(window.Handle(), {exe_dir});
        break;
      case tray::Command::Exit:
        window.Quit();
        break;
      default:
        break;
    }
  });

  window.OnTimer([&] {
    supervisor.PollHealth();
    sync_icon();
  });

  if (SetTimer(window.Handle(), tray::MessageWindow::kHealthTimerId, 1000,
               nullptr) == 0) {
    log::Error("SetTimer failed: " + win32::ErrorMessage());
    icon.Destroy();
    window.Quit();
    window.Run();
    window.Destroy();
    return 1;
  }

  log::Info("bandeja pronta; use o menu do icone para iniciar/parar");
  const int result = window.Run();
  KillTimer(window.Handle(), tray::MessageWindow::kHealthTimerId);
  supervisor.Stop();
  icon.Destroy();
  window.Destroy();
  return result < 0 ? 1 : result;
}

int App::RunServe() {
  g_stop = false;
  ConsoleHandler console_handler;

  const auto exe_dir = fs::ExeDir();
  const auto config = Config::Load(exe_dir / "config.json");

  Supervisor supervisor(config);
  if (!supervisor.Start()) {
    std::printf("erro: %s\n", supervisor.last_error().c_str());
    return 1;
  }

  // llama.exe writes to the same console: flush ours so the state lines and
  // the server log interleave in order.
  const auto print_line = [](const char* format, auto... values) {
    std::printf(format, values...);
    std::fflush(stdout);
  };
  print_line("supervisando %s:%d (Ctrl+C para parar)\n", config.host.c_str(),
             config.port);
  print_line("estado: %s\n", ToString(supervisor.state()));

  ServerState previous = supervisor.state();
  bool failed = false;
  while (!g_stop) {
    supervisor.PollHealth();
    const ServerState current = supervisor.state();
    if (current != previous) {
      previous = current;
      print_line("estado: %s\n", ToString(current));
    }
    if (current == ServerState::Error) {
      failed = true;
      print_line("erro: %s\n", supervisor.last_error().c_str());
      break;
    }
    Sleep(1000);
  }

  supervisor.Stop();
  print_line("estado: %s\n", ToString(supervisor.state()));
  return failed ? 1 : 0;
}

}  // namespace llama_serve
