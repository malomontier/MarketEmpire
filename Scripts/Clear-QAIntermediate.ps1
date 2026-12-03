[CmdletBinding()]
param([Parameter(Mandatory)][string]$RunDirectory)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$saved = Join-Path $root 'Saved'
$qa = Join-Path $saved 'QA'
$run = (Resolve-Path -LiteralPath $RunDirectory).Path
if ((Split-Path -Parent $run) -ne $qa) {
    throw "Le passage doit se trouver directement dans $qa."
}

$cache = Join-Path $run 'Intermediate'
foreach ($directory in @($saved, $qa, $run)) {
    if ((Get-Item -LiteralPath $directory -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw "Nettoyage refusé pour le lien $directory."
    }
}
if (!(Test-Path -LiteralPath $cache -PathType Container)) { return }
if (((Get-Item -LiteralPath $cache -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) -or
    (Get-ChildItem -LiteralPath $cache -Force -Recurse -Attributes ReparsePoint | Select-Object -First 1)) {
    throw "Lien inattendu dans $cache."
}
Remove-Item -LiteralPath $cache -Recurse -Force
