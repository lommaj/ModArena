param([string]$EngineRoot = "$HOME\Epic Games\UE_5.9", [switch]$Test)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$project = Join-Path $PSScriptRoot 'ModArena.uproject'
$models = Join-Path $PSScriptRoot 'Content\Characters'
if (!(Test-Path $models)) {
    Copy-Item "$EngineRoot\Templates\TemplateResources\High\Characters\Content" $models -Recurse
}
New-Item -ItemType Directory -Force Intermediate,Saved | Out-Null
$env:TMP = "$PSScriptRoot\Intermediate"
$env:TEMP = $env:TMP
& "$EngineRoot\Engine\Build\BatchFiles\Build.bat" ModArenaEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE "-UbaRootDir=$PSScriptRoot\Intermediate\UBA"
if ($LASTEXITCODE) { throw "Build failed ($LASTEXITCODE)" }
if ($Test) {
    $log = "$PSScriptRoot\Saved\Coverage.log"
    & "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $project -game -nullrhi -nosound -unattended -nop4 -NoSplash -NoLiveCoding -LabTest -NoShaderCompile "-AbsLog=$log"
    if ($LASTEXITCODE -or !(Select-String 'LAB test complete' $log -Quiet) -or (Select-String 'Error: LAB|Fatal error|Ensure condition failed' $log -Quiet)) { throw "Check $log" }
    Select-String 'LogTemp: Display: LAB' $log | ForEach-Object Line
}
