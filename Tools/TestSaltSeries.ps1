#requires -Version 7.4
# One real dedicated editor process and two clients, all loopback. The seven
# 20-second buys, side changes and rematch timer run at normal speed.
[CmdletBinding()]
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9",[ValidateRange(240,600)][int]$TimeoutSeconds=330)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$editor=(Get-Item -LiteralPath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe").FullName
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$hash=(Get-FileHash -LiteralPath $module).Hash
$run=(New-Item -ItemType Directory -Path "$root\Saved\SaltSeries\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$owned=[ordered]@{}
$clock=[Diagnostics.Stopwatch]::StartNew()

function Start-SeriesPeer([string]$Name){
    if((Get-FileHash -LiteralPath $module).Hash -ne $hash){throw 'Editor changed during launch'}
    $dir=(New-Item -ItemType Directory -Path "$run\$Name").FullName
    $start=[Diagnostics.ProcessStartInfo]::new($editor)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    $start.Environment['TMP']=$start.Environment['TEMP']=$dir
    $options=if($Name -eq 'server'){
        @('/Engine/Maps/Entry?game=/Script/ModArena.SaltRunMode?Arena=Saltworks?Front=Room?Mode=SALTRUN?Profile=Foundry?Target=3',
          '-server',"-port=$port",'-HumansOnly','-ArenaMaxPlayers=2','-ArenaStats')
    }else{
        @("127.0.0.1:$port",'-game',"-ini:GameUserSettings:[ModArena.Identity]:Display=$Name")
    }
    foreach($arg in @("$root\ModArena.uproject")+$options+@(
        '-SaltSeriesNet',"-SeriesRole=$($owned.Count)","-SeriesSync=$run",'-NoMessaging','-MULTIHOME=127.0.0.1',
        '-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-nullrhi','-NoSteam','-nosound','-NoShaderCompile','-NoLiveCoding','-NoSplash','-unattended','-nop4',
        '-ExecCmds=t.MaxFPS 60','-FORCELOGFLUSH',"-UserDir=$dir","-AbsLog=$run\$Name.log")){
        $start.ArgumentList.Add($arg)
    }
    $owned[$Name]=[Diagnostics.Process]::Start($start)
    $owned[$Name].BeginOutputReadLine()
}

function Read-SeriesLog([string]$Name){
    $path="$run\$Name.log"
    if(!(Test-Path -LiteralPath $path)){return ''}
    $file=[IO.File]::Open($path,'Open','Read',[IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete)
    try{
        $reader=[IO.StreamReader]::new($file)
        try{return $reader.ReadToEnd()}finally{$reader.Dispose()}
    }finally{$file.Dispose()}
}

function Wait-SeriesPeers([string]$Marker,[string]$Gate){
    while($clock.Elapsed.TotalSeconds -lt $TimeoutSeconds){
        $pending=foreach($name in $owned.Keys){
            $text=Read-SeriesLog $name
            if($text -match '(?im)^.*(?:Fatal error|Ensure condition failed|Assertion failed|LogTemp: Error:|SALT_SERIES failed|SALT seat (?:reserved|rejected)|TravelFailure:|Failed to bind.*port|Actor channel failed|COLLECTOR procedural fallback).*?$'){
                throw "$name failed. $($Matches[0])"
            }
            if($owned[$name].HasExited){throw "$name exited early ($($owned[$name].ExitCode))"}
            if(!$text.Contains($Marker)){$name}
        }
        if(!$pending){
            if($Gate){[IO.File]::WriteAllText("$run\$Gate.ok",'observed')}
            Write-Output $Marker
            return
        }
        Start-Sleep -Milliseconds 350
    }
    throw "Timeout waiting for $pending to confirm $Marker"
}

function Confirm-Series {
    $peers=foreach($name in $owned.Keys){
        $text=Read-SeriesLog $name
        $snapshots=@([regex]::Matches($text,'SALT_SERIES round=[^\r\n]+') |
            ForEach-Object {$_.Value -replace ' role=\d+',''})
        if($snapshots.Count -ne 21){throw "$name observed $($snapshots.Count) of 21 phases"}
        [ordered]@{name=$name;pid=$owned[$name].Id;snapshots=$snapshots -join "`n"}
    }
    if(@($peers | ForEach-Object {$_.snapshots} | Sort-Object -Unique).Count -ne 1){
        throw 'Server and client scores, assignments or phase histories differ'
    }
    $text=Read-SeriesLog server
    if([regex]::Matches($text,'ROOM dedicated countdown players=2 ready=2 automatic=0 humansOnly=1').Count -ne 2 -or
       [regex]::Matches($text,'ROOM dedicated ready id=\d+ value=1').Count -ne 4 -or
       [regex]::Matches($text,'ROOM dedicated rematch players=2').Count -ne 1 -or
       $text -match 'ROOM dedicated (countdown canceled|ready id=\d+ value=0)'){
        throw 'Missing two fresh vote pairs or unexpected dedicated travel'
    }
    $sessions=@([regex]::Matches($text,'STATS session=([0-9A-Fa-f]{32})')|ForEach-Object {$_.Groups[1].Value})
    if($sessions.Count -ne 2 -or $sessions[0] -eq $sessions[1] -or $text -notmatch 'STATS finished events=(\d+) dropped=0\b'){
        throw 'Expected a complete first stats session and one fresh session'
    }
    $count=[int]$Matches[1]
    $events=@(Get-Content -LiteralPath "$run\server\Saved\Stats\$($sessions[0]).jsonl" | ForEach-Object {ConvertFrom-Json -InputObject $_})
    $teams=@{}
    foreach($row in $events){
        if($row.session -ne $sessions[0] -or $row.map -ne 'Saltworks' -or $row.event -eq 'round.overtime'){
            throw 'Unexpected map, session or generic overtime'
        }
        if($row.event -eq 'participant.join'){$teams[[int]$row.actor]=[int]$row.value}
    }
    if($events.Count -ne $count -or $teams.Count -ne 2 -or @($events|Where-Object event -eq 'salt.armor').Count -ne 2 -or
       @($events|Where-Object event -eq 'salt.credits').Count -ne 30){throw 'Incomplete session or duplicate purchases and payouts'}
    $trace=@($events | Where-Object event -in 'score.team','salt.overtime','salt.decider','round.win' |
        ForEach-Object {"$($_.event)/$($teams[[int]$_.actor])/$($_.value)"})
    $expected='score.team/0/1,score.team/1/1,score.team/1/2,score.team/0/2,salt.overtime/0/4,score.team/0/3,score.team/1/3,salt.decider/1/7,score.team/0/4,round.win/0/4'
    if(($trace -join ',') -cne $expected){throw "Wrong server event sequence. $trace"}
    [ordered]@{sha256=$hash;port=$port;sessions=$sessions;events=$trace;peers=$peers} |
        ConvertTo-Json -Depth 5 | Set-Content -LiteralPath "$run\Report.json"
}

$reservation=[Net.Sockets.UdpClient]::new()
try{
    $reservation.ExclusiveAddressUse=$true
    $reservation.Client.Bind([Net.IPEndPoint]::new([Net.IPAddress]::Loopback,0))
    $port=$reservation.Client.LocalEndPoint.Port
    $reservation.Dispose()
    Write-Output "Salt series on 127.0.0.1:$port. Evidence $run"
    Start-SeriesPeer server
    Wait-SeriesPeers 'FRONT stage=Room mode=SALTRUN arena=Saltworks goal=3'
    $bound=@(Get-NetUDPEndpoint -OwningProcess $owned.server.Id -LocalPort $port -ErrorAction Stop)
    if($bound.Count -ne 1 -or $bound[0].LocalAddress -ne '127.0.0.1'){throw 'Server did not bind only to loopback'}
    Start-SeriesPeer Marigold
    Start-SeriesPeer Lagoon
    foreach($room in 1,2){
        foreach($v in 0,1){Wait-SeriesPeers "SALT_SERIES room=$room votes=$v goal=3 clean" "vote$room-$v"}
        if($room -eq 2){break}
        foreach($r in 1..7){
            Wait-SeriesPeers "SALT_SERIES round=$r phase=Live " "live$r"
            if($r -eq 4){Wait-SeriesPeers 'SALT_SERIES round=4 phase=RoundEnd score=2-2 goal=4'}
            if($r -eq 6){Wait-SeriesPeers 'SALT_SERIES round=6 phase=RoundEnd score=3-3 goal=4'}
        }
        Wait-SeriesPeers 'SALT_SERIES round=7 phase=Results score=4-3 goal=4'
    }
    Wait-SeriesPeers 'SALT_SERIES passed room=2 phase=Buy goal=3 score=0-0'
    Confirm-Series
    Write-Output 'PASS two Salt Run clients agreed through 2-2, 3-3, 4-3 and voted into a fresh first-to-three match.'
}finally{
    $reservation.Dispose()
    foreach($proc in $owned.Values){
        try{
            if(!$proc.HasExited){
                $proc.Kill()
                if(!$proc.WaitForExit(10000)){Write-Warning "Timed out stopping owned process $($proc.Id)"}
            }
        }catch{if(!$proc.HasExited){Write-Warning "Could not stop owned process $($proc.Id). $_"}}
        finally{$proc.Dispose()}
    }
}
