#include "tray/dialogs/dialog_util.hpp"

#include <commctrl.h>

#include <algorithm>
#include <exception>

#include "util/log.hpp"
#include "util/str.hpp"
#include "util/win32.hpp"

namespace llama_serve::tray::dialogs::detail {
namespace {

constexpr wchar_t kClassName[] = L"llama_serve_dialog_host";

}  // namespace

bool EnsureClass() {
  INITCOMMONCONTROLSEX icc{};
  icc.dwSize = sizeof(icc);
  icc.dwICC = ICC_PROGRESS_CLASS;
  InitCommonControlsEx(&icc);

  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = &DialogWndProc;
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
  wc.lpszClassName = kClassName;
  if (RegisterClassExW(&wc) != 0) return true;
  return GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

LRESULT CALLBACK DialogWndProc(HWND hwnd, UINT msg, WPARAM wparam,
                               LPARAM lparam) {
  auto* state = reinterpret_cast<DialogBase*>(
      GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (state == nullptr) {
    if (msg == WM_CREATE) {
      auto* create = reinterpret_cast<CREATESTRUCTW*>(lparam);
      state = static_cast<DialogBase*>(create->lpCreateParams);
      SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                        reinterpret_cast<LONG_PTR>(state));
    } else {
      return DefWindowProcW(hwnd, msg, wparam, lparam);
    }
  }

  LRESULT result = 0;
  try {
    result = state->Handle(hwnd, msg, wparam, lparam);
  } catch (const std::exception& e) {
    log::Error("dialog exception: " + std::string(e.what()));
  } catch (...) {
    log::Error("dialog exception desconhecida");
  }
  if (msg == WM_NCDESTROY) {
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
  }
  return result;
}

bool CreateHost(HWND parent, DialogBase* state, const wchar_t* title,
                int width, int height, HWND* out) {
  if (out == nullptr || state == nullptr) return false;
  *out = nullptr;
  if (!EnsureClass()) {
    log::Error("RegisterClassExW(dialog) failed: " + win32::ErrorMessage());
    return false;
  }

  int x = CW_USEDEFAULT;
  int y = CW_USEDEFAULT;
  if (parent != nullptr && IsWindow(parent)) {
    RECT rect{};
    if (GetWindowRect(parent, &rect)) {
      x = rect.left + (rect.right - rect.left - width) / 2;
      y = rect.top + (rect.bottom - rect.top - height) / 2;
      x = std::max(x, 0);
      y = std::max(y, 0);
    }
  }

  HWND hwnd = CreateWindowExW(
      WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, kClassName, title,
      WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPSIBLINGS, x, y, width, height,
      parent, nullptr, GetModuleHandleW(nullptr), state);
  if (hwnd == nullptr) {
    log::Error("CreateWindowExW(dialog) failed: " + win32::ErrorMessage());
    return false;
  }
  *out = hwnd;
  return true;
}

void RunModal(HWND dialog, HWND parent) {
  const bool reenable = parent != nullptr && IsWindow(parent) &&
                        IsWindowEnabled(parent) != FALSE;
  if (reenable) EnableWindow(parent, FALSE);
  ShowWindow(dialog, SW_SHOW);
  UpdateWindow(dialog);

  MSG msg{};
  BOOL result = 0;
  while (IsWindow(dialog) && (result = GetMessageW(&msg, nullptr, 0, 0)) > 0) {
    if (!IsDialogMessageW(dialog, &msg)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }
  if (result <= 0) {
    if (result < 0) {
      log::Error("GetMessageW(dialog) failed: " + win32::ErrorMessage());
    }
    // WM_QUIT was consumed by this loop: close the dialog while its state is
    // still alive and hand the quit message back to the outer message loop.
    if (IsWindow(dialog)) DestroyWindow(dialog);
    if (result == 0) PostQuitMessage(static_cast<int>(msg.wParam));
  }

  if (reenable && IsWindow(parent)) {
    EnableWindow(parent, TRUE);
    SetForegroundWindow(parent);
  }
}

HWND AddControl(HWND parent, const wchar_t* class_name, const wchar_t* text,
                DWORD style, int id, int x, int y, int width, int height,
                DWORD ex_style) {
  const DWORD tab_stop = id == 0 ? 0 : WS_TABSTOP;
  return CreateWindowExW(
      ex_style, class_name, text,
      WS_CHILD | WS_VISIBLE | tab_stop | style, x, y, width, height, parent,
      reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
      GetModuleHandleW(nullptr), nullptr);
}

void SetTextUtf8(HWND control, std::string_view utf8) {
  if (control == nullptr) return;
  const std::wstring text = str::Utf8ToWide(utf8);
  SetWindowTextW(control, text.c_str());
}

std::string GetTextUtf8(HWND control) {
  if (control == nullptr) return {};
  const int length = GetWindowTextLengthW(control);
  if (length <= 0) return {};
  std::wstring buffer(static_cast<size_t>(length) + 1, L'\0');
  const int copied = GetWindowTextW(control, buffer.data(),
                                    static_cast<int>(buffer.size()));
  if (copied <= 0) return {};
  buffer.resize(static_cast<size_t>(copied));
  return str::WideToUtf8(buffer);
}

}  // namespace llama_serve::tray::dialogs::detail
