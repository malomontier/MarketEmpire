[CmdletBinding()]
param(
    [string]$EngineRoot = "C:\Program Files\Epic Games\UE_5.8",
    [ValidateSet('2022','Auto')] [string]$CompilerFamily = 'Auto',
    [string]$CompilerVersion = '',
    [switch]$OpenEditor
)
$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$Project = Join-Path $Root 'MarketEmpire.uproject'
$Build = Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
$Editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Gui = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
foreach ($File in @($Project,$Build,$Editor,$Gui)) {
    if (!(Test-Path -LiteralPath $File -PathType Leaf)) { throw "Missing prerequisite: $File" }
}
$Version = Get-Content -LiteralPath (Join-Path $EngineRoot 'Engine\Build\Build.version') -Raw | ConvertFrom-Json
if ($Version.MajorVersion -ne 5 -or $Version.MinorVersion -ne 8) { throw 'Expected Unreal Engine 5.8.' }
if (Get-Process UnrealEditor, UnrealEditor-Cmd -ErrorAction SilentlyContinue) { throw 'Close all Unreal Editor sessions before initialization.' }
Write-Host '[1/3] Building MarketEmpireEditor Win64 Development...'
$BuildArgs = @('MarketEmpireEditor','Win64','Development',"-Project=$Project",'-WaitMutex','-NoHotReloadFromIDE')
if ($CompilerFamily -eq '2022') { $BuildArgs += '-2022' }
if ($CompilerVersion) { $BuildArgs += "-CompilerVersion=$CompilerVersion" }
& $Build @BuildArgs
if ($LASTEXITCODE -ne 0) { throw "Unreal Build Tool failed ($LASTEXITCODE). Check the output above." }
$Report = Join-Path $Root 'Saved\MarketBootstrap.json'
if (Test-Path -LiteralPath $Report) { Remove-Item -LiteralPath $Report }
$Py = Join-Path $PSScriptRoot 'CreateLevels.py'
$Log = Join-Path $Root 'Saved\BootstrapEditor.log'
Write-Host '[2/3] Importing original assets and generating native Unreal levels...'
& $Editor $Project '/Engine/Maps/Entry' "-ExecutePythonScript=$Py" -unattended -NoSound -NoSplash -stdout -FullStdOutLogOutput "-abslog=$Log"
if ($LASTEXITCODE -ne 0) { throw "Editor failed ($LASTEXITCODE). See $Log" }
if (!(Test-Path -LiteralPath $Report)) { throw "Missing bootstrap proof: $Report. See $Log" }
$Result = Get-Content -LiteralPath $Report -Raw -Encoding UTF8 | ConvertFrom-Json
if ($Result.status -ne 'ok' -or $Result.version -ne '0.0.2' -or $Result.maps.Count -ne 3) { throw 'Invalid bootstrap report.' }
foreach ($Map in @('Boot','MainMenuV02','StoreV02')) {
    $File = Join-Path $Root "Content\MarketEmpire\Maps\$Map.umap"
    if (!(Test-Path -LiteralPath $File -PathType Leaf)) { throw "Missing generated map: $File" }
}
if (!(Test-Path -LiteralPath (Join-Path $Root 'Content\MarketEmpire\Data\DA_MarketTuning.uasset') -PathType Leaf)) { throw 'Missing generated Data Asset.' }
foreach ($MapName in @('MainMenuV02','StoreV02')) {
    if ([int]$Result.actor_counts.$MapName -lt 200) { throw "Native map proof incomplete: $MapName" }
}
foreach ($Model in @($Result.art.models)) {
    if (!(Test-Path -LiteralPath (Join-Path $Root "Content\MarketEmpire\Art\Generated\Models\$Model.uasset") -PathType Leaf)) { throw "Model proof incomplete: $Model" }
}
Write-Host "Models imported: $($Result.art.models.Count)/5; materials: $($Result.art.materials.Count); audio: $($Result.art.sounds.Count) imported, $($Result.missing_sounds) missing"
if ($Result.missing_models -gt 0) { Write-Warning 'Some models could not be imported. Native fallback shapes are active. Inspect Saved\MarketBootstrap.json and BootstrapEditor.log.' }
if ($Result.missing_sounds -gt 0) { Write-Warning 'Some audio sources could not be imported. Inspect the bootstrap log.' }
Write-Host '[3/3] Build and native level generation completed. Play In Editor validation is still required.'
Write-Host "Project: $Project"
if ($OpenEditor) { Start-Process -FilePath $Gui -ArgumentList @(('"' + $Project + '"'),'/Game/MarketEmpire/Maps/StoreV02') }
