@echo off
setlocal DisableDelayedExpansion
rem ===========================================================================
rem  Configurar Destinia.bat
rem  Abre a configuracao do jogo (scripts\configure_game.ps1).
rem  Uso: Sem argumentos: abre a configuracao.
rem  Ajuda: "Configurar Destinia.bat" /?  (tambem -h ou --help)
rem  Codigos de saida: 0 = sucesso; 1 = pre-requisito ausente ou falha;
rem  2 = opcao invalida (quando aplicavel); demais = codigo do programa chamado.
rem ===========================================================================
if "%~1"=="/?" goto ajuda
if "%~1"=="-h" goto ajuda
if "%~1"=="--help" goto ajuda
goto inicio
:ajuda
echo Configurar Destinia.bat
echo Abre a configuracao do jogo (scripts\configure_game.ps1).
echo Uso: Sem argumentos: abre a configuracao.
echo Codigos de saida: 0 sucesso; 1 pre-requisito ausente ou falha; 2 opcao invalida.
exit /b 0
:inicio
set "SCRIPT=%~dp0scripts\configure_game.ps1"
if not exist "%SCRIPT%" (
  echo Nao encontrei scripts\configure_game.ps1. Extraia o pacote completo.
  pause
  exit /b 1
)
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%"
set "RESULT=%ERRORLEVEL%"
pause
exit /b %RESULT%
