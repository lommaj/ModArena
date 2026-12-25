#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateSet('Sunlock','Cableworks','2Fort','FacingWorlds','Foundry','PumpHouse','Spillway')][string[]]$Map=@('Sunlock','Cableworks','Foundry'),
    [ValidateSet('CTF','Defense','TDM','Routes','FaceCircuit','FaceBase','FaceRecovery','Knockoff','CanalCrew')][string[]]$Scenario=@('CTF','Defense','TDM'),
    [ValidateSet('Foundry','Orbit')][string]$Profile='Foundry',
    [ValidateRange(30,600)][int]$TimeoutSeconds=120
)
$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$editor=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
if(!(Test-Path -LiteralPath $editor)){throw "Missing editor at $editor"}
$report=(New-Item -ItemType Directory -Path "$project\Saved\TeamBots\$(Get-Date -Format 'yyyyMMdd-HHmmss')-$PID").FullName
Write-Output "Team bot logs and local stats in $report"
$failed=0
foreach($layout in $Map){
    foreach($test in $Scenario){
        $folder=(New-Item -ItemType Directory -Path "$report\$layout-$test").FullName
        $log="$folder\Game.log"
        $crew=$test -eq 'CanalCrew'
        $knockoff=$test -eq 'Knockoff'
        if(($crew -or $knockoff) -and $layout -ne '2Fort'){throw "$test requires 2Fort"}
        $mode=if($test -in 'Defense','Routes','Knockoff','CanalCrew'){'CTF'}else{$test}
        $flag=if($test -eq 'Defense'){'-TeamBotDefense'}else{'-TeamBotTest'}
        $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=$($layout)?Mode=$($mode)?Profile=$Profile"
        $face=$test -in 'FaceCircuit','FaceBase','FaceRecovery'
        if($face){
            if($layout -ne 'FacingWorlds'){throw 'Face scenarios require FacingWorlds'}
            $gameClass=if($test -eq 'FaceBase'){'ArenaMode'}else{'CircuitMode'}
            $url="/Engine/Maps/Entry?game=/Script/ModArena.$($gameClass)?Arena=FacingWorlds?Front=Match?Mode=CTF?Profile=$($Profile)?TimeLimit=0"
            $flag='-FaceMatch'
        }elseif($crew){
            if($Profile -ne 'Foundry'){throw 'CanalCrew requires the Foundry profile'}
            $url='/Engine/Maps/Entry?game=/Script/ModArena.RelayMode?Arena=2Fort?Profile=Foundry?Mode=CTF?Practice=0?Switches=0?RelayCrew=1?Target=3?TimeLimit=180?Front=Match'
            $flag='-CanalMatch'
        }
        $start=[Diagnostics.ProcessStartInfo]::new()
        $start.FileName=$editor
        $start.WorkingDirectory=$project
        $start.WindowStyle='Hidden'
        $start.UseShellExecute=$false
        $start.CreateNoWindow=$true
        $start.RedirectStandardOutput=$true
        $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
        foreach($arg in @("$project\ModArena.uproject",$url,'-game','-nullrhi','-nosound','-NoSplash','-NoShaderCompile','-NoLiveCoding',
                '-NoSteam','-NoMessaging','-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol',
                '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
                '-unattended','-nop4','-UseFixedTimeStep','-FPS=60','-ArenaStats',$flag,"-UserDir=$folder","-AbsLog=$log")){
            $start.ArgumentList.Add($arg)
        }
        if($test -eq 'FaceRecovery'){ $start.ArgumentList.Add('-FaceRecovery') }
        if($knockoff){ $start.ArgumentList.Add('-FortKnockoff') }
        if($crew){
            $start.ArgumentList.Add('-RelayObserve')
            $start.ArgumentList.Add('-SECONDS=186')
        }
        if($test -eq 'Routes') {
            if($layout -notin 'Sunlock','Cableworks','2Fort'){throw 'Routes requires a fortress layout'}
            $start.ArgumentList.Add('-FortressRoutes')
        }
        try {
            $process=[Diagnostics.Process]::Start($start)
            try {
                $process.BeginOutputReadLine()
                if(!$process.WaitForExit($TimeoutSeconds*1000)){
                    $process.Kill()
                    throw 'Timed out'
                }
                if($process.ExitCode -ne 0){throw "Exit $($process.ExitCode)"}
            } finally {$process.Dispose()}
            $contents=Get-Content -LiteralPath $log -Raw
            $complete=if($face){
                $contents.Contains('TEAMAI start map=FacingWorlds mode=CTF bots=8 ') -and $contents.Contains('FACE finished ')
            }elseif($crew){
                $contents.Contains('TEAMAI start map=2Fort mode=CTF bots=12 ') -and
                    $contents -match 'STATS finished events=\d+ dropped=0\b' -and !$contents.Contains('TEAMAI test complete')
            }else{$contents.Contains("TEAMAI result map=$layout mode=$mode") -and $contents.Contains('TEAMAI test complete')}
            if($knockoff -and !$contents.Contains('CANALBOT knockoff recovered')){throw 'Courier did not recover from the bridge knockoff'}
            if(!$complete -or
               $contents -match 'Error: TEAMAI|Fatal error|Ensure condition failed|MOD rejected|STATS finished events=\d+ dropped=[1-9]'){
                throw 'Runtime validation failed'
            }
            $files=@(Get-ChildItem -LiteralPath $folder -Recurse -Filter '*.jsonl' -File)
            if($files.Count -ne 1){throw "Expected one isolated stats file, found $($files.Count)"}
            $events=Get-Content -LiteralPath $files[0].FullName | ForEach-Object {ConvertFrom-Json -InputObject $_}
            if($face){
                if($test -eq 'FaceRecovery'){
                    $returns=@($events | Where-Object { $_.event -eq 'objective.return' -and $_.actor -ge 10001 -and $_.ms -lt 15000 })
                    if(($returns.value | Sort-Object -Unique) -join ',' -ne '0,1' -or !$contents.Contains('home=1,1')){
                        throw 'Both decks must be recovered by players before automatic return'
                    }
                }else{
                    if(!$contents.Contains('lanes=15 ')){throw 'Both teams must cross on both lanes'}
                    $weapon=if($test -eq 'FaceBase'){7}else{4}
                    $shots=[regex]::Matches($contents,"FACEBOT id=(\d+) event=shot range=(\d+) hit=1 slot=$weapon\b")
                    $hits=@($shots | Where-Object { [int]$_.Groups[2].Value -gt 2650 })
                    $sides=@($hits | ForEach-Object { ([int]$_.Groups[1].Value-10001)%2 } | Sort-Object -Unique)
                    if($sides.Count -ne 2){throw 'Expected both scoped defenders to land hits beyond 26.5 m'}
                    foreach($event in 'pickup.health','objective.take','movement.teleport','score.frags'){
                        if($event -notin $events.event){throw "Missing $event"}
                    }
                    $longest=($hits | ForEach-Object { [int]$_.Groups[2].Value } | Measure-Object -Maximum).Maximum
                    $takes=@($events | Where-Object event -eq 'objective.take').Count
                    $caps=@($events | Where-Object event -eq 'objective.capture').Count
                    Write-Output "$test scoped hits=$($hits.Count) longest=$longest cm takes=$takes captures=$caps"
                }
                Select-String -Pattern 'FACE finished|FACE crossing' -LiteralPath $log | ForEach-Object Line
                continue
            }
            if($crew){
                # Validate both teams independently. A long miss or a short hit cannot prove overwatch.
                $joins=@($events | Where-Object { $_.event -eq 'participant.join' -and $_.actor -ge 10001 })
                $longHits=[regex]::Matches($contents,'CANALBOT id=(\d+) team=([01]) role=4 event=scope range=(\d+) hit=1\b')
                foreach($team in 0,1){
                    $ids=@($joins | Where-Object value -eq $team | Select-Object -ExpandProperty actor -Unique)
                    if($ids.Count -ne 6){throw "Expected six bots on team $team, found $($ids.Count)"}
                    if($contents -notmatch "CANALBOT id=\d+ team=$team role=8 event=sentry\b"){throw "Team $team did not deploy a sentry"}
                    foreach($step in 'dispenser','level2','level3','entrance','exit'){
                        if($contents -notmatch "CANALBOT id=\d+ team=$team role=8 event=$step\b"){throw "Team $team missed Engineer action $step"}
                    }
                    $ranges=@($longHits | Where-Object {
                        [int]$_.Groups[2].Value -eq $team -and [int]$_.Groups[1].Value -in $ids -and [int]$_.Groups[3].Value -gt 2650
                    } | ForEach-Object { [int]$_.Groups[3].Value })
                    if(!$ranges.Count){throw "Team $team did not land a scoped hit beyond 26.5 m"}
                    Write-Output "CanalCrew team=$team scoped long hits=$($ranges.Count) longest=$(($ranges | Measure-Object -Maximum).Maximum) cm"
                }
                foreach($action in 'role=6 event=pyro','role=7 event=spy','role=7 event=disguise','role=\d+ event=intercept','role=\d+ event=escort'){
                    if($contents -notmatch "CANALBOT id=\d+ team=[01] $action\b"){throw "Missing CanalCrew action $action"}
                }
                foreach($name in 'objective.take','objective.return','objective.capture'){
                    $count=@($events | Where-Object { $_.event -eq $name -and $_.actor -in $joins.actor }).Count
                    if(!$count){throw "Missing bot-initiated $name"}
                    Write-Output "CanalCrew $name=$count"
                }
                if('round.close' -notin $events.event){throw 'Missing CanalCrew round closure'}
                continue
            }
            $required=switch($test){
                'Routes' {
                    if(!$contents.Contains('crossings=8 falls=2 score=4-4') -or @($events | Where-Object event -eq 'objective.capture').Count -ne 8){throw 'Incomplete crossings'}
                    $pairs=[regex]::Matches($contents,'TEAMAI crossing team=(\d) start=(\d) route=(\d) seconds=([\d.]+)')
                    if($pairs.Count -ne 8){throw 'Missing direction timings'}
                    for($i=0;$i -lt 8;$i+=2){
                        $red=$pairs[$i].Groups
                        $blue=$pairs[$i+1].Groups
                        if($red[1].Value -ne '0' -or $blue[1].Value -ne '1' -or [int]$red[2].Value -ne $i/2 -or $red[2].Value -ne $blue[2].Value -or $red[3].Value -ne $blue[3].Value){throw 'Route mismatch'}
                        if([math]::Abs([double]$red[4].Value-[double]$blue[4].Value) -gt 0.25){throw 'Side times differ by over a quarter second'}
                        Write-Host "$layout $Profile start $($red[2].Value) $($red[4].Value) vs $($blue[4].Value) seconds"
                    }
                    @('objective.take','objective.capture','score.team')
                }
                {$_ -in 'CTF','Knockoff'} {@('objective.take','objective.capture','score.team')}
                'Defense' {@('objective.take','objective.drop','objective.return','score.frags','score.deaths')}
                'TDM' {@('score.frags','score.team','score.deaths')}
            }
            foreach($name in $required){
                if($name -notin $events.event){throw "Missing stats event $name"}
            }
            if($test -in 'CTF','Knockoff' -and !($events | Where-Object {$_.event -eq 'objective.capture' -and $_.actor -eq 10001})){
                throw 'Courier did not capture'
            }
            if($test -eq 'Defense' -and !($events | Where-Object {$_.event -eq 'objective.return' -and $_.actor -eq 10002})){
                throw 'Defender did not return the flag'
            }
            Select-String -Pattern 'TEAMAI result' -LiteralPath $log | ForEach-Object Line
        } catch {
            ++$failed
            Write-Warning "$layout $test failed. $($_.Exception.Message) See $log"
        }
    }
}
if($failed){throw "$failed bot scenario(s) failed. See $report"}
