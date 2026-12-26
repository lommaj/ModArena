#requires -Version 7.4
# Ordinary solo match URLs. No input, simulated scores, forced teleports or
# reduced test roster. RelayObserve only records the existing steering decisions.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(30,900)][int]$WallSeconds=300,
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+$')][string]$ReviewRun
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=Split-Path -Parent $PSScriptRoot
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
if($ReviewRun){
    $folder=(Resolve-Path -LiteralPath "$root\Saved\RelayCrew\$ReviewRun").Path
    $sha=(Get-Content -LiteralPath "$folder\module.sha256" -Raw).Trim()
}else{
    $sha=(Get-FileHash -LiteralPath $module).Hash
    $folder=(New-Item -ItemType Directory -Path "$root\Saved\RelayCrew\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    $sha | Set-Content -LiteralPath "$folder\module.sha256"
}
Write-Output "Relay crew report $folder"
function Invoke-RelayCrew([string]$Map,[string]$Dir){
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed before launch'}
    New-Item -ItemType Directory -Path $Dir | Out-Null
    $url="/Engine/Maps/Entry?game=/Script/ModArena.RelayMode?Arena=$($Map)?Profile=Foundry?Mode=CTF?Practice=0?Switches=0?RelayCrew=1?Target=1?TimeLimit=600?Front=Match"
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.WindowStyle='Hidden'
    $start.RedirectStandardOutput=$true
    # -SECONDS is the normal engine shutdown timer. Leave room for the
    # countdown, 10-minute clock and results so EndPlay flushes the ledger.
    foreach($arg in @("$root\ModArena.uproject",$url,'-game','-nullrhi','-NoShaderCompile','-NoLiveCoding',
        '-NoMessaging','-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-nosound','-NoSplash','-unattended','-nop4','-UseFixedTimeStep','-FPS=60','-SECONDS=610',
        '-ArenaStats','-RelayObserve',"-UserDir=$Dir","-AbsLog=$Dir\Game.log")){
        $start.ArgumentList.Add($arg)
    }
    $child=[Diagnostics.Process]::Start($start)
    try{
        $child.BeginOutputReadLine()
        if(!$child.WaitForExit($WallSeconds*1000)){
            if(!$child.HasExited){$child.Kill($true);$child.WaitForExit()}
            throw "Relay exceeded $WallSeconds wall seconds"
        }
        if($child.ExitCode){throw "Editor exited $($child.ExitCode)"}
    }finally{$child.Dispose()}
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed during the match'}
}

function Assert-RelaySides($Roster){
    if($Roster.Count -ne 12){throw "Expected 12 participants, found $($Roster.Count)"}
    $bots=@($Roster.Values | Where-Object bot | ForEach-Object actor | Sort-Object)
    if(($bots -join ',') -ne ((10001..10011) -join ',')){throw 'Expected bots 10001 through 10011 and one local player'}
    foreach($side in 0,1){
        $roles=@($Roster.Values | Where-Object team -eq $side | ForEach-Object role | Sort-Object)
        if(($roles -join ',') -ne '0,1,2,3,4,5'){throw "Side $side has incorrect roles [$($roles -join ',')]"}
    }
}

function Set-RelayBarrier($Player,[int]$Role,[int]$Now){
    # Counter telemetry identifies the source but omits its target. Keep upper
    # bounds on capacity and expiry when a prior stronger shield could survive.
    if($Role -notin 1,3,5){return}
    $points=@{1=25;3=40;5=12}[$Role]
    $expires=$Now+@{1=5000;3=6000;5=4000}[$Role]
    if($Player.until -le $Now -or $Player.barrier -eq 0 -or $Role -eq 3){
        $Player.barrier=$points
        $Player.until=$expires
    }else{
        $Player.barrier=[Math]::Max([int]$Player.barrier,$points)
        $Player.until=[Math]::Max([int]$Player.until,$expires)
    }
}

function Confirm-RelayEvents([string]$Map,[string]$Text,$Events,$Report){
    if($Text -match 'LogTemp: Error:|Fatal error|Ensure condition failed|ROOK skipped|MOD rejected|TEAMAI test complete|RELAY dress failure|RelayRolesProof'){
        throw 'Runtime error, fallback outfit or intervention'
    }
    foreach($marker in "Game class is 'RelayMode'","FRONT stage=Match mode=CTF arena=$Map goal=1 bits=0",
        "LOCATION $Map practice=0",'FRONT live CTF players=1 opponents=0','team=0 bones=','team=1 bones=',
        "STATS session=$($Report.session)","STATS finished events=$($Events.Count) dropped=0",'LogExit: Exiting.','Log file closed,'){
        if(!$Text.Contains($marker)){throw "Missing $marker"}
    }
    if([regex]::Matches($Text,'STATS session=').Count -ne 1 -or
       $Text -notmatch "TEAMAI start map=$Map mode=CTF bots=11 nodes=[1-9]\d* defense=0"){
        throw 'Expected a single ordinary 6v6 fortress match'
    }
    # Require the live Trooper mesh for each bot. Repeated spawns and the
    # local player must not mask a missing outfit or a fallback to Rook.
    foreach($botId in 10001..10011){
        if($Text -notmatch "ROSTER dressed SK_Q3F_Trooper style=$botId team=[01] bones=[1-9]\d*\b" -or
           $Text -match "ROOK dressed \S+ style=$botId "){
            throw "Expected the Fortress Trooper for bot $botId"
        }
    }
    if($Events.Count -lt 4 -or $Events[0].event -ne 'round.open' -or $Events[0].ms -ne 0 -or
       $Events[1].event -ne 'mod.active' -or $Events[1].value -ne 1 -or $Events[2].event -ne 'rules.switches' -or
       $Events[2].value -ne 0 -or $Events[-1].event -ne 'round.close'){throw 'Misconfigured or incomplete match stream'}

    $Report.events=$Events.Count
    $roster=@{}
    $started=$false
    $carrier=@(-1,-1) # home, dropped (-2), or held by player ID
    $taken=@(0,0)
    $pending=$null
    $win=$false
    $cast=$null
    $logs=[regex]::Matches($Text,'RELAY support id=(\d+) role=(\d+) allies=(\d+)')
    $decisions=[regex]::Matches($Text,'TEAMAI relay support id=(\d+) team=(\d+) warden=(\d+) partner=(-?\d+) t=(\d+\.\d+) contact=([01]) flagrun=([01])')
    # Archived pre-intent runs are still useful for their original checks.
    # Fresh runs must account for every cast, including partial self-heals.
    $verifyDecisions=!$ReviewRun -or $Text.Contains(' flagrun=')
    if($verifyDecisions -and $decisions.Count -ne $logs.Count){throw 'Expected one bot decision for every cast'}
    $Report.decisionCount=$decisions.Count
    $Report.partnerCount=0
    $casts=0
    $last=0
    $seq=0
    foreach($e in $Events){
        ++$seq
        $kind=$e.event
        $now=[int]$e.ms
        $id=[int]$e.actor
        $v=[int]$e.value
        if($e.seq -ne $seq -or $e.version -ne 1 -or $e.session -cne $Report.session -or $now -lt $last -or
           $e.map -cne $Map -or $e.profile -cne 'FOUNDRY'){throw "Stream identity, order or clock error at $seq"}
        $last=$now
        if($seq -le 3){continue}
        $p=$roster[$id]
        if($kind -in 'round.open','mod.active','rules.switches','participant.team','participant.resume','round.overtime'){
            throw "Unexpected $kind at $seq"
        }
        if($win -and $kind -notin 'participant.leave','round.close'){throw "Unexpected $kind after victory"}
        if(!$p -and $kind -notin 'participant.join','objective.return','round.close'){throw "Unknown actor $id at $seq"}
        if($kind -like 'objective.*' -and $v -notin 0,1){throw "Invalid flag at $seq"}
        if($pending -and ($kind -ne $pending -or $id -ne $Report.capture.actor -or $now -ne $Report.capture.ms -or $v -ne 1)){
            throw "Expected immediate $pending for the carrier at $seq"
        }
        # A new player emits relay.role for the default spawn and again if
        # selecting a nondefault role. Freeze only after initial choices.
        if(!$started -and $kind -notin 'participant.join','participant.spawn','relay.role'){
            Assert-RelaySides $roster
            foreach($member in $roster.Values){$member.initialRole=$member.role}
            $started=$true
        }
        if($cast -and ($cast.ms -ne $now -or $kind -notin 'relay.assist','relay.restore')){
            if($cast.seen.Count -ne $cast.expected -or ($cast.role -eq 2 -and !$cast.heals.Count)){
                throw "Incomplete support for $($cast.actor) at $seq"
            }
            if($cast.partner -ne -1 -and !$cast.seen.ContainsKey($cast.partner)){
                throw "Planned ally $($cast.partner) never received support from $($cast.actor) at $seq"
            }
            $cast=$null
        }
        switch($kind){
            'participant.join' {
                if($started -or $p -or $id -lt 0 -or $v -notin 0,1){throw "Invalid join at $seq"}
                $p=[pscustomobject]@{actor=$id;team=$v;bot=($id -ge 10001);lives=0;alive=$false;role=-1;initialRole=-1;
                    casts=0;assistsReceived=0;ready=0;barrier=0;until=0;deaths=0;damage=0}
                $roster[$id]=$p
                $Report.roster+=$p
            }
            'participant.leave' {if(!$win){throw "Left before victory at $seq"}}
            'participant.spawn' {
                if($v -ne $p.lives+1 -or $id -in $carrier -or $Events[$seq].event -ne 'relay.role' -or
                   $Events[$seq].actor -ne $id -or $Events[$seq].ms -ne $now){throw "Bad spawn or missing role at $seq"}
                ++$p.lives
                $p.alive=$true
                $p.role=-1
            }
            'relay.role' {
                if(!$p.alive -or $v -notin 0..5 -or ($started -and $v -ne $p.initialRole)){throw "Unexpected role at $seq"}
                $p.role=$v
                $p.barrier=0
                $p.until=0
            }
            'score.deaths' {
                if(!$p.alive -or $p.deaths+1 -ne $v -or $id -in $carrier){throw "Invalid death at $seq"}
                ++$p.deaths
                $p.alive=$false
                $p.barrier=0
            }
            'impact.damage' {
                if(!$p.alive -or $v -lt 1 -or $v -gt 300){throw "Invalid damage at $seq"}
                $p.damage+=$v
            }
            'relay.support' {
                if(!$p.bot -or !$p.alive -or $p.role -ne $v -or $now+1 -lt $p.ready -or $casts -ge $logs.Count){
                    throw "Illegal or unlogged support at $seq"
                }
                $groups=$logs[$casts].Groups
                ++$casts
                $expected=[int]$groups[3].Value
                if([int]$groups[1].Value -ne $id -or [int]$groups[2].Value -ne $v -or $expected -gt 5 -or
                   ($v -in 3,4 -and $expected)){throw "Support log mismatch at $seq"}
                $partner=-1
                if($verifyDecisions){
                    $decision=$decisions[$casts-1].Groups
                    $partner=[int]$decision[4].Value
                    $at=1000*[double]::Parse($decision[5].Value,[Globalization.CultureInfo]::InvariantCulture)
                    if([int]$decision[1].Value -ne $id -or [int]$decision[2].Value -ne $p.team -or
                       [int]$decision[3].Value -ne $v -or [Math]::Abs($at-$now) -gt 2){
                        throw "Mismatched bot support decision at $seq"
                    }
                    if($v -in 3,4 -and ($partner -ne -1 -or ($decision[6].Value -eq '0' -and $decision[7].Value -eq '0'))){
                        throw "Self-only support used without personal contact or flag objective at $seq"
                    }
                    if($partner -ne -1){++$Report.partnerCount}
                }
                $cast=@{ms=$now;actor=$id;role=$v;team=$p.team;expected=$expected;seen=@{};heals=@{};partner=$partner}
                $p.ready=$now+14000
                Set-RelayBarrier $p $v $now
                ++$p.casts
                ++$Report.casts[$v]
            }
            'relay.assist' {
                $injector=(!$cast -or $cast.ms -ne $now -or $cast.role -ne 2) -and
                    $seq -ge 2 -and $Events[$seq-2].event -eq 'relay.restore' -and $Events[$seq-2].ms -eq $now -and
                    $v -eq 2 -and $p.role -eq 2 -and $p.alive -and
                    $roster[[int]$Events[$seq-2].actor].team -eq $p.team -and [int]$Events[$seq-2].actor -ne $id
                if($injector){
                    ++$p.assistsReceived
                    ++$Report.assists[$v]
                }else{
                    if(!$cast -or $v -notin 0,1,2,5 -or $cast.role -ne $v -or !$p.alive -or $cast.actor -eq $id -or
                       $cast.team -ne $p.team -or $cast.seen.ContainsKey($id)){throw "Invalid support recipient at $seq"}
                    $cast.seen[$id]=$true
                    if($v -eq 2 -and ($Events[$seq].event -ne 'relay.restore' -or $Events[$seq].actor -ne $id -or
                        $Events[$seq].ms -ne $now)){throw "Mender assist missing restoration at $seq"}
                    if($v -eq 5 -and $p.role -ne 5){$p.ready=[Math]::Max($now,[int]$p.ready-4000)}
                    Set-RelayBarrier $p $v $now
                    ++$p.assistsReceived
                    ++$Report.assists[$v]
                }
            }
            'relay.restore' {
                # Mender's contact heal is recorded immediately before its counter; injector heal precedes its assist.
                $counter=$Events[$seq].event -eq 'relay.counter' -and $Events[$seq].actor -eq $id -and $Events[$seq].ms -eq $now
                $injector=(!$cast -or $cast.ms -ne $now -or $cast.role -ne 2) -and
                    $Events[$seq].event -eq 'relay.assist' -and $Events[$seq].value -eq 2 -and $Events[$seq].ms -eq $now -and
                    $Events[$seq].actor -ne $id -and $roster[[int]$Events[$seq].actor].team -eq $p.team
                if(!$p.alive -or $v -lt 0 -or $v -gt 35){throw "Invalid restoration at $seq"}
                if($counter){
                    if($v -lt 1 -or $v -gt 8 -or $p.role -ne 2){throw "Invalid contact heal at $seq"}
                }elseif($injector){
                    if($v -gt 30){throw "Invalid injector heal at $seq"}
                }else{
                    if(!$cast -or $cast.role -ne 2 -or $cast.heals.ContainsKey($id) -or
                       ($cast.actor -ne $id -and !$cast.seen.ContainsKey($id))){throw "Invalid Mender pulse at $seq"}
                    $cast.heals[$id]=$true
                }
                $Report.restored+=$v
            }
            'relay.counter' {
                if(!$p.bot -or !$p.alive -or $v -ne $p.role){throw "Unauthorized counter at $seq"}
                if($v -eq 0){$p.ready=[Math]::Max($now,[int]$p.ready-2000)}
                ++$Report.counters[$v]
            }
            'relay.absorb' {
                if(!$p.alive -or $v -le 0 -or $v -gt $p.barrier -or $now -gt $p.until+1){throw "Invalid barrier spend at $seq"}
                $p.barrier-=$v
                $Report.absorbed+=$v
            }
            'objective.take' {
                if(!$p.alive -or $p.team -eq $v -or $carrier[$v] -ge 0){throw "Invalid flag take at $seq"}
                $carrier[$v]=$id
                $taken[$v]=$now
            }
            'objective.drop' {
                if($carrier[$v] -ne $id){throw "Drop without possession at $seq"}
                $carrier[$v]=-2
            }
            'objective.return' {
                if($carrier[$v] -eq -1 -or ($carrier[$v] -ge 0 -and $carrier[$v] -ne $id) -or
                   ($carrier[$v] -eq -2 -and $id -ne -1 -and (!$p -or $p.team -ne $v))){throw "Invalid return at $seq"}
                $carrier[$v]=-1
            }
            'objective.capture' {
                if(!$p.bot -or !$p.alive -or $carrier[$v] -ne $id -or $carrier[1-$v] -ne -1 -or $now -le $taken[$v]){
                    throw "Capture without travel, possession or a home flag at $seq"
                }
                $carrier[$v]=-1
                $Report.capture=[ordered]@{actor=$id;team=$p.team;role=$p.role;ms=$now;carryMs=($now-$taken[$v])}
                $pending='score.team'
            }
            'score.team' {
                if($pending -ne 'score.team'){throw "Unmatched team point at $seq"}
                $Report.score[$p.team]=$v
                $pending='round.win'
            }
            'round.win' {
                if($pending -ne 'round.win' -or $now -ge 600000){throw 'No decisive one-capture victory inside the clock'}
                $pending=$null
                $win=$true
                $Report.winner=$id
                $Report.matchMs=$now
            }
            'round.close' {if(!$win -or $seq -ne $Events.Count){throw 'Early close or no victory'}}
            default {if($kind -like 'relay.*' -or $kind -like 'objective.*'){throw "Unknown $kind at $seq"}}
        }
    }
    Assert-RelaySides $roster
    if(!$win -or !$casts -or $casts -ne $logs.Count -or !($Report.assists -gt 0)){throw 'Missing decisive victory, casts or assists'}
    $shown=@{}
    foreach($p in $roster.Values){
        $role=$p.role
        $visible=[int]$p.bot
        if(!$Text.Contains("RELAY dress id=$($p.actor) role=$role show=$visible alive=1")){
            throw "Missing role $role yoke verification for $($p.actor)"
        }
        if($p.bot){
            $shown[$role]=$true
            $alive="RELAY dress id=$($p.actor) role=$role show=1 alive=1"
            $dead="RELAY dress id=$($p.actor) role=$role show=0 alive=0"
            $pos=$Text.IndexOf($alive,[StringComparison]::Ordinal)
            for($life=2;$life -le $p.lives;$life++){
                $hidden=$Text.IndexOf($dead,$pos,[StringComparison]::Ordinal)
                if($hidden -lt 0){throw "Class badge still visible before life $life for $($p.actor)"}
                $pos=$Text.IndexOf($alive,$hidden,[StringComparison]::Ordinal)
                if($pos -lt 0){throw "Class badge missing on life $life for $($p.actor)"}
            }
        }
    }
    if($shown.Count -ne 6){throw 'Expected all six yokes on live bots'}
    if(!($roster.Values | Where-Object { $_.bot -and $_.lives -gt 1 })){throw 'No bot respawned in the full crew'}
}

$results=foreach($map in 'Sunlock','Cableworks'){
    $dir=Join-Path $folder $map
    $report=[ordered]@{map=$map;sha256=$sha;result='fail';problem='';session='';events=0;roster=@();score=@(0,0);
        casts=@(0,0,0,0,0,0);assists=@(0,0,0,0,0,0);counters=@(0,0,0,0,0,0);restored=0;absorbed=0;
        capture=$null;winner=$null;matchMs=$null}
    try{
        if(!$ReviewRun){Invoke-RelayCrew $map $dir}
        $files=@(Get-ChildItem -LiteralPath $dir -Recurse -File -Filter '*.jsonl')
        if($files.Count -ne 1){throw 'Expected one isolated match stream'}
        $report.session=$files[0].BaseName
        $text=Get-Content -LiteralPath "$dir\Game.log" -Raw
        $events=@(Get-Content -LiteralPath $files[0].FullName | ForEach-Object {ConvertFrom-Json -InputObject $_})
        Confirm-RelayEvents $map $text $events $report
        $report.result='pass'
        Write-Host "PASS $map 6v6 score=$($report.score -join '-') winner=$($report.winner) ms=$($report.matchMs) casts=$($report.casts -join ',') assists=$($report.assists -join ',')"
    }catch{
        $report.problem=$_.Exception.Message
        Write-Warning "$map $($report.problem) at line $($_.InvocationInfo.ScriptLineNumber). See $dir\Game.log"
    }
    [pscustomobject]$report
}
if(!$ReviewRun){$results | ConvertTo-Json -Depth 6 -AsArray | Set-Content -LiteralPath "$folder\Results.json"}
if('fail' -in $results.result){throw "Relay crew verification failed. See $folder"}
