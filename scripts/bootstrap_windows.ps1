# Restores llama_serve environment after a Windows reinstall.
# Run from repo root: powershell -NoProfile -ExecutionPolicy Bypass -File scripts\bootstrap_windows.ps1
param(
  [switch]$SkipBuild,
  [switch]$SkipPackage,
  [switch]$SkipVSCode,
  [switch]$SkipAutostart,
  [switch]$SkipWinget,
  [string]$BuildType = "Release"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

function Step([string]$m) { Write-Host "`n==> $m" -ForegroundColor Cyan }
function Ok([string]$m) { Write-Host "[OK] $m" -ForegroundColor Green }
function Warn([string]$m) { Write-Host "[AVISO] $m" -ForegroundColor Yellow }

function Has-Cmd([string]$name) { return [bool](Get-Command $name -ErrorAction SilentlyContinue) }

Step "Verificando pre-requisitos"
$missing = @()
if (-not (Test-Path "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat")) { $missing += "VS2019 BuildTools (C++/CMake/Ninja)" }
if (-not (Has-Cmd git)) { $missing += "Git" }
if ($missing.Count -gt 0) {
  Warn "Faltando: $($missing -join ', ')"
  if (-not $SkipWinget -and (Has-Cmd winget)) {
    Write-Host "Instale manualmente/winget conforme necessario. Exemplos:" -ForegroundColor DarkGray
    Write-Host "  winget install --id Git.Git -e" -ForegroundColor DarkGray
    Write-Host "  winget install --id Microsoft.VisualStudio.2019.BuildTools -e" -ForegroundColor DarkGray
  }
  throw "Pre-requisitos ausentes. Instale-os e rode novamente."
}
Ok "Pre-requisitos basicos encontrados"

if (-not $SkipBuild) {
  Step "Build $BuildType"
  & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $root "scripts\build.ps1") -BuildType $BuildType
  if ($LASTEXITCODE -ne 0) { throw "build.ps1 falhou" }
  Ok "Build concluido"
}

if (-not $SkipPackage) {
  Step "Pacote portatil"
  & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $root "scripts\package_portable.ps1")
  if ($LASTEXITCODE -ne 0) { throw "package_portable.ps1 falhou" }
  Ok "Pacote portatil gerado"
}

if (-not $SkipVSCode) {
  Step "Configurando VS Code / Continue / Mimo"
  & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $root "scripts\setup_vscode.ps1")
  if ($LASTEXITCODE -ne 0) { Warn "setup_vscode.ps1 retornou erro; verifique logs acima." } else { Ok "VS Code configurado" }
}

if (-not $SkipAutostart) {
  Step "Agendamento no logon"
  & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $root "scripts\install_autostart.ps1") -Action Install
  if ($LASTEXITCODE -ne 0) { Warn "Falha ao agendar autostart." } else { Ok "Autostart agendado" }
}

Step "Resumo"
Write-Host "Repo: $root"
Write-Host "Build: $(Join-Path $root 'build\llama_serve.exe')"
Write-Host "Dist:  $(Join-Path $root 'dist')"
Write-Host "Config portable: dist\llama_serve-*-portable\config.json"
Write-Host "Modelos: coloque .gguf em models\ (ou subpastas)"
Ok "Bootstrap concluido"
