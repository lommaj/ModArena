#requires -Version 7.4
# Check new job locations without creating a package or launching Unreal.
[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
foreach($name in 'PackageWindows','CookServerContent','TestCreatorRuntime'){
    $path=Join-Path $PSScriptRoot "$name.ps1"
    $errors=$null
    $tree=[Management.Automation.Language.Parser]::ParseFile($path,[ref]$null,[ref]$errors)
    if($errors){throw $errors[0]}
    $root=@($tree.ParamBlock.Parameters|Where-Object {$_.Name.VariablePath.UserPath -eq 'OutputRoot'})
    if($root.Count -ne 1 -or $root[0].DefaultValue.SafeGetValue() -cne 'C:\MA-Work\ArenaPackages'){
        throw "$name should default to the ModArena package directory on C"
    }
    $usage=@($tree.EndBlock.FindAll({param($node)
        $node -is [Management.Automation.Language.VariableExpressionAst] -and
        $node.VariablePath.UserPath -eq 'OutputRoot'
    },$true))
    if(!$usage.Count -or $tree.Extent.Text.Contains('$HOME\ArenaPackages')){
        throw "$name must use the configured output directory"
    }
    "PASS $name accepts -OutputRoot and defaults to C:\MA-Work\ArenaPackages"
}
