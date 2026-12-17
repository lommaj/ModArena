#requires -Version 7.4
[CmdletBinding()]
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$exe=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
$project=(Resolve-Path "$root\ModArena.uproject").Path
$path=Join-Path ([Environment]::GetFolderPath('Desktop')) 'ModArena Demo.lnk'
$shell=New-Object -ComObject WScript.Shell
if(!(Test-Path $exe) -or !(Test-Path "$root\Binaries\Win64\UnrealEditor-ModArena.dll")){ throw 'Compile the editor target first.' }
$shortcut=$shell.CreateShortcut($path)
if(Test-Path -LiteralPath $path){
    if($shortcut.TargetPath -ne $exe -or !$shortcut.Arguments.Contains($project)){throw 'Existing shortcut targets another build.'}
    $backup=New-Item -ItemType Directory -Force -Path "$root\Saved\ShortcutBackup"
    $original=Join-Path $backup 'ModArena Demo.original.lnk'
    if(!(Test-Path $original)){Copy-Item -LiteralPath $path -Destination $original}
}
$launch='"'+$project+'" /Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup -game -windowed -ResX=1440 -ResY=810 -NoSplash -NoLiveCoding -LocalSession -MULTIHOME=127.0.0.1 -port=17866'
$shortcut.TargetPath=$exe
$shortcut.Arguments=$launch
$shortcut.WorkingDirectory=$root
$shortcut.Description='ModArena | Match lobby, mods, local multiplayer and practice'
$shortcut.Save()
$read=$shell.CreateShortcut($path)
if($read.TargetPath -ne $exe -or $read.Arguments -cne $launch){throw 'Verification failed.'}
Write-Output "Verified $path"
Write-Output $read.Arguments
