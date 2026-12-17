#requires -Version 7.4
[CmdletBinding()]
param([Parameter(Mandatory)][string]$PackageRoot,[ValidatePattern('^TeamGames-\d{8}-\d{6}-\d+$')][string]$ReviewRun)
$ErrorActionPreference='Stop'
$job=(Resolve-Path -LiteralPath $PackageRoot).Path
$win="$job\Archive\Windows"
$binary="$win\ModArena\Binaries\Win64\ModArena.exe"
$hash=(Get-FileHash -LiteralPath $binary).Hash
if("$hash Archive\Windows\ModArena\Binaries\Win64\ModArena.exe" -notin (Get-Content -LiteralPath "$job\archive-sha256.txt")){throw 'Wrong packaged binary'}
$dir=if($ReviewRun){(Get-Item -LiteralPath "$job\$ReviewRun").FullName}else{(New-Item -ItemType Directory -Path "$job\TeamGames-$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName}
Write-Output "Evidence $dir"
$rows=@()
foreach($case in 'CTF-Cableworks','CTF-Sunlock','TDM-Foundry','TDM-PumpHouse','TDM-Spillway'){
    $mode,$map=$case.Split('-')
    $out="$dir\$case"
    $test="$out\Game.log"
    if(!$ReviewRun){
        New-Item -ItemType Directory -Path $out | Out-Null
        $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=$($map)?Profile=Foundry?Mode=$($mode)?Practice=0?Switches=0?Target=1?TimeLimit=600?Front=Match"
        $opts=[Diagnostics.ProcessStartInfo]::new($binary)
        $opts.WorkingDirectory=$win
        $opts.UseShellExecute=$false
        $opts.CreateNoWindow=$true
        $opts.WindowStyle='Hidden'
        $opts.RedirectStandardOutput=$true
        $duration=if($mode -eq 'CTF'){135}else{75}
        foreach($arg in @($url,'-NoSplash','-nullrhi','-unattended','-nosound','-nop4','-NoSteam','-MULTIHOME=127.0.0.1','-FPS=60','-UseFixedTimeStep','-ArenaStats',"-SECONDS=$duration","-UserDir=$out","-AbsLog=$test")){
            $opts.ArgumentList.Add($arg)
        }
        $proc=[Diagnostics.Process]::Start($opts)
        try{
            $proc.BeginOutputReadLine()
            if(!$proc.WaitForExit(120000)){ $proc.Kill($true); throw "Timeout in $case" }
            if($proc.ExitCode){throw "$case exited $($proc.ExitCode)"}
        }finally{$proc.Dispose()}
    }
    $files=@(Get-ChildItem -LiteralPath $out -File -Filter '*.jsonl' -Recurse)
    if($files.Count -ne 1){throw "Expected one stats stream in $case"}
    $text=Get-Content -LiteralPath $test -Raw
    $ev=@(Get-Content -LiteralPath $files[0].FullName|ConvertFrom-Json)
    if(!$text.Contains("STATS finished events=$($ev.Count) dropped=0") -or !$text.Contains("TEAMAI start map=$map mode=$mode bots=3 ") -or
        $text -match 'Fatal error|Ensure condition failed|LogTemp: Error:|ROOK skipped|COLLECTOR procedural fallback' -or $ev[-1].event -ne 'round.close'){throw "Incomplete test $test"}
    $team=@($ev|Where-Object event -eq participant.join)
    if($team.Count -ne 4 -or @($team | Where-Object value -eq 0).Count -ne 2 -or @($team | Where-Object value -eq 1).Count -ne 2){throw 'Unbalanced roster'}
    $pickups=@(); $uses=@(); $owned=@{}; $n=0
    foreach($event in $ev){
        if($event.seq -ne (++$n) -or $event.session -ne $files[0].BaseName -or $event.map -ne $map){throw "Stats discontinuity at $n"}
        $id=$event.actor
        if($event.event -eq 'participant.spawn'){$owned[$id]=@{}}
        if($event.event -notin 'pickup.gear','gear.use'){continue}
        if($id -notin 10001,10002,10003){throw 'Expected action by a team bot'}
        $slot=$event.value
        if($event.event -eq 'pickup.gear'){
            if($slot -notin 1..8){throw "Invalid pickup $slot"}
            $owned[$id][$slot]=$true
            $pickups+=$slot
        }else{
            if($slot -and !$owned[$id][$slot]){throw "Missing grant for player $id slot $slot"}
            $uses+=$slot
        }
    }
    $wins=@($ev|Where-Object event -eq round.win)
    if($wins.Count -ne 1 -or $wins[0].value -ne 1 -or $wins[0].actor -notin 10001,10002,10003){throw "No valid winning team in $case"}
    $captures=@($ev|Where-Object event -eq objective.capture)
    $takes=@($ev|Where-Object event -eq objective.take)
    if($mode -eq 'CTF' -and ($captures.Count -ne 1 -or !$takes.Count -or $captures[0].ms -ne $wins[0].ms)){throw "No valid capture in $case"}
    $nonStarter=@($uses|Where-Object {$_ -gt 0}).Count
    if(!$nonStarter){throw "No upgraded uses in $case"}
    $row=[pscustomobject]@{
        Case=$case;Events=$ev.Count;WinMs=$wins[0].ms;Pickups=$pickups;Uses=$uses;NonStarter=$nonStarter;Takes=$takes.Count;Captures=$captures.Count;Sha256=$hash
    }
    $rows+=$row
    if(!$ReviewRun){$rows|ConvertTo-Json -AsArray|Set-Content -LiteralPath "$dir\Results.json"}
    Write-Output "Passed $case win=$($wins[0].ms) pickups=$($pickups -join ',') uses=$($uses.Count) nonstarter=$nonStarter takes=$($takes.Count) captures=$($captures.Count)"
}
