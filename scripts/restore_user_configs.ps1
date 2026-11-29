param(
  [Parameter(Mandatory=$true)]
  [string]$BackupDir
)

$ErrorActionPreference = "Stop"
if (-not (Test-Path -LiteralPath $BackupDir)) { throw "BackupDir nao encontrado: $BackupDir" }

function Restore-File([string]$srcRel, [string]$dst) {
  $src = Join-Path $BackupDir $srcRel
  if (Test-Path -LiteralPath $src) {
    New-Item -ItemType Directory -Path (Split-Path -Parent $dst) -Force | Out-Null
    Copy-Item -LiteralPath $src -Destination $dst -Force
    Write-Host "[OK] $dst" -ForegroundColor Green
  } else {
    Write-Host "[SKIP] $srcRel" -ForegroundColor Yellow
  }
}

Write-Host "==> Restaurando de $BackupDir" -ForegroundColor Cyan
Restore-File "continue\config.yaml" (Join-Path $env:USERPROFILE ".continue\config.yaml")
Restore-File "mimocode\mimocode.jsonc" (Join-Path $env:USERPROFILE ".config\mimocode\mimocode.jsonc")
Restore-File "mimocode\auth.json" (Join-Path $env:USERPROFILE ".local\share\mimocode\auth.json")
Restore-File "vscode\settings.json" (Join-Path $env:APPDATA "Code\User\settings.json")
Restore-File "vscode\keybindings.json" (Join-Path $env:APPDATA "Code\User\keybindings.json")
Write-Host "Concluido. Revise segredos e caminhos de maquina antes de usar." -ForegroundColor Cyan
