param(
  [switch]$SkipExtensions,
  [switch]$SkipContinueConfig,
  [switch]$SkipMimoConfig,
  [switch]$ForceContinueConfig,
  [switch]$ForceMimoConfig
)

$ErrorActionPreference = "Stop"

function Write-Step([string]$msg) { Write-Host "==> $msg" -ForegroundColor Cyan }
function Write-Ok([string]$msg) { Write-Host "[OK] $msg" -ForegroundColor Green }
function Write-WarnMsg([string]$msg) { Write-Host "[AVISO] $msg" -ForegroundColor Yellow }

$extensions = @(
  "Continue.continue",
  "ms-vscode.cpptools",
  "ms-vscode.cmake-tools",
  "ms-vscode.powershell"
)

$codeCmd = Get-Command code -ErrorAction SilentlyContinue
if (-not $codeCmd) {
  $fallback = Join-Path $env:LOCALAPPDATA "Programs\Microsoft VS Code\bin\code.cmd"
  if (Test-Path -LiteralPath $fallback) { $codeCmd = Get-Command $fallback }
}

if (-not $SkipExtensions) {
  if (-not $codeCmd) {
    throw "VS Code CLI 'code' nao encontrado no PATH. Instale o VS Code ou marque 'Add to PATH'."
  }
  Write-Step "Instalando extensoes do VS Code"
  foreach ($ext in $extensions) {
    Write-Host "  - $ext"
    & $codeCmd.Source --install-extension $ext --force | Out-Host
    if ($LASTEXITCODE -ne 0) { throw "Falha ao instalar extensao: $ext" }
  }
  Write-Ok "Extensoes instaladas"
} else {
  Write-WarnMsg "Instalacao de extensoes ignorada (-SkipExtensions)"
}

if (-not $SkipContinueConfig) {
  Write-Step "Configurando Continue"
  $continueDir = Join-Path $env:USERPROFILE ".continue"
  $configPath = Join-Path $continueDir "config.yaml"
  New-Item -ItemType Directory -Path $continueDir -Force | Out-Null

  $llamaBlock = @"
  - name: llama_serve local (OpenAI compat)
    provider: openai
    model: Qwen/Qwen2.5-7B-Instruct-GGUF:Q4_K_M
    apiBase: http://127.0.0.1:8009/v1
    apiKey: "none"
    roles:
      - chat
      - edit
      - apply
      - autocomplete
"@

  if (Test-Path -LiteralPath $configPath) {
    $existing = Get-Content -LiteralPath $configPath -Raw
    if ($existing -match '127\.0\.0\.1:8009/v1' -and -not $ForceContinueConfig) {
      Write-Ok "Continue ja possui configuracao para 127.0.0.1:8009/v1; mantendo."
    } elseif ($ForceContinueConfig) {
      $backup = "$configPath.bak.$((Get-Date).ToString('yyyyMMdd-HHmmss'))"
      Copy-Item -LiteralPath $configPath -Destination $backup -Force
      Write-WarnMsg "Backup criado: $backup"
      if ($existing -notmatch 'llama_serve local \(OpenAI compat\)') {
        $new = $existing.TrimEnd() + "`r`n`r`n# llama_serve managed block`r`n" + $llamaBlock + "`r`n"
        Set-Content -LiteralPath $configPath -Value $new -Encoding UTF8
        Write-Ok "Bloco llama_serve adicionado ao config.yaml"
      } else {
        Write-WarnMsg "Bloco gerenciado ja existe; edite manualmente se necessario."
      }
    } else {
      Write-WarnMsg "config.yaml existente. Use -ForceContinueConfig para adicionar bloco gerenciado."
    }
  } else {
    $content = @"
name: Local Config
version: 1.0.0
schema: v1

models:
$llamaBlock
"@
    Set-Content -LiteralPath $configPath -Value $content -Encoding UTF8
    Write-Ok "Continue config criado: $configPath"
  }
}

if (-not $SkipMimoConfig) {
  Write-Step "Configurando Mimo Code (local)"
  $mimoCfgDir = Join-Path $env:USERPROFILE ".config\mimocode"
  $mimoCfgPath = Join-Path $mimoCfgDir "mimocode.jsonc"
  $mimoAuthDir = Join-Path $env:USERPROFILE ".local\share\mimocode"
  $mimoAuthPath = Join-Path $mimoAuthDir "auth.json"
  New-Item -ItemType Directory -Path $mimoCfgDir -Force | Out-Null
  New-Item -ItemType Directory -Path $mimoAuthDir -Force | Out-Null

  $managedProvider = [ordered]@{
    npm = "@ai-sdk/openai-compatible"
    name = "llama_serve local"
    options = [ordered]@{
      baseURL = "http://127.0.0.1:8009/v1"
      apiKey = "none"
    }
    models = [ordered]@{
      "Qwen/Qwen2.5-7B-Instruct-GGUF:Q4_K_M" = [ordered]@{ name = "Qwen2.5 7B (local)" }
    }
  }

  if (Test-Path -LiteralPath $mimoCfgPath) {
    $cfgRaw = Get-Content -LiteralPath $mimoCfgPath -Raw
    try { $cfg = $cfgRaw | ConvertFrom-Json -AsHashtable } catch { $cfg = $null }
    if ($null -eq $cfg) {
      Write-WarnMsg "mimocode.jsonc nao parseavel; nao modificado. Backup manual recomendado."
    } elseif ($cfg.provider -and $cfg.provider.ContainsKey('llama_serve') -and -not $ForceMimoConfig) {
      Write-Ok "mimocode.jsonc ja tem provider llama_serve; mantendo."
    } else {
      $backup = "$mimoCfgPath.bak.$((Get-Date).ToString('yyyyMMdd-HHmmss'))"
      Copy-Item -LiteralPath $mimoCfgPath -Destination $backup -Force
      Write-WarnMsg "Backup criado: $backup"
      if (-not $cfg.provider) { $cfg.provider = @{} }
      $cfg.provider['llama_serve'] = $managedProvider
      $cfg | ConvertTo-Json -Depth 20 | Set-Content -LiteralPath $mimoCfgPath -Encoding UTF8
      Write-Ok "Provider llama_serve adicionado ao mimocode.jsonc"
    }
  } else {
    $cfg = [ordered]@{
      '$schema' = "https://mimo.xiaomi.com/mimocode/config.json"
      provider = [ordered]@{ llama_serve = $managedProvider }
    }
    $cfg | ConvertTo-Json -Depth 20 | Set-Content -LiteralPath $mimoCfgPath -Encoding UTF8
    Write-Ok "mimocode.jsonc criado: $mimoCfgPath"
  }

  if (Test-Path -LiteralPath $mimoAuthPath) {
    try { $auth = Get-Content -LiteralPath $mimoAuthPath -Raw | ConvertFrom-Json -AsHashtable } catch { $auth = $null }
    if ($null -ne $auth) {
      if (-not $auth.ContainsKey('llama_serve') -or $ForceMimoConfig) {
        $backup = "$mimoAuthPath.bak.$((Get-Date).ToString('yyyyMMdd-HHmmss'))"
        Copy-Item -LiteralPath $mimoAuthPath -Destination $backup -Force
        $auth['llama_serve'] = [ordered]@{ type = 'api'; key = 'none' }
        $auth | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $mimoAuthPath -Encoding UTF8
        Write-Ok "auth.json atualizado com llama_serve"
      } else {
        Write-Ok "auth.json ja tem llama_serve; mantendo."
      }
    }
  } else {
    $auth = [ordered]@{ llama_serve = [ordered]@{ type = 'api'; key = 'none' } }
    $auth | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $mimoAuthPath -Encoding UTF8
    Write-Ok "auth.json criado: $mimoAuthPath"
  }
}

Write-Step "Concluido"
Write-Host "Dicas:" -ForegroundColor Cyan
Write-Host "  - Reabra o VS Code apos instalar extensoes."
Write-Host "  - Inicie o llama_serve na porta 8009 antes de usar clientes locais."
Write-Host "  - Continue: selecione 'llama_serve local (OpenAI compat)'."
Write-Host "  - Mimo Code: selecione provider/modelo llama_serve conforme config."
