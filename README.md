# llama_serve

Booster portátil para o [llama.cpp](https://github.com/ggml-org/llama.cpp)
(build 10223): painel na bandeja do sistema para iniciar/parar o
`llama serve`, baixar modelos do Hugging Face e recomendar os que cabem no
seu hardware. Binário único, sem instalação — tudo ao lado do `.exe`.

## Funcionalidades (roadmap)

| Fase | Status | Descrição |
|---|---|---|
| 1 | ✅ | Scaffold: CMake, testes doctest, docs, agentes OpenCode |
| 2 | ✅ | Hardware completo (núcleos físicos, CPU, disco) |
| 3 | ✅ | Supervisor do `llama.exe` (job object + `/health`) |
| 4 | ✅ | Bandeja Win32 (iniciar/parar/status/sair) |
| 5 | ✅ | Busca e download de modelos Hugging Face |
| 6 | ✅ | Diálogos de modelos/hardware + recomendação na UI |
| 7 | ✅ | Pacote portátil + material didático |

## Build

Pré-requisito: VS2019 BuildTools (já instalado nesta máquina).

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

## Pacote portátil

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\package_portable.ps1
```

Gera `dist\llama_serve-1.0.0-portable.zip` com o executável, `llama.exe` e
suas DLLs, `config.json`, catálogo, documentação, `models\` e
`SHA256SUMS.txt`. O script roda build + testes antes de empacotar; use
`-SkipBuild` para reempacotar sem recompilar.

O ícone na bandeja muda de cor: cinza (parado), âmbar (iniciando), verde
(rodando), vermelho (erro) e azul (baixando, Fase 5). Clique direito abre o
menu; duplo clique mostra o painel de status. "Modelos" recomenda pelo
hardware, lista `models/*.gguf`, busca no Hugging Face, baixa `.gguf` e salva
o escolhido como `default_repo` ou `local_model`; "Hardware" mostra
CPU/GPU/RAM/disco.

## Testes

```powershell
ctest --test-dir build --output-on-failure
```

Suítes: `str`, `config`, `command_line`, `catalog`, `recommender`,
`hardware`, `server_process`, `health`, `supervisor`, `tray`, `hf`,
`dialogs`.

## Estrutura

```
src/           app, hardware, catalog, hf, server, tray, util
tests/         doctest + CTest
third_party/   nlohmann/json.hpp, doctest/doctest.h (vendored)
data/          models_catalog.json (modelos recomendados)
docs/          arquitetura, APIs, curso didático
scripts/       build.ps1 (build+test), package_portable.ps1 (build+zip)
.opencode/     agentes, comandos e skill do projeto
```

## Configuração

`config.json` ao lado do executável (opcional — padrões entre parênteses):

`llama_exe` é resolvido **relativo à raiz portátil** (o `llama.exe` fica ao
lado do `llama_serve.exe`); use um caminho absoluto se o binário estiver em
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

Na bandeja, `Modelos` → `Modelos locais em models/` lista os `.gguf` da pasta
com nome e tamanho; `Selecionar` grava `local_model` e limpa `default_repo`.
Selecionar um repo recomendado/baixado faz o contrário. Nomes com acento e
`.GGUF` maiúsculo são aceitos.

## Documentação

- `docs/architecture.md` — módulos e fluxo
- `docs/build.md` — toolchain, alvos e pacote portátil
- `docs/testing.md` — suítes CTest e convenções
- `docs/api/llama-server.md` — endpoints usados do `llama serve`
- `docs/api/huggingface.md` — API usada para busca/download
- `docs/curso/` — material didático (C++, Win32, WinHTTP, CMake, empacotamento)
- `AGENTS.md` — convenções para agentes de código
