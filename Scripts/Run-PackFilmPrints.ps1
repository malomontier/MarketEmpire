[CmdletBinding()]
param(
    [ValidateSet('apply','verify')][string]$Mode = 'apply',
    [string]$EngineRoot = (Join-Path $env:ProgramFiles 'Epic Games/UE_5.8')
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$project = Join-Path $root 'MarketEmpire.uproject'
$editor = Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor.exe'
$python = Join-Path $PSScriptRoot 'PackFilmPrints.py'
$logs = [IO.Directory]::CreateDirectory((Join-Path $root 'Saved/Logs')).FullName
$run = [guid]::NewGuid().ToString('N')
$steps = if ($Mode -eq 'apply') { @('apply','verify') } else { @('verify') }
foreach ($step in $steps) {
    $log = Join-Path $logs "PackFilmPrints-$step-$run.log"
    $arguments = @(
        ('"' + $project + '"'), '/Engine/Maps/Entry', '-unattended', '-nosplash', '-nosound',
        '-NoMessaging', '-nop4', '-RenderOffscreen', ('-ExecutePythonScript="' + $python + ' ' + $step + '"'),
        ('-AbsLog="' + $log + '"')
    )
    $process = Start-Process $editor -ArgumentList $arguments -WindowStyle Hidden -PassThru
    try {
        $process.WaitForExit()
        if ($process.ExitCode -ne 0 -or !(Test-Path -LiteralPath $log) -or
            !(Select-String -Quiet -SimpleMatch "MARKET_PACK_PRINTS_OK mode=$step textures=4 meshes=4" -LiteralPath $log)) {
            throw "Le contrôle des films a échoué ($step). Journal : $log"
        }
        Write-Output $log
    } finally {
        $process.Dispose()
    }
}
