# 01 — Arquitetura de um projeto C++ portátil

**Objetivo:** entender como um projeto C++ real se organiza em módulos,
bibliotecas estáticas e fronteiras de responsabilidade.

## Conceito

Um projeto portátil não instala nada: o executável e todos os recursos
ficam no mesmo diretório. Isso impõe decisões de arquitetura:

- **biblioteca estática + thin executable**: `llama_serve_core` guarda a
  lógica; `llama_serve.exe` é só `main()` — permite testar a lógica sem
  UI (ver `CMakeLists.txt`, alvos `llama_serve_core` e `llama_serve`).
- **módulos por responsabilidade**: `util` não conhece `hf`, `tray` não
  conhece `catalog` — dependências apontam para "baixo".
- **fronteiras de idioma**: UTF-8 dentro do programa, UTF-16 só na
  chamada Win32 (`src/util/str.cpp`).

## Código real

```cpp
// src/main.cpp — toda a aplicação cabe em uma linha:
llama_serve::App app;
return app.Run();

// src/app/app.cpp — o App compõe os módulos:
const auto config = Config::Load(exe_dir / "config.json");
const auto hw = DetectHardware();
```

## Armadilha

Copiar tudo em `main.cpp`. Aos 300 linhas, os testes deixam de ser
possíveis — porque `main` exige rodar o programa inteiro.

## Exercício

Desenhe (papel ou mermaid) as dependências entre `src/app`, `src/server`,
`src/tray` e `src/hf`. Qual módulo é "folha" (não inclui nenhum outro)?

<details><summary>Gabarito</summary>

`util` é folha; depois `hardware` e `catalog` (só incluem `util`/si). `app`
é raiz: inclui todos. `tray` depende de `app`/`server` para disparar
ações, nunca o contrário.

</details>
