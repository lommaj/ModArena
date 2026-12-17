#requires -Version 7.4
# Exercise review, staging and export using only the bundled Switchback example.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Work,
    [Parameter(Mandatory)][string]$Inbox,
    [string]$Python="$HOME\Epic Games\UE_5.9\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
)
$ErrorActionPreference='Stop'
$pin='0895b6bf2d9e5ea315d5cccf60276d556c231938f4663a6cb9378b82bae0a73c'
$sample="$PSScriptRoot\example"
$target=@('--game','1.0.7','--runtime','5.9.0')
$objects=@('--objects',"$sample\objects")
$approved=@('--digest',$pin)
$folder=(New-Item -ItemType Directory -Path $Work).FullName
$store="$folder\Offline"
$lock="$folder\review.json"
$tool="$PSScriptRoot\plan_store.py"
$review=& $Python -I -B "$PSScriptRoot\content_plan.py" review "$sample\catalog.json" @objects @target
if($LASTEXITCODE -or ($review|ConvertFrom-Json).digest -cne $pin){throw 'Expected reviewed Switchback example'}
$review|Out-File -FilePath $lock -NoClobber -Encoding utf8
& $Python -I -B $tool $store init
if($LASTEXITCODE){throw 'Store initialization failed'}
& $Python -I -B $tool $store stage $lock @objects @target @approved
if($LASTEXITCODE){throw 'Staging failed'}
& $Python -I -B $tool $store select --expect none @target @approved
if($LASTEXITCODE){throw 'Selection failed'}
& $Python -I -B "$PSScriptRoot\export_recipe.py" $store --inbox $Inbox @target @approved
if($LASTEXITCODE){throw 'Export failed'}
