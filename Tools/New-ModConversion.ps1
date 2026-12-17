#requires -Version 7.4
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Recipe,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [ValidatePattern('\A([0-9]|1[0-5])\z')][string]$Switches='0',
    [string]$ModsRoot=(Join-Path $PSScriptRoot '..\Mods')
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'ModConversion.ps1')
$bundle=Get-ArenaConversion $Recipe $ModsRoot ([int]$Switches)
$folder=(New-Item -ItemType Directory -Path $OutputDirectory).FullName
foreach($entry in $bundle.files.GetEnumerator()){
    $path=Join-Path $folder $entry.Key
    $null=[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path))
    $stream=[IO.File]::Open($path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    try {$stream.Write([Text.Encoding]::UTF8.GetBytes($entry.Value))} finally {$stream.Dispose()}
}
$bundle.plan | ConvertTo-Json -Depth 5
