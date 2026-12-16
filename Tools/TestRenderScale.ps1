#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$PackageRoot,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9"
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$project=@()
if($PackageRoot){
    $exe=(Resolve-Path -LiteralPath "$PackageRoot\Archive\Windows\ModArena\Binaries\Win64\ModArena.exe").Path
}else{
    $exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
    $project=@("$root\ModArena.uproject")
}
$out=(New-Item -ItemType Directory -Path "$root\Saved\ScaleChecks\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID" -Force).FullName
Write-Output "Scale checks $out"
function Test-ScaleCase([string]$Mode,[string]$Layout,[string]$Before,[string]$After,[string]$Size){
    $log="$out\$Mode.log"
    $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=$Layout"
    $argsList=$project+@($url,'-windowed','-ResX=3840','-ResY=2160','-NoLiveCoding','-game','-Survey','-PanStudy','-nosound','-unattended',
        '-NoSplash','-NoVSync','-UseFixedTimeStep','-FPS=24','-ArenaBenchmark','-BenchmarkQueue','-MeasureRaster',"-ScaleProbe=$Mode","-UserDir=$out","-AbsLog=$log")
    $commands='-ExecCmds=ModArena.Benchmark'
    if($Mode -eq 'Locked'){$commands='-ExecCmds=r.ScreenPercentage 75,ModArena.Benchmark'}
    if($Mode -eq 'Fallback'){$argsList+=@('-nullrhi','-NoShaderCompile')}else{$argsList+='-RenderOffscreen'}
    $argsList+=$commands
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$exe
    $start.WorkingDirectory=$root
    $start.WindowStyle='Hidden'
    $start.UseShellExecute=$false
    $start.RedirectStandardOutput=$true
    foreach($arg in $argsList){$start.ArgumentList.Add($arg)}
    $child=[Diagnostics.Process]::Start($start)
    try{
        $child.BeginOutputReadLine()
        if(!$child.WaitForExit(90000)){
            if(!$child.HasExited){$child.Kill()}
            throw "Timeout $out"
        }
        if($child.ExitCode){throw "Exit $($child.ExitCode) in $out"}
    }finally{$child.Dispose()}
    $text=Get-Content -LiteralPath $log -Raw
    if($text -match 'Fatal error|Ensure condition failed|Error: (SCALE|COURSE|ARENA)|MAPFALLBACK' -or
       !$text.Contains("SCALE $Mode before=[$Before] after=[$After]") -or !$text.Contains("LOCATION $Layout practice=1")){
        throw "Unexpected menu state. Check $log"
    }
    if($Mode -ne 'Fallback'){
        if($Size -eq 'Auto'){
            if($text -notmatch 'RASTER scene=(\d+x\d+) hud=3840x2160'){throw "Missing automatic size. Check $log"}
            $Size=$Matches[1]
            if($Mode -eq 'Initial'){$script:autoSize=$Size}
            if($Size -ne $script:autoSize -or !$text.Contains('after=[Auto] screen=0.0')){
                throw "Engine scale was not restored. Check $log"
            }
        }
        if($text -notmatch "RASTER scene=$Size hud=3840x2160 sceneFrames=(\d+) hudFrames=(\d+) changes=0" -or
            [int]$Matches[1] -lt 100 -or [int]$Matches[2] -lt 100 -or !$text.Contains('RASTER pan complete')){
            throw "Unexpected frame sizes. Check $log"
        }
    }
    Write-Output "PASS $Mode $Layout $After $Size"
}
Test-ScaleCase Initial PumpHouse Auto Auto Auto
Test-ScaleCase Enable PumpHouse Auto 'TSR 50%' 1920x1080
Test-ScaleCase Fallback PumpHouse Unavailable Unavailable none
Test-ScaleCase Locked Spillway Unavailable Unavailable 2880x1620
Test-ScaleCase Saved Spillway 'TSR 50%' 'TSR 50%' 1920x1080
Test-ScaleCase Native Spillway 'TSR 50%' 'Native 100%' 3840x2160
Test-ScaleCase Full PumpHouse 'Native 100%' 'Native 100%' 3840x2160
Test-ScaleCase Disable PumpHouse 'Native 100%' Auto Auto
Test-ScaleCase Default PumpHouse Auto Auto Auto
