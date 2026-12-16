#requires -Version 7.4
# A separate analysis for short offscreen surveys with an unwrapped UE log counter.
# Keep every sample in the raw CSV and Summary.csv.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Report)
$ErrorActionPreference='Stop'
$folder=(Resolve-Path -LiteralPath $Report).Path
$meta=Get-Content "$folder\Run.json" -Raw | ConvertFrom-Json
function Get-SurveyQuantile($Samples,[string]$Field,[double]$Quantile){
    [double[]]$values=@($Samples|ForEach-Object {[double]$_.$Field})
    [Array]::Sort($values)
    [Math]::Round($values[[Math]::Ceiling($values.Length*$Quantile)-1],3)
}
$summary=Import-Csv "$folder\Summary.csv"
foreach($item in $summary){
    if($item.Phase -ne 'Warm' -or $item.Run -notmatch '^(PumpHouse|Spillway)-'){continue}
    $tag=$item.Run
    $trace=Import-Csv -LiteralPath "$folder\$tag.csv"
    $text=Get-Content "$folder\$tag.log" -Raw
    $end=[regex]::Match($text,'\[\s*(\d+)\]LogTemp: Display: BENCH samples=(\d+)')
    $views=[regex]::Matches($text,'\[\s*(\d+)\]LogTemp: Display: SURVEY (\d+) at ')
    if(!$end.Success -or $trace.Count -ge 1000 -or [int]$end.Groups[1].Value -ne $trace.Count -or
        [int]$end.Groups[2].Value -ne $trace.Count -or $views.Count -ne 3){
        throw "Cannot establish unwrapped zero-based frame IDs for $tag"
    }
    $ids=@(foreach($v in $views){[int]$v.Groups[1].Value})
    if($ids[0] -lt 0 -or $ids[0] -ge $ids[1] -or $ids[1] -ge $ids[2] -or $ids[2] -ge $trace.Count){
        throw "Invalid survey IDs in $tag"
    }
    $samples=@(for($i=0;$i -lt $trace.Count;++$i){
        if($i -notin $ids -and [double]$trace[$i].seconds -gt $meta.warmupSeconds){$trace[$i]}
    })
    if($samples.Count -lt 100 -or $samples.Count -ne [int]$item.Frames-3){throw "Check warm interval in $tag"}
    [pscustomobject]@{
        Run=$tag; Frames=$samples.Count; CaptureIds=$ids -join ','
        CaptureMs=($ids|ForEach-Object {$trace[$_].frame_ms}) -join ','
        RawP99=$item.P99
        P50=Get-SurveyQuantile $samples frame_ms .50
        P95=Get-SurveyQuantile $samples frame_ms .95
        P99=Get-SurveyQuantile $samples frame_ms .99
        GPU50=Get-SurveyQuantile $samples gpu_ms .50
        GPU95=Get-SurveyQuantile $samples gpu_ms .95
    }
}
