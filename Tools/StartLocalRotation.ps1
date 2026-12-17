#requires -Version 7.4
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$ServerBinary,
    [switch]$SourceRelease59,
    [string]$Config=(Join-Path $PSScriptRoot '..\Mods\local-host.json'),
    [ValidateRange(3,86400)][int]$RoundSeconds=900,
    [ValidateRange(1,100)][int]$Cycles=1
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$env:TEMP="$root\Intermediate"
$env:TMP=$env:TEMP
$settings=Get-Content -Raw -LiteralPath $Config|ConvertFrom-Json
$gameRoot=$root
$project=@("$root\ModArena.uproject")
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
if($ServerBinary){
    $server=Get-Item -LiteralPath $ServerBinary
    if($server.Name -ne 'ModArenaServer.exe' -or $server.Directory.Name -ne 'Win64'){throw 'Select the staged Win64 ModArenaServer.exe'}
    $exe=$server.FullName
    $gameRoot=$server.Directory.Parent.Parent.FullName
    $project=@()
}
if($SourceRelease59 -and !$ServerBinary){throw 'SourceRelease59 requires the matching staged 5.9 server.'}
$rotation=@(& "$PSScriptRoot\TestModsHost.ps1" -Config $Config -ModsRoot "$gameRoot\Mods")
$marker="$gameRoot\Saved\StopHost-$($settings.port).flag"
if(Test-Path -LiteralPath $marker){throw "Stop requested by existing file $marker"}
if(!(Test-Path $exe)){throw "Missing $exe"}
foreach($cycle in 1..$Cycles){
    foreach($entry in $rotation){
        if(Test-Path -LiteralPath $marker){return}
        $options=$entry.HostOptions
        if($SourceRelease59){$options+='-networkversionoverride=61469031'}
        if('-MULTIHOME=127.0.0.1' -notin $options){throw 'Only loopback is supported for this rehearsal.'}
        $log="$root\Saved\Rotation-$cycle-$($entry.Round).log"
        Write-Output "Round $($entry.Round) $($entry.Arena) at $($entry.JoinURL)"
        $start=Get-Date
        $params=$project+$options+@("-ArenaRoundSeconds=$RoundSeconds",'-nullrhi','-NoShaderCompile','-nosound','-nop4','-NoLiveCoding','-unattended','-NoSplash',"-AbsLog=$log")
        $quoted=($params|ForEach-Object {'"'+$_+'"'}) -join ' '
        $child=Start-Process -FilePath $exe -ArgumentList $quoted -WindowStyle Hidden -PassThru -WorkingDirectory $root
        if(!$child.WaitForExit(($RoundSeconds+100)*1000)){
            if(!$child.HasExited){Stop-Process -InputObject $child}
            throw "Host timeout. Check $log"
        }
        if($child.ExitCode -or (Get-Item $log).LastWriteTime -lt $start -or
            !(Select-String 'HOST graceful exit' $log -Quiet) -or !(Select-String $entry.RulesHash $log -Quiet) -or
            (Select-String 'Fatal error|Ensure condition failed|LogTemp: Error:' $log -Quiet)){throw "Check $log"}
        $markerText="HOST graceful exit map=$($entry.Arena) reason=rotation"
        if(!(Select-String -SimpleMatch $markerText -LiteralPath $log -Quiet) -and !(Select-String 'HOST graceful exit .*reason=operator' $log -Quiet)){
            throw "Expected $markerText in $log"
        }
        if($entry.Arena -eq 'Saltworks' -and !(Select-String 'FLOW server phase=Lobby cause=Start serial=1 seconds=0' $log -Quiet)){
            throw 'Salt Run did not start in the lobby.'
        }
        Select-String 'HOST graceful exit' $log |ForEach-Object Line
    }
}
