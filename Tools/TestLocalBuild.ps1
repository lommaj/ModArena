#requires -Version 7.4
[CmdletBinding()]
param([string[]]$BuildLog,[string]$PriorLog)
$ErrorActionPreference='Stop'
$expected=@{
    'PackageWindows'=2
    'BuildSourceServer'=1
    'CookServerContent'=1
    'TestCreatorRuntime'=1
    'LinuxServer'=2
}
$total=0
foreach($file in $expected.Keys){
    $path=Join-Path $PSScriptRoot "$file.ps1"
    $tokens=$parseErrors=$null
    $root=[Management.Automation.Language.Parser]::ParseFile($path,[ref]$tokens,[ref]$parseErrors)
    if($parseErrors){throw $parseErrors[0]}
    $calls=$root.FindAll({param($a)
        $a -is [Management.Automation.Language.CommandAst] -and
        $a.CommandElements[0].Extent.Text -match '^(\$build|\$uat|".*\\Build\.bat")$'
    },$true)
    if($calls.Count -ne $expected[$file]){throw "Recheck compile commands in $path"}
    foreach($call in $calls){
        $argsText=@($call.CommandElements|ForEach-Object {$_.Extent.Text.Trim('"')})
        $inner=$argsText[0] -eq '$uat'
        $disabled=if($inner){
            $ubt=@($argsText -match '^-ubtargs=')
            $ubt.Count -eq 1 -and (($ubt[0].Substring(9) -split '\s+') -contains '-UBADisableRemote')
        }else{$argsText -contains '-UBADisableRemote'}
        if(!$disabled){throw "$file lacks -UBADisableRemote at line $($call.Extent.StartLineNumber)"}
        ++$total
    }
}
"PASS $total local compiler entry points including nested UBT arguments"
$listener='(?im)\bUbaServer\s*-\s*Listening on\b'
if($PriorLog -and (Get-Content -LiteralPath $PriorLog -Raw) -notmatch $listener){
    throw "Prior log did not contain a UBA listener"
}
foreach($path in $BuildLog){
    $log=Get-Content -LiteralPath $path -Raw
    if(!$log -or $log -match $listener -or
       $log -notmatch 'Using Unreal Build Accelerator local executor' -or
       $log -notmatch '(?m)^\[\d+/\d+\] Compile\b(?![^\r\n]*\[NoUba\])' -or
       $log -notmatch 'Result: Succeeded'){throw "Expected an accelerated compile without a UBA listener in $path"}
    "PASS local UBA compile $path"
}
