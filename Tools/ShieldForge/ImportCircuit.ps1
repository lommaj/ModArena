#requires -Version 7.4
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$work=Join-Path $root 'Saved\ShieldForge\Circuit'
$script=Join-Path $PSScriptRoot 'ImportCircuit.py'
$log=Join-Path $work 'Import.log'
if(!(Test-Path "$work\Build.log") -or !(Select-String -LiteralPath "$work\Build.log" -Quiet -Pattern '^CIRCUIT ready$')){throw 'Run Circuit.ps1 first.'}
foreach($kind in 'Duet','Loop','Vault','Chorus','Needle','Nexus','Bloom','Wisp','Crown'){
    if(!(Test-Path "$work\SM_$kind.fbx") -or !(Test-Path "$work\$kind.json")){throw "Run Circuit.ps1 first. Missing inputs for $kind"}
}
$started=Get-Date
$arguments=@("`"$root\ModArena.uproject`"",'-run=pythonscript',"-script=`"$script`"",'-nullrhi','-ini:Engine:[/Script/Engine.Engine]:LocalPlayerClassName=/Script/Engine.LocalPlayer','-ExecCmds="Interchange.FeatureFlags.Import.FBX 0"','-NoSplash','-NoLiveCoding','-unattended','-nop4','-nosound','-NoMessaging','-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',"-AbsLog=`"$log`"")
$temp=(New-Item -ItemType Directory -Path "$work\Temp" -Force).FullName
$p=Start-Process -FilePath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList $arguments -WindowStyle Hidden -Wait -PassThru -RedirectStandardOutput "$work\Import.out" -RedirectStandardError "$work\Import.err" -Environment @{TEMP=$temp;TMP=$temp}
Select-String -LiteralPath $log -Pattern 'LogPython: Error|LogPython:.*FORGE |CIRCUIT validated|Fatal error|Ensure condition|LogFbx: Error|LogInterchangeEngine: Error|LogMaterial: Warning:|LogPython: Warning:' | Select-Object -Last 20 | ForEach-Object {$_.Line}
$proof='CIRCUIT validated'
if($p.ExitCode -ne 0 -or (Get-Item -LiteralPath $log).LastWriteTime -lt $started -or !(Select-String -Path $log -Quiet -Pattern $proof)){throw "Import failed. See $log"}
