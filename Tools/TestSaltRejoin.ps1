#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(0,65535)][int]$Port=0,
    [ValidateRange(90,420)][int]$TimeoutSeconds=185
)
$ErrorActionPreference='Stop'
if($Port -and $Port -lt 1024){throw 'Use 0 for a free port or specify a non-privileged port'}
$project=Split-Path $PSScriptRoot -Parent
$editor=(Get-Item -LiteralPath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe").FullName
$uproject=(Get-Item -LiteralPath "$project\ModArena.uproject").FullName
$hash=(Get-FileHash -LiteralPath "$project\Binaries\Win64\UnrealEditor-ModArena.dll").Hash
$run=(New-Item -ItemType Directory -Path "$project\Saved\SaltRejoin\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$owned=[ordered]@{}
$clock=[Diagnostics.Stopwatch]::StartNew()

function Start-SaltPeer([string]$Role){
    $start=[Diagnostics.ProcessStartInfo]::new($editor)
    $start.WorkingDirectory=$project
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.WindowStyle='Hidden'
    $start.Environment['TMP']=$start.Environment['TEMP']="$project\Intermediate"
    $log="$run\$Role.log"
    if($Role -eq 'server'){
        $options=@('/Engine/Maps/Entry?game=/Script/ModArena.SaltRunMode?Arena=Saltworks?Front=Room?Mode=SALTRUN?Profile=Foundry',
            '-server',"-port=$Port",'-HumansOnly','-ArenaMaxPlayers=2','-ArenaStats')
    }else{
        $options=@("127.0.0.1:$Port",'-game')
    }
    foreach($option in @($uproject)+$options+@(
        '-SaltRejoinProof',"-SaltRejoinRole=$($owned.Count)","-SaltRejoinSync=$run","-SaltRejoinPort=$Port",'-NoMessaging','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-nullrhi','-nosound','-unattended','-NoSteam','-NoShaderCompile','-NoSplash','-NoLiveCoding',
        '-MULTIHOME=127.0.0.1','-nop4','-ExecCmds=t.MaxFPS 60',"-UserDir=$run\$Role",'-FORCELOGFLUSH',"-AbsLog=$log")){
        $start.ArgumentList.Add($option)
    }
    $owned[$Role]=[Diagnostics.Process]::Start($start)
}

function Read-SaltPeer([string]$Role){
    $path="$run\$Role.log"
    if(!(Test-Path -LiteralPath $path)){return ''}
    $file=[IO.File]::Open($path,'Open','Read',[IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete)
    try{
        $reader=[IO.StreamReader]::new($file)
        try{return $reader.ReadToEnd()}finally{$reader.Dispose()}
    }finally{$file.Dispose()}
}

function Wait-SaltPeer([string]$Role,[string]$Marker){
    while($clock.Elapsed.TotalSeconds -lt $TimeoutSeconds){
        $ready=$false
        foreach($name in $owned.Keys){
            $log=Read-SaltPeer $name
            if($log -match '(?im)^.*(?:Fatal error|Ensure condition failed|Assertion failed|LogTemp: Error:|SALT_REJOIN failed|COLLECTOR procedural fallback|TravelFailure:|Failed to bind.*port|Actor channel failed).*?$'){
                throw "$name failed. $($Matches[0])"
            }
            if($owned[$name].HasExited){throw "$name exited early. Code $($owned[$name].ExitCode)"}
            if($Role -eq $name -and $log.Contains($Marker)){$ready=$true}
        }
        if($ready){return}
        Start-Sleep -Milliseconds 200
    }
    throw "Timed out waiting for $Role to report $Marker"
}

function Release-SaltVotes([int]$Room,[string[]]$Peers){
    foreach($votes in 0,1){
        foreach($peer in $Peers){Wait-SaltPeer $peer "SALT_REJOIN room=$Room votes=$votes role="}
        # A lone vote must never be sufficient to start another match.
        if($Room -eq 2 -and $votes -eq 1){Start-Sleep -Milliseconds 3250}
        [IO.File]::WriteAllText("$run\room$Room-$votes.ok",'ready')
    }
}

function Confirm-SaltRejoin {
    $log=Read-SaltPeer server
    if($log -notmatch 'SALT_REJOIN resumed seconds=([0-9]+\.[0-9]+)' -or [double]$Matches[1] -lt 1){
        throw 'No evidence of a paused and resumed Live clock'
    }
    $seats=[regex]::Matches($log,'SALT seat (reserved|restored|rejected reason=\w+|expired)') |
        ForEach-Object {$_.Groups[1].Value}
    if(($seats -join ',') -cne 'reserved,rejected reason=reserved,restored,reserved,expired'){
        throw "Unexpected seat history $seats"
    }
    if([regex]::Matches($log,'ROOM dedicated countdown players=2 ready=2 automatic=0 humansOnly=1').Count -ne 2 -or
       [regex]::Matches($log,'ROOM dedicated ready id=\d+ value=1').Count -ne 4 -or
       $log -match 'ROOM dedicated (countdown canceled|ready id=\d+ value=0)'){throw 'Expected two independent pairs of votes'}
    if([regex]::Matches($log,'SALT_REJOIN spectator refused during reservation').Count -ne 2){throw 'Missing spectator checks'}
    $ids=@()
    foreach($peer in 'server','first','second'){
        $role=$ids.Count
        $markers=[regex]::Matches((Read-SaltPeer $peer),"SALT_REJOIN step=(\w+) role=$role attacker=(\d+) guard=(\d+) hp=(\d+) kit=(\d+) armor=(\d+) wallet=(\d+) spent=(\d+)")
        $sequence=($markers | ForEach-Object {$_.Groups[1].Value}) -join ','
        if($sequence -cne 'buy,armor,spend,save,restore,retry'){throw "Unexpected sequence on $peer. $sequence"}
        $original=[int]$markers[3].Groups[2].Value
        $restored=[int]$markers[4].Groups[2].Value
        $guard=[int]$markers[0].Groups[3].Value
        foreach($i in 0..5){
            $m=$markers[$i]
            if([int]$m.Groups[3].Value -ne $guard -or [int]$m.Groups[2].Value -ne $(if($i -lt 4){$original}else{$restored})){
                throw "Unexpected player substitution on $peer"
            }
            if($i -ge 3){
                $expected=if($peer -eq 'second'){'72/8/0/4/0'}else{'72/8/18/0/1'}
                if($m.Result('$4/$5/$6/$7/$8') -cne $expected){throw "Wrong restored state or leaked wallet on $peer"}
            }
        }
        if(@($original,$guard,$restored|Sort-Object -Unique).Count -ne 3){throw "Reused participant on $peer"}
        $ids+="$original/$guard/$restored"
    }
    if(@($ids|Sort-Object -Unique).Count -ne 1){throw "Peers disagree on participants $ids"}
    $sessions=@([regex]::Matches($log,'STATS session=([A-Fa-f0-9]{32})')|ForEach-Object {$_.Groups[1].Value})
    if($sessions.Count -ne 2 -or $sessions[0] -eq $sessions[1]){throw 'Expected one game session followed by a new room'}
    $summary=foreach($session in $sessions){
        $events=@(Get-Content -LiteralPath "$run\server\Saved\Stats\$session.jsonl"|ForEach-Object {ConvertFrom-Json -InputObject $_})
        if(!$events -or @($events|Where-Object {$_.session -ne $session -or $_.map -ne 'Saltworks' -or
            $_.event -match '^(score\.|round\.win|salt\.retained)'}).Count){throw "Unexpected match change or award in $session"}
        $joins=@($events|Where-Object event -eq 'participant.join')
        $leaves=@($events|Where-Object event -eq 'participant.leave')
        $changes=@($events|Where-Object event -in 'participant.resume','salt.drop','salt.take'|ForEach-Object {"$($_.event)/$($_.actor)/$($_.value)"})
        $want=if($session -eq $sessions[0]){"salt.drop/$original/8,salt.take/$original/8,participant.resume/$restored/$original"}else{''}
        if(($changes -join ',') -cne $want){throw "Wrong equipment or life continuity $changes"}
        $present=[Collections.Generic.HashSet[int]]::new()
        foreach($event in $events){
            if($event.event -eq 'participant.join' -and !$present.Add([int]$event.actor)){
                throw "Duplicate join for $($event.actor) in $session"
            }
            if($event.event -eq 'participant.leave' -and !$present.Remove([int]$event.actor)){
                throw "Unmatched leave for $($event.actor) in $session"
            }
        }
        $transactions=@($events|Where-Object {$_.event -in 'salt.credits','salt.kit','salt.armor','salt.return','impact.armor'})
        if($session -eq $sessions[0]){
            if(($joins.actor -join ',') -cne "$original,$guard,$restored" -or ($joins.value -join ',') -cne '0,1,0'){
                throw 'Expected exactly one attacker replacement, same teams, no unrelated participant'
            }
            # The resident may also log out when the expired room reloads.
            if(($leaves.actor -join ',') -notin "$original,$restored","$original,$restored,$guard" -or
               $leaves[0].seq -ge $joins[2].seq){throw "Wrong disconnect order in $session"}
            if(@($events|Where-Object {$_.actor -eq $restored -and $_.event -eq 'participant.spawn'}).Count){
                throw 'Restored player received a new spawn'
            }
            $a=($transactions|Where-Object actor -eq $original|ForEach-Object {"$($_.event)=$($_.value)"}) -join ','
            $b=($transactions|Where-Object actor -eq $guard|ForEach-Object {"$($_.event)=$($_.value)"}) -join ','
            if($a -cne 'salt.credits=4,salt.kit=8,salt.credits=2,salt.armor=25,salt.credits=0,salt.return=1,impact.armor=7' -or
               $b -cne 'salt.credits=4,salt.kit=3,salt.credits=3,salt.armor=25,salt.credits=1' -or $transactions.Count -ne 12){
                throw "Wrong economy or additional payout. $a / $b"
            }
        }else{
            if($joins.Count -ne 2 -or $leaves.Count -or @($joins.actor|Sort-Object -Unique).Count -ne 2 -or
               $transactions.Count -ne 2 -or ($transactions.event -join ',') -cne 'salt.credits,salt.credits' -or
               ($transactions.value -join ',') -cne '4,4' -or
               (($transactions.actor|Sort-Object) -join ',') -ne (($joins.actor|Sort-Object) -join ',')){
                throw 'Fresh room did not reset both wallets'
            }
        }
        [ordered]@{session=$session;participants=$joins;leaves=$leaves;transactions=$transactions}
    }
    $evidence=foreach($peer in $owned.Keys){
        [ordered]@{role=$peer;pid=$owned[$peer].Id;markers=@((Read-SaltPeer $peer) -split '\r?\n' |
            Where-Object {$_ -match 'SALT_REJOIN|ROOM dedicated (ready|countdown)|SALT seat|ROOM recovered'})}
    }
    [ordered]@{sha256=$hash;port=$Port;original=$original;guard=$guard;restored=$restored
        sessions=$summary;peers=$evidence} | ConvertTo-Json -Depth 7 | Set-Content -LiteralPath "$run\Report.json"
    "PASS $original rejoined as $restored alongside $guard. Restored spent Veil, 72 health, 18 armor and empty wallet. Unrelated seat denied. Both peers voted again after expiry."
}

$reservation=[Net.Sockets.UdpClient]::new()
try{
    $reservation.ExclusiveAddressUse=$true
    $reservation.Client.Bind([Net.IPEndPoint]::new([Net.IPAddress]::Loopback,$Port))
    $Port=$reservation.Client.LocalEndPoint.Port
    $reservation.Dispose()
    "Salt rejoin proof on 127.0.0.1:$Port. Evidence $run"
    Start-SaltPeer server
    Wait-SaltPeer server 'FRONT stage=Room mode=SALTRUN arena=Saltworks'
    $bound=@(Get-NetUDPEndpoint -OwningProcess $owned.server.Id -LocalPort $Port -ErrorAction Stop)
    if($bound.Count -ne 1 -or $bound[0].LocalAddress -ne '127.0.0.1'){throw 'Expected a loopback-only server socket'}
    Start-SaltPeer first
    Wait-SaltPeer server 'SALT_REJOIN first connected'
    Start-SaltPeer second
    Release-SaltVotes 1 server,first,second
    Wait-SaltPeer server 'SALT_REJOIN gap role=0 return=1'
    # The unknown process must fail without consuming the actual player's reservation.
    Start-SaltPeer claimant
    Wait-SaltPeer server 'SALT seat rejected reason=reserved'
    Wait-SaltPeer claimant 'ROOM recovered destination=Setup'
    if(!(Read-SaltPeer claimant).Contains('SALT seat notice reason=reserved')){throw 'Missing reserved-seat notice'}
    [IO.File]::WriteAllText("$run\return.ok",'return')
    Wait-SaltPeer first 'SALT_REJOIN reconnect from setup'
    Wait-SaltPeer server 'SALT_REJOIN gap role=0 return=0'
    Wait-SaltPeer second 'SALT_REJOIN gap role=2 return=0'
    Wait-SaltPeer first 'SALT_REJOIN abandoned to setup'
    Wait-SaltPeer server 'SALT seat expired'
    Wait-SaltPeer server 'SALT_REJOIN clean survivor role=0'
    Wait-SaltPeer second 'SALT_REJOIN clean survivor role=2'
    Start-SaltPeer replacement
    Release-SaltVotes 2 server,second,replacement
    foreach($role in 'server','second','replacement'){Wait-SaltPeer $role 'SALT_REJOIN passed'}
    Confirm-SaltRejoin
}catch{
    foreach($name in $owned.Keys){
        Write-Host "Recent events for $name"
        (Read-SaltPeer $name) -split '\r?\n' | Where-Object {$_ -match 'SALT_REJOIN|SALT seat|ROOM recovered|ROOM dedicated|Error:|Warning:.*net|LogNet:.*(Join|Close)'} |
            Select-Object -Last 10 | ForEach-Object {Write-Host $_}
    }
    throw
}finally{
    $reservation.Dispose()
    foreach($process in $owned.Values){
        try{
            if(!$process.HasExited){
                $process.Kill()
                if(!$process.WaitForExit(10000)){Write-Warning "Could not stop owned PID $($process.Id)"}
            }
        }catch{if(!$process.HasExited){Write-Warning "Error stopping owned PID $($process.Id). $_"}}
        finally{$process.Dispose()}
    }
}
