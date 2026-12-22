#requires -Version 7.4
# Compare matched packaged benchmark triplicates. Preserve every raw measurement.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Baseline,
    [Parameter(Mandatory)][string]$Candidate
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
function Read-Benchmark([string]$Root) {
    $meta=Get-Content -Raw -LiteralPath (Join-Path $Root Run.json) | ConvertFrom-Json
    if(!$meta.packageRoot){throw 'Packaged measurements required'}
    $rows=Import-Csv -LiteralPath (Join-Path $Root Summary.csv)
    $groups=@{}
    foreach($r in $rows){
        if($r.Run -notmatch '^(.+)-(Competitive|Quality)-([123])$' -or $r.Phase -notin 'Cold','Warm' -or [int]$r.Frames -lt 1){
            throw "Invalid row in $Root"
        }
        $key="$($Matches[1])-$($Matches[2])-$($r.Phase)"
        if(!$groups.ContainsKey($key)){$groups[$key]=@{}}
        if($groups[$key].ContainsKey($Matches[3])){throw "Duplicate $key in $Root"}
        $groups[$key][$Matches[3]]=$r
    }
    if(!$groups.Count){throw "No results in $Root"}
    foreach($key in $groups.Keys){
        $route=$key -replace '-(Warm|Cold)$',''
        if(!$groups.ContainsKey("$route-Cold") -or !$groups.ContainsKey("$route-Warm")){throw "Missing phase for $route"}
    }
    [pscustomobject]@{Info=$meta;Rows=$groups}
}
function Get-Median($Group,[string]$Metric) {
    if($Group.Count -ne 3){throw 'Expected three passes per scene, phase and preset'}
    $values=foreach($row in $Group.Values){
        $value=[double]$row.$Metric
        if(![double]::IsFinite($value) -or $value -le 0){throw "Invalid $Metric for $($row.Run)"}
        $value
    }
    ($values|Sort-Object)[1]
}
$a=Read-Benchmark $Baseline
$b=Read-Benchmark $Candidate
foreach($key in 'resolution','screenPercentage','measureRaster','benchmarkQueue','courseCapture','finishCurrentFrame','warmupSeconds','seed','gpu','cpu','os'){
    if($null -eq $a.Info.$key -or $null -eq $b.Info.$key){throw "Missing $key"}
    if(($a.Info.$key|ConvertTo-Json -Compress) -cne ($b.Info.$key|ConvertTo-Json -Compress)){throw "Mismatched $key"}
}
if(Compare-Object @($a.Rows.Keys) @($b.Rows.Keys)){throw 'Different routes, phases or presets'}
foreach($key in $a.Rows.Keys|Sort-Object){
    foreach($metric in 'P95','P99','Game95','Render95','GPU95','ResidentMiB','RequiredMiB'){
        $before=Get-Median $a.Rows[$key] $metric
        $after=Get-Median $b.Rows[$key] $metric
        [pscustomobject]@{Route=$key;Metric=$metric;Baseline=$before;Candidate=$after
            ChangePercent=[math]::Round(100*($after/$before-1),2);Investigate=($after -gt 1.1*$before)}
    }
}
