#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$PackageRoot,
    [switch]$ReplaceGuest,
    [switch]$Identity,
    [switch]$DropCountdown,
    [ValidateRange(1024,65535)][int]$Port=17866,
    [ValidateRange(30,180)][int]$TimeoutSeconds=85,
    [switch]$Motion,
    [ValidateSet('default','arena','circuit','salt','relay','freeze')][string]$MotionPack='default'
)
$ErrorActionPreference='Stop'
if($MotionPack -ne 'default'){$Motion=$true}
if($Motion){
    $game,$arena,$mode,$weapon,$models=switch($MotionPack){
        'arena'   {'ArenaMode','Foundry','TDM','pulse',@('SK_Q3_Ranger','SK_Q3_Visor')}
        'circuit' {'CircuitMode','Foundry','TDM','duet',@('SK_UT_Commando','SK_UT_Xan')}
        'salt'    {'SaltRunMode','Saltworks','SALTRUN','wave',@('SK_CS_T','SK_CS_CT')}
        'relay'   {'RelayMode','Sunlock','CTF','anchor',@('SK_Q3F_Trooper')}
        'freeze'  {'ArenaMode','Foundry','FREEZE','rime',@('SK_Variant_Cryo')}
        default   {'ArenaMode','Foundry','DM','pulse',@('SK_Q3_Ranger','SK_Q3_Visor')}
    }
}
if($Identity -or $DropCountdown){$ReplaceGuest=$true}
if($Motion -and ($ReplaceGuest -or $PackageRoot)){throw 'Use -Motion with an ordinary editor pair only'}
$root=Split-Path -Parent $PSScriptRoot
if(Get-NetUDPEndpoint -LocalPort $Port -ErrorAction SilentlyContinue){throw "UDP port $Port already in use"}
$prefix=@("$root\ModArena.uproject")
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
if($PackageRoot){
    $exe="$PackageRoot\Archive\Windows\ModArena\Binaries\Win64\ModArena.exe"
    $prefix=@()
}
if(!(Test-Path -LiteralPath $exe -PathType Leaf)){throw "Missing $exe"}
$report=(New-Item -ItemType Directory -Path "$root\Saved\RoomProof\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
Write-Output "Listen room evidence in $report"
$children=@()
$clock=[Diagnostics.Stopwatch]::StartNew()
try{
    $roles=if($ReplaceGuest){'Listen','Leaving','Guest'}else{'Listen','Guest'}
    foreach($role in $roles){
        $dir=(New-Item -ItemType Directory -Path "$report\$role").FullName
        $log=Join-Path $dir 'Game.log'
        $url=if($role -eq 'Listen'){
            if($Motion){"/Engine/Maps/Entry?game=/Script/ModArena.$($game)?Arena=$($arena)?Mode=$($mode)?Profile=Foundry?BotSlots=0?Front=Room?listen"}
            else{'/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?Profile=Foundry?Front=Room?listen'}
        }else{"127.0.0.1:$Port"}
        if($Identity){
            # Both guests ask for the host's side. Force the tie-break to a
            # nondefault team and test a name collision on the replacement.
            if($role -eq 'Listen'){$url=$url.Replace('?Mode=DM','?Mode=TDM')}
        }
        $start=[Diagnostics.ProcessStartInfo]::new()
        $start.FileName=$exe
        $start.WorkingDirectory=$root
        $start.WindowStyle='Hidden'
        $start.UseShellExecute=$false
        $start.CreateNoWindow=$true
        $start.RedirectStandardOutput=$true
        $options=$prefix+@($url,'-game','-MULTIHOME=127.0.0.1','-nullrhi','-NoSteam','-unattended',
            '-nosound','-NoShaderCompile','-NoLiveCoding','-nop4','-NoSplash','-ExecCmds=t.MaxFPS 120',"-UserDir=$dir","-AbsLog=$log")
        $options+='-NoMessaging'
        if($Motion){$options+=@('-ListenMotionProof','-FORCELOGFLUSH','-NoTraceServer')}
        if(!$PackageRoot){
            $options+=@('-DisablePlugins=ModelContextProtocol',
                '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False')
        }
        if($role -eq 'Leaving'){
            # Test both unready departure and departure after the countdown starts.
            if($DropCountdown){$options+=@('-RoomProof','-ReplaceDuringCountdown')}
            else{$options+='-SECONDS=4'}
        }else{$options+='-RoomProof'}
        if($role -eq 'Listen'){
            if($DropCountdown){$options+='-ReplaceDuringCountdown'}
            $options+="-port=$Port"
            if($ReplaceGuest){$options+='-ArenaStats'}
        }
        if($Identity){
            # Use the same saved settings as the visible profile screen. URL
            # options would duplicate the values supplied by UArenaLocalPlayer.
            $alias=if($role -eq 'Leaving'){'Juniper'}else{'Cobalt'}
            $style=@{Listen=2;Leaving=1;Guest=3}[$role]
            $options+="-ini:GameUserSettings:[ModArena.Identity]:Display=$alias,[ModArena.Identity]:Team=1,[ModArena.Identity]:Style=$style"
        }
        foreach($option in $options){$start.ArgumentList.Add($option)}
        $proc=[Diagnostics.Process]::Start($start)
        $children+=$proc
        $proc.BeginOutputReadLine()
        if($role -eq 'Listen'){
            do{
                if($proc.HasExited -or $clock.Elapsed.TotalSeconds -gt 40){throw "Listen process did not bind. See $log"}
                Start-Sleep -Milliseconds 400
                $endpoint=Get-NetUDPEndpoint -LocalPort $Port -OwningProcess $proc.Id -ErrorAction SilentlyContinue
            }while(!$endpoint)
            if($endpoint.LocalAddress -ne '127.0.0.1'){throw 'Expected loopback-only listen endpoint'}
        }elseif($role -eq 'Leaving'){
            if(!$proc.WaitForExit(45000) -or $proc.ExitCode -or !(Select-String -LiteralPath $log -SimpleMatch 'Welcomed by server' -Quiet)){
                throw "Unready guest failed to join and leave. See $log"
            }
            if($DropCountdown -and !(Select-String -LiteralPath $log -SimpleMatch 'ROOMPROOF leaving after voting' -Quiet)){
                throw 'Guest never reached the first countdown'
            }
            $guestLeaveDeadline=$clock.Elapsed.TotalSeconds+5
            do{
                Start-Sleep -Milliseconds 200
                $stream=Get-ChildItem -LiteralPath "$report\Listen" -Recurse -File -Filter '*.jsonl'|Select-Object -First 1
            }until(($stream -and (Select-String -LiteralPath $stream.FullName -SimpleMatch 'participant.leave' -Quiet)) -or $clock.Elapsed.TotalSeconds -gt $guestLeaveDeadline)
            if(!$stream -or !(Select-String -LiteralPath $stream.FullName -SimpleMatch 'participant.leave' -Quiet)){
                throw 'Missing departure after guest closed'
            }
        }
    }
    while(($children | Where-Object {!$_.HasExited}) -and $clock.Elapsed.TotalSeconds -lt $TimeoutSeconds){
        Start-Sleep -Milliseconds 400
    }
    $ids=@()
    for($i=0;$i -lt 2;$i++){
        $log=if($i){"$report\Guest\Game.log"}else{"$report\Listen\Game.log"}
        $proc=if($i){$children[-1]}else{$children[0]}
        if(!$proc.HasExited -or $proc.ExitCode){throw "Listen proof timeout or client exit. See $log"}
        $text=Get-Content -LiteralPath $log -Raw
        Select-String -LiteralPath $log -Pattern 'LogTemp: Display: (ROOMPROOF|ROOM countdown|FRONT live)' | ForEach-Object Line
        $live=[regex]::Match($text,"ROOMPROOF live id=(\d+) host=$(1-$i) humansOnly=0")
        if(!$live.Success -or !$text.Contains('ROOMPROOF countdown') -or $text -match 'Error: ROOM|Fatal error|Ensure condition failed'){
            throw "Failed to transition through the waiting room. See $log"
        }
        $ids+=$live.Groups[1].Value
        if(!$i -and (!$text.Contains('ROOMPROOF host refused early start') -or !$text.Contains('ROOM countdown players=2'))){
            throw "Early host or roster gate failed. See $log"
        }
        if($i -and ($text -notmatch 'ROOMPROOF ready id=\d+ dedicated=0' -or !$text.Contains('Welcomed by server'))){
            throw "Guest vote missing. See $log"
        }
    }
    if($DropCountdown){
        $hostLog=Get-Content -LiteralPath "$report\Listen\Game.log" -Raw
        if([regex]::Matches($hostLog,'ROOM countdown players=2').Count -ne 2 -or
           [regex]::Matches($hostLog,'ROOMPROOF first countdown canceled cleanly').Count -ne 1 -or
           [regex]::Matches($hostLog,'FRONT live ').Count -ne 1){throw 'Expected two votes, one canceled start and one live match'}
    }
    if($ids[0] -eq $ids[1]){throw 'Expected two distinct player IDs'}
    if($Motion){
        $clips='MM_Idle','MF_Unarmed_Jog_Fwd','MF_Unarmed_Jog_Right','MM_Idle'
        $observed=@()
        foreach($i in 0,1){
            $role=('Listen','Guest')[$i]
            $text=Get-Content -LiteralPath "$report\$role\Game.log" -Raw
            $events=[regex]::Matches($text,'ROOMPROOF motion host=(\d) peer=(\d+) phase=(\d) clip=(\w+).*?mesh=(\w+).*?weapon=(\w+)')
            if($events.Count -ne 4 -or $text -match 'ROOK skipped|LogTemp: Error:|ROOMPROOF motion failed'){
                throw "Expected four clean remote animation observations in $report\$role\Game.log"
            }
            $peerMesh=$events[0].Groups[5].Value
            $observed+=$peerMesh
            foreach($phase in 0..3){
                $g=$events[$phase].Groups
                if($g[1].Value -ne (1-$i) -or $g[2].Value -ne $ids[1-$i] -or
                   $g[5].Value -cne $peerMesh -or $peerMesh -cnotin $models -or $g[6].Value -cne $weapon -or
                   $g[3].Value -ne $phase -or $g[4].Value -cne $clips[$phase]){
                    throw "Unexpected motion in $role at step $phase. $($events[$phase].Value)"
                }
            }
        }
        if($MotionPack -ne 'default' -and (Compare-Object $models ($observed | Sort-Object -Unique))){
            throw "Incomplete roster coverage for $MotionPack. Observed $observed"
        }
        Write-Output "PASS host and guest each saw remote roster animation advance through idle, jog forward, strafe right and stop ($observed with $weapon)"
    }
    if($ReplaceGuest){
        $events=Get-Content -LiteralPath $stream.FullName|ForEach-Object {ConvertFrom-Json -InputObject $_}
        $changes=@($events|Where-Object event -in 'participant.join','participant.leave')
        if($changes.Count -lt 4 -or $changes[0].actor -ne [int]$ids[0] -or
            $changes[1].event -ne 'participant.join' -or $changes[1].actor -in $ids -or
            $changes[2].event -ne 'participant.leave' -or $changes[2].actor -ne $changes[1].actor -or
            $changes[3].event -ne 'participant.join' -or $changes[3].actor -ne [int]$ids[1] -or
            $changes[3].ms -ne 0){throw 'Unexpected party changes or elapsed time during setup'}
        if($Identity){
            $hostText=Get-Content -LiteralPath "$report\Listen\Game.log" -Raw
            $guestText=Get-Content -LiteralPath "$report\Guest\Game.log" -Raw
            if(!$hostText.Contains('Join succeeded: Juniper') -or !$hostText.Contains('Join succeeded: Cobalt #2')){
                throw 'Expected guest aliases and a disambiguated replacement'
            }
            if($changes[0].value -ne 1 -or $changes[1].value -ne 0 -or $changes[3].value -ne 0 -or
               !$hostText.Contains('FRONT live TDM players=2') -or !$hostText.Contains('style=3 team=0') -or
               !$guestText.Contains('style=2 team=1')){
                throw 'Expected host on blue, guest balanced to red and the correct opposing style on each client'
            }
            Write-Output 'PASS names, preferred team, balancing and replicated team styles'
        }
        Write-Output "PASS guest $($changes[1].actor) left and was replaced before play. Countdown canceled=$DropCountdown"
    }
    Write-Output "PASS loopback listen room players=$($ids -join ',')"
}finally{
    foreach($child in $children){
        if(!$child.HasExited){$child.Kill($true);$null=$child.WaitForExit(3000)}
        $child.Dispose()
    }
}
