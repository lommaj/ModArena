#requires -Version 7.4
[CmdletBinding()]
param([string]$EngineRoot="$HOME/Epic Games/UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$folder="$root/Saved/Workshop/$(Get-Date -Format yyyyMMdd-HHmmss)-$PID"
foreach($map in '2Fort','Dustbowl'){
    $mode=if($map -eq '2Fort'){'CTF'}else{'AD'}
    $url="/Engine/Maps/Entry?game=/Script/ModArena.RelayMode?Arena=$($map)?Profile=Foundry?Mode=$($mode)?Practice=0?Switches=0?Target=3?TimeLimit=600?Front=Match"
    $dest=(New-Item -ItemType Directory -Path "$folder/$map").FullName
    $log="$dest/run.log"
    Write-Output $log
    & "$EngineRoot/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$root/ModArena.uproject" $url -game -WorkshopCheck -NoTeamBots -nullrhi -NoShaderCompile -nosound -unattended -nop4 -NoSteam -NoMessaging -NoSplash -NoLiveCoding -DisablePlugins=ModelContextProtocol '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False' "-UserDir=$dest" "-AbsLog=$log" '-ExecCmds=Automation RunTests ModArena.Fortress.Workshop' '-TestExit=Automation Test Queue Empty' *> "$dest/stdout.txt"
    $code=$LASTEXITCODE
    $text=Get-Content $log -Raw
    if($code -or $text -notmatch 'Result=\{Success\} Name=\{Workshop\}' -or $text -match 'Ensure condition failed|Fatal error'){
        (Select-String -Path $log -Pattern 'Error:|Fatal error|Ensure condition'|Select-Object -First 10).Line
        throw "$map Workshop failed"
    }
    Write-Output "$map Workshop passed"
}
