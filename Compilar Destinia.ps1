# ===========================================================================
#  Compilar Destinia.ps1
#  Compila os hosts do Destinia via MSYS2 UCRT64.
#  Equivalente em PowerShell de "Compilar Destinia.bat" (DES-16): mesmas
#  mensagens e mesmos codigos de saida.
#  Uso: Sem argumentos ou 'ambos': compila host e host_zoom. 'host' ou 'host_zoom': compila so aquele host.
#  Ajuda: .\Compilar` Destinia.ps1 /?  (tambem -h ou --help)
#  Codigos de saida: 0 = sucesso; 1 = pre-requisito ausente ou falha;
#  2 = opcao invalida (quando aplicavel); demais = codigo do programa chamado.
# ===========================================================================
$ErrorActionPreference = 'Continue'

function Pausar {
    if ([Environment]::UserInteractive -and -not [Console]::IsInputRedirected) {
        [void](Read-Host 'Pressione Enter para continuar')
    }
}

$primeiro = if ($args.Count -gt 0) { [string]$args[0] } else { '' }
if ($primeiro -in @('/?', '-h', '--help')) {
    Write-Output 'Compilar Destinia.ps1'
    Write-Output 'Compila os hosts do Destinia via MSYS2 UCRT64.'
    Write-Output "Uso: Sem argumentos ou 'ambos': compila host e host_zoom. 'host' ou 'host_zoom': compila so aquele host."
    Write-Output 'Codigos de saida: 0 sucesso; 1 pre-requisito ausente ou falha; 2 opcao invalida.'
    exit 0
}

$Root = $PSScriptRoot + '\'
$Msys2Root = $env:DESTINIA_MSYS2_ROOT
if (-not $Msys2Root) { $Msys2Root = 'C:\msys64' }
if (-not (Test-Path -LiteralPath "$Msys2Root\usr\bin\bash.exe")) {
    Write-Output "Nao encontrei o MSYS2 em `"$Msys2Root`"."
    Write-Output 'Consulte Dependencias no README. Para outro local, defina DESTINIA_MSYS2_ROOT.'
    Pausar
    exit 1
}
if (-not (Test-Path -LiteralPath "$Root`scripts\compile_windows.sh")) {
    Write-Output 'Falta scripts\compile_windows.sh. Extraia todos os arquivos do pacote.'
    Pausar
    exit 1
}

if ($primeiro -eq '') {
    Write-Output 'DESTINIA - COMPILAR OS DOIS HOSTS'
    $Target = 'ambos'
} elseif ($primeiro -in @('host_zoom', 'host', 'ambos')) {
    $Target = $primeiro
} else {
    Write-Output 'Opcao invalida. Use host_zoom, host ou ambos.'
    Pausar
    exit 2
}

$env:MSYSTEM = 'UCRT64'
Write-Output 'Feche o jogo antes de compilar. Dependencias devem estar instaladas conforme INSTALL.md.'
Get-Content -Raw -LiteralPath "$Root`scripts\compile_windows.sh" |
    & "$Msys2Root\usr\bin\bash.exe" --noprofile --norc -s -- "$Root." $Target
$Result = $LASTEXITCODE
Write-Output ''
if ($Result -eq 0) {
    Write-Output 'Pronto. Agora abra o launcher ou Testar Destinia.bat.'
} else {
    Write-Output "A compilacao falhou. Codigo: $Result. Copie a mensagem de erro acima."
}
Pausar
exit $Result
