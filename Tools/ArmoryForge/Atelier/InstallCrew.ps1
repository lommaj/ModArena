#requires -Version 7.4
param([string]$Stage='C:/MA-Work/Art157_CrewWorkshop',[switch]$Install)
$ErrorActionPreference='Stop'
$root=(Get-Item "$PSScriptRoot/../../..").FullName
$env:MA_ATELIER=$Stage
$proj="$Stage/Ready/Crew.uproject"
$null=New-Item -Type Directory "$Stage/Ready/Content/Pickups/Armory" -Force
if(!(Test-Path $proj)){
    Set-Content -LiteralPath $proj -Value '{"FileVersion":3,"EngineAssociation":"5.9","Plugins":[{"Name":"PythonScriptPlugin","Enabled":true},{"Name":"EditorScriptingUtilities","Enabled":true}]}' -Encoding utf8
    Copy-Item -LiteralPath "$root/Content/Pickups/Armory/Atelier" -Destination "$Stage/Ready/Content/Pickups/Armory" -Recurse
}
foreach($pass in 0,1){
    $env:MA_VERIFY="$pass"
    & "$HOME/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" $proj -run=pythonscript "-script=$PSScriptRoot/ImportCrew.py" -nullrhi -NoSplash -NoLiveCoding -unattended -nop4 -NoMessaging -NoSteam -nosound -DisablePlugins=ModelContextProtocol "-ExecCmds=Interchange.FeatureFlags.Import.FBX 0" "-ABSLOG=$Stage/crew_import$pass.log" *> $null
    if($LASTEXITCODE){throw "Check $Stage/crew_import$pass.log"}
}
if((Get-FileHash "$Stage/staged.json").Hash -ne (Get-FileHash "$Stage/checked.json").Hash){throw 'Crew mesh reload mismatch'}
$data=Get-Content "$Stage/checked.json" -Raw | ConvertFrom-Json -AsHashtable
$meshes=$data.meshes
if($meshes.Count -lt 18){throw "Missing Crew assemblies, got $($meshes.Count)"}
if($Install){
    $dest="$root/Content/Pickups/Relay/Crew"
    $null=New-Item -Type Directory $dest -Force
    $ledger=@()
    foreach($key in ($meshes.Keys | Sort-Object)){
        Copy-Item -LiteralPath "$Stage/Ready/Content/Pickups/Relay/Crew/$key.uasset" -Destination $dest -Force
        $hash=(Get-FileHash -LiteralPath "$dest/$key.uasset").Hash
        $ledger+="Relay,Pickups/Relay/Crew/$key.uasset,$hash,Project-owned Blender mechanical assemblies (Tools/ArmoryForge/Atelier/Crew.py)"
    }
    foreach($rel in ($data.materials | Sort-Object -Unique)){
        $src="$Stage/Ready/Content/$rel"
        $dst="$root/Content/$rel"
        $null=New-Item -Type Directory (Split-Path -Parent $dst) -Force
        Copy-Item -LiteralPath $src -Destination $dst -Force
        $hash=(Get-FileHash -LiteralPath $dst).Hash
        $ledger+="Relay,$rel,$hash,Project-owned Blender baked decal/UI maps (Tools/ArmoryForge/Atelier/Crew.py)"
    }
    Set-Content -LiteralPath "$root/Docs/Art/Crew.csv" -Value (@("Source,Package,SHA256,License")+$ledger) -Encoding utf8
}
Write-Output "Verified $($meshes.Count) Crew assemblies (+$($data.materials.Count) material assets)"
