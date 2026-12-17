param([string]$EngineRoot = "$HOME\Epic Games\UE_5.9")
$ErrorActionPreference = 'Stop'
$p = Split-Path $PSScriptRoot -Parent
$e = Join-Path $EngineRoot 'Engine'
$path=Join-Path ([Environment]::GetFolderPath('DesktopDirectory')) 'ModArena Demo.lnk'
$exe="$e\Binaries\Win64\UnrealEditor.exe"
foreach($item in @($exe,"$p\ModArena.uproject","$p\Tools\ModArena.ico","$p\Binaries\Win64\UnrealEditor-ModArena.dll")){
    if(!(Test-Path -LiteralPath $item)){throw "Missing $item. Build the project first."}
}
$shell=New-Object -ComObject WScript.Shell
$link=$shell.CreateShortcut($path)
$link.TargetPath=$exe
$link.Arguments='"'+$p+'\ModArena.uproject" /Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse -game -windowed -ResX=1440 -ResY=810 -NoSplash -NoLiveCoding'
$link.WorkingDirectory=$p
$link.Description='ModArena | Play the current local demo'
$link.IconLocation="$p\Tools\ModArena.ico,0"
$link.Save()
$shell.CreateShortcut($path) | Format-List TargetPath,Arguments,WorkingDirectory
Get-Item $path | Select-Object FullName,Length
