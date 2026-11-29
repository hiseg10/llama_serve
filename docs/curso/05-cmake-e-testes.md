# 05 — CMake + CTest + doctest

**Objetivo:** configurar, compilar e testar sem IDE (Fase 1 do projeto).

## Conceito

- **CMake** gera o build (aqui: Ninja) — `CMakeLists.txt` declara alvos.
- **CTest** roda os testes registrados com `add_test`.
- **doctest** (header-only) fornece `TEST_CASE`/`REQUIRE`; um único
  executável `llama_serve_tests` contém todos.

```cmake
add_executable(llama_serve_tests doctest_main.cpp test_str.cpp ...)
target_link_libraries(llama_serve_tests PRIVATE llama_serve_core)
add_test(NAME str COMMAND llama_serve_tests "-tc=utf8*")
```

O filtro `-tc=` (test-case) é o truque: cada suíte do CTest roda **só**
os casos do seu módulo, então a falha aponta direto o culpado.

## Rodando nesta máquina

```powershell
scripts\build.ps1   # vcvars64 → cmake --preset → build → ctest
```

O CMake/Ninja são os embutidos no VS2019 BuildTools (não estão no PATH).

## Armadilha

- Rodar `cmake` sem `vcvars64` → "compiler not found".
- Teste dependente do cwd → use `LLAMA_SERVE_SOURCE_DIR` (macro do CMake)
  para achar `data/models_catalog.json`.
- Misturar testes de rede/`llama.exe` na suíte → quebra em outra máquina.

## Exercício

Adicione `tests/test_fs.cpp` testando `fs::EnsureDir` em
`temp_directory_path()`, registre a suíte `fs` no CTest e rode o build.

<details><summary>Gabarito</summary>

```cpp
TEST_CASE("ensure dir") {
  auto p = std::filesystem::temp_directory_path() / "ls_test_dir";
  REQUIRE(llama_serve::fs::EnsureDir(p));
  REQUIRE(std::filesystem::exists(p));
  std::filesystem::remove_all(p);
}
```
+ `test_fs.cpp` no `add_executable` + `add_test(NAME fs COMMAND llama_serve_tests "-tc=ensure dir")`.

> Cuidado: `-tc="utf8*"` (aspas **dentro** do filtro) faz o doctest não
> encontrar casos e o CTest reportar sucesso com 0 testes. Aspas envolvem o
> argumento inteiro, nunca o padrão.

</details>
