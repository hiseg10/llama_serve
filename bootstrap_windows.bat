@echo off
setlocal EnableExtensions
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "SCRIPT=%ROOT%\scripts\bootstrap_windows.ps1"
if not exist "%SCRIPT%" (
  echo [ERRO] Script nao encontrado: "%SCRIPT%"
  pause
  exit /b 1
)
echo ============================================
echo   llama_serve - Bootstrap pos-formatacao
echo ============================================
echo.
powershell -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%" %*
set "RC=%ERRORLEVEL%"
echo.
if "%RC%"=="0" (echo [OK] Concluido.) else (echo [ERRO] Codigo %RC%.)
pause
exit /b %RC%
