#include <windows.h>

#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "tray/commands.hpp"
#include "tray/tray.hpp"
#include "tray/window.hpp"

using namespace llama_serve;

TEST_CASE("tray state labels") {
  REQUIRE(std::string(tray::StateLabel(0)) == "parado");
  REQUIRE(std::string(tray::StateLabel(1)) == "iniciando");
  REQUIRE(std::string(tray::StateLabel(2)) == "rodando");
  REQUIRE(std::string(tray::StateLabel(3)) == "erro");
  REQUIRE(std::string(tray::StateLabel(4)) == "baixando");
  REQUIRE(std::string(tray::StateLabel(99)) == "desconhecido");
}

TEST_CASE("tray tooltip UTF-8") {
  REQUIRE(tray::FitTooltip("llama_serve - rodando") ==
          L"llama_serve - rodando");

  const std::wstring tip = tray::FitTooltip("erro: não encontrado");
  REQUIRE(tip.find(L"não") != std::wstring::npos);

  const std::string long_text(300, 'x');
  REQUIRE(tray::FitTooltip(long_text).size() == 127);

  const std::wstring emoji = tray::FitTooltip(std::string(126, 'a') + "\U0001F600");
  REQUIRE(emoji.size() == 126);
  REQUIRE(emoji.find(L"\U0001F600") == std::wstring::npos);
}

TEST_CASE("tray notify data") {
  const NOTIFYICONDATAW data =
      tray::BuildNotifyData(nullptr, 1234, nullptr);
  REQUIRE(data.cbSize == sizeof(NOTIFYICONDATAW));
  REQUIRE(data.uID == tray::kIconId);
  REQUIRE(data.uFlags == (NIF_ICON | NIF_MESSAGE | NIF_TIP));
  REQUIRE(data.uCallbackMessage == 1234);
  REQUIRE(data.hWnd == nullptr);
  REQUIRE(data.hIcon == nullptr);
}

TEST_CASE("tray command ids are stable") {
  REQUIRE(static_cast<unsigned>(tray::Command::Start) == 1);
  REQUIRE(static_cast<unsigned>(tray::Command::Stop) == 2);
  REQUIRE(static_cast<unsigned>(tray::Command::Status) == 3);
  REQUIRE(static_cast<unsigned>(tray::Command::Exit) == 5);
  REQUIRE(static_cast<unsigned>(tray::Command::Hardware) == 6);
}

TEST_CASE("hidden window dispatches messages and quits") {
  tray::MessageWindow window;
  REQUIRE(window.Create());
  REQUIRE(window.Handle() != nullptr);

  std::vector<unsigned> events;
  bool ticked = false;
  window.OnCommand([&](unsigned id) { events.push_back(id); });
  window.OnTimer([&] { ticked = true; });

  SendMessageW(window.Handle(), WM_COMMAND,
               static_cast<WPARAM>(tray::Command::Stop), 0);
  SendMessageW(window.Handle(), WM_TIMER, 99, 0);
  REQUIRE_FALSE(ticked);
  SendMessageW(window.Handle(), WM_TIMER,
               static_cast<WPARAM>(tray::MessageWindow::kHealthTimerId), 0);
  REQUIRE(ticked);
  SendMessageW(window.Handle(), tray::MessageWindow::kTrayMessage, 0,
               WM_LBUTTONDBLCLK);

  REQUIRE(events.size() == 2);
  REQUIRE(events[0] == static_cast<unsigned>(tray::Command::Stop));
  REQUIRE(events[1] == static_cast<unsigned>(tray::Command::Status));

  window.Quit();
  REQUIRE(window.Run() == 0);
  window.Destroy();
  REQUIRE(window.Handle() == nullptr);
}

TEST_CASE("tray icon lifecycle") {
  tray::MessageWindow window;
  REQUIRE(window.Create());

  tray::TrayIcon icon;
  if (!icon.Create(window.Handle(), tray::MessageWindow::kTrayMessage)) {
    WARN("Shell_NotifyIconW indisponivel; ciclo do icone nao testado");
    window.Destroy();
    return;
  }
  icon.SetState(static_cast<int>(tray::IconState::Running));
  icon.SetTooltip("llama_serve - rodando");
  icon.Destroy();
  window.Destroy();
}
