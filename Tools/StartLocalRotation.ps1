#requires -Version 7.4
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$Config=(Join-Path $PSScriptRoot '..\Mods\local-host.json'),
    [ValidateRange(3,86400)][int]$RoundSeconds=900,
    [ValidateRange(1,100)][int]$Cycles=1
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$env:TEMP="$root\Intermediate"
$env:TMP=$env:TEMP
$settings=Get-Content -Raw -LiteralPath $Config|ConvertFrom-Json
$rotation=@(& "$PSScriptRoot\TestModsHost.ps1" -Config $Config)
$marker="$root\Saved\StopHost-$($settings.port).flag"
if(Test-Path -LiteralPath $marker){throw "Stop requested by existing file $marker"}
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
if(!(Test-Path $exe)){throw "Missing $exe"}
foreach($cycle in 1..$Cycles){
    foreach($entry in $rotation){
        if(Test-Path -LiteralPath $marker){return}
        $options=$entry.HostOptions
        if('-MULTIHOME=127.0.0.1' -notin $options){throw 'Only loopback is supported for this rehearsal.'}
        $log="$root\Saved\Rotation-$cycle-$($entry.Round).log"
        Write-Output "Round $($entry.Round) $($entry.Arena) at $($entry.JoinURL)"
        $start=Get-Date
        & $exe "$root\ModArena.uproject" @options "-ArenaRoundSeconds=$RoundSeconds" -nullrhi -NoShaderCompile -nosound -nop4 -NoLiveCoding -unattended -NoSplash "-AbsLog=$log" *> "$log.console"
        if($LASTEXITCODE -or (Get-Item $log).LastWriteTime -lt $start -or
            !(Select-String 'HOST graceful exit' $log -Quiet) -or !(Select-String $entry.RulesHash $log -Quiet) -or
            (Select-String 'Fatal error|Ensure condition failed|LogTemp: Error:' $log -Quiet)){throw "Check $log"}
        Select-String 'HOST graceful exit' $log |ForEach-Object Line
    }
}
