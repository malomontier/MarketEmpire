[CmdletBinding()]
param(
    [ValidateSet('verify', 'build')][string]$Mode = 'verify',
    [string]$EngineRoot = (Join-Path $env:ProgramFiles 'Epic Games/UE_5.8')
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$project = Join-Path $root 'MarketEmpire.uproject'
$editor = Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor.exe'
$python = Join-Path $PSScriptRoot 'ShelfLods.py'
$logs = [IO.Directory]::CreateDirectory((Join-Path $root 'Saved/Logs')).FullName
$log = Join-Path $logs ('ShelfLods-' + $Mode + '-' + [guid]::NewGuid().ToString('N') + '.log')
$action = $Mode.ToLowerInvariant()
$arguments = @(
    ('"' + $project + '"'), '/Engine/Maps/Entry', '-unattended', '-nosplash', '-nosound', '-NoMessaging',
    '-nop4', '-RenderOffscreen', ('-ExecutePythonScript="' + $python + ' ' + $action + '"'),
    ('-AbsLog="' + $log + '"')
)
$process = Start-Process $editor -ArgumentList $arguments -PassThru -WindowStyle Hidden
try {
    $process.WaitForExit()
    if ($process.ExitCode -ne 0 -or !(Test-Path -LiteralPath $log) -or
        !(Select-String -Quiet -SimpleMatch "MARKET_SHELF_LODS_OK mode=$action meshes=16" -LiteralPath $log)) {
        throw "Le contrôle des LOD a échoué. Journal : $log"
    }
    Write-Output (Join-Path $root 'Saved/ShelfLods.json')
} finally {
    $process.Dispose()
}
