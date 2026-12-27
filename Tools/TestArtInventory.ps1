#requires -Version 7.4
# Compare actual packages to a reviewed build. Never regenerate the ledger here.
[CmdletBinding()]
param(
    [string]$ContentRoot=(Join-Path (Split-Path $PSScriptRoot -Parent) 'Content'),
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [switch]$CheckSources,
    [switch]$CrestRooms,
    [switch]$GearRooms,
    [switch]$EchoRooms,
    [switch]$CircuitFix,
    [switch]$FallRooms,
    [switch]$SaltSix,
    [switch]$RelayFour,
    [switch]$Finishes,
    [switch]$Grip,
    [switch]$ListPackages,
    [switch]$RestoreTemplate,
    [string]$RestoreCourierFrom
)
$ErrorActionPreference='Stop'
$root=(Get-Item -LiteralPath $ContentRoot -Force).FullName
# Each release adds a ledger to the previous snapshot. The cooked verifier
# consumes exactly this list after all hash and path checks have succeeded.
$versions=[ordered]@{
    CrestRooms='Packages.csv'
    GearRooms='Salt.csv'
    EchoRooms='Fixed.csv'
    CircuitFix='Circuit.csv'
    FallRooms='Sleeves.csv'
    SaltSix='SaltSix.csv'
    RelayFour='RelayFour.csv'
    Finishes='Finishes.csv'
    Grip='Grip.csv'
    Armory='Armory.csv'
    Gore='Gore.csv'
    VFX='VFX.csv'
    Skyline='Skyline.csv'
    Workshop='Workshop.csv'
    Crew='Crew.csv'
    SaltProps='SaltProps.csv'
    Current='Release131.csv'
    Tactical158='Tactical158.csv'
    Arms158='Arms158.csv'
    RosterGrip158='RosterGrip158.csv'
}
$historical=@(foreach($version in $versions.Keys){if($PSBoundParameters[$version]){$version}})
if($historical.Count -gt 1){throw 'Choose one historical art inventory'}
$ledger=@(foreach($version in $versions.Keys){
    Import-Csv -LiteralPath "$PSScriptRoot\..\Docs\Art\$($versions[$version])"
    if($version -in $historical){break}
})
$families=[ordered]@{
    Finishes='^Pickups/Aegis/[MT]_MA_'
    Grip='^Rigs/Grip/'
    Arms158='^Rigs/FirstPerson/SM_Arm_\w+\.uasset$'
    Armory='^Pickups/Armory/'
    Gore='^Effects/Gore/'
    VFX='^Effects/(VFX|Pyro)/'
    Roster='^(Rigs|Pickups)/Roster/'
    Projectiles='^Projectiles/'
    Relay='^Pickups/Relay/'
    Circuit='^Pickups/Circuit/'
    EpicTemplate='^Characters/Mannequins/'
    Courier='^Rigs/Courier/'
    Rook='^Rigs/Rook/'
    PolyHaven='^Environment/Common/(concrete|corrugated|gravel|rock|rust|soil)_(color|normal|rough)\.uasset$'
    Scenery='^Environment/Common/(MI_|M_|SM_)'
    Collectors='^Pickups/Aegis/'
    Salt='^Pickups/Salt/'
    Fixed='^Pickups/Fixed/'
    Skyline='^Foundry/Skyline/'
    Foundry='^Foundry/'
}
$expected=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
$unique=[Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
foreach($row in $ledger){
    if($row.Source -cnotin $families.Keys -or $row.Package -cnotmatch $families[$row.Source] -or
       $row.Package -cnotmatch '^([A-Za-z0-9_-]+/)+[A-Za-z0-9_-]+\.(uasset|umap)$' -or
       $row.SHA256 -cnotmatch '^[A-F0-9]{64}$' -or !$unique.Add($row.Package)){
        throw "Invalid or duplicate package in Docs/Art/Packages.csv ($($row.Package))"
    }
    $expected.Add($row.Package,$row)
}
if(!$expected.Count){throw 'Empty art inventory'}
# Revised skins, finishes and the shared scenery shader replace existing packages.
# Keep the original release ledger available for historical comparisons.
if(!$historical.Count){
    $revised=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach($edit in Import-Csv -LiteralPath "$PSScriptRoot\..\Docs\Art\Release141.csv"){
        $row=$expected[$edit.Package]
        $roster=$row.Source -ceq 'Roster' -and $edit.Package -cmatch '^Rigs/Roster/(M_)?SK_\w+\.uasset$'
        $scan=$row.Source -ceq 'Scenery' -and $edit.Package -ceq 'Environment/Common/M_Scan.uasset'
        if(!($roster -or $scan) -or
           $row.SHA256 -cne $edit.PreviousSHA256 -or $edit.SHA256 -cnotmatch '^[A-F0-9]{64}$' -or
           !$revised.Add($edit.Package)){
            throw "Invalid 1.4.1 art revision $($edit.Package)"
        }
        $row.SHA256=$edit.SHA256
    }
    $revised151=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $r151Path="$PSScriptRoot\..\Docs\Art\Release151.csv"
    if(Test-Path -LiteralPath $r151Path){
        foreach($edit in Import-Csv -LiteralPath $r151Path){
            $row=$expected[$edit.Package]
            $roster=$row.Source -ceq 'Roster' -and $edit.Package -cmatch '^Rigs/Roster/M_SK_\w+\.uasset$'
            if(!$roster -or $row.SHA256 -cne $edit.PreviousSHA256 -or $edit.SHA256 -cnotmatch '^[A-F0-9]{64}$' -or !$revised151.Add($edit.Package)){
                throw "Invalid 1.5.1 art revision $($edit.Package)"
            }
            $row.SHA256=$edit.SHA256
        }
    }
}
function Test-ArtHash([string]$File,[string]$Hash){
    (Test-Path -LiteralPath $File -PathType Leaf) -and (Get-FileHash -LiteralPath $File -Algorithm SHA256).Hash -ceq $Hash
}
$added=@{EpicTemplate=0;Courier=0}
$template=Join-Path $EngineRoot 'Templates/TemplateResources/High/Characters/Content'
if($CheckSources -or $RestoreTemplate -or $RestoreCourierFrom){
    if(($RestoreTemplate -or $RestoreCourierFrom) -and ([IO.File]::GetAttributes($root) -band [IO.FileAttributes]::ReparsePoint)){
        throw "Restore refuses linked content root $root"
    }
    $planned=@(foreach($row in $ledger){
        if($row.Source -eq 'EpicTemplate' -and ($CheckSources -or $RestoreTemplate)){
            $source=Join-Path $template $row.Package.Substring('Characters/'.Length)
            if(!(Test-ArtHash $source $row.SHA256)){throw "Missing or changed installed template $source"}
            if(!$RestoreTemplate){continue}
        }elseif($row.Source -eq 'Courier' -and $RestoreCourierFrom){
            $source=Join-Path $RestoreCourierFrom $row.Package
            if(!(Test-ArtHash $source $row.SHA256)){throw "Missing or changed frozen Courier file $source"}
        }else{continue}
        $dest=$root
        foreach($segment in $row.Package.Split('/')){
            $dest=Join-Path $dest $segment
            if([IO.Path]::Exists($dest) -and (([IO.File]::GetAttributes($dest) -band [IO.FileAttributes]::ReparsePoint) -ne 0)){
                throw "Restore refuses linked path $dest"
            }
        }
        if(!(Test-Path -LiteralPath $dest)){[pscustomobject]@{Source=$source;Destination=$dest;Group=$row.Source}}
    })
    foreach($copy in $planned){
        $null=[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($copy.Destination))
        [IO.File]::Copy($copy.Source,$copy.Destination,$false)
        $added[$copy.Group]++
    }
}
if($CheckSources){
    $maps=Get-Content -LiteralPath "$PSScriptRoot\SurfaceSources\SOURCES.json" -Raw|ConvertFrom-Json
    $names=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach($map in $maps){
        $name=$map.name
        if($name -cnotmatch '^[a-z]+_(color|rough|normal)\.jpg$' -or !$names.Add($name)){throw "Invalid or duplicate map $name"}
        $package='Environment/Common/'+[IO.Path]::ChangeExtension($name,'uasset')
        $file=Get-Item -LiteralPath "$PSScriptRoot\SurfaceSources\$name"
        # The upstream manifest records MD5 and length for the original JPEG.
        if($expected[$package].Source -cne 'PolyHaven' -or $file.Length -ne $map.size -or
           (Get-FileHash -LiteralPath $file.FullName -Algorithm MD5).Hash -ne $map.md5){throw "Surface source mismatch $name"}
    }
    if($names.Count -ne @($ledger|Where-Object Source -eq PolyHaven).Count){throw 'Surface source count mismatch'}
}
$errors=[Collections.Generic.List[string]]::new()
foreach($item in Get-ChildItem -LiteralPath $root -Recurse -File -Force){
    if($item.Extension -notin '.uasset','.umap','.ubulk','.uexp','.uptnl'){continue}
    $path=[IO.Path]::GetRelativePath($root,$item.FullName).Replace('\','/')
    if(!$expected.ContainsKey($path)){$errors.Add("Unlisted $path");continue}
    $row=$expected[$path]
    if(!(Test-ArtHash $item.FullName $row.SHA256)){$errors.Add("Changed $($row.Source) $path")}
    $null=$expected.Remove($path)
}
foreach($row in $expected.Values){$errors.Add("Missing $($row.Source) $($row.Package)")}
if($errors.Count){
    $summary=($errors|ForEach-Object {($_ -split ' ')[0..1] -join ' '}|Group-Object|ForEach-Object {"$($_.Name) $($_.Count)"}) -join ', '
    $examples=($errors|Select-Object -First 8) -join [Environment]::NewLine
    throw "Art inventory failed ($summary). See Docs/Art/Inventory.md.$([Environment]::NewLine)$examples"
}
if($ListPackages){return $ledger}
[pscustomobject]@{Packages=$ledger.Count;Groups=@($ledger|Group-Object Source).Count;TemplateFilesAdded=$added.EpicTemplate;CourierFilesAdded=$added.Courier;CheckedSources=[bool]$CheckSources;Root=$root}
