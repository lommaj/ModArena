param([string]$EngineRoot="$HOME\Epic Games\UE_5.9",[switch]$Fetch)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$work=Join-Path $root "Saved\HumanForge"
New-Item -ItemType Directory -Force -Path $work | Out-Null
$rig=Join-Path $root "Saved\RigForge"
$engine=Join-Path $EngineRoot 'Engine'
$fbx="$engine\Source\ThirdParty\FBX\2020.2"
$dev=Get-ChildItem 'C:\Program Files\Microsoft Visual Studio\*\*\VC\Auxiliary\Build\vcvars64.bat' | Select-Object -Last 1
if(!$dev){throw 'Visual Studio x64 C++ tools unavailable'}
$oldpath=$env:Path
Push-Location $work
try {
    if($Fetch){
        $mh="https://raw.githubusercontent.com/makehumancommunity/makehuman/master/makehuman/data"
        curl.exe -fsSL "$mh/3dobjs/base.obj" -o base.obj
        curl.exe -fsSL "$mh/targets/macrodetails/caucasian-male-young.target" -o young.target
        curl.exe -fsSL 'https://files.makehumancommunity.org/asset_packs/makehuman_system_assets/makehuman_system_assets_cc0.zip' -o system.zip
    }
    foreach($f in ('Pose.txt','Reference.fbx')){ Copy-Item -LiteralPath "$rig\$f" -Destination $work }
    # Retain the existing FBX SDK bind/normal path. Extend it with smooth weights in this work directory only.
    $bridge=Get-Content -LiteralPath "$root\Tools\RigForge\RigBridge.cpp" -Raw
    $bridge=$bridge.Replace("Courier","Rook").Replace('clusters.at(name)->AddControlPointIndex(i,1.);',@'
        int count=0;
        in>>count;
        require(count>0 && count<=8,"Influence count");
        double sum=0;
        for(int j=0;j<count;++j){
            double weight;
            in>>name>>weight;
            require(in.good() && clusters.count(name) && weight>0,"Bad bone weight");
            clusters.at(name)->AddControlPointIndex(i,weight);
            sum+=weight;
        }
        require(sum>.9999 && sum<1.0001,"Weights not normalized");
'@)
    $bridge | Set-Content -LiteralPath RookBridge.cpp -Encoding UTF8
    if(!(Test-Path -LiteralPath RookBridge.exe)){
        & cmd.exe /d /s /c "call `"$($dev.FullName)`" >nul && cl.exe /nologo /std:c++17 /O2 /EHsc /MD /DFBXSDK_SHARED /I`"$fbx\include`" RookBridge.cpp /Fe:RookBridge.exe /link `"$fbx\lib\vs2017\x64\release\libfbxsdk.lib`""
        if($LASTEXITCODE){throw 'FBX bridge compilation failed'}
    }
    $env:Path="$engine\Binaries\ThirdParty\FBX\2020.2\Win64;$oldpath"
    & "$engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe" "$PSScriptRoot\Rook.py"
    if($LASTEXITCODE){throw 'Rook fit failed'}
    & .\RookBridge.exe build
    if($LASTEXITCODE){throw 'Rook export failed'}
} finally {
    $env:Path=$oldpath
    Pop-Location
}
