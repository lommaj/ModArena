#requires -Version 7.4
# Inspect the actual packaging branch without building or starting a UE process.
[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
$script=Join-Path $PSScriptRoot 'PackageWindows.ps1'
$errors=$null
$tree=[System.Management.Automation.Language.Parser]::ParseFile($script,[ref]$null,[ref]$errors)
if($errors){throw $errors[0]}
$opt=@($tree.ParamBlock.Parameters | Where-Object {$_.Name.VariablePath.UserPath -eq 'RunDevelopmentProbes'})
if($opt.Count -ne 1 -or $opt[0].DefaultValue -or $opt[0].StaticType -ne [switch]){
    throw 'Development diagnostics must be an opt-in switch.'
}
$refs=@($tree.FindAll({param($n) $n -is [Management.Automation.Language.VariableExpressionAst] -and
    $n.VariablePath.UserPath -eq 'RunDevelopmentProbes'},$true))
if($refs.Count -ne 3){throw 'Review changes to the diagnostic switch before running unattended.'}
$launch=@($tree.FindAll({param($n) $n -is [Management.Automation.Language.CommandAst] -and
    $n.CommandElements[0].Extent.Text -match 'PackageVerify\.ps1'},$true))
if($launch.Count -ne 1){throw 'Expected one Development diagnostic entry point.'}
$branch=$launch[0].Parent.Parent
$condition=$branch.Parent
if($condition -isnot [Management.Automation.Language.IfStatementAst] -or
    $condition.Clauses.Count -ne 2 -or $condition.Clauses[0].Item1.Extent.Text -ne '$shipping' -or
    $condition.Clauses[1].Item1.Extent.Text -ne '$RunDevelopmentProbes' -or
    $condition.Clauses[1].Item2 -ne $branch -or $condition -ne $tree.EndBlock.Statements[-1]){
    throw 'Diagnostic launch must be gated for fresh, resumed and refreshed builds.'
}
foreach($conflict in @(@{SkipTests=$true},@{Configuration='Shipping'})){
    try{
        & $script -RunDevelopmentProbes @conflict -EngineRoot "$PSScriptRoot\MissingEngine"
        throw 'Conflicting switches were accepted'
    }catch{
        if($_.Exception.Message -notlike 'Use -RunDevelopmentProbes with Development only*'){throw}
    }
}
'PASS Packaging runs Development diagnostics only by explicit request. Shipping and SkipTests reject the switch.'
