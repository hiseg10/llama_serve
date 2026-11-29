#pragma once

#include <windows.h>
#include <shellapi.h>

#include <array>
#include <string>
#include <string_view>

namespace llama_serve::tray {

enum class IconState : int {
  Stopped = 0,
  Starting = 1,
  Running = 2,
  Error = 3,
  Downloading = 4,
};

constexpr int kIconStateCount = 5;
constexpr UINT kIconId = 1;

// Exposed for tests: builds the NOTIFYICONDATAW shared by NIM_ADD/MODIFY/DELETE.
NOTIFYICONDATAW BuildNotifyData(HWND window, unsigned callback_msg,
                                HICON icon);

// PT-BR label used in the tooltip and status panel.
const char* StateLabel(int state);

// Converts UTF-8 to wide and fits NOTIFYICONDATAW.szTip (127 chars + NUL).
std::wstring FitTooltip(std::string_view utf8);

// Shell_NotifyIconW wrapper. Icons are switched by server state.
class TrayIcon {
 public:
  TrayIcon() = default;
  ~TrayIcon();

  TrayIcon(const TrayIcon&) = delete;
  TrayIcon& operator=(const TrayIcon&) = delete;

  bool Create(HWND window, unsigned callback_msg);
  void Destroy();

  // state: IconState value (0 stopped, 1 starting, 2 running, 3 error,
  // 4 downloading).
  void SetState(int state);
  void SetTooltip(const char* text);

 private:
  void DestroyIcons();

  bool created_ = false;
  HWND window_ = nullptr;
  unsigned callback_msg_ = 0;
  int state_ = -1;
  std::array<HICON, kIconStateCount> icons_{};
};

}  // namespace llama_serve::tray
