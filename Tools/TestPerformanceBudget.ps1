#requires -Version 7.4
# Optional, read-only comparison. No project targets are assumed.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Report,
    [Parameter(Mandatory)][string]$Budget
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$job=(Resolve-Path -LiteralPath $Report).Path
$meta=Get-Content -LiteralPath "$job\Run.json" -Raw|ConvertFrom-Json -AsHashtable
$policy=Get-Content -LiteralPath $Budget -Raw|ConvertFrom-Json -AsHashtable
$rows=@(Import-Csv -LiteralPath "$job\Summary.csv")
if(!$rows.Count -or !$policy.limits.Count){throw 'No performance rows or limits supplied.'}
foreach($key in 'resolution','screenPercentage','measureRaster','benchmarkQueue','finishCurrentFrame','courseCapture','warmupSeconds','seed'){
    if(!$policy.Contains($key) -or !$meta.Contains($key) -or ($policy[$key]|ConvertTo-Json -Compress) -cne ($meta[$key]|ConvertTo-Json -Compress)){
        throw "Benchmark settings mismatch for $key"
    }
}
$build=if($meta.packageRoot){'Package'}else{'Editor'}
if($policy.build -ne $build){throw "Wrong executable type. Report is $build"}
$seen=@{}
$failed=0
foreach($limit in $policy.limits){
    $metric=$limit.metric
    if($metric -notin 'P50','P95','P99','Peak','Game95','Game99','Render95','Render99','GPU95','GPU99','ResidentMiB','RequiredMiB' -or
        $limit.phase -notin 'Cold','Warm' -or $limit.scene -notin 'PumpHouse','Spillway','Foundry','Lab' -or
        $limit.preset -notin 'Competitive','Quality' -or $limit.max -is [bool] -or $limit.max -is [string] -or
        ![double]::IsFinite([double]$limit.max) -or [double]$limit.max -le 0){
        throw "Invalid limit $($limit|ConvertTo-Json -Compress)"
    }
    $prefix="$($limit.scene)-$($limit.preset)"
    $match=@($rows|Where-Object {$_.Run -match "^$prefix-[1-9][0-9]*$" -and $_.Phase -eq $limit.phase})
    if(!$match.Count){throw "Missing $prefix $($limit.phase) measurements"}
    foreach($row in $match){
        $key="$($row.Run) $($row.Phase) $metric"
        if($seen.ContainsKey($key)){throw "Duplicate measurement or limit for $key"}
        $seen[$key]=$true
        $log=Get-Content -LiteralPath "$job\$($row.Run).log" -Raw
        if($log -notmatch 'Metadata set\s*:\s*gpu="([^"]+)"' -or $Matches[1] -ne $policy.gpu){
            throw "Graphics adapter mismatch for $key"
        }
        $v=[double]$row.$metric
        if(![double]::IsFinite($v) -or $v -le 0 -or [int]$row.Frames -lt 1){throw "Invalid measurement for $key"}
        $over=$v -gt [double]$limit.max
        if($over){++$failed}
        [pscustomobject]@{Run=$row.Run;Phase=$row.Phase;Metric=$metric;Measured=$v;Max=$limit.max;Exceeded=$over}
    }
}
if($failed){throw "$failed performance limit(s) exceeded."}
