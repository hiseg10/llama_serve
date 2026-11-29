# 02 — Message loop do Win32 (base da bandeja)

**Objetivo:** entender a janela oculta + `GetMessage` que sustenta o
ícone de bandeja (Fase 4, implementado).

## Conceito

Programas Win32 vivem de **mensagens**: cada evento vira um `MSG` numa
fila. Uma janela "normal" é visível; a do llama_serve será **oculta**
(existe para receber mensagens, não para aparecer):

```
RegisterClassW → CreateWindowExW (sem WS_VISIBLE)
→ Shell_NotifyIconW(NIM_ADD)        // ícone na bandeja
→ while (GetMessageW(&msg)) { ... DispatchMessageW(&msg); }
→ Shell_NotifyIconW(NIM_DELETE)
```

O clique no ícone chega como `WM_APP + 1` (callback registrado no
`NOTIFYICONDATAW.uCallbackMessage`), e o menu usa `WM_COMMAND`. O health
é um `SetTimer(hwnd, 1, 1000, nullptr)` → `WM_TIMER`.

## Código real (Fase 4 ✅)

```cpp
// src/tray/window.hpp
class MessageWindow {
  bool Create();          // RegisterClassExW + CreateWindowExW oculta
  int Run();              // GetMessageW loop
  void Quit();            // WM_APP+2 → PostQuitMessage na UI thread
  void OnCommand(CommandFn);  // WM_COMMAND → ações do menu
  void OnTimer(TimerFn);      // WM_TIMER → PollHealth()
};
```

O `WndProc` guarda `this` em `GWLP_USERDATA` para despachar para a
instância. O menu é criado com `CreatePopupMenu`/`AppendMenuW` e
`TrackPopupMenu(..., TPM_RETURNCMD, ...)`, que devolve o id escolhido;
ele é repostado como `WM_COMMAND` para o mesmo `HWND`.

## Diálogos modais (Fase 6)

O host é uma janela `WS_POPUP` registrada em `tray/dialogs/dialog_util.cpp`.
Cada diálogo guarda seu estado em `GWLP_USERDATA` (uma classe derivada de
`DialogBase`) e cria os controles em `WM_CREATE` — sem arquivo `.rc`.

`RunModal` desabilita a janela pai, roda `GetMessage` + `IsDialogMessage`
(tab/Enter) e reabilita o pai ao sair. Se o loop consumir `WM_QUIT`, ele
destrói o diálogo com o estado ainda vivo e chama `PostQuitMessage` de novo:
assim "Sair" no menu da bandeja não deixa a janela órfã nem prende o loop
externo. `WM_NCDESTROY` limpa o ponteiro de usuário.

Busca e download usam `std::thread`; só as mensagens de conclusão fazem
`join()`, então `kProgress` não congela a barra. Payloads postados ficam
em `in_flight_` (com mutex) até serem consumidos, evitando vazamento se a
janela fechar primeiro.

## Armadilha

Chamar `GetMessage` na mesma thread que cria a janela **em ordem errada**
ou bloquear a thread com `Sleep` — a UI trava. E esquecer `NIM_DELETE` ao
sair deixa o ícone fantasma até o Explorer reiniciar.

## Exercício (resolvido)

O `WndProc` trata `WM_APP + 1` (menu no botão direito, status no duplo clique) e
`WM_COMMAND` (`Command::Exit` chama `Quit()`). Experimente trocar o ícone por
estado em `TrayIcon::SetState`.

<details><summary>Gabarito (recorte de src/tray/window.cpp)</summary>

```cpp
LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
    case WM_APP + 1:
      if (l == WM_RBUTTONUP) ShowMenu();
      return 0;
    case kQuitMessage:
      PostQuitMessage(0);
      return 0;
    case WM_COMMAND:
      if (LOWORD(w) == static_cast<WORD>(Command::Exit)) Quit();
      return 0;
    default:
      return DefWindowProcW(h, m, w, l);
  }
}
```

</details>
