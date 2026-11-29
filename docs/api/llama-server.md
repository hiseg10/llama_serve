# API do llama-server (o que usamos)

Runtime de referência: llama.cpp **build 10222**/10223, binário `llama.exe`
(winget), backend Vulkan + CPU.

## Iniciar

```
llama serve -hf unsloth/Qwen3.5-2B-GGUF:Q8_0 --host 127.0.0.1 --port 8009 --ctx-size 4096 --jinja
```

A montagem da linha de comando é feita por `src/server/command_line.cpp`
(`BuildArgs`/`BuildCommandLine`) — coberta por `tests/test_command_line.cpp`.

Flags relevantes:

| Flag | Uso no projeto |
|---|---|
| `-hf org/repo:QUANT` | baixa/usa modelo do HF (`default_repo`, tem prioridade) |
| `-m arquivo.gguf` | modelo local (`local_model` ou maior `models/*.gguf`) |
| `--host` / `--port` | vem do `config.json` |
| `--ctx-size` | `context_size` do config |
| `--jinja` | chat template (ligado por padrão) |
| `-ngl N` | camadas na GPU (`gpu_layers`; `-1` omite) |

## Endpoints consumidos

### `GET /health` — Fase 3 (supervisor) ✅

- Poll a cada 1 s para mudar o estado
  (`Stopped/Starting/Running/Error` → `parado/iniciando/rodando/erro`).
- Qualquer 2xx conta como "pronto"; 503 = modelo ainda carregando.
- Timeout de 500 ms, `WINHTTP_ACCESS_TYPE_NO_PROXY` (o endpoint é IP local).
- Implementado em `src/server/health.cpp` (`health::Probe`); a máquina de
  estados fica em `Supervisor::PollHealth` (`src/server/supervisor.cpp`).
- Driver de hoje: `llama_serve.exe --serve` (console, Ctrl+C para parar).

### `GET /v1/models` — Fase 6 (opcional)

Lista o modelo carregado (mostrar no painel).

### `POST /v1/chat/completions` — não usado hoje

O booster só supervisiona; a UI de chat fica para depois.

## Observações

- O servidor aceita conexões apenas em `--host` (default `127.0.0.1`).
- Porta ocupada → erro de startup; o supervisor deve reportar `last_error_`
  e oferecer "tentar outra porta".
- `start_llama.vbs`/`stop_llama.vbs` são o modo legado (Fase 4 substitui).
