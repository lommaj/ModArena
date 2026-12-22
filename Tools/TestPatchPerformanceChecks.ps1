#requires -Version 7.4
# Synthetic median fixtures exercise the patch threshold and comparability guards.
$ErrorActionPreference='Stop'
$root=New-Item -ItemType Directory -Path "$PSScriptRoot\..\Saved\BudgetChecks\$([guid]::NewGuid())"
$meta=@{
    packageRoot='fixture';resolution='1440x810';screenPercentage=100;measureRaster=$true
    benchmarkQueue=$false;courseCapture=$false;finishCurrentFrame=$false;warmupSeconds=1.5
    seed=7919;gpu='fixture';cpu='fixture';os='fixture'
}
$rows=foreach($phase in 'Warm','Cold'){
    foreach($i in 1..3){
        [pscustomobject]@{Run="PumpHouse-Quality-$i";Phase=$phase;Frames=30;P95=10;P99=20
            Game95=10;Render95=10;GPU95=10;ResidentMiB=500;RequiredMiB=100}
    }
}
foreach($name in 'Before','After'){
    $null=New-Item -ItemType Directory -Path "$root\$name"
    $meta | ConvertTo-Json | Set-Content "$root\$name\Run.json"
}
$rows | Export-Csv "$root\Before\Summary.csv"
function Test-Comparison([string]$Expected=''){
    $rows | Export-Csv "$root\After\Summary.csv"
    try{
        $result=@(& "$PSScriptRoot\ComparePatchPerformance.ps1" -Baseline "$root\Before" -Candidate "$root\After")
    }catch{
        if(!$Expected -or $_.Exception.Message -notmatch $Expected){throw}
        return
    }
    $flags=@($result | Where-Object Investigate)
    if($Expected -or $result.Count -ne 14 -or $flags.Count -ne 1 -or $flags[0].Metric -ne 'GPU95' -or
       $flags[0].Route -ne 'PumpHouse-Quality-Warm' -or $flags[0].ChangePercent -ne 11){
        throw "Unexpected patch comparison $Expected"
    }
}
$rows[0].P95=100 # one spike
$rows[0].P99=$rows[1].P99=22 # exactly ten percent
$rows[0].GPU95=$rows[2].GPU95=11.1
Test-Comparison
$meta.seed++
$meta | ConvertTo-Json | Set-Content "$root\After\Run.json"
Test-Comparison 'Mismatched seed'
Copy-Item "$root\Before\Run.json" "$root\After\Run.json" -Force
$rows[3].Game95=0
Test-Comparison 'Invalid Game95'
$rows[3].Game95=10
$rows+=$rows[0]
Test-Comparison 'Duplicate'
$rows=$rows[0..4]
Test-Comparison 'Expected three passes'
$rows=$rows[0..2]
Test-Comparison 'Missing phase'
'PASS patch median, threshold, mismatched settings, invalid metrics, duplicate and incomplete runs.'
