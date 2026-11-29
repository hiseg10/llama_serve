#include "tray/tray.hpp"

#include <algorithm>
#include <vector>

#include "util/log.hpp"
#include "util/str.hpp"
#include "util/win32.hpp"

namespace llama_serve::tray {

namespace {

// 16x16 solid icon generated in memory: no external assets to package.
HICON MakeIcon(unsigned char red, unsigned char green, unsigned char blue) {
  constexpr int kSize = 16;
  std::vector<BYTE> xor_bits(static_cast<size_t>(kSize) * kSize * 4, 0);
  std::vector<BYTE> and_bits(static_cast<size_t>(kSize / 8) * kSize, 0);

  for (int y = 0; y < kSize; ++y) {
    for (int x = 0; x < kSize; ++x) {
      const bool corner = (x < 2 || x >= kSize - 2) &&
                          (y < 2 || y >= kSize - 2);
      BYTE* pixel = &xor_bits[(static_cast<size_t>(y) * kSize + x) * 4];
      pixel[0] = blue;
      pixel[1] = green;
      pixel[2] = red;
      pixel[3] = 0xFF;
      if (corner) {
        and_bits[static_cast<size_t>(y) * 2 + x / 8] |=
            static_cast<BYTE>(1U << (7 - (x % 8)));
      }
    }
  }

  HBITMAP color = CreateBitmap(kSize, kSize, 1, 32, xor_bits.data());
  HBITMAP mask = CreateBitmap(kSize, kSize, 1, 1, and_bits.data());
  if (color == nullptr || mask == nullptr) {
    if (color != nullptr) DeleteObject(color);
    if (mask != nullptr) DeleteObject(mask);
    return nullptr;
  }

  ICONINFO info{};
  info.fIcon = TRUE;
  info.xHotspot = kSize / 2;
  info.yHotspot = kSize / 2;
  info.hbmMask = mask;
  info.hbmColor = color;
  HICON icon = CreateIconIndirect(&info);
  DeleteObject(color);
  DeleteObject(mask);
  return icon;
}

}  // namespace

NOTIFYICONDATAW BuildNotifyData(HWND window, unsigned callback_msg,
                                HICON icon) {
  NOTIFYICONDATAW data{};
  data.cbSize = sizeof(data);
  data.hWnd = window;
  data.uID = kIconId;
  data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
  data.uCallbackMessage = callback_msg;
  data.hIcon = icon;
  return data;
}

const char* StateLabel(int state) {
  switch (state) {
    case static_cast<int>(IconState::Stopped):
      return "parado";
    case static_cast<int>(IconState::Starting):
      return "iniciando";
    case static_cast<int>(IconState::Running):
      return "rodando";
    case static_cast<int>(IconState::Error):
      return "erro";
    case static_cast<int>(IconState::Downloading):
      return "baixando";
    default:
      return "desconhecido";
  }
}

std::wstring FitTooltip(std::string_view utf8) {
  std::wstring tip = str::Utf8ToWide(utf8);
  constexpr size_t kMax = 127;
  if (tip.size() > kMax) {
    tip.resize(kMax);
    if ((tip[kMax - 1] & 0xFC00) == 0xD800) {
      tip.resize(kMax - 1);
    }
  }
  return tip;
}

TrayIcon::~TrayIcon() { Destroy(); }

bool TrayIcon::Create(HWND window, unsigned callback_msg) {
  if (created_) return true;
  if (window == nullptr) return false;

  const unsigned char colors[kIconStateCount][3] = {
      {0x80, 0x80, 0x80}, {0xFF, 0xC0, 0x00}, {0x00, 0xC0, 0x00},
      {0xC0, 0x00, 0x00}, {0x00, 0x80, 0xFF},
  };
  for (int i = 0; i < kIconStateCount; ++i) {
    icons_[static_cast<size_t>(i)] =
        MakeIcon(colors[i][0], colors[i][1], colors[i][2]);
    if (icons_[static_cast<size_t>(i)] == nullptr) {
      log::Error("CreateIconIndirect failed: " + win32::ErrorMessage());
      DestroyIcons();
      return false;
    }
  }

  NOTIFYICONDATAW data = BuildNotifyData(window, callback_msg, icons_[0]);
  const std::wstring tip = FitTooltip("llama_serve");
  std::copy(tip.begin(), tip.end(), data.szTip);

  if (!Shell_NotifyIconW(NIM_ADD, &data)) {
    log::Error("Shell_NotifyIconW(NIM_ADD) failed: " + win32::ErrorMessage());
    DestroyIcons();
    return false;
  }
  window_ = window;
  callback_msg_ = callback_msg;
  state_ = static_cast<int>(IconState::Stopped);
  created_ = true;
  return true;
}

void TrayIcon::Destroy() {
  if (created_) {
    NOTIFYICONDATAW data = BuildNotifyData(window_, callback_msg_, icons_[0]);
    if (!Shell_NotifyIconW(NIM_DELETE, &data)) {
      log::Warn("Shell_NotifyIconW(NIM_DELETE) failed: " +
                win32::ErrorMessage());
    }
    created_ = false;
  }
  DestroyIcons();
  window_ = nullptr;
  callback_msg_ = 0;
  state_ = -1;
}

void TrayIcon::SetState(int state) {
  if (state < 0 || state >= kIconStateCount || !created_ || state == state_) {
    return;
  }
  NOTIFYICONDATAW data =
      BuildNotifyData(window_, callback_msg_, icons_[static_cast<size_t>(state)]);
  data.uFlags = NIF_ICON;
  if (!Shell_NotifyIconW(NIM_MODIFY, &data)) {
    log::Warn("Shell_NotifyIconW(NIM_MODIFY) failed: " + win32::ErrorMessage());
    return;
  }
  state_ = state;
}

void TrayIcon::SetTooltip(const char* text) {
  if (!created_) return;
  NOTIFYICONDATAW data = BuildNotifyData(window_, callback_msg_, icons_[0]);
  data.uFlags = NIF_TIP;
  const std::wstring tip =
      FitTooltip(text != nullptr ? text : "llama_serve");
  std::copy(tip.begin(), tip.end(), data.szTip);
  if (!Shell_NotifyIconW(NIM_MODIFY, &data)) {
    log::Warn("Shell_NotifyIconW(NIM_MODIFY) failed: " + win32::ErrorMessage());
  }
}

void TrayIcon::DestroyIcons() {
  for (HICON icon : icons_) {
    if (icon != nullptr) DestroyIcon(icon);
  }
  icons_.fill(nullptr);
}

}  // namespace llama_serve::tray
