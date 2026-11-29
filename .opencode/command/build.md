---
description: Configura, compila e roda os testes do llama_serve com a toolchain do VS2019 BuildTools.
agent: build
---

Execute o build completo do projeto llama_serve:

```
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build.ps1
```

O script faz configure (CMake preset `win-msvc`), build e `ctest`.
Se houver erro de compilação ou teste, corrija o código-fonte e repita até
100% dos testes passarem. Responda com um resumo: nº de alvos, nº de
testes passando e avisos relevantes.

$ARGUMENTS
