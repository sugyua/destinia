@echo off
setlocal DisableDelayedExpansion
rem ===========================================================================
rem  Testar compra - cancelamento seguro.bat
rem  Teste experimental de cancelamento de compra, com save isolado.
rem  Uso: Sem argumentos: abre o teste. O save original nao e alterado.
rem  Ajuda: "Testar compra - cancelamento seguro.bat" /?  (tambem -h ou --help)
rem  Codigos de saida: 0 = sucesso; 1 = pre-requisito ausente ou falha;
rem  2 = opcao invalida (quando aplicavel); demais = codigo do programa chamado.
rem ===========================================================================
if "%~1"=="/?" goto ajuda
if "%~1"=="-h" goto ajuda
if "%~1"=="--help" goto ajuda
goto inicio
:ajuda
echo Testar compra - cancelamento seguro.bat
echo Teste experimental de cancelamento de compra, com save isolado.
echo Uso: Sem argumentos: abre o teste. O save original nao e alterado.
echo Codigos de saida: 0 sucesso; 1 pre-requisito ausente ou falha; 2 opcao invalida.
exit /b 0
:inicio
set "ROOT=%~dp0"
set "HOST_DIR=%ROOT%host_zoom"
set "EXE=%HOST_DIR%\build\destinia_host.exe"
set "MSYS2_BIN=C:\msys64\ucrt64\bin"
set "SOURCE_SAVE=%HOST_DIR%\save_zoom800"
set "TEST_SAVE=%HOST_DIR%\save_purchase_cancel_test"

if not exist "%EXE%" (
  echo Nao encontrei o executavel de host_zoom:
  echo   "%EXE%"
  echo Compile a pasta host_zoom pelo MSYS2 UCRT64.
  pause
  exit /b 1
)

if not exist "%MSYS2_BIN%\SDL2.dll" (
  echo Nao encontrei as DLLs do MSYS2 UCRT64 em:
  echo   "%MSYS2_BIN%"
  pause
  exit /b 1
)

if not exist "%SOURCE_SAVE%\msave.dat" (
  echo Nao encontrei o save principal:
  echo   "%SOURCE_SAVE%\msave.dat"
  echo Abra o jogo normalmente e tente novamente.
  pause
  exit /b 1
)

if not exist "%TEST_SAVE%" (
  echo Criando uma copia isolada do save para o teste.
  robocopy "%SOURCE_SAVE%" "%TEST_SAVE%" /E /COPY:DAT /R:1 /W:1 >nul
  if errorlevel 8 (
    echo Falha ao copiar o save para a pasta de teste.
    pause
    exit /b 1
  )
) else (
  echo Usando o save isolado ja existente em:
  echo   "%TEST_SAVE%"
)

set "PATH=%MSYS2_BIN%;%PATH%"
cd /d "%HOST_DIR%"
if errorlevel 1 exit /b 1

echo TESTE EXPERIMENTAL: a compra pode mostrar cancelamento ou causar crash.
echo O save original save_zoom800 nao sera alterado.
echo.
"%EXE%" --save save_purchase_cancel_test --purchase-cancel-test
set "RESULT=%ERRORLEVEL%"

echo.
if not "%RESULT%"=="0" echo O teste terminou com codigo de erro %RESULT%.
pause
exit /b %RESULT%
