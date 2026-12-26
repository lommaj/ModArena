#requires -Version 7.4
# Run with a current editor build. This test checks actual replicated components
# and input on two clients. -LateJoin starts a third only after key 8 is worn.
# -Circuit tests the optional Circuit catalog and a fresh pickup after respawn.
# -Delayed applies packet simulation to every peer, including the late joiner.
# -PulseLoss opts into visual and sound delivery under 5% loss, 60 ms +/-15.
# Regular PulseProof/PulseDelay/PulseBurst still require exact delivery.
# -Exhaustion isolates two peers and drains each real reserve, one life per row.
# -Circuit -Beacon checks a live throw, landing, holster, reselect and teleport.
# Pixel-level appearance needs a rendered review.
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(0,65535)][int]$Port=0,
    [switch]$Delayed,
    [ValidateRange(20,600)][int]$TimeoutSeconds=100,
    [switch]$ActionAudio,
    [switch]$PulseProof,
    [switch]$PulseDelay,
    [switch]$PulseBurst,
    [switch]$LateJoin,
    [switch]$FallFilm,
    [switch]$Circuit,
    [switch]$Exhaustion,
    [switch]$PulseLoss,
    [switch]$Beacon,
    # Two live clients. Pick up the observer's death drop and fire both pistols.
    [switch]$Duet
)
$ErrorActionPreference='Stop'
if($PulseLoss){$PulseDelay=$true}
if($Duet){
    if(!$Circuit -or $Delayed -or $PulseProof -or $PulseDelay -or $PulseBurst -or $LateJoin -or $FallFilm -or $Beacon -or $Exhaustion){
        throw 'Duet requires an isolated -Circuit -Duet run with two clients on clean loopback'
    }
    $ActionAudio=$true
}
if($Beacon -and (!$Circuit -or $Delayed -or $ActionAudio -or $PulseProof -or $PulseDelay -or $PulseBurst -or $LateJoin -or $FallFilm -or $Exhaustion)){
    throw 'Beacon requires an isolated -Circuit -Beacon run with two clients on clean loopback'
}
if($Exhaustion){
    if($Delayed -or $LateJoin -or $FallFilm -or $PulseProof -or $PulseDelay -or $PulseBurst){
        throw 'Exhaustion uses clean loopback and two clients. Only Circuit and ActionAudio can be combined with it.'
    }
    if(!$PSBoundParameters.ContainsKey('TimeoutSeconds')){$TimeoutSeconds=300}
    $ActionAudio=$true
}
if($ActionAudio -and ($Delayed -or ($LateJoin -and !$Circuit))){throw 'Exact sound counts require clean transport. Late audio is supported with -Circuit.'}
if($LateJoin -and !$PSBoundParameters.ContainsKey('TimeoutSeconds')){$TimeoutSeconds=150}
if($FallFilm -and (!$Circuit -or !$LateJoin -or $Delayed -or $ActionAudio)){throw 'Fall film requires a clean, silent Circuit late-join run'}
if($PulseBurst -and $Circuit){throw 'Use the base catalog for simultaneous cues'}
if($PulseDelay -or $PulseBurst){$PulseProof=$true}
if($PulseProof){
    if($Delayed -or $LateJoin -or $FallFilm){throw 'Pulse checks use two clients. For simulated packet loss use -PulseLoss alone or with -PulseBurst or -Circuit.'}
    $ActionAudio=$true
}
$catalog=if($Circuit){'circuit'}else{'arena'}
$gameClass=if($Circuit){'CircuitMode'}else{'ArenaMode'}
$playlist=if($Circuit){'DM'}else{'TDM'}
$meshFolder='Armory'
if($Circuit){
    $meshes='Duet158','Loop','Vault158','Chorus158','Needle','Nexus','Bloom','Wisp158','Crown'
    $actions='duet','loop','vault','chorus','needle','nexus','bloom','wisp','crown'
}else{
    $meshes='Pulse','Tide','Nova','Flux158','Comet158','Vortex158','Arc158','Prism158','Eclipse158'
    $actions='pulse','fan','burst','orbit','bounce','splash','channel','focus','field'
}
$project=Split-Path $PSScriptRoot -Parent
$editor=(Get-Item -LiteralPath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe").FullName
$uproject=(Get-Item -LiteralPath "$project\ModArena.uproject").FullName
$module="$project\Binaries\Win64\UnrealEditor-ModArena.dll"
$hash=(Get-FileHash -LiteralPath $module).Hash
$run=Join-Path $project "Saved\Gear\$([guid]::NewGuid().ToString('N'))"
New-Item -Path $run -ItemType Directory -Force | Out-Null
$owned=[ordered]@{}
$clock=[Diagnostics.Stopwatch]::StartNew()

function Start-GearPeer([string]$Role,[int]$WatchId=-1){
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$editor
    $start.WorkingDirectory=$project
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.WindowStyle=[Diagnostics.ProcessWindowStyle]::Hidden
    $log=Join-Path $run "$Role.log"
    $start.Environment['TMP']=$start.Environment['TEMP']="$project\Intermediate"
    if($Role -eq 'server'){
        $argsList=@("/Engine/Maps/Entry?game=/Script/ModArena.$($gameClass)?Arena=PumpHouse?Front=Match?Mode=$($playlist)?Profile=Foundry?TimeLimit=0",'-server',"-port=$Port",'-ArenaStats','-HumansOnly')
        if($LateJoin){$argsList+=@('-GearLateJoin','-ArenaMaxPlayers=3')}
    }else{
        $argsList=@("127.0.0.1:$Port",'-game')
        if($Role -eq 'first'){$argsList+='-GearFirst'}
        if($Role -eq 'late'){
            if($WatchId -lt 0){throw 'No authoritative player ID for late observer'}
            $argsList+="-GearLateOwner=$WatchId"
        }
    }
    if($ActionAudio){$argsList+='-ActionAudioProof'}
    if($Exhaustion){
        $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
        $argsList+=@('-GearExhaustion','-NoTrace','-NoTraceServer')
    }
    if($PulseProof){$argsList+='-PulseProof'}
    if($PulseBurst){$argsList+='-PulseBurst'}
    if($PulseDelay){$argsList+=@('-PktLag=60','-PktLagVariance=15')}
    if($PulseLoss){
        $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
        $argsList+=@('-PktLoss=5','-LogCmds=LogNet VeryVerbose','-NoTrace','-NoTraceServer')
    }
    if($Circuit){$argsList+='-GearCircuit'}
    if($Beacon){$argsList+='-GearBeacon'}
    if($Duet){$argsList+='-GearDuet'}
    if($FallFilm){
        $argsList+='-FallFilm'
        if($Role -eq 'first'){
            $argsList+=@("-FallTake=$(Split-Path $run -Leaf)",'-RenderOffscreen','-windowed','-ForceRes','-ResX=1280','-ResY=720')
        }
    }
    if($Delayed){$argsList+=@('-PktLag=60','-PktLagVariance=20','-PktLoss=2')}
    foreach($arg in @($uproject)+$argsList+@(
        '-GearProof','-NoMessaging','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False','-DisablePlugins=ModelContextProtocol','-nullrhi','-nosound','-unattended','-NoSteam','-NoShaderCompile',
        '-NoSplash','-NoLiveCoding','-MULTIHOME=127.0.0.1','-nop4','-ExecCmds=t.MaxFPS 60',
        "-UserDir=$run\$Role",'-FORCELOGFLUSH',"-AbsLog=$log"
    )){
        if($FallFilm -and $Role -eq 'first'){
            if($arg -in '-nullrhi','-NoShaderCompile'){continue}
            if($arg -eq '-ExecCmds=t.MaxFPS 60'){$arg='-ExecCmds=t.MaxFPS 30'}
        }
        $start.ArgumentList.Add($arg)
    }
    $process=[Diagnostics.Process]::Start($start)
    $owned[$Role]=@{Process=$process; Path=$log}
    Write-Host "Started $Role (PID $($process.Id))"
}

function Read-GearLog([string]$Path){
    if(!(Test-Path -LiteralPath $Path)){return ''}
    $stream=[IO.File]::Open($Path,'Open','Read',[IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete)
    try {
        $reader=[IO.StreamReader]::new($stream)
        try{return $reader.ReadToEnd()}finally{$reader.Dispose()}
    }finally{$stream.Dispose()}
}

function Wait-GearEvent([string]$Role,[string]$Pattern){
    while($clock.Elapsed.TotalSeconds -lt $TimeoutSeconds){
        $seen=$false
        foreach($key in $owned.Keys){
            $peer=$owned[$key]
            $contents=Read-GearLog $peer.Path
            if($contents -match '(?im)^.*(?:Fatal error|Ensure condition failed|Assertion failed|GEAR failed|COLLECTOR procedural fallback|TravelFailure:|Failed to bind.*port).*?$'){
                throw "$key failed. $($Matches[0])"
            }
            if($peer.Process.HasExited){throw "$key exited early. Code $($peer.Process.ExitCode)"}
            if($key -eq $Role -and $contents -match $Pattern){$seen=$true}
        }
        if($seen){return}
        Start-Sleep -Milliseconds 200
    }
    throw "Timed out waiting for $Role to log $Pattern"
}

function Confirm-BeaconRows([string]$Text,[string]$Role,[int]$Shooter,[int]$Watcher){
    $rows=@($Text -split '\r?\n'|Where-Object {$_ -cmatch '\bBEACON '})
    $phases='ready','dock','flight','field','away','back','teleport'
    if($rows.Count -ne $phases.Count){throw "Unexpected beacon row count on $Role"}
    $disc=0
    for($i=0;$i -lt $phases.Count;$i++){
        $active=if($i -in 0,4){0}else{11}
        $deployed=$i -in 2,3,4,5
        $field=[int]($i -in 3,4,5)
        $mounted=[int]($Role -ne 'server' -and $i -in 1,6)
        $world=[int]($Role -ne 'server' -and $deployed)
        $prefix="BEACON $Role n=$i state=$($phases[$i]) owner=$Shooter observer=$Watcher slot=$active"
        if($rows[$i] -cnotmatch "\b$prefix id=(\d+) field=$field docked=$mounted world=$world\s*$"){
            throw "Bad beacon observation on $Role at $($phases[$i])"
        }
        $id=[uint32]$Matches[1]
        if($i -eq 2){$disc=$id}
        if(($deployed -and (!$id -or $id -ne $disc)) -or (!$deployed -and $id)){
            throw "Stale or changed beacon on $Role at $($phases[$i])"
        }
    }
    return $disc
}

function Confirm-BeaconEvidence {
    $streams=@(Get-ChildItem -LiteralPath "$run\server" -File -Recurse -Filter '*.jsonl')
    if($streams.Count -ne 1){throw 'Expected one authoritative beacon session'}
    $until=$clock.Elapsed.TotalSeconds+5
    do{
        $events=@((Read-GearLog $streams[0].FullName) -split '\r?\n'|Where-Object {$_.EndsWith('}')}|ConvertFrom-Json)
        $uses=@($events|Where-Object event -eq 'gear.use')
        if($uses.Count -ge 2){break}
        Start-Sleep -Milliseconds 100
    }while($clock.Elapsed.TotalSeconds -lt $until)
    $seq=0
    foreach($event in $events){
        if($event.session -ne $streams[0].BaseName -or $event.seq -ne (++$seq) -or $event.map -ne 'PumpHouse'){
            throw "Bad beacon event at $($event.seq)"
        }
    }
    $joins=@($events|Where-Object event -eq 'participant.join')
    if($joins.Count -ne 2 -or $joins[0].actor -eq $joins[1].actor -or ($uses.value -join ',') -ne '11,11' -or
       $uses[0].seq -le $joins[1].seq -or ($uses|Where-Object actor -ne $joins[0].actor)){
        throw 'Expected two participants and two accepted Translocator actions by the first player'
    }
    $roles=[ordered]@{server='server';first='owner';second='observer'}
    $disc=0
    foreach($key in $roles.Keys){
        $id=Confirm-BeaconRows (Read-GearLog $owned[$key].Path) $roles[$key] $joins[0].actor $joins[1].actor
        if($disc -and $id -ne $disc){throw "Different beacon ID on $key"}
        $disc=$id
    }
    if((Get-FileHash -LiteralPath $module).Hash -ne $hash){throw 'Editor module changed during beacon test'}
    [ordered]@{sha256=$hash;catalog=$catalog;port=$Port;session=$streams[0].BaseName;owner=$joins[0].actor
        observer=$joins[1].actor;beacon=$disc;accepted=$uses.Count;peers=$roles.Count;passed=$true} |
        ConvertTo-Json | Set-Content -LiteralPath "$run\report.json" -Encoding utf8
}

function Confirm-DuetEvidence {
    $streams=@(Get-ChildItem -LiteralPath "$run\server" -File -Recurse -Filter '*.jsonl')
    if($streams.Count -ne 1){throw 'Expected one Duet authority ledger'}
    $until=$clock.Elapsed.TotalSeconds+5
    do{
        $events=@((Read-GearLog $streams[0].FullName) -split '\r?\n' | Where-Object {$_.EndsWith('}')} | ConvertFrom-Json)
        if(@($events|Where-Object event -eq 'participant.spawn').Count -ge 4){break}
        Start-Sleep -Milliseconds 100
    }while($clock.Elapsed.TotalSeconds -lt $until)
    $joins=@($events|Where-Object event -eq 'participant.join')
    if($joins.Count -ne 2 -or $joins[0].actor -eq $joins[1].actor){throw 'Expected two distinct Duet players'}
    $a=$joins[0].actor
    $b=$joins[1].actor
    $seq=0
    $ledger=foreach($e in $events){
        if($e.session -cne $streams[0].BaseName -or $e.seq -ne (++$seq) -or $e.map -cne 'PumpHouse' -or $e.version -ne 1){
            throw "Bad Duet envelope $seq"
        }
        if($e.event -in 'participant.leave','pickup.gear','pickup.armor','score.frags','round.win','round.close'){throw "Unexpected $($e.event)"}
        if($e.event -in 'gear.use','impact.damage','score.deaths','participant.spawn'){"$($e.actor) $($e.event) $($e.value)"}
    }
    $shot="$a gear.use 0"
    $expected="$a participant.spawn 1","$b participant.spawn 1",$shot,$shot,"$b impact.damage 100","$b score.deaths 1","$b participant.spawn 2",
        $shot,$shot,$shot,$shot,"$a impact.damage 100","$a score.deaths 1","$a participant.spawn 2"
    if(($ledger -join ',') -cne ($expected -join ',')){throw "Unexpected Duet action/death order. $ledger"}
    $phases='solo','single','rapid','drop','collect','right','left','altRight','altLeft','away','back','death','reset'
    $period=0,240000,125000,0,0,132000,132000,68750,68750,0,0,0,0
    $side=0,1,1,0,0,1,2,1,2,0,0,0,0
    $alt=0,1,0,0,1,1
    $roles=[ordered]@{server='server';first='owner';second='observer'}
    foreach($key in $roles.Keys){
        $body=Read-GearLog $owned[$key].Path
        $role=$roles[$key]
        $rows=[regex]::Matches($body,'\bDUET (?:server|owner|observer) n=[^\r\n]+')
        if($rows.Count -ne $phases.Count -or $body -match 'ACTION_DROP|GEAR failed'){throw "Incomplete Duet proof on $role"}
        for($i=0;$i -lt $phases.Count;++$i){
            $slot=if($i -eq 9){9}else{0}
            $dual=[int]($i -ge 4 -and $i -le 10)
            $drop=[int]($i -in 3,11,12)
            $want="DUET $role n=$i phase=$($phases[$i]) owner=$a observer=$b slot=$slot dual=$dual drop=$drop side=$($side[$i]) us=$($period[$i])"
            if($rows[$i].Value.TrimEnd() -cne $want){throw "Expected $want"}
        }
        $sounds=[regex]::Matches($body,'ACTION_SOUND [^\r\n]+')
        if($key -eq 'server'){
            if($sounds.Count -or [regex]::Matches($body,'ACTION_BATCH count=1\b').Count -ne 6){throw 'Wrong Duet server batches'}
        }else{
            if($sounds.Count -ne 6){throw "Wrong Duet cue count on $role"}
            for($j=0;$j -lt 6;++$j){
                if($sounds[$j].Value -cnotmatch "^ACTION_SOUND source=$a local=$([int]($key -eq 'first')) action=duet alt=$($alt[$j]) samples=[1-9]\d*\s*$"){
                    throw "Wrong Duet cue $j on $role"
                }
            }
        }
    }
    if((Get-FileHash -LiteralPath $module).Hash -ne $hash){throw 'Editor module changed during Duet proof'}
    [ordered]@{sha256=$hash;catalog=$catalog;session=$streams[0].BaseName;owner=$a;observer=$b;phases=$phases;accepted=6;peers=3;passed=$true} |
        ConvertTo-Json | Set-Content -LiteralPath "$run\report.json" -Encoding utf8
    Write-Host 'PASS Circuit Duet solo, death drop, pickup, four paired shots, holster, re-equip and solo respawn.'
}

function Confirm-GearEvidence {
    # These expected input/action/model triples are independent of the client
    # catalog so a swapped row cannot appear correct on all three processes.
    $records=@()
    foreach($i in 0..8){
        $mesh=if(!$Circuit -and !$i){'Pulse158'}else{$meshes[$i]}
        $records+=[ordered]@{key=$i+1;action=$actions[$i];mesh="/Game/Pickups/$meshFolder/SM_$mesh"}
    }
    $roles=[ordered]@{server='server';first='owner';second='observer'}
    if($LateJoin){$roles.late='late'}
    $family=if($Circuit){'SK_UT_(?:Commando|Xan)'}else{'SK_Q3_(?:Ranger|Visor)'}
    $roster=$null
    $falls=[ordered]@{}
    foreach($peer in $roles.Keys){
        $role=$roles[$peer]
        $text=Read-GearLog $owned[$peer].Path
        if(!$text.Contains("GEAR ready catalog=$catalog")){throw "Expected catalog $catalog on $role"}
        if($Delayed){
            foreach($arg in 'PktLag set to 60','PktLagVariance set to 20','PktLoss set to 2'){
                if(!$text.Contains("LogNet: $arg")){throw "$role did not confirm $arg"}
            }
        }
        $checks=[regex]::Matches($text,"GEAR $role key=[^\r\n]+")
        $start=if($role -eq 'late'){7}else{0}
        $expectedCount=if($Circuit -and $role -eq 'owner'){11}else{9-$start}
        if($checks.Count -ne $expectedCount){throw "Expected $expectedCount switches on $role, got $($checks.Count)"}
        foreach($i in $start..8){
            $row=$records[$i]
            $expected="GEAR $role key=$($row.key) action=$($row.action)"
            if($role -eq 'server'){$expected+=" ownerAck=$($i+4) observerAck=$($i+3)"}
            else{$expected+=" mesh=$($row.mesh)"}
            if($role -eq 'late'){$expected+=" client=$lateId owner=$ownerId"}
            $observed=$checks[$i-$start].Value.TrimEnd()
            if($observed -cne $expected){throw "Expected $expected, got $observed"}
        }
        $respawn=$checks[$checks.Count-1].Index
        if($role -eq 'server'){
            if($text -match 'ROOK dressed|ROSTER dressed|GEAR (?:live|fall) rig='){throw 'Dedicated host performed cosmetic work'}
        }else{
            $source='mesh'
            $reduced=[int]($role -eq 'late')
            $live=[regex]::Matches($text,'GEAR live rig=([^\s]+) source=(\w+)')
            if($live.Count -ne 1 -or $live[0].Groups[2].Value -cne $source -or
               $live[0].Groups[1].Value -cnotmatch "^/Game/Rigs/Roster/$family$" -or $live[0].Index -ge $respawn){
                throw "Missing live $catalog roster from $source before key 9 on $role"
            }
            $model=$live[0].Groups[1].Value
            if(!$roster){$roster=$model}
            if($model -cne $roster){throw "Owner roster $roster differs from $role mesh $model"}
            $fall=[regex]::Matches($text,'GEAR fall rig=[^\r\n]+')
            $expectedFall="GEAR fall rig=$model reduced=$reduced soft=0 detached=0 branches=0"
            $death=$text.IndexOf("GEAR $role death hand=0 collectors=0")
            if($fall.Count -ne 1 -or $fall[0].Value.TrimEnd() -cne $expectedFall -or
               $fall[0].Index -le $respawn -or $fall[0].Index -ge $death){
                throw "Expected one matching $catalog fall on $role with an intact $model ragdoll"
            }
            $falls[$role]=[ordered]@{roster=$model;source=$source;branches=0;reduced=[bool]$reduced}
            $respawn=$text.IndexOf("GEAR $role respawn hand=1 collectors=1 slot=0")
            if($death -le $checks[$checks.Count-1].Index -or $respawn -le $death){throw "Missing $role attachment teardown or clean respawn"}
        }
        if($Circuit){
            $again="GEAR $role reacquired key=3 action=vault"
            if($role -ne 'server'){$again+=" mesh=$($records[2].mesh)"}
            if($text.IndexOf($again) -le $respawn){throw "Missing $role switch to Vault after respawn"}
        }
    }
    $streams=@(Get-ChildItem -LiteralPath "$run\server" -File -Recurse -Filter '*.jsonl')
    if($streams.Count -ne 1){throw 'Expected a single authoritative telemetry stream'}
    # The server is still running. Wait for the asynchronous write of the
    # post-death spawn before validating this prefix of its event stream.
    $until=$clock.Elapsed.TotalSeconds+5
    do{
        $events=@((Read-GearLog $streams[0].FullName) -split '\r?\n'|Where-Object { $_.EndsWith('}') }|ConvertFrom-Json)
        $deaths=@($events|Where-Object event -eq 'score.deaths')
        $spawn=@($events|Where-Object {$_.event -eq 'participant.spawn' -and $deaths.Count -and $_.seq -gt $deaths[0].seq})
        if($spawn.Count -and (!$Circuit -or ($events[-1].seq -gt $spawn[0].seq -and
            ($events|Where-Object {$_.event -eq 'pickup.gear' -and $_.seq -gt $spawn[0].seq})))){break}
        Start-Sleep -Milliseconds 100
    }while($clock.Elapsed.TotalSeconds -lt $until)
    $seq=0
    foreach($event in $events){
        if($event.session -ne $streams[0].BaseName -or $event.seq -ne (++$seq) -or $event.map -ne 'PumpHouse'){
            throw "Bad server event at $($event.seq)"
        }
    }
    $joins=@($events|Where-Object event -eq 'participant.join')
    if($ActionAudio){
        $uses=@($events|Where-Object event -eq 'gear.use')
        if(($uses.value -join ',') -ne '0,1,2,3,4,5,6,7,8' -or ($uses|Where-Object actor -ne $joins[0].actor)){
            throw 'Expected exactly one accepted use per slot despite double input'
        }
        foreach($role in $roles.Keys){
            # Only unreliable client receipts are audited separately under loss.
            if($PulseLoss -and $role -ne 'server'){continue}
            $body=Read-GearLog $owned[$role].Path
            $messages=@($body -split "\r?\n"|Where-Object {$_ -match 'ACTION_(?:SOUND|APPROVED) '})
            if($PulseBurst -and $role -ne 'server'){
                $burst=@($messages|Where-Object {$_ -match 'ACTION_SOUND source=9000[1-8] '})
                if($burst.Count -ne 8){throw "Missing simultaneous sounds for $role"}
                foreach($j in 0..7){
                    if(!$burst[$j].Contains("ACTION_SOUND source=$(90001+$j) local=0 action=$($actions[$j]) alt=0 samples=")){
                        throw "Wrong simultaneous sound on $role at $j"
                    }
                }
                $messages=@($messages|Where-Object {$_ -notmatch 'ACTION_SOUND source=9000[1-8] '})
            }
            $firstAction=if($role -eq 'late'){7}else{0}
            if($messages.Count -ne ($actions.Count-$firstAction)){throw "Expected $($actions.Count-$firstAction) actions on $role, got $($messages.Count)"}
            foreach($i in $firstAction..8){
                $suffix="action=$($actions[$i]) alt=$([int]($Circuit -and $i%2))"
                $expected=if($role -eq 'server'){"ACTION_APPROVED source=$($joins[0].actor) $suffix"}
                    else{"ACTION_SOUND source=$($joins[0].actor) local=$([int]($role -eq 'first')) $suffix samples="}
                if(!$messages[$i-$firstAction].Contains($expected)){throw "Expected $expected on $role"}
            }
        }
        if($Circuit){
            $remaining=[regex]::Matches((Read-GearLog $owned.server.Path),'GEAR Circuit key=(\d+) remaining=(\d+)')
            $counts=@($remaining|ForEach-Object {"$($_.Groups[1].Value)=$($_.Groups[2].Value)"})
            if(($counts -join ',') -cne '1=0,2=22,3=23,4=44,5=13,6=22,7=15,8=14,9=0'){throw 'Wrong Circuit charge after action and cooldown refusal'}
            if($LateJoin){Write-Host 'ACTION_AUDIO late observer received Wisp and Crown only'}
        }
        if(!$PulseLoss){Write-Host 'ACTION_AUDIO verified 9 accepted actions, 9 cooldown refusals, 9 owner cues and 9 observer cues'}
    }
    if($PulseLoss){
        $delivery=& "$PSScriptRoot\ConfirmGearLoss.ps1" -Directory $run -OwnerId $joins[0].actor -Circuit:$Circuit -Burst:$PulseBurst
        foreach($client in $delivery.clients){
            Write-Host "PULSE_LOSS $($client.peer) verified $($client.paths)/$($delivery.sentPaths) paths and $($client.sounds)/$($delivery.sentSounds) sound cues"
        }
    }elseif($PulseProof){& "$PSScriptRoot\ConfirmGearPulses.ps1" -Directory $run -Circuit:$Circuit -Delay:$PulseDelay -Burst:$PulseBurst}
    $grants=@($events|Where-Object event -eq 'pickup.gear')
    $expectedJoins=2+[int][bool]$LateJoin
    $expectedGrants=if($Circuit){'1,2,1,3,4,5,6,7,8,2'}else{'1,2,1,3,4,5,6,7,8'}
    if($joins.Count -ne $expectedJoins -or @($joins.actor|Sort-Object -Unique).Count -ne $expectedJoins -or
       ($grants.value -join ',') -ne $expectedGrants){
        throw "Expected $expectedJoins players and grants in order $expectedGrants"
    }
    for($i=0;$i -lt $grants.Count;++$i){
        $who=if($i -eq 2){$joins[1].actor}else{$joins[0].actor}
        if($grants[$i].actor -ne $who){throw "Incorrect recipient for pickup $i"}
    }
    if($deaths.Count -ne 1 -or $deaths[0].actor -ne $joins[0].actor -or $deaths[0].seq -le $grants[8].seq -or
       $spawn.Count -ne 1 -or $spawn[0].actor -ne $joins[0].actor){throw 'Missing owner death and respawn after final pickup'}
    if($Circuit -and $grants[9].seq -le $spawn[0].seq){throw 'Vault must be reacquired after respawn'}
    if((Get-FileHash -LiteralPath $module).Hash -ne $hash){throw 'Editor module changed during test'}
    $report=[ordered]@{sha256=$hash;catalog=$catalog;actionAudio=[bool]$ActionAudio;port=$Port;delayed=[bool]$Delayed;session=$streams[0].BaseName;owner=$joins[0].actor;observer=$joins[1].actor
        pickups=$grants;switches=$records;falls=$falls;deathSeq=$deaths[0].seq;respawnSeq=$spawn[0].seq
        seconds=[Math]::Round($clock.Elapsed.TotalSeconds,2)}
    if($Circuit){
        $report.reacquired=$records[2]
        $ownerLog=Read-GearLog $owned.first.Path
        $follow="GEAR following player=$($joins[1].actor) key=2 action=loop private=0"
        if($ownerLog.IndexOf($follow) -lt 0 -or $ownerLog.IndexOf($follow) -gt $ownerLog.IndexOf("GEAR owner death hand=0 collectors=0")){
            throw 'Owner failed to follow Loop before returning to their own camera'
        }
        $frags=@($events|Where-Object event -eq 'score.frags')
        if($frags.Count -ne 1 -or $frags[0].actor -ne $joins[1].actor -or $frags[0].seq -le $deaths[0].seq -or
           $frags[0].seq -ge $spawn[0].seq){throw 'Follow target did not score the frag'}
        if($FallFilm -and !$ownerLog.Contains("HUD_WATCH viewer=$($joins[0].actor) target=$($joins[1].actor) high=0 caption=WATCHING  Orion    /    RESPAWNING")){
            throw 'Did not see a matching spectator banner in the rendered viewport'
        }
        $report.follow=[ordered]@{actor=$frags[0].actor;fragSeq=$frags[0].seq;item=$records[1];restored=$true}
    }
    if($Circuit -and $ActionAudio){$report.remaining=$counts}
    if($PulseLoss){
        $report.pulseLoss=$delivery
        $delivery|ConvertTo-Json -Depth 5|Set-Content -LiteralPath "$run\delivery.json"
    }
    if($LateJoin){
        if($joins[0].actor -ne $ownerId -or $joins[2].actor -ne $lateId -or
           $joins[2].seq -le $grants[7].seq -or $joins[2].seq -ge $grants[8].seq -or
           $events.event -contains 'participant.leave'){throw 'Expected a third observer between the key 8 and key 9 pickups'}
        $hostLog=Read-GearLog $owned.server.Path
        $markers=@("GEAR late window owner=$ownerId key=8",'SESSION joined slot=2 players=3',
            "GEAR late ack client=$lateId owner=$ownerId key=8",'GEAR server key=8 ',
            "GEAR late ack client=$lateId owner=$ownerId key=9",'GEAR server key=9 ')
        $previous=-1
        foreach($marker in $markers){
            $at=$hostLog.IndexOf($marker)
            if($at -le $previous -or $at -ne $hostLog.LastIndexOf($marker)){throw "Missing, repeated or out of order marker $marker"}
            $previous=$at
        }
        $report.lateJoin=[ordered]@{actor=$lateId;joinSeq=$joins[2].seq;initial=$records[7];replacement=$records[8];respawn=$records[0]}
    }
    $report|ConvertTo-Json -Depth 5|Set-Content -LiteralPath "$run\report.json"
}

$reservation=[Net.Sockets.UdpClient]::new()
try{
    $reservation.ExclusiveAddressUse=$true
    $reservation.Client.Bind([Net.IPEndPoint]::new([Net.IPAddress]::Loopback,$Port))
    $Port=$reservation.Client.LocalEndPoint.Port
    Write-Host "Loopback 127.0.0.1:$Port. Logs in $run"
    $reservation.Dispose()
    Start-GearPeer server
    Wait-GearEvent server "FRONT stage=Match mode=$playlist arena=PumpHouse"
    $bound=@(Get-NetUDPEndpoint -OwningProcess $owned.server.Process.Id -LocalPort $Port -ErrorAction Stop)
    if($bound.Count -ne 1 -or $bound[0].LocalAddress -ne '127.0.0.1'){throw 'Expected loopback-only game socket'}
    Start-GearPeer first
    Wait-GearEvent server 'GEAR first connected'
    Start-GearPeer second
    if($Duet){
        Wait-GearEvent server 'GEAR server passed'
        Wait-GearEvent first 'GEAR owner passed'
        Wait-GearEvent second 'GEAR observer passed'
        Confirm-DuetEvidence
        [pscustomobject]@{Passed=$true;Seconds=[Math]::Round($clock.Elapsed.TotalSeconds,2);Logs=$run}
        return
    }
    if($Beacon){
        Wait-GearEvent server 'GEAR server passed'
        Wait-GearEvent first 'GEAR owner passed'
        Wait-GearEvent second 'GEAR observer passed'
        Confirm-BeaconEvidence
        [pscustomobject]@{Passed=$true;Seconds=[Math]::Round($clock.Elapsed.TotalSeconds,2);Logs=$run}
        return
    }
    if($Exhaustion){
        Wait-GearEvent server 'GEAR server passed'
        Wait-GearEvent first 'GEAR owner passed'
        Wait-GearEvent second 'GEAR observer passed'
        if((Get-FileHash -LiteralPath $module).Hash -ne $hash){throw 'Editor module changed during exhaustion test'}
        & "$PSScriptRoot\ConfirmGearExhaustion.ps1" -Directory $run -Circuit:$Circuit -ModuleHash $hash
        [pscustomobject]@{Passed=$true;Seconds=[Math]::Round($clock.Elapsed.TotalSeconds,2);Logs=$run}
        return
    }
    Wait-GearEvent server 'GEAR contention resolved'
    Wait-GearEvent first 'GEAR input direct wheel previous verified'
    Wait-GearEvent second 'GEAR public selection verified'
    # The server reports the gameplay name. Client records above must
    # independently match the complete, versioned mesh package.
    $confirmed=if($Circuit){'Vault'}else{'Nova'}
    Wait-GearEvent server "GEAR observer confirmed $confirmed\b"
    Wait-GearEvent server 'GEAR switch accepted invalid rejected'
    Wait-GearEvent server 'GEAR refill verified'
    if($LateJoin){
        $window='GEAR late window owner=(\d+) key=8\b'
        Wait-GearEvent server $window
        $ownerId=[int][regex]::Match((Read-GearLog $owned.server.Path),$window).Groups[1].Value
        Start-GearPeer late $ownerId
        $accepted="GEAR late ack client=(\d+) owner=$ownerId key=8\b"
        Wait-GearEvent server $accepted
        $lateId=[int][regex]::Match((Read-GearLog $owned.server.Path),$accepted).Groups[1].Value
        Wait-GearEvent server "GEAR late ack client=$lateId owner=$ownerId key=9\b"
        Wait-GearEvent late 'GEAR late passed'
    }
    Wait-GearEvent second 'GEAR observer passed'
    Wait-GearEvent server 'GEAR server passed'
    Wait-GearEvent first 'GEAR owner passed'
    Confirm-GearEvidence
    if($LateJoin){Write-Host "Late observer $lateId saw $($meshes[7]) on player $ownerId at join, then $($meshes[8]), cleanup and $($meshes[0]) on respawn."}
    if($Circuit){Write-Host 'Circuit owner reacquired Vault and every observer verified the new hand model.'}
    Write-Host 'Gear passed on server, owner and observer. All nine hand models switched, cleared on death and restored the starter on respawn.'
    [pscustomobject]@{Passed=$true;Seconds=[Math]::Round($clock.Elapsed.TotalSeconds,2);Logs=$run}
}catch{
    foreach($key in $owned.Keys){
        Write-Host "Recent events from $key"
        (Read-GearLog $owned[$key].Path) -split '\r?\n' | Where-Object {$_ -match 'GEAR |EXHAUST |FRONT |Error:|Warning:.*net|LogNet:.*(Join|Close)'} |
            Select-Object -Last 12 | ForEach-Object {Write-Host $_}
    }
    throw
}finally{
    $reservation.Dispose()
    foreach($peer in $owned.Values){
        $process=$peer.Process
        try{
            if(!$process.HasExited){
                $process.Kill()
                if(!$process.WaitForExit(10000)){Write-Warning "Failed to stop owned PID $($process.Id)"}
            }
        }catch{
            if(!$process.HasExited){Write-Warning "Error stopping PID $($process.Id). $_"}
        }finally{$process.Dispose()}
    }
}
