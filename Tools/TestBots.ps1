param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateSet('PumpHouse','Spillway')][string[]]$Map=@('PumpHouse','Spillway'),
    [ValidateSet('Normal','Hard')][string[]]$Difficulty=@('Normal','Hard'),
    [int]$Seed=7919,
    [switch]$Match,
    [ValidateSet('Foundry','Orbit')][string]$Rules='Foundry'
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$env:TMP="$root\Intermediate"
$env:TEMP=$env:TMP
foreach($layout in $Map){
    foreach($skill in $Difficulty){
        $mode=if($Match){'-BotMatch'}else{'-BotTest'}
        $expected=if($Match){"BOT result map=$layout"}else{"BOT complete seed=$Seed map=$layout"}
        $log="$root\Saved\Bots$mode-$layout-$Rules-$skill-$Seed.log"
        $start=Get-Date
        & "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\ModArena.uproject" "/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=${layout}?Difficulty=${skill}?Profile=$Rules" -game $mode "-BotSeed=$Seed" -nullrhi -NoShaderCompile -NoLiveCoding -nosound -unattended -nop4 -UseFixedTimeStep -FPS=60 "-AbsLog=$log"
        if($LASTEXITCODE -or (Get-Item $log).LastWriteTime -lt $start -or !(Select-String $expected $log -Quiet) -or (Select-String 'Error: BOT|Fatal error|Ensure condition failed' $log -Quiet)){throw "Check $log"}
        Select-String 'Display: BOT ' $log |ForEach-Object Line
    }
}
