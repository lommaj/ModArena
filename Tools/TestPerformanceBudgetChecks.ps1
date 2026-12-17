#requires -Version 7.4
# Synthetic values exercise the comparator. These are not game targets.
$ErrorActionPreference='Stop'
$dir=New-Item -ItemType Directory -Path "$PSScriptRoot\..\Saved\BudgetChecks\$([guid]::NewGuid())"
$settings=[ordered]@{
    resolution='1920x1080';screenPercentage=100;measureRaster=$true;benchmarkQueue=$true
    finishCurrentFrame=$false;courseCapture=$false;warmupSeconds=1.5;seed=7919
}
$meta=[ordered]@{}+$settings
$meta.packageRoot='fixture'
$meta|ConvertTo-Json|Set-Content "$dir\Run.json"
'Run,Phase,Frames,P95,P99,GPU95',
'PumpHouse-Quality-1,Cold,100,22,40,17',
'PumpHouse-Quality-1,Warm,500,10,14,8',
'PumpHouse-Quality-2,Warm,510,11,15,9'|Set-Content "$dir\Summary.csv"
foreach($id in 1,2){'Metadata set : gpu="fixture GPU"'|Set-Content "$dir\PumpHouse-Quality-$id.log"}
$rule=@{scene='PumpHouse';preset='Quality';phase='Warm';metric='P95';max=11}
$settings.build='Package'
$settings.gpu='fixture GPU'
$settings.limits=@($rule)
function Confirm-BudgetResult([string]$Expected=''){
    $settings|ConvertTo-Json -Depth 4|Set-Content "$dir\Budget.json"
    try{
        $result=@(& "$PSScriptRoot\TestPerformanceBudget.ps1" -Report $dir -Budget "$dir\Budget.json")
    }catch{
        if(!$Expected -or $_.Exception.Message -notmatch $Expected){throw}
        return
    }
    if($Expected -or $result.Count -ne 2 -or $result.Exceeded -contains $true){throw "Unexpected comparison result $Expected"}
}
Confirm-BudgetResult
$rule.max=10
Confirm-BudgetResult '^1 performance'
$rule.max=11
$rule.phase='Cold'
Confirm-BudgetResult '^1 performance'
$rule.phase='Warm'
$rule.metric='P90'
Confirm-BudgetResult 'Invalid limit'
$rule.metric='P95'
$rule.scene='Spillway'
Confirm-BudgetResult 'Missing Spillway'
$rule.scene='PumpHouse'
$settings.limits=@($rule,$rule)
Confirm-BudgetResult 'Duplicate'
$settings.limits=@($rule)
$settings.gpu='Other'
Confirm-BudgetResult 'adapter mismatch'
$settings.gpu='fixture GPU'
$settings.build='Editor'
Confirm-BudgetResult 'executable type'
$settings.build='Package'
$settings.screenPercentage=50
Confirm-BudgetResult 'settings mismatch'
Write-Output 'PASS 9 synthetic budget checks'
