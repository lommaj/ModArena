#requires -Version 7.4
[CmdletBinding()]
param(
    [ValidatePattern('^\d{8}-\d{6}-\d+\z')][string]$ReviewRun,
    [switch]$SelfTest,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9"
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=Split-Path $PSScriptRoot -Parent
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
if($ReviewRun){
    $dir=(Resolve-Path -LiteralPath "$root\Saved\RunnerDuel\$ReviewRun").Path
    $sha=(Get-Content -LiteralPath "$dir\Module.txt" -Raw).Trim()
}else{
    $exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
    $sha=(Get-FileHash -LiteralPath $module).Hash
    $dir=(New-Item -ItemType Directory -Path "$root\Saved\RunnerDuel\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    Set-Content -LiteralPath "$dir\Module.txt" -Value $sha
}
"Runner duel evidence $dir"
if($sha -notmatch '^[a-f0-9]{64}$'){throw 'Missing build identity'}
$log="$dir\Game.log"
if(!$ReviewRun){
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    foreach($arg in @("$root\ModArena.uproject",'/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup',
        '-game','-nullrhi','-NoShaderCompile','-NoLiveCoding','-NoMessaging','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-MULTIHOME=127.0.0.1','-NoSteam','-nosound','-NoSplash','-unattended','-nop4','-UseFixedTimeStep','-FPS=60',
        '-ArenaStats','-LobbyProof','-RunnerDuelProof','-BotSeed=7919',"-UserDir=$dir","-AbsLog=$log")){
        $start.ArgumentList.Add($arg)
    }
    $proc=[Diagnostics.Process]::Start($start)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit(120000)){$proc.Kill($true);throw 'Duel timed out'}
        if($proc.ExitCode){throw "Editor exit $($proc.ExitCode)"}
    }finally{$proc.Dispose()}
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed during the duel'}
}
$text=Get-Content -LiteralPath $log -Raw
if($text -match 'DUELINPUT failed[^\r\n]*'){throw $Matches[0]}
if($text -match 'LogTemp: Error:|Fatal error|Ensure condition failed|MOD rejected'){throw 'Runtime error'}
$cmd=[regex]::Match($text,'LogInit: Command Line: ([^\r\n]+)').Groups[1].Value.Trim()
if(!$cmd.Contains('?Arena=PumpHouse?Front=Setup ') -or '-RunnerDuelProof' -notin $cmd.Split(' ') -or
   $cmd -match 'BotSlots|ActiveBotMatch|RunnerMatchProof|BotSupplyProof|BotMatch|NoTeamBots'){throw 'Unexpected setup or fixture'}
$slots=[regex]::Matches($text,'DUELINPUT slots=(\d+)')|ForEach-Object {$_.Groups[1].Value}
if(($slots -join ',') -ne '4,3,2,1,0,4,0,1' -or !$text.Contains('DUELINPUT complete rounds=2 slots=1') -or
   [regex]::Matches($text,'FRONT stage=Match mode=DM arena=Foundry goal=1 bits=0').Count -ne 2 -or
   [regex]::Matches($text,'RIVAL runner id=10001 slot=1 team=-1 ').Count -ne 2 -or
   [regex]::Matches($text,'FRONT stage=Setup ').Count -ne 2){throw 'Setup or rematch did not preserve the duel'}
$sessions=[regex]::Matches($text,'STATS session=([A-Fa-f0-9]{32})')
$finished=[regex]::Matches($text,'STATS finished events=(\d+) dropped=0')
$wins=[regex]::Matches($text,'DUELINPUT win round=(\d+) player=(\d+) travel=([\d.]+) axes=(\d+) clicks=(\d+)')
if($sessions.Count -ne 2 -or $finished.Count -ne 2 -or $wins.Count -ne 2 -or
    $sessions[0].Value -eq $sessions[1].Value -or
    @(Get-ChildItem -LiteralPath "$dir\Saved\Stats" -File -Filter '*.jsonl').Count -ne 2){throw 'Expected two distinct complete streams'}
function Confirm-DuelDeparture($stream,[int]$player){
    $departures=@($stream|Where-Object event -eq 'participant.leave')
    if($departures.Count -ne 1){throw 'Expected exactly one departure'}
    if($departures[0].actor -ne $player -or $departures[0].value -ne 0){throw 'Wrong departing participant'}
    if($stream[-3].event -ne 'round.win' -or $stream[-3].actor -ne $player -or
       $stream[-2].event -ne 'participant.leave' -or $stream[-1].event -ne 'round.close' -or
       $stream[-3].ms -ne $stream[-2].ms -or $stream[-2].ms -ne $stream[-1].ms){
        throw 'Departure outside results travel'
    }
}
function Test-DuelDeparture($stream,[int]$player){
    $early=$stream.Clone()
    $early[-2],$early[-3]=$stream[-3],$stream[-2]
    $double=$stream[0..($stream.Count-2)]+@($stream[-2],$stream[-1])
    $wrong=$stream.Clone()
    $wrong[-2]=$stream[-2].PSObject.Copy()
    $wrong[-2].actor=10001
    foreach($bad in @(
        @{rows=$early; reason='Departure outside results travel'},
        @{rows=$double; reason='Expected exactly one departure'},
        @{rows=$wrong; reason='Wrong departing participant'}
    )){
        try{
            Confirm-DuelDeparture $bad.rows $player
            throw "Invalid travel passed: $($bad.reason)"
        }catch{if($_.Exception.Message -ne $bad.reason){throw}}
    }
}
$report=foreach($i in 0,1){
    $round=$i+1
    $session=$sessions[$i].Groups[1].Value
    $events=@(Get-Content -LiteralPath "$dir\Saved\Stats\$session.jsonl"|ConvertFrom-Json)
    $win=$wins[$i].Groups
    $human=[int]$win[2].Value
    if([int]$win[1].Value -ne $round -or $human -ge 10001 -or [double]$win[3].Value -lt 70 -or
       [int]$win[4].Value -lt 1 -or [int]$win[5].Value -lt 1 -or
       !$text.Contains("DUELINPUT warmup round=$round slots=1")){throw "No movement, aiming or win in round $round"}
    if($events.Count -ne [int]$finished[$i].Groups[1].Value -or $events[0].event -ne 'round.open' -or
       $events[0].ms -ne 0 -or $events[-1].event -ne 'round.close'){throw "Broken stream in round $round"}
    $seq=0; $last=0
    foreach($e in $events){
        if($e.session -cne $session -or $e.seq -ne (++$seq) -or $e.ms -lt $last -or $e.version -ne 1 -or
           $e.map -cne 'Foundry' -or $e.profile -cne 'FOUNDRY' -or $e.actor -notin -1,$human,10001 -or
           $e.event -in 'score.team','round.overtime','participant.fall'){throw "Unexpected event $seq in round $round"}
        $last=$e.ms
    }
    foreach($id in $human,10001){
        $joined=@($events|Where-Object {$_.event -eq 'participant.join' -and $_.actor -eq $id})
        $spawned=@($events|Where-Object {$_.event -eq 'participant.spawn' -and $_.actor -eq $id})
        if($joined.Count -ne 1 -or $joined[0].value -ne -1 -or $spawned.Count -ne 1 -or
           $spawned[0].value -ne 1 -or $joined[0].seq -ge $spawned[0].seq){throw "Invalid fresh life $id in round $round"}
    }
    # Enter on the first results screen and Escape on the second both travel.
    # They close the previous session only after that world's local logout.
    Confirm-DuelDeparture $events $human
    if($SelfTest){Test-DuelDeparture $events $human}
    $chain=@($events|Where-Object event -in 'score.deaths','score.frags','round.win')
    if(($chain.event -join ',') -ne 'score.deaths,score.frags,round.win' -or
       ($chain.actor -join ',') -ne "10001,$human,$human" -or ($chain.value -join ',') -ne '1,1,1' -or
       $chain[0].ms -lt 1000 -or $chain[0].ms -ne $chain[2].ms -or $chain[0].seq+2 -ne $chain[2].seq -or
       $chain[2].seq -ne $events.Count-2){throw "Incorrect score in round $round"}
    $use=$events[$chain[0].seq-3]; $hit=$events[$chain[0].seq-2]
    if($use.event -ne 'gear.use' -or $use.actor -ne $human -or $use.value -ne 0 -or $use.ms -ne $chain[0].ms -or
       $hit.event -ne 'impact.damage' -or $hit.actor -ne 10001 -or $hit.value -ne 100){throw "Unmatched input and contact in round $round"}
    [pscustomobject]@{round=$round;session=$session;player=$human;opponent=10001;travelCm=[double]$win[3].Value
        mouseEvents=[int]$win[4].Value;clicks=[int]$win[5].Value;winMs=$chain[2].ms;events=$events.Count;sha256=$sha}
}
if(!$ReviewRun){$report|ConvertTo-Json -AsArray|Set-Content -LiteralPath "$dir\Results.json"}
$report|Format-Table round,player,opponent,travelCm,mouseEvents,clicks,winMs,events
if($SelfTest){'Rejected premature, duplicate and wrong-player departures in both rounds.'}
"PASS solo count, duel, player victory, rematch and lobby reset. Module $sha"
