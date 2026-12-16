#requires -Version 7.4
# Run complete one-minute and ten-minute matches, plus clockless and fixed-rule
# controls. 16 Hz gives an exact binary step without a gameplay frame cap.
[CmdletBinding()]
param(
    [Alias('Case','Cases')][ValidateSet('DM','TDM','CTF','INSTAGIB','SURGE','RELAY','CIRCUIT','FREEZE','INSTAFREEZE','SALTRUN','FREE','UNTIMED')]
    [string[]]$Modes=@('DM','TDM','CTF','INSTAGIB','SURGE','RELAY','CIRCUIT','FREEZE','INSTAFREEZE','SALTRUN','FREE','UNTIMED'),
    [ValidateSet(1,10)][int[]]$Minutes=@(1,10),
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(30,600)][int]$WallSeconds=180
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $module).Hash
$folder=(New-Item -ItemType Directory -Path "$root\Saved\MatchClock\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
Write-Output "Match clock evidence $folder"
Write-Output "Module SHA-256 $sha"
$results=@()
foreach($mode in ($Modes.ToUpperInvariant()|Select-Object -Unique)){
    $control=$mode -in 'FREEZE','INSTAFREEZE','SALTRUN','FREE','UNTIMED'
    $fixture=if($mode -eq 'UNTIMED'){'DM'}else{$mode}
    $presets=if($mode -eq 'UNTIMED'){0}elseif($control){1}else{$Minutes|Select-Object -Unique}
    foreach($preset in $presets){
        $label="$mode-$preset"
        $dir=(New-Item -ItemType Directory -Path "$folder\$label").FullName
        $log="$dir\Game.log"
        $limit=if($control){0}else{$preset*60}
        $tie=$limit -eq 600
        $url='/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup'
        $options=@("$root\ModArena.uproject",$url,'-game','-nullrhi','-NoShaderCompile','-NoLiveCoding',
            '-MULTIHOME=127.0.0.1','-NoMessaging','-nosound','-unattended','-nop4','-NoSplash','-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
            '-UseFixedTimeStep','-FPS=16','-MatchClockProof',"-ClockCase=$fixture","-ClockMinutes=$preset",
            '-ArenaStats',"-UserDir=$dir","-AbsLog=$log")
        if($mode -ne 'SALTRUN'){$options+='-NoTeamBots'}
        $start=[Diagnostics.ProcessStartInfo]::new($exe)
        $start.WorkingDirectory=$root
        $start.UseShellExecute=$false
        $start.WindowStyle='Hidden'
        $start.CreateNoWindow=$true
        $start.RedirectStandardOutput=$true
        foreach($option in $options){$start.ArgumentList.Add($option)}
        $row=[ordered]@{case=$label;limit=$limit;result='fail';winner=$null;score=$null;seconds=$null;
            overtime=$tie;session='';problem='';sha256=$sha}
        try{
            if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed during tests'}
            $proc=[Diagnostics.Process]::Start($start)
            try{
                $proc.BeginOutputReadLine()
                if(!$proc.WaitForExit($WallSeconds*1000)){$proc.Kill($true);throw 'Wall timeout'}
                if($proc.ExitCode){throw "Exit $($proc.ExitCode)"}
            }finally{$proc.Dispose()}
            $text=Get-Content -LiteralPath $log -Raw
            if($text -match 'MATCHCLOCK failed [^\r\n]+'){throw $Matches[0]}
            if($text -match 'LogTemp: Error:|Fatal error|Ensure condition failed'){throw 'Runtime error'}
            $proof=[regex]::Matches($text,"MATCHCLOCK passed case=$fixture minutes=$preset limit=$limit goal=(\d+) finalSamples=(\d+) winner=(-?\d+) score=(\d+) overtime=([01]) elapsed=([\d.]+)")
            if($proof.Count -ne 1 -or !$text.Contains("MATCHCLOCK live case=$fixture ")){throw 'Missing match clock proof'}
            $fields=$proof[0].Groups
            $row.winner=[int]$fields[3].Value
            $row.score=[int]$fields[4].Value
            $row.seconds=[double]$fields[6].Value
            $files=@(Get-ChildItem -LiteralPath $dir -File -Recurse -Filter '*.jsonl')
            if($files.Count -ne 1){throw "Expected one stats stream, got $($files.Count)"}
            $row.session=$files[0].BaseName
            $events=@(Get-Content -LiteralPath $files[0].FullName | ForEach-Object {ConvertFrom-Json -InputObject $_})
            if(!$text.Contains("STATS session=$($row.session)") -or
               $text -notmatch "STATS finished events=$($events.Count) dropped=0\b" -or
               $events[0].event -ne 'round.open' -or $events[0].ms -ne 0 -or $events[-1].event -ne 'round.close'){
                throw 'Incomplete stats stream'
            }
            for($i=0;$i -lt $events.Count;++$i){
                $e=$events[$i]
                if($e.seq -ne ($i+1) -or $e.session -ne $row.session){throw "Unexpected event at index $i"}
            }
            $ot=@($events|Where-Object event -eq 'round.overtime')
            $wins=@($events|Where-Object event -eq 'round.win')
            if($ot.Count -ne [int]$tie -or [int]$fields[5].Value -ne [int]$tie -or $wins.Count -ne [int](!$control)){
                throw 'Overtime or win count mismatch'
            }
            if($control){
                if($row.winner -ge 0 -or $row.score -or ($mode -ne 'SALTRUN' -and $row.seconds -lt 61)){
                    throw 'Unexpected time-based result in a clockless mode'
                }
            }else{
                $win=$wins[0]
                $expectedScore=if($mode -eq 'SURGE'){3}else{1}
                if([int]$fields[1].Value -ne 5 -or [int]$fields[2].Value -ne 16 -or $row.winner -lt 0 -or
                   $row.score -ne $expectedScore -or $win.value -ne $expectedScore -or
                   [Math]::Abs($win.ms-$row.seconds*1000) -gt 1){throw 'Winner, clock or scoring unit mismatch'}
                if($tie){
                    if($ot[0].ms -ne 600000 -or $ot[0].seq -ge $win.seq -or $win.ms -lt 600500 -or $win.ms -gt 601000){
                        throw 'Unexpected overtime boundary or winner order'
                    }
                }elseif($win.ms -ne 60000){throw 'Timed leader did not win at 60 seconds'}
                if($mode -in 'CTF','RELAY'){
                    $captures=@($events|Where-Object event -eq 'objective.capture')
                    if($captures.Count -ne 1 -or $captures[0].seq -ge $win.seq -or
                       (!$tie -and ($captures[0].ms -lt 59000 -or $captures[0].ms -ge 60000))){
                        throw 'Expected a decisive flag capture before the win'
                    }
                }
            }
            $row.result='pass'
            Write-Output "PASS $label limit=$limit elapsed=$($row.seconds) winner=$($row.winner) score=$($row.score) overtime=$tie"
        }catch{
            $row.problem=$_.Exception.Message
            Write-Warning "$label $($row.problem). See $log"
        }
        $results+=[pscustomobject]$row
        $results|ConvertTo-Json -AsArray|Set-Content -LiteralPath "$folder\Results.json"
    }
}
if(!$results.Count -or 'fail' -in $results.result){throw "Match clock checks failed. See $folder"}
