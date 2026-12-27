#Requires -Version 7.0
# Static coverage only. No editor, asset import, network access or checklist updates.
[CmdletBinding()]
param(
    [string]$Checklist = (Join-Path $PSScriptRoot '../Planning/Weapons158.csv'),
    [switch]$RequireSurfaceApproval
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$root = Split-Path $PSScriptRoot
$source = Join-Path $root 'Source/ModArena'
$rows = @(Import-Csv -LiteralPath $Checklist)
if (!$rows.Count) { throw 'Empty weapon checklist' }
$surfaceFields = 'TextureEvidence','BrightGameplay','DimGameplay','IndependentFidelity','SurfaceApproval'
$columns = $rows[0].PSObject.Properties.Name
foreach ($column in @('TextureTarget','FinalAdversarialReview','PlayerApproval') + $surfaceFields) {
    if ($column -cnotin $columns) { throw "Missing checklist column $column" }
}
$records = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$targets = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$approved = 0
foreach ($row in $rows) {
    $key = "$($row.Mode) / $($row.Design)"
    if ([string]::IsNullOrWhiteSpace($row.TextureTarget) -or $row.TextureTarget.Trim() -in 'Pending','N/A' -or
        !$targets.Add($row.TextureTarget.Trim())) { throw "Missing or repeated texture target for $key" }
    $build = ''
    foreach ($field in $surfaceFields) {
        $value = $row.$field
        if ($value -ceq 'Pending') { continue }
        $prefix = switch ($field) {
            'IndependentFidelity' { '(?:Pass|Return) ' }
            'SurfaceApproval' { '(?:Approved|Returned) ' }
            default { '' }
        }
        $pattern = '^' + $prefix + '(PT([1-9][0-9]*) [a-f0-9]{7,40}) ([a-zA-Z0-9][a-zA-Z0-9._-]*)$'
        if ($value -cnotmatch $pattern -or [int]$Matches[2] -lt 75 -or $Matches[3] -in 'Pending','TBD','None') {
            throw "Invalid $field evidence for $key"
        }
        if ($build -and $build -cne $Matches[1]) { throw "Mixed surface revisions for $key" }
        $build = $Matches[1]
        if (!$records.Add($Matches[3])) { throw "Reused $field evidence ID for $key" }
        if ($row.TextureEvidence -ceq 'Pending') { throw "Missing authored texture evidence for $key" }
    }
    if ($row.IndependentFidelity -cne 'Pending' -and 'Pending' -cin @($row.BrightGameplay,$row.DimGameplay)) {
        throw "Both gameplay lighting comparisons required for $key"
    }
    if ($row.SurfaceApproval -cne 'Pending' -and $row.IndependentFidelity -cnotlike 'Pass *') {
        throw "Independent fidelity pass required before player review for $key"
    }
    if ($row.SurfaceApproval -clike 'Approved *') { ++$approved }
}
$relay = 'Squad Fortress / Relay'
$salt = 'Modern Strike'
$modes = @{
    Base='Arena'; Circuit='Unreal Shooter / Circuit'; Salt=$salt; Relay=$relay; RelaySidearmsArr=$relay
    Beam='Instagib'; Freeze='Freeze'; InstaFreeze='InstaFreeze'; Surge='Surge'
}
$catalogBatches = @{
    Beam=1; InstaFreeze=1; Base=2; Circuit=3; Salt=4; Relay=5; RelaySidearmsArr=5; Freeze=6; Surge=6
}
$packages = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
$checked = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)

function Test-WeaponPackage([string]$Package) {
    if (!$packages.Add($Package)) { return }
    $file = Join-Path $root ($Package.Replace('/Game/', 'Content/') + '.uasset')
    $reader = [IO.BinaryReader]::new([IO.File]::OpenRead($file))
    try {
        if ($reader.ReadUInt32() -ne 0x9E2A83C1u) { throw "Invalid Unreal package header at $file" }
    } finally { $reader.Dispose() }
}

function Test-ReviewRow($Mode, $Design, $Scope, $Mesh, $Action = '', [int]$Batch = 6) {
    $key = "$Mode / $Design"
    $match = @($rows | Where-Object { $_.Mode -ceq $Mode -and $_.Design -ceq $Design })
    if ($match.Count -ne 1 -or !$checked.Add($key)) { throw "Expected exactly one review row for $key" }
    $row = $match[0]
    if ($row.Batch -cne [string]$Batch) { throw "Expected batch $Batch for $key, found $($row.Batch)" }
    if ($row.Scope -cne $Scope -or $row.CurrentMesh -cne $Mesh -or $row.MovingPartMesh -cne $Action) {
        throw "Check $key against $Scope, $Mesh and '$Action'"
    }
    Test-WeaponPackage $Mesh
    if ($Action) { Test-WeaponPackage $Action }
}

# Read both ordinary initializers and CircuitRow calls. Keep the release counts as
# independent expectations so a new array or a parser mismatch requires review.
$catalog = Get-Content "$source/ArenaCatalog.cpp" -Raw
$titles = @{}
# Multiple forms can share a displayed name (Beam and Sleeve are both railguns).
foreach ($m in [regex]::Matches($catalog,'(?:case EForm::(\w+):\s*)+Title=[^;]*TEXT\("([^"]+)"\)\s*;')) {
    foreach ($form in $m.Groups[1].Captures) { $titles[$form.Value] = $m.Groups[2].Value }
}
$arrays = [regex]::Matches($catalog,'(?s)const FRow (\w+)\[\w*\]\s*=\s*\{(.*?)\};')
$entry = 'TEXT\("([A-Z0-9]+)"\),TEXT\("(\w+)"\).*?EForm::(\w+).*?TEXT\("(/Game/[^"]+)"\)'
$packs = @{}
foreach ($array in $arrays) {
    $pack = $array.Groups[1].Value
    $body = $array.Groups[2].Value
    $entries = [regex]::Matches($body, $entry)
    if (!$modes.ContainsKey($pack) -or !$entries.Count -or $entries.Count -ne [regex]::Matches($body,'EForm::').Count) {
        throw "Review catalog declarations in $pack"
    }
    $packs[$pack] = @(foreach ($item in $entries) {
        $label, $id, $form, $mesh = $item.Groups[1..4].Value
        $stock = Split-Path $mesh -Leaf
        $actions = if ($stock.StartsWith('SM_Crew_')) { 'Relay/Crew' } else { 'Armory/Actions' }
        $action = "/Game/Pickups/$actions/$($stock)_Action"
        # Injector shares the Mender form. The CSV tracks the tool by its kit label.
        $title = if ($id -eq 'injector') { $label } else { $titles[$form] }
        if (!$title) { throw "Review the display name for $form" }
        $alias = switch ($id) {
            'injector' { 'Injector' }
            'pulse' { 'Pulse' }
            'glacier' { 'Glacier' }
            'lance' { 'Lance' }
            default { $stock -creplace '^SM_(Crew_)?','' -creplace '158$','' }
        }
        $design = "$title ($alias)"
        $batch = if ($pack -ceq 'Base' -and $id -ceq 'pulse') { 1 } else { $catalogBatches[$pack] }
        Test-ReviewRow $modes[$pack] $design 'Catalog' $mesh $action $batch
        [pscustomobject]@{Design=$design; Mesh=$mesh; Action=$action; Id=$id; Form=$form}
    })
}
$forms = @($packs.Values | ForEach-Object { $_.Form } | Sort-Object -Unique)
if ($checked.Count -ne 49 -or $packages.Count -ne 98 -or $forms.Count -ne 48) {
    throw 'Review expected 49 catalog rows, 49 body/action pairs and 48 forms'
}
if ($packs.Beam[0].Form -cne 'Sleeve' -or $packs.InstaFreeze[0].Form -cne 'Beam') {
    throw 'Reserve the Sleeve form for Instagib Lance and the Beam form for Glacier'
}
$view = Get-Content "$source/ArenaViewModel.h" -Raw
$armRoot = [regex]::Match($view,'ArmRoot\s*=\s*TEXT\("(/Game/[^"]+)"\)').Groups[1].Value
if ($armRoot -cne '/Game/Rigs/FirstPerson/SM_Arm_' -or
    !(Get-Content "$root/Config/DefaultGame.ini" -Raw).Contains('+DirectoriesToAlwaysCook=(Path="/Game/Rigs/FirstPerson")')) {
    throw 'Review character forearm package and cook paths'
}
if ((Get-Content "$source/ArenaViewModel.cpp" -Raw).Contains('SM_LanceSleeve_Arm') -or
    (Test-Path -LiteralPath "$root/Content/Pickups/Armory/Actions/SM_LanceSleeve_Arm.uasset") -or
    (Test-Path -LiteralPath "$root/Content/Pickups/Armory/Atelier/Sleeve158/MI_AF_LanceSleeve_Arm.uasset")) {
    throw 'Keep the Lance fit reference outside the game and bind to the dressed character'
}
$roster = @(Get-ChildItem "$root/Content/Rigs/Roster" -Filter 'SK_*.uasset')
if ($roster.Count -lt 8) { throw 'Missing roster characters' }
foreach ($skin in $roster) { Test-WeaponPackage ($armRoot + $skin.BaseName.Substring(3)) }
$arc = Get-Content "$source/ArenaActionPath.h" -Raw
if(!$packages.Contains('/Game/Pickups/Armory/SM_Arc158') -or
   !$arc.Contains('ArenaArcNeedle=TEXT("/Game/Pickups/Armory/Actions/SM_Arc158_Needle")')){
    throw 'Review the Arc receiver and dial assembly'
}
Test-WeaponPackage '/Game/Pickups/Armory/Actions/SM_Arc158_Needle'
if(!$packages.Contains('/Game/Pickups/Armory/SM_Mender158') -or
   !$arc.Contains('ArenaMenderLower=TEXT("/Game/Pickups/Armory/Actions/SM_Mender158_Lower")')){
    throw 'Review the two independent Mender feeds'
}
Test-WeaponPackage '/Game/Pickups/Armory/Actions/SM_Mender158_Lower'
if(!$packages.Contains('/Game/Pickups/Armory/SM_Swift158') -or
   !$arc.Contains('ArenaSwiftRight=TEXT("/Game/Pickups/Armory/Actions/SM_Swift158_Right")')){
    throw 'Review both Swift ports'
}
Test-WeaponPackage '/Game/Pickups/Armory/Actions/SM_Swift158_Right'

$shared = [regex]::Matches($catalog,'if\(Sub==\d+\) return (Base|Salt)\[(\d+)\];')
if ($shared.Count -ne 2) { throw 'Review Relay secondary weapon lookup' }
foreach ($item in $shared) {
    $kit = $packs[$item.Groups[1].Value][[int]$item.Groups[2].Value]
    Test-ReviewRow $relay $kit.Design 'Shared loadout' $kit.Mesh $kit.Action 5
}

$duet = $packs.Circuit[0]
Test-ReviewRow $modes.Circuit 'DUAL ENFORCERS (Duet)' 'Loadout variant' $duet.Mesh $duet.Action 3
Test-ReviewRow 'Gameplay switch' 'Offhand grapple' 'Special' '/Game/Pickups/Armory/SM_Grapple158' '/Game/Pickups/Armory/Actions/SM_Grapple158_Shoe'
Test-WeaponPackage '/Game/Pickups/Armory/Actions/SM_Grapple158_Cable'

# Check grenade models in payload order and the other deployed items.
$saltSource = Get-Content "$source/Conversion/SaltGrenades.cpp" -Raw
$relaySource = Get-Content "$source/Conversion/RelayGrenades.cpp" -Raw
$saltKinds = [regex]::Matches($saltSource,'/SM_Salt(_[a-zA-Z]+|[a-zA-Z]+158)\.SM_Salt\1"').Groups |
    Where-Object Name -eq 1 | ForEach-Object { $_.Value.TrimStart('_') -replace '158$','' }
$keys = [regex]::Match($relaySource,'Keys\[\]=\{([^}]+)\}').Groups[1].Value
$relayKinds = [regex]::Matches($keys,'TEXT\("(\w+)"\)').Groups |
    Where-Object Name -eq 1 | ForEach-Object Value
if (($saltKinds -join ',') -cne 'HE,Smoke,Flash,Molotov' -or ($relayKinds -join ',') -cne 'Frag,Conc,MIRV,EMP,Napalm') {
    throw 'Review Salt and Relay grenade selection and asset order'
}
foreach ($name in $saltKinds + 'C4') {
    $path="/Game/Pickups/Salt/Props/SM_Salt_$name"
    if($name -cin 'Smoke','Flash','C4'){
        $path="/Game/Pickups/Armory/SM_Salt$($name)158"
        $owner=if($name -ceq 'C4'){Get-Content "$source/Conversion/SaltTransfers.cpp" -Raw}else{$saltSource}
        if(!$owner.Contains($path)){throw "Missing Salt equipment $path"}
    }
    Test-ReviewRow $salt $name 'Equipment' $path
}
foreach ($name in $relayKinds + 'Detpack' + 'Detpipe') {
    $path="/Game/Pickups/Relay/Crew/SM_Crew_$name"
    if($name -cin 'Conc','EMP','Detpipe','MIRV','Napalm'){
        $path="/Game/Pickups/Armory/SM_Crew$($name)158"
        if(!$relaySource.Contains($path)){throw "Missing Relay equipment $path"}
    }
    Test-ReviewRow $relay $name 'Equipment' $path
}
Test-ReviewRow $salt 'DefuseKit' 'Interaction check' '/Game/Pickups/Salt/Props/SM_Salt_DefuseKit'
$targets = @{Sentry='Receiver'; Dispenser='Station'; TeleEntrance='Inbound'; TeleExit='Outbound'}
foreach ($name in $targets.Keys) {
    Test-ReviewRow $relay $name 'Interaction check' "/Game/Pickups/Relay/Workshop/SM_Rig_$($targets[$name])"
}
if ($checked.Count -ne $rows.Count) { throw 'Review unexpected checklist rows' }
$batches = $rows | Group-Object Batch | Sort-Object Name
if (($batches.Name -join ',') -ne '1,2,3,4,5,6' -or ($batches.Count -ne 6) -or
    (($batches | ForEach-Object Count) -join ',') -ne '3,9,13,11,14,20') { throw 'Review batch assignments' }

$reload = Get-Content "$source/ArenaReloadMotion.cpp" -Raw
$parts = [regex]::Matches($reload,'case EForm::(\w+): return \{\{')
if ($parts.Count -ne 9) { throw 'Review detachable magazine forms' }
foreach ($part in $parts) {
    $receivers = @($packs.Salt | Where-Object Form -CEQ $part.Groups[1].Value)
    if ($receivers.Count -ne 1) { throw "Missing receiver $($part.Groups[1].Value)" }
    $receiver = Split-Path $receivers[0].Mesh -Leaf
    foreach ($suffix in 'Open','Mag') {
        Test-WeaponPackage "/Game/Pickups/Armory/Reloads/${receiver}_$suffix"
    }
}
$art = Get-Content "$source/ArenaProjectileArt.cpp" -Raw
$projectiles = [regex]::Matches($art,'/Game/Projectiles/SM_Proj_\w+')
if ($projectiles.Count -ne 5) { throw 'Review authored projectile models' }
foreach ($projectile in $projectiles) { Test-WeaponPackage $projectile.Value }
if ($packages.Count -ne (144 + $roster.Count)) { throw 'Review expected 144 weapon and equipment packages plus one forearm per roster model' }

# Check the bundled overrides against the release slot order. These fixtures do
# not add new weapon meshes. Changes require a review of the plan's mappings.
$overrides = @()
foreach ($file in Get-ChildItem "$root/Mods" -Recurse -Filter '*.weaponpack.json') {
    $pack = Get-Content $file.FullName -Raw | ConvertFrom-Json
    foreach ($weapon in $pack.weapons) {
        $overrides += "$($pack.id)/$($weapon.name)/$($weapon.slot)/$($packs.Base[$weapon.slot].Id)/$($weapon.fireMode)/$($weapon.vfxPreset)"
    }
}
$expected = 'bouncy_rockets/Ricochet Comet/4/bounce/projectile/blast','bouncy_rockets/Flak Tide/1/fan/pellets/spark',
    'vampire_rails/Crimson Prism/7/focus/beam/rail','vampire_rails/Fang Nova/2/burst/hitscan/beam'
if (Compare-Object $expected $overrides -CaseSensitive) { throw 'Review weapon pack overrides' }
$profiles = @(foreach ($file in Get-ChildItem "$root/Mods" -Recurse -Filter '*.profile.json') {
    $profile = Get-Content $file.FullName -Raw | ConvertFrom-Json
    if ($profile.PSObject.Properties['catalog']) {
        $catalog = $profile.catalog
        if ($catalog.version -cne 'arena@1' -or ($catalog.actions -join ',') -cne 'pulse,fan,burst') {
            throw "Review actions in $file"
        }
        $art = if ($catalog.PSObject.Properties['art']) {
            ($catalog.art | ForEach-Object { "$($_.name)/$($_.rgb)/$($_.icon)" }) -join ','
        }
        $resources = if ($catalog.PSObject.Properties['resources']) {
            ($catalog.resources | ForEach-Object { "$($_.charges)/$($_.seconds)" }) -join ','
        }
        $intervals = if ($catalog.PSObject.Properties['intervals']) {
            ($catalog.intervals | ForEach-Object { "$($_.primaryMs)/$($_.alternateMs)" }) -join ','
        }
        $expectedArt = if ($profile.id -cne 'CrestDuel') {
            'Beacon/59D9DA/183C7E1818183C00,Swell/89ACFF/000E1F393163FE7C,Flare/FFB862/18245A3C3C5A2418'
        }
        $expectedResources = if ($profile.id -cin 'TempoDuel','CadenceDuel') { '0/0,4/5,16/8' }
        $expectedIntervals = if ($profile.id -ceq 'CadenceDuel') { '700/920,850/1200,125/240' }
        if ($art -cne $expectedArt -or $resources -cne $expectedResources -or $intervals -cne $expectedIntervals) {
            throw "Review art, resources and alternate fire timing in $file"
        }
        $profile.id
    }
})
if (Compare-Object @('CadenceDuel','CrestDuel','GlyphDuel','TempoDuel') $profiles -CaseSensitive) {
    throw 'Review community profile catalogs'
}
"Surface approvals recorded $approved/$($rows.Count). Open rows $($rows.Count - $approved)."
if ($RequireSurfaceApproval -and $approved -ne $rows.Count) { throw 'Surface review incomplete' }
"PASS static coverage for $($rows.Count) rows (49 catalog, 2 shared, 1 variant, 1 special, 12 equipment, 5 interactions), 49 body/action pairs, $($forms.Count) forms, $($packages.Count) package headers including $($roster.Count) character forearms, reloads and projectiles."
