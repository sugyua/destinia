@echo off
setlocal DisableDelayedExpansion
rem ===========================================================================
rem  Compilar Destinia.bat
rem  Compila os hosts do Destinia via MSYS2 UCRT64.
rem  Uso: Sem argumentos ou 'ambos': compila host e host_zoom. 'host' ou 'host_zoom': compila so aquele host.
rem  Ajuda: "Compilar Destinia.bat" /?  (tambem -h ou --help)
rem  Codigos de saida: 0 = sucesso; 1 = pre-requisito ausente ou falha;
rem  2 = opcao invalida (quando aplicavel); demais = codigo do programa chamado.
rem ===========================================================================
if "%~1"=="/?" goto ajuda
if "%~1"=="-h" goto ajuda
if "%~1"=="--help" goto ajuda
goto inicio
:ajuda
echo Compilar Destinia.bat
echo Compila os hosts do Destinia via MSYS2 UCRT64.
echo Uso: Sem argumentos ou 'ambos': compila host e host_zoom. 'host' ou 'host_zoom': compila so aquele host.
echo Codigos de saida: 0 sucesso; 1 pre-requisito ausente ou falha; 2 opcao invalida.
exit /b 0
:inicio
set "ROOT=%~dp0"
set "MSYS2_ROOT=%DESTINIA_MSYS2_ROOT%"
if not defined MSYS2_ROOT set "MSYS2_ROOT=C:\msys64"
if not exist "%MSYS2_ROOT%\usr\bin\bash.exe" (
  echo Nao encontrei o MSYS2 em "%MSYS2_ROOT%".
  echo Consulte Dependencias no README. Para outro local, defina DESTINIA_MSYS2_ROOT.
  pause
  exit /b 1
)
if not exist "%ROOT%scripts\compile_windows.sh" (
  echo Falta scripts\compile_windows.sh. Extraia todos os arquivos do pacote.
  pause
  exit /b 1
)
if not "%~1"=="" goto argumento
echo DESTINIA - COMPILAR OS DOIS HOSTS
goto ambos
:zoom
set "TARGET=host_zoom"
goto compilar
:host
set "TARGET=host"
goto compilar
:ambos
set "TARGET=ambos"
goto compilar
:argumento
if "%~1"=="host_zoom" goto zoom
if "%~1"=="host" goto host
if "%~1"=="ambos" goto ambos
echo Opcao invalida. Use host_zoom, host ou ambos.
pause
exit /b 2
:compilar
set "MSYSTEM=UCRT64"
echo Feche o jogo antes de compilar. Dependencias devem estar instaladas conforme INSTALL.md.
"%MSYS2_ROOT%\usr\bin\bash.exe" --noprofile --norc -s -- "%ROOT%." "%TARGET%" < "%ROOT%scripts\compile_windows.sh"
set "RESULT=%ERRORLEVEL%"
echo.
if "%RESULT%"=="0" echo Pronto. Agora abra o launcher ou Testar Destinia.bat.
if not "%RESULT%"=="0" echo A compilacao falhou. Codigo: %RESULT%. Copie a mensagem de erro acima.
pause
exit /b %RESULT%
