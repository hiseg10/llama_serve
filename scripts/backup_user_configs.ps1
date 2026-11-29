# Exporta estado do usuario relevante para restaurar apos formatacao.
param(
  [string]$OutputDir
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($OutputDir)) {
  $OutputDir = Join-Path $root ("backup\user-config-" + (Get-Date -Format "yyyyMMdd-HHmmss"))
}
New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null

function Copy-IfExists([string]$src, [string]$dstRel) {
  if (Test-Path -LiteralPath $src) {
    $dst = Join-Path $OutputDir $dstRel
    New-Item -ItemType Directory -Path (Split-Path -Parent $dst) -Force | Out-Null
    Copy-Item -LiteralPath $src -Destination $dst -Force -Recurse
    Write-Host "[OK] $src"
  } else {
    Write-Host "[SKIP] $src"
  }
}

Write-Host "==> Exportando configs para $OutputDir" -ForegroundColor Cyan
Copy-IfExists (Join-Path $env:USERPROFILE ".continue\config.yaml") "continue\config.yaml"
Copy-IfExists (Join-Path $env:USERPROFILE ".config\mimocode\mimocode.jsonc") "mimocode\mimocode.jsonc"
Copy-IfExists (Join-Path $env:USERPROFILE ".local\share\mimocode\auth.json") "mimocode\auth.json"
Copy-IfExists (Join-Path $env:APPDATA "Code\User\settings.json") "vscode\settings.json"
Copy-IfExists (Join-Path $env:APPDATA "Code\User\keybindings.json") "vscode\keybindings.json"
Copy-IfExists (Join-Path $root "build\config.json") "llama_serve\build-config.json"
Copy-IfExists (Join-Path $root "dist\llama_serve-1.0.0-portable\config.json") "llama_serve\dist-config.json"

$manifest = [ordered]@{
  created_at = (Get-Date).ToString("o")
  machine = $env:COMPUTERNAME
  user = $env:USERNAME
  notes = @(
    "Nao inclui modelos GGUF grandes; faca backup separado da pasta models/.",
    "Nao inclui segredos alem dos ja presentes nos arquivos copiados; revise auth.json antes de compartilhar."
  )
}
$manifest | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $OutputDir "manifest.json") -Encoding UTF8
Write-Host "[OK] manifest.json" -ForegroundColor Green
Write-Host "Backup concluido: $OutputDir" -ForegroundColor Green
