#pragma once

#include <windows.h>

#include <atomic>
#include <functional>

namespace llama_serve::tray {

// Hidden top-level window that owns the tray icon and runs the message loop.
// Must be created, run and destroyed on the same (UI) thread.
class MessageWindow {
 public:
  using CommandFn = std::function<void(unsigned id)>;
  using TimerFn = std::function<void()>;

  // Callback messages registered with the shell / used to stop the loop.
  static constexpr unsigned kTrayMessage = WM_APP + 1;
  static constexpr unsigned kQuitMessage = WM_APP + 2;
  static constexpr unsigned kHealthTimerId = 1;

  MessageWindow() = default;
  ~MessageWindow();

  MessageWindow(const MessageWindow&) = delete;
  MessageWindow& operator=(const MessageWindow&) = delete;
  MessageWindow(MessageWindow&&) = delete;
  MessageWindow& operator=(MessageWindow&&) = delete;

  bool Create();
  void Destroy();

  // Runs GetMessage/DispatchMessage until Quit().
  int Run();

  // Posts kQuitMessage to a snapshot of the window handle (safe from a
  // worker thread); Destroy() must still run on the UI thread after Run().
  void Quit();

  void OnCommand(CommandFn fn) { on_command_ = std::move(fn); }
  void OnTimer(TimerFn fn) { on_timer_ = std::move(fn); }

  HWND Handle() const { return window_.load(); }

 private:
  static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wparam,
                                  LPARAM lparam);
  void ShowMenu();

  std::atomic<HWND> window_{nullptr};
  CommandFn on_command_;
  TimerFn on_timer_;
};

}  // namespace llama_serve::tray
