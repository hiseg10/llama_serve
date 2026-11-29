# API do Hugging Face (busca e download de GGUF)

Base: `https://huggingface.co` — implementação em `src/hf/` (Fase 5 ✅),
transporte WinHTTP (`hf/http_client.cpp`).

## Busca de modelos GGUF

```
GET /api/models?search=<query>&filter=gguf&sort=downloads&direction=-1&limit=20
```

Resposta (array; só os campos usados):

```json
[
  {
    "id": "unsloth/Qwen3.5-2B-GGUF",
    "downloads": 40000,
    "likes": 350,
    "lastModified": "2025-11-01T00:00:00.000Z"
  }
]
```

Mapeado para `hf::RemoteModel` (`src/hf/api.hpp`).

## Listar arquivos do repositório

```
GET /api/models/<org>/<repo>/tree/main
```

Retorna array com `path`, `size`, `lfs.size`. Filtrar `path` terminado em
`.gguf` para escolher a quantização (ex.: `Q4_K_M.gguf`, `Q8_0.gguf`).

## Download do arquivo

```
GET /<org>/<repo>/resolve/main/<arquivo.gguf>
```

- Redirects para CDN (S3) — WinHTTP segue 302 com
  `WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP` (sem downgrade).
- **Download em `.part`**: gravar em `<dest>.part`, renomear no fim com
  `MoveFileExW(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)` — o
  destino anterior só é substituído se o rename tiver sucesso.
- **Resume**: salvar `ETag`/`Last-Modified` em `<dest>.part.meta`; enviar
  `If-Range` + `Range: bytes=<tamanho_atual>-` e aceitar somente 206 com
  `Content-Range: bytes <off>-<end>/<total>` coerente. Se o servidor responder
  200 (ou o validador mudou), o `.part` é descartado e o download recomeça.

## Limites

- Sem token: limites de taxa do HF anônimo; para download maior/baixa
  taxa, aceitar `HF_TOKEN` no `config.json` (futuro).
- Largura de banda: `Downloader::Fetch` reporta progresso cumulativo
  (`done/total` via `Content-Length`, ou `total=0` se ausente) para o diálogo
  de modelos; o `.part` é preservado em cancelamento.
- `CancelFn` (`std::function<bool()>`) aborta `Get`, `Download`,
  `SearchGguf`, `ListGgufFiles` e `Fetch` entre leituras; timeout de streaming
  é 3 s (5 s para JSON), limitando o `join()` ao fechar o diálogo.
- `HttpClient::Get` devolve o status HTTP mesmo em 4xx/5xx; `nullopt` é
  reservado para erro de transporte/timeout.
