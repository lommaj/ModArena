#requires -Version 7.4
[CmdletBinding()]
param([switch]$Render)
$ErrorActionPreference='Stop'
$pair=Get-Content -LiteralPath "$PSScriptRoot\..\pair.json" -Raw | ConvertFrom-Json -AsHashtable
& "$PSScriptRoot\TestLifecycle.ps1" @pair -Review:(!$Render) -Render:$Render
