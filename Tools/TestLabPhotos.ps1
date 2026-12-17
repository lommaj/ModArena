param([string]$EngineRoot = "$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$env:TMP="$root\Intermediate"
$env:TEMP=$env:TMP
$log="$root\Saved\LabSurvey-$PID.log"
$start=Get-Date
& "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\ModArena.uproject" -game -RenderOffscreen -windowed -ResX=1440 -ResY=810 -NoSplash -NoLiveCoding -LabSurvey -unattended -nop4 -MULTIHOME=127.0.0.1 '-NoMessaging' '-DisablePlugins=ModelContextProtocol' '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False' -nosound "-AbsLog=$log"
if ($LASTEXITCODE -or !(Select-String 'LAB test complete' $log -Quiet) -or
    (Select-String 'Error: LAB|Fatal error|Ensure condition failed|Failed to compile Material|missing usage flag' $log -Quiet)){
    throw "Check $log"
}
foreach($name in 'Ready','Glass','Shockwave','Fragments','Crack','Miss','Stress'){
    $shot=Get-Item -LiteralPath "$root\Saved\Lab_$name.png"
    if($shot.LastWriteTime -lt $start -or $shot.Length -lt 1000){throw "Missing new capture for $name"}
    $shot | Select-Object Name,Length
}
