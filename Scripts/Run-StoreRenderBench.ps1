[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$ReportDirectory,
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$RunName,
    [ValidateSet('1080','1440')][string]$Height = '1080',
    [string[]]$ConsoleCommands = @(),
    [string]$EngineRoot = (Join-Path $env:ProgramFiles 'Epic Games/UE_5.8'),
    [switch]$ClosedFridge
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$project = Join-Path $root 'MarketEmpire.uproject'
$editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
$report = [IO.Directory]::CreateDirectory($ReportDirectory).FullName
$width = if ($Height -eq '1080') {1920} else {2560}
$suffix = 'RenderBench'
$run = "Saved/QA/Rendu-$RunName-" + (Get-Date -Format 'yyyyMMddHHmmssfff')
$saved = Join-Path $root "$run/Saved_$suffix"
$log = Join-Path $report "$RunName.log"
if ((Test-Path $log) -or (Test-Path $saved)) {throw 'Choisir un nom de passage neuf.'}

function Get-UnrealSessions {
    @(Get-Process -Name 'UnrealEditor','UnrealEditor-Cmd','MarketEmpire','MarketEmpire-Win64-*' -ErrorAction SilentlyContinue)
}
if (Get-UnrealSessions) {throw 'Une session Unreal est déjà ouverte.'}
$commands = @('r.VSync 0','t.MaxFPS 0','r.GPUCsvStatsEnabled 1') + $ConsoleCommands
$ueArgs = @(
    ('"' + $project + '"'), '/Game/MarketEmpire/Maps/StoreV02', '-game', '-d3d12',
    '-RenderOffscreen', '-windowed', '-ForceRes', "-ResX=$width", "-ResY=$Height",
    '-unattended', '-nosplash', '-nop4', '-NoMessaging', '-novsync', '-csvGpuStats',
    '-MarketRenderBench', "-UserDir=$run", "-saveddirsuffix=$suffix", ('-AbsLog="' + $log + '"'),
    ('-ExecCmds="' + ($commands -join ',') + '"')
)
if ($ClosedFridge) {$ueArgs += '-MarketBenchClosedFridge'}
$p = Start-Process -FilePath $editor -ArgumentList $ueArgs -WindowStyle Hidden -PassThru
$limit = (Get-Date).AddMinutes(12)
$polls = 0
try {
    while (!$p.WaitForExit(1000)) {
        ++$polls
        $others = @(Get-UnrealSessions | Where-Object Id -ne $p.Id)
        if ($others) {throw "Autre session détectée. Mesure invalide. PID $($others.Id -join ', ')."}
        if ((Get-Date) -gt $limit) {throw "Délai de recette dépassé. Consulter $log"}
    }
    if ($p.ExitCode -ne 0) {throw "Unreal a quitté avec le code $($p.ExitCode). Consulter $log"}
    if (!(Select-String -Quiet -SimpleMatch 'MARKET_RENDER_BENCH_PASS' -LiteralPath $log)) {
        throw "Le parcours chargé n’a pas validé la mesure. Consulter $log"
    }
    $csv = @(Get-ChildItem -LiteralPath $saved -Filter '*.csv' -Recurse -File)
    if ($csv.Count -ne 1) {throw "Nombre inattendu de profils CSV dans $saved ($($csv.Count))."}
    [PSCustomObject]@{ Run = $RunName; Width = $width; Height = [int]$Height; SessionChecks = $polls
        Saved = $saved; Log = $log; Csv = $csv[0].FullName; ConsoleCommands = $commands; ClosedFridge = [bool]$ClosedFridge
    } | ConvertTo-Json | Set-Content -Encoding utf8 -LiteralPath (Join-Path $report "$RunName.json")
} finally {
    if (!$p.HasExited) { $p.Kill(); $p.WaitForExit() }
    $p.Dispose()
}
& (Join-Path $PSScriptRoot 'Clear-QAIntermediate.ps1') -RunDirectory (Join-Path $root $run)
