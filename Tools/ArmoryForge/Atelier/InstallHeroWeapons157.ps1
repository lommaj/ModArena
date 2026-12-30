#requires -Version 7.4
param([string]$Stage='C:/MA-Work/Art157_Armory',[switch]$Install)
$ErrorActionPreference='Stop'
$root=(Get-Item "$PSScriptRoot/../../..").FullName
$env:MA_ATELIER=$Stage
$proj="$Stage/Ready/Armory.uproject"
$null=New-Item -Type Directory "$Stage/Ready/Content/Pickups/Armory" -Force
if(!(Test-Path $proj)){
    Set-Content -LiteralPath $proj -Value '{"FileVersion":3,"EngineAssociation":"5.9","Plugins":[{"Name":"PythonScriptPlugin","Enabled":true},{"Name":"EditorScriptingUtilities","Enabled":true}]}' -Encoding utf8
    Copy-Item -LiteralPath "$root/Content/Pickups/Armory/Atelier" -Destination "$Stage/Ready/Content/Pickups/Armory" -Recurse
}
foreach($pass in 0,1){
    $env:MA_VERIFY="$pass"
    & "$HOME/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" $proj -run=pythonscript "-script=$PSScriptRoot/ImportHeroWeapons157.py" -nullrhi -NoSplash -NoLiveCoding -unattended -nop4 -NoMessaging -NoSteam -nosound -DisablePlugins=ModelContextProtocol "-ExecCmds=Interchange.FeatureFlags.Import.FBX 0" "-ABSLOG=$Stage/import$pass.log" *> $null
    if($LASTEXITCODE){throw "Check $Stage/import$pass.log"}
}
if((Get-FileHash "$Stage/hero_staged.json").Hash -ne (Get-FileHash "$Stage/hero_checked.json").Hash){throw 'Hero weapon reload mismatch'}
$data=Get-Content "$Stage/hero_checked.json" -Raw | ConvertFrom-Json -AsHashtable
if($data.meshes.Count -ne 12){throw "Expected 12 hero weapon meshes, got $($data.meshes.Count)"}
if($Install){
    $csvPath="$root/Docs/Art/Armory.csv"
    $rows=Import-Csv -LiteralPath $csvPath
    $map=[ordered]@{}
    foreach($r in $rows){$map[$r.Package]=$r}
    foreach($rel in ($data.assets | Sort-Object -Unique)){
        $src="$Stage/Ready/Content/$rel"
        $dst="$root/Content/$rel"
        $null=New-Item -Type Directory (Split-Path -Parent $dst) -Force
        Copy-Item -LiteralPath $src -Destination $dst -Force
        $hash=(Get-FileHash -LiteralPath $dst).Hash
        $map[$rel]=[pscustomobject]@{
            Source='Armory'
            Package=$rel
            SHA256=$hash
            License='Project-owned Blender 5.3 hard-surface HeroWeapons157 (2K baked PBR)'
        }
    }
    $lines=@('Source,Package,SHA256,License')
    foreach($k in ($map.Keys | Sort-Object)){
        $r=$map[$k]
        $lines+="$($r.Source),$($r.Package),$($r.SHA256),$($r.License)"
    }
    Set-Content -LiteralPath $csvPath -Value $lines -Encoding utf8
}
Write-Output "Verified $($data.meshes.Count) hero weapon meshes ($($data.assets.Count) assets)"
