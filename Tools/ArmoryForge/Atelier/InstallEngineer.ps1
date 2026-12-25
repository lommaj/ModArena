#requires -Version 7.4
param([string]$Stage='D:/MA/Engineer',[switch]$Install)
$ErrorActionPreference='Stop'
$root=(Get-Item "$PSScriptRoot/../../..").FullName
$env:MA_ATELIER=$Stage
$proj="$Stage/Ready/Engineer.uproject"
$null=New-Item -Type Directory "$Stage/Ready/Content/Pickups/Armory" -Force
if(!(Test-Path $proj)){
    Set-Content -LiteralPath $proj -Value '{"FileVersion":3,"EngineAssociation":"5.9","Plugins":[{"Name":"PythonScriptPlugin","Enabled":true},{"Name":"EditorScriptingUtilities","Enabled":true}]}' -Encoding utf8
    Copy-Item -LiteralPath "$root/Content/Pickups/Armory/Atelier" -Destination "$Stage/Ready/Content/Pickups/Armory" -Recurse
}
foreach($pass in 0,1){
    $env:MA_VERIFY="$pass"
    & "$HOME/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" $proj -run=pythonscript "-script=$PSScriptRoot/ImportEngineer.py" -nullrhi -NoSplash -NoLiveCoding -unattended -nop4 -NoMessaging -NoSteam -nosound -DisablePlugins=ModelContextProtocol "-ExecCmds=Interchange.FeatureFlags.Import.FBX 0" "-ABSLOG=$Stage/import$pass.log" *> $null
    if($LASTEXITCODE){throw "Check $Stage/import$pass.log"}
}
if((Get-FileHash "$Stage/staged.json").Hash -ne (Get-FileHash "$Stage/checked.json").Hash){throw 'Mesh reload mismatch'}
$meshes=Get-Content "$Stage/checked.json" -Raw | ConvertFrom-Json -AsHashtable
if($meshes.Count -ne 10){throw 'Missing assemblies'}
if($Install){
    $dest="$root/Content/Pickups/Relay/Workshop"
    $null=New-Item -Type Directory $dest -Force
    $ledger=foreach($key in ($meshes.Keys|Sort-Object)){
        if($key -notmatch '^SM_Rig_[A-Za-z]+$'){throw $key}
        Copy-Item -LiteralPath "$Stage/Ready/Content/Pickups/Relay/Workshop/$key.uasset" -Destination $dest -Force
        $hash=(Get-FileHash -LiteralPath "$dest/$key.uasset").Hash
        "Relay,Pickups/Relay/Workshop/$key.uasset,$hash,Project-owned Blender mechanical assemblies (Tools/ArmoryForge/Atelier/Engineer.py)"
    }
    Set-Content -LiteralPath "$root/Docs/Art/Workshop.csv" -Value (@("Source,Package,SHA256,License")+$ledger) -Encoding utf8
}
Write-Output "Verified $($meshes.Count) assemblies"

