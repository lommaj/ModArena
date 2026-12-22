#requires -Version 7.4
# Only the isolated practice process gets a fixed simulation step.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidatePattern('^\d{8}-\d{6}-\d+\z')][string]$ReviewRun
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$out="$root\Saved\LoadoutRates"
if($ReviewRun){
    $out="$out\$ReviewRun"
    $runs=Import-Csv "$out\Runs.csv"
}else{
    $out=(New-Item -ItemType Directory -Path "$out\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    $runs=@()
}
"Rate evidence $out"
$rates=30,60,144,480
$packs='Base','Circuit','CircuitAlt'
$delays=@{Base=@(100,950,75,360,800,800,50,1450,105);Circuit=@(240,360,320,110,680,420,620,480,1600);CircuitAlt=@(125,620,880,65,820,560,780,820,1600)}
$summary=@()
$binary=''
$seen=@{}
foreach($pack in $packs){
    $sequence=''
    foreach($hz in $rates){
        if(!$ReviewRun){
            $call=@(& "$PSScriptRoot\TestLoadout.ps1" -EngineRoot $EngineRoot -Pack $pack -Arenas PumpHouse -SimulationHz $hz)
            if($call[0] -notmatch '^Loadout proof .+[\\/]([0-9]{8}-[0-9]{6}-[0-9]+)$'){throw "Missing proof directory for $pack $hz"}
            $runs+=[pscustomobject]@{pack=$pack;hz=$hz;run=$Matches[1]}
            $runs|Export-Csv "$out\Runs.csv"
        }
        $row=@($runs|Where-Object {$_.pack -ceq $pack -and [int]$_.hz -eq $hz})
        if($row.Count -ne 1 -or $row[0].run -cnotmatch '^\d{8}-\d{6}-\d+\z' -or $seen[$row[0].run]){throw 'Missing or duplicate rate session'}
        $id=$row[0].run
        $seen[$id]=$true
        $directory="$root\Saved\Loadout\$id"
        $result=@(Get-Content "$directory\Results.json" -Raw|ConvertFrom-Json)
        if($result.Count -ne 1 -or $result[0].pack -cne $pack -or $result[0].map -cne 'PumpHouse' -or
           $result[0].result -cne 'pass' -or $result[0].simulationHz -ne $hz){throw "Unexpected practice result $id"}
        if(!$binary){$binary=$result[0].sha256}
        if($binary -cnotmatch '^[0-9A-F]{64}$' -or $binary -cne $result[0].sha256){throw 'Loadout module changed'}
        $log=Get-Content "$directory\PumpHouse\Game.log" -Raw
        $retries=[regex]::Matches($log,'LOADOUT retry key=(\d) dt=(\d+\.\d+) denied=1')
        if($retries.Count -ne 9 -or !$log.Contains("LOADOUT passed map=PumpHouse ")){throw "Missing cooldown checks $id"}
        foreach($i in 0..8){
            $dt=[double]::Parse($retries[$i].Groups[2].Value,[cultureinfo]::InvariantCulture)
            if([int]$retries[$i].Groups[1].Value -ne $i+1 -or [math]::Abs($hz*$dt-1) -gt .0001){throw "Step mismatch $id"}
        }
        $files=@(Get-ChildItem "$directory\PumpHouse" -Recurse -Filter '*.jsonl' -File)
        if($files.Count -ne 1){throw 'Expected one local game stream'}
        $events=@(Get-Content $files[0].FullName|ConvertFrom-Json)
        $uses=@($events|Where-Object event -eq 'gear.use')
        $cues=[regex]::Matches($log,'ACTION_SOUND source=(\d+) local=1 action=(\w+) alt=([01]) samples=(\d+)')
        $expected=switch($pack){Base{272} Circuit{166} CircuitAlt{111}}
        if($uses.Count -ne $expected -or $uses.Count -ne $result[0].uses -or $cues.Count -ne $uses.Count -or
           $cues.Count -ne $result[0].cues){throw "Count mismatch $id, $($uses.Count) uses and $($cues.Count) cues"}
        $signature=for($i=0;$i -lt $uses.Count;++$i){
            $e=$uses[$i]
            $g=$cues[$i].Groups
            if($e.value -notin (0..8) -or $e.actor -ne [int]$g[1].Value -or [int]$g[4].Value -lt 1800){throw "Unmatched action $i"}
            if($i -gt 0 -and $e.value -eq $uses[$i-1].value){
                $priorAlt=$cues[$i-1].Groups[3].Value -eq '1'
                $style=if($pack -eq 'Base'){'Base'}elseif($priorAlt){'CircuitAlt'}else{'Circuit'}
                $delay=$delays[$style][$e.value]
                $interval=$e.ms-$uses[$i-1].ms
                # Millisecond telemetry is quantized. Include input sampling and the deliberate retry.
                if($interval -lt $delay-1 -or $interval -gt $delay+5000/$hz+1){
                    throw "$pack $hz slot $($e.value) interval $interval expected $delay ms plus input sampling"
                }
            }
            "$($e.value)/$($g[2].Value)/$($g[3].Value)/$($g[4].Value)"
        }
        $order=$signature -join '|'
        if(!$sequence){$sequence=$order}
        if($sequence -cne $order){throw "Different accepted actions or sounds in $id"}
        $summary+=[pscustomobject]@{Pack=$pack;Hz=$hz;Uses=$uses.Count;Cues=$cues.Count;Retries=$retries.Count;Run=$id}
        "PASS $pack $hz Hz $($uses.Count) actions"
    }
}
if($runs.Count -ne 12){throw 'Unexpected matrix size'}
if(!$ReviewRun){$summary|Export-Csv "$out\Results.csv"}
"PASS $($summary.Count) practice games, $(($summary.Uses|Measure-Object -Sum).Sum) ordered actions, $(($summary.Retries|Measure-Object -Sum).Sum) cooldown refusals."
