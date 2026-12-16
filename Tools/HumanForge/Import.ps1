param([string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$work=Join-Path $root 'Saved\HumanForge'
$script=Join-Path $PSScriptRoot 'Import.py'
$log=Join-Path $work 'Import.log'
$args=@("`"$root\ModArena.uproject`"",'-run=pythonscript',"-script=`"$script`"",'-nullrhi','-ExecCmds="Interchange.FeatureFlags.Import.FBX 0"','-NoSplash','-NoLiveCoding','-unattended','-nop4','-nosound',"-AbsLog=`"$log`"")
$p=Start-Process -FilePath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList $args -WindowStyle Hidden -Wait -PassThru -RedirectStandardOutput "$work\Import.out" -RedirectStandardError "$work\Import.err"
Select-String -LiteralPath $log -Pattern 'LogPython: Error|LogPython:.*ROOK |Fatal error|Ensure condition|LogFbx: Error|LogInterchangeEngine: Error|LogMaterial: Warning:' | Select-Object -Last 20 | ForEach-Object {$_.Line}
if($p.ExitCode -ne 0){throw "Rook import exited $($p.ExitCode). See $log"}
