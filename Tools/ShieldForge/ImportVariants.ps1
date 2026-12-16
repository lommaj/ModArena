#requires -Version 7.4
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$work=Join-Path $root 'Saved\ShieldForge\Collectors'
$script=Join-Path $PSScriptRoot 'ImportVariants.py'
$log=Join-Path $work 'Import.log'
$arguments=@("`"$root\ModArena.uproject`"",'-run=pythonscript',"-script=`"$script`"",'-nullrhi','-ini:Engine:[/Script/Engine.Engine]:LocalPlayerClassName=/Script/Engine.LocalPlayer','-ExecCmds="Interchange.FeatureFlags.Import.FBX 0"','-NoSplash','-NoLiveCoding','-unattended','-nop4','-nosound','-DisablePlugins=ModelContextProtocol',"-AbsLog=`"$log`"")
$p=Start-Process -FilePath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList $arguments -WindowStyle Hidden -Wait -PassThru -RedirectStandardOutput "$work\Import.out" -RedirectStandardError "$work\Import.err"
Select-String -LiteralPath $log -Pattern 'LogPython: Error|LogPython:.*FORGE |COLLECTORS validated|Fatal error|Ensure condition|LogFbx: Error|LogInterchangeEngine: Error|LogMaterial: Warning:|LogPython: Warning:' | Select-Object -Last 20 | ForEach-Object {$_.Line}
$proof='COLLECTORS validated'
if($p.ExitCode -ne 0 -or !(Select-String -Path $log -Quiet -Pattern $proof)){throw "Import failed. See $log"}
