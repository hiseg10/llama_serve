# Configures, builds and tests llama_serve using the VS2019 BuildTools
# toolchain (vcvars64 + bundled CMake + Ninja). No external install needed.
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

Write-Host "==> configure" -ForegroundColor Cyan
Invoke-InVsEnv "$cmakeQ --preset win-msvc"

Write-Host "==> build" -ForegroundColor Cyan
Invoke-InVsEnv "$cmakeQ --build `"$buildDir`""

Write-Host "==> test" -ForegroundColor Cyan
$ctest = Join-Path (Split-Path -Parent $cmake) "ctest.exe"
Invoke-InVsEnv "`"$ctest`" --test-dir `"$buildDir`" --output-on-failure"

Write-Host "==> done" -ForegroundColor Green
