#requires -Version 7.4
# Ordinary solo match URLs. No input, simulated scores, forced teleports or
# reduced test roster. RelayObserve only records the existing steering decisions.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(30,900)][int]$WallSeconds=180,
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+$')][string]$ReviewRun
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=Split-Path -Parent $PSScriptRoot
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
if($ReviewRun){
    $folder=(Resolve-Path -LiteralPath "$root\Saved\RelayMatch\$ReviewRun").Path
    $sha=(Get-Content -LiteralPath "$folder\module.sha256" -Raw).Trim()
}else{
    $sha=(Get-FileHash -LiteralPath $module).Hash
    $folder=(New-Item -ItemType Directory -Path "$root\Saved\RelayMatch\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    $sha | Set-Content -LiteralPath "$folder\module.sha256"
}
Write-Output "Relay match report $folder"
function Invoke-RelayMatch([string]$Map,[string]$Dir){
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed before launch'}
    New-Item -ItemType Directory -Path $Dir | Out-Null
    $url="/Engine/Maps/Entry?game=/Script/ModArena.RelayMode?Arena=$($Map)?Profile=Foundry?Mode=CTF?Practice=0?Switches=0?Target=2?TimeLimit=600?Front=Match"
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

function Read-RelayMatch([string]$Map,[string]$Dir,$Report){
    $text=Get-Content -LiteralPath "$Dir\Game.log" -Raw
    if($text -match 'LogTemp: Error:|Fatal error|Ensure condition failed|ROOK skipped|MOD rejected|TEAMAI test complete'){
        throw 'Runtime error, fallback model or scripted gameplay'
    }
    foreach($marker in "Game class is 'RelayMode'","FRONT stage=Match mode=CTF arena=$Map goal=2 bits=0",
        "LOCATION $Map practice=0",'FRONT live CTF players=1 opponents=0','team=0 bones=','team=1 bones='){
        if(!$text.Contains($marker)){throw "Missing $marker"}
    }
    if($text -notmatch "TEAMAI start map=$Map mode=CTF bots=3 nodes=[1-9]\d* defense=0"){
        throw 'Expected three bots on the normal fortress route graph'
    }
    # Require the live Trooper mesh for each bot. Repeated spawns and the
    # local player must not mask a missing outfit or a fallback to Rook.
    foreach($botId in 10001..10003){
        if($text -notmatch "ROSTER dressed SK_Q3F_Trooper style=$botId team=[01] bones=[1-9]\d*\b" -or
           $text -match "ROOK dressed \S+ style=$botId "){
            throw "Expected the Fortress Trooper for bot $botId"
        }
    }
    $files=@(Get-ChildItem -LiteralPath $Dir -Recurse -File -Filter '*.jsonl')
    if($files.Count -ne 1 -or [regex]::Matches($text,'STATS session=').Count -ne 1){throw 'Expected one isolated match stream'}
    $Report.session=$files[0].BaseName
    $events=@(Get-Content -LiteralPath $files[0].FullName | ForEach-Object {ConvertFrom-Json -InputObject $_})
    if(!$text.Contains("STATS session=$($Report.session)") -or !$text.Contains("STATS finished events=$($events.Count) dropped=0") -or
       $events.Count -lt 4 -or $events[0].event -ne 'round.open' -or $events[0].ms -ne 0 -or
       $events[1].event -ne 'mod.active' -or $events[1].value -ne 2 -or $events[2].event -ne 'rules.switches' -or
       $events[2].value -ne 0 -or $events[-1].event -ne 'round.close'){throw 'Incomplete or misconfigured match stream'}

    $Report.events=$events.Count
    $roster=@{}
    $score=@(0,0)
    $ready=@{}
    $shield=@{}
    $shieldEnd=@{}
    $cast=$null
    # Flag state is home (-1), on the ground (-2), or the carrier actor ID.
    $carrier=@(-1,-1)
    $taken=@(0,0)
    $lastMs=0
    $seq=0
    $pending=$null
    $win=$null
    foreach($e in $events){
        ++$seq
        if($e.version -ne 1 -or $e.session -cne $Report.session -or $e.seq -ne $seq -or $e.ms -lt $lastMs -or
           $e.map -cne $Map -or $e.profile -cne 'FOUNDRY'){throw "Stream identity, order or clock error at $seq"}
        $lastMs=$e.ms
        $id=[int]$e.actor
        $v=[int]$e.value
        $key=[string]$id
        $p=$roster[$key]
        if($id -ge 0 -and !$p -and $e.event -ne 'participant.join'){throw "Unregistered actor $id at $seq"}
        if($e.event -like 'objective.*' -and $v -notin 0,1){throw "Invalid flag at $seq"}
        if($pending -and $e.event -ne 'score.team'){throw "Capture without a team point at $seq"}
        if($win -and $e.event -notin 'participant.leave','round.close'){throw "Unexpected $($e.event) after victory"}
        switch($e.event){
            'participant.join' {
                if($p -or $id -lt 0 -or $v -notin 0,1){throw "Invalid join at $seq"}
                $p=[pscustomobject]@{actor=$id;team=$v;bot=($id -ge 10001);lives=0;role=$null;casts=0;counters=0;assistsReceived=0;
                    damageTaken=0;absorbed=0;frags=0;deaths=0;pads=0;takes=0;captures=0;routeSeen=$false;carried=$false;unsticks=0}
                $roster[$key]=$p
                $ready[$key]=0
                $Report.roster+=$p
            }
            'participant.team' {throw 'Unexpected mid-match roster change'}
            'participant.leave' {if(!$win){throw 'Participant left before victory'}}
            'participant.spawn' {
                if($v -ne ($p.lives+1) -or $id -in $carrier){throw "Invalid respawn at $seq"}
                ++$p.lives
                $p.role=$null
            }
            'relay.role' {
                if($v -notin 0,1){throw "Invalid role at $seq"}
                $p.role=$v
                $shield[$key]=0
            }
            'relay.support' {
                if(!$p.bot -or !$p.lives -or $v -notin 0,1 -or $p.role -ne $v){throw "Cast without matching bot role at $seq"}
                # Cooldown survives a respawn. Only a Courier counter reduces it.
                if($e.ms+1 -lt $ready[$key]){throw "Early support cast at $seq"}
                $ready[$key]=$e.ms+14000
                $cast=$e
                if($v){$shield[$key]=25;$shieldEnd[$key]=$e.ms+5000}
                ++$p.casts
                ++$Report.casts[$v]
            }
            'relay.counter' {
                if(!$p.bot -or $v -notin 0,1 -or $p.role -ne $v){throw "Invalid counter at $seq"}
                if(!$v){$ready[$key]-=2000}
                ++$p.counters
                ++$Report.counters[$v]
            }
            'relay.assist' {
                if(!$cast -or !$p.lives -or $cast.ms -ne $e.ms -or $cast.value -ne $v -or
                   $cast.actor -eq $id -or $roster[[string]$cast.actor].team -ne $p.team){throw "Invalid assist at $seq"}
                if($v){$shield[$key]=25;$shieldEnd[$key]=$e.ms+5000}
                ++$p.assistsReceived
                ++$Report.assists[$v]
            }
            'relay.absorb' {
                if($v -le 0 -or $v -gt $shield[$key] -or $e.ms -gt $shieldEnd[$key]){
                    throw "Shield consumption outside a live 25-point barrier at $seq"
                }
                $shield[$key]-=$v
                $p.absorbed+=$v
                $Report.absorbed+=$v
            }
            'impact.damage' {
                if(!$p.lives -or $v -lt 1 -or $v -gt 300){throw "Invalid damage at $seq"}
                $p.damageTaken+=$v
                $Report.damage+=$v
            }
            'movement.pad' {++$p.pads}
            'score.frags' {
                if(!$p.bot -or $v -ne ($p.frags+1)){throw "Invalid frag at $seq"}
                ++$p.frags
            }
            'score.deaths' {
                if(!$p.damageTaken -or $v -ne ($p.deaths+1)){throw "Invalid death at $seq"}
                $shield[$key]=0
                ++$p.deaths
            }
            'objective.take' {
                if(!$p.bot -or $p.team -eq $v -or $carrier[$v] -ge 0){throw "Invalid flag take at $seq"}
                $carrier[$v]=$id
                $taken[$v]=$e.ms
                ++$p.takes
            }
            'objective.drop' {
                if($carrier[$v] -ne $id){throw "Non-carrier dropped flag at $seq"}
                $carrier[$v]=-2
                ++$Report.drops
            }
            'objective.return' {
                if($carrier[$v] -eq -1 -or ($carrier[$v] -ge 0 -and $carrier[$v] -ne $id) -or
                   ($carrier[$v] -eq -2 -and $id -ge 0 -and $p.team -ne $v)){throw "Invalid return at $seq"}
                $carrier[$v]=-1
                ++$Report.returns
            }
            'objective.capture' {
                if(!$p.bot -or $carrier[$v] -ne $id -or $carrier[1-$v] -ne -1 -or $e.ms -le $taken[$v]){
                    throw "Capture without travel, possession or a home flag at $seq"
                }
                $carrier[$v]=-1
                ++$p.captures
                $pending=[pscustomobject]@{actor=$id;team=$p.team;ms=$e.ms;carryMs=($e.ms-$taken[$v])}
                $Report.captures+=$pending
            }
            'score.team' {
                if(!$pending -or $id -ne $pending.actor -or $e.ms -ne $pending.ms -or $v -ne (1+$score[$p.team])){
                    throw "Unmatched team point at $seq"
                }
                $score[$p.team]=$v
                $pending=$null
            }
            'round.overtime' {throw 'Reached the clock limit before the target'}
            'round.win' {
                if(!$p.bot -or $v -ne 2 -or $score[$p.team] -ne 2 -or $score[1-$p.team] -ge 2 -or
                   $events[$seq-2].event -ne 'score.team' -or $events[$seq-2].actor -ne $id -or
                   $events[$seq-2].ms -ne $e.ms -or $e.ms -ge 600000){throw 'Missing decisive two-capture bot victory'}
                $win=$e
                $Report.winner=$id
                $Report.matchMs=$e.ms
            }
        }
    }
    $Report.score=$score
    $bots=@($Report.roster | Where-Object bot)
    if($roster.Count -ne 4 -or ($bots.actor -join ',') -ne '10001,10002,10003' -or
       @($Report.roster | Where-Object team -eq 1).Count -ne 2){throw 'Expected two balanced teams with one human and three bots'}
    foreach($m in [regex]::Matches($text,'TEAMROUTE id=(\d+) carrier=([01]) recover=[01] guard=[01] dropped=[01] detour=(\d+) unsticks=(\d+)')){
        $p=$roster[$m.Groups[1].Value]
        if(!$p.bot -or [int]$m.Groups[3].Value){throw "Unexpected route $($m.Value)"}
        $p.routeSeen=$true
        if($m.Groups[2].Value -eq '1'){$p.carried=$true}
        $p.unsticks=[int]$m.Groups[4].Value
    }
    foreach($p in $Report.roster){
        if(!$p.lives -or $null -eq $p.role){throw "Missing spawn or role for $($p.actor)"}
        $role=[int]($p.actor -eq 10003)
        $shown=[int]$p.bot
        $visible="RELAY dress id=$($p.actor) role=$role show=$shown alive=1"
        $hidden="RELAY dress id=$($p.actor) role=$role show=0 alive=0"
        if(!$text.Contains($visible)){throw "Missing live class visibility for $($p.actor)"}
        # On Cableworks the idle player may be the only casualty. Check the
        # actual respawn, including the local player's hidden first-person badge.
        $pos=$text.IndexOf($visible,[StringComparison]::Ordinal)
        for($life=2;$life -le $p.lives;$life++){
            $gone=$text.IndexOf($hidden,$pos,[StringComparison]::Ordinal)
            if($gone -lt 0){throw "Missing class cleanup before life $life for $($p.actor)"}
            $pos=$text.IndexOf($visible,$gone,[StringComparison]::Ordinal)
            if($pos -lt 0){throw "Missing class appearance on life $life for $($p.actor)"}
        }
        if(!$p.bot){continue}
        $marker="id=$($p.actor) team=$($p.team) warden=$role"
        if($p.role -ne $role -or !$text.Contains("TEAMAI relay role $marker") -or
           [regex]::Matches($text,"TEAMAI relay support $marker ").Count -ne $p.casts){
            throw "Bot role or support markers disagree with telemetry for $($p.actor)"
        }
        if(!$p.routeSeen -or ($p.captures -and !$p.carried)){throw "Missing steering observation for $($p.actor)"}
        if(!$p.casts){$Report.gaps+="Bot $($p.actor) did not cast"}
    }
    if(!$Report.absorbed){$Report.gaps+='No shield consumed'}
    foreach($role in 0,1){
        $label=@('Courier','Warden')[$role]
        if(!$Report.assists[$role]){$Report.gaps+="No $label assist"}
        if(!$Report.counters[$role]){$Report.gaps+="No $label counter"}
    }
    if(!$Report.damage -or !($bots.frags -gt 0) -or !($Report.roster.lives -gt 1)){throw 'Missing regular combat and respawn'}
    if(!($bots.lives -gt 1)){$Report.gaps+='Only the local player respawned. TestRelayCrew checks bot respawns on both maps.'}
    if(!$Report.casts[0] -or !$Report.casts[1]){throw 'Both Courier and Warden must use their abilities'}
    if(!$win){throw "No victory at two captures, score $($score -join '-')"}
}

$results=foreach($map in 'Sunlock','Cableworks'){
    $dir=Join-Path $folder $map
    $report=[ordered]@{map=$map;sha256=$sha;result='fail';problem='';session='';events=0;roster=@();score=@();captures=@();
        casts=@(0,0);assists=@(0,0);counters=@(0,0);damage=0;absorbed=0;drops=0;returns=0;winner=$null;matchMs=$null;
        gaps=@('Local player idle. Human role selection and casting require a separate input test.')}
    try{
        if(!$ReviewRun){Invoke-RelayMatch $map $dir}
        Read-RelayMatch $map $dir $report
        $report.result='pass'
        Write-Host "PASS $map score=$($report.score -join '-') winner=$($report.winner) ms=$($report.matchMs) courierCasts=$($report.casts[0]) wardenCasts=$($report.casts[1]) damage=$($report.damage)"
    }catch{
        $report.problem=$_.Exception.Message
        Write-Warning "$map $($report.problem). See $dir\Game.log"
    }
    [pscustomobject]$report
}
if(!$ReviewRun){$results | ConvertTo-Json -Depth 6 -AsArray | Set-Content -LiteralPath "$folder\Results.json"}
if('fail' -in $results.result){throw "Relay match verification failed. See $folder"}
