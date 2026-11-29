# Testes

## Rodar

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build.ps1
# ou, com build existente:
ctest --test-dir build --output-on-failure
```

## Suítes

| `add_test` | Casos | Cobre |
|---|---|---|
| `str` | `utf8*` | conversão UTF-8 ↔ UTF-16 |
| `config` | `config*` | JSON roundtrip, load/save, defaults |
| `command_line` | `*llama serve*`, `local model*`, `build command*` | montagem da CLI (inclui aspas em caminho com espaço) |
| `catalog` | `catalog*`, `load models*` | leitura de `data/models_catalog.json` |
| `recommender` | `recommend*`, `recommender*` | fit por RAM, ordenação, clamp de folga |
| `hardware` | `detect hardware*`, `describe hardware*` | RAM/CPU/disco reais + `Describe()` |
| `server_process` | `server process*` | `CreateProcessW` + job object: exit code, `Stop()`, exe inexistente |
| `health` | `health*` | `GET /health` via WinHTTP contra servidor loopback (200/500/503) |
| `supervisor` | `pick local*`, `server state*`, `server config*` | maior `.gguf` de `models/`, rótulos, transições e troca de config |
| `tray` | `tray*`, `hidden window*` | rótulos PT-BR, tooltip UTF-8/limite, ids do menu, `SendMessageW` na janela oculta |
| `hf` | `hf*` | URLs/parsers puros, GET em loopback, `.part` + resume 206/200, validador, cancel e rename |
| `dialogs` | `dialog*` | formatadores PT-BR, UTF-8 nos controles, smoke dos diálogos e repasse de `WM_QUIT` |

## Como adicionar um teste

1. Crie `tests/test_<modulo>.cpp`:

```cpp
#include <doctest/doctest.h>
#include "modulo/modulo.hpp"

TEST_CASE("comportamento esperado") {
  REQUIRE(1 + 1 == 2);
}
```

2. Registre em `tests/CMakeLists.txt`:
   - no `add_executable(llama_serve_tests ...)`
   - `add_test(NAME <modulo> COMMAND llama_serve_tests "-tc=caso*")`
     (aspas ao redor do argumento inteiro, nunca dentro do filtro)

3. `scripts\build.ps1` → tudo verde.

## Regras

- **Sem internet** e sem `llama.exe` (o CI/máquina pode não ter). Loopback
  é permitido: o teste pode abrir um `SOCKET` em `127.0.0.1` e servir a
  própria resposta; filhos de processo usam só `cmd.exe`.
- Um `TEST_CASE` por comportamento; falhas devem apontar o módulo.
- Caminho de arquivos do repo via macro `LLAMA_SERVE_SOURCE_DIR`
  (definida no CMake), nunca `..` relativo ao cwd do teste.
- Arquivos temporários: `std::filesystem::temp_directory_path()` + limpeza.
