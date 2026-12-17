#requires -Version 7.4
# Exercise a clean authoring folder, including host preflight. Offline only.
[CmdletBinding()]
param()
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$tool=Join-Path $PSScriptRoot 'New-ModProfile.ps1'
$mods=Join-Path $PSScriptRoot '..\Mods'
$fixture=Join-Path $mods 'Fixtures'
$temp=[IO.Directory]::CreateTempSubdirectory('ModArena-Recipe-').FullName
$inputPath=Join-Path $temp 'Drift.profile.json'
$hostPath=Join-Path $temp 'local-host.json'
$expected='e4ad4a6a14fae7eef7f7aa248d407af7'

function Assert-RecipeFailure([string]$Text,[string]$Reason) {
    $Text | Set-Content -LiteralPath $inputPath
    $failure=& $tool -Recipe $inputPath -OutputDirectory $temp -Json | ConvertFrom-Json
    if($LASTEXITCODE -ne 1 -or $failure.ok -or !$failure.error.Contains($Reason)){
        throw "Expected a JSON error containing '$Reason'. Got $($failure | ConvertTo-Json -Compress)"
    }
}
try {
    $sample=& $tool -Id Drift -Author ModArena -Rights 'Original numeric settings for local testing.'
    $baseline=Get-Content -LiteralPath "$fixture\Drift.profile.json" -Raw
    if($sample.Trim() -cne $baseline.Trim()){throw 'Template differs from the published Drift recipe.'}
    $sample | Set-Content -LiteralPath $inputPath
    $preview=& $tool -Recipe $inputPath -Json | ConvertFrom-Json
    if(!$preview.ok -or $preview.rulesHash -cne $expected -or $preview.files.Count -ne 0){
        throw 'Dry run failed to reproduce the expected profile.'
    }
    $bad=@(
        @($sample.Replace('"api": 1','"api": 9'),'/api'),
        @($sample.Replace('Drift','../Other'),'/id'),
        @($sample.Replace('Drift','NUL'),'portable file name'),
        @($sample.Replace('1.0.0','01.0.0'),'three-part version'),
        @($sample.Replace('970','2400'),'/rules/Speed requires'),
        @($sample.Replace('Speed','Spped'),'/rules/Spped is unknown'),
        @($sample.Replace('970','"fast"'),'/rules/Speed'),
        @($sample.Replace('Speed','speed'),'/rules/speed is unknown'),
        @($sample.Replace('970','9.7e2'),'plain unsigned decimal'),
        @($sample.Replace('970','970,"speed":970'),'Duplicate JSON field'),
        @($sample.Replace('"Goal": 15','"Goal": 1.5'),'/rules/Goal'),
        @($sample.Replace('Foundry','Absent'),'Missing required manifest'),
        @($sample.Replace('Foundry','Drift'),'Dependency cycle'),
        @($sample.Replace('1.0.0','2.0.0'),'Wrong version'),
        @($sample.Replace('"rules":','"script":"ignored","rules":'),'/script'),
        @('{','Invalid JSON')
    )
    foreach($case in $bad){Assert-RecipeFailure $case[0] $case[1]}
    if(@(Get-ChildItem -LiteralPath $temp -File).Count -ne 1){throw 'Dry runs or rejected recipes created extra files.'}
    $sample | Set-Content -LiteralPath $inputPath
    $result=& $tool -Recipe $inputPath -OutputDirectory $temp
    if($result.files.Count -ne 2 -or $result.order -cne 'foundry@1.0.0 -> drift@1.0.0'){throw 'Unexpected generated files or load order.'}
    Assert-RecipeFailure ($sample.Replace('970','1100')) 'already exists'
    foreach($output in 'Drift.mod.json','Drift.ini'){
        $hash=(Get-FileHash -LiteralPath "$temp\$output").Hash
        if($hash -cne (Get-FileHash -LiteralPath "$fixture\$output").Hash){throw "Regenerated $output differs from the fixture."}
    }
    foreach($source in 'Foundry.mod.json','Foundry.ini'){
        Copy-Item -LiteralPath "$mods\$source" -Destination $temp
    }
    @{
        api=1;port=17777;maxPlayers=4
        required=@{Foundry='1.0.0';Drift='1.0.0'}
        rotation=@(@{arena='PumpHouse';profile='Drift'})
    } | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $hostPath
    $hostCheck=& (Join-Path $PSScriptRoot 'TestModsHost.ps1') -Config $hostPath -ModsRoot $temp
    if($hostCheck.RulesHash -cne $expected -or $hostCheck.Profiles -cne $result.order){throw 'Export disagrees with host preflight.'}
    Write-Output "API 1 authoring passed. Drift matched both fixture files and host digest $expected. Rejected $($bad.Count) invalid inputs and one overwrite."
} finally {
    foreach($file in 'Drift.profile.json','Drift.ini','Drift.mod.json','Foundry.ini','Foundry.mod.json','local-host.json'){
        $path=Join-Path $temp $file
        if(Test-Path -LiteralPath $path){Remove-Item -LiteralPath $path}
    }
    [IO.Directory]::Delete($temp)
}
