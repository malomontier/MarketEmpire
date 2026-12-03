[CmdletBinding()]
param([string]$EngineRoot = (Join-Path $env:ProgramFiles 'Epic Games/UE_5.8'))
$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$Project = Join-Path $Root 'MarketEmpire.uproject'
$Editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Report = Join-Path $Root 'Saved\AutomationReports'
if (!(Test-Path -LiteralPath $Editor)) { throw "Missing editor: $Editor" }
if (!(Test-Path -LiteralPath (Join-Path $Root 'Content\MarketEmpire\Maps\StoreV02.umap'))) { throw 'Run Initialize-Windows.ps1 first.' }
$Passage = [DateTime]::UtcNow.ToString('yyyyMMddTHHmmssfffZ')
$Run = Join-Path $Report $Passage
$UserDirectory = "Saved/QA/Automation-$Passage"
$Log = Join-Path $Root "$UserDirectory/Saved/Logs/Automation.log"
New-Item -ItemType Directory -Path $Run | Out-Null
New-Item -ItemType Directory -Path (Split-Path -Parent $Log) | Out-Null
# Les smoke tests du moteur comparent leurs messages et leurs nombres à des littéraux anglais.
& $Editor $Project '/Game/MarketEmpire/Maps/StoreV02' "-UserDir=$UserDirectory" -culture=en '-ExecCmds=Automation RunTests MarketEmpire' '-TestExit=Automation Test Queue Empty' "-ReportExportPath=$Run" -unattended -nopause -nosplash -nullrhi -stdout -FullStdOutLogOutput "-abslog=$Log"
if ($LASTEXITCODE -ne 0) { throw "Unreal automation returned $LASTEXITCODE. See $Log" }
$Index = Join-Path $Run 'index.json'
if (!(Test-Path -LiteralPath $Index)) { throw "Missing test report: $Index" }
$Data = Get-Content -LiteralPath $Index -Raw | ConvertFrom-Json
$Tests = @($Data.tests | Where-Object { $_.fullTestPath -like 'MarketEmpire.*' })
if ($Tests.Count -lt 2 -or @($Tests | Where-Object { $_.state -ne 'Success' }).Count -gt 0) { throw "Missing or failing MarketEmpire tests: $Index" }
& (Join-Path $PSScriptRoot 'Clear-QAIntermediate.ps1') -RunDirectory (Join-Path $Root $UserDirectory)
Write-Host "Automation passed: $Index"
