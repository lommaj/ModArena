param([string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$env:TMP="$root\Intermediate"
$env:TEMP=$env:TMP
foreach($profileName in 'Foundry','Orbit'){
    $log="$root\Saved\Switch-$profileName.log"
    $map="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=Foundry?Profile=$($profileName)?Practice=1?Switches=32"
    & "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\ModArena.uproject" $map -game -nullrhi -NoShaderCompile -NoSplash -NoLiveCoding -SwitchTest -unattended -nop4 -nosound -UseFixedTimeStep -FPS=120 "-AbsLog=$log"
    $summary=@(Select-String 'SWITCH ran' $log)
    if($LASTEXITCODE -or $summary.Count -ne 4 -or !(Select-String 'SWITCH complete' $log -Quiet) -or
       (Select-String 'Error: SWITCH|Fatal error|Ensure condition failed' $log -Quiet)){
        Select-String 'Error: SWITCH' $log | ForEach-Object Line
        throw "Check $log"
    }
    $summary|ForEach-Object Line
}
