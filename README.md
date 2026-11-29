# llama_serve

Booster portÃ¡til para o [llama.cpp](https://github.com/ggml-org/llama.cpp)
(build 10223): painel na bandeja do sistema para iniciar/parar o
`llama serve`, baixar modelos do Hugging Face e recomendar os que cabem no
seu hardware. BinÃ¡rio Ãºnico, sem instalaÃ§Ã£o â€” tudo ao lado do `.exe`.

## Funcionalidades (roadmap)

| Fase | Status | DescriÃ§Ã£o |
|---|---|---|
| 1 | âœ… | Scaffold: CMake, testes doctest, docs, agentes OpenCode |
| 2 | âœ… | Hardware completo (nÃºcleos fÃ­sicos, CPU, disco) |
| 3 | âœ… | Supervisor do `llama.exe` (job object + `/health`) |
| 4 | âœ… | Bandeja Win32 (iniciar/parar/status/sair) |
| 5 | âœ… | Busca e download de modelos Hugging Face |
| 6 | âœ… | DiÃ¡logos de modelos/hardware + recomendaÃ§Ã£o na UI |
| 7 | âœ… | Pacote portÃ¡til + material didÃ¡tico |

## Build

PrÃ©-requisito: VS2019 BuildTools (jÃ¡ instalado nesta mÃ¡quina).

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build.ps1
```

Configura, compila e roda os testes (`ctest`), usando o CMake/Ninja
embutidos no BuildTools.

```powershell
build\llama_serve.exe            # bandeja: iniciar/parar/status/modelos/hardware/sair
build\llama_serve.exe --status   # imprime status do hardware e do servidor
build\llama_serve.exe --serve    # inicia o llama.exe e vigia /health (console)
```

## Pacote portÃ¡til

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\package_portable.ps1
```

Gera `dist\llama_serve-1.0.0-portable.zip` com o executÃ¡vel, `llama.exe` e
suas DLLs, `config.json`, catÃ¡logo, documentaÃ§Ã£o, `models\` e
`SHA256SUMS.txt`. O script roda build + testes antes de empacotar; use
`-SkipBuild` para reempacotar sem recompilar.

O Ã­cone na bandeja muda de cor: cinza (parado), Ã¢mbar (iniciando), verde
(rodando), vermelho (erro) e azul (baixando, Fase 5). Clique direito abre o
menu; duplo clique mostra o painel de status. "Modelos" recomenda pelo
hardware, lista `models/*.gguf`, busca no Hugging Face, baixa `.gguf` e salva
o escolhido como `default_repo` ou `local_model`; "Hardware" mostra
CPU/GPU/RAM/disco.

## Testes

```powershell
ctest --test-dir build --output-on-failure
```

SuÃ­tes: `str`, `config`, `command_line`, `catalog`, `recommender`,
`hardware`, `server_process`, `health`, `supervisor`, `tray`, `hf`,
`dialogs`.

## Estrutura

```
src/           app, hardware, catalog, hf, server, tray, util
tests/         doctest + CTest
third_party/   nlohmann/json.hpp, doctest/doctest.h (vendored)
data/          models_catalog.json (modelos recomendados)
docs/          arquitetura, APIs, curso didÃ¡tico
scripts/       build.ps1 (build+test), package_portable.ps1 (build+zip)
.opencode/     agentes, comandos e skill do projeto
```

## ConfiguraÃ§Ã£o

`config.json` ao lado do executÃ¡vel (opcional â€” padrÃµes entre parÃªnteses):

`llama_exe` Ã© resolvido **relativo Ã  raiz portÃ¡til** (o `llama.exe` fica ao
lado do `llama_serve.exe`); use um caminho absoluto se o binÃ¡rio estiver em
outro lugar. `default_repo` (ex.: `user/repo:Q8_0`) tem prioridade; se estiver
vazio, `local_model` define o `.gguf` carregado com `-m`. Se ambos estiverem
vazios, o supervisor usa o maior `models/*.gguf`.

```json
{
  "host": "127.0.0.1",
  "port": 8009,
  "llama_exe": "llama.exe",
  "default_repo": "",
  "local_model": "models/Qwen3.5-2B-Q8_0.gguf",
  "models_dir": "models",
  "context_size": 4096,
  "jinja": true,
  "gpu_layers": -1
}
```

Na bandeja, `Modelos` â†’ `Modelos locais em models/` lista os `.gguf` da pasta
com nome e tamanho; `Selecionar` grava `local_model` e limpa `default_repo`.
Selecionar um repo recomendado/baixado faz o contrÃ¡rio. Nomes com acento e
`.GGUF` maiÃºsculo sÃ£o aceitos.

## DocumentaÃ§Ã£o

- `docs/architecture.md` â€” mÃ³dulos e fluxo
- `docs/build.md` â€” toolchain, alvos e pacote portÃ¡til
- `docs/testing.md` â€” suÃ­tes CTest e convenÃ§Ãµes
- `docs/api/llama-server.md` â€” endpoints usados do `llama serve`
- `docs/api/huggingface.md` â€” API usada para busca/download
- `docs/curso/` â€” material didÃ¡tico (C++, Win32, WinHTTP, CMake, empacotamento)
- `AGENTS.md` â€” convenÃ§Ãµes para agentes de cÃ³digo

