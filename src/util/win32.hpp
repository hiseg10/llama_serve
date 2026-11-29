#pragma once

#include <windows.h>
#include <winhttp.h>

#include <string>

namespace llama_serve::win32 {

// RAII wrapper for HANDLE (process, job, event...).
class Handle {
 public:
  Handle() = default;
  explicit Handle(HANDLE h) : handle_(h) {}
  ~Handle() { Reset(); }

  Handle(const Handle&) = delete;
  Handle& operator=(const Handle&) = delete;

  Handle(Handle&& other) noexcept : handle_(other.handle_) {
    other.handle_ = nullptr;
  }
  Handle& operator=(Handle&& other) noexcept {
    if (this != &other) {
      Reset();
      handle_ = other.handle_;
      other.handle_ = nullptr;
    }
    return *this;
  }

  bool Valid() const { return handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE; }
  HANDLE Get() const { return handle_; }
  HANDLE* Put() { Reset(); return &handle_; }

  void Reset(HANDLE h = nullptr) {
    if (Valid()) CloseHandle(handle_);
    handle_ = h;
  }

  HANDLE Release() {
    HANDLE h = handle_;
    handle_ = nullptr;
    return h;
  }

 private:
  HANDLE handle_ = nullptr;
};

// Menus are released with DestroyMenu, not CloseHandle.
class MenuHandle {
 public:
  MenuHandle() = default;
  explicit MenuHandle(HMENU menu) : menu_(menu) {}
  ~MenuHandle() { Reset(); }

  MenuHandle(const MenuHandle&) = delete;
  MenuHandle& operator=(const MenuHandle&) = delete;

  MenuHandle(MenuHandle&& other) noexcept : menu_(other.menu_) {
    other.menu_ = nullptr;
  }
  MenuHandle& operator=(MenuHandle&& other) noexcept {
    if (this != &other) {
      Reset();
      menu_ = other.menu_;
      other.menu_ = nullptr;
    }
    return *this;
  }

  HMENU Get() const { return menu_; }
  explicit operator bool() const { return menu_ != nullptr; }

  void Reset(HMENU menu = nullptr) {
    if (menu_ != nullptr) DestroyMenu(menu_);
    menu_ = menu;
  }

 private:
  HMENU menu_ = nullptr;
};

// WinHTTP handles are closed with WinHttpCloseHandle, not CloseHandle.
class WinHttpHandle {
 public:
  WinHttpHandle() = default;
  explicit WinHttpHandle(HINTERNET h) : handle_(h) {}
  ~WinHttpHandle() { Reset(); }

  WinHttpHandle(const WinHttpHandle&) = delete;
  WinHttpHandle& operator=(const WinHttpHandle&) = delete;

  WinHttpHandle(WinHttpHandle&& other) noexcept : handle_(other.handle_) {
    other.handle_ = nullptr;
  }
  WinHttpHandle& operator=(WinHttpHandle&& other) noexcept {
    if (this != &other) {
      Reset();
      handle_ = other.handle_;
      other.handle_ = nullptr;
    }
    return *this;
  }

  bool Valid() const { return handle_ != nullptr; }
  HINTERNET Get() const { return handle_; }

  void Reset(HINTERNET h = nullptr) {
    if (handle_ != nullptr) WinHttpCloseHandle(handle_);
    handle_ = h;
  }

 private:
  HINTERNET handle_ = nullptr;
};

// Formats a Win32 error code into a UTF-8 message.
std::string ErrorMessage(DWORD error = GetLastError());

}  // namespace llama_serve::win32
