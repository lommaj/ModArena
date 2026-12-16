#requires -Version 7.4
# Fixtures run by default. Matches lets idle-user DM/TDM games run normally.
[CmdletBinding()]
param(
    [ValidateSet('Fixtures','Matches','Fortress','All')][string]$Suite='Fixtures',
    [ValidateSet('Foundry','PumpHouse','Spillway')][string[]]$Maps=@('Foundry','PumpHouse','Spillway'),
    [ValidateSet('DM','TDM')][string[]]$Modes=@('DM','TDM'),
    [ValidateSet('Normal','Hard')][string[]]$Difficulty=@('Normal'),
    [int[]]$Seeds=@(7919),
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(30,600)][int]$WallSeconds=240
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $module).Hash
$folder=(New-Item -ItemType Directory -Path "$root\Saved\BotSupplies\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
Write-Output "Bot supply evidence $folder"
Write-Output "Module SHA-256 $sha"
$charges=@(0,12,52,0,8,10,80,7,2)
$delays=@(150,680,95,330,710,790,80,995,1250)
$results=[System.Collections.Generic.List[object]]::new()
function Invoke-SupplyCheck([string]$Map,[string]$Mode,[string]$Kind,[string]$Level='Normal',[int]$Seed=7919){
    $label="$Kind-$Map-$Mode-$Level-$Seed"
    $dir=(New-Item -ItemType Directory -Path "$folder\$label").FullName
    $log="$dir\Game.log"
    $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=$($Map)?Mode=$($Mode)?Difficulty=$($Level)?Front=Match?Target=10?TimeLimit=600"
    $opts=@("$root\ModArena.uproject",$url,'-game','-nullrhi','-NoShaderCompile','-NoLiveCoding',
        '-MULTIHOME=127.0.0.1','-nosound','-NoSplash','-unattended','-nop4','-UseFixedTimeStep','-FPS=60',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        "-BotSeed=$Seed","-UserDir=$dir","-AbsLog=$log")
    if($Kind -eq 'Units'){
        $opts+=@('-ExecCmds=Automation RunTests ModArena.AI.SupplyRoutes+ModArena.AI.TeamTiming','-TestExit=Automation Test Queue Empty')
    }elseif($Kind -eq 'Fixture'){$opts+=@('-BotSupplyProof','-ArenaStats')}
    else{$opts+=@('-ArenaStats','-SECONDS=300')}
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    foreach($opt in $opts){$start.ArgumentList.Add($opt)}
    $row=[ordered]@{case=$label;result='fail';map=$Map;mode=$Mode;difficulty=$Level;seed=$Seed;
        grants=0;upgraded=0;prism=0;firstFragMs=$null;winMs=$null;winner=$null;problem='';sha256=$sha}
    try{
        if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed during tests'}
        $proc=[Diagnostics.Process]::Start($start)
        try{
            $proc.BeginOutputReadLine()
            if(!$proc.WaitForExit($WallSeconds*1000)){$proc.Kill($true);throw 'Wall timeout'}
            if($proc.ExitCode){throw "Exit $($proc.ExitCode)"}
        }finally{$proc.Dispose()}
        $text=Get-Content -LiteralPath $log -Raw
        if($text -match 'BOTSUPPLY failed [^\r\n]+'){throw $Matches[0]}
        if($text -match 'LogTemp: Error:|Fatal error|Ensure condition failed|Result=\{Fail'){throw 'Runtime error'}
        if($Kind -eq 'Units'){
            if($text -notmatch 'Result=\{Success\}.*SupplyRoutes'){throw 'Missing SupplyRoutes automation'}
            if($text -notmatch 'Result=\{Success\}.*TeamTiming'){throw 'Missing TeamTiming automation'}
        }else{
            $files=@(Get-ChildItem -LiteralPath $dir -File -Recurse -Filter '*.jsonl')
            if($files.Count -ne 1){throw "Expected one stats stream, got $($files.Count)"}
            $events=@(Get-Content -LiteralPath $files[0].FullName|ForEach-Object {ConvertFrom-Json -InputObject $_})
            if(!$text.Contains("STATS finished events=$($events.Count) dropped=0") -or
               $events[0].event -ne 'round.open' -or $events[-1].event -ne 'round.close'){throw 'Incomplete event stream'}
            $bags=@{}; $readyAt=@{}; $refill=@{}; $lives=@{}; $falling=@{}
            foreach($e in $events){
                if($e.session -ne $files[0].BaseName -or $e.map -ne $Map){throw 'Unexpected event session or map'}
                $id=[string]$e.actor
                if($e.event -eq 'participant.fall'){
                    if(!$lives.ContainsKey($id) -or $e.value -ne $lives[$id] -or $falling.ContainsKey($id)){throw "Invalid fall for $id"}
                    $falling[$id]=$e.value
                }
                if($e.event -eq 'participant.spawn'){
                    if($e.value -ne ([int]$lives[$id]+1)){throw "Bad life for $id at $($e.seq)"}
                    $lives[$id]=$e.value
                    $falling.Remove($id)
                }
                if($e.event -in 'participant.spawn','score.deaths'){
                    $bags.Remove($id)
                    $readyAt.Remove($id)
                }
                if($e.event -eq 'score.frags' -and $null -eq $row.firstFragMs){$row.firstFragMs=$e.ms}
                if($e.event -notin 'pickup.gear','gear.use'){continue}
                $slot=[int]$e.value
                if($slot -lt 0 -or $slot -ge $charges.Count){throw "Invalid slot at event $($e.seq)"}
                if(!$bags.ContainsKey($id)){$bags[$id]=@{}}
                $bag=$bags[$id]
                if($e.event -eq 'pickup.gear'){
                    if(!$slot -or $e.ms+20 -lt $refill[$slot]){throw "Duplicate pickup at event $($e.seq)"}
                    $refill[$slot]=$e.ms+$(if($slot -eq 8){35000}else{12000})
                    $bag[$slot]=$charges[$slot]
                    if($e.actor -ge 10001){++$row.grants}
                }else{
                    if($e.ms+12 -lt $readyAt[$id]){throw "Cooldown bypass at event $($e.seq)"}
                    $readyAt[$id]=$e.ms+$delays[$slot]
                    if(!$slot){continue}
                    if(!$bag.ContainsKey($slot) -or ($charges[$slot] -gt 0 -and $bag[$slot] -le 0)){
                        throw "No current-life charge at event $($e.seq)"
                    }
                    if($charges[$slot]){--$bag[$slot]}
                    if($e.actor -ge 10001){++$row.upgraded; if($slot -eq 7){++$row.prism}}
                }
            }
            if($Kind -eq 'Fixture'){
                if(!$text.Contains("BOTSUPPLY passed mode=$Mode map=$Map ")){throw 'Missing fixture completion'}
                $grants=@($events|Where-Object event -eq 'pickup.gear')
                $damage=@($events|Where-Object event -eq 'impact.damage')
                if($Mode -eq 'INSTAGIB'){
                    if($grants.Count -or 'gear.use' -in $events.event){throw 'Unexpected fixed-kit equipment'}
                }elseif($Mode -eq 'TDM'){
                    if(!$text.Contains('runner grace direct delayed field reset death') -or
                       $damage.Count -ne 2 -or $damage[0].value -ne 16 -or $damage[0].actor -ge 10001 -or
                       $damage[1].value -ne 100 -or $damage[1].actor -ne 10001){
                        throw 'Expected only post-grace direct contact and a single runner reset'
                    }
                }elseif(@($events|Where-Object {$_.event -eq 'participant.spawn' -and $_.actor -eq [int]::MaxValue}).Count -ne 3 -or
                    !$text.Contains("contested exhaustion respawn fall guide grace death")){throw 'Expected one elimination reset and one fall reset'}
                elseif($falling.Count -or @($events|Where-Object event -eq 'participant.fall').Count -ne 2 -or
                       'score.deaths' -in $events.event -or 'score.frags' -in $events.event){throw 'Expected one runner fall, one guide fall and no score'}
                elseif($damage.Count -ne 1 -or $damage[0].value -ne 14 -or $damage[0].actor -ge 10001){
                    throw 'Expected one post-grace guide contact'
                }
                elseif($grants.Count -ne 2 -or $grants[0].value -ne 1 -or $grants[0].actor -ge 10001 -or
                         $grants[1].value -ne 8 -or $grants[1].actor -ne [int]::MaxValue){throw 'Unexpected contest outcome'}
            }else{
                $wins=@($events|Where-Object event -eq 'round.win')
                if($wins.Count -ne 1 -or $wins[0].value -ne 10){throw 'Missing ten-point victory'}
                $row.winMs=$wins[0].ms; $row.winner=$wins[0].actor
                if(!$row.grants -or !$row.upgraded){throw 'No bot spent a collected upgrade'}
            }
        }
        $row.result='pass'
        Write-Output "PASS $label grants=$($row.grants) upgraded=$($row.upgraded) prism=$($row.prism) firstMs=$($row.firstFragMs) winMs=$($row.winMs)"
    }catch{
        $row.problem=$_.Exception.Message
        Write-Warning "$label $($row.problem). See $log"
    }
    $results.Add([pscustomobject]$row)
    $results|ConvertTo-Json -AsArray|Set-Content -LiteralPath "$folder\Results.json"
}
if($Suite -in 'All','Fixtures'){
    Invoke-SupplyCheck 'Foundry' 'DM' 'Units'
    foreach($map in $Maps){Invoke-SupplyCheck $map 'DM' 'Fixture'}
    Invoke-SupplyCheck 'Foundry' 'TDM' 'Fixture'
    Invoke-SupplyCheck 'PumpHouse' 'INSTAGIB' 'Fixture'
}
if($Suite -in 'All','Matches'){
    foreach($map in $Maps){foreach($mode in $Modes){foreach($level in $Difficulty){foreach($seed in $Seeds){
        Invoke-SupplyCheck $map $mode 'Match' $level $seed
    }}}}
}
if($Suite -in 'All','Fortress'){
    & "$PSScriptRoot\TestUnassistedMatches.ps1" -Replay -Modes CTF -EngineRoot $EngineRoot -WallSeconds $WallSeconds
}
if('fail' -in $results.result){throw "Supply checks failed. See $folder"}
