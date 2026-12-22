#requires -Version 7.4
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$JobRoot,
    [ValidateRange(30,600)][int]$TimeoutSeconds=120,
    [ValidateSet('Lab','PumpHouse-Foundry','PumpHouse-Orbit','Spillway-Foundry','Spillway-Orbit','Foundry-Foundry','Foundry-Orbit','Surge')]
    [string[]]$Case,
    [switch]$Render
)
$ErrorActionPreference='Stop'
$job=(Resolve-Path -LiteralPath $JobRoot).Path
$binary=Get-ChildItem -LiteralPath "$job\Archive" -Recurse -File -Filter ModArena.exe |
    Where-Object {$_.Directory.Name -eq 'Win64'} | Select-Object -First 1
if(!$binary){throw "Game executable missing in $job\Archive"}
$gameRoot=$binary.Directory.Parent.Parent.FullName
$report=(New-Item -ItemType Directory -Path "$job\Verify-$(Get-Date -Format 'yyyyMMdd-HHmmss')-$PID").FullName
Write-Output "Testing $($binary.FullName). Logs in $report"
foreach($name in 'Foundry','Orbit','Surge'){
    foreach($ext in '.mod.json','.ini'){
        $source=(Get-FileHash -LiteralPath "$job\Project\Mods\$name$ext").Hash
        $copy=(Get-FileHash -LiteralPath "$gameRoot\Mods\$name$ext").Hash
        if($source -ne $copy){throw "Changed packaged profile file $name$ext"}
    }
}

function Test-PackagedMode {
    param([string]$Label,[string]$Mode,[string]$TestFlag,[string[]]$Expected)
    if($Case -and $Label -notin $Case){return}
    $log=Join-Path $report "$Label.log"
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$binary.FullName
    $start.WorkingDirectory=$binary.DirectoryName
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    $start.WindowStyle='Hidden'
    $options=@("/Engine/Maps/Entry?game=/Script/ModArena.$Mode",$TestFlag,'-nosound','-unattended','-NoSplash','-nop4','-NoSteam','-NoMessaging','-MULTIHOME=127.0.0.1',"-AbsLog=$log","-UserDir=$report\$Label")
    if($Render){
        $options+=@('-RenderOffscreen','-windowed','-ResX=1440','-ResY=810')
        if($TestFlag -eq '-ArenaTest'){
            # Frame captures stall wall time. Run arena checks on a fixed simulation clock.
            $options+=@('-ArenaShots','-UseFixedTimeStep','-FPS=120')
            $Expected+='nanite enabled=1 valid=1'
        }
    } else {
        $options+='-nullrhi'
    }
    foreach($option in $options){$start.ArgumentList.Add($option)}
    $proc=[Diagnostics.Process]::Start($start)
    try {
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit($TimeoutSeconds*1000)){
            $proc.Kill()
            throw "Timeout. See $log"
        }
        if($proc.ExitCode -ne 0){throw "Exit $($proc.ExitCode). See $log"}
    } finally {$proc.Dispose()}
    $content=Get-Content -LiteralPath $log -Raw
    foreach($required in $Expected){
        if($content -notlike "*$required*"){throw "Missing $required in $log"}
    }
    if($content -match 'Fatal error|Ensure condition failed|Error: (LAB|ARENA|SURGE|MOD)|MOD rejected|MAPFALLBACK|Failed to load package|Couldn.t find file for package|Failed to find object.*(/Game/|/Engine/BasicShapes|/Engine/EngineSky)'){
        throw "Runtime failure in $log"
    }
    if($TestFlag -eq '-ArenaTest' -and $content -match 'Error: COURSE|MAPCHECK \w+ total=\d+ failed=[1-9]'){
        throw "Check route clearance in $log"
    }
    if($Render -and $TestFlag -eq '-ArenaTest'){
        $frames=@(0,2,6)
        if($content -match 'ARENA fall recovery passed'){$frames+=17}
        if($content -match 'ARENA overlapping feedback passed'){$frames+=18}
        foreach($frame in $frames){
            $shot="$report\$Label\Saved\Arena$frame.png"
            $header=Get-Content -LiteralPath $shot -AsByteStream -TotalCount 24
            # PNG signature, IHDR and the requested 1440 x 810 dimensions.
            if([Convert]::ToHexString([byte[]]$header) -ne '89504E470D0A1A0A0000000D49484452000005A00000032A'){
                throw "Unexpected image format or dimensions in $shot"
            }
        }
    }
    "PASS $Label" | Tee-Object -FilePath "$report\Results.txt" -Append
}
$labChecks=@('LAB ready SKM_Manny_Simple','LAB ready SKM_Quinn_Simple','physics=PA_Mannequin idle=MM_Idle','LAB test complete')
if(Test-Path -LiteralPath "$job\Project\Content\Rigs\Courier\SK_Courier.uasset"){
    $mesh=if(Test-Path -LiteralPath "$job\Project\Content\Rigs\Courier\SK_Courier_Distance.uasset"){'SK_Courier_Distance'}else{'SK_Courier'}
    $labChecks+="LAB ready $mesh bones=89 physics=PA_Mannequin idle=MM_Idle"
    $labChecks+='LAB profile modarena.courier-01'
    if($Render){$labChecks+='LAB rig detail model=2 LOD0 triangles=30752 sections=7'}
}
Test-PackagedMode Lab GoreLab -TestFlag '-LabTest' -Expected $labChecks
foreach($layout in 'PumpHouse','Spillway','Foundry'){
    foreach($profile in 'Foundry','Orbit'){
        $url="ArenaMode?Arena=$($layout)?Profile=$profile"
        $resolved='MOD active foundry@1.0.0'
        if($profile -eq 'Orbit'){$resolved+=' -> orbit@1.0.0'}
        $checks=@($resolved,"LOCATION $layout practice=0","ARENA $profile opponents=4",'ARENA complete')
        # Keep earlier dated candidates testable against their own launch contract.
        if(Select-String 'ARENA gallery clear' "$job\Project\Source\ModArena\ArenaMode.cpp" -Quiet){
            $checks+='ARENA fall recovery passed'
            if($layout -eq 'PumpHouse'){
                $checks+=@('MAPCHECK PumpHouse total=84 failed=0','gallery clear stage=0 broken=0',
                    'gallery clear stage=12 broken=1','gallery clear stage=17 broken=0')
            }
            if($layout -eq 'Spillway'){$checks+='MAPCHECK Spillway total=156 failed=0'}
        }
        if(Select-String 'ARENA sounds unique' "$job\Project\Source\ModArena\ArenaMode.cpp" -Quiet){
            # Older packages explicitly checked seven cues. The expanded set includes four more.
            $legacy=Select-String -SimpleMatch 'AudioSignatures.Num()!=7' "$job\Project\Source\ModArena\ArenaMode.cpp" -Quiet
            $cueCount=if($legacy){7}else{11}
            $checks+=@('ARENA overlapping feedback passed',"ARENA sounds unique=$cueCount")
        }
        if(Select-String 'ARENA immediate miss cleared marker' "$job\Project\Source\ModArena\ArenaMode.cpp" -Quiet){
            $checks+='ARENA immediate miss cleared marker'
        }
        Test-PackagedMode "$layout-$profile" $url -TestFlag '-ArenaTest' -Expected $checks
    }
}
Test-PackagedMode Surge 'SurgeMode?Profile=Surge' -TestFlag '-SurgeTest' -Expected @('LOCATION Conduit practice=0','MOD active foundry@1.0.0 -> surge@1.0.0','SURGE test complete map=Conduit pawn=SurgeRunner hud=SurgeHUD points=1+3 restart=pass')
