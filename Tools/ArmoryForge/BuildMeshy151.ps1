#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$OutDir = 'C:\MA-Work\ArmoryMeshy151',
    [string]$EngineRoot = "$HOME\Epic Games\UE_5.9",
    [switch]$SkipImport
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent

if (!(Test-Path -LiteralPath "$OutDir\manifest.json")) {
    throw "Missing $OutDir\manifest.json (run PolishMeshyPBR.py first)."
}
if ($SkipImport) {
    Write-Host "Skipping UE5 import (-SkipImport)."
    return
}

$env:MODARENA_MESHY151_DIR = $OutDir
$ueCmd = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
if (!(Test-Path -LiteralPath $ueCmd)) { throw "UnrealEditor-Cmd.exe not found at $ueCmd" }

$ueLog = "$OutDir\ImportMeshy151-UE5.log"
$ueArgs = @(
    "`"$projectRoot\ModArena.uproject`"",
    '-run=pythonscript',
    "-script=`"$PSScriptRoot\ImportMeshy151.py`"",
    '-nullrhi',
    '-ini:Engine:[/Script/Engine.Engine]:LocalPlayerClassName=/Script/Engine.LocalPlayer',
    '-ExecCmds="Interchange.FeatureFlags.Import.FBX 0"',
    '-NoSplash', '-NoLiveCoding', '-unattended', '-nop4',
    '-NoUBA', '-NoUBALocalExecutor', '-nosound', '-NoMessaging',
    '-MULTIHOME=127.0.0.1', '-DisablePlugins=ModelContextProtocol',
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    "-AbsLog=`"$ueLog`""
)
$p = Start-Process -FilePath $ueCmd -ArgumentList $ueArgs -WorkingDirectory $projectRoot -WindowStyle Hidden -Wait -PassThru -RedirectStandardOutput "$OutDir\ImportMeshy151.out" -RedirectStandardError "$OutDir\ImportMeshy151.err"
Select-String -LiteralPath $ueLog -Pattern 'LogPython: .*(IMPORT_MESHY151|GRIP_L_VALIDATED)|LogPython: Error|Fatal error|Ensure condition' | Select-Object -Last 80 | ForEach-Object { $_.Line }
if ($p.ExitCode -ne 0 -or
    !(Select-String -LiteralPath $ueLog -Quiet -Pattern 'IMPORT_MESHY151_VALIDATED') -or
    !(Select-String -LiteralPath $ueLog -Quiet -Pattern 'GRIP_L_VALIDATED')) {
    throw "ImportMeshy151 UE5 step failed (exit=$($p.ExitCode)). See $ueLog"
}

# Regenerate Docs/Art/Armory.csv SHA256 hashes for Pickups/Armory/ packages
$csvPath = Join-Path $projectRoot 'Docs\Art\Armory.csv'
$priorLicenses = @{}
if (Test-Path -LiteralPath $csvPath) {
    foreach ($existing in (Import-Csv -LiteralPath $csvPath)) {
        if ($existing.Package) { $priorLicenses[$existing.Package] = $existing.License }
    }
}
$manifest = Get-Content -LiteralPath "$OutDir\manifest.json" -Raw | ConvertFrom-Json
$sourceKind = @{}
foreach ($prop in $manifest.PSObject.Properties) {
    $sourceKind[$prop.Name] = [string]$prop.Value.source_kind
}

$armoryRoot = Join-Path $projectRoot 'Content\Pickups\Armory'
$contentRoot = Join-Path $projectRoot 'Content'
$rows = [Collections.Generic.List[object]]::new()
foreach ($file in (Get-ChildItem -LiteralPath $armoryRoot -Recurse -File -Filter '*.uasset' | Sort-Object FullName)) {
    $rel = $file.FullName.Substring($contentRoot.Length + 1).Replace('\', '/')
    $hash = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
    $license = $priorLicenses[$rel]
    if ($rel -match '^Pickups/Armory/Materials/M_Forge_') {
        $license = 'Project-owned Blender 5.3 PBR shader'
    } elseif ($rel -match '^Pickups/Armory/SM_([A-Za-z]+)\.uasset$' -and $sourceKind.ContainsKey($Matches[1])) {
        $k = $sourceKind[$Matches[1]]
        $license = if ($k -eq 'batch151') { 'Project-owned Meshy 7.5 Ultra-4K + Blender 5.3 PBR asset' } else { 'Project-owned Meshy 7.5 + Blender 5.3 PBR asset' }
    } elseif ($rel -match '^Pickups/Armory/T_([A-Za-z]+)_(BaseColor|Metallic|Roughness|Normal)\.uasset$' -and $sourceKind.ContainsKey($Matches[1])) {
        $k = $sourceKind[$Matches[1]]
        $license = if ($k -eq 'batch151') { 'Project-owned Meshy 7.5 Ultra-4K PBR texture' } else { 'Project-owned Meshy 7.5 PBR texture' }
    } elseif ($rel -match '^Pickups/Armory/M_([A-Za-z]+)_(Ion|Signal)\.uasset$' -and $sourceKind.ContainsKey($Matches[1])) {
        $license = 'Project-owned Meshy + Blender 5.3 PBR shader'
    } elseif ([string]::IsNullOrWhiteSpace($license)) {
        $license = 'Project-owned Armory derivative'
    }
    $rows.Add([pscustomobject]@{ Source = 'Armory'; Package = $rel; SHA256 = $hash; License = $license })
}
$rows | Export-Csv -LiteralPath $csvPath -NoTypeInformation -Encoding ascii
(Get-Content -LiteralPath $csvPath) -replace '"', '' | Set-Content -LiteralPath $csvPath -Encoding ascii
Write-Host "Updated $csvPath ($($rows.Count) entries)"

# Regenerate Docs/Art/Grip.csv SHA256 hashes for Rigs/Grip/ packages (now includes SK_Glove_L!)
$gripCsv = Join-Path $projectRoot 'Docs\Art\Grip.csv'
$gripRoot = Join-Path $projectRoot 'Content\Rigs\Grip'
$gripRows = [Collections.Generic.List[object]]::new()
foreach ($file in (Get-ChildItem -LiteralPath $gripRoot -Recurse -File -Filter '*.uasset' | Sort-Object FullName)) {
    $rel = $file.FullName.Substring($contentRoot.Length + 1).Replace('\', '/')
    $hash = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
    $gripRows.Add([pscustomobject]@{ Package = $rel; Source = 'Grip'; SHA256 = $hash })
}
$gripRows | Export-Csv -LiteralPath $gripCsv -NoTypeInformation -Encoding ascii
(Get-Content -LiteralPath $gripCsv) -replace '"', '' | Set-Content -LiteralPath $gripCsv -Encoding ascii
Write-Host "Updated $gripCsv ($($gripRows.Count) entries)"

Write-Host "BuildMeshy151 completed cleanly!"
