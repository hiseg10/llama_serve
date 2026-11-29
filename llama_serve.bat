@echo off
setlocal EnableExtensions

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "SCRIPTS=%ROOT%\scripts"

:menu
cls
echo ============================================
echo   llama_serve - Menu
echo ============================================
echo   1^) Build / teste / pacote
echo   2^) Bootstrap pos-formatacao
echo   3^) Setup VS Code / Continue / Mimo
echo   4^) Agendamento (instalar/remover/status)
echo   5^) Backup de configs do usuario
echo   6^) Restaurar configs do usuario
echo   0^) Sair
echo ============================================
set /p "CHOICE=Escolha: "

if "%CHOICE%"=="1" call "%SCRIPTS%\build.bat" & goto menu
if "%CHOICE%"=="2" call "%SCRIPTS%\bootstrap_windows.bat" & goto menu
if "%CHOICE%"=="3" call "%SCRIPTS%\setup_vscode.bat" & goto menu
if "%CHOICE%"=="4" call "%SCRIPTS%\install_remove.bat" & goto menu
if "%CHOICE%"=="5" call "%SCRIPTS%\backup_user_configs.bat" & goto menu
if "%CHOICE%"=="6" goto restore
if "%CHOICE%"=="0" exit /b 0
echo Opcao invalida.
timeout /t 2 >nul
goto menu

:restore
echo.
set /p "BKDIR=Informe o caminho da pasta de backup: "
if "%BKDIR%"=="" (
  echo [ERRO] Caminho vazio.
  pause
  goto menu
)
call "%SCRIPTS%\restore_user_configs.bat" "%BKDIR%"
goto menu
