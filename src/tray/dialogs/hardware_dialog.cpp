#include "tray/dialogs/dialogs.hpp"

#include <algorithm>
#include <memory>

#include "hardware/hardware.hpp"
#include "tray/dialogs/dialog_util.hpp"
#include "tray/dialogs/format.hpp"
#include "util/fs.hpp"

namespace llama_serve::tray::dialogs {
namespace {

constexpr int kTextId = 100;
constexpr int kCloseId = 1;

class HardwareState final : public detail::DialogBase {
 public:
  explicit HardwareState(const HardwareProfile& hw) : text_(format::Hardware(hw)) {}

  LRESULT Handle(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) override {
    switch (msg) {
      case WM_CREATE: {
        text_ctrl_ = detail::AddControl(
            hwnd, L"EDIT", nullptr,
            ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL |
                WS_BORDER,
            kTextId, 10, 10, 540, 320);
        button_ = detail::AddControl(hwnd, L"BUTTON", L"Fechar", 0, kCloseId,
                                     460, 340, 90, 24);
        detail::SetTextUtf8(text_ctrl_, text_);
        return 0;
      }
      case WM_SIZE: {
        const int width = LOWORD(lparam);
        const int height = HIWORD(lparam);
        if (text_ctrl_ != nullptr) {
          MoveWindow(text_ctrl_, 10, 10, std::max(width - 20, 80),
                     std::max(height - 60, 80), TRUE);
        }
        if (button_ != nullptr) {
          MoveWindow(button_, std::max(width - 100, 10),
                     std::max(height - 34, 10), 90, 24, TRUE);
        }
        return 0;
      }
      case WM_COMMAND:
        if (LOWORD(wparam) == kCloseId || LOWORD(wparam) == IDCANCEL) {
          DestroyWindow(hwnd);
        }
        return 0;
      case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
      default:
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    }
  }

 private:
  std::string text_;
  HWND text_ctrl_ = nullptr;
  HWND button_ = nullptr;
};

}  // namespace

void ShowHardwareDialog(HWND parent, const HardwareDialogOptions& options) {
  const auto exe_dir =
      options.exe_dir.empty() ? fs::ExeDir() : options.exe_dir;
  auto state = std::make_unique<HardwareState>(DetectHardware(exe_dir));

  HWND hwnd = nullptr;
  if (!detail::CreateHost(parent, state.get(), L"Hardware - llama_serve", 560,
                          400, &hwnd)) {
    return;
  }
  detail::RunModal(hwnd, parent);
}

}  // namespace llama_serve::tray::dialogs
