param(
  [Parameter(Mandatory = $true)]
  [ValidateSet("Install", "Uninstall", "Status")]
  [string]$Action,

  [string]$TaskName = "llama_serve",
  [string]$ExePath
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

if ([string]::IsNullOrWhiteSpace($ExePath)) {
  $distExe = Get-ChildItem -LiteralPath (Join-Path $root "dist") -Filter "llama_serve.exe" -Recurse -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -match 'portable' } | Select-Object -First 1 -ExpandProperty FullName
  $buildExe = Join-Path $root "build\llama_serve.exe"
  if ($distExe -and (Test-Path -LiteralPath $distExe)) { $ExePath = $distExe }
  elseif (Test-Path -LiteralPath $buildExe) { $ExePath = $buildExe }
  else { throw "Nao encontrei llama_serve.exe em dist/ nem build/. Informe -ExePath." }
}

$ExePath = (Resolve-Path -LiteralPath $ExePath).Path

switch ($Action) {
  "Install" {
    if (-not (Test-Path -LiteralPath $ExePath)) { throw "Exe nao encontrado: $ExePath" }
    $actionObj = New-ScheduledTaskAction -Execute $ExePath -WorkingDirectory (Split-Path -Parent $ExePath)
    $trigger = New-ScheduledTaskTrigger -AtLogOn -User $env:USERNAME
    $settings = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -StartWhenAvailable -ExecutionTimeLimit ([TimeSpan]::Zero)
    $principal = New-ScheduledTaskPrincipal -UserId $env:USERNAME -LogonType Interactive -RunLevel Limited
    Register-ScheduledTask -TaskName $TaskName -Action $actionObj -Trigger $trigger -Settings $settings -Principal $principal -Force | Out-Null
    Write-Host "Agendada: $TaskName" -ForegroundColor Green
    Write-Host "Exe: $ExePath"
    Write-Host "Gatilho: logon de $env:USERNAME"
  }
  "Uninstall" {
    $task = Get-ScheduledTask -TaskName $TaskName -ErrorAction SilentlyContinue
    if ($null -eq $task) {
      Write-Host "Tarefa nao existe: $TaskName" -ForegroundColor Yellow
    } else {
      Unregister-ScheduledTask -TaskName $TaskName -Confirm:$false
      Write-Host "Removida: $TaskName" -ForegroundColor Green
    }
  }
  "Status" {
    $task = Get-ScheduledTask -TaskName $TaskName -ErrorAction SilentlyContinue
    if ($null -eq $task) {
      Write-Host "Tarefa nao existe: $TaskName" -ForegroundColor Yellow
      return
    }
    $info = Get-ScheduledTaskInfo -TaskName $TaskName
    [pscustomobject]@{
      TaskName    = $TaskName
      State       = $task.State
      LastRunTime = $info.LastRunTime
      NextRunTime = $info.NextRunTime
      LastResult  = $info.LastTaskResult
      Execute     = $task.Actions[0].Execute
      WorkDir     = $task.Actions[0].WorkingDirectory
    } | Format-List
  }
}
