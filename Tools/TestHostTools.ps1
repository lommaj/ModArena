#requires -Version 7.4
# One listen server and one independent guest. No public or LAN endpoints.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(60,300)][int]$TimeoutSeconds=145,
    [ValidateSet('DM','TDM','CTF')][string[]]$Mode=@('DM','TDM','CTF')
)
$ErrorActionPreference='Stop'
if($Mode.Count -gt 1){
    foreach($item in $Mode){
        & $PSCommandPath -EngineRoot $EngineRoot -Mode $item -TimeoutSeconds $TimeoutSeconds
    }
    return
}
$playlist=$Mode[0].ToUpperInvariant()
$arena=if($playlist -eq 'CTF'){'Sunlock'}else{'PumpHouse'}
$slots=@{DM=1;TDM=2;CTF=4}[$playlist]
$team=$playlist -ne 'DM'
$port=17882
$root=Split-Path $PSScriptRoot -Parent
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$binary="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $binary).Hash
if(Get-NetUDPEndpoint -LocalPort $port -ErrorAction SilentlyContinue){throw "UDP $port already occupied"}
$folder=(New-Item -ItemType Directory -Path "$root\Saved\HostToolsProof\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
Write-Output "Host controls proof $playlist $arena $folder"
Write-Output "Module SHA-256 $sha"
$cases=@('Cobalt','Juniper')
$logs=@()
$procs=@()
$clock=[Diagnostics.Stopwatch]::StartNew()
try{
    for($i=0;$i -lt 2;++$i){
        $name=$cases[$i]
        $dir=(New-Item -ItemType Directory -Path "$folder\$name").FullName
        $log="$dir\Game.log"
        $logs+=$log
        $url=if($i){"127.0.0.1:$port"}else{
            "/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=$($arena)?Mode=$($playlist)?BotSlots=0?Target=10?TimeLimit=600?Profile=Foundry?Front=Room?listen"
        }
        $opts=@("$root\ModArena.uproject",$url,'-game','-MULTIHOME=127.0.0.1','-nullrhi','-NoSteam','-unattended',
            '-nosound','-NoShaderCompile','-NoLiveCoding','-nop4','-NoSplash','-ExecCmds=t.MaxFPS 120',
            '-NoMessaging','-DisablePlugins=ModelContextProtocol',
            '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
            "-ini:GameUserSettings:[ModArena.Identity]:Display=$name,[ModArena.Identity]:Team=0,[ModArena.Identity]:Style=$($i+1)",
            '-HostToolsProof',"-HostToolsMode=$playlist",'-FORCELOGFLUSH',"-UserDir=$dir","-AbsLog=$log")
        if(!$team){
            $opts+='-HostToolsFlight'
            # Vortex lasts at most 3s. Trigger teardown while this exact
            # effect is moving, without modifying its simulated lifetime.
            if(!$i){$opts+='-ini:Engine:[/Script/OnlineSubsystemUtils.IpNetDriver]:ServerTravelPause=0.5'}
        }
        if(!$i){$opts+=@("-port=$port",'-LocalSession','-ArenaStats',"-HostToolsSync=$folder")}
        $start=[Diagnostics.ProcessStartInfo]::new($exe)
        $start.WorkingDirectory=$root
        $start.UseShellExecute=$false
        $start.WindowStyle='Hidden'
        $start.CreateNoWindow=$true
        $start.RedirectStandardOutput=$true
        foreach($arg in $opts){$start.ArgumentList.Add($arg)}
        $p=[Diagnostics.Process]::Start($start)
        $procs+=$p
        $p.BeginOutputReadLine()
        if(!$i){
            do{
                if($p.HasExited -or $clock.Elapsed.TotalSeconds -gt 45){throw "Host failed to listen. See $log"}
                Start-Sleep -Milliseconds 350
                $bound=Get-NetUDPEndpoint -OwningProcess $p.Id -LocalPort $port -ErrorAction SilentlyContinue
            }while(!$bound)
            if($bound.LocalAddress -ne '127.0.0.1'){throw 'Expected a loopback-only bind'}
        }
    }
    # Pause host edits until the actual guest game log shows the previous
    # lobby or live world, independent of map load and replication latency.
    $gates=@('room-1','room-2','live-2')
    if(!$team){$gates+='flight-2'}
    $gates+=@('room-3','room-4','live-4')
    $index=0
    while($procs |Where-Object {!$_.HasExited}){
        if($index -lt $gates.Count -and (Test-Path -LiteralPath $logs[1])){
            $gate=$gates[$index]
            $phase,$n=$gate.Split('-')
            $marker=if($phase -eq 'room'){"HOSTTOOLS room=$n host=0 "}else{"HOSTTOOLS $phase room=$n host=0 "}
            if(Select-String -LiteralPath $logs[1] -SimpleMatch $marker -Quiet){
                New-Item -ItemType File -Path "$folder\$gate.ok"|Out-Null
                ++$index
                Write-Output "Guest confirmed $gate"
            }
        }
        for($i=0;$i -lt 2;++$i){
            if(!$procs[$i].HasExited){continue}
            if($procs[$i].ExitCode -or !(Select-String -LiteralPath $logs[$i] -SimpleMatch "HOSTTOOLS passed host=$(1-$i)" -Quiet)){
                if(Test-Path -LiteralPath $logs[$i]){
                    Select-String -LiteralPath $logs[$i] -Pattern 'HOSTTOOLS |Fatal error|LogTemp: Error:'|Select-Object -Last 5|ForEach-Object Line
                }
                throw "Early exit. See $($logs[$i])"
            }
        }
        if($clock.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "Timeout in $folder"}
        Start-Sleep -Milliseconds 180
    }
    if($index -ne $gates.Count){throw 'Incomplete guest proof'}
    $pairs=@{}
    $sides=@{}
    for($i=0;$i -lt 2;++$i){
        $text=Get-Content -LiteralPath $logs[$i] -Raw
        $listen=1-$i
        if($procs[$i].ExitCode -or !$text.Contains("HOSTTOOLS passed host=$listen rooms=4 games=2") -or
           $text -match 'Fatal error|Ensure condition failed|LogTemp: Error:|ROOK skipped|HOSTTOOLS failed'){
            throw "Runtime error in $($logs[$i])"
        }
        foreach($r in 1..4){
            $bots=if($r -in 2,3){$slots}else{0}
            if($text -notmatch "HOSTTOOLS room=$r host=$listen owner=(\d+) guest=(\d+) bots=$bots clean"){
                throw "Room $r did not load correctly in $($logs[$i])"
            }
            $ids="$($Matches[1]),$($Matches[2])"
            if(!$i){$pairs[$r]=$ids}
            if($ids -ne $pairs[$r]){throw "Roster differs in room $r"}
            if($i -and !$text.Contains("HOSTTOOLS guest edit refused room=$r")){throw "Guest admin check missing in room $r"}
            if($r -in 2,4){
                if($i -and !$text.Contains("HOSTTOOLS guest reopen refused room=$r")){throw 'Guest reopen not tested'}
                if($team){
                    $perSide=1+$bots/2
                    if($text -notmatch "HOSTTOOLS team room=$r host=$listen mode=$playlist ownerSide=([01]) perSide=$perSide"){
                        throw "Unbalanced $playlist in room $r"
                    }
                    if(!$i){$sides[$r]=[int]$Matches[1]}
                    if($sides[$r] -ne [int]$Matches[1]){throw 'Guest and owner disagree on teams'}
                }
                if(!$text.Contains("HOSTTOOLS countdown room=$r host=$listen ") -or
                   !$text.Contains("HOSTTOOLS live room=$r host=$listen bots=$bots cards=0 snapshots=0 hands=$bots")){
                    throw "Missing live game or equipment check in room $r"
                }
            }
        }
        if(!$team){
            $ordered=@("HOSTTOOLS protection cleared room=2 host=$listen","HOSTTOOLS live room=2 host=$listen ","HOSTTOOLS flight room=2 host=$listen positions=",
                "HOSTTOOLS departing host=$listen active=1 positions=")
            if(!$i){$ordered+='HOSTTOOLS unloading active=1 positions='}
            $ordered+=@("HOSTTOOLS retired room=3 host=$listen","HOSTTOOLS retired room=4 host=$listen",
                "HOSTTOOLS no stale flight host=$listen seconds=","HOSTTOOLS protection cleared room=4 host=$listen","HOSTTOOLS live room=4 host=$listen ")
            $lastMarker=-1
            foreach($needle in $ordered){
                $at=$text.IndexOf($needle,[StringComparison]::Ordinal)
                if($at -le $lastMarker){throw "Missing or out-of-order effect check '$needle' in $($logs[$i])"}
                $lastMarker=$at
            }
        }
        $required=if($i){
            'Welcomed by server','HOSTTOOLS vote room=2','HOSTTOOLS vote room=4'
        }else{
            "HOSTTOOLS applied room=1 from=0 to=$slots","HOSTTOOLS applied room=3 from=$slots to=0",
            'HOSTTOOLS confirmation kept party live','HOSTTOOLS confirmed return',
            "FRONT live $playlist players=2 opponents=0"
        }
        foreach($marker in $required){if(!$text.Contains($marker)){throw "Missing $marker"}}
    }
    $server=Get-Content -LiteralPath $logs[0] -Raw
    if([regex]::Matches($server,"FRONT live $playlist players=2 opponents=0\b").Count -ne 2 -or
       [regex]::Matches($server,"TEAMAI hosted id=").Count -ne $slots){
        throw 'Expected two live starts, with runner bots added only to the first game'
    }
    if(!$team -and !$server.Contains('TEAMAI hosted id=10001 slot=7 team=-1')){
        throw 'Missing reserved neutral Deathmatch runner'
    }
    $sessions=[regex]::Matches($server,'STATS session=([0-9a-fA-F]{32})')
    $files=@(Get-ChildItem -LiteralPath "$folder\Cobalt" -File -Recurse -Filter '*.jsonl')
    if($sessions.Count -ne 4 -or $files.Count -ne 4 -or [regex]::Matches($server,'STATS finished events=\d+ dropped=0').Count -ne 4){
        throw 'Expected four complete server sessions'
    }
    foreach($r in 1..4){
        $file=$files |Where-Object BaseName -eq $sessions[$r-1].Groups[1].Value
        $rows=@(Get-Content -LiteralPath $file.FullName|ConvertFrom-Json)
        $joins=@($rows|Where-Object event -eq participant.join)
        $humans=@($joins|Where-Object actor -lt 10001)
        $bots=@($joins|Where-Object actor -ge 10001)
        $expected=if($r -eq 2){$slots}else{0}
        if($bots.Count -ne $expected){throw "Wrong bot count in room $r"}
        if(!$expected -and ($rows|Where-Object {$_.actor -in 10001..10004})){throw "Stale runner in room $r"}
        if($team){
            $perSide=1+$expected/2
            foreach($side in 0,1){
                if(@($joins|Where-Object value -eq $side).Count -ne $perSide){throw "Unbalanced team $side in room $r"}
            }
            if($r -in 2,4 -and $humans[0].value -ne $sides[$r]){throw "Owner side mismatch in room $r"}
            for($index=0;$index -lt $expected;++$index){
                $id=10001+$index
                $side=($sides[$r]+1+$index)%2
                if(@($bots|Where-Object {$_.actor -eq $id -and $_.value -eq $side}).Count -ne 1 -or
                   !($rows|Where-Object {$_.event -eq 'participant.spawn' -and $_.actor -eq $id})){
                    throw "Bot $id was not spawned on team $side"
                }
            }
        }else{
            if($joins | Where-Object value -ne -1){throw "Unexpected team assignment in DM room $r"}
            if($rows | Where-Object {$_.actor -ge 10001 -and (!$expected -or $_.actor -ne 10001)}){
                throw "Unexpected legacy or inactive DM actor in room $r"
            }
            if($expected -and ($bots[0].actor -ne 10001 -or $bots[0].ms -le 0 -or
               !($rows|Where-Object {$_.event -eq 'participant.spawn' -and $_.actor -eq 10001 -and $_.seq -gt $bots[0].seq}))){
                throw "Missing live DM runner spawn after join in room $r"
            }
        }
        $last=$rows[-1]
        if(!$team -and $r -ge 3){
            if($rows|Where-Object event -in 'impact.damage','score.frags','score.deaths','gear.use','participant.fall'){
                throw "Stale contact, item use or score after changing room $r"
            }
            if($r -eq 4 -and $last.ms -lt 5200){throw 'The next game did not run beyond the old effect lifetime'}
        }
        if($rows[0].event -ne 'round.open' -or $last.event -ne 'round.close' -or
           $rows[0].map -ne $arena -or $humans.Count -ne 2 -or ($humans.actor -join ',') -ne $pairs[$r] -or
           'round.win' -in $rows.event){throw "Unexpected round or players in room $r"}
        if(($r -in 1,3 -and $last.ms -ne 0) -or ($r -in 2,4 -and $last.ms -lt 650)){
            throw "Unexpected elapsed time in room $r"
        }
    }
    if((Get-FileHash -LiteralPath $binary).Hash -ne $sha){throw 'Editor changed during run'}
    if(!$team){Write-Output 'PASS DM moving bot effect active on both peers at travel and host at teardown, absent after travel and 5.2s into fresh play.'}
    Write-Output "PASS $playlist $arena, two players, $slots live bots, guest edits refused, return to room and fresh start without bots. $folder"
}finally{
    foreach($child in $procs){
        if(!$child.HasExited){$child.Kill($true);$null=$child.WaitForExit(5000)}
        $child.Dispose()
    }
}
