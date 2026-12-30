#requires -Version 7.4
param([string]$Stage='C:/MA-Work/Art157_SaltProps',[switch]$Install)
$ErrorActionPreference='Stop'
$root=(Get-Item "$PSScriptRoot/../../..").FullName
$env:MA_ATELIER=$Stage
$proj="$Stage/Ready/SaltProps.uproject"
$null=New-Item -Type Directory "$Stage/Ready/Content/Pickups/Salt/Props" -Force
if(!(Test-Path $proj)){
    Set-Content -LiteralPath $proj -Value '{"FileVersion":3,"EngineAssociation":"5.9","Plugins":[{"Name":"PythonScriptPlugin","Enabled":true},{"Name":"EditorScriptingUtilities","Enabled":true}]}' -Encoding utf8
}
foreach($pass in 0,1){
    $env:MA_VERIFY="$pass"
    & "$HOME/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" $proj -run=pythonscript "-script=$PSScriptRoot/ImportSaltProps157.py" -nullrhi -NoSplash -NoLiveCoding -unattended -nop4 -NoMessaging -NoSteam -nosound -DisablePlugins=ModelContextProtocol "-ExecCmds=Interchange.FeatureFlags.Import.FBX 0" "-ABSLOG=$Stage/import$pass.log" *> $null
    if($LASTEXITCODE){throw "Check $Stage/import$pass.log"}
}
if((Get-FileHash "$Stage/saltprops_staged.json").Hash -ne (Get-FileHash "$Stage/saltprops_checked.json").Hash){throw 'Salt props reload mismatch'}
$data=Get-Content "$Stage/saltprops_checked.json" -Raw | ConvertFrom-Json -AsHashtable
if($data.meshes.Count -ne 6){throw "Expected 6 salt prop meshes, got $($data.meshes.Count)"}
if($Install){
    $csvPath="$root/Docs/Art/SaltProps.csv"
    $lines=@('Source,Package,SHA256,License')
    foreach($rel in ($data.assets | Sort-Object -Unique)){
        $src="$Stage/Ready/Content/$rel"
        $dst="$root/Content/$rel"
        $null=New-Item -Type Directory (Split-Path -Parent $dst) -Force
        Copy-Item -LiteralPath $src -Destination $dst -Force
        $hash=(Get-FileHash -LiteralPath $dst).Hash
        $lines+="Salt,$rel,$hash,Project-owned Blender 5.3 hard-surface SaltProps157 (2K baked PBR)"
    }
    Set-Content -LiteralPath $csvPath -Value $lines -Encoding utf8
}
Write-Output "Verified $($data.meshes.Count) salt props ($($data.assets.Count) assets)"
