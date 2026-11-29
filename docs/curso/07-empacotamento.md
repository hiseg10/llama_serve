# 07 — Empacotamento portátil (Fase 7)

**Objetivo:** transformar o build em um zip que abre em outra máquina Windows,
sem instalador, registry ou PATH.

## Conceito

O `scripts/package_portable.ps1` usa a estratégia **staging → checksum → zip**:

1. Roda `scripts/build.ps1` (configure/build/CTest) — use `-SkipBuild` só
   para reempacotar algo já validado.
2. Cria `dist/llama_serve-<versão>-portable/` com:
   - `llama_serve.exe` (alvo do CMake);
   - `llama/llama.exe` + todas as DLLs irmãs (`ggml-vulkan.dll`,
     `llama-common.dll`, `libomp140.x86_64.dll`, …);
   - `config.json`, `data/models_catalog.json`, `docs/`, `README.md`,
     `models/LEIA-ME.txt`, `THIRD_PARTY_NOTICES.txt`;
   - `SHA256SUMS.txt` com o hash de cada arquivo.
3. Comprime o staging com `Compress-Archive` em
   `dist/llama_serve-<versão>-portable.zip`.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\package_portable.ps1
```

Saída esperada: `100% tests passed, 0 tests failed out of 12`, contagem de
arquivos e o SHA256 do zip.

## Por que copiar as DLLs?

`llama.exe` do pacote WinGet tem ~84 KiB: ele é apenas o front-end. O trabalho
está em `llama.dll`, `ggml.dll`, `ggml-cpu-*.dll`, `ggml-vulkan.dll` etc.,
todos na mesma pasta. Copiar só o `.exe` gera um pacote que "não abre" em
outra máquina.

O `config.json` gerado aponta para `llama/llama.exe` (relativo à raiz
portátil) e `models_dir = "models"`. O `Supervisor` resolve tudo com
`fs::ExeDir()`, então o zip pode ser extraído em qualquer unidade — inclusive
com acentos no caminho.

```powershell
# Teste rápido após extrair em outro diretório:
llama_serve.exe --status
cd llama; .\llama.exe --version; cd ..
```

## Armadilha

- `Compress-Archive` com `-Path <pasta>` pode incluir a própria pasta; use
  `<pasta>\*` para o zip conter os arquivos na raiz.
- `Set-Content -Encoding UTF8` no PowerShell 5.1 escreve BOM. O script usa
  `[IO.File]::WriteAllText` com `UTF8Encoding($false)` para o `config.json`.
- `models/` não pode ser uma junção para o cache do HF: o pacote cria uma
  pasta vazia com `LEIA-ME.txt`; os modelos entram por download na UI.
- `-SkipLlama` é só para quem vai inserir o binário depois; avisa no console.

## Exercício

Altere o script para aceitar `-Version` e usar esse valor no nome do zip,
mantendo a leitura de `CMakeLists.txt` como fallback.

<details><summary>Gabarito</summary>

Adicione `[string]$Version` ao `param`, e no corpo:

```powershell
if (-not $Version -and $cmakeLists -match 'project\(llama_serve VERSION ([0-9.]+)') {
  $Version = $Matches[1]
}
if (-not $Version) { $Version = "1.0.0" }
```

Substitua `$version` por `$Version` em `$staging`/`$zip` e no aviso de
componentes. Rode `package_portable.ps1 -Version 1.0.1 -SkipBuild`.

</details>
