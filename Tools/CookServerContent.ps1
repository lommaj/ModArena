#requires -Version 7.4
# Prepare a separate content cook so it cannot replace the active editor or server output.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Snapshot,[string]$EngineRoot="$HOME\Epic Games\UE_5.9",[string]$Resume,
      [string]$OutputRoot='C:\MA-Work\ArenaPackages')
$ErrorActionPreference='Stop'
$source=(Resolve-Path -LiteralPath $Snapshot).Path
if(!(Test-Path "$source\inputs.txt") -or !(Test-Path "$source\Source\ModArenaServer.Target.cs")){throw 'Expected a source build snapshot'}
if(!$Resume){& "$PSScriptRoot\LargeArt.ps1" -ContentRoot "$source\Content"}
$job=if($Resume){(Resolve-Path -LiteralPath $Resume).Path}else{Join-Path ([IO.Path]::GetFullPath($OutputRoot,$PWD.Path)) "CookServer-$(Get-Date -Format 'yyyyMMdd-HHmmss')"}
if(!$Resume){
    New-Item -ItemType Directory -Path "$job\Project" | Out-Null
    foreach($part in 'Config','Source','Content','Mods','ModArena.uproject','inputs.txt'){
        Copy-Item -LiteralPath "$source\$part" -Destination "$job\Project" -Recurse
    }
    Add-Content -LiteralPath "$job\Project\Config\DefaultGame.ini" -Value @"

[/Script/UnrealEd.ProjectPackagingSettings]
+DirectoriesToAlwaysCook=(Path="/Game/Environment/Common")
+DirectoriesToAlwaysCook=(Path="/Game/Characters/Mannequins/Anims/Unarmed")
+DirectoriesToAlwaysCook=(Path="/Game/Rigs")
+DirectoriesToAlwaysCook=(Path="/Engine/BasicShapes")
+DirectoriesToAlwaysCook=(Path="/Engine/EngineSky/VolumetricClouds")
+DirectoriesToAlwaysCook=(Path="/Engine/EngineDebugMaterials")
"@
}
if((Get-FileHash "$source\inputs.txt").Hash -ne (Get-FileHash "$job\Project\inputs.txt").Hash){throw 'Source mismatch'}
$project="$job\Project\ModArena.uproject"
$env:TMP="$job\Temp";$env:TEMP=$env:TMP
New-Item -ItemType Directory -Path $env:TMP -Force |Out-Null
Write-Output "Cook root $job"
& "$EngineRoot\Engine\Build\BatchFiles\Build.bat" ModArenaEditor Win64 Development "-Project=$project" -MaxParallelActions=3 -WaitMutex -NoHotReloadFromIDE -UBADisableRemote "-UbaRootDir=$job\UBA" *> "$job\Editor.log"
if($LASTEXITCODE){throw "Editor build failed. See $job\Editor.log"}
& "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $project -run=Cook -SkipZenStore -TargetPlatform=WindowsServer -Map=/Engine/Maps/Entry -unattended -nop4 -MULTIHOME=127.0.0.1 '-NoMessaging' '-DisablePlugins=ModelContextProtocol' '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False' -nosound -nullrhi -NoLiveCoding -NoSplash "-AbsLog=$job\Cook.log" *> "$job\Console.log"
if($LASTEXITCODE -or !(Test-Path "$job\Project\Saved\Cooked\WindowsServer\Engine\Content\Maps\Entry.umap")){
    throw "Check the server cook and platform support in $job\Cook.log"
}
Write-Output "Cooked $job\Project\Saved\Cooked\WindowsServer"
