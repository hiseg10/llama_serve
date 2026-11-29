# Build

## Toolchain (nada a instalar)

| Ferramenta | Caminho |
|---|---|
| MSVC 14.29 (v16.11) | `C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\` |
| CMake 3.20 | `...\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe` |
| Ninja 1.10 | `...\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe` |

O `cmake`/`ninja` **não** estão no PATH — por isso `scripts/build.ps1`
invoca `vcvars64.bat` antes de cada comando.

## Comando único

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build.ps1
```

Fases: configure (preset `win-msvc`) → build → `ctest`.

## Manualmente

```powershell
cmd /c "`"C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat`" >nul && cmake --preset win-msvc"
cmd /c "vcvars64 && cmake --build build"
cmd /c "vcvars64 && ctest --test-dir build --output-on-failure"
```

## Alvos

- `llama_serve_core` — biblioteca estática com todos os módulos
- `llama_serve` — executável (`src/main.cpp`)
- `llama_serve_tests` — executável de testes (doctest)

## Definições

`UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN LLAMA_SERVE_VERSION`,
flags `/W4 /permissive- /utf-8 /EHsc`.

## Portabilidade

O `.exe` é portátil: nada de registro, tudo relativo ao diretório do
binário. O `package_portable.ps1` junta `llama.exe` + DLLs
(`ggml-vulkan.dll` etc.) + `config.json` + `models/` + `docs/`.

## Pacote portátil (Fase 7)

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\package_portable.ps1
```

O script roda o build/CTest, monta `dist/llama_serve-<versão>-portable/`,
gera `SHA256SUMS.txt` e produz `dist/llama_serve-<versão>-portable.zip`.
O `llama.exe` e as DLLs são descobertos em `config.json`, no diretório do
WinGet ou no PATH; `-LlamaExe` força outro caminho e `-SkipLlama` gera um
pacote incompleto (com aviso). `-SkipBuild` evita recompilar.

Checklist de validação após extrair o zip em outra pasta:

```powershell
llama_serve.exe --status
.\llama\llama.exe --version
Get-Content SHA256SUMS.txt   # hashes relativos à raiz extraída
```

Detalhes didáticos: `docs/curso/07-empacotamento.md`.
