#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$PackageRoot,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [switch]$Patrol,
    [ValidateSet('PumpHouse','Spillway')][string[]]$Arenas=@('PumpHouse','Spillway'),
    [int[]]$Seed=@(7919,104729,65537)
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$project=@()
if($PackageRoot){
    $exe=(Resolve-Path -LiteralPath "$PackageRoot\Archive\Windows\ModArena\Binaries\Win64\ModArena.exe").Path
}else{
    $exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
    $project=@("$root\ModArena.uproject")
}
$out=(New-Item -ItemType Directory -Path "$root\Saved\Balance\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID" -Force).FullName
Write-Output "Practice match report $out"
function Measure-PracticeMatch([string]$Layout,[string]$Profile,[string]$Skill,[int]$Number){
    $case=(New-Item -ItemType Directory -Path "$out\$Layout-$Profile-$Skill-$Number").FullName
    $log="$case\Match.log"
    $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=$($Layout)?Difficulty=$($Skill)?Profile=$Profile"
    $argsList=$project+@($url,'-NoShaderCompile','-NoLiveCoding','-game','-BotMatch',"-BotSeed=$Number",'-ArenaStats','-nullrhi','-nosound','-unattended',
        '-NoSplash','-UseFixedTimeStep','-FPS=60',"-UserDir=$case","-AbsLog=$log")
    if($Patrol){$argsList+='-BotPatrol'}
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$exe
    $start.WorkingDirectory=$root
    $start.WindowStyle='Hidden'
    $start.UseShellExecute=$false
    $start.RedirectStandardOutput=$true
    foreach($arg in $argsList){$start.ArgumentList.Add($arg)}
    $child=[Diagnostics.Process]::Start($start)
    try{
        $child.BeginOutputReadLine()
        if(!$child.WaitForExit(90000)){
            if(!$child.HasExited){$child.Kill()}
            throw "Timeout $case"
        }
        if($child.ExitCode){throw "Exit $($child.ExitCode) in $case"}
    }finally{$child.Dispose()}
    $text=Get-Content -LiteralPath $log -Raw
    $hard=[int]($Skill -eq 'Hard')
    $pattern="BOT result map=$Layout profile=$Profile hard=$hard seed=$Number time=([\d.]+) score=(\d+) deaths=(\d+) recoveries=(\d+) stuck=([\d.]+) pickups=(\d+)"
    if($text -match 'Error: BOT|Fatal error|Ensure condition failed' -or $text -notmatch $pattern){throw "Invalid match result in $case"}
    $summary=$Matches.Clone()
    $crossings=0
    if($Patrol){
        if($text -notmatch 'BOT patrol crossings=([1-9][0-9]*)'){throw "Missing traversal $case"}
        $crossings=[int]$Matches[1]
    }
    $files=@(Get-ChildItem "$case\Saved\Stats" -File -Filter '*.jsonl')
    if($files.Count -ne 1){throw "Missing isolated stats $case"}
    $rows=@(Get-Content $files[0].FullName|ConvertFrom-Json)
    $joins=@($rows|Where-Object event -eq 'participant.join')
    $wins=@($rows|Where-Object event -eq 'round.win')
    $cap=@($rows|Where-Object event -eq 'mod.active')
    if(!$text.Contains("STATS finished events=$($rows.Count) dropped=0") -or $wins.Count -ne 1 -or $cap.Count -ne 1 -or
       $wins[0].value -ne $cap[0].value -or $joins.Count -ne 1){throw "Score mismatch in $case"}
    $player=$joins[0].actor
    $playerFrags=$botFrags=$taken=0
    $bots=@{}
    $i=0
    foreach($row in $rows){
        ++$i
        if($row.seq -ne $i -or $row.map -ne $Layout -or $row.profile -ne $Profile){throw "Telemetry mismatch $case"}
        if($row.event -eq 'score.frags'){
            if($row.actor -eq $player){++$playerFrags}
            else{++$botFrags;$bots[$row.actor]=$row.value}
        }
        if($row.event -eq 'impact.damage' -and $row.actor -eq $player){$taken+=$row.value}
    }
    if($playerFrags -ne [int]$summary[2] -or $botFrags -ne [int]$summary[3]){throw "Frag mismatch in $case"}
    $best=[int]($bots.Values|Measure-Object -Maximum).Maximum
    if([Math]::Max([int]$playerFrags,$best) -ne $wins[0].value){throw "Winner mismatch in $case"}
    [pscustomobject]@{Map=$Layout;Crossings=$crossings;Profile=$Profile;Difficulty=$Skill;Seed=$Number;Seconds=[double]$summary[1]
        PlayerScore=$playerFrags;TopBot=$best;Margin=$playerFrags-$best;Deaths=$botFrags;DamageTaken=$taken
        Recoveries=[int]$summary[4];StuckSeconds=[double]$summary[5];BotPickups=[int]$summary[6]}
}
$all=foreach($n in $Seed){
    foreach($map in $Arenas){
        foreach($rule in 'Foundry','Orbit'){
            foreach($difficulty in 'Normal','Hard'){
                $row=Measure-PracticeMatch $map $rule $difficulty $n
                $row|Export-Csv "$out\Matches.csv" -Append
                $row
            }
        }
    }
}
$all|Group-Object Map,Profile,Difficulty|ForEach-Object {
    $g=$_.Group
    [pscustomobject]@{Group=$_.Name;Matches=$_.Count;Damage=($g.DamageTaken|Measure-Object -Sum).Sum
        Pickups=($g.BotPickups|Measure-Object -Sum).Sum;MinMargin=($g.Margin|Measure-Object -Minimum).Minimum
        StuckSeconds=($g.StuckSeconds|Measure-Object -Sum).Sum;Deaths=($g.Deaths|Measure-Object -Sum).Sum}
}|Format-Table -AutoSize
