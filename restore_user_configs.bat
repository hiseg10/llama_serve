@echo off
setlocal EnableExtensions
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
if "%~1"=="" (
  echo Uso: restore_user_configs.bat "C:\caminho\backup\user-config-YYYYMMDD-HHMMSS"
  pause
  exit /b 2
)
powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\scripts\restore_user_configs.ps1" -BackupDir %1
pause
