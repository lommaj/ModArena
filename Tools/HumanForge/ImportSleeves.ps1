#requires -Version 7.4
# Select a copied project with installed-version editor binaries, base Rook,
# and the matching project scripts and staged inputs. Never import into the live checkout.
param([Parameter(Mandatory)][string]$ScratchProject,[string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$live=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$root=(Get-Item -LiteralPath $ScratchProject).FullName
if($root -eq $live -or !(Test-Path -LiteralPath "$root\ModArena.uproject")){throw 'Specify a separate scratch ModArena project.'}
foreach($relative in 'Content','Content\Rigs','Content\Rigs\Rook'){
    if((Get-Item -LiteralPath "$root\$relative").LinkType){throw 'Use copied content, not links.'}
}
if(!(Test-Path -LiteralPath "$root\Binaries\Win64\UnrealEditor-ModArena.dll")){throw 'No scratch project module.'}
$work="$root\Saved\HumanForge\Sleeves"
New-Item -ItemType Directory -Path $work -Force | Out-Null
foreach($item in 'Rook.mesh','Report.json','SK_RookSleeves.fbx','SK_RookSleeves.sha256'){
    Copy-Item -LiteralPath "$live\Saved\HumanForge\Sleeves\$item" -Destination $work -Force
}
$script="$PSScriptRoot\ImportSleeves.py"
$log="$work\Import.log"
$started=Get-Date
$arguments=@("`"$root\ModArena.uproject`"",'-run=pythonscript',"-script=`"$script`"",'-nullrhi',
    '-ini:Engine:[/Script/Engine.Engine]:LocalPlayerClassName=/Script/Engine.LocalPlayer',
    '-ExecCmds="Interchange.FeatureFlags.Import.FBX 0"','-NoSplash','-NoLiveCoding','-unattended','-nop4',
    '-NoUBA','-NoUBALocalExecutor','-nosound','-NoMessaging','-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol',
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    "-AbsLog=`"$log`"")
$temp=(New-Item -ItemType Directory -Path "$work\Temp" -Force).FullName
$p=Start-Process -FilePath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList $arguments -WorkingDirectory $root -WindowStyle Hidden -Wait -PassThru -RedirectStandardOutput "$work\Import.out" -RedirectStandardError "$work\Import.err" -Environment @{TEMP=$temp;TMP=$temp}
Select-String -LiteralPath $log -Pattern 'LogPython: Error|LogPython: SLEEVES |Fatal error|Ensure condition|FBXImport: Warning:|LogInit: Display: Success -' | Select-Object -Last 15 | ForEach-Object {$_.Line}
if($p.ExitCode -ne 0 -or (Get-Item -LiteralPath $log).LastWriteTime -lt $started -or !(Select-String -Path $log -Quiet -Pattern 'SLEEVES validated')){throw "Import failed. See $log"}
