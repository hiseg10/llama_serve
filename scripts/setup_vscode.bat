@echo off
setlocal EnableExtensions

set "SCRIPT_DIR=%~dp0"
if "%SCRIPT_DIR:~-1%"=="\" set "SCRIPT_DIR=%SCRIPT_DIR:~0,-1%"
for %%I in ("%SCRIPT_DIR%\..") do set "ROOT=%%~fI"
set "SCRIPT=%SCRIPT_DIR%\setup_vscode.ps1"

if not exist "%SCRIPT%" (
  echo [ERRO] Script nao encontrado: "%SCRIPT%"
  pause
  exit /b 1
)

echo ============================================
echo   llama_serve - Setup VS Code / Continue
echo ============================================
echo.
echo Este script instala extensoes e configura o Continue
echo para usar o llama_serve em http://127.0.0.1:8009/v1
echo.
powershell -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%" %*
set "RC=%ERRORLEVEL%"
echo.
if "%RC%"=="0" (
  echo [OK] Concluido.
) else (
  echo [ERRO] Falhou com codigo %RC%.
)
pause
exit /b %RC%
