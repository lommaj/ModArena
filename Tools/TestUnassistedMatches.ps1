#requires -Version 7.4
# Use the lobby's actual match URL. The local player stays idle, so only the
# regular game bots can score. Do not set test flags that simplify their roster.
[CmdletBinding()]
param(
    [ValidateSet('DM','TDM','CTF','INSTAGIB','FREEZE','INSTAFREEZE','SALTRUN','SURGE','RELAY','CIRCUIT')]
    [string[]]$Modes=@('DM','TDM','CTF'),
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+$')][string]$ReviewRun,
    [switch]$Replay,
    [switch]$TeamEquipment,
    [switch]$PulseProof,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(30,900)][int]$WallSeconds=180
)
$ErrorActionPreference='Stop'
if($PulseProof -and ($Replay -or $TeamEquipment -or $Modes.Count -ne 1 -or $Modes[0] -ne 'INSTAGIB')){throw 'Use PulseProof with direct INSTAGIB only'}
$root=Split-Path -Parent $PSScriptRoot
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
if($ReviewRun){
    $folder=(Resolve-Path -LiteralPath "$root\Saved\Unassisted\$ReviewRun").Path
    $history=@(Get-Content -LiteralPath "$folder\Results.json" -Raw|ConvertFrom-Json)
    $hashes=@($history.sha256|Select-Object -Unique)
    if($hashes.Count -ne 1){throw 'Expected one recorded build ID'}
    $sha=$hashes[0]
    $Replay=[bool]$history[0].replay
    $TeamEquipment=[bool]$history[0].teamEquipment
    $Modes=@($history.mode|Select-Object -Unique)
}else{
    $sha=(Get-FileHash -LiteralPath $module).Hash
    $folder=(New-Item -ItemType Directory -Path "$root\Saved\Unassisted\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
}
if($TeamEquipment){
    if($Replay){throw 'The team pickup test uses a ten-point direct match.'}
    $Modes=@('TDM')
}
Write-Output "Unassisted matches $folder"
Write-Output "Module SHA-256 $sha"
# Both the direct URL and the keyboard journey use the same per-game checks.
function Read-MatchResult([string]$text,[System.IO.FileInfo]$stream){
    # These fixed-weapon variants now use the Cryo roster rig. The legacy
    # Rook fallback must not count as a successful variant model check.
    $dressed=if($mode -in 'SURGE','INSTAGIB','FREEZE','INSTAFREEZE'){
        $rig='ROSTER dressed SK_Variant_Cryo style=\d+ team='
        if($team){
            [regex]::Matches($text,$rig+'[01] bones=[1-9]\d*').Count -ge 3 -and
            $text -cmatch ($rig+'0 bones=[1-9]\d*') -and $text -cmatch ($rig+'1 bones=[1-9]\d*')
        }else{$text -cmatch ($rig+'-1 bones=[1-9]\d*')}
    }elseif($team){
        [regex]::Matches($text,'ROOK dressed SK_Rook style=\d+ team=[01] bones=\d+ slots=\d+').Count -ge 3 -and
        $text.Contains('team=0 bones=') -and $text.Contains('team=1 bones=')
    }else{$text.Contains('ROOK dressed SK_Rook')}
    if($text.Contains('ROOK skipped')){$dressed=$false}
    if(!$text.Contains("FRONT stage=Match mode=$playlist ") -or !$text.Contains(" goal=$goal bits=$bits") -or
        !$text.Contains("LOCATION $map practice=0") -or !$text.Contains("FRONT live $playlist ")){
        throw 'Missing match start or requested playlist'
    }
    if($team -and !$text.Contains("TEAMAI start map=$map mode=$playlist bots=3 ")){ throw 'Expected three regular bots' }
    $events=@(Get-Content -LiteralPath $stream.FullName | ForEach-Object {ConvertFrom-Json -InputObject $_})
    for($index=0;$index -lt $events.Count;++$index){
        if($events[$index].seq -ne ($index+1) -or $events[$index].session -ne $stream.BaseName){
            throw "Unexpected event in $($stream.Name)"
        }
    }
    if($events[0].event -ne 'round.open' -or $events[0].ms -ne 0){throw 'Expected a fresh match clock'}
    if(!$text.Contains("STATS finished events=$($events.Count) dropped=0") -or $events[-1].event -ne 'round.close'){ throw 'Incomplete event stream' }
    $roster=@($events | Where-Object event -eq 'participant.join')
    if($team -and ($roster.Count -ne 4 -or @($roster|Where-Object value -eq 1).Count -ne 2 -or @($roster|Where-Object value -eq 0).Count -ne 2)){ throw 'Unbalanced sides' }
    if($TeamEquipment){
        $seen=@{}
        $uses=0
        foreach($entry in $events){
            $key="$($entry.actor)/$($entry.value)"
            if($entry.event -eq 'pickup.gear'){$seen[$key]=$true}
            if($entry.event -eq 'gear.use' -and $entry.value -gt 0){
                if(!$seen[$key] -or $entry.actor -lt 10001){throw "Use without prior bot pickup $key"}
                $uses++
            }
        }
        if(!$uses){throw 'No bot used a collected upgrade'}
        Write-Output "BOTKIT $map actor-item pairs=$($seen.Count) upgraded uses=$uses" | Out-Host
    }
    if($mode -in 'FREEZE','INSTAFREEZE'){& "$PSScriptRoot\ConfirmFreezeSeries.ps1" -Rows $events -Target $goal}
    $wins=@($events|Where-Object event -eq 'round.win')
    if($wins.Count -ne 1){throw "Expected one victory after $seconds seconds, saw $($wins.Count)"}
    $win=$wins[0]
    if($win.value -lt $goal -or ($mode -ne 'SURGE' -and $win.value -ne $goal) -or
        $win.map -ne $map -or $win.profile -ne $profile -or $win.ms -le 0 -or (!$team -and $win.actor -lt 10001)){
        throw 'Expected a win at the configured score'
    }
    # Salt Run credits a representative on the winning team, including the idle player.
    if($team -and $win.actor -notin $roster.actor){throw 'Unknown winning actor'}
    $required=switch($playlist){
        CTF {'objective.take','objective.capture','score.team'}
        TDM {'score.deaths','score.frags','score.team'}
        SALTRUN {'score.team'}
        {$_ -in 'FREEZE','INSTAFREEZE'} {'objective.freeze'}
        default {'score.deaths','score.frags'}
    }
    foreach($item in $required){if($item -notin $events.event){throw "Missing $item"}}
    if($mode -eq 'INSTAGIB' -and @($events|Where-Object event -eq 'impact.damage').Count -ne 1){
        throw 'Instagib should resolve the one-point match on first contact'
    }
    if($mode -eq 'SALTRUN' -and !$text.Contains('FLOW server phase=Results cause=MatchWon')){throw 'Salt Run did not reach Results'}
    [pscustomobject]@{Ms=$win.ms; Actor=$win.actor; Dressed=$dressed}
}
$results=@()
foreach($mode in ($Modes.ToUpperInvariant()|Select-Object -Unique)){
    $maps=switch($mode){
        'CTF' {'2Fort','SpaceCTF'}
        'RELAY' {'2Fort','Well'}
        SURGE {'Conduit'}
        SALTRUN {'Saltworks'}
        default {'Foundry','PumpHouse','Spillway'}
    }
    $class=switch($mode){ SALTRUN {'SaltRunMode'}; SURGE {'SurgeMode'}; RELAY {'RelayMode'}; CIRCUIT {'CircuitMode'}; default {'ArenaMode'} }
    $playlist=switch($mode){ RELAY {'CTF'}; SURGE {'DM'}; CIRCUIT {'DM'}; default {$mode} }
    $profile=if($mode -eq 'SURGE'){'Surge'}else{'Foundry'}
    $bits=if($mode -eq 'SURGE'){2}else{0}
    $goal=if($TeamEquipment){10}elseif($mode -eq 'SALTRUN'){2}elseif($mode -in 'FREEZE','INSTAFREEZE'){3}else{1}
    $team=$playlist -notin 'DM','INSTAGIB'
    $seconds=if($TeamEquipment){150}elseif($mode -eq 'RELAY'){610}elseif($mode -in 'FREEZE','INSTAFREEZE'){180}else{switch($playlist){ CTF {100}; SALTRUN {240}; default {35} }}
    foreach($map in $maps){
        if($map -eq 'SpaceCTF'){$seconds=400}   # long island crossings
        $dir=Join-Path $folder "$mode-$map"
        if($ReviewRun){
            if(!($history|Where-Object {$_.mode -eq $mode -and $_.map -eq $map})){continue}
        }else{
            if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed. Rerun with a consistent revision.'}
            New-Item -ItemType Directory -Path $dir | Out-Null
        }
        $log="$dir\Game.log"
        $url="/Engine/Maps/Entry?game=/Script/ModArena.$($class)?Arena=$($map)?Profile=$($profile)?Mode=$($playlist)?Practice=0?Switches=$($bits)?Target=$($goal)?TimeLimit=600?Front=Match"
        if($Replay){$url='/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup'}
        $argsList=@("$root\ModArena.uproject",$url,'-game','-nullrhi','-NoShaderCompile','-NoLiveCoding','-NoMessaging','-DisablePlugins=ModelContextProtocol',
            '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False','-MULTIHOME=127.0.0.1','-nosound','-NoSplash','-unattended','-nop4',
            '-UseFixedTimeStep','-FPS=60','-ArenaStats',"-UserDir=$dir","-AbsLog=$log")
        if($PulseProof){$argsList+='-PulseProof'}
        if($Replay){
            $argsList+=@('-LocalSession','-port=17866','-LobbyProof','-PlaylistProof',"-PlaylistCase=$mode-$map")
        }else{$argsList+="-SECONDS=$seconds"}
        $start=[Diagnostics.ProcessStartInfo]::new($exe)
        $start.UseShellExecute=$false
        $start.WorkingDirectory=$root
        $start.WindowStyle='Hidden'
        $start.CreateNoWindow=$true
        $start.RedirectStandardOutput=$true
        foreach($arg in $argsList){$start.ArgumentList.Add($arg)}
        $row=[ordered]@{mode=$mode;map=$map;goal=$goal;teamEquipment=[bool]$TeamEquipment;result='fail';gameplay=$false;humanModels=$false;winner=$null;matchMs=$null;replay=[bool]$Replay;replayWinner=$null;replayMs=$null;problem='';sha256=$sha}
        try{
            if(!$ReviewRun){
                $p=[Diagnostics.Process]::Start($start)
                try {
                    $p.BeginOutputReadLine()
                    if(!$p.WaitForExit($WallSeconds*1000)){ $p.Kill($true); throw 'Wall timeout' }
                    if($p.ExitCode){throw "Exit $($p.ExitCode)"}
                }finally{$p.Dispose()}
            }
            $text=Get-Content -LiteralPath $log -Raw
            if($text -match 'PLAYLIST failed [^\r\n]+'){throw $Matches[0]}
            if($text -match 'LogTemp: Error:|Fatal error|Ensure condition failed|MOD rejected'){throw 'Runtime error'}
            if($text -match 'Invalid Simulate Options: Body \(ImpactRig_'){throw 'Ragdoll still simulating with collision disabled'}
            if($PulseProof){
                $shots=[regex]::Matches($text,'PULSE_SEND style=0 alt=1 distance=[\d.]+ contact=\d dedicated=0')
                $arrivals=[regex]::Matches($text,'PULSE_RECV action=lance type=beam style=0 alt=1')
                if(!$shots.Count -or $shots.Count -ne $arrivals.Count -or $text -match 'PULSE_DRAW span=0|PULSE_DRAW .*valid=0|PULSE_CLEAR visible=[1-9]' -or
                   $text.LastIndexOf('PULSE_CLEAR visible=0') -lt $arrivals[-1].Index){throw "Missing bot presentation or reset on $map"}
            }
            $sessions=[regex]::Matches($text,'STATS session=([A-F0-9a-f]+)')
            $files=@(Get-ChildItem -LiteralPath $dir -File -Recurse -Filter '*.jsonl')
            $rounds=if($Replay){2}else{1}
            # Circuit shares the DM playlist, maps and rules. A fallback to the
            # base game could otherwise pass the direct-start scoreboard check.
            if($mode -eq 'CIRCUIT' -and [regex]::Matches($text,"LogLoad: Game class is 'CircuitMode'").Count -ne $rounds){
                throw 'Expected CircuitMode for every match'
            }
            if($files.Count -ne $rounds -or $sessions.Count -ne $rounds){throw "Expected $rounds stats streams"}
            if($Replay -and (!$text.Contains("PLAYLIST selected case=$mode-$map ") -or
                !$text.Contains("PLAYLIST complete case=$mode-$map rounds=2") -or
                [regex]::Matches($text,'PLAYLIST reset case=').Count -ne 2 -or
                [regex]::Matches($text,'PLAYLIST result case=').Count -ne 2 -or
                $sessions[0].Groups[1].Value -eq $sessions[1].Groups[1].Value)){
                throw 'Missing lobby selection, fresh rematch, results or return to setup'
            }
            $parts=@([regex]::Split($text,'(?=FRONT stage=Match mode=)'))
            if($parts.Count -ne ($rounds+1)){throw "Expected $rounds distinct match entries"}
            $row.humanModels=$true
            for($r=0;$r -lt $rounds;++$r){
                $session=$sessions[$r].Groups[1].Value
                $stream=$files|Where-Object BaseName -eq $session
                if(!$stream){throw "No event stream for $session"}
                $outcome=Read-MatchResult $parts[$r+1] $stream
                $row.humanModels=$row.humanModels -and $outcome.Dressed
                if($r -eq 0){$row.winner=$outcome.Actor; $row.matchMs=$outcome.Ms}
                else{$row.replayWinner=$outcome.Actor; $row.replayMs=$outcome.Ms}
            }
            $row.gameplay=$true
            if(!$row.humanModels){throw 'Score and bot victory verified, missing dressed contestants'}
            $row.result='pass'
            Write-Output "PASS $mode $map winnerActor=$($row.winner) goal=$goal matchMs=$($row.matchMs) replayMs=$($row.replayMs)"
        }catch{
            $row.problem=$_.Exception.Message
            Write-Warning "$mode $map $($row.problem). See $log"
        }
        $results+=[pscustomobject]$row
        if(!$ReviewRun){$results | ConvertTo-Json -AsArray | Set-Content -LiteralPath "$folder\Results.json"}
    }
}
if($ReviewRun){$results|Format-Table mode,map,gameplay,humanModels,winner,matchMs,replayMs}
if('fail' -in $results.result){throw "Unassisted matches failed. See $folder"}
