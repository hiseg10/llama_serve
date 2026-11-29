@echo off
setlocal EnableExtensions

set "SCRIPT_DIR=%~dp0"
if "%SCRIPT_DIR:~-1%"=="\" set "SCRIPT_DIR=%SCRIPT_DIR:~0,-1%"
for %%I in ("%SCRIPT_DIR%\..") do set "ROOT=%%~fI"
set "VS=C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools"
set "VCVARS=%VS%\VC\Auxiliary\Build\vcvars64.bat"
set "CMAKE=%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "CTEST=%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe"
set "BUILD_DIR=%ROOT%\build"

if not exist "%VCVARS%" (
  echo [ERRO] vcvars64.bat nao encontrado: "%VCVARS%"
  exit /b 1
)
if not exist "%CMAKE%" (
  echo [ERRO] cmake nao encontrado: "%CMAKE%"
  exit /b 1
)

:menu
cls
echo ============================================
echo   llama_serve - Build
echo ============================================
echo   1^) Release      - configurar, compilar e testar
echo   2^) Debug        - configurar, compilar e testar
echo   3^) RelWithDebInfo - configurar, compilar e testar
echo   4^) So compilar  ^(usa configuracao atual^)
echo   5^) So testar    ^(usa build atual^)
echo   6^) Pacote portatil
echo   0^) Sair
echo ============================================
set /p "CHOICE=Escolha: "

if "%CHOICE%"=="1" set "BUILD_TYPE=Release" & goto build_all
if "%CHOICE%"=="2" set "BUILD_TYPE=Debug" & goto build_all
if "%CHOICE%"=="3" set "BUILD_TYPE=RelWithDebInfo" & goto build_all
if "%CHOICE%"=="4" goto build_only
if "%CHOICE%"=="5" goto test_only
if "%CHOICE%"=="6" goto package
if "%CHOICE%"=="0" exit /b 0
echo Opcao invalida.
timeout /t 2 >nul
goto menu

:build_all
echo.
echo [INFO] Build %BUILD_TYPE%...
powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\scripts\build.ps1" -BuildType %BUILD_TYPE%
if errorlevel 1 (
  echo [ERRO] Falhou.
  goto end
)
echo [OK] %BUILD_TYPE% concluido.
goto end

:build_only
echo.
call "%VCVARS%" >nul 2>&1
if errorlevel 1 (
  echo [ERRO] Falha ao carregar ambiente VS.
  goto end
)
"%CMAKE%" --build "%BUILD_DIR%"
if errorlevel 1 (
  echo [ERRO] Build falhou.
  goto end
)
echo [OK] Build concluido.
goto end

:test_only
echo.
call "%VCVARS%" >nul 2>&1
if errorlevel 1 (
  echo [ERRO] Falha ao carregar ambiente VS.
  goto end
)
"%CTEST%" --test-dir "%BUILD_DIR%" --output-on-failure
if errorlevel 1 (
  echo [ERRO] Testes falharam.
  goto end
)
echo [OK] Testes concluidos.
goto end

:package
echo.
echo [INFO] Gerando pacote portatil...
powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%\scripts\package_portable.ps1"
if errorlevel 1 (
  echo [ERRO] Empacotamento falhou.
  goto end
)
echo [OK] Pacote gerado.
goto end

:end
echo.
pause
goto menu
