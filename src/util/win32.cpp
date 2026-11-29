#include "util/win32.hpp"

#include "util/str.hpp"

namespace llama_serve::win32 {

std::string ErrorMessage(DWORD error) {
  wchar_t* buffer = nullptr;
  const DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                      FORMAT_MESSAGE_IGNORE_INSERTS;
  const DWORD len =
      FormatMessageW(flags, nullptr, error, 0,
                     reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);
  std::string message;
  if (len != 0 && buffer != nullptr) {
    std::wstring_view view(buffer, len);
    while (!view.empty() &&
           (view.back() == L'\r' || view.back() == L'\n' || view.back() == L' ')) {
      view.remove_suffix(1);
    }
    message = str::WideToUtf8(view);
    LocalFree(buffer);
  }
  if (message.empty()) {
    message = "Win32 error " + std::to_string(error);
  }
  return message;
}

}  // namespace llama_serve::win32
