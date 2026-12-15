# Run from an editor-closed checkout with the UE template dependency installed.
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$work=Join-Path $root 'Saved\RigForge'
$target=Join-Path $root 'Content\Rigs\Courier\SK_Courier.uasset'
if(Test-Path -LiteralPath $target){throw "Existing rig at $target. Run on a fresh checkout to generate a new one."}
if(!(Test-Path -LiteralPath "$root\Content\Characters\Mannequins\Meshes\SKM_Manny_Simple.uasset")){
    throw 'Install the UE 5.9 High Characters template in Content/Characters first.'
}
$engine=Join-Path $EngineRoot 'Engine'
$python=Join-Path $engine 'Binaries\ThirdParty\Python3\3.13\Win64\python.exe'
if(!(Test-Path -LiteralPath $python)){throw "Missing UE Python at $python"}
& "$PSScriptRoot\BuildBridge.ps1" -EngineRoot $EngineRoot
& "$PSScriptRoot\RunEditor.ps1" -Step ExportPose -EngineRoot $EngineRoot
$originalPath=$env:Path
Push-Location $work
try {
    $env:Path="$engine\Binaries\ThirdParty\FBX\2020.2\Win64;$originalPath"
    & .\RigBridge.exe
    if($LASTEXITCODE){throw 'Could not extract the reference transforms'}
    & $python "$PSScriptRoot\Courier.py"
    if($LASTEXITCODE){throw 'Could not construct the suit'}
    & $python "$PSScriptRoot\CheckSource.py"
    if($LASTEXITCODE){throw 'Suit source validation failed'}
    & .\RigBridge.exe build
    if($LASTEXITCODE){throw 'FBX export failed'}
}finally{
    $env:Path=$originalPath
    Pop-Location
}
& "$PSScriptRoot\RunEditor.ps1" -Step ImportRig -EngineRoot $EngineRoot
if(!(Test-Path -LiteralPath $target)){throw 'Courier asset missing after import'}
"Generated $target"
