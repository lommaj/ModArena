#Requires -Version 7.4
# Windows, local only. Example from the project root
# ./Tools/TestArmoryMaterials158.ps1 -Log C:/MA-Work/Playtests158/PT95/QA03/Game.log -OutputDirectory C:/MA-Work/Tests/Materials95
# Compare one historical collector run with CURRENT disk evidence. Never edit planning or approval records.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Log,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [string]$Checklist = (Join-Path $PSScriptRoot '../Planning/Weapons158.csv'),
    [string]$Library = 'C:/MA-Work',
    [string[]]$AdditionalStages = @()
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$project = (Get-Item -LiteralPath "$PSScriptRoot/..").FullName
$out = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputDirectory)
if ($out.StartsWith("$project\", [StringComparison]::OrdinalIgnoreCase) -or (Test-Path -LiteralPath $out)) {
    throw 'Choose a fresh directory outside the project. Existing reports are never overwritten.'
}
$rows = @(Import-Csv -LiteralPath $Checklist)
$catalog = @($rows | Where-Object Scope -ceq 'Catalog')
$keys = @($catalog.CurrentMesh | Sort-Object -CaseSensitive -Unique)
if ($rows.Count -ne 70 -or $catalog.Count -ne 49 -or $keys.Count -ne 49) {
    throw 'Expected the 70-row 1.5.8 plan with 49 distinct catalog receivers.'
}

# Only read collector evidence from this exact completed automation test.
$logText = Get-Content -Raw -LiteralPath $Log
$start = 'Test Started. Name={ArmoryFilm} Path={ModArena.Gear.ArmoryFilm}'
$finish = 'Test Completed. Result={Success} Name={ArmoryFilm} Path={ModArena.Gear.ArmoryFilm}'
$begin = $logText.IndexOf($start, [StringComparison]::Ordinal)
$end = $logText.IndexOf($finish, [StringComparison]::Ordinal)
$commands = [regex]::Matches($logText, '(?m)^LogInit: Command Line: .*$')
if ($begin -lt 0 -or $end -le $begin -or $begin -ne $logText.LastIndexOf($start, [StringComparison]::Ordinal) -or
    $commands.Count -ne 1 -or $commands[0].Value -cnotmatch '\s-ArmoryReferenceViews(\s|$)' -or
    $logText.Substring(0,$begin) -cnotmatch 'LogNetVersion: Set ProjectVersion to 1\.5\.8\. Version Checksum') {
    throw 'Use one successful 1.5.8 ArmoryFilm log with -ArmoryReferenceViews.'
}
$live = @{}
$captures = @{}
$pending = ''
foreach ($line in $logText.Substring($begin,$end-$begin).Split([char]10)) {
    if ($line -cmatch 'ARMORY_TEXTURES') {
        if ($pending -or $line -cnotmatch 'LogTemp: Display: ARMORY_TEXTURES item=(/Game/\S+) maps=(\d+) minWidth=(\d+) incomplete=(\d+)\s*$') {
            throw "Unpaired or invalid texture evidence $line"
        }
        $pending = $Matches[1]
        if ($pending -cnotin $keys -or $live.ContainsKey($pending)) { throw "Unknown or duplicate collector $pending" }
        $live[$pending] = [pscustomobject]@{ Maps=[int]$Matches[2]; Width=[int]$Matches[3]; Incomplete=[int]$Matches[4] }
    }
    if ($line -cmatch 'Tracing Screenshot "(SM_\w+)" taken with size:') {
        $capture = $Matches[1]
        if ($captures.ContainsKey($capture)) { throw "Duplicate capture for $capture" }
        $captures[$capture] = $true
        if ($pending -and ($pending.Split('/')[-1] -cne $capture)) { throw "Wrong capture for $pending" }
        $pending = ''
    }
}
if ($pending) { throw "Missing capture for $pending" }

# Inspect every RGB texel, ignoring alpha and row padding. No sampling or image conversion on disk.
Add-Type -AssemblyName System.Drawing
if (-not ('ArmoryRgb158' -as [type])) {
    Add-Type -CompilerOptions '/optimize+' -TypeDefinition @'
using System;
public static class ArmoryRgb158 {
    public static int[] Range(byte[] b, int offset, int w, int h, int pitch, int channels) {
        int[] v={255,0,255,0,255,0};
        for(int y=0;y<h;y++){
            int p=offset+y*pitch;
            for(int x=0;x<w;x++,p+=channels){
                int r=b[p+2],g=b[p+1],blue=b[p];
                if(r<v[0]) v[0]=r; if(r>v[1]) v[1]=r;
                if(g<v[2]) v[2]=g; if(g>v[3]) v[3]=g;
                if(blue<v[4]) v[4]=blue; if(blue>v[5]) v[5]=blue;
            }
        }
        return v;
    }
}
'@
}
function Get-SourceRange([string]$Path) {
    if ($Path.EndsWith('.tga',[StringComparison]::OrdinalIgnoreCase)) {
        $bytes = [IO.File]::ReadAllBytes($Path)
        if ($bytes[1] -or $bytes[2] -ne 2 -or $bytes[16] -notin 24,32) { throw "Unsupported TGA format $Path" }
        $w = [BitConverter]::ToUInt16($bytes,12)
        $h = [BitConverter]::ToUInt16($bytes,14)
        $channels = $bytes[16]/8
        $rgb = [ArmoryRgb158]::Range($bytes,18+$bytes[0],$w,$h,$w*$channels,$channels)
    } else {
        $bitmap = [Drawing.Bitmap]::new($Path)
        try {
            $w = $bitmap.Width
            $h = $bitmap.Height
            $lock = $bitmap.LockBits([Drawing.Rectangle]::new(0,0,$w,$h), 'ReadOnly', 'Format24bppRgb')
            try {
                $bytes = [byte[]]::new($lock.Stride*$h)
                [Runtime.InteropServices.Marshal]::Copy($lock.Scan0,$bytes,0,$bytes.Length)
                $rgb = [ArmoryRgb158]::Range($bytes,0,$w,$h,$lock.Stride,3)
            } finally { $bitmap.UnlockBits($lock) }
        } finally { $bitmap.Dispose() }
    }
    $constant = @(foreach ($i in 0,1,2) { if ($rgb[2*$i] -eq $rgb[2*$i+1]) { 'RGB'[$i] } })
    [pscustomobject]@{Size="$($w)x$h"; Ranges=($rgb -join ','); Constant=($constant -join '')}
}

# A mesh can have several old bakes under the same name. Match the current package bytes first.
$stages = @(
    foreach ($dir in (Get-ChildItem -LiteralPath $Library -Directory)) {
        $dir.FullName
        if (Test-Path -LiteralPath "$($dir.FullName)/Polish") { "$($dir.FullName)/Polish" }
    }
    if (Test-Path -LiteralPath "$Library/StudioTests") {
        Get-ChildItem -LiteralPath "$Library/StudioTests" -File -Recurse -Filter '*_verified.json' | ForEach-Object DirectoryName
    }
    $AdditionalStages
)
$manifests = @{}
foreach ($stage in ($stages | Sort-Object -Unique)) {
    foreach ($name in 'rig_verified.json','sleeve_verified.json','sleeve_installed.json') {
        $file = Join-Path $stage $name
        if (!(Test-Path -LiteralPath $file -PathType Leaf)) { continue }
        $manifest = Get-Content -Raw -LiteralPath $file | ConvertFrom-Json -AsHashtable
        foreach ($key in $manifest.packages.Keys -cmatch '^Pickups/Armory/SM_\w+\.uasset$') {
            $manifests[$key] += @([pscustomobject]@{File=$file; Dir=$stage; Data=$manifest})
        }
    }
}
$hashes = @{}
function Get-LocalHash([string]$Path) {
    if (!$hashes.ContainsKey($Path)) {
        $hashes[$Path] = if (Test-Path -LiteralPath $Path -PathType Leaf) { (Get-FileHash -LiteralPath $Path).Hash } else { 'missing' }
    }
    $hashes[$Path]
}
function Get-PackageFile([string]$Package) {
    if ($Package -cnotmatch '^/Game/(\w+/)+\w+$') { throw "Invalid game package $Package" }
    "$project/Content/$($Package.Substring(6)).uasset"
}
function Find-Install([string]$Mesh) {
    $key = $Mesh.Substring(6)+'.uasset'
    if (!$manifests.ContainsKey($key)) { return }
    $sha = Get-LocalHash (Get-PackageFile $Mesh)
    $best = $null
    foreach ($candidate in $manifests[$key]) {
        $v = $candidate.Data
        if ($v.packages[$key] -ne $sha) { continue }
        $issues = @(
            foreach ($table in 'packages','dependencies','inputs') {
                foreach ($entry in $v[$table].GetEnumerator()) {
                    $base = if ($table -eq 'inputs') { $candidate.Dir } else { "$project/Content" }
                    if ((Get-LocalHash "$base/$($entry.Key)") -ne $entry.Value) { "$table/$($entry.Key)" }
                }
            }
        )
        if (!$best -or $issues.Count -lt $best.Issues.Count) {
            $best = [pscustomobject]@{File=$candidate.File; Dir=$candidate.Dir; Issues=$issues; Data=$v}
        }
    }
    $best
}

# Name strings in uncooked packages are static leads. Follow material overrides before parent
# defaults so M_AF_HeroPBR's fallback BFG textures do not get attributed to every new instance.
$references = @{}
function Get-PackageRefs([string]$Package) {
    if (!$references.ContainsKey($Package)) {
        $file = Get-PackageFile $Package
        $references[$Package] = @()
        if (Test-Path -LiteralPath $file -PathType Leaf) {
            $data = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($file))
            $references[$Package] = @([regex]::Matches($data,'/Game/(?:\w+/)+(?:MI|M|T)_\w+') |
                ForEach-Object Value | Where-Object { $_ -cne $Package } | Sort-Object -Unique)
        }
    }
    $references[$Package]
}
function Get-TextureRefs([string]$Material, [string[]]$Trail=@()) {
    if ($Material -cin $Trail) { throw "Material reference cycle $Material" }
    $refs = @(Get-PackageRefs $Material)
    $direct = @($refs -cmatch '/T_')
    if ($direct.Count) { return $direct }
    foreach ($parent in $refs -cmatch '/M(I)?_') { Get-TextureRefs $parent ($Trail+$Material) }
}

$maps = @{}
function Get-MapEvidence([string]$Package, $Install) {
    if ($maps.ContainsKey($Package)) { return $maps[$Package] }
    $file = Get-PackageFile $Package
    $entry = [pscustomobject]@{
        Texture=$Package; PackageSHA256=Get-LocalHash $file; ImportFile=''; ImportMD5=''
        Source=''; SourceSHA256=''; Status='Package missing'; Size=''; RGBMinMax=''; ConstantChannels=''
    }
    $maps[$Package] = $entry
    if ($entry.PackageSHA256 -eq 'missing') { return $entry }
    $stream = [IO.File]::OpenRead($file)
    try {
        $head = [byte[]]::new(65536)
        $data = [Text.Encoding]::ASCII.GetString($head,0,$stream.Read($head,0,$head.Length))
    } finally { $stream.Dispose() }
    $entry.Status = 'No import hash'
    if ($data -cnotmatch '"RelativeFilename"\s*:\s*"([^"]+)"[^}]+?"FileMD5"\s*:\s*"([a-fA-F0-9]{32})"') { return $entry }
    $entry.ImportFile = $Matches[1]
    $entry.ImportMD5 = $Matches[2]
    $leaf = [IO.Path]::GetFileName($entry.ImportFile)
    $candidates = @(
        if ($Install) {
            if ($leaf -cmatch '_(BaseColor|Normal|ORM|Emissive)\.png$') { "$($Install.Dir)/textures/$($Matches[1]).png" }
            "$($Install.Dir)/$($Install.Data.ready)/Sources/$leaf"
        }
        if ($leaf -cmatch '^T_AF_.*\.tga$') { "$Library/Atelier153Final/Textures/$leaf"; "$Library/Atelier153/Textures/$leaf" }
        if ($entry.ImportFile -cmatch '^D:/MA/(\w+/Textures/\w+\.(png|tga))$') { "$Library/$($Matches[1])" }
        foreach ($dir in $AdditionalStages) { "$dir/Textures/$leaf"; "$dir/Ready/Sources/$leaf" }
    )
    $entry.Status = 'No local source found'
    foreach ($candidate in $candidates) {
        if (!(Test-Path -LiteralPath $candidate -PathType Leaf)) { continue }
        # Unreal's import metadata uses MD5. Record independent SHA-256 for the matched file too.
        if ((Get-FileHash -LiteralPath $candidate -Algorithm MD5).Hash -ne $entry.ImportMD5) {
            $entry.Status = 'Source checksum mismatch'
            continue
        }
        $entry.Source = (Get-Item -LiteralPath $candidate).FullName
        $entry.SourceSHA256 = Get-LocalHash $candidate
        $sample = Get-SourceRange $candidate
        $entry.Size = $sample.Size
        $entry.RGBMinMax = $sample.Ranges
        $entry.ConstantChannels = $sample.Constant
        $entry.Status = 'Import matched'
        break
    }
    $entry
}

$legacy = 'SM_Tide','SM_Nova','SM_Loop','SM_Needle','SM_Nexus','SM_Crown','SM_Spark','SM_Wave','SM_SaltPrism'
$index = 0
$inventory = foreach ($row in $rows) {
    ++$index
    $mesh = $row.CurrentMesh
    $name = $mesh.Split('/')[-1]
    $action = $row.MovingPartMesh
    $bodyRefs = @(Get-PackageRefs $mesh | Where-Object { $_ -cmatch '/M(I)?_' })
    $actionRefs = @(if ($action) { Get-PackageRefs $action | Where-Object { $_ -cmatch '/M(I)?_' } })
    $materials = @(($bodyRefs+$actionRefs) | Sort-Object -Unique)
    $install = Find-Install $mesh
    $textures = @(foreach ($mat in $materials) { Get-TextureRefs $mat })
    $evidence = @(foreach ($tex in ($textures | Sort-Object -Unique)) { Get-MapEvidence $tex $install })
    $matched = @($evidence | Where-Object Status -ceq 'Import matched')
    $flat = @($matched | Where-Object ConstantChannels -ceq 'RGB' | ForEach-Object Texture)
    $constantORM = @($matched | Where-Object { $_.ConstantChannels -and $_.Texture.EndsWith('_ORM') } | ForEach-Object ConstantChannels)
    $pack = if ($materials -cmatch '/Hero157/MI_AF_Hero_') { 'Hero157' }
        elseif ($materials -cmatch '/\w+158/MI_AF_Hero_') { 'Rig158' }
        elseif ($materials -cmatch '/Salt/Props/Materials/') { 'Salt props' }
        elseif ($materials -cmatch '/Relay/Crew/Materials/') { 'Relay shared and decals' }
        elseif ($textures -cmatch '/T_AF_') { 'Atelier shared tiles' }
        else { 'Unidentified' }
    $collector = $live[$mesh]
    $binding = if ($row.Scope -cne 'Catalog') {
        if ($collector) { 'Shared mesh only' } else { 'Outside collector' }
    } elseif (!$collector) { 'Missing record' }
    elseif ($collector.Incomplete -or $collector.Maps -lt 4 -or
            ($name -cin $legacy -and $collector.Width -lt 512) -or
            ($name -cnotin $legacy -and ($collector.Maps -ne 4 -or $collector.Width -lt 2048)) -or
            ($name -ceq 'SM_LanceSleeve' -and $collector.Width -ne 4096)) { 'Residency gap' }
    else { 'Collector observed' }
    $notes = @(
        if ($binding -ne 'Collector observed') { $binding }
        if (!$bodyRefs.Count) { 'No receiver material refs' }
        if ($action -and !$actionRefs.Count) { 'No action material refs' }
        if ($pack -eq 'Atelier shared tiles') { 'Shared tiles, check texel scale and wear' }
        if ($pack -eq 'Unidentified' -or !$evidence.Count) { 'Unresolved pack' }
        if ($pack -in 'Rig158','Hero157','Salt props') {
            foreach ($mapRole in 'BaseColor','Normal','ORM','Emissive') {
                if (@($evidence | Where-Object { $_.Texture.EndsWith("_$mapRole") }).Count -ne 1) { "Check $mapRole assignment" }
            }
        }
        if (!$install) { 'No matching rig manifest' }
        elseif ($install.Issues.Count) { 'Manifest mismatches' }
        if ($matched.Count -ne $evidence.Count) { 'Source pixels unchecked for some maps' }
        if ($flat.Count) { 'Check constant RGB map intent' }
        if ($constantORM.Count) { 'Check constant ORM channel intent' }
    )
    [pscustomobject]@{
        Row=$index; Batch=$row.Batch; Scope=$row.Scope; Mode=$row.Mode; Design=$row.Design
        CurrentMesh=$mesh; MovingPartMesh=$action; TextureTarget=$row.TextureTarget
        LiveEvidence=$binding
        CollectorBindings=if ($collector) { $collector.Maps }
        CollectorMinResidentWidth=if ($collector) { $collector.Width }
        CollectorIncomplete=if ($collector) { $collector.Incomplete }
        Pack=$pack; StaticTextures=$evidence.Count; ImportMatches=$matched.Count
        SourceSizes=(@($matched | ForEach-Object Size | Sort-Object -Unique) -join '|')
        FlatRGB=($flat -join '|'); ConstantORM=($constantORM -join '|')
        Manifest=if ($install) { $install.File }
        ManifestMismatches=if ($install) { $install.Issues -join '|' }
        ReceiverSHA256=Get-LocalHash (Get-PackageFile $mesh)
        ActionSHA256=if ($action) { Get-LocalHash (Get-PackageFile $action) }
        ReceiverMaterials=($bodyRefs -join '|'); ActionMaterials=($actionRefs -join '|')
        TexturePackages=(@($evidence | ForEach-Object Texture) -join '|')
        FollowUp=($notes -join ' | ')
        Unassessed='Live slots per part, UV and mip quality, moving and world views, bright and dim gameplay, independent and player review'
    }
}
$catalogInventory = @($inventory | Where-Object Scope -ceq 'Catalog')
$allMaps = @($maps.Values | Sort-Object Texture)
$checked = @($allMaps | Where-Object Status -ceq 'Import matched')
$exact = @($inventory | Where-Object { $_.Manifest -and !$_.ManifestMismatches } | Sort-Object CurrentMesh -Unique)
$summary = @(
    'ModArena 1.5.8 material inventory'
    "Log $((Get-Item -LiteralPath $Log).FullName) SHA256 $(Get-LocalHash $Log)"
    "Plan $((Get-Item -LiteralPath $Checklist).FullName) SHA256 $(Get-LocalHash $Checklist)"
    "Project $project"
    "Library $Library, additional stages $($AdditionalStages -join ', ')"
    "$($inventory.Count) rows, $($catalogInventory.Count) catalog assemblies"
    foreach ($group in ($inventory | Group-Object LiveEvidence)) { "$($group.Name) = $($group.Count)" }
    foreach ($group in ($catalogInventory | Group-Object Pack)) { "Catalog $($group.Name) = $($group.Count)" }
    foreach ($group in ($catalogInventory | Group-Object CollectorMinResidentWidth)) { "Min resident px $($group.Name) = $($group.Count)" }
    "Distinct current rig manifests matching all listed packages, dependencies and inputs = $($exact.Count)"
    "Import-matched source images measured = $($checked.Count) of $($allMaps.Count) distinct static texture references"
    foreach ($group in ($allMaps | Where-Object Status -ne 'Import matched' | Group-Object Status)) {
        "$($group.Name) = $($group.Count)"
    }
    foreach ($m in $checked) {
        if ($m.ConstantChannels -eq 'RGB') { "Uniform RGB $($m.Texture) [$($m.RGBMinMax)]" }
        elseif ($m.Texture.EndsWith('_ORM') -and $m.ConstantChannels) { "Uniform ORM channels $($m.ConstantChannels) $($m.Texture)" }
    }
    foreach ($d in ($checked | Group-Object SourceSHA256 | Where-Object Count -gt 1)) { "Identical source bytes $($d.Group.Texture -join ', ')" }
    ''
    'Scope and open checks for every row'
    'Collector evidence counts Atelier texture uses across eye-attached collector materials, including repeated bindings.'
    'A shared mesh row inherits only the catalog measurement. Test its separate loadout and each noncatalog use directly.'
    'Capture names come from the log. No images were assessed. The log cannot identify exact textures or attest current disk hashes.'
    'Static references come from uncooked package names. Instance references take priority over parent defaults. A material slot may be unused or overridden at runtime.'
    'Source checks use Unreal import MD5 and 8-bit RGB extrema across the full atlas, including padding. A constant map may be intentional. Variation alone does not establish visible detail.'
    'RGBMinMax order is Rmin,Rmax,Gmin,Gmax,Bmin,Bmax. Packed ORM channels carry occlusion, roughness and metallic.'
    'Missing files refer only to the searched local stages. AdditionalStages accepts other install roots with Textures or Ready/Sources.'
    'Still required where applicable: verify live action and auxiliary slots, UVs, mip transitions, grip and clothing, pickups, movement, bright and dim gameplay, independent review and player decision.'
    'No planning or approval status changes.'
)
New-Item -ItemType Directory -Path $out | Out-Null
$inventory | Export-Csv -LiteralPath "$out/Inventory.csv" -Encoding utf8BOM -NoClobber
$allMaps | Export-Csv -LiteralPath "$out/Textures.csv" -Encoding utf8BOM -NoClobber
$summary | Out-File -LiteralPath "$out/Summary.txt" -Encoding utf8 -NoClobber
$summary
