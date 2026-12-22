#requires -Version 7.4
# Compare accepted uses in simulation time. No rendering or actual device playback.
[CmdletBinding()]
param(
    [switch]$Measure,
    [ValidatePattern('^\d{8}-\d{6}-\d+\z')][string]$ReviewRun,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(30,300)][int]$WallSeconds=120
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$rates=30,60,144,480
# Predeclare independent expectations instead of consuming catalog values or proof totals.
$items=@(
    @{name='Pulse';slot=0;action='pulse';delay=100;stock=-1;hold=5500}
    @{name='Arc';slot=6;action='channel';delay=50;stock=100;hold=4000}
    @{name='Nova';slot=2;action='burst';delay=75;stock=80;hold=4000}
)

function Invoke-HeldRun([int]$Hz,[string]$Dir){
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Module changed before launch'}
    $exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
    $url='/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?Practice=1?Front=Match'
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
    foreach($arg in @("$root\ModArena.uproject",$url,'-game','-nullrhi','-NoShaderCompile','-NoLiveCoding',
        '-NoSplash','-nosound','-unattended','-nop4','-NoSteam','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-MULTIHOME=127.0.0.1','-NoMessaging','-ActionAudioProof','-UseFixedTimeStep',"-FPS=$Hz",
        '-LobbyProof','-HeldCadenceProof','-ArenaStats',"-UserDir=$Dir","-AbsLog=$Dir\Game.log")){
        $start.ArgumentList.Add($arg)
    }
    $proc=[Diagnostics.Process]::Start($start)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit(1000*$WallSeconds)){$proc.Kill($true);throw "Timeout at $Hz Hz"}
        if($proc.ExitCode){throw "Exit $($proc.ExitCode) at $Hz Hz"}
    }finally{$proc.Dispose()}
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Module changed during launch'}
}

function Confirm-HeldEvidence([int]$Hz,[string]$Text,$Rows){
    if($Text -match 'CADENCE failed[^\r\n]*|LogTemp: Error:[^\r\n]*|Fatal error|Ensure condition failed'){
        throw "Runtime failure at $Hz Hz. $($Matches[0])"
    }
    $actor=$Rows[3].actor
    if($actor -lt 0 -or $Rows.Count -lt 8 -or !$Text.Contains("-FPS=$Hz ") -or
       !$Text.Contains("CADENCE start hz=$Hz actor=$actor map=PumpHouse mode=DM practice=1") -or
       !$Text.Contains("CADENCE passed hz=$Hz ") -or !$Text.Contains("STATS finished events=$($Rows.Count) dropped=0")){
        throw "Incomplete local practice at $Hz Hz"
    }
    $prefix='round.open','mod.active','rules.switches','participant.join','participant.spawn','pickup.gear','pickup.gear'
    for($i=0;$i -lt $Rows.Count;++$i){
        $e=$Rows[$i]
        $event=if($i -lt 7){$prefix[$i]}elseif($i -eq $Rows.Count-1){'round.close'}else{'gear.use'}
        $who=if($i -in 0,1,2 -or $i -eq $Rows.Count-1){-1}else{$actor}
        if($e.version -ne 1 -or $e.session -cne $Rows[0].session -or $e.seq -ne ($i+1) -or $e.actor -ne $who -or
           $e.event -cne $event -or $e.map -cne 'PumpHouse' -or $e.profile -cne 'FOUNDRY' -or
           $e.ms -lt 0 -or ($i -gt 0 -and $e.ms -lt $Rows[$i-1].ms)){
            throw "Unexpected telemetry at $Hz Hz event $($i+1)"
        }
    }
    if($Rows[3].value -ne -1 -or $Rows[5].value -ne 2 -or $Rows[6].value -ne 6){throw 'Unexpected roster or pickups'}
    $edges=[regex]::Matches($Text,'CADENCE slot=(\d) edge=(\w+) frames=(\d+) ms=(\d+) charges=(-?\d+)')
    $sounds=[regex]::Matches($Text,'ACTION_SOUND source=(\d+) local=(\d+) action=(\w+) alt=(\d+) samples=(\d+)')
    if($edges.Count -ne 15 -or $sounds.Count -ne ($Rows.Count-8)){throw "Missing hold boundaries or audio at $Hz Hz"}
    $tick=1000.0/$Hz
    $n=0
    $before=0
    foreach($item in $items){
        $stock=$item.stock
        $span=0,$item.hold,1000,500,500
        $names='down','up','restart','release','end'
        for($k=0;$k -lt 5;++$k){
            $edge=$edges[$before+$k]
            $g=$edge.Groups
            $ms=[int]$g[4].Value
            if([int]$g[1].Value -ne $item.slot -or $g[2].Value -cne $names[$k] -or
               ($k -and ([int]$g[3].Value -ne $span[$k]*$Hz/1000 -or [math]::Abs($ms-$last-$span[$k]) -gt 3)) -or
               (!$k -and $before -and $ms -le $last)){throw "Wrong input interval for $($item.name) at $Hz Hz"}
            if($k -in 1,3){
                # Use the logged press and release to group cues. Require every cue's
                # corresponding authoritative use inside the same simulation interval.
                $first=$n
                $maxDrift=0
                $minGap=99999
                $maxGap=0
                while($n -lt $sounds.Count -and $sounds[$n].Index -lt $edge.Index){
                    $sound=$sounds[$n]
                    $a=$sound.Groups
                    $use=$Rows[$n+7]
                    if($sound.Index -lt $edges[$before+$k-1].Index -or [int]$a[1].Value -ne $actor -or
                       $a[2].Value -ne '1' -or $a[3].Value -cne $item.action -or $a[4].Value -ne '0' -or
                       [int]$a[5].Value -lt 1800 -or [int]$a[5].Value -gt 12000 -or $use.value -ne $item.slot -or
                       $use.ms -lt $last -or $use.ms -gt $ms){
                        throw "Unpaired or out-of-hold use $n at $Hz Hz"
                    }
                    $dt=$use.ms-$Rows[$first+7].ms
                    $drift=$dt-(($n-$first)*$item.delay)
                    if($n -eq $first){
                        if($use.ms-$last -gt 2*$tick+2){throw "Late first use at $Hz Hz"}
                    }else{
                        $gap=[int]($use.ms-$Rows[$n+6].ms)
                        $minGap=[math]::Min($minGap,$gap)
                        $maxGap=[math]::Max($maxGap,$gap)
                        # Allow floor/ceil tick quantization, never an idle-time burst.
                        if($gap -lt [math]::Floor($item.delay*$Hz/1000)*$tick-2 -or $drift -lt -$tick-2){
                            throw "Early $($item.name) use at $Hz Hz after $gap ms"
                        }
                    }
                    $maxDrift=[math]::Max($maxDrift,[math]::Abs([int]$drift))
                    ++$n
                }
                $count=$n-$first
                if($count -lt 2){throw "Missing sustained $($item.name) actions at $Hz Hz"}
                if($stock -gt 0){$stock-=$count}
                $ideal=[int][math]::Ceiling($span[$k]/$item.delay)
                [pscustomobject][ordered]@{
                    hz=$Hz;item=$item.name;input=$names[$k-1];ms=$span[$k];ideal=$ideal;accepted=$count
                    minGapMs=$minGap;maxGapMs=$maxGap;maxDriftMs=$maxDrift
                    onPace=([math]::Abs($count-$ideal) -le 1 -and $maxDrift -le $tick+2)
                }
            }
            if([int]$g[5].Value -ne $stock -or (!$stock) -or ($item.slot -and $stock -lt 0)){
                throw "Charge mismatch at $($item.name) $($names[$k]) at $Hz Hz"
            }
            $last=$ms
        }
        $before+=5
    }
    if($n -ne $sounds.Count){throw 'Action after the last release'}
}

if($ReviewRun){
    $out="$root\Saved\HeldCadence\$ReviewRun"
    $report=Get-Content -LiteralPath "$out\Results.json" -Raw|ConvertFrom-Json
    if($report.sha256 -cnotmatch '^[A-F0-9]{64}$' -or $report.runs.Count -ne 4){throw 'Incomplete evidence'}
}else{
    $out=(New-Item -ItemType Directory -Path "$root\Saved\HeldCadence\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    $sha=(Get-FileHash -LiteralPath $module).Hash
}
Write-Host "Held cadence evidence $out"
$runs=@()
foreach($hz in $rates){
    $dir="$out\$hz"
    if(!$ReviewRun){
        $null=New-Item -ItemType Directory -Path $dir
        Invoke-HeldRun $hz $dir
    }
    $files=@(Get-ChildItem -LiteralPath $dir -File -Filter '*.jsonl' -Recurse)
    if($files.Count -ne 1){throw "Expected exactly one stream at $hz Hz"}
    $rows=@(Get-Content -LiteralPath $files[0].FullName|ConvertFrom-Json)
    $log=Get-Content -LiteralPath "$dir\Game.log" -Raw
    if($files[0].BaseName -cnotmatch '^[A-F0-9]{32}$' -or $files[0].BaseName -cne $rows[0].session -or
       $rows[0].session -in $runs.session){throw "Incorrect or reused session at $hz Hz"}
    $windows=@(Confirm-HeldEvidence $hz $log $rows)
    $result=[pscustomobject][ordered]@{
        hz=$hz;session=$rows[0].session;telemetry=(Get-FileHash -LiteralPath $files[0].FullName).Hash
        log=(Get-FileHash -LiteralPath "$dir\Game.log").Hash;windows=$windows
    }
    if($ReviewRun){
        $saved=$report.runs[$runs.Count]
        if(($result|ConvertTo-Json -Depth 5 -Compress) -cne ($saved|ConvertTo-Json -Depth 5 -Compress)){
            throw "Evidence changed at $hz Hz"
        }
    }
    $runs+=$result
    Write-Host "$hz Hz counts (held/restart) Pulse $($windows[0].accepted)/$($windows[1].accepted), Arc $($windows[2].accepted)/$($windows[3].accepted), Nova $($windows[4].accepted)/$($windows[5].accepted)"
}
$failures=@()
foreach($i in 0..5){
    $samples=@($runs|ForEach-Object {$_.windows[$i]})
    $range=$samples.accepted|Measure-Object -Minimum -Maximum
    $spread=[int]($range.Maximum-$range.Minimum)
    $drift=($samples.maxDriftMs|Measure-Object -Maximum).Maximum
    $key="$($samples[0].item) $($samples[0].input)"
    Write-Host "$key expected $($samples[0].ideal), spread $spread, max drift $drift ms"
    if($spread -gt 1 -or $false -in $samples.onPace){$failures+=$key}
}
if(!$ReviewRun){
    [ordered]@{sha256=$sha;runs=$runs;offPace=$failures}|ConvertTo-Json -Depth 6|Set-Content -LiteralPath "$out\Results.json"
}
if($failures.Count){
    if(!$Measure){throw "Off pace at $($failures -join ', '). See $out\Results.json"}
    Write-Warning "Baseline only. Off pace at $($failures -join ', ')"
}else{'PASS held and restarted cadence, authoritative uses, owner cues and inventory at 30, 60, 144 and 480 Hz'}
