#requires -Version 7.4
# No installation step. Each invocation writes a fresh isolated project.
# .\Tools\HandForge\StageRosterGrip.ps1 -Only Q3_Ranger
# Omit -Only to validate and reload all sixteen hands.
[CmdletBinding()]
param(
    [string]$InputFolder='C:\MA-Work\Grip104Build',
    [ValidateSet('Q3_Ranger','Q3_Visor','UT_Commando','UT_Xan','CS_CT','CS_T','Q3F_Trooper','Variant_Cryo')]
    [string]$Only,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9"
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'

function Assert-GripLocal([string]$Path){
    for($p=[IO.Path]::GetFullPath($Path);$p;$p=[IO.Path]::GetDirectoryName($p)){
        try{$flags=[IO.File]::GetAttributes($p)}
        catch [IO.FileNotFoundException],[IO.DirectoryNotFoundException]{continue}
        if($flags -band [IO.FileAttributes]::ReparsePoint){throw "No linked staging paths: $p"}
    }
}
function Get-GripHash([string]$Path){
    Assert-GripLocal $Path
    if(!(Get-Item -LiteralPath $Path).Length){throw "Empty $Path"}
    (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
}

$names='Q3_Ranger','Q3_Visor','UT_Commando','UT_Xan','CS_CT','CS_T','Q3F_Trooper','Variant_Cryo'
if($Only){$names=@($names | Where-Object {$_ -eq $Only})}
$game=[IO.Path]::GetFullPath("$PSScriptRoot/../..")
$live="$game/Content"
$inputRoot=(Get-Item -LiteralPath $InputFolder).FullName
$stage='C:\MA-Work\Grip104Stage'
$ready="$stage\Ready-$([guid]::NewGuid().ToString('N'))"
$editor="$EngineRoot/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
$script="$PSScriptRoot/StageRosterGrip.py"
Assert-GripLocal $ready
Assert-GripLocal $inputRoot
if(!(Test-Path -LiteralPath $editor -PathType Leaf)){throw "Missing $editor"}
$manifest=Get-Content -LiteralPath "$inputRoot/grips.json" -Raw | ConvertFrom-Json -AsHashtable
$inputs=[ordered]@{'grips.json'=Get-GripHash "$inputRoot/grips.json"}
$labels=@(foreach($name in $names){foreach($side in 'R','L'){"SK_$($name)_$side"}})
if(!$Only -and $manifest.Count -ne $labels.Count){throw 'The full manifest must list exactly sixteen hands'}
foreach($label in $labels){
    $row=$manifest[$label]
    $hash=Get-GripHash "$inputRoot/$label.fbx"
    if(!$row -or $row.passed -isnot [bool] -or !$row.passed -or $hash -ne $row.sha256 -or
       $row.triangles -le 0 -or $row.bounds.Count -ne 2 -or $row.bounds[0].Count -ne 3 -or $row.bounds[1].Count -ne 3){
        throw "Invalid or unverified grips.json row for $label"
    }
    $inputs["$label.fbx"]=$hash
}
$deps=@(
    foreach($side in 'R','L'){"Rigs/Grip/SK_Glove_$side.uasset";"Rigs/Grip/SK_Glove_$($side)_Skeleton.uasset"}
    foreach($slot in 'Binding','Ceramic','Leather','Rubber','Signal','Titanium','Woven'){"Rigs/Grip/M_Grip_$slot.uasset"}
    foreach($name in $names){
        "Rigs/Roster/M_SK_$name.uasset"
        foreach($map in 'BaseColor','Cavity','Normal','Metallic','Roughness'){"Rigs/Roster/T_SK_$($name)_$map.uasset"}
    }
)
$packages=@(foreach($label in $labels){
    "Rigs/Grip/Roster158/$label.uasset"
    "Rigs/Grip/Roster158/$($label)_Skeleton.uasset"
})

$null=New-Item -ItemType Directory -Path $ready
$null=[IO.Directory]::CreateDirectory("$ready/Inputs")
$null=[IO.Directory]::CreateDirectory("$ready/Temp")
$project="$ready/RosterGrip.uproject"
$plugins='PythonScriptPlugin','EditorScriptingUtilities','GeometryScripting','SkeletalMeshModelingTools'
@{FileVersion=3;EngineAssociation='5.9';Plugins=@($plugins|ForEach-Object{@{Name=$_;Enabled=$true}})} |
    ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $project -Encoding utf8
$source=[ordered]@{
    stage=$ready
    labels=$labels
    inputs=$inputs
    dependencies=[ordered]@{}
    python=Get-GripHash $script
    wrapper=Get-GripHash $PSCommandPath
    project=Get-GripHash $project
}
foreach($file in $inputs.Keys){
    [IO.File]::Copy("$inputRoot/$file","$ready/Inputs/$file",$false)
}
foreach($dep in $deps){
    $source.dependencies[$dep]=Get-GripHash "$live/$dep"
    $to="$ready/Content/$dep"
    $null=[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($to))
    [IO.File]::Copy("$live/$dep",$to,$false)
}
$source | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath "$ready/Source.json" -Encoding utf8
$receipt=[ordered]@{project=$project;source=Get-GripHash "$ready/Source.json";packages=[ordered]@{}}
foreach($pass in 'Build','Verify'){
    Write-Host "$pass roster gloves in $ready"
    $argv=@($project,'-run=pythonscript',"-script=`"$script`"",'-nullrhi','-NoSplash','-NoLiveCoding','-unattended',
        '-nop4','-NoMessaging','-NoSteam','-nosound','-DisablePlugins=ModelContextProtocol',
        '-ExecCmds="Interchange.FeatureFlags.Import.FBX 0"',"-AbsLog=$ready/$pass.log")
    $proc=Start-Process -FilePath $editor -WorkingDirectory $ready -ArgumentList $argv -WindowStyle Hidden -Wait -PassThru `
        -Environment @{MA_ROSTER_GRIP=$pass;UE_SKIP_UBT_SDK_SETUP='1';TEMP="$ready/Temp";TMP="$ready/Temp"} `
        -RedirectStandardOutput "$ready/$pass.out" -RedirectStandardError "$ready/$pass.err"
    $log="$ready/$pass.log"
    if($proc.ExitCode -or !(Select-String -LiteralPath $log -Quiet -SimpleMatch "ROSTER GRIP OK $pass") -or
       (Select-String -LiteralPath $log -Quiet -Pattern 'LogPython: Error:|Fatal error|Ensure condition failed|FBXImport: (Error|Warning):')){
        throw "Stage $pass failed. Inspect $log"
    }
    if((Get-GripHash "$ready/Source.json") -cne $receipt.source -or (Get-GripHash $script) -cne $source.python -or
        (Get-GripHash $project) -cne $source.project -or (Get-GripHash $PSCommandPath) -cne $source.wrapper){
        throw 'Stage or import scripts changed during verification'
    }
    foreach($file in $inputs.Keys){
        if((Get-GripHash "$inputRoot/$file") -cne $inputs[$file] -or (Get-GripHash "$ready/Inputs/$file") -cne $inputs[$file]){
            throw "Input changed: $file"
        }
    }
    foreach($dep in $deps){
        if((Get-GripHash "$live/$dep") -cne $source.dependencies[$dep] -or
           (Get-GripHash "$ready/Content/$dep") -cne $source.dependencies[$dep]){throw "Changed dependency $dep"}
    }
    $actual=@(Get-ChildItem -LiteralPath "$ready/Content" -File -Recurse -Force | ForEach-Object{
        [IO.Path]::GetRelativePath("$ready/Content",$_.FullName).Replace('\','/')
    })
    if(Compare-Object -ReferenceObject ($deps+$packages) -DifferenceObject $actual -CaseSensitive){
        throw "Unexpected package set after $pass"
    }
    foreach($rel in $packages){
        $hash=Get-GripHash "$ready/Content/$rel"
        if($pass -eq 'Build'){$receipt.packages[$rel]=$hash}
        elseif($receipt.packages[$rel] -cne $hash){throw "Package changed on reload: $rel"}
    }
    $hash=Get-GripHash "$ready/$pass.json"
    if($pass -eq 'Build'){$receipt.report=$hash}
    elseif($receipt.report -cne $hash){throw 'Reloaded geometry differs from build'}
}
$receipt|ConvertTo-Json -Depth 4|Set-Content -LiteralPath "$ready/Receipt.json" -Encoding utf8
Write-Output "Verified $($labels.Count) roster gloves and independent skeletons. Staged only: $ready"
