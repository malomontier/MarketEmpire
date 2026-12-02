[CmdletBinding()]
param([string]$EngineRoot = "C:\Program Files\Epic Games\UE_5.8")
$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$Project = Join-Path $Root 'MarketEmpire.uproject'
$Editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Report = Join-Path $Root 'Saved\AutomationReports'
$Log = Join-Path $Root 'Saved\Automation.log'
if (!(Test-Path -LiteralPath $Editor)) { throw "Missing editor: $Editor" }
if (!(Test-Path -LiteralPath (Join-Path $Root 'Content\MarketEmpire\Maps\StoreV02.umap'))) { throw 'Run Initialize-Windows.ps1 first.' }
$Run = Join-Path $Report ([DateTime]::UtcNow.ToString('yyyyMMddTHHmmssfffZ'))
New-Item -ItemType Directory -Path $Run -Force | Out-Null
& $Editor $Project '/Game/MarketEmpire/Maps/StoreV02' '-ExecCmds=Automation RunTests MarketEmpire' '-TestExit=Automation Test Queue Empty' "-ReportExportPath=$Run" -unattended -nopause -nosplash -nullrhi -stdout -FullStdOutLogOutput "-abslog=$Log"
if ($LASTEXITCODE -ne 0) { throw "Unreal automation returned $LASTEXITCODE. See $Log" }
$Index = Join-Path $Run 'index.json'
if (!(Test-Path -LiteralPath $Index)) { throw "Missing test report: $Index" }
$Data = Get-Content -LiteralPath $Index -Raw | ConvertFrom-Json
$Tests = @($Data.tests | Where-Object { $_.fullTestPath -like 'MarketEmpire.*' })
if ($Tests.Count -lt 2 -or @($Tests | Where-Object { $_.state -ne 'Success' }).Count -gt 0) { throw "Missing or failing MarketEmpire tests: $Index" }
Write-Host "Automation passed: $Index"
