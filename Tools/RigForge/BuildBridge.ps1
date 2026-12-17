param([string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$work=Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'Saved\RigForge'
New-Item -ItemType Directory -Path $work -Force | Out-Null
$dev=Get-ChildItem 'C:\Program Files\Microsoft Visual Studio\*\*\VC\Auxiliary\Build\vcvars64.bat' | Select-Object -Last 1
if(!$dev){throw 'Visual Studio x64 C++ tools unavailable'}
$fbx="$EngineRoot\Engine\Source\ThirdParty\FBX\2020.2"
Push-Location $work
try {
  & cmd.exe /d /s /c "call `"$($dev.FullName)`" >nul && cl.exe /nologo /std:c++17 /O2 /EHsc /MD /DFBXSDK_SHARED /I`"$fbx\include`" `"$PSScriptRoot\RigBridge.cpp`" /Fe:RigBridge.exe /link `"$fbx\lib\vs2017\x64\release\libfbxsdk.lib`""
  if($LASTEXITCODE){throw 'Bridge compile failed'}
}finally{Pop-Location}
