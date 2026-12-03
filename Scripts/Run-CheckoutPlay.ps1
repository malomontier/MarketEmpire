[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('PIE','Standalone')][string]$Mode,
    [Parameter(Mandatory)][ValidateSet('Card','Cash')][string]$Payment,
    [switch]$ProfileOnly,
    [switch]$NativeResolution,
    [string]$EngineRoot = (Join-Path $env:ProgramFiles 'Epic Games/UE_5.8')
)
$ErrorActionPreference = 'Stop'
if ($ProfileOnly -and $Mode -ne 'Standalone') {throw 'Le profil matériel se mesure en Standalone.'}
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$project = Join-Path $root 'MarketEmpire.uproject'
$editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
$suffix = 'ReassortQA'
$run = "Saved/QA/Caisse-$Mode-$Payment-" + (Get-Date -Format 'yyyyMMddHHmmssfff')
$saved = (New-Item -ItemType Directory -Path (Join-Path $root "$run/Saved_$suffix")).FullName
$log = Join-Path $saved 'Recette.log'
$options = @(
    ('"' + $project + '"'), '/Game/MarketEmpire/Maps/StoreV02', '-d3d12', '-RenderOffscreen',
    '-windowed', '-ForceRes', '-ResX=1920', '-ResY=1080', '-unattended', '-nosplash', '-nop4', '-NoMessaging',
    '-MarketReassortQA', '-MarketTerminalQA', '-MarketSaleQA', '-MarketPlayTest=vente',
    "-MarketCheckout${Payment}QA", "-UserDir=$run", "-saveddirsuffix=$suffix", ('-AbsLog="' + $log + '"'),
    '-TestExit="MARKET_SALE_QA_PASS+MARKET_SALE_QA_FAIL+MARKET_REASSORT_QA FAIL"'
)
$commands = @('r.VSync 0','t.MaxFPS 0','DisableAllScreenMessages')
if ($NativeResolution -or !$ProfileOnly) { $commands += 'r.ScreenPercentage 100' }
if ($Mode -eq 'PIE') {
    $commands += 'py ' + (Join-Path $PSScriptRoot 'RunLogisticsPIE.py').Replace('\','/')
} else {
    $options += '-game'
    if ($ProfileOnly) {
        $options += @('-csvGpuStats','-MarketCheckoutProfile')
        $commands += 'r.GPUCsvStatsEnabled 1'
    }
    $commands += 'Market.QA.Reassort'
}
$options += '-ExecCmds="' + ($commands -join ',') + '"'
$process = Start-Process -FilePath $editor -ArgumentList $options -PassThru -WindowStyle Hidden
try {
    if (!$process.WaitForExit(360000)) {throw "Délai de recette dépassé. $log"}
    if ($process.ExitCode -ne 0 -or !(Select-String -LiteralPath $log -Quiet -SimpleMatch 'MARKET_SALE_QA_PASS sold=1')) {
        throw "Échec de la recette. $log"
    }
    $paymentImage = if ($Payment -eq 'Card') {'Caisse-TPE.png'} else {'Caisse-Tiroir.png'}
    $saveName = if ($Mode -eq 'PIE') {'MarketEmpirePrototype.PIE.json'} else {'MarketEmpirePrototype.json'}
    $requiredFiles = @($saveName)
    if (!$ProfileOnly) { $requiredFiles += @('Caisse-Tapis.png','Caisse-Paiement-Presente.png',$paymentImage) }
    foreach ($name in $requiredFiles) {
        if (!(Test-Path -LiteralPath (Join-Path $saved $name))) {throw "Pièce de recette absente. $name"}
    }
    if ($ProfileOnly -and !(Get-ChildItem (Join-Path $saved 'Profiling/CSV') -Filter '*.csv' -File)) {
        throw "Le profil CPU/GPU est absent. $saved"
    }
    if ($Mode -eq 'Standalone' -and !$ProfileOnly) {
        $resumeLog = Join-Path $saved 'Reprise.log'
        $resumeOptions = @(('"' + $project + '"'),'/Game/MarketEmpire/Maps/MainMenuV02','-game','-d3d12',
            '-RenderOffscreen','-windowed','-unattended','-nosplash','-nop4','-NoMessaging','-MarketReassortQA',
            '-MarketCheckoutResume',"-UserDir=$run","-saveddirsuffix=$suffix",('-AbsLog="' + $resumeLog + '"'),
            '-TestExit="MARKET_CHECKOUT_RESUME_PASS+MARKET_REPRISE_FAIL"','-ExecCmds="Market.QA.RepriseLogistique"')
        $process.Dispose()
        $process = Start-Process -FilePath $editor -ArgumentList $resumeOptions -PassThru -WindowStyle Hidden
        if (!$process.WaitForExit(180000) -or $process.ExitCode -ne 0 -or
            !(Select-String -LiteralPath $resumeLog -Quiet -SimpleMatch 'MARKET_CHECKOUT_RESUME_PASS sold=1')) {
            throw "Échec de reprise depuis le menu. $resumeLog"
        }
    }
} finally {
    if (!$process.HasExited) { $process.Kill(); $process.WaitForExit() }
    $process.Dispose()
}
& (Join-Path $PSScriptRoot 'Clear-QAIntermediate.ps1') -RunDirectory (Join-Path $root $run)
Write-Output $saved
