#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$Blender,
    [string]$OutDir = 'C:\MA-Work\ArmoryPBR',
    [string]$EngineRoot = "$HOME\Epic Games\UE_5.9",
    [switch]$SkipImport,
    [switch]$SkipRenders,
    [switch]$SkipBlender
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent

if (!$Blender) {
    $candidates = @(
        (Get-Command blender.exe, blender-launcher.exe -ErrorAction SilentlyContinue | Select-Object -First 1).Source,
        'C:\Program Files\Blender Foundation\Blender 5.3\blender.exe',
        'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe',
        'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe',
        'C:\Program Files\Blender Foundation\Blender 4.5\blender.exe',
        'C:\Program Files\Blender Foundation\Blender 4.3\blender.exe'
    ) | Where-Object { $_ -and (Test-Path -LiteralPath $_) }
    $Blender = $candidates | Select-Object -First 1
}
if (!$Blender) { throw 'Blender executable not found (pass -Blender <path>).' }

Write-Host "Using Blender: $Blender"
foreach ($sub in 'temp','config','cache','scripts','datafiles') {
    $null = New-Item -ItemType Directory -Path "$OutDir\$sub" -Force
}

$env:TMP = "$OutDir\temp"
$env:TEMP = "$OutDir\temp"
$env:BLENDER_USER_CONFIG = "$OutDir\config"
$env:BLENDER_USER_SCRIPTS = "$OutDir\scripts"
$env:BLENDER_USER_DATAFILES = "$OutDir\datafiles"
$env:BLENDER_USER_RESOURCES = $OutDir
$env:PYTHONDONTWRITEBYTECODE = '1'

if (!$SkipBlender) {
    $bArgs = @(
        '--background', '--factory-startup', '--offline-mode', '--disable-autoexec',
        '--python-exit-code', '7',
        '--python', "$PSScriptRoot\ForgePBR.py",
        '--', $OutDir
    )
    if ($SkipRenders) { $bArgs += 'skip_renders' }

    $blenderLog = "$OutDir\ForgePBR-Blender.log"
    $info = [Diagnostics.ProcessStartInfo]::new($Blender)
    $info.WorkingDirectory = $OutDir
    $info.UseShellExecute = $false
    $info.WindowStyle = 'Hidden'
    $info.CreateNoWindow = $true
    $info.RedirectStandardOutput = $true
    $info.RedirectStandardError = $true
    foreach ($k in 'TMP','TEMP') { $info.Environment[$k] = "$OutDir\temp" }
    foreach ($k in 'CONFIG','SCRIPTS','DATAFILES') { $info.Environment["BLENDER_USER_$k"] = "$OutDir\$($k.ToLower())" }
    $info.Environment['BLENDER_USER_RESOURCES'] = $OutDir
    $info.Environment['PYTHONDONTWRITEBYTECODE'] = '1'
    foreach ($arg in $bArgs) { $info.ArgumentList.Add($arg) }
    $bp = [Diagnostics.Process]::Start($info)
    $bo = $bp.StandardOutput.ReadToEndAsync()
    $be = $bp.StandardError.ReadToEndAsync()
    $bp.WaitForExit()
    [IO.File]::WriteAllText($blenderLog, $bo.Result + [Environment]::NewLine + $be.Result)
    $pyLog = "$OutDir\ForgePBR.log"
    if ($bp.ExitCode -ne 0 -or !(Test-Path -LiteralPath $pyLog) -or !(Select-String -LiteralPath $pyLog -Quiet -Pattern 'FORGE_PBR_READY')) {
        if (Test-Path -LiteralPath $pyLog) { Get-Content -LiteralPath $pyLog -Tail 40 }
        else { Get-Content -LiteralPath $blenderLog -Tail 40 }
        throw "ForgePBR Blender step failed (exit=$($bp.ExitCode)). See $pyLog"
    }
    Select-String -LiteralPath $pyLog -Pattern '^(FORGE_PBR|RENDERED)' | ForEach-Object { $_.Line }
}

if ($SkipImport) {
    Write-Host "Skipping UE5 import (-SkipImport). Outputs in $OutDir"
    return
}

$env:MODARENA_FORGE_PBR_DIR = $OutDir
$ueCmd = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
if (!(Test-Path -LiteralPath $ueCmd)) { throw "UnrealEditor-Cmd.exe not found at $ueCmd" }

$ueLog = "$OutDir\ImportPBR-UE5.log"
$ueArgs = @(
    "`"$projectRoot\ModArena.uproject`"",
    '-run=pythonscript',
    "-script=`"$PSScriptRoot\ImportPBR.py`"",
    '-nullrhi',
    '-ini:Engine:[/Script/Engine.Engine]:LocalPlayerClassName=/Script/Engine.LocalPlayer',
    '-ExecCmds="Interchange.FeatureFlags.Import.FBX 0"',
    '-NoSplash', '-NoLiveCoding', '-unattended', '-nop4',
    '-NoUBA', '-NoUBALocalExecutor', '-nosound', '-NoMessaging',
    '-MULTIHOME=127.0.0.1', '-DisablePlugins=ModelContextProtocol',
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    "-AbsLog=`"$ueLog`""
)
$p = Start-Process -FilePath $ueCmd -ArgumentList $ueArgs -WorkingDirectory $projectRoot -WindowStyle Hidden -Wait -PassThru -RedirectStandardOutput "$OutDir\ImportPBR.out" -RedirectStandardError "$OutDir\ImportPBR.err"
Select-String -LiteralPath $ueLog -Pattern 'LogPython: .*IMPORT_PBR|LogPython: Error|Fatal error|Ensure condition' | Select-Object -Last 60 | ForEach-Object { $_.Line }
if ($p.ExitCode -ne 0 -or !(Select-String -LiteralPath $ueLog -Quiet -Pattern 'IMPORT_PBR_VALIDATED')) {
    throw "ImportPBR UE5 step failed (exit=$($p.ExitCode)). See $ueLog"
}

# Regenerate Docs/Art/Armory.csv SHA256 hashes for Pickups/Armory/ packages
# Preserve existing License labels for unchanged assets (Meshy textures, Modern Strike, Reloads, Rime/Surge).
$csvPath = Join-Path $projectRoot 'Docs\Art\Armory.csv'
$priorLicenses = @{}
if (Test-Path -LiteralPath $csvPath) {
    foreach ($existing in (Import-Csv -LiteralPath $csvPath)) {
        if ($existing.Package) { $priorLicenses[$existing.Package] = $existing.License }
    }
}
$rebuiltSet = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$manifest = Get-Content -LiteralPath "$OutDir\manifest.json" -Raw | ConvertFrom-Json
foreach ($prop in $manifest.PSObject.Properties) { [void]$rebuiltSet.Add($prop.Name) }

$armoryRoot = Join-Path $projectRoot 'Content\Pickups\Armory'
$contentRoot = Join-Path $projectRoot 'Content'
$rows = [Collections.Generic.List[object]]::new()
foreach ($file in (Get-ChildItem -LiteralPath $armoryRoot -Recurse -File -Filter '*.uasset' | Sort-Object FullName)) {
    $rel = $file.FullName.Substring($contentRoot.Length + 1).Replace('\', '/')
    $hash = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
    $license = $priorLicenses[$rel]
    if ($rel -match '^Pickups/Armory/Materials/M_Forge_') {
        $license = 'Project-owned original Blender 5.3 PBR shader'
    } elseif ($rel -match '^Pickups/Armory/SM_([A-Za-z]+)\.uasset$' -and $rebuiltSet.Contains($Matches[1])) {
        $license = 'Project-owned original Blender 5.3 PBR asset'
    } elseif ($rel -match '^Pickups/Armory/M_([A-Za-z]+)_(Ion|Signal)\.uasset$' -and $rebuiltSet.Contains($Matches[1])) {
        $license = 'Project-owned original Blender 5.3 PBR shader'
    } elseif ([string]::IsNullOrWhiteSpace($license)) {
        $license = 'Project-owned Armory derivative'
    }
    $rows.Add([pscustomobject]@{ Source = 'Armory'; Package = $rel; SHA256 = $hash; License = $license })
}
$rows | Export-Csv -LiteralPath $csvPath -NoTypeInformation -Encoding ascii
(Get-Content -LiteralPath $csvPath) -replace '"', '' | Set-Content -LiteralPath $csvPath -Encoding ascii
Write-Host "Updated $csvPath ($($rows.Count) entries)"
Write-Host "BuildPBR completed cleanly!"
