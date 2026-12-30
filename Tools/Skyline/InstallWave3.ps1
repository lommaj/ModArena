#requires -Version 7.4
param(
    [string]$Stage = 'C:/MA-Work/Art157_W3_Stage',
    [string[]]$Targets = @(),
    [switch]$Install
)
$ErrorActionPreference = 'Stop'
$root = (Get-Item "$PSScriptRoot/../..").FullName
$env:MA_ATELIER = $Stage
if ($Targets.Count -gt 0) {
    $env:MA_TARGETS = ($Targets -join ',')
} else {
    Remove-Item Env:MA_TARGETS -ErrorAction SilentlyContinue
}
$proj = "$Stage/Ready/Armory.uproject"
$null = New-Item -Type Directory "$Stage/Ready/Content/Foundry" -Force
if (!(Test-Path $proj)) {
    Set-Content -LiteralPath $proj -Value '{"FileVersion":3,"EngineAssociation":"5.9","Plugins":[{"Name":"PythonScriptPlugin","Enabled":true},{"Name":"EditorScriptingUtilities","Enabled":true}]}' -Encoding utf8
}
$skyReady = "$Stage/Ready/Content/Foundry/Skyline"
if (Test-Path $skyReady) { Remove-Item $skyReady -Recurse -Force }
Copy-Item -LiteralPath "$root/Content/Foundry/Skyline" -Destination $skyReady -Recurse

foreach ($pass in 0, 1) {
    $env:MA_VERIFY = "$pass"
    & "$HOME/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" $proj -run=pythonscript "-script=$PSScriptRoot/ReimportWave3.py" -nullrhi -NoSplash -NoLiveCoding -unattended -nop4 -NoMessaging -NoSteam -nosound -DisablePlugins=ModelContextProtocol "-ExecCmds=Interchange.FeatureFlags.Import.FBX 0" "-ABSLOG=$Stage/wave3_import$pass.log" *> $null
    if ($LASTEXITCODE) { throw "Check $Stage/wave3_import$pass.log" }
}
if ((Get-FileHash "$Stage/wave3_staged.json").Hash -ne (Get-FileHash "$Stage/wave3_checked.json").Hash) {
    throw 'Wave 3 Skyline reload mismatch'
}
$data = Get-Content "$Stage/wave3_checked.json" -Raw | ConvertFrom-Json
$names = @($data.PSObject.Properties.Name | Sort-Object)
if ($Targets.Count -gt 0 -and $names.Count -ne $Targets.Count) {
    throw "Expected $($Targets.Count) targets, got $($names.Count)"
}
if ($Install) {
    $csvPath = "$root/Docs/Art/Skyline.csv"
    $hashes = @{}
    foreach ($label in $names) {
        $rel = "Foundry/Skyline/$label.uasset"
        $src = "$Stage/Ready/Content/$rel"
        $dst = "$root/Content/$rel"
        Copy-Item -LiteralPath $src -Destination $dst -Force
        $hashes[$rel] = (Get-FileHash -LiteralPath $dst -Algorithm SHA256).Hash
    }
    $lines = [System.Collections.Generic.List[string]]::new()
    $seen = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($line in (Get-Content -LiteralPath $csvPath -Encoding utf8)) {
        if ([string]::IsNullOrWhiteSpace($line)) { continue }
        $parts = $line -split ',', 4
        if ($parts.Count -eq 4 -and $hashes.ContainsKey($parts[1])) {
            $lines.Add("$($parts[0]),$($parts[1]),$($hashes[$parts[1]]),$($parts[3])")
            $null = $seen.Add($parts[1])
        } else {
            $lines.Add($line)
        }
    }
    foreach ($rel in ($hashes.Keys | Sort-Object)) {
        if (!$seen.Contains($rel)) {
            $lines.Add("Skyline,$rel,$($hashes[$rel]),Project-owned Blender 5.3 Skyline map architecture & procedural materials (MIT, Tools/Skyline)")
        }
    }
    [System.IO.File]::WriteAllText($csvPath, ($lines -join "`n") + "`n", [System.Text.UTF8Encoding]::new($false))
}
Write-Output "Verified $($names.Count) Wave 3 Skyline meshes: $($names -join ', ')"
