@echo off
setlocal EnableExtensions

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "SCRIPT=%ROOT%\scripts\install_autostart.ps1"

if not exist "%SCRIPT%" (
  echo [ERRO] Script nao encontrado: "%SCRIPT%"
  pause
  exit /b 1
)

:menu
cls
echo ============================================
echo   llama_serve - Agendamento no Windows
echo ============================================
echo   1^) Instalar/atualizar agendamento (logon)
echo   2^) Remover agendamento
echo   3^) Ver status
echo   4^) Instalar com EXE especifico
echo   0^) Sair
echo ============================================
set /p "CHOICE=Escolha: "

if "%CHOICE%"=="1" goto install
if "%CHOICE%"=="2" goto uninstall
if "%CHOICE%"=="3" goto status
if "%CHOICE%"=="4" goto install_custom
if "%CHOICE%"=="0" exit /b 0
echo Opcao invalida.
timeout /t 2 >nul
goto menu

:install
echo.
powershell -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%" -Action Install
goto end

:install_custom
echo.
set /p "EXEPATH=Informe o caminho completo do llama_serve.exe: "
if "%EXEPATH%"=="" (
  echo [ERRO] Caminho vazio.
  goto end
)
powershell -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%" -Action Install -ExePath "%EXEPATH%"
goto end

:uninstall
echo.
powershell -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%" -Action Uninstall
goto end

:status
echo.
powershell -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%" -Action Status
goto end

:end
echo.
pause
goto menu
