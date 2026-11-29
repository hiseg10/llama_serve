#include "tray/dialogs/dialogs.hpp"

#include "util/str.hpp"

namespace llama_serve::tray::dialogs {

void ShowMainPanel(HWND parent, const char* text) {
  const std::wstring message = str::Utf8ToWide(text != nullptr ? text : "");
  MessageBoxW(parent, message.c_str(), L"llama_serve",
              MB_OK | MB_ICONINFORMATION);
}

}  // namespace llama_serve::tray::dialogs
