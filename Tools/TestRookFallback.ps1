#requires -Version 7.4
# The normal lobby suite rejects every "ROOK skipped" warning. This isolated
# fixture expects that warning four times on the original Manny component.
[CmdletBinding()]
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$out=(New-Item -ItemType Directory -Path "$root\Saved\RookFallback\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$log="$out\Game.log"
$start=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
$start.UseShellExecute=$false
$start.WindowStyle='Hidden'
$start.CreateNoWindow=$true
$start.RedirectStandardOutput=$true
$start.WorkingDirectory=$root
$start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
foreach($item in @("$root\ModArena.uproject",'/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup',
    '-game','-nullrhi','-NoShaderCompile','-nosound','-NoMessaging','-NoSteam','-NoTraceServer','-NoTrace',
    '-unattended','-NoSplash','-NoLiveCoding','-nop4','-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol',
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    '-ExecCmds=Automation RunTests ModArena.Cast.RookFallback','-TestExit=Automation Test Queue Empty',
    "-UserDir=$out","-AbsLog=$log")){
    $start.ArgumentList.Add($item)
}
Write-Output $log
$process=[Diagnostics.Process]::Start($start)
try{
    $process.BeginOutputReadLine()
    if(!$process.WaitForExit(180000)){throw "Timeout in $log"}
    if($process.ExitCode){throw "Editor failed in $log"}
}finally{
    if(!$process.HasExited){$process.Kill($true);[void]$process.WaitForExit(10000)}
    $process.Dispose()
}
$text=Get-Content -Raw -LiteralPath $log
if($text -match 'LogTemp: Error:|Fatal error:|Ensure condition failed|Result=\{Fail' -or
   $text -notmatch 'Result=\{Success\}.*ModArena\.Cast\.RookFallback' -or
   $text -notmatch 'ROOK_FALLBACK passed preserved=4 sleeves=3 recovery=1'){
    throw "Rook fallback proof failed or absent in $log"
}
# Unreal demotes registered expected diagnostics to Verbose during automation.
$warnings=[regex]::Matches($text,'LogTemp: (?:Warning|Verbose): (ROOK skipped[^\r\n]*)')
if($warnings.Count -ne 4 -or @($warnings|Where-Object {$_.Groups[1].Value -cne 'ROOK skipped unavailable or incompatible rig on SKM_Manny_Simple'}).Count){
    throw "Expected four isolated fallback diagnostics on the original template in $log"
}
'PASS Rook fallback, sleeve substitutions and normal appearance recovery.'
