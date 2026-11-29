---
description: Rode apenas a suíte de testes doctest/CTest do llama_serve.
agent: build
---

Rode os testes do projeto sem rebuild completo:

```
powershell -NoProfile -Command "& 'C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe' --test-dir build --output-on-failure"
```

Se `build/` não existir ou estiver desatualizado, use antes
`scripts\build.ps1`. Reporte suítes que falharam com a saída relevante.

$ARGUMENTS
