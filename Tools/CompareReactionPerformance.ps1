#requires -Version 7.4
# Compare one or more OFF/ON pairs from TestReactionNet.ps1 -Render. Each
# row is normalized by its measured duration before medians are calculated.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string[]]$Off,
    [Parameter(Mandatory)][string[]]$On
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
if(!$On.Count -or $Off.Count -ne $On.Count){throw 'Expected equally sized sets of runs.'}
$metrics='P95','P99','Tick95','Tick99','InBytesPerSec','OutBytesPerSec','InPacketsPerSec','OutPacketsPerSec'
$build=$null
$seen=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$samples=@{}
$expected='Dedicated/Dedicated','Dedicated/First','Dedicated/Guest','Dedicated/Observer','Listen/Listen','Listen/Guest','Listen/Observer'
foreach($enabled in 0,1){
    foreach($folder in @(@($Off),@($On))[$enabled]){
        $root=(Resolve-Path -LiteralPath $folder).Path
        if(!$seen.Add($root)){throw "Duplicate run $root"}
        $sha=(Get-Content "$root/module.txt" -Raw).Trim()
        if($sha -notmatch '^[0-9a-f]{64}$' -or ($build -and $sha -ne $build)){throw 'Mixed or missing builds.'}
        $build=$sha
        $rows=Import-Csv "$root/summary.csv"
        if(Compare-Object $expected @($rows|ForEach-Object {"$($_.Host)/$($_.Role)"})){throw "Wrong set of roles in $root"}
        foreach($r in $rows){
            $role="$($r.Host)/$($r.Role)"
            $render=$r.Role -ne 'Dedicated'
            if([int]$r.Enabled -ne $enabled -or $r.Render -ne [string]$render -or [int]$r.Frames -lt 80 -or
               !([double]$r.Seconds -gt 0) -or [double]$r.P99 -lt [double]$r.P95 -or [double]$r.Tick99 -lt [double]$r.Tick95){
                throw "Invalid $role settings, frames or times in $root"
            }
            foreach($metric in $metrics){
                $rate=$metric.EndsWith('PerSec')
                $column=$metric.Replace('PerSec','')
                $value=[double]$r.$column
                if($rate){$value/=[double]$r.Seconds}
                if(![double]::IsFinite($value) -or $value -le 0){throw "Invalid $role $metric in $root"}
                $key="$role/$metric/$enabled"
                if(!$samples.ContainsKey($key)){$samples[$key]=@()}
                $samples[$key]+=$value
            }
        }
    }
}
function Get-ReactionMedian($Values){
    $sorted=@($Values|Sort-Object)
    $middle=[int][Math]::Floor($sorted.Count/2)
    if($sorted.Count%2){return $sorted[$middle]}
    ($sorted[$middle-1]+$sorted[$middle])/2.
}
foreach($role in $expected){
    foreach($metric in $metrics){
        $before=Get-ReactionMedian $samples["$role/$metric/0"]
        $after=Get-ReactionMedian $samples["$role/$metric/1"]
        [pscustomobject]@{Role=$role;Metric=$metric;Pairs=$On.Count;Off=[Math]::Round($before,4)
            On=[Math]::Round($after,4);ChangePercent=[Math]::Round(100*($after/$before-1),2)}
    }
}
