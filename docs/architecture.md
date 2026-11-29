# Arquitetura — llama_serve

```mermaid
graph TD
    subgraph bandeja [Bandeja Win32 - Fase 4 ✅]
        T[TrayIcon Shell_NotifyIconW] --> W[MessageWindow - janela oculta]
        W --> MENU[Menu: iniciar / parar / status / modelos / hardware / sair]
        MENU --> APP
    end

    subgraph app [Núcleo]
        APP[App] --> CFG[Config config.json]
        APP --> SUP[Supervisor]
        APP --> CAT[Catalog + Recommender]
        APP --> HW[DetectHardware]
    end

    subgraph servidor [Supervisor]
        SUP --> PROC[ServerProcess - CreateProcessW + job object]
        SUP --> HEALTH[poll GET /health]
        PROC --> LLAMA[llama.exe serve]
    end

    subgraph redes [Hugging Face - Fase 5 ✅]
        HF[HttpClient WinHTTP] --> API[hf/api - busca gguf]
        HF --> DL[Downloader - .part + resume]
        DL --> MODELS[models/*.gguf]
    end

    APP --> HF
    CAT --> HW
    MENU --> DL
```

## Módulos

| Módulo | Arquivos | Responsabilidade | Fase |
|---|---|---|---|
| `util` | `str/log/fs/win32` | UTF-8↔UTF-16, log, paths, RAII de handles | 1 ✅ |
| `app` | `app/config` | composição, `config.json` portátil, modos bandeja/status/console | 1 ✅ / 4 ✅ |
| `hardware` | `hardware` | RAM (GlobalMemoryStatusEx), CPU (cpuid + cores reais), GPU (DXGI), disco | ✅ |
| `catalog` | `catalog/recommender` | catálogo local + score por RAM/rating | 1 ✅ |
| `server` | `command_line/process/health/supervisor` | monta CLI, cria processo, health | ✅ |
| `hf` | `http_client/api/downloader` | WinHTTP, busca, download `.part` com resume | 1 ✅ / 5 ✅ |
| `tray` | `tray/window/tray/commands/dialogs` | bandeja, message loop, menu, diálogos modais | 1 ✅ / 4 ✅ / 6 ✅ |

## Fluxo de execução (estado final)

1. `main` → `App::Run` carrega `config.json`; `--status` também detecta
   hardware para o relatório headless.
2. `MessageWindow::Create` cria janela oculta; `TrayIcon::Create` registra
   o ícone (`WM_APP + 1` callback) e um timer de 1 s para o health.
3. Menu "Iniciar" → `Supervisor::Start` monta a linha de comando
   (`server/command_line.cpp`) e cria `llama.exe` dentro de um **job object**
   (morrer junto com o app = sem órfãos).
4. `WM_TIMER` chama `Supervisor::PollHealth` (1 s) com `GET /health`; o ícone
   muda parado → iniciando → rodando → erro. Duplo clique abre o status.
5. Menu "Modelos" → diálogo recomenda via `Recommender` (RAM disponível com
   15% de folga), busca no HF via `hf::SearchGguf` em worker thread e baixa
   com `Downloader::Fetch` (`.part` + resume com `ETag`/`If-Range` e rename
    atômico), com progresso e cancelamento. O diálogo também lista `.gguf`
    locais em `models/` (nome, tamanho, `.GGUF` e UTF-8). "Selecionar" salva
    `default_repo` (HF) ou `local_model` (caminho relativo) em `config.json`
    e atualiza `Supervisor::SetConfig`; `Start()` valida o arquivo antes de
    montar `-m`, sem fallback silencioso. Menu "Hardware" mostra o perfil
    completo detectado.
6. Sair → `ServerProcess::Stop` (`TerminateJobObject`) → `NIM_DELETE`.

O modo console `llama_serve.exe --serve` continua disponível para depuração:
faz o mesmo ciclo com `Ctrl+C` chamando `Stop()`; `--status` imprime o
relatório headless. O `llama.exe` nasce dentro do job object
(`JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`), então sair do supervisor mata a
árvore inteira — os `.vbs` legados não são mais necessários.

## Pacote portátil (Fase 7)

`scripts/package_portable.ps1` roda `build.ps1`, monta
`dist/llama_serve-<versão>-portable/` com `llama_serve.exe`, `config.json`,
`data/`, `docs/`, `models/` e `llama/` (`llama.exe` + DLLs do llama.cpp) e
gera `SHA256SUMS.txt` + o zip final. O `llama_exe` do pacote é
`llama/llama.exe`, relativo à raiz extraída; `fs::ExeDir()` resolve todos os
caminhos, sem registro ou PATH. O script aceita `-SkipBuild`, `-SkipLlama` e
`-LlamaExe`.

## Decisões

- **Win32 nativo** (não WebView2): binário único, sem runtime extra.
- **WinHTTP** (não libcurl): já vem no Windows, sem vcpkg.
- **Job object** para o filho: saída do supervisor mata a árvore inteira.
- **Tudo relativo ao exe**: `config.json`, `models/`, logs na raiz portátil.
