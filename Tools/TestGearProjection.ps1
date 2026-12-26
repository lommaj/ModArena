#requires -Version 7.4
# Geometry only. No rendered-frame approval or gameplay settings changes.
[CmdletBinding()]
param([switch]$AllRates,[string]$EngineRoot="$HOME\Epic Games\UE_5.9",[ValidateRange(30,600)][int]$WallSeconds=180)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$dir=(New-Item -ItemType Directory -Force -Path "$root\Saved\GearProjection\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$log="$dir\Projection.log"
$launch=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
$launch.WorkingDirectory=$root
$launch.UseShellExecute=$false
$launch.WindowStyle='Hidden'
$launch.CreateNoWindow=$true
$launch.RedirectStandardOutput=$true
foreach($arg in @("$root\ModArena.uproject",'/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?Practice=1?Front=Match',
    '-game','-nullrhi','-NoShaderCompile','-NoLiveCoding','-NoSplash','-nosound','-unattended','-nop4','-NoSteam',
    '-NoMessaging','-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol',
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    '-GearProjection','-ExecCmds=Automation RunTests ModArena.Gear.Projection','-TestExit=Automation Test Queue Empty',
    "-UserDir=$dir","-AbsLog=$log")){
    $launch.ArgumentList.Add($arg)
}
if($AllRates){$launch.ArgumentList.Add('-ProjectionAllRates')}
Write-Output $log
$proc=[Diagnostics.Process]::Start($launch)
try{
    $proc.BeginOutputReadLine()
    if(!$proc.WaitForExit(1000*$WallSeconds)){ $proc.Kill($true);throw "Projection check timed out. See $log" }
    $exitCode=$proc.ExitCode
}finally{ $proc.Dispose() }
$text=Get-Content -Raw -LiteralPath $log
Select-String -LiteralPath $log -Pattern 'SCOPE_PROJECTION |VIEW_FRAMING |GRIP_PROJECTION |GEAR_PROJECTION |LogAutomationController: Error:' | ForEach-Object { $_.Line }
if($exitCode -or $text -match 'LogTemp: Error:|Fatal error|Ensure condition failed|COLLECTOR procedural fallback|Result=\{Fail' -or
    $text -notmatch 'Result=\{Success\}.*ModArena\.Gear\.Projection'){
    throw "Projection automation failed. See $log"
}
$poses=if($AllRates){48}else{12}
$cases=$poses*49*3
$total=$cases*4
foreach($size in '1440x1080','1920x1080','3440x1440','5120x1440'){
    foreach($zoom in 24,42){
        if($text -notmatch "SCOPE_PROJECTION viewport=$size fov=$zoom "){throw "Missing scope check at $size FOV $zoom"}
    }
    if($text -notmatch "GEAR_PROJECTION viewport=$size .*coreFailures=0 shellFailures=0 cases=$cases\b"){
        throw "Missing complete projection sweep at $size"
    }
}
if($text -notmatch "GEAR_PROJECTION rows=49 forms=48 poses=$poses cases=$total\b"){throw 'Unexpected catalog or pose coverage'}
Write-Output "Passed $total first-person geometry checks across 49 catalog entries and 48 forms."
