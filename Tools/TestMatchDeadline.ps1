#requires -Version 7.4
# One deterministic match and one independently checked telemetry stream per case.
[CmdletBinding()]
param(
    [Alias('Case')][ValidateSet('Human','Bot','TimedLead','Untimed','Team','Capture')]
    [string[]]$Cases=@('Human','Bot','TimedLead','Untimed','Team','Capture'),
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(30,300)][int]$WallSeconds=120
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $module).Hash
$folder=(New-Item -ItemType Directory -Path "$root\Saved\MatchDeadline\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
Write-Output "Deadline evidence $folder"
Write-Output "Module SHA-256 $sha"
$results=@()
foreach($case in 'Human','Bot','TimedLead','Untimed','Team','Capture'){
    if($case -notin $Cases){continue}
    $dir=(New-Item -ItemType Directory -Path "$folder\$case").FullName
    $log="$dir\Game.log"
    $mode=switch($case){ Team {'TDM'}; Capture {'CTF'}; default {'DM'} }
    $map=if($case -eq 'Capture'){'Sunlock'}else{'PumpHouse'}
    $limit=[int]($case -ne 'Untimed')
    $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=$($map)?Front=Match?Mode=$($mode)?Target=10?TimeLimit=$limit"
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    foreach($arg in @("$root\ModArena.uproject",$url,'-game','-nullrhi','-NoShaderCompile','-NoLiveCoding',
        '-MULTIHOME=127.0.0.1','-nosound','-unattended','-nop4','-NoSplash','-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-UseFixedTimeStep','-FPS=60','-LobbyProof',"-DeadlineProof=$case",'-ArenaStats',"-UserDir=$dir","-AbsLog=$log")){
        $start.ArgumentList.Add($arg)
    }
    $row=[ordered]@{case=$case;map=$map;mode=$mode;seconds=$limit;result='fail';winner=$null;score=$null;
        overtime=0;wins=0;session='';problem='';sha256=$sha}
    try{
        if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed during tests'}
        $proc=[Diagnostics.Process]::Start($start)
        try{
            $proc.BeginOutputReadLine()
            if(!$proc.WaitForExit($WallSeconds*1000)){$proc.Kill($true);throw 'Wall timeout'}
            if($proc.ExitCode){throw "Exit $($proc.ExitCode)"}
        }finally{$proc.Dispose()}
        $text=Get-Content -LiteralPath $log -Raw
        if($text -match 'DEADLINE failed [^\r\n]+'){throw $Matches[0]}
        if($text -match 'LogTemp: Error:|Fatal error|Ensure condition failed'){throw 'Runtime error'}
        if(!$text.Contains("FRONT stage=Match mode=$mode arena=$map goal=10 ")){throw 'Missing requested match settings'}
        $proof=[regex]::Matches($text,"DEADLINE passed case=$case winner=(-?\d+) score=(-?\d+)\b")
        if($proof.Count -ne 1){throw 'Expected one matching pass marker'}
        $row.winner=[int]$proof[0].Groups[1].Value
        $row.score=[int]$proof[0].Groups[2].Value
        $files=@(Get-ChildItem -LiteralPath $dir -File -Recurse -Filter '*.jsonl')
        if($files.Count -ne 1){throw "Expected one stats stream, got $($files.Count)"}
        $row.session=$files[0].BaseName
        $events=@(Get-Content -LiteralPath $files[0].FullName | ForEach-Object {ConvertFrom-Json -InputObject $_})
        if(!$text.Contains("STATS session=$($row.session)") -or
           $text -notmatch "STATS finished events=$($events.Count) dropped=0\b" -or
           $events[0].event -ne 'round.open' -or $events[-1].event -ne 'round.close'){
            throw 'Incomplete telemetry or dropped events'
        }
        for($i=0;$i -lt $events.Count;++$i){
            $e=$events[$i]
            if($e.seq -ne ($i+1) -or $e.session -ne $row.session -or $e.map -ne $map){throw "Unexpected event at index $i"}
        }
        $overtime=@($events|Where-Object event -eq 'round.overtime')
        $wins=@($events|Where-Object event -eq 'round.win')
        $row.overtime=$overtime.Count
        $row.wins=$wins.Count
        if($row.overtime -ne [int]($case -notin 'TimedLead','Untimed') -or $row.wins -ne $limit){
            throw "Unexpected overtime or win count ($($row.overtime), $($row.wins))"
        }
        if($row.wins){
            if($row.winner -lt 0 -or $wins[0].value -ne $row.score){throw 'Final score disagrees with the winning event'}
            if($row.overtime -and $overtime[0].seq -ge $wins[0].seq){throw 'Overtime must precede victory'}
        }elseif($row.winner -ge 0){throw 'Untimed case reported a winner'}
        $row.result='pass'
        Write-Output "PASS $case winner=$($row.winner) score=$($row.score) overtime=$($row.overtime) wins=$($row.wins)"
    }catch{
        $row.problem=$_.Exception.Message
        Write-Warning "$case $($row.problem). See $log"
    }
    $results+=[pscustomobject]$row
    $results|ConvertTo-Json -AsArray|Set-Content -LiteralPath "$folder\Results.json"
}
if(!$results.Count -or 'fail' -in $results.result){throw "Deadline checks failed. See $folder"}
