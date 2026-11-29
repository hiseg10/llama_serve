#include <windows.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "doctest/doctest.h"
#include "tray/commands.hpp"
#include "tray/dialogs/dialog_util.hpp"
#include "tray/dialogs/dialogs.hpp"
#include "tray/dialogs/format.hpp"
#include "tray/window.hpp"
#include "util/str.hpp"

using namespace llama_serve;

namespace {

void DrainQuit() {
  MSG msg{};
  while (PeekMessageW(&msg, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE)) {
  }
}

void PostQuitTo(DWORD thread_id, WPARAM code) {
  PostThreadMessageW(thread_id, WM_QUIT, code, 0);
}

std::thread AutoClose(const wchar_t* title, std::atomic<bool>* found) {
  const DWORD test_thread = GetCurrentThreadId();
  return std::thread([title, found, test_thread] {
    for (int i = 0; i < 300; ++i) {
      const HWND hwnd = FindWindowW(L"llama_serve_dialog_host", title);
      if (hwnd != nullptr) {
        found->store(true);
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
        return;
      }
      Sleep(10);
    }
    PostQuitTo(test_thread, 2);
  });
}

class TempDialogModelsDir {
 public:
  TempDialogModelsDir() {
    static int counter = 0;
    path_ = std::filesystem::temp_directory_path() /
            ("llama_serve_dialog_models_" +
             std::to_string(GetCurrentProcessId()) + "_" +
             std::to_string(counter++));
    std::filesystem::create_directories(path_);
  }
  ~TempDialogModelsDir() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }

  const std::filesystem::path& path() const { return path_; }

  void Write(const std::string& name, std::size_t bytes, bool utf8 = false) {
    const auto file =
        utf8 ? path_ / std::filesystem::path(str::Utf8ToWide(name))
             : path_ / name;
    std::ofstream out(file, std::ios::binary);
    const std::string data(bytes, 'x');
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
  }

 private:
  std::filesystem::path path_;
};

}  // namespace

TEST_CASE("dialog format bytes and progress") {
  using namespace tray::dialogs::format;
  REQUIRE(Bytes(0) == "0 B");
  REQUIRE(Bytes(2048) == "2,0 KiB");
  REQUIRE(Bytes(5ULL * 1024 * 1024) == "5,0 MiB");
  REQUIRE(Bytes(3ULL * 1024 * 1024 * 1024) == "3,00 GiB");
  REQUIRE(OneDecimal(9.53) == "9,5");
  REQUIRE(Progress(1024ULL * 1024, 4ULL * 1024 * 1024) ==
          "baixados 1,0 MiB de 4,0 MiB (25%)");
  REQUIRE(Progress(123, 0) == "baixados 123 B (tamanho desconhecido)");
}

TEST_CASE("dialog format recommendations and hardware") {
  ModelEntry model;
  model.name = "org/model";
  model.path = "org/model-GGUF:Q4_K_M";
  model.rating = 9.5;

  Recommendation rec;
  rec.model = model;
  rec.fits = true;
  rec.reason = "cabe na RAM";

  const std::string line = tray::dialogs::format::Recommendation(rec);
  REQUIRE(line.find("[ok] org/model") == 0);
  REQUIRE(line.find("nota 9,5") != std::string::npos);
  REQUIRE(line.find("cabe na RAM") != std::string::npos);

  hf::RemoteModel remote;
  remote.id = "org/model";
  remote.downloads = 42;
  remote.likes = 7;
  remote.last_modified = "2026-01-01";
  const std::string remote_line = tray::dialogs::format::RemoteModel(remote);
  REQUIRE(remote_line.find("org/model | downloads 42") == 0);
  REQUIRE(remote_line.find("likes 7") != std::string::npos);
  REQUIRE(remote_line.find("atualizado 2026-01-01") != std::string::npos);

  HardwareProfile hw;
  hw.cpu_name = "CPU de teste";
  hw.cpu_physical_cores = 8;
  hw.cpu_logical_threads = 16;
  hw.avx2 = true;
  hw.total_ram_bytes = 16ULL * 1024 * 1024 * 1024;
  hw.available_ram_bytes = 8ULL * 1024 * 1024 * 1024;
  hw.disk_path = "E:\\";
  hw.disk_total_bytes = 100ULL * 1024 * 1024 * 1024;
  hw.disk_free_bytes = 50ULL * 1024 * 1024 * 1024;
  GpuInfo gpu;
  gpu.name = "GPU de teste";
  gpu.dedicated_bytes = 4ULL * 1024 * 1024 * 1024;
  gpu.adapter = true;
  hw.gpus.push_back(gpu);

  const std::string text = tray::dialogs::format::Hardware(hw);
  REQUIRE(text.find("CPU: CPU de teste") != std::string::npos);
  REQUIRE(text.find("8 fisicos / 16 threads") != std::string::npos);
  REQUIRE(text.find("avx2=sim") != std::string::npos);
  REQUIRE(text.find("8,0 GiB disponivel") != std::string::npos);
  REQUIRE(text.find("GPU de teste (4,0 GiB dedicada)") != std::string::npos);
  REQUIRE(text.find("E:\\ - 50,0 GiB livres") != std::string::npos);
}

TEST_CASE("dialog format HF repo helpers") {
  using namespace tray::dialogs::format;
  REQUIRE(RepoId("org/model-GGUF:Q8_0") == "org/model-GGUF");
  REQUIRE(Quant("org/model-GGUF:Q8_0") == "Q8_0");
  REQUIRE(RepoId("org/model") == "org/model");
  REQUIRE(Quant("org/model").empty());
  REQUIRE(FileName("dir/sub/model.Q8_0.gguf") == "model.Q8_0.gguf");

  const std::vector<std::string> files = {"model.Q4_K_M.gguf",
                                          "model.Q8_0.gguf"};
  REQUIRE(PickGgufFile(files, "q8_0") == "model.Q8_0.gguf");
  REQUIRE(PickGgufFile(files, "") == "model.Q4_K_M.gguf");
  REQUIRE(PickGgufFile(files, "F16").empty());
  REQUIRE(PickGgufFile({}, "Q8_0").empty());
}

TEST_CASE("dialog lists local gguf files") {
  using namespace tray::dialogs::format;
  TempDialogModelsDir dir;
  dir.Write("model.Q8_0.gguf", 64);
  dir.Write("small.GGUF", 8);
  dir.Write("modelo ��ǜo.gguf", 16, true);
  dir.Write("notes.txt", 4);
  std::filesystem::create_directories(dir.path() / "subdir.gguf");
  std::filesystem::create_directories(dir.path() / "hf-hub" / "snapshots");
  dir.Write("hf-hub/snapshots/nested.gguf", 32);

  const auto models = ListLocalModels(dir.path());
  REQUIRE(models.size() == 4);
  REQUIRE(models[0].name == "model.Q8_0.gguf");
  REQUIRE(models[0].size == 64);
  REQUIRE(LocalModelLine(models[0]).find("model.Q8_0.gguf | ") == 0);
  REQUIRE(models[1].name == "modelo ��ǜo.gguf");
  REQUIRE(models[2].name == "nested.gguf");
  REQUIRE(models[3].name == "small.GGUF");
  REQUIRE(ListLocalModels(dir.path() / "missing").empty());
}

TEST_CASE("dialog control UTF-8 round trip") {
  REQUIRE(tray::dialogs::detail::EnsureClass());
  HWND host = nullptr;
  struct State final : tray::dialogs::detail::DialogBase {
    HWND edit = nullptr;
    LRESULT Handle(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) override {
      switch (msg) {
        case WM_CREATE:
          edit = tray::dialogs::detail::AddControl(
              hwnd, L"EDIT", nullptr, WS_BORDER, 7, 10, 10, 200, 22);
          return 0;
        case WM_CLOSE:
          DestroyWindow(hwnd);
          return 0;
        default:
          return DefWindowProcW(hwnd, msg, wparam, lparam);
      }
    }
  } state;

  REQUIRE(tray::dialogs::detail::CreateHost(nullptr, &state, L"utf8 dialog",
                                            240, 80, &host));
  REQUIRE(host != nullptr);
  tray::dialogs::detail::SetTextUtf8(state.edit, "não é ASCII");
  REQUIRE(tray::dialogs::detail::GetTextUtf8(state.edit) == "não é ASCII");
  SendMessageW(host, WM_CLOSE, 0, 0);
}

TEST_CASE("dialog hardware smoke closes on WM_CLOSE") {
  std::atomic<bool> found{false};
  auto closer = AutoClose(L"Hardware - llama_serve", &found);
  const auto temp = std::filesystem::temp_directory_path() /
                    "llama_serve_dialog_hw_smoke";
  tray::dialogs::ShowHardwareDialog(nullptr, {temp});
  closer.join();
  DrainQuit();
  REQUIRE(found.load());
}

TEST_CASE("dialog models smoke closes on WM_CLOSE") {
  std::atomic<bool> found{false};
  auto closer = AutoClose(L"Modelos - llama_serve", &found);
  const auto temp = std::filesystem::temp_directory_path() /
                    "llama_serve_dialog_models_smoke";
  tray::dialogs::ShowModelsDialog(nullptr, {temp, {}, false, {}});
  closer.join();
  DrainQuit();
  REQUIRE(found.load());
}

TEST_CASE("dialog modal forwards tray Exit to the outer loop") {
  tray::MessageWindow window;
  REQUIRE(window.Create());
  window.OnCommand([&](unsigned id) {
    if (id == static_cast<unsigned>(tray::Command::Exit)) window.Quit();
  });

  std::atomic<bool> found{false};
  auto sender = std::thread([&found, &window] {
    for (int i = 0; i < 300; ++i) {
      const HWND hwnd = FindWindowW(L"llama_serve_dialog_host",
                                    L"Hardware - llama_serve");
      if (hwnd != nullptr) {
        found.store(true);
        SendMessageW(window.Handle(), WM_COMMAND,
                     static_cast<WPARAM>(tray::Command::Exit), 0);
        return;
      }
      Sleep(10);
    }
    SendMessageW(window.Handle(), WM_COMMAND,
                 static_cast<WPARAM>(tray::Command::Exit), 0);
  });

  const auto temp = std::filesystem::temp_directory_path() /
                    "llama_serve_dialog_quit_smoke";
  tray::dialogs::ShowHardwareDialog(nullptr, {temp});
  sender.join();
  window.Destroy();
  REQUIRE(found.load());

  MSG msg{};
  const BOOL got_quit =
      PeekMessageW(&msg, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE);
  REQUIRE(got_quit != FALSE);
  REQUIRE(msg.wParam == 0);
}
