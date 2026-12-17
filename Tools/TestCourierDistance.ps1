param([string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$env:TMP="$root\Intermediate"
$env:TEMP=$env:TMP
$log="$root\Saved\CourierDistance.log"
$started=Get-Date
& "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\ModArena.uproject" -game -LabPreview -Courier -CourierDistance -RenderOffscreen -windowed -ResX=840 -ResY=840 -UseFixedTimeStep -FPS=60 -NoVSync -nosound -unattended -nop4 -NoLiveCoding -NoSplash "-AbsLog=$log" *> "$root\Saved\CourierDistance-console.log"
Select-String 'COURIER mesh=|DISTANCE (auto|level=|complete)' $log | ForEach-Object Line
if($LASTEXITCODE -or (Get-Item $log).LastWriteTime -lt $started -or
   !(Select-String 'COURIER mesh=SK_Courier_Distance levels=3' $log -Quiet) -or
   !(Select-String 'DISTANCE complete' $log -Quiet) -or
   (Select-String 'Error: (LAB|DISTANCE|PREVIEW)|Fatal error|Ensure condition failed' $log -Quiet)){
    throw "Courier validation failed. See $log"
}
