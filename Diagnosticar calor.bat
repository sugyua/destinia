@echo off
setlocal DisableDelayedExpansion
rem ===========================================================================
rem  Diagnosticar calor.bat
rem  Abre o jogo com profiler, mede CPU e gera relatorio de calor ao fechar.
rem  Uso: Sem argumentos: inicia o diagnostico; feche o jogo para gerar o relatorio.
rem  Ajuda: "Diagnosticar calor.bat" /?  (tambem -h ou --help)
rem  Codigos de saida: 0 = sucesso; 1 = pre-requisito ausente ou falha;
rem  2 = opcao invalida (quando aplicavel); demais = codigo do programa chamado.
rem ===========================================================================
if "%~1"=="/?" goto ajuda
if "%~1"=="-h" goto ajuda
if "%~1"=="--help" goto ajuda
goto inicio
:ajuda
echo Diagnosticar calor.bat
echo Abre o jogo com profiler, mede CPU e gera relatorio de calor ao fechar.
echo Uso: Sem argumentos: inicia o diagnostico; feche o jogo para gerar o relatorio.
echo Codigos de saida: 0 sucesso; 1 pre-requisito ausente ou falha; 2 opcao invalida.
exit /b 0
:inicio
set "ROOT=%~dp0"
set "HOST_DIR=%ROOT%host"
set "EXE=%HOST_DIR%\build\destinia_host.exe"
set "DIAG=%ROOT%diagnostico"
set "MSYS2_BIN=C:\msys64\ucrt64\bin"

if not defined LOCALAPPDATA (
  echo Nao foi possivel localizar a pasta local de dados do usuario.
  pause
  exit /b 1
)
set "SHARED_SAVE=%LOCALAPPDATA%\Destinia\save"

if not exist "%EXE%" (
  echo Nao encontrei o executavel:
  echo   "%EXE%"
  echo Compile o projeto pelo MSYS2 UCRT64 antes de usar este diagnostico.
  pause
  exit /b 1
)
if not exist "%MSYS2_BIN%\SDL2.dll" (
  echo Nao encontrei as DLLs do MSYS2 UCRT64 em:
  echo   "%MSYS2_BIN%"
  pause
  exit /b 1
)

rem --- pasta do relatorio com timestamp ---
for /f %%i in ('powershell -NoProfile -Command "Get-Date -Format yyyyMMdd_HHmmss"') do set "TS=%%i"
set "REPORT_DIR=%ROOT%relatorios\calor_%TS%"
set "LOG=%REPORT_DIR%\perfil_bruto.log"
set "CPU=%REPORT_DIR%\cpu_usage.csv"
set "REPORT=%REPORT_DIR%\relatorio_calor.txt"
mkdir "%REPORT_DIR%" >nul 2>&1

set "PATH=%MSYS2_BIN%;%PATH%"
cd /d "%HOST_DIR%"
if errorlevel 1 exit /b 1

echo ==========================================================
echo   DIAGNOSTICO DE CALOR - DESTINIA
echo ==========================================================
echo Janela de saida: "%REPORT_DIR%"
echo.
echo Instrucoes:
echo   - Jogue por um tempo (explore, entre em combate, abra menus).
echo   - Quando terminar, FECHE a janela do jogo.
echo   - O relatorio abre automaticamente no Bloco de Notas.
echo.
echo Iniciando medicao de CPU em segundo plano...

rem --- inicia o amostrador de CPU em background (fecha sozinho apos o jogo) ---
start "" /b powershell -NoProfile -ExecutionPolicy Bypass -File "%DIAG%\sample_cpu.ps1" -ProcessName destinia_host -OutCsv "%CPU%" >nul 2>&1

rem --- abre o jogo com o profiler ligado; redireciona tudo para o log ---
echo Rodando o jogo com profiler (--profile). Feche a janela para encerrar.
"%EXE%" --save "%SHARED_SAVE%" --profile >> "%LOG%" 2>&1

rem --- espera o amostrador encerrar e gravar o CSV ---
timeout /t 4 /nobreak >nul

rem --- monta o relatorio ---
powershell -NoProfile -ExecutionPolicy Bypass -File "%DIAG%\build_report.ps1" -Log "%LOG%" -Cpu "%CPU%" -Out "%REPORT%"

echo.
if exist "%REPORT%" (
  echo Relatorio gerado:
  echo   "%REPORT%"
  start "" notepad "%REPORT%"
  set "RESULT=0"
) else (
  echo Nao consegui gerar o relatorio. Veja o log bruto em:
  echo   "%LOG%"
  set "RESULT=1"
)
pause
exit /b %RESULT%
