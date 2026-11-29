# Configures, builds and tests llama_serve using the VS2019 BuildTools
# toolchain (vcvars64 + bundled CMake + Ninja). No external install needed.
param(
  [ValidateSet("Release", "Debug", "RelWithDebInfo")]
  [string]$BuildType = "Release",
  [switch]$SkipTests
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$vs = "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools"
$vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars64.bat"
$cmake = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
$buildDir = Join-Path $root "build"

if (-not (Test-Path $vcvars)) { throw "vcvars64.bat not found: $vcvars" }
if (-not (Test-Path $cmake)) { throw "cmake not found: $cmake" }

function Invoke-InVsEnv {
  param([string]$CommandLine)
  $full = "`"$vcvars`" >nul 2>&1 && $CommandLine"
  cmd /c $full
  if ($LASTEXITCODE -ne 0) {
    throw "command failed ($LASTEXITCODE): $CommandLine"
  }
}

$cmakeQ = "`"$cmake`""

Write-Host "==> configure ($BuildType)" -ForegroundColor Cyan
Invoke-InVsEnv "$cmakeQ -S `"$root`" -B `"$buildDir`" -G Ninja -DCMAKE_BUILD_TYPE=$BuildType"

Write-Host "==> build ($BuildType)" -ForegroundColor Cyan
Invoke-InVsEnv "$cmakeQ --build `"$buildDir`""

if (-not $SkipTests) {
  Write-Host "==> test" -ForegroundColor Cyan
  $ctest = Join-Path (Split-Path -Parent $cmake) "ctest.exe"
  Invoke-InVsEnv "`"$ctest`" --test-dir `"$buildDir`" --output-on-failure"
} else {
  Write-Host "==> test (skipped)" -ForegroundColor Yellow
}

Write-Host "==> stage runtime files" -ForegroundColor Cyan
$dataDst = Join-Path $buildDir "data"
New-Item -ItemType Directory -Path $dataDst -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $root "data\models_catalog.json") -Destination (Join-Path $dataDst "models_catalog.json") -Force
$modelsDst = Join-Path $buildDir "models"
if (-not (Test-Path -LiteralPath $modelsDst)) {
  New-Item -ItemType Directory -Path $modelsDst -Force | Out-Null
}
$configDst = Join-Path $buildDir "config.json"
if (-not (Test-Path -LiteralPath $configDst)) {
  @"
{
  "context_size": 4096,
  "default_repo": "unsloth/Qwen3.5-2B-GGUF:Q8_0",
  "gpu_layers": -1,
  "host": "127.0.0.1",
  "jinja": true,
  "llama_exe": "llama/llama.exe",
  "local_model": "",
  "models_dir": "models",
  "port": 8009
}
"@ | Set-Content -LiteralPath $configDst -Encoding UTF8
}
$llamaDst = Join-Path $buildDir "llama\llama.exe"
if (-not (Test-Path -LiteralPath $llamaDst)) {
  $searchDirs = @((Join-Path $root "dist"), $root)
  $candidates = foreach ($dir in $searchDirs) {
    if (Test-Path -LiteralPath $dir) {
      Get-ChildItem -LiteralPath $dir -Filter "llama.exe" -Recurse -ErrorAction SilentlyContinue
    }
  }
  $llamaSrc = $candidates | Where-Object {
    $_.FullName -match '\\llama\\llama\.exe$' -and $_.FullName -notmatch '\\build\\'
  } | Select-Object -First 1
  if ($llamaSrc) {
    $srcDir = Split-Path -Parent $llamaSrc.FullName
    $dstDir = Join-Path $buildDir "llama"
    New-Item -ItemType Directory -Path $dstDir -Force | Out-Null
    Copy-Item -Path (Join-Path $srcDir "*") -Destination $dstDir -Recurse -Force
    Write-Host "    staged llama runtime from $srcDir"
  } else {
    Write-Warning "llama.exe nao encontrado; copie o runtime do llama.cpp para build\llama ou gere o pacote portatil."
  }
}

Write-Host "==> done" -ForegroundColor Green
