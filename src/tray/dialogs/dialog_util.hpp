#pragma once

#include <windows.h>

#include <string>
#include <string_view>

namespace llama_serve::tray::dialogs::detail {

// State objects implement this interface and live until DestroyWindow returns.
class DialogBase {
 public:
  virtual ~DialogBase() = default;
  virtual LRESULT Handle(HWND hwnd, UINT msg, WPARAM wparam,
                         LPARAM lparam) = 0;
};

bool EnsureClass();
LRESULT CALLBACK DialogWndProc(HWND hwnd, UINT msg, WPARAM wparam,
                               LPARAM lparam);

// Creates a centered popup host; state must outlive the window.
bool CreateHost(HWND parent, DialogBase* state, const wchar_t* title,
                int width, int height, HWND* out);

// Runs a modal loop with tab/Enter handling; re-enables parent on exit.
void RunModal(HWND dialog, HWND parent);

HWND AddControl(HWND parent, const wchar_t* class_name, const wchar_t* text,
                DWORD style, int id, int x, int y, int width, int height,
                DWORD ex_style = 0);

void SetTextUtf8(HWND control, std::string_view utf8);
std::string GetTextUtf8(HWND control);

}  // namespace llama_serve::tray::dialogs::detail
