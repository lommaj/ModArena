#requires -Version 7.4
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$work=Join-Path $root 'Saved\ShieldForge\Fixed'
$script=Join-Path $PSScriptRoot 'ImportFixed.py'
$log=Join-Path $work 'Import.log'
if(!(Test-Path "$work\Build.log") -or !(Select-String -LiteralPath "$work\Build.log" -Quiet -Pattern '^FIXED ready$')){throw 'Run Fixed.ps1 first.'}
foreach($kind in 'Lance','Rime','Surge','Swift','Bastion'){
    if(!(Test-Path "$work\SM_$kind.fbx") -or !(Test-Path "$work\$kind.json")){throw "Run Fixed.ps1 first. Missing inputs for $kind"}
}
$started=Get-Date
$arguments=@("`"$root\ModArena.uproject`"",'-run=pythonscript',"-script=`"$script`"",'-nullrhi','-ini:Engine:[/Script/Engine.Engine]:LocalPlayerClassName=/Script/Engine.LocalPlayer','-ExecCmds="Interchange.FeatureFlags.Import.FBX 0"','-NoSplash','-NoLiveCoding','-unattended','-nop4','-nosound','-NoMessaging','-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',"-AbsLog=`"$log`"")
$p=Start-Process -FilePath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList $arguments -WindowStyle Hidden -Wait -PassThru -RedirectStandardOutput "$work\Import.out" -RedirectStandardError "$work\Import.err"
Select-String -LiteralPath $log -Pattern 'LogPython: Error|LogPython:.*FORGE |FIXED validated|Fatal error|Ensure condition|LogFbx: Error|LogInterchangeEngine: Error|LogMaterial: Warning:|LogPython: Warning:' | Select-Object -Last 20 | ForEach-Object {$_.Line}
$proof='FIXED validated'
if($p.ExitCode -ne 0 -or (Get-Item -LiteralPath $log).LastWriteTime -lt $started -or !(Select-String -Path $log -Quiet -Pattern $proof)){throw "Import failed. See $log"}
