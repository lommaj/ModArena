param([string]$EngineRoot = "$HOME\Epic Games\UE_5.9", [switch]$Render)
$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$root=(Get-Location).Path
$env:TMP="$root\Intermediate"
$env:TEMP=$env:TMP
foreach($profileName in @('Foundry','Orbit')) {
    $log="$root\Saved\Test-$profileName.log"
    $options=@('-nullrhi','-NoShaderCompile')
    if($Render){ $options=@('-RenderOffscreen','-ArenaShots') }
    & "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\ModArena.uproject" "/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Profile=$profileName" -game -windowed -ResX=1440 -ResY=810 -NoSplash -NoLiveCoding -ArenaTest -unattended -nop4 -nosound @options "-AbsLog=$log"
    if ($LASTEXITCODE -or !(Select-String "ARENA $profileName opponents=4" $log -Quiet) -or !(Select-String 'ARENA complete' $log -Quiet) -or (Select-String 'Error: ARENA|Fatal error|Ensure condition failed' $log -Quiet)) { throw "Check $log" }
    if ($Render -and !(Select-String 'nanite enabled=1 valid=1' $log -Quiet)) { throw "No valid Nanite data in $log" }
    Select-String 'ARENA (FOUNDRY|ORBIT|complete)' $log | ForEach-Object Line
}
