# Builds, stages and zips the portable llama_serve package.
[CmdletBinding()]
param(
  [switch]$SkipBuild,
  [switch]$SkipLlama,
  [string]$LlamaExe,
  [string]$OutputRoot
)

$ErrorActionPreference = "Stop"

$root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
if (-not $OutputRoot) { $OutputRoot = Join-Path $root "dist" }

$cmakeLists = Get-Content -LiteralPath (Join-Path $root "CMakeLists.txt") -Raw
if ($cmakeLists -match 'project\(llama_serve VERSION ([0-9.]+)') {
  $version = $Matches[1]
} else {
  $version = "1.0.0"
}

$staging = Join-Path $OutputRoot "llama_serve-$version-portable"
$zip = "$staging.zip"
$sourceExe = Join-Path $root "build\llama_serve.exe"
$sourceConfig = Join-Path $root "config.json"

function Write-Utf8NoBom {
  param([string]$Path, [string]$Text)
  $encoding = New-Object System.Text.UTF8Encoding($false)
  [System.IO.File]::WriteAllText($Path, $Text, $encoding)
}

function Copy-FileChecked {
  param([string]$From, [string]$To)
  if (-not (Test-Path -LiteralPath $From -PathType Leaf)) {
    throw "required file not found: $From"
  }
  $parent = Split-Path -Parent $To
  if (-not (Test-Path -LiteralPath $parent)) {
    New-Item -ItemType Directory -Path $parent -Force | Out-Null
  }
  Copy-Item -LiteralPath $From -Destination $To -Force
}

function Copy-TreeChecked {
  param([string]$From, [string]$To)
  if (-not (Test-Path -LiteralPath $From -PathType Container)) {
    throw "required directory not found: $From"
  }
  Copy-Item -LiteralPath $From -Destination $To -Recurse -Force
}

if (-not $SkipBuild) {
  Write-Host "==> build+test" -ForegroundColor Cyan
  & (Join-Path $PSScriptRoot "build.ps1")
}
if (-not (Test-Path -LiteralPath $sourceExe -PathType Leaf)) {
  throw "build/llama_serve.exe not found; run without -SkipBuild"
}

$defaults = [ordered]@{
  host         = "127.0.0.1"
  port         = 8009
  llama_exe    = "llama.exe"
  default_repo = "unsloth/Qwen3.5-2B-GGUF:Q8_0"
  local_model  = ""
  models_dir   = "models"
  context_size = 4096
  jinja        = $true
  gpu_layers   = -1
}
$config = [ordered]@{}
foreach ($key in $defaults.Keys) { $config[$key] = $defaults[$key] }

if (Test-Path -LiteralPath $sourceConfig -PathType Leaf) {
  try {
    $fromFile = Get-Content -LiteralPath $sourceConfig -Raw -Encoding UTF8 |
                ConvertFrom-Json
  } catch {
    throw "cannot parse config.json: $($_.Exception.Message)"
  }
  foreach ($prop in $fromFile.PSObject.Properties) {
    if ($config.Contains($prop.Name)) { $config[$prop.Name] = $prop.Value }
  }
}

$llamaSource = $LlamaExe
if (-not $llamaSource -and -not $SkipLlama) {
  $candidate = [string]$config["llama_exe"]
  if (-not [System.IO.Path]::IsPathRooted($candidate)) {
    $candidate = Join-Path $root $candidate
  }
  if (Test-Path -LiteralPath $candidate -PathType Leaf) {
    $llamaSource = $candidate
  }
}
if (-not $llamaSource -and -not $SkipLlama) {
  $winget = Join-Path $env:LOCALAPPDATA `
    "Microsoft\WinGet\Packages\ggml.llamacpp_Microsoft.Winget.Source_8wekyb3d8bbwe\llama.exe"
  if (Test-Path -LiteralPath $winget -PathType Leaf) { $llamaSource = $winget }
}
if (-not $llamaSource -and -not $SkipLlama) {
  $fromPath = Get-Command llama.exe -ErrorAction SilentlyContinue
  if ($fromPath) { $llamaSource = $fromPath.Source }
}
if ($llamaSource) {
  if (-not [System.IO.Path]::IsPathRooted($llamaSource)) {
    $llamaSource = Join-Path $root $llamaSource
  }
  if (-not (Test-Path -LiteralPath $llamaSource -PathType Leaf)) {
    throw "llama.exe not found: $llamaSource"
  }
  $llamaSource = (Resolve-Path -LiteralPath $llamaSource).Path
  $config["llama_exe"] = "llama/llama.exe"
} else {
  $config["llama_exe"] = "llama.exe"
  Write-Warning "llama.exe nao incluido: coloque llama.exe e as DLLs em llama/ no pacote."
}
$config["models_dir"] = "models"

Write-Host "==> staging $staging" -ForegroundColor Cyan
if (-not (Test-Path -LiteralPath $OutputRoot)) {
  New-Item -ItemType Directory -Path $OutputRoot -Force | Out-Null
}
if (Test-Path -LiteralPath $staging) {
  Remove-Item -LiteralPath $staging -Recurse -Force
}
New-Item -ItemType Directory -Path $staging -Force | Out-Null

Copy-FileChecked $sourceExe (Join-Path $staging "llama_serve.exe")
Copy-TreeChecked (Join-Path $root "data") (Join-Path $staging "data")
Copy-TreeChecked (Join-Path $root "docs") (Join-Path $staging "docs")
Copy-FileChecked (Join-Path $root "README.md") (Join-Path $staging "README.md")

$modelsDir = Join-Path $staging "models"
New-Item -ItemType Directory -Path $modelsDir -Force | Out-Null
Write-Utf8NoBom (Join-Path $modelsDir "LEIA-ME.txt") (
  "Coloque aqui os arquivos .gguf.`n" +
  "Ou use o menu Modelos no llama_serve.exe para baixar do Hugging Face.`n"
)

if ($llamaSource) {
  $llamaDir = Split-Path -Parent $llamaSource
  $llamaOut = Join-Path $staging "llama"
  New-Item -ItemType Directory -Path $llamaOut -Force | Out-Null
  Copy-FileChecked $llamaSource (Join-Path $llamaOut "llama.exe")
  foreach ($dll in Get-ChildItem -LiteralPath $llamaDir -File -Filter "*.dll") {
    Copy-FileChecked $dll.FullName (Join-Path $llamaOut $dll.Name)
  }
}

Write-Utf8NoBom (Join-Path $staging "config.json") (
  ($config | ConvertTo-Json -Depth 4) + "`n"
)

Write-Utf8NoBom (Join-Path $staging "THIRD_PARTY_NOTICES.txt") (
  "llama_serve $version`n`n" +
  "Componentes vendored no repositorio (nao necessarios em runtime):`n" +
  "- third_party/nlohmann/json.hpp 3.11.3 - MIT (SPDX no cabecalho)`n" +
  "- third_party/doctest/doctest.h - MIT (copyright no cabecalho)`n`n" +
  "llama.exe e as DLLs ggml/llama sao distribuidos conforme os termos`n" +
  "do pacote llama.cpp instalado (WinGet).`n"
)

Write-Host "==> checksums" -ForegroundColor Cyan
$sumPath = Join-Path $staging "SHA256SUMS.txt"
$sums = Get-ChildItem -LiteralPath $staging -Recurse -File |
  Where-Object { $_.FullName -ne $sumPath } |
  Sort-Object FullName |
  ForEach-Object {
    $relative = $_.FullName.Substring($staging.Length + 1).Replace('\', '/')
    $hash = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
    "$hash  $relative"
  }
Write-Utf8NoBom $sumPath (($sums -join "`n") + "`n")

if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
Write-Host "==> zip $zip" -ForegroundColor Cyan
Compress-Archive -Path (Join-Path $staging '*') -DestinationPath $zip `
  -CompressionLevel Optimal -Force

$zipHash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
Write-Host "==> done" -ForegroundColor Green
Write-Host "    zip: $zip"
Write-Host "    sha256: $zipHash"
Write-Host "    files: $($sums.Count)"
