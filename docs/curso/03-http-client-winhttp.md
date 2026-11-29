# 03 — Cliente HTTP com WinHTTP

**Objetivo:** fazer GET e download streaming sem libcurl (Fase 5 ✅).

## Conceito

WinHTTP é a API nativa de HTTP do Windows. Fluxo de um GET:

```
WinHttpOpen → WinHttpCrackUrl (string → INTERNET_PORT/host/path)
→ WinHttpConnect → WinHttpOpenRequest (VERB)
→ WinHttpSendRequest → WinHttpReceiveResponse
→ WinHttpReadData (loop) → fechar handles
```

No llama_serve, `hf::HttpClient` (`src/hf/http_client.cpp`) expõe duas
operações: `Get` (JSON da API) e `Download` (streaming para arquivo).

## Download com `.part` + resume

```cpp
// 1. abre <dest>.part em append; validador vem de <dest>.part.meta (ETag)
// 2. se existe N bytes: "If-Range: <etag>" + "Range: bytes=N-"
// 3. só aceita 206 com Content-Range coerente; 200 descarta o .part
// 4. loop WinHttpReadData → ofstream; reporta (done, total) cumulativo
// 5. MoveFileExW(.part → dest, MOVEFILE_REPLACE_EXISTING) no fim
```

## Código real

```cpp
// src/hf/http_client.hpp (Fase 5)
std::optional<HttpResponse> Get(std::string_view url);  // nullopt só transporte
bool Download(std::string_view url, const std::filesystem::path& dest, ...);
bool DownloadRange(std::string_view url, const std::filesystem::path& dest,
                   std::uint64_t offset, std::string_view validator, ...);
```

## Armadilha

- Não configurar timeout → UI trava em rede ruim.
- Esquecer que `WinHttpCrackUrl` devolve `INTERNET_PORT` em `nPort`
  (não `int` solto) e que a URL precisa ser `LPCWSTR` (converter com
  `str::Utf8ToWide`).
- Seguir 302 sem permitir downgrade HTTPS→HTTP:
  `WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP`.
- `Content-Length` ausente (chunked) significa total desconhecido: não use
  `done > total` como erro.

## Exercício (resolvido)

`HttpClient::Get` para `SearchGguf` usa
`hf::BuildSearchUrl("q", 20)` e `nlohmann::json::parse`.

<details><summary>Gabarito</summary>

Passos: `CrackUrl` na URL UTF-8→wide; `OpenRequest(L"GET")`; ler tudo com
`WinHttpReadData` num `std::string`; `nlohmann::json::parse` e
`j.size()`. Trate `ERROR_WINHTTP_TIMEOUT` retornando `std::nullopt`.

</details>
