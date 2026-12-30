#requires -Version 7.4
# Use a scratch copy of a pre-armory project. A repeat run verifies loaded assets.
param([Parameter(Mandatory)][string]$ScratchProject,[string]$InputFolder='C:\MA-Work\ArmoryLab',
    [ValidatePattern('^[A-Za-z]+$')][string[]]$Weapons=@('Pulse','Tide','Prism','Vortex'),[string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$live=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$project=Get-Item -LiteralPath $ScratchProject
$root=$project.FullName.TrimEnd('\')
if($root -eq $live -or !(Test-Path -LiteralPath "$root\ModArena.uproject")){throw 'Specify a separate scratch ModArena project.'}
for($folder=$project;$folder;$folder=$folder.Parent){
    if($folder.LinkType){throw 'Refusing a linked scratch project.'}
}
foreach($relative in 'Content','Content\Pickups'){
    if((Get-Item -LiteralPath "$root\$relative").LinkType){throw 'Use copied content, not links.'}
}

if(!(Test-Path -LiteralPath "$root\Binaries\Win64\UnrealEditor-ModArena.dll")){throw 'No scratch project module.'}
$work="$root\Saved\ArmoryForge"
foreach($dir in "$root\Saved",$work){
    if((Test-Path -LiteralPath $dir) -and (Get-Item -LiteralPath $dir).LinkType){throw "Linked output directory $dir"}
}
New-Item -ItemType Directory -Path $work -Force | Out-Null
Set-Content -LiteralPath "$work\isolated.txt" -Value 'isolated'
if((Test-Path "$root\Content\Pickups\Armory") -and (Get-Item "$root\Content\Pickups\Armory").LinkType){throw 'Use a copied directory'}
$Weapons | Set-Content -LiteralPath "$work\weapons.txt" -Encoding ascii
$packages=@(foreach($item in $Weapons){
    foreach($name in "SM_$item.fbx","$item.json"){Copy-Item -LiteralPath "$InputFolder\$name" -Destination $work -Force}
    "SM_$item";"M_$($item)_Signal";"M_$($item)_Ion"
})
$script="$PSScriptRoot\Import.py"
$before=@{}
foreach($file in Get-ChildItem -LiteralPath "$root\Content" -Recurse -File -Filter '*.uasset'){
    $before[$file.FullName]=(Get-FileHash -LiteralPath $file.FullName).Hash
}
$targets=@(foreach($name in $packages){"$root\Content\Pickups\Armory\$name.uasset"})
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
$p=Start-Process -FilePath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList $arguments -WorkingDirectory $root -WindowStyle Hidden -Wait -PassThru -RedirectStandardOutput "$work\$stage.out" -RedirectStandardError "$work\$stage.err" -Environment @{TEMP=$temp;TMP=$temp;UE_SKIP_UBT_SDK_SETUP='1'}
Select-String -LiteralPath $log -Pattern 'LogPython: Error|LogPython: .*FORGE |LogPython: .*ARMORY |Fatal error|Ensure condition|FBXImport: Warning:|LogInit: Display: Success -' | Select-Object -Last 15 | ForEach-Object {$_.Line}
if($p.ExitCode -ne 0 -or (Get-Item -LiteralPath $log).LastWriteTime -lt $started -or !(Select-String -Path $log -Quiet -Pattern 'ARMORY validated')){throw "Import failed. See $log"}
foreach($file in $before.Keys){
    if((Get-FileHash -LiteralPath $file).Hash -cne $before[$file]){throw "Input changed $file"}
}
foreach($file in Get-ChildItem -LiteralPath "$root\Content" -Recurse -File -Filter '*.uasset'){
    if(!$before.ContainsKey($file.FullName) -and $file.FullName -cnotin $targets){throw "Unexpected new package $file"}
}
$result=[ordered]@{}
foreach($file in $targets){$result[[IO.Path]::GetFileName($file)]=(Get-FileHash -LiteralPath $file).Hash}
$result|ConvertTo-Json|Set-Content -Path "$work\$stage.json"
Write-Output "$stage verified $($result.Count) weapon packages, $($before.Count) prior packages unchanged"
