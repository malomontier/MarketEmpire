[CmdletBinding()]
param(
    [string]$Target = 'C:\UnrealProjects\MarketEmpire',
    [string]$EngineRoot = 'C:\Program Files\Epic Games\UE_5.8',
    [ValidateSet('2022','Auto')] [string]$CompilerFamily = 'Auto',
    [string]$CompilerVersion = '',
    [switch]$AllowLocalChanges,
    [switch]$Initialize,
    [switch]$OpenEditor
)
$ErrorActionPreference = 'Stop'
$Source = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$Target = (Resolve-Path -LiteralPath $Target).Path
if ($Source -eq $Target) { throw 'Extract the update into a SEPARATE directory first.' }
if (Get-Process UnrealEditor, UnrealEditor-Cmd -ErrorAction SilentlyContinue) { throw 'Close all Unreal Editor sessions before applying the update.' }
$Project = Join-Path $Target 'MarketEmpire.uproject'
if (!(Test-Path -LiteralPath $Project -PathType Leaf)) { throw "Not a MarketEmpire project: $Target" }
$Descriptor = Get-Content -LiteralPath $Project -Raw -Encoding UTF8 | ConvertFrom-Json
if (!(@($Descriptor.Modules | Where-Object { $_.Name -eq 'MarketEmpire' }).Count)) { throw 'Target is not the MarketEmpire project.' }
$ManifestPath = Join-Path $PSScriptRoot 'UpdateManifest.json'
$Manifest = Get-Content -LiteralPath $ManifestPath -Raw -Encoding UTF8 | ConvertFrom-Json
if ($Manifest.from -ne '0.0.1' -or $Manifest.to -ne '0.0.2') { throw 'Unexpected update manifest.' }
$Work = @(); $Conflicts = @()
foreach ($Item in $Manifest.files) {
    $Rel = [string]$Item.path
    if ([IO.Path]::IsPathRooted($Rel) -or $Rel -match '(^|[\\/])\.\.([\\/]|$)') { throw "Unsafe manifest path: $Rel" }
    $Src = Join-Path $Source $Rel; $Dst = Join-Path $Target $Rel
    if (!(Test-Path -LiteralPath $Src -PathType Leaf)) { throw "Update source missing: $Rel" }
    if ((Get-FileHash -LiteralPath $Src -Algorithm SHA256).Hash -ne $Item.sha256) { throw "Update source checksum mismatch: $Rel" }
    $Exists = Test-Path -LiteralPath $Dst -PathType Leaf
    if ($Exists) {
        $Hash = (Get-FileHash -LiteralPath $Dst -Algorithm SHA256).Hash
        if ($Hash -eq $Item.sha256) { continue }
        if (!$Item.previous_sha256 -or $Hash -ne $Item.previous_sha256) { $Conflicts += $Rel }
    }
    $Work += [pscustomobject]@{ relative=$Rel; source=$Src; destination=$Dst; existed=$Exists }
}
if ($Conflicts.Count -gt 0) {
    Write-Warning ('Locally modified files: ' + ($Conflicts -join ', '))
    if (!$AllowLocalChanges) { throw 'No files changed. Review these paths; if you accept replacing them after backup, rerun with -AllowLocalChanges.' }
}
if ($Work.Count -gt 0) {
    $Backup = $Target + '.backup-v001-' + (Get-Date -Format 'yyyyMMdd-HHmmssfff')
    New-Item -ItemType Directory -Path $Backup | Out-Null
    foreach ($Entry in $Work) {
        if ($Entry.existed) {
            $File = Join-Path $Backup $Entry.relative
            New-Item -ItemType Directory -Path (Split-Path -Parent $File) -Force | Out-Null
            Copy-Item -LiteralPath $Entry.destination -Destination $File
            if ((Get-FileHash -LiteralPath $File).Hash -ne (Get-FileHash -LiteralPath $Entry.destination).Hash) { throw "Backup verification failed: $($Entry.relative)" }
        }
    }
    $Saved = Join-Path $Target 'Saved'
    if (Test-Path -LiteralPath $Saved -PathType Container) {
        $Saves = @(Get-ChildItem -LiteralPath $Saved -Filter 'MarketEmpirePrototype*.json*' -File -ErrorAction SilentlyContinue)
        if ($Saves.Count -gt 0) {
            $SaveBackup = Join-Path $Backup 'Saved'; New-Item -ItemType Directory -Path $SaveBackup -Force | Out-Null
            foreach ($File in $Saves) { Copy-Item -LiteralPath $File.FullName -Destination $SaveBackup }
        }
    }
    Copy-Item -LiteralPath $ManifestPath -Destination (Join-Path $Backup 'UpdateManifest.json')
    @($Work | Select-Object relative,existed) | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $Backup 'BackupIndex.json') -Encoding UTF8
    $Applied = @()
    try {
        foreach ($Entry in $Work) {
            New-Item -ItemType Directory -Path (Split-Path -Parent $Entry.destination) -Force | Out-Null
            $Applied += $Entry
            Copy-Item -LiteralPath $Entry.source -Destination $Entry.destination -Force
            if ((Get-FileHash -LiteralPath $Entry.source).Hash -ne (Get-FileHash -LiteralPath $Entry.destination).Hash) { throw "Copy verification failed: $($Entry.relative)" }
        }
    } catch {
        foreach ($Entry in $Applied) {
            if ($Entry.existed) { Copy-Item -LiteralPath (Join-Path $Backup $Entry.relative) -Destination $Entry.destination -Force }
            elseif (Test-Path -LiteralPath $Entry.destination -PathType Leaf) { Remove-Item -LiteralPath $Entry.destination -Force }
        }
        throw
    }
    Write-Host "Updated $($Work.Count) files. Backup: $Backup"
} else { Write-Host 'The v0.0.2 source update is already installed.' }
Write-Host 'Existing Unreal maps, imported assets, plugins, Git and saved games were not replaced.'
if ($Initialize -or $OpenEditor) {
    & (Join-Path $Target 'Scripts\Initialize-Windows.ps1') -EngineRoot $EngineRoot -CompilerFamily $CompilerFamily -CompilerVersion $CompilerVersion -OpenEditor:$OpenEditor
}
