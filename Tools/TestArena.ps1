param([string]$EngineRoot = "$HOME\Epic Games\UE_5.9", [switch]$Render, [ValidateSet('Foundry','PumpHouse','Spillway')][string[]]$Map=@('Foundry','PumpHouse','Spillway'))
$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$root=(Get-Location).Path
$env:TMP="$root\Intermediate"
$env:TEMP=$env:TMP
foreach($layout in $Map) {
foreach($profileName in @('Foundry','Orbit')) {
    $log="$root\Saved\Test-$layout-$profileName.log"
    $options=@('-nullrhi','-NoShaderCompile')
    if($Render){ $options=@('-RenderOffscreen','-ArenaShots') }
    & "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\ModArena.uproject" "/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=${layout}?Profile=$profileName" -game -windowed -ResX=1440 -ResY=810 -NoSplash -NoLiveCoding -ArenaTest -unattended -nop4 -nosound @options "-AbsLog=$log"
    if ($LASTEXITCODE -or !(Select-String "LOCATION $layout practice=0" $log -Quiet) -or !(Select-String "ARENA $profileName opponents=4" $log -Quiet) -or !(Select-String 'ARENA complete' $log -Quiet) -or (Select-String 'Error: ARENA|Fatal error|Ensure condition failed' $log -Quiet)) { throw "Check $log" }
    if(!(Select-String 'ARENA fall recovery passed' $log -Quiet)){throw "Check fall recovery in $log"}
    if($layout -ne 'Foundry' -and !(Select-String "MAPCHECK $layout total=\d+ failed=0" $log -Quiet)){throw "Check geometry in $log"}
    if ($Render -and !(Select-String 'nanite enabled=1 valid=1' $log -Quiet)) { throw "No valid Nanite data in $log" }
    Select-String 'ARENA (FOUNDRY|ORBIT|complete)' $log | ForEach-Object Line
}


}
