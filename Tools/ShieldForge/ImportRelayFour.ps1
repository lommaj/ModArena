#requires -Version 7.4
# Select a copied project with installed-version editor binaries, base Fixed and Aegis,
# and the matching project scripts and staged inputs. Never import into the live checkout.
param([Parameter(Mandatory)][string]$ScratchProject,[string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$live=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$project=Get-Item -LiteralPath $ScratchProject
$root=$project.FullName.TrimEnd('\')
if($root -eq $live -or !(Test-Path -LiteralPath "$root\ModArena.uproject")){throw 'Specify a separate scratch ModArena project.'}
for($folder=$project;$folder;$folder=$folder.Parent){
    if($folder.LinkType){throw 'Refusing a linked scratch project.'}
}
foreach($relative in 'Content','Content\Pickups','Content\Pickups\Fixed','Content\Pickups\Aegis'){
    if((Get-Item -LiteralPath "$root\$relative").LinkType){throw 'Use copied content, not links.'}
}
if((Test-Path -LiteralPath "$root\Content\Pickups\Relay") -and (Get-Item -LiteralPath "$root\Content\Pickups\Relay").LinkType){throw 'Use copied Relay content.'}
if(!(Test-Path -LiteralPath "$root\Binaries\Win64\UnrealEditor-ModArena.dll")){throw 'No scratch project module.'}
$work="$root\Saved\ShieldForge\RelayFour"
New-Item -ItemType Directory -Path $work -Force | Out-Null
$kinds='Mender','Anchor','Kite','Weaver'
$items=@('Source.json')
foreach($kind in $kinds){$items+="SM_$kind.fbx","$kind.json"}
foreach($item in $items){
    Copy-Item -LiteralPath "$live\Saved\ShieldForge\RelayFour\$item" -Destination $work -Force
}
$script="$PSScriptRoot\ImportRelayFour.py"
$packages=@(foreach($kind in $kinds){"SM_$kind";"M_${kind}_Signal";"M_${kind}_Ion"})
$before=@{}
foreach($file in Get-ChildItem -LiteralPath "$root\Content" -Recurse -File -Filter '*.uasset'){
    $before[$file.FullName]=(Get-FileHash -LiteralPath $file.FullName).Hash
}
$targets=@(foreach($name in $packages){"$root\Content\Pickups\Relay\$name.uasset"})
$stage=if(@($targets|Where-Object { !$before.ContainsKey($_) }).Count){'Import'}else{'Reload'}
$log="$work\$stage.log"
$started=Get-Date
$arguments=@("`"$root\ModArena.uproject`"",'-run=pythonscript',"-script=`"$script`"",'-nullrhi',
    '-ini:Engine:[/Script/Engine.Engine]:LocalPlayerClassName=/Script/Engine.LocalPlayer',
    '-ExecCmds="Interchange.FeatureFlags.Import.FBX 0"','-NoSplash','-NoLiveCoding','-unattended','-nop4',
    '-NoUBA','-NoUBALocalExecutor','-nosound','-NoMessaging','-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol',
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    "-AbsLog=`"$log`"")
$temp=(New-Item -ItemType Directory -Path "$work\Temp" -Force).FullName
$p=Start-Process -FilePath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList $arguments -WorkingDirectory $root -WindowStyle Hidden -Wait -PassThru -RedirectStandardOutput "$work\$stage.out" -RedirectStandardError "$work\$stage.err" -Environment @{TEMP=$temp;TMP=$temp}
Select-String -LiteralPath $log -Pattern 'LogPython: Error|LogPython: .*FORGE |LogPython: .*RELAYFOUR |Fatal error|Ensure condition|FBXImport: Warning:|LogInit: Display: Success -' | Select-Object -Last 15 | ForEach-Object {$_.Line}
if($p.ExitCode -ne 0 -or (Get-Item -LiteralPath $log).LastWriteTime -lt $started -or !(Select-String -Path $log -Quiet -Pattern 'RELAYFOUR validated')){throw "Import failed. See $log"}
foreach($file in $before.Keys){
    if((Get-FileHash -LiteralPath $file).Hash -cne $before[$file]){throw "Input changed $file"}
}
foreach($file in Get-ChildItem -LiteralPath "$root\Content" -Recurse -File -Filter '*.uasset'){
    if(!$before.ContainsKey($file.FullName) -and $file.FullName -cnotin $targets){throw "Unexpected new package $file"}
}
$result=[ordered]@{}
foreach($file in $targets){$result[[IO.Path]::GetFileName($file)]=(Get-FileHash -LiteralPath $file).Hash}
$result|ConvertTo-Json|Set-Content -Path "$work\$stage.json"
Write-Output "$stage verified $($result.Count) Relay packages, $($before.Count) prior packages unchanged"
