#requires -Version 7.4
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9",[string]$Resume,
      [string]$OutputRoot='C:\MA-Work\ArenaPackages')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$job=if($Resume){(Resolve-Path -LiteralPath $Resume).Path}else{Join-Path ([IO.Path]::GetFullPath($OutputRoot,$PWD.Path)) "Creator-$(Get-Date -Format 'yyyyMMdd-HHmmss')"}
$test="$job\Project"
if(!$Resume){
    New-Item -ItemType Directory -Path $test |Out-Null
    foreach($part in 'Source','Config','Content','Mods','ModArena.uproject'){
        Copy-Item -LiteralPath "$root\$part" -Destination $test -Recurse
    }
    & "$root\Tools\New-ModConversion.ps1" -Recipe "$root\Mods\Fixtures\Wavelength.profile.json" -OutputDirectory "$job\Bundle" | Set-Content "$job\Plan.json"
    foreach($part in 'Mods','Source'){
        foreach($file in Get-ChildItem "$job\Bundle\$part" -File -Recurse){
            $dest=Join-Path $test ([IO.Path]::GetRelativePath("$job\Bundle",$file.FullName))
            if(Test-Path -LiteralPath $dest){throw "Conversion overlaps $dest"}
            [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dest))|Out-Null
            Copy-Item -LiteralPath $file.FullName -Destination $dest
        }
    }
}
if(!(Test-Path "$job\Plan.json")){throw 'Expected a creator kit rehearsal folder'}
$project="$test\ModArena.uproject"
$env:TMP="$job\Temp";$env:TEMP=$env:TMP
New-Item -ItemType Directory -Path $env:TMP -Force|Out-Null
& "$EngineRoot\Engine\Build\BatchFiles\Build.bat" ModArenaEditor Win64 Development "-Project=$project" -MaxParallelActions=3 -WaitMutex -NoHotReloadFromIDE -UBADisableRemote "-UbaRootDir=$job\UBA" *> "$job\Build.log"
if($LASTEXITCODE){throw "Check $job\Build.log"}
$log="$job\Wavelength.log"
& "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $project "/Engine/Maps/Entry?game=/Script/ModArena.FieldWavelengthMode?Profile=Wavelength" -game -nullrhi -nosound -unattended -nop4 -MULTIHOME=127.0.0.1 '-NoMessaging' '-DisablePlugins=ModelContextProtocol' '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False' -NoLiveCoding -NoShaderCompile -FxPresetTest -UseFixedTimeStep -FPS=60 "-AbsLog=$log" *> "$job\Console.log"
if($LASTEXITCODE -or !(Select-String 'Game class is .*FieldWavelengthMode' $log -Quiet) -or
   !(Select-String 'ARENA WAVELENGTH opponents=4' $log -Quiet) -or !(Select-String 'PRESET complete' $log -Quiet) -or
   (Select-String 'Error: PRESET|Fatal error|Ensure condition failed|MOD rejected' $log -Quiet)){throw "Check $log"}
Write-Output "Generated Wavelength conversion compiled and passed 16 scripted encounters in $job"
