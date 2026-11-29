# AGENTS.md — llama_serve

Booster portátil em C++ para o llama.cpp (build 10223): bandeja de sistema,
supervisor do `llama serve`, download de modelos Hugging Face e recomendação
por hardware. Tudo relativo ao executável (portátil, sem instalação).

## Comandos

| Ação | Comando |
|---|---|
| Build + testes | `powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build.ps1` |
| Só configure | `vcvars64.bat && cmake --preset win-msvc` (ver `scripts/build.ps1`) |
| Build | `cmake --build build` |
| Testes | `ctest --test-dir build --output-on-failure` |
| Rodar (bandeja) | `build\llama_serve.exe` |
| Status headless | `build\llama_serve.exe --status` |
| Servidor (console) | `build\llama_serve.exe --serve` (Ctrl+C para parar) |
| Pacote portátil | `powershell -NoProfile -ExecutionPolicy Bypass -File scripts\package_portable.ps1` |

Toolchain: VS2019 BuildTools (MSVC 14.29) + CMake 3.20 + Ninja embutidos.
Nada de vcpkg, conan ou downloads no build.

## Convenções

- **C++20**, `/W4 /permissive- /utf-8`, sem exceções atravessando fronteiras C.
- **UTF-8 internamente**; conversão para wide só na fronteira Win32 (`util/str`).
- **RAII** para handles Win32 (`util/win32.hpp`). Nenhum `CloseHandle` manual.
- **Sem dependências novas** sem aprovação: só header-only vendored em
  `third_party/` (hoje: nlohmann/json, doctest). HTTP é WinHTTP nativo.
- **Namespaces**: `llama_serve` raiz; `llama_serve::{str,log,fs,win32,tray,hf,health}`.
- **Includes** relativos a `src/`: `#include "util/str.hpp"`.
- **Stubs** marcam trabalho pendente com `// TODO(Fase N): ...` e
  `log::Warn("... not implemented yet (Fase N)")`.
- **Strings de UI** em PT-BR; código e comentários em inglês.

## Fases (roadmap)

1. ✅ Scaffold: CMake, testes, docs, agentes
2. ✅ util/config/hardware completos (physical cores reais, disco)
3. ✅ Supervisor: CreateProcessW + job object + poll `/health`
4. ✅ Bandeja Win32: `Shell_NotifyIconW` + janela oculta + menu
5. ✅ HF: WinHTTP, busca `?filter=gguf`, download `.part` + resume
6. ✅ UI: diálogos de modelos/hardware + `Recommender` + busca/download HF
7. ✅ Pacote portátil (zip com `llama.exe` + DLLs) + docs do curso (01–07)

## Testes

- Framework: doctest (vendored), registry via CTest em `tests/CMakeLists.txt`.
- Novo teste: arquivo `tests/test_*.cpp`, incluir no `add_executable`, e
  `add_test` com filtro `-tc=padrão*` (sem aspas literais — elas fazem o
  doctest não encontrar casos e o CTest reportar falso positivo).
- Testes não devem depender de internet nem de `llama.exe`. Loopback
  (`127.0.0.1`, ex.: servidor HTTP mínimo no próprio teste) é permitido;
  filhos aceitos são `cmd.exe` (só `exit`/`ping` de loopback).
- Caminho do catálogo via macro `LLAMA_SERVE_SOURCE_DIR`.

## Arquitetura (resumo)

```
tray (Win32) ──► app (App/Config) ──► server (Supervisor/Process)
     │                  │                    │
  dialogs           catalog+recommender   llama.exe (job object)
     │                  │
     └──► hf (WinHTTP) ─┘ ──► models/*.gguf
```

Pacote: `scripts/package_portable.ps1` → `dist/llama_serve-<versão>-portable.zip`
(exe + `llama/` com DLLs + config/catalogo/docs + `SHA256SUMS.txt`).

Detalhes: `docs/architecture.md`, `docs/build.md`. APIs: `docs/api/`. Material
didático: `docs/curso/` (01–07).
