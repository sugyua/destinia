# ===========================================================================
#  Testar Destinia.ps1
#  Roda o diagnostico de testes (diagnostico\test_suite.ps1).
#  Equivalente em PowerShell de "Testar Destinia.bat" (DES-16): mesmas
#  mensagens e mesmos codigos de saida.
#  Uso: Sem argumentos: menu de escolha. Com argumentos: repassa todos ao test_suite.ps1.
#  Ajuda: .\Testar` Destinia.ps1 /?  (tambem -h ou --help)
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
    Write-Output 'Testar Destinia.ps1'
    Write-Output 'Roda o diagnostico de testes (diagnostico\test_suite.ps1).'
    Write-Output 'Uso: Sem argumentos: menu de escolha. Com argumentos: repassa todos ao test_suite.ps1.'
    Write-Output 'Codigos de saida: 0 sucesso; 1 pre-requisito ausente ou falha; 2 opcao invalida.'
    exit 0
}

$Root = $PSScriptRoot + '\'
if (-not (Get-Command powershell.exe -ErrorAction SilentlyContinue)) {
    Write-Output 'Nao encontrei o Windows PowerShell. Consulte as dependencias no README.'
    Pausar
    exit 1
}
if (-not (Test-Path -LiteralPath "$Root`diagnostico\test_suite.ps1")) {
    Write-Output 'Falta diagnostico\test_suite.ps1. Extraia todos os arquivos do pacote de testes.'
    Pausar
    exit 1
}
if (-not (Test-Path -LiteralPath "$Root`scripts\shared_saves.ps1")) {
    Write-Output 'Falta scripts\shared_saves.ps1. Extraia todos os arquivos do pacote de testes.'
    Pausar
    exit 1
}

if ($args.Count -eq 0) {
    Write-Output 'DESTINIA - ESCOLHA O TESTE'
    Write-Output '[1] Camera host_zoom - novo teste focado'
    Write-Output '[2] Roteiro geral dos dois hosts'
    $escolha = Read-Host 'Escolha 1 ou 2'
    if ($escolha -eq '1') {
        & powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$Root`diagnostico\test_suite.ps1" -Root "$Root." -Mode Camera
    } elseif ($escolha -eq '2') {
        & powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$Root`diagnostico\test_suite.ps1" -Root "$Root."
    } else {
        exit 2
    }
} else {
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$Root`diagnostico\test_suite.ps1" -Root "$Root." @args
}

$Result = $LASTEXITCODE
Write-Output ''
Write-Output "Codigo do diagnostico: $Result"
Pausar
exit $Result
