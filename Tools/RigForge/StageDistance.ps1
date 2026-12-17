param([string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$engine=Join-Path $EngineRoot 'Engine'
$python=Join-Path $engine 'Binaries\ThirdParty\Python3\3.13\Win64\python.exe'
$priorPath=$env:Path
try {
    $env:Path="$engine\Binaries\ThirdParty\FBX\2020.2\Win64;$priorPath"
    & $python "$PSScriptRoot\StageDistance.py"
    if($LASTEXITCODE){throw 'Offline Courier distance authoring failed'}
} finally {
    $env:Path=$priorPath
}
