param([string]$EngineRoot="$HOME\Epic Games\UE_5.9",[ValidateRange(1024,65535)][int]$Port=17864,[switch]$Stress,[switch]$Stats,
    [switch]$SaltThrows,[switch]$ThrowDelay,[switch]$SaltReloads,[switch]$RenderSalt,[string]$SaltServerProject,
    [switch]$Salt720p120,[switch]$SaltFrames,[switch]$SaltReloadFilm,
    [ValidateSet(720,960,1920)][int]$SaltFrameWidth=960,
    [switch]$PulseProof,[switch]$PulseDelay,[switch]$RenderPulse,
    [string]$ServerBinary,[string]$ClientProject,[string]$ClientBinary,[switch]$SourceRelease59,
    [switch]$Directory,[switch]$RuleProof,[switch]$JumpProof,[switch]$DmProof,[switch]$Handoff,[switch]$SpectatorGear,[switch]$SaltExitProof,[switch]$SaltStock,[switch]$RelayCrew,[switch]$Relay,[ValidateRange(0,15)][int]$Switches=0,
    [ValidateSet('DM','TDM','CTF','INSTAGIB','FREEZE','INSTAFREEZE','INSTAFREEZECTF','SALTRUN')][string]$Mode='DM',
    [ValidateSet('Foundry','PumpHouse','Spillway','Sunlock','Cableworks','Saltworks')][string]$Arena='Foundry',
    [switch]$SaltMolotov)
$ErrorActionPreference='Stop'
if($ThrowDelay -and !$SaltThrows){throw 'ThrowDelay requires SaltThrows'}
if($SaltMolotov -and !$SaltThrows){throw 'SaltMolotov requires SaltThrows'}
$saltProof=$SaltThrows -or $SaltReloads
if($Salt720p120){$RenderSalt=$true}
if($PSBoundParameters.ContainsKey('SaltFrameWidth') -and (!$SaltReloadFilm -or $Salt720p120)){
    throw 'SaltFrameWidth selects a 540p reload film. Use SaltReloadFilm without Salt720p120.'
}
if($SaltReloadFilm){$SaltFrames=$true}
if($SaltFrames -and (!$RenderSalt -or !$SaltReloads -or $ClientBinary)){throw 'SaltFrames needs editor clients with RenderSalt and SaltReloads'}
if($RenderSalt -and !$saltProof){throw 'RenderSalt requires SaltThrows or SaltReloads'}
if($saltProof -and ($Mode -ne 'SALTRUN' -or $Arena -ne 'Saltworks' -or $Handoff -or $Stats -or ($SaltThrows -and $SaltReloads))){
    throw 'Select one Saltworks SALTRUN two-client check without the fixed stats fixture'
}
$root=Split-Path $PSScriptRoot -Parent
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$env:TMP="$root\Intermediate"
$env:TEMP=$env:TMP
$teams=$Mode -notin @('DM','INSTAGIB')
if($SaltStock -and (!$Stats -or $Handoff -or $Mode -ne 'SALTRUN' -or $Arena -ne 'Saltworks' -or $ServerBinary)){throw 'SaltStock requires Saltworks SALTRUN editor with Stats'}
if($Handoff -and $Mode -notin @('CTF','FREEZE','INSTAFREEZE','SALTRUN')){throw 'Select CTF, Salt Run or Freeze Tag for handoff'}
if($SpectatorGear -and (!$Handoff -or $Mode -ne 'SALTRUN' -or $ClientProject -or $ClientBinary -or $ServerBinary)){throw 'SpectatorGear needs an editor Saltworks SALTRUN handoff'}
# The two-round deathmatch proof checks a destructible pane on both clients.
if($DmProof -and !$PSBoundParameters.ContainsKey('Arena')){$Arena='PumpHouse'}
if($DmProof -and $Arena -notin @('PumpHouse','Spillway','Saltworks')){throw 'Choose a map with breakable glass for -DmProof (PumpHouse or Spillway).'}
if($DmProof -and ($Mode -ne 'DM' -or $Stress -or $Stats)){throw 'Use a plain DM session for the two-round check'}
if($JumpProof -and ($Mode -ne 'TDM' -or $Arena -ne 'Foundry')){throw 'Use the Foundry TDM jump lane'}
if($teams -and $Stress){throw 'Stress scenario requires the Deathmatch profile'}
if($RelayCrew -and (!$Relay -or $ServerBinary)){throw 'RelayCrew requires editor Relay'}
if($Relay -and ($Arena -notin 'Sunlock','Cableworks' -or $Mode -ne 'CTF' -or $Handoff)){throw 'Relay requires a standard fortress CTF session'}
$class=if($Relay){'RelayMode'}elseif($Mode -eq 'SALTRUN'){'SaltRunMode'}else{'ArenaMode'}
if(($Mode -eq 'SALTRUN') -ne ($Arena -eq 'Saltworks')){throw 'Use Saltworks and SALTRUN together'}
$prefix=if($DmProof){"Deathmatch-$Arena"}elseif($Handoff){"Handoff-$Arena-$Mode"}elseif($teams){"Team-$Arena-$Mode"}else{'Loopback'}
$project="$root\ModArena.uproject"
$serverSaved="$root\Saved"
if($Mode -eq 'INSTAFREEZECTF'){
    if($Arena -ne 'Foundry' -or $Stats){throw 'Use the editor Foundry route for InstaFreeze CTF without the fixed Stats fixture'}
    $PulseProof=$true
}
if($PulseDelay -or $RenderPulse){$PulseProof=$true}
if($PulseProof){
    if($ClientBinary -or $ClientProject -or $ServerBinary -or $Stress -or $Handoff -or $SpectatorGear -or $Directory -or
       $Mode -notin 'INSTAGIB','INSTAFREEZE','INSTAFREEZECTF','FREEZE'){throw 'Use an isolated editor session for the instant and freeze checks'}
    $pulseDir=New-Item -ItemType Directory -Path "$root\Saved\PulseDelivery\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID-$Mode"
    $serverSaved="$pulseDir\server\Saved"
    $prefix="PulseDelivery\$($pulseDir.Name)\Game"
    Write-Host "Pulse delivery $pulseDir"
}
if($ServerBinary){
    $binary=Get-Item -LiteralPath $ServerBinary
    if($binary.Name -ne 'ModArenaServer.exe' -or $binary.Directory.Name -ne 'Win64'){throw 'Select the staged Win64 ModArenaServer.exe'}
    $serverSaved=Join-Path $binary.Directory.Parent.Parent.FullName 'Saved'
    $prefix="Standalone-$Arena-$Mode"
}
if($ClientBinary){
    $clientFile=Get-Item -LiteralPath $ClientBinary
    if($ClientProject -or $clientFile.Name -ne 'ModArena.exe' -or $clientFile.Directory.Name -ne 'Win64'){throw 'Choose a client project or staged Win64 binary'}
}
if($SourceRelease59 -and !$ServerBinary){throw 'Use this release setting only for the matching 5.9.0 source server'}
if($ClientProject){$project=(Resolve-Path -LiteralPath $ClientProject).Path}
if($SaltServerProject){
    if(!$saltProof -or !$ClientBinary -or $ServerBinary){throw 'A snapshot server requires packaged Saltworks clients'}
    $project=(Resolve-Path -LiteralPath $SaltServerProject).Path
}
if($saltProof){
    $case=if($SaltReloads){'reload'}elseif($SaltMolotov){'molotov'}elseif($ThrowDelay){'delay'}else{'throw'}
    $saltDir=New-Item -ItemType Directory -Path "$root\Saved\SaltDelivery\$(Get-Date -Format yyyyMMdd-HHmmss-fff)-$PID-$case"
    $prefix="SaltDelivery\$($saltDir.Name)\Game"
    Write-Output "Salt delivery $($saltDir.FullName)"
}
$jobs=@()
$logs=@()
try {
    $roles=@('server','client1','client2')
    if($Handoff -or $Mode -in @('FREEZE','INSTAFREEZE','INSTAFREEZECTF')){$roles+='client3'}
    if($Stress -or $Handoff){$roles+='return'}
    foreach($role in $roles){
        if($role -eq 'return'){
            $timeout=(Get-Date).AddSeconds(50)
            while((Get-Date) -lt $timeout -and !($jobs | Select-Object -Skip 1 | Where-Object HasExited)){Start-Sleep -Milliseconds 500}
            Start-Sleep -Seconds 2
        }
        $log="$root\Saved\$prefix-$role.log"
        $logs+=$log
        $session=if($role -eq 'server'){
            "/Engine/Maps/Entry?game=/Script/ModArena.$($class)?Arena=$($Arena)?Mode=$($Mode)?Practice=$(if($teams -or $Mode -eq 'INSTAGIB'){0}else{1}) -server -port=$Port"
        }else{"127.0.0.1:$Port -game"}
        $program=$exe
        $commandLine='"'+$project+'" '
        if($role -eq 'server' -and $ServerBinary){
            $program=$binary.FullName
            $commandLine=''
            # The GitHub release has an unnumbered Build.version. Pin just this known release pair.
            if($SourceRelease59){$session+=' -networkversionoverride=61469031'}
        }elseif($role -ne 'server' -and $ClientBinary){
            $program=$clientFile.FullName
            $commandLine=''
        }
        $argsList=$commandLine+"$session -MULTIHOME=127.0.0.1 -NoMessaging -NetProof -nullrhi -unattended -nosound -NoShaderCompile -NoLiveCoding -nop4 -NoSplash -NoSteam -ExecCmds=""t.MaxFPS 120"" -AbsLog=""$log"""
        if($program -eq $exe){
            $argsList+=' -DisablePlugins=ModelContextProtocol -ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False'
        }
        if($PulseProof){
            $argsList+=' -PulseProof -FORCELOGFLUSH -UserDir="'+$pulseDir.FullName+'\'+$role+'"'
            if($PulseDelay){$argsList+=' -PktLag=60 -PktLagVariance=15'}
            if($role -eq 'client1'){$argsList+=' -LowEffects'}
            if($RenderPulse -and $role -ne 'server'){
                $argsList=$argsList.Replace('-nullrhi','-RenderOffscreen -d3d12 -windowed -ForceRes -ResX=960 -ResY=540').Replace('-NoShaderCompile','')
            }
        }
        if($SpectatorGear){
            $argsList+=' -SpectatorGear -FORCELOGFLUSH'
            if($role -eq 'server'){$serverSaved="$root\Saved\SaltGear\$PID-server\Saved"}
            if($role -eq 'server'){$argsList=$argsList.Replace('?Practice=0','?Practice=0?Front=Match')}
            $argsList+=' -UserDir="'+$root+'\Saved\SaltGear\'+$PID+'-'+$role+'"'
        }
        if($Arena -in @('Sunlock','Cableworks')){$argsList+=' -FortressCheck'}
        if($DmProof){$argsList=$argsList.Replace('?Practice=1','?Practice=0')+' -DmProof';if($role -eq 'client1'){$argsList+=' -LowEffects'}}
        if($JumpProof){$argsList+=' -JumpProof -PktLag=60 -PktLagVariance=20 -PktLoss=2'}
        if($Handoff){
            $argsList+=' -TeamHandoff'
            if($role -eq 'return'){$argsList+=' -ReturnProof'}
        }
        if($Mode -eq 'SALTRUN'){$argsList+=' -SaltworksCheck'}
        if($SaltExitProof -and $role -ne 'server'){$argsList+=' -SaltExitProof'}
        if($role -eq 'server'){
            $argsList+=" -ArenaSwitches=$Switches"
            # The score fixture expects exactly one victim. A Foundry bot
            # stands behind client two and a piercing Lance can hit both.
            if($Mode -eq 'INSTAGIB'){$argsList+=' -HumansOnly'}
            if($RuleProof){$argsList+=' -RuleProof'}
            if($Directory){$argsList+=' -ArenaDirectory -ArenaMaxPlayers=8'}
        }
        $argsList+=" -ExpectSwitches=$Switches"
        if($RelayCrew -and $role -eq 'server'){$argsList+=' -RelayCrew'}
        if($saltProof){
            if($SaltReloads -and $role -eq 'server'){
                $argsList=$argsList.Replace('?Practice=0','?Practice=0?Front=Match')
                if($SaltFrames){$argsList+=' -SaltFrameLane'}
            }
            $argsList+=' -FORCELOGFLUSH -UserDir="'+$saltDir.FullName+'\'+$role+'"'
            $argsList+=if($SaltThrows){' -SaltThrowProof'}else{' -SaltReloadProof'}
            if($SaltMolotov){$argsList+=' -SaltMolotovProof'}
            if($RenderSalt -and $role -ne 'server'){
                $size=if($Salt720p120){'-ResX=1280 -ResY=720'}else{"-ResX=$SaltFrameWidth -ResY=540"}
                $argsList=$argsList.Replace(' -nullrhi '," -RenderOffscreen -d3d12 -windowed -ForceRes $size ").Replace('-NoShaderCompile','')
                if(!$Salt720p120){$argsList=$argsList.Replace('t.MaxFPS 120','t.MaxFPS 60')}
                if($SaltFrames -and $role -eq 'client1'){
                    if($SaltReloadFilm){$argsList+=' -SaltReloadFilm'}
                    $frames=New-Item -ItemType Directory -Path "$($saltDir.FullName)\Frames"
                    $argsList+=' -SaltFrameDir="'+$frames.FullName+'"'
                }
            }
            if($ThrowDelay){$argsList+=' -PktLag=60 -PktLagVariance=15 -PktLoss=2'}
        }
        if($SaltStock -and $role -eq 'server'){$argsList+=' -SaltStock'}
        if($Stats -and $role -eq 'server'){$argsList+=' -ArenaStats'}
        if($Stress){
            $argsList=$argsList.Replace('?Practice=1','?Practice=0')+' -SessionStress -PktLag=60 -PktLagVariance=20 -PktLoss=2'
            if($role -eq 'client1'){$argsList+=' -LowEffects'}
            if($role -eq 'client2'){Start-Sleep -Seconds 5}
            if($role -eq 'return'){$argsList+=' -ReturnProof'}
        }
        $jobs+=Start-Process -FilePath $program -ArgumentList $argsList -WindowStyle Hidden -PassThru -WorkingDirectory $root
        if($role -eq 'server'){
            if($saltProof){
                # Cold snapshot startup can exceed seven seconds. Wait for the
                # game socket and the first level check. Asset discovery can
                # still stall the engine after the game driver binds its port.
                $limit=(Get-Date).AddSeconds(150)
                $listening=$false
                while(!$jobs[0].HasExited -and (Get-Date) -lt $limit){
                    if((Test-Path -LiteralPath $log) -and
                       (Select-String -LiteralPath $log -Pattern "LogNet: .*GameNetDriver .*listening on port $Port\b" -Quiet) -and
                       (Select-String -LiteralPath $log -Pattern 'SALTWORKS check .*failed=0' -Quiet)){
                        $listening=$true
                        break
                    }
                    Start-Sleep -Milliseconds 250
                }
                if(!$listening){throw "Saltworks did not finish startup on $Port. Inspect $log"}
            }else{Start-Sleep -Seconds 7}
            if($jobs[0].HasExited){throw "Host exited prematurely. Inspect $log"}
            if($Directory){
                $until=(Get-Date).AddSeconds(40)
                $path="$serverSaved\Directory\$Port.json"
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
    while((Get-Date) -lt $end -and ($jobs|Where-Object {!$_.HasExited})){
        if($saltProof){
            foreach($i in 1..2){
                if($jobs[$i].HasExited -and ($jobs[$i].ExitCode -ne 0 -or
                   !(Select-String -LiteralPath $logs[$i] -SimpleMatch 'SESSION client complete' -Quiet))){
                    throw "Client exited early. Check $($logs[$i])"
                }
            }
        }
        if($jobs[0].HasExited -and !(Select-String 'SESSION server complete' $logs[0] -Quiet)){break}
        Start-Sleep -Milliseconds 750
    }
    for($i=0;$i -lt $jobs.Count;$i++){
        $log=$logs[$i]
        $expect=if($i -eq 0){'SESSION server complete'}elseif($Handoff -and $i -lt 4){'SESSION client complete|SESSION handoff leaving'}elseif($Stress -and $i -lt 3){'SESSION client complete|SESSION client reconnecting'}else{'SESSION client complete'}
        if(!$jobs[$i].HasExited -or $jobs[$i].ExitCode -ne 0 -or !(Select-String $expect $log -Quiet) -or
           (Select-String 'Error: SESSION|Fatal error|Ensure condition failed' $log -Quiet)){throw "Check $log"}
        Select-String $expect $log|ForEach-Object Line
    }
    if($PulseProof){
        & "$PSScriptRoot\ConfirmPulseDelivery.ps1" -Directory $pulseDir.FullName -Mode $Mode -Delay:$PulseDelay -Render:$RenderPulse
    }
    if($SaltThrows){
        & "$PSScriptRoot\ConfirmSaltThrows.ps1" -Logs $logs -Delayed:$ThrowDelay -Molotov:$SaltMolotov
    }
    if($SaltReloads){
        if(!(Select-String -LiteralPath $logs[0] -SimpleMatch 'SESSION reload verified wave=30/89 fold=6/31' -Quiet)){
            throw 'Server did not verify reload inventory'
        }
        foreach($log in $logs[1..2]){
            foreach($view in 'owner','remote'){
                foreach($event in 'wave=ready','wave=detached ammo=29/90','wave=seated ammo=30/89',
                                  'fold=inserting ammo=6/32','fold=interrupted ammo=6/31'){
                    $lines=@(Select-String -LiteralPath $log -SimpleMatch "SESSION reload view=$view $event")
                    if($lines.Count -ne 1){throw "Expected one $view $event event in $log, saw $($lines.Count)"}
                }
            }
        }
        Write-Output 'PASS both players saw Wave detach and seat, then Fold interrupted, with matching ammunition.'
    }
    if($Stress -and !(Select-String 'SESSION reconnect verified' $logs[0] -Quiet)){throw 'Reconnect check failed.'}
    if($DmProof){
        if(!(Select-String "SESSION DM impact reduced=1 soft=24 regions=5 glass=80" $logs[1] -Quiet) -or !(Select-String "SESSION DM impact reduced=0 soft=24 regions=5 glass=80" $logs[2] -Quiet)){throw 'Missing full death effects on either client'}
        foreach($log in $logs){if(!(Select-String "SESSION DM rematch" $log -Quiet)){throw "Missing rematch confirmation in $log"}}
    }
    if($Mode -eq 'INSTAFREEZECTF'){
        if(!(Select-String -SimpleMatch -Path $logs[0] -Pattern 'SESSION team verified Foundry INSTAFREEZECTF pickup=1 drop=1 thaw=1 capture=1 red=1 blue=0' -Quiet)){throw 'Missing InstaFreeze CTF server result'}
        foreach($log in $logs[1..3]){
            $seen=@(Select-String -Path $log -Pattern 'SESSION ice flag observed phase=(\d+) frozen=(\d+) red=(\d+)' | ForEach-Object {$_.Matches[0].Groups[1].Value + '/' + $_.Matches[0].Groups[2].Value + '/' + $_.Matches[0].Groups[3].Value})
            if(($seen -join ',') -cne '1/0/0,2/1/0,3/1/0,4/0/0,5/0/1'){throw "Unexpected carrier, thaw or capture sequence in $log"}
        }
        Write-Output 'PASS InstaFreeze CTF three clients observed flag pickup, freeze, drop, rescue and capture.'
    }
    if($Mode -in 'FREEZE','INSTAFREEZE' -and !$Handoff){
        $server=Get-Content -LiteralPath $logs[0] -Raw
        if(!$server.Contains("SESSION team verified $Arena $Mode red=0 blue=3") -or
           !$server.Contains('ICE reset round=2 point=-1 score=0-0 goal=3') -or
           [regex]::Matches($server,'ICE reset round=').Count -ne 3){throw 'Missing tied replay or first-to-three finish'}
        foreach($log in $logs[1..3]){
            $client=Get-Content -LiteralPath $log -Raw
            foreach($round in 2..4){
                if(!$client.Contains("SESSION ice reset round=$round blue=$($round-2) goal=3 clean=3")){
                    throw "Missing restored roster in round $round of $log"
                }
            }
            if(!$client.Contains('SESSION ice client team=')){throw "Missing final freeze in $log"}
        }
        Write-Output "PASS $Mode tied wipe replayed, three clients confirmed all resets and first to three."
    }
    if($JumpProof){
        $expected=if($Switches -band 2){2}else{1}
        foreach($log in $logs){
            $count=if($log -eq $logs[0]){2}else{1}
            if(@(Select-String "SESSION jump side=\w+ count=$expected reset=0" $log).Count -ne $count){throw "Missing predicted jump in $log"}
        }
    }
    if($RuleProof -and !(Select-String 'SESSION switch proof complete' $logs[0] -Quiet)){throw 'Missing switch proof'}
    if($Directory -and (Get-Content -LiteralPath $path -Raw | ConvertFrom-Json).listed){throw 'Server did not unlist'}
    if($RelayCrew -and !(Select-String 'RELAY crew verified heal=35 brace=40 sprint=5 recharge=4 counters=4' $logs[0] -Quiet)){throw 'Missing class mechanic checks'}
    if($RelayCrew -and !(Select-String 'RELAY flame verified direct=14 refresh=1 afterburn=4x3 friendly=0 grace=0 reset=1 airblast=0' $logs[0] -Quiet)){throw 'Missing Pyro contact or afterburn checks'}
    if($RelayCrew -and !(Select-String 'RELAY intent verified stationary=1 shielded=1 outside=0 enemy=0 frozen=0 brace=contact sprint=flag' $logs[0] -Quiet)){throw 'Missing Relay bot support checks'}
    if($RelayCrew -and !(Select-String 'RELAY benefit verified restore=35,14,8 shield=9->25 stronger=40 noops=0' $logs[0] -Quiet)){throw 'Missing Relay partial aid checks'}
    if($Relay -and !(Select-String 'RELAY roles verified' $logs[0] -Quiet)){throw 'Missing role check'}
    if($Relay -and !$ServerBinary -and !(Select-String 'RELAY support verified both sides' $logs[0] -Quiet)){throw 'Missing support checks'}
    if($teams -and !(Select-String "SESSION team verified $Arena $Mode" $logs[0] -Quiet)){throw 'Missing team agreement'}
    if($Arena -in @('Sunlock','Cableworks')){
        foreach($log in $logs){
            if(!(Select-String "FORTRESS check $Arena total=\d+ failed=0" $log -Quiet)){throw "Check fortress geometry in $log"}
        }
    }
    if($Mode -eq 'SALTRUN'){
        if(!$ServerBinary){
            $payoutProof=if($Handoff){'SESSION salt spectator credits=800 first earned balance=4050'}else{'SESSION salt payout winner=9450 loser=4550 drops=0'}
            if(!(Select-String -SimpleMatch $payoutProof $logs[0] -Quiet)){throw "Missing $payoutProof"}
        }
        if(!$ServerBinary -and !$Handoff -and
            !(Select-String 'SESSION salt CS dollar economy verified carry=95 helmet=1 slots=3' $logs[0] -Quiet)){
            throw 'Missing shop economy checks'
        }
        foreach($log in $logs){
            if(!(Select-String "SALTWORKS check .*failed=0" $log -Quiet)){throw "Check Saltworks geometry in $log"}
        }
    }
    if($SpectatorGear){
        $leaver=@($logs[1..3]|Where-Object {Select-String 'SESSION handoff leaving' $_ -Quiet})
        if($leaver.Count -ne 1){throw 'Expected one departing player'}
        foreach($log in @($leaver[0],$logs[4])){
            if(!(Select-String 'SESSION salt gear teammate-prism bodies=1 hands=1' $log -Quiet)){throw "Missing spectator gear in $log"}
        }
        if(!(Select-String 'SESSION salt gear own-spark bodies=1 hands=1' $logs[4] -Quiet)){throw 'Missing restored gear'}
        foreach($line in 'salt-watch hidden=1 collision=0 rig=1','expired before departure'){
            if(!(Select-String "SESSION salt body $line" $leaver[0] -Quiet)){throw "Missing fall evidence $line"}
        }
        foreach($line in 'salt-return hidden=1 collision=0 rig=0','salt-resume hidden=0 collision=1 rig=0'){
            if(!(Select-String "SESSION salt body $line" $logs[4] -Quiet)){throw "Missing spectator evidence $line"}
        }
        Write-Output 'Salt Run verified fall expiry, an inactive replacement, teammate Prism and a playable Spark respawn.'
    }
    if($SaltExitProof){
        foreach($log in $logs[1..($logs.Count-1)]){
            if(!(Select-String 'SESSION salt unloaded to PumpHouse|SESSION handoff leaving' $log -Quiet)){throw "Missing conversion exit in $log"}
        }
    }
    if($Stats){
        $id=(Select-String 'STATS session=([0-9A-Fa-f]{32})' $logs[0]).Matches.Groups[1].Value
        if(!$id -or !(Select-String 'STATS finished events=\d+ dropped=0' $logs[0] -Quiet)){throw 'Missing stats or dropped events'}
        if($RelayCrew){& "$PSScriptRoot\TestRelaySupport.ps1" -Path "$serverSaved\Stats\$id.jsonl"}
        if(!$ServerBinary -or $ClientBinary){
            $mask=@(Get-Content -LiteralPath "$serverSaved\Stats\$id.jsonl"|ConvertFrom-Json|Where-Object event -eq 'rules.switches')
            if($mask.Count -ne 1 -or $mask[0].value -ne $Switches){throw 'Round report disagrees with host switches'}
        }
        if(!$ServerBinary -and $Mode -eq 'SALTRUN'){
            $receipts=@(Get-Content -LiteralPath "$serverSaved\Stats\$id.jsonl"|ConvertFrom-Json)
            & "$PSScriptRoot\TestSaltPayout.ps1" -Rows $receipts -Handoff:$Handoff
        }
        if(!$ServerBinary -and !$Handoff -and $Mode -eq 'SALTRUN'){
            $joins=@($receipts|Where-Object event -eq participant.join)
            $armor=@($receipts|Where-Object event -eq salt.armor)
            $loss=@($receipts|Where-Object event -eq impact.armor)
            $carry=@($receipts|Where-Object event -eq salt.retained)
            $a,$b=$joins.actor
            if($SaltStock){
                if(!(Select-String 'SESSION salt screen verified disabled=0 enabled=23' $logs[0] -Quiet)){throw 'Missing Salt penetration proof'}
                if(!(Select-String 'SESSION salt stock verified sides=2 expiry=denied contact=bounded fan=8 heal=28 return=1' $logs[0] -Quiet)){throw 'Missing Salt inventory proof'}
                $series=@($receipts|Where-Object event -in 'salt.kit','salt.return','salt.restore'|Select-Object -First 8|ForEach-Object {"$($_.actor) $($_.event) $($_.value)"})
                $wanted="$a salt.kit 3","$a salt.kit 4","$a salt.kit 5","$a salt.kit 7","$a salt.kit 8","$b salt.kit 6","$a salt.return 1","$b salt.restore 28"
                if(($series -join ',') -cne ($wanted -join ',') -or @($receipts|Where-Object event -in 'salt.return','salt.restore').Count -ne 2){throw "Unexpected Salt inventory sequence $series"}
                $dropped=@($receipts|Where-Object event -eq salt.drop)
                if($dropped.Count -ne 1 -or $dropped[0].actor -ne $b -or $dropped[0].value -ne 2 -or
                   $receipts[$dropped[0].seq].event -ne 'score.deaths'){throw 'Wrong eliminated player drop'}
                Write-Output 'Verified six additional Salt purchases, team gates, stale and deadline rejection, contact, fan, return, recovery and elimination drop.'
            }
            if(($armor.value -join ',') -ne '25,25,25' -or ($armor.actor -join ',') -ne "$a,$a,$b" -or
               ($loss.value -join ',') -ne '10,25' -or ($loss.actor -join ',') -ne "$a,$b" -or
               ($carry.value -join ',') -ne '1,2' -or ($carry.actor -join ',') -ne "$a,$b" -or
               ($receipts|Where-Object {$_.event -eq 'salt.credits' -and ($_.value -notin 0..10 -or $_.actor -notin $joins.actor)})){
                throw 'Server economy ledger did not match the buy, damage and survival checks'
            }
            foreach($item in $receipts|Where-Object event -in salt.kit,salt.armor){
                $balance=$receipts[$item.seq]
                if($balance.event -ne 'salt.credits' -or $balance.actor -ne $item.actor){throw 'Missing post-trade balance'}
            }
        }
        & "$root\Tools\TestMatchEvents.ps1" -Path "$serverSaved\Stats\$id.jsonl" -Stress:$Stress -Mode $Mode -Handoff:$Handoff
    }elseif(Select-String 'STATS session=' $logs[0] -Quiet){throw 'Unexpected event stream'}
} finally {
    foreach($j in $jobs){if(!$j.HasExited){Stop-Process -InputObject $j}}
}
