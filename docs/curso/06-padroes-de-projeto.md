# 06 — Padrões de projeto usados aqui

**Objetivo:** reconhecer os padrões aplicados no llama_serve e quando
usá-los.

## RAII (Resource Acquisition Is Initialization)

Todo recurso é liberado no destrutor. No projeto: `win32::Handle`
(`src/util/win32.hpp`) envolve `HANDLE` — `Reset()` fecha, movimentação
não duplica:

```cpp
win32::Handle process_;
process_.Reset();        // fecha no fim do escopo, sempre
HANDLE* raw = process_.Put();  // recebe e já fecha o anterior
```

**Armadilha:** `CreateProcessW` retorna handle "sujo" em falha parcial —
sempre passar por RAII.

## Pimpl (pointer to implementation)

`Supervisor` esconde `ServerProcess` no `.hpp` de forma opaca: mudar a
implementação (job object, pipes de log) não recompila quem inclui o
cabeçalho. Usado onde a API Win32 vaza para o header.

## Strategy / composição

`Recommender` recebe `HardwareProfile` como **parâmetro**, não detecta
por si — torna a lógica testável (`tests/test_recommender.cpp` cria um
hardware falso de 12 GiB, sem tocar na máquina).

## State machine

`ServerState { Stopped, Starting, Running, Error }` em `Supervisor`
(`src/server/supervisor.hpp`) — a bandeja só desenha a partir do estado,
nunca do histórico.

## Observer (eventos Win32)

`MessageWindow::OnCommand` é um callback registrado pelo `App`: a janela
não conhece a aplicação, só devolve `unsigned id` — desacopla UI de
regra de negócio.

## Anti-padrões evitados

| Anti-padrão | Alternativa usada |
|---|---|
| Globais de estado | `App` compositor; estado no `Supervisor` |
| `CloseHandle` manual espalhado | `win32::Handle` |
| JSON com `at()` frágil | `value()` com default |
| Teste monolítico | suítes por módulo via `-tc=` |

## Exercício

Identifique em `src/app/config.cpp` qual padrão se aplica a
`Config::Load` (leitura opcional com default) e proponha um teste que
garanta comportamento com arquivo corrompido.

<details><summary>Gabarito</summary>

Defensive defaulting (mesmo do `j.value`): `Load` em arquivo inválido
retorna `Config{}` em vez de lançar — teste escreve "not-json" no
temp file e espera `port == 8009`.

</details>
