param(
    [ValidateSet('ExportPose','ImportRig','ImportDistance')][string]$Step,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9"
)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$work=Join-Path $root 'Saved\RigForge'
New-Item $work -ItemType Directory -Force | Out-Null
$env:TEMP=$work
$env:TMP=$work
$script=Join-Path $PSScriptRoot "$Step.py"
$log=Join-Path $work "$Step.log"
& "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\ModArena.uproject" -run=pythonscript "-script=$script" -nullrhi -NoMessaging -MULTIHOME=127.0.0.1 -DisablePlugins=ModelContextProtocol '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False' '-ExecCmds=Interchange.FeatureFlags.Import.FBX 0' -NoSplash -NoLiveCoding -unattended -nop4 -nosound "-AbsLog=$log" *> "$work\$Step-console.txt"
$code=$LASTEXITCODE
Select-String -LiteralPath $log -Pattern 'LogPython: Error|LogPython:.*RIG |Fatal error|Ensure condition|LogFbx: Error|LogInterchangeEngine: Error' | Select-Object -Last 20 | ForEach-Object {$_.Line}
if($code -ne 0){throw "$Step exited $code. See $log"}
