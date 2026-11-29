@echo off
setlocal EnableExtensions
set "SCRIPT_DIR=%~dp0"
if "%SCRIPT_DIR:~-1%"=="\" set "SCRIPT_DIR=%SCRIPT_DIR:~0,-1%"
if "%~1"=="" (
  echo Uso: restore_user_configs.bat "C:\caminho\backup\user-config-YYYYMMDD-HHMMSS"
  pause
  exit /b 2
)
powershell -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT_DIR%\restore_user_configs.ps1" -BackupDir %1
pause
