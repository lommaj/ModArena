#requires -Version 7.4
# Compare cooked Windows game packages to the frozen sources. The editor-only
# subset of the mannequin template is intentionally absent from the game.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [switch]$CrestRooms,
    [switch]$GearRooms,
    [switch]$EchoRooms,
    [switch]$CircuitFix,
    [switch]$FallRooms,
    [switch]$SaltSix,
    [switch]$RelayFour,
    [switch]$Finishes,
    [switch]$Grip
)
$ErrorActionPreference='Stop'
$snapshots=@{CrestRooms=$CrestRooms;GearRooms=$GearRooms;EchoRooms=$EchoRooms;CircuitFix=$CircuitFix;FallRooms=$FallRooms;SaltSix=$SaltSix;RelayFour=$RelayFour;Finishes=$Finishes;Grip=$Grip}
$expected=@(& "$PSScriptRoot\TestArtInventory.ps1" -ContentRoot "$PackageRoot\Project\Content" -ListPackages @snapshots)
$pak="$PackageRoot\Archive\Windows\ModArena\Content\Paks\ModArena-Windows.utoc"
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealPak.exe"
$rows=& $exe -List $pak 2>&1
if($LASTEXITCODE){throw "Could not list the Windows container $pak"}
$packages=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
foreach($line in $rows){
    if($line -cmatch 'ModArena/Content/([^"]+\.uasset)" offset: \d+, size: [1-9]\d* bytes, hash: [a-f0-9]+'){
        if(!$packages.Add($Matches[1])){throw "Duplicate cooked package $($Matches[1])"}
    }
}
$rig=Get-Content -LiteralPath "$PackageRoot\Project\Source\ModArena\LabRigProfile.h" -Raw
$motion=@([regex]::Matches($rig,'"/Game/(Characters/Mannequins/[^"]+)"')|ForEach-Object {$_.Groups[1].Value+'.uasset'})
if($motion.Count -lt 8){throw 'Missing template meshes or animation references'}
$required=@($expected|Where-Object Source -ne EpicTemplate|ForEach-Object Package)+$motion+
    @('Characters/Mannequins/Meshes/SK_Mannequin.uasset','Characters/Mannequins/Rigs/PA_Mannequin.uasset')
$missing=@($required|Where-Object {!$packages.Contains($_)})
if($missing.Count){throw "Absent cooked assets $($missing -join ', ')"}
[pscustomobject]@{
    input=$expected.Count
    cooked=@($expected|Where-Object {$packages.Contains($_.Package)}).Count
    projectArt=$required.Count-$motion.Count-2
    requiredTemplate=$motion.Count+2
    containerSHA256=(Get-FileHash -LiteralPath $pak).Hash
}
