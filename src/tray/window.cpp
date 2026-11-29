#include "tray/window.hpp"

#include "tray/commands.hpp"
#include "util/log.hpp"
#include "util/win32.hpp"

namespace llama_serve::tray {

namespace {

constexpr wchar_t kWindowClass[] = L"llama_serve_hidden_window";

MessageWindow* FromHwnd(HWND hwnd) {
  return reinterpret_cast<MessageWindow*>(
      GetWindowLongPtrW(hwnd, GWLP_USERDATA));
}

}  // namespace

bool MessageWindow::Create() {
  HWND hwnd = Handle();
  if (hwnd != nullptr) return true;

  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = &MessageWindow::WndProc;
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.lpszClassName = kWindowClass;
  if (!RegisterClassExW(&wc)) {
    if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
      log::Error("RegisterClassExW failed: " + win32::ErrorMessage());
      return false;
    }
  }

  // No WS_VISIBLE: the window exists only to receive messages.
  hwnd = CreateWindowExW(0, kWindowClass, L"llama_serve", 0, 0, 0, 0, 0,
                         nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
  if (hwnd == nullptr) {
    log::Error("CreateWindowExW failed: " + win32::ErrorMessage());
    return false;
  }
  SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
  window_.store(hwnd);
  return true;
}

MessageWindow::~MessageWindow() { Destroy(); }

void MessageWindow::Destroy() {
  HWND hwnd = window_.exchange(nullptr);
  if (hwnd == nullptr) return;
  SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
  DestroyWindow(hwnd);
}

int MessageWindow::Run() {
  MSG msg{};
  BOOL result = 0;
  while ((result = GetMessageW(&msg, nullptr, 0, 0)) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  if (result < 0) {
    log::Error("GetMessageW failed: " + win32::ErrorMessage());
    return -1;
  }
  return static_cast<int>(msg.wParam);
}

void MessageWindow::Quit() {
  const HWND hwnd = Handle();
  if (hwnd != nullptr) {
    PostMessageW(hwnd, kQuitMessage, 0, 0);
  }
}

void MessageWindow::ShowMenu() {
  const HWND hwnd = Handle();
  if (hwnd == nullptr) return;

  win32::MenuHandle menu(CreatePopupMenu());
  if (!menu) return;

  AppendMenuW(menu.Get(), MF_STRING, static_cast<UINT_PTR>(Command::Start),
              L"Iniciar");
  AppendMenuW(menu.Get(), MF_STRING, static_cast<UINT_PTR>(Command::Stop),
              L"Parar");
  AppendMenuW(menu.Get(), MF_STRING, static_cast<UINT_PTR>(Command::Status),
              L"Status");
  AppendMenuW(menu.Get(), MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu.Get(), MF_STRING, static_cast<UINT_PTR>(Command::Models),
              L"Modelos");
  AppendMenuW(menu.Get(), MF_STRING, static_cast<UINT_PTR>(Command::Hardware),
              L"Hardware");
  AppendMenuW(menu.Get(), MF_STRING, static_cast<UINT_PTR>(Command::Exit),
              L"Sair");

  POINT cursor{};
  GetCursorPos(&cursor);
  SetForegroundWindow(hwnd);
  const UINT chosen = TrackPopupMenu(
      menu.Get(), TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, cursor.x, cursor.y,
      0, hwnd, nullptr);
  PostMessageW(hwnd, WM_NULL, 0, 0);
  if (chosen != 0) {
    PostMessageW(hwnd, WM_COMMAND, chosen, 0);
  }
}

LRESULT CALLBACK MessageWindow::WndProc(HWND hwnd, UINT msg, WPARAM wparam,
                                        LPARAM lparam) {
  MessageWindow* self = FromHwnd(hwnd);
  switch (msg) {
    case kTrayMessage:
      if (lparam == WM_RBUTTONUP || lparam == WM_CONTEXTMENU) {
        if (self != nullptr) self->ShowMenu();
      } else if (lparam == WM_LBUTTONDBLCLK && self != nullptr &&
                 self->on_command_) {
        self->on_command_(static_cast<unsigned>(Command::Status));
      }
      return 0;
    case kQuitMessage:
      PostQuitMessage(0);
      return 0;
    case WM_COMMAND:
      if (self != nullptr && self->on_command_) {
        self->on_command_(LOWORD(wparam));
      }
      return 0;
    case WM_TIMER:
      if (wparam == kHealthTimerId && self != nullptr && self->on_timer_) {
        self->on_timer_();
      }
      return 0;
    case WM_DESTROY:
      return 0;
    default:
      return DefWindowProcW(hwnd, msg, wparam, lparam);
  }
}

}  // namespace llama_serve::tray
