# 04 — JSON com nlohmann (vendored)

**Objetivo:** ler/escrever `config.json` e a API do HF sem gerenciador de
pacotes.

## Conceito

Biblioteca **header-only**: basta o arquivo `third_party/nlohmann/json.hpp`
no include path (já está no CMake). Dois usos no projeto:

1. **configuração** (`src/app/config.cpp`): `Config::FromJson`/`ToJson`
   com `j.value("chave", padrao)` — chaves ausentes não lançam.
2. **API HF** (Fase 5): parse de resposta e `dump()` para requisições.

```cpp
Config Config::FromJson(const nlohmann::json& j) {
  Config c;
  c.host = j.value("host", c.host);   // default defensivo
  c.port = j.value("port", c.port);
  return c;
}
```

## Por que vendored?

- Build determinístico: sem rede, sem vcpkg, sem "no meu PC funcionou".
- Licença MIT — compatível com o resto do projeto.
- Regra do AGENTS.md: dependência nova só com aprovação.

## Armadilha

- `j.at("chave")` lança exceção se faltar — use `value()` com default.
- `j["arr"]` em objeto const inexistente é indefinido; use `contains()`.
- Escrever arquivo sem verificar `if (!out)` → falha silenciosa
  (o `Config::Save` joga `std::runtime_error`, verifique em quem chama).

## Exercício

Adicione `"hf_token": ""` ao `Config` (campo, default, roundtrip) e um
caso em `tests/test_config.cpp`.

<details><summary>Gabarito</summary>

Campo `std::string hf_token;`, `c.hf_token = j.value("hf_token", c.hf_token);`
e entrada no `ToJson()`. Teste: setar, `ToJson`→`FromJson`, `REQUIRE` igual.

</details>
