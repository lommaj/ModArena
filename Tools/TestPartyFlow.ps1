#requires -Version 7.4
# One real listen server and two independent clients. No public or LAN endpoints.
[CmdletBinding()]
param(
    [switch]$Film,
    [switch]$Profiles,
    [switch]$DifferentRules,
    [switch]$DifferentVersion,
    [switch]$MatchingProfile,
    [switch]$StartingProfile,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(60,300)][int]$TimeoutSeconds=145
)
$ErrorActionPreference='Stop'
if($DifferentRules -and $DifferentVersion){throw 'Choose one mismatch'}
if($DifferentRules -or $DifferentVersion){$Profiles=$true}
if($StartingProfile -and ($Profiles -or $MatchingProfile)){throw 'Choose one initial profile scenario'}
if($Profiles -and $MatchingProfile){throw 'Choose matching profiles or a rejection test'}
$port=17881
$root=Split-Path $PSScriptRoot -Parent
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$binary="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $binary).Hash
if(Get-NetUDPEndpoint -LocalPort $port -ErrorAction SilentlyContinue){throw "UDP $port already occupied"}
$folder=(New-Item -ItemType Directory -Path "$root\Saved\PartyProof\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
Write-Output "Party proof $folder"
Write-Output "Module SHA-256 $sha"
$cases=@('Cobalt','Juniper','Amber')
$logs=@()
$procs=@()
$clock=[Diagnostics.Stopwatch]::StartNew()
try{
    for($i=0;$i -lt 3;++$i){
        $name=$cases[$i]
        $dir=(New-Item -ItemType Directory -Path "$folder\$name").FullName
        if($StartingProfile -or $MatchingProfile -or ($Profiles -and ($i -lt 2 -or $DifferentRules -or $DifferentVersion))){
            $community=New-Item -ItemType Directory -Path "$dir\Saved\CommunityMods"
            $fixture="$root\Mods\Fixtures\Drift.profile.json"
            if($i -eq 2 -and $DifferentVersion){
                $body=[IO.File]::ReadAllText($fixture)
                $changed=$body.Replace('"version": "1.0.0",','"version": "1.0.1",')
                if($changed -ceq $body){throw 'Drift fixture version changed'}
                [IO.File]::WriteAllText("$($community.FullName)\Drift.profile.json",$changed)
            }elseif($i -eq 2 -and $DifferentRules){
                $recipe=Get-Content -LiteralPath $fixture -Raw|ConvertFrom-Json
                if($recipe.rules.Speed -ne 970){throw 'Drift fixture changed'}
                $recipe.rules.Speed=940
                $recipe|ConvertTo-Json -Depth 6|Set-Content -LiteralPath "$($community.FullName)\Drift.profile.json"
            }else{
                Copy-Item -LiteralPath $fixture -Destination $community.FullName
            }
        }
        $log="$dir\Game.log"
        $logs+=$log
        $url=if($i){"127.0.0.1:$port"}else{
            '/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?Target=1?TimeLimit=600?Profile=Foundry?Front=Room?listen'
        }
        if($StartingProfile -and !$i){$url=$url.Replace('Profile=Foundry','Profile=Community_Drift')}
        $opts=@("$root\ModArena.uproject",$url,'-game','-MULTIHOME=127.0.0.1','-nullrhi','-NoSteam','-unattended',
            '-nosound','-NoShaderCompile','-NoLiveCoding','-nop4','-NoSplash','-ExecCmds=t.MaxFPS 120',
            '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
            "-ini:GameUserSettings:[ModArena.Identity]:Display=$name,[ModArena.Identity]:Team=0,[ModArena.Identity]:Style=$($i+1)",
            '-PartyProof','-FORCELOGFLUSH',"-PartyRole=$i","-UserDir=$dir","-AbsLog=$log")
        if(!$i){$opts+=@("-port=$port",'-LocalSession','-HumansOnly','-ArenaStats',"-PartySync=$folder")}
        $opts+='-NoMessaging'
        if($Profiles){$opts+='-PartyProfiles'}
        if($MatchingProfile){$opts+='-PartyMatching'}
        if($StartingProfile){$opts+=@('-PartyStartingProfile','-CommunityJoinProof=Drift')}
        if(!$i -and $Film){
            $opts=@($opts|Where-Object {$_ -notin '-nullrhi','-NoShaderCompile'})
            $opts+=@('-PartyFilm','-RenderOffscreen','-windowed','-ResX=1440','-ResY=810','-DisablePlugins=ModelContextProtocol')
        }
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
    # A slow guest must see a clean lobby before the first vote, and both
    # guests must observe the result before the next server travel.
    $barriers=[ordered]@{
        'roster-1'='PARTY room=1 role='
        'results-1'='PARTY result room=1 role='
        'roster-2'='PARTY room=2 role='
        'results-2'='PARTY result room=2 role='
        'roster-3'='PARTY room=3 role='
        'change-3'='PARTY pending change role='
        'roster-4'='PARTY room=4 role='
    }
    $gateNames=@($barriers.Keys)
    $gate=0
    while($procs |Where-Object {!$_.HasExited}){
        if($gate -lt $gateNames.Count){
            $name=$gateNames[$gate]
            $marker=$barriers[$name]
            if((Test-Path -LiteralPath $logs[1]) -and (Test-Path -LiteralPath $logs[2]) -and
               (Select-String -LiteralPath $logs[1] -SimpleMatch "$($marker)1" -Quiet) -and
               (Select-String -LiteralPath $logs[2] -SimpleMatch "$($marker)2" -Quiet)){
                New-Item -ItemType File -Path "$folder\$name.ok" | Out-Null
                Write-Output "Both guests confirmed $name"
                ++$gate
            }
        }
        for($i=0;$i -lt 3;++$i){
            if(!$procs[$i].HasExited){continue}
            if($procs[$i].ExitCode -or !(Select-String -LiteralPath $logs[$i] -SimpleMatch "PARTY passed role=$i " -Quiet)){
                if(Test-Path -LiteralPath $logs[$i]){
                    Select-String -LiteralPath $logs[$i] -Pattern 'PARTY |Fatal error|LogTemp: Error:' |Select-Object -Last 6 |ForEach-Object Line
                }
                throw "Early exit for $($cases[$i]). See $($logs[$i])"
            }
        }
        if($clock.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "Timed out. See $folder"}
        Start-Sleep -Milliseconds 300
    }
    if($gate -ne $gateNames.Count){throw "Incomplete synchronization. See $folder"}
    $rosters=@{}
    $results=@{}
    for($i=0;$i -lt 3;++$i){
        $text=Get-Content -LiteralPath $logs[$i] -Raw
        if($procs[$i].ExitCode -or !$text.Contains("PARTY passed role=$i rooms=4 games=3 results=2") -or
            $text -match 'Fatal error|Ensure condition failed|LogTemp: Error:|PARTY failed'){
            throw "Runtime error in $($logs[$i])"
        }
        if($i -and !$text.Contains('Welcomed by server')){throw "Missing guest connection $i"}
        if($MatchingProfile -or $StartingProfile){
            $loads=if($StartingProfile){4}else{1}
            $pins=[regex]::Matches($text,'LogNet: Login request: .*ArenaCommunity=([a-f0-9]{64})')
            if(!$i -and ([regex]::Matches($text,'MOD active foundry@1\.0\.0 -> community_drift@1\.0\.0 rules=').Count -ne $loads -or
                $pins.Count -ne 2*$loads -or @($pins|ForEach-Object {$_.Groups[1].Value}|Sort-Object -Unique).Count -ne 1)){
                throw "Expected identical Drift versions in $loads rooms"
            }
            if($i -and !$text.Contains('ROOM content check available=1')){throw "Guest failed profile check on $name"}
        }
        if($Profiles){
            if(!$i -and !$text.Contains("PARTY content mismatch recovered in room")){throw 'Host did not recover in the room'}
            if($i -and !$text.Contains("ROOM content check available=$([int]($i -eq 1))")){throw "Profile availability mismatch on $name"}
            if($i -and !$text.Contains("ROOM content check available=1")){throw "Missing fallback confirmation on $name"}
        }
        foreach($room in 1..4){
            $mode=if($room -eq 4){'TDM'}else{'DM'}
            $map=if($room -eq 4){'Spillway'}else{'PumpHouse'}
            $found=[regex]::Match($text,"PARTY room=$room role=$i roster=(\d+,\d+,\d+) red=(\d+) blue=(\d+) mode=$mode map=$map goal=1 clean")
            if(!$found.Success){throw "Missing clean roster in room $room role $i"}
            $ids=$found.Groups[1].Value
            if(!$i){$rosters[$room]=$ids}
            if($ids -ne $rosters[$room]){throw "Roster mismatch in room $room role $i"}
            if(!$i){
                foreach($count in 0,1){
                    if(!$text.Contains("PARTY refused room=$room ready=$count")){throw "Skipped early start test with $count votes"}
                }
            }elseif($i -eq 1 -or $room -ne 3){
                if(!$text.Contains("PARTY voted room=$room role=$i")){throw "Missing vote room $room role $i"}
            }
            if($room -eq 3){
                if($text.Contains('PARTY live room=3 ') -or $text.Contains('PARTY countdown room=3 ')){throw 'Match started with pending room changes'}
                if(!$i -and !$text.Contains('PARTY apply TDM Spillway with one pending vote')){throw 'Missing map change'}
                if($i -and !$text.Contains("PARTY pending change role=$i")){throw "Guest $i missed ready state before travel"}
                continue
            }
            if(!$text.Contains("PARTY countdown room=$room role=$i ") -or !$text.Contains("PARTY live room=$room role=$i mode=$mode map=$map")){
                throw "Skipped countdown or live stage room $room role $i"
            }
            if($room -le 2){
                $winner=if($room -eq 1){'Juniper'}else{'Cobalt'}
                $score=[regex]::Match($text,"PARTY result room=$room role=$i winner=$winner id=(\d+) victim=(\d+)")
                if(!$score.Success){throw "Missing result room $room role $i"}
                $credit="$($score.Groups[1].Value)/$($score.Groups[2].Value)"
                if(!$i){
                    if(!$text.Contains("PARTY rematch input room=$room")){throw "No results input for room $room"}
                    $results[$room]=$credit
                }
                if($credit -ne $results[$room]){throw "Result mismatch in room $room role $i"}
            }
        }
        Write-Output "Verified $($cases[$i]) through four rooms and three countdowns"
    }
    $hostLog=Get-Content -LiteralPath $logs[0] -Raw
    $sessions=[regex]::Matches($hostLog,'STATS session=([0-9A-Fa-f]{32})')
    $streams=@(Get-ChildItem -LiteralPath "$folder\Cobalt" -Recurse -File -Filter '*.jsonl')
    if($streams.Count -ne 4 -or $sessions.Count -ne 4 -or [regex]::Matches($hostLog,'STATS finished events=\d+ dropped=0').Count -ne 4){
        throw 'Expected four complete telemetry streams'
    }
    for($room=1;$room -le 4;++$room){
        $session=$sessions[$room-1].Groups[1].Value
        $stream=$streams|Where-Object BaseName -eq $session
        if(!$stream){throw "Missing session $session"}
        $events=@(Get-Content -LiteralPath $stream.FullName |ConvertFrom-Json)
        $joined=@($events|Where-Object event -eq 'participant.join')
        $ids=($rosters[$room].Split(',')|Sort-Object) -join ','
        if($joined.Count -ne 3 -or ($joined.actor|Sort-Object) -join ',' -ne $ids){throw "Unexpected joining players in room $room"}
        $wins=@($events|Where-Object event -eq round.win)
        $frags=@($events|Where-Object event -eq score.frags)
        $deaths=@($events|Where-Object event -eq score.deaths)
        if($room -le 2){
            if($wins.Count -ne 1 -or $wins[0].value -ne 1 -or $wins[0].ms -lt 1500 -or $frags.Count -ne 1 -or $deaths.Count -ne 1 -or
               $frags[0].actor -ne $wins[0].actor -or "$($wins[0].actor)/$($deaths[0].actor)" -ne $results[$room]){
                throw "Score mismatch for session $session"
            }
        }elseif($wins.Count -or $frags.Count -or $deaths.Count){throw "Stale results in room $room"}
        if($room -eq 3 -and @($events|Where-Object ms -ne 0).Count){throw 'Play clock advanced during room change'}
    }
    if((Get-FileHash -LiteralPath $binary).Hash -ne $sha){throw 'Editor changed during run'}
    Write-Output "PASS three-player party, two DM wins, two results rematches, one room change and live TDM. $folder"
}finally{
    foreach($child in $procs){
        if(!$child.HasExited){$child.Kill($true);$null=$child.WaitForExit(5000)}
        $child.Dispose()
    }
}
