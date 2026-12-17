#requires -Version 7.4
# Offline, opt-in sibling. The base Rook mesh and all UE packages are left intact.
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9",[string]$Blender)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$base=Join-Path $root 'Saved\HumanForge'
$work=Join-Path $base 'Sleeves'
foreach($item in 'Rook.mesh','Pose.txt','Reference.fbx','RookBridge.exe'){
    if(!(Test-Path -LiteralPath "$base\$item")){throw "Run HumanForge Build.ps1 first. Missing $item"}
}
New-Item -ItemType Directory -Force $work | Out-Null
if(!$Blender){$Blender=(Get-Command blender.exe,blender-launcher.exe -ErrorAction SilentlyContinue | Select-Object -First 1).Source}
if(!$Blender){throw 'Supply the Blender executable via -Blender.'}
$script=Join-Path $PSScriptRoot 'StageSleeves.py'
$log=Join-Path $work 'Build.log'
$arguments=@('--background','--factory-startup','--disable-autoexec','--python-exit-code','7','--python',('"' + $script + '"'))
$started=Get-Date
$p=Start-Process -FilePath $Blender -ArgumentList $arguments -WindowStyle Hidden -Wait -PassThru
if($p.ExitCode -ne 0 -or !(Test-Path $log) -or (Get-Item $log).LastWriteTime -lt $started -or !(Select-String -LiteralPath $log -Quiet -Pattern '^ROOK sleeves vertices=')){
    if(Test-Path $log){Get-Content -LiteralPath $log -Tail 14}
    throw "Generation failed. Check $log"
}
Get-Content -LiteralPath $log
Copy-Item -LiteralPath "$base\Reference.fbx" -Destination "$work\Reference.fbx" -Force
$fbx="$EngineRoot\Engine\Binaries\ThirdParty\FBX\2020.2\Win64"
$bridge=Start-Process -FilePath "$base\RookBridge.exe" -WorkingDirectory $work -ArgumentList 'build' -WindowStyle Hidden -Wait -PassThru -Environment @{PATH="$fbx;$env:PATH"} -RedirectStandardOutput "$work\Bridge.log" -RedirectStandardError "$work\Bridge.err"
if($bridge.ExitCode -or !(Test-Path -LiteralPath "$work\SK_Rook.fbx") -or (Get-Item "$work\SK_Rook.fbx").LastWriteTime -lt $started){throw "Export failed. Check $work\Bridge.err"}
Copy-Item -LiteralPath "$work\SK_Rook.fbx" -Destination "$work\SK_RookSleeves.fbx" -Force
(Get-FileHash -LiteralPath "$work\SK_RookSleeves.fbx").Hash | Set-Content "$work\SK_RookSleeves.sha256"
Get-Content -LiteralPath "$work\Bridge.log"
