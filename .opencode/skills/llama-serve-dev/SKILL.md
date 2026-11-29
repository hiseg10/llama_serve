---
name: llama-serve-dev
description: Use ao desenvolver o projeto C++ llama_serve (arquivos CMakeLists.txt, src/, tests/, scripts/build.ps1 e package_portable.ps1, módulos hf/server/tray/catalog). Traz comandos de build/teste, convenções de código e o mapa das fases.
---

# Desenvolvimento do llama_serve

Projeto C++20 portátil no Windows (MSVC 14.29 / VS2019 BuildTools, sem
vcpkg). Antes de qualquer mudança, leia `AGENTS.md` na raiz.

## Comandos

- Build + testes: `powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build.ps1`
- Só testes: `ctest --test-dir build --output-on-failure`
- Rodar: `build\llama_serve.exe`
- Servidor: `build\llama_serve.exe --serve` (Ctrl+C para parar)
- Pacote: `powershell -NoProfile -ExecutionPolicy Bypass -File scripts\package_portable.ps1`

## Convenções críticas

- UTF-8 interno; `src/util/str.hpp` para converter na fronteira Win32.
- Handles Win32 só via RAII (`src/util/win32.hpp`).
- Sem dependências novas; JSON = `third_party/nlohmann`, testes = `third_party/doctest`.
- Nomespaces `llama_serve::*`; includes a partir de `src/` (`#include "util/..."`).
- Pendências = `// TODO(Fase N): ...`.
- UI em PT-BR, código/comentários em inglês.

## Mapa dos módulos

| Módulo | Papel | Fase |
|---|---|---|
| `src/util` | str/log/fs/win32 (pronto) | 1 ✅ |
| `src/hardware` | RAM/CPU/GPU/disco (pronto) | 2 ✅ |
| `src/server` | CreateProcess + job + `/health` (pronto) | 3 ✅ |
| `src/tray` | bandeja, janela oculta, menu, ícones por estado (pronto) | 4 ✅ |
| `src/hf` | WinHTTP, busca HF, download `.part` + resume (pronto) | 5 ✅ |
| `src/catalog` | catálogo + recommender (pronto) | 6 ✅ |
| `src/tray/dialogs` | modelos/hardware + busca/download HF (pronto) | 6 ✅ |
| `scripts/package_portable.ps1` | staging + DLLs + checksum + zip (pronto) | 7 ✅ |

## Testes

Arquivo novo em `tests/test_*.cpp` → registrar em `tests/CMakeLists.txt`
(no `add_executable` + `add_test` com filtro `"-tc=padrão*"`, sem aspas
dentro do padrão). Sem internet, sem
`llama.exe`; loopback (`127.0.0.1`, servidor HTTP mínimo no teste) e filhos
`cmd.exe` são permitidos. Caminho do catálogo: macro
`LLAMA_SERVE_SOURCE_DIR`.
