@echo off
setlocal DisableDelayedExpansion
rem ===========================================================================
rem  Testar Destinia.bat
rem  Roda o diagnostico de testes (diagnostico\test_suite.ps1).
rem  Uso: Sem argumentos: menu de escolha. Com argumentos: repassa todos ao test_suite.ps1.
rem  Ajuda: "Testar Destinia.bat" /?  (tambem -h ou --help)
rem  Codigos de saida: 0 = sucesso; 1 = pre-requisito ausente ou falha;
rem  2 = opcao invalida (quando aplicavel); demais = codigo do programa chamado.
rem ===========================================================================
if "%~1"=="/?" goto ajuda
if "%~1"=="-h" goto ajuda
if "%~1"=="--help" goto ajuda
goto inicio
:ajuda
echo Testar Destinia.bat
echo Roda o diagnostico de testes (diagnostico\test_suite.ps1).
echo Uso: Sem argumentos: menu de escolha. Com argumentos: repassa todos ao test_suite.ps1.
echo Codigos de saida: 0 sucesso; 1 pre-requisito ausente ou falha; 2 opcao invalida.
exit /b 0
:inicio
set "ROOT=%~dp0"
where powershell.exe >nul 2>&1
if errorlevel 1 (
  echo Nao encontrei o Windows PowerShell. Consulte as dependencias no README.
  pause
  exit /b 1
)
if not exist "%ROOT%diagnostico\test_suite.ps1" (
  echo Falta diagnostico\test_suite.ps1. Extraia todos os arquivos do pacote de testes.
  pause
  exit /b 1
)
if not exist "%ROOT%scripts\shared_saves.ps1" (
  echo Falta scripts\shared_saves.ps1. Extraia todos os arquivos do pacote de testes.
  pause
  exit /b 1
)
if not "%~1"=="" goto argumentos
echo DESTINIA - ESCOLHA O TESTE
echo [1] Camera host_zoom - novo teste focado
echo [2] Roteiro geral dos dois hosts
choice /c 12 /n /m "Escolha 1 ou 2: "
if errorlevel 3 exit /b 2
if errorlevel 2 goto geral
if errorlevel 1 goto camera
exit /b 2
:camera
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%ROOT%diagnostico\test_suite.ps1" -Root "%ROOT%." -Mode Camera
goto resultado
:geral
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%ROOT%diagnostico\test_suite.ps1" -Root "%ROOT%."
goto resultado
:argumentos
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%ROOT%diagnostico\test_suite.ps1" -Root "%ROOT%." %*
:resultado
set "RESULT=%ERRORLEVEL%"
echo.
echo Codigo do diagnostico: %RESULT%
pause
exit /b %RESULT%
