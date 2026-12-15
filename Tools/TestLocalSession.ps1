param([string]$EngineRoot="$HOME\Epic Games\UE_5.9",[ValidateRange(1024,65535)][int]$Port=17864,[switch]$Stress,[switch]$Stats,
    [switch]$Directory,[ValidateRange(0,15)][int]$Switches=0,
    [ValidateSet('DM','TDM','CTF','INSTAGIB','FREEZE','INSTAFREEZE','SALTRUN')][string]$Mode='DM',
    [ValidateSet('Foundry','PumpHouse','Spillway','Sunlock','Cableworks','Saltworks')][string]$Arena='Foundry')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$env:TMP="$root\Intermediate"
$env:TEMP=$env:TMP
$teams=$Mode -notin @('DM','INSTAGIB')
if($teams -and $Stress){throw 'Stress scenario requires the Deathmatch profile'}
$class=if($Mode -eq 'SALTRUN'){'SaltRunMode'}else{'ArenaMode'}
if(($Mode -eq 'SALTRUN') -ne ($Arena -eq 'Saltworks')){throw 'Use Saltworks and SALTRUN together'}
$prefix=if($teams){"Team-$Arena-$Mode"}else{'Loopback'}
$jobs=@()
$logs=@()
try {
    $roles=@('server','client1','client2')
    if($Mode -in @('FREEZE','INSTAFREEZE')){$roles+='client3'}
    if($Stress){$roles+='return'}
    foreach($role in $roles){
        if($role -eq 'return'){
            $timeout=(Get-Date).AddSeconds(50)
            while((Get-Date) -lt $timeout -and !($jobs[1].HasExited -or $jobs[2].HasExited)){Start-Sleep -Milliseconds 500}
            Start-Sleep -Seconds 2
        }
        $log="$root\Saved\$prefix-$role.log"
        $logs+=$log
        $session=if($role -eq 'server'){
            "/Engine/Maps/Entry?game=/Script/ModArena.$($class)?Arena=$($Arena)?Mode=$($Mode)?Practice=$(if($teams -or $Mode -eq 'INSTAGIB'){0}else{1}) -server -port=$Port"
        }else{"127.0.0.1:$Port -game"}
        $argsList="""" + "$root\ModArena.uproject" + """ $session -MULTIHOME=127.0.0.1 -NetProof -nullrhi -unattended -nosound -NoShaderCompile -NoLiveCoding -nop4 -NoSplash -NoSteam -ExecCmds=""t.MaxFPS 120"" -AbsLog=""$log"""
        if($Arena -in @('Sunlock','Cableworks')){$argsList+=' -FortressCheck'}
        if($Mode -eq 'SALTRUN'){$argsList+=' -SaltworksCheck'}
        if($role -eq 'server'){
            $argsList+=" -ArenaSwitches=$Switches"
            if($Directory){$argsList+=' -ArenaDirectory -ArenaMaxPlayers=8'}
        }
        $argsList+=" -ExpectSwitches=$Switches"
        if($Stats -and $role -eq 'server'){$argsList+=' -ArenaStats'}
        if($Stress){
            $argsList=$argsList.Replace('?Practice=1','?Practice=0')+' -SessionStress -PktLag=60 -PktLagVariance=20 -PktLoss=2'
            if($role -eq 'client1'){$argsList+=' -LowEffects'}
            if($role -eq 'client2'){Start-Sleep -Seconds 5}
            if($role -eq 'return'){$argsList+=' -ReturnProof'}
        }
        $jobs+=Start-Process -FilePath $exe -ArgumentList $argsList -WindowStyle Hidden -PassThru -WorkingDirectory $root
        if($role -eq 'server'){
            Start-Sleep -Seconds 7
            if($Directory){
                $until=(Get-Date).AddSeconds(40)
                $path="$root\Saved\Directory\$Port.json"
                $record=$null
                do{
                    Start-Sleep -Milliseconds 250
                    if((Test-Path -LiteralPath $path) -and (Get-Item -LiteralPath $path).LastWriteTime -ge $jobs[0].StartTime){
                        try{$record=Get-Content -LiteralPath $path -Raw | ConvertFrom-Json}catch{continue}
                    }
                }while(!$record.listed -and (Get-Date) -lt $until -and !$jobs[0].HasExited)
                if(!$record.listed -or $record.playlist -ne $Mode -or $record.rulesHash -notmatch '^[a-f0-9]{32}$' -or $record.switches -ne $Switches -or $record.capacity -ne 8 -or $record.map -ne $Arena){throw 'Invalid heartbeat'}
                Write-Output ($record|ConvertTo-Json -Compress)
            }
        }
    }
    $end=(Get-Date).AddSeconds(105)
    while((Get-Date) -lt $end -and ($jobs|Where-Object {!$_.HasExited})){Start-Sleep -Milliseconds 750}
    for($i=0;$i -lt $jobs.Count;$i++){
        $log=$logs[$i]
        $expect=if($i -eq 0){'SESSION server complete'}elseif($Stress -and $i -lt 3){'SESSION client complete|SESSION client reconnecting'}else{'SESSION client complete'}
        if(!$jobs[$i].HasExited -or $jobs[$i].ExitCode -ne 0 -or !(Select-String $expect $log -Quiet) -or
           (Select-String 'Error: SESSION|Fatal error|Ensure condition failed' $log -Quiet)){throw "Check $log"}
        Select-String $expect $log|ForEach-Object Line
    }
    if($Stress -and !(Select-String 'SESSION reconnect verified' $logs[0] -Quiet)){throw 'Reconnect check failed.'}
    if($Directory -and (Get-Content -LiteralPath $path -Raw | ConvertFrom-Json).listed){throw 'Server did not unlist'}
    if($teams -and !(Select-String "SESSION team verified $Arena $Mode" $logs[0] -Quiet)){throw 'Missing team agreement'}
    if($Arena -in @('Sunlock','Cableworks')){
        foreach($log in $logs){
            if(!(Select-String "FORTRESS check $Arena total=\d+ failed=0" $log -Quiet)){throw "Check fortress geometry in $log"}
        }
    }
    if($Mode -eq 'SALTRUN'){
        foreach($log in $logs){
            if(!(Select-String "SALTWORKS check .*failed=0" $log -Quiet)){throw "Check Saltworks geometry in $log"}
        }
    }
    if($Stats){
        $id=(Select-String 'STATS session=([0-9A-Fa-f]{32})' $logs[0]).Matches.Groups[1].Value
        if(!$id -or !(Select-String 'STATS finished events=\d+ dropped=0' $logs[0] -Quiet)){throw 'Missing stats or dropped events'}
        & "$root\Tools\TestMatchEvents.ps1" -Path "$root\Saved\Stats\$id.jsonl" -Stress:$Stress -Mode $Mode
    }elseif(Select-String 'STATS session=' $logs[0] -Quiet){throw 'Unexpected event stream'}
} finally {
    foreach($j in $jobs){if(!$j.HasExited){Stop-Process -InputObject $j}}
}
