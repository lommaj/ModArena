#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(30,600)][int]$WallSeconds=180,
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+\z')][string]$ReviewRun,
    [switch]$LegacyPulse
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
if($LegacyPulse -and !$ReviewRun){throw 'Use -LegacyPulse only with -ReviewRun for pre-migration evidence.'}
$root=Split-Path -Parent $PSScriptRoot
$binary="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$url='/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?Profile=Foundry?Practice=1?Front=Match'
$flags=@('-game','-MULTIHOME=127.0.0.1','-NoMessaging','-NoSteam','-nosound','-NoSplash','-unattended','-NoLiveCoding','-nop4',
    '-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    '-RenderOffscreen','-d3d12','-windowed','-ForceRes','-ResX=960','-ResY=540','-FORCELOGFLUSH','-StableGearProof')
if($ReviewRun){
    $dir=(Resolve-Path -LiteralPath "$root\Saved\StableGear\$ReviewRun").Path
}else{
    $dir=(New-Item -ItemType Directory -Path "$root\Saved\StableGear\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    (Get-FileHash -LiteralPath $binary).Hash | Set-Content -LiteralPath "$dir\module.sha256"
}
$sha=(Get-Content -LiteralPath "$dir\module.sha256" -Raw).Trim()
if($sha -cnotmatch '^[A-F0-9]{64}$'){throw 'Expected a saved editor module SHA-256'}
$log="$dir\Game.log"
Write-Host "Stable equipment evidence $dir"
Write-Host "Module SHA-256 $sha"
if(!$ReviewRun){
    $start=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.WindowStyle='Hidden'
    $start.RedirectStandardOutput=$true
    foreach($option in (@("$root\ModArena.uproject",$url)+$flags+@(
        '-ExecCmds=t.MaxFPS 60,Automation RunTests ModArena.Gear.Stable',
        '-TestExit=Automation Test Queue Empty',"-UserDir=$dir","-AbsLog=$log"))){
        $start.ArgumentList.Add($option)
    }
    $proc=[Diagnostics.Process]::Start($start)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit(1000*$WallSeconds)){throw "Stable gear timeout in $log"}
        if($proc.ExitCode){throw "Editor exited $($proc.ExitCode) in $log"}
    }finally{
        if(!$proc.HasExited){$proc.Kill($true)}
        $proc.Dispose()
    }
    if((Get-FileHash -LiteralPath $binary).Hash -cne $sha){throw 'Editor module changed during the test'}
}
$text=Get-Content -LiteralPath $log -Raw
$command=[regex]::Match($text,'LogInit: Command Line: ([^\r\n]*)').Groups[1].Value.Split(' ')
foreach($flag in ($flags+@($url))){if($flag -cnotin $command){throw "Missing $flag in $log"}}
Select-String -LiteralPath $log -Pattern 'STABLE_GEAR |LogAutomationController: Error:|COLLECTOR procedural fallback' |
    ForEach-Object Line | Select-Object -Last 8
$pulse=if($LegacyPulse){'SM_Pulse slots=8'}else{'SM_Pulse158 slots=2'}
if(!$text.Contains('LogD3D12RHI: InitD3DDevice:') -or !$text.Contains('t.MaxFPS = "60"') -or
   !$text.Contains('LOCATION PumpHouse practice=1') -or $text -cnotmatch "COLLECTOR equipped $pulse\b" -or
   $text -match 'LogTemp: Error:|Fatal error|Ensure condition failed|COLLECTOR procedural fallback|MAPFALLBACK|Result=\{Fail'){
    throw "Incomplete rendered practice in $log"
}
foreach($test in 'StableView','StableFrames'){
    if([regex]::Matches($text,"Result=\{Success\}.*Path=\{ModArena\.Gear\.$test\}").Count -ne 1){
        throw "Missing successful ModArena.Gear.$test in $log"
    }
}
$result=[regex]::Match($text,'STABLE_GEAR frames=6 follow=1 aim=1 area=(\d+) drift=(\d+) restored=(\d+) recharge=(\d+) motion=(\d+) reticle=(\d+) pass=1\b')
if(!$result.Success -or [regex]::Matches($text,'STABLE_GEAR frames=').Count -ne 1){throw "Missing unique measurement in $log"}
$area,$drift,$restored,$recharge,$motion,$reticle=1..6 | ForEach-Object {[int]$result.Groups[$_].Value}
if($area -lt 3000 -or $area -gt (960-466)*(540-256) -or $drift*20 -ge $area -or $restored*20 -ge $area -or
   $recharge -lt 80 -or $recharge -gt $area -or $motion -lt 300 -or $motion -gt $area -or
   $motion -le 3*$drift -or $reticle -gt 25){throw "Invalid stable equipment measurements in $log"}
if(!$ReviewRun){
    [pscustomobject]@{Frames=6;Follow=1;Aim=1;Area=$area;Drift=$drift;Restored=$restored;Recharge=$recharge;
        Motion=$motion;Reticle=$reticle;ModuleSHA256=$sha;LogSHA256=(Get-FileHash -LiteralPath $log).Hash} |
        Export-Csv -LiteralPath "$dir\measurements.csv"
}
"PASS stable equipment, spectator handoff, unchanged aim, charge and motion control. $dir"
