#requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [Parameter(Mandatory)][string]$ServerRoot,
    [switch]$CheckArchive
)
$ErrorActionPreference='Stop'
$PackageRoot=(Get-Item -LiteralPath $PackageRoot).FullName
$ServerRoot=(Get-Item -LiteralPath $ServerRoot).FullName
$configuration=if(Test-Path -LiteralPath "$PackageRoot\configuration.txt"){
    (Get-Content -LiteralPath "$PackageRoot\configuration.txt" -Raw).Trim()
}else{'Development'}
if($configuration -cnotin 'Shipping','Development'){throw 'Invalid Windows package configuration'}
$shipping=$configuration -ceq 'Shipping'

# Recompute the hashes using only the frozen files. Enumerating from the root
# also catches added inputs and avoids interpreting paths from the manifests.
function Read-PairInputs([string]$base,[string]$manifest,[string]$prefix,[string[]]$parts){
    $entries=[Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
    $rows=[IO.File]::ReadAllLines($manifest)
    foreach($row in $rows){
        if($row -cnotmatch '^[A-F0-9]{64} .+$' -or !$row.Substring(65).StartsWith($prefix,[StringComparison]::Ordinal)){
            throw "Invalid manifest entry in $manifest"
        }
        $entries.Add($row.Substring(65+$prefix.Length),$row.Substring(0,64))
    }
    $count=0
    foreach($part in $parts){
        foreach($item in Get-ChildItem -LiteralPath "$base\$part" -File -Recurse){
            $file=$item.FullName.Substring($base.Length+1)
            if(!$entries.ContainsKey($file) -or (Get-FileHash -LiteralPath $item.FullName).Hash -cne $entries[$file]){
                throw "Unlisted or altered input $file in $base"
            }
            ++$count
        }
    }
    if(!$count -or $count -ne $entries.Count){throw "File count differs from $manifest"}
    return $entries
}

$parts='Config','Source','Content','Mods','ModArena.uproject'
$project="$PackageRoot\Project"
$server=Read-PairInputs $ServerRoot "$ServerRoot\inputs.txt" '' $parts
$client=Read-PairInputs $project "$PackageRoot\arena-snapshot.txt" 'Project\' $parts
$game='Config\DefaultGame.ini'
$engine='Config\DefaultEngine.ini'
foreach($path in (@($server.Keys) + @($client.Keys) | Sort-Object -Unique -CaseSensitive)){
    if(!$server.ContainsKey($path) -or !$client.ContainsKey($path) -or (
        $path -cne $game -and !($shipping -and $path -ceq $engine) -and $server[$path] -cne $client[$path])){
        throw "Incompatible package and server inputs. First difference $path"
    }
}
# PackageWindows appends a here-string followed by Add-Content's Windows
# newline. Preserve every byte of the original INI, including the final EOL.
function Assert-PairAppend([string]$path,[string[]]$lines,[string]$extra=''){
    $base=[IO.File]::ReadAllBytes("$ServerRoot\$path")
    $actual=[IO.File]::ReadAllBytes("$project\$path")
    foreach($newline in @([string][char]10,[Environment]::NewLine)){
        $suffix=$newline+($lines -join $newline)+[Environment]::NewLine+$extra
        [byte[]]$expected=$base+[Text.Encoding]::UTF8.GetBytes($suffix)
        if([Linq.Enumerable]::SequenceEqual($actual,$expected)){return}
    }
    throw "Incompatible package and server inputs. Unexpected Windows directives or changed original bytes in $path"
}
# Current Windows packages include the whole mannequin folder for roster
# animation. Older packages included only the unarmed clips. Validate every
# byte of the suffix against one of these two exact packaging recipes.
$mannequins='+DirectoriesToAlwaysCook=(Path="/Game/Characters/Mannequins")'
if($mannequins -cnotin (Get-Content -LiteralPath "$project\$game")){
    $mannequins='+DirectoriesToAlwaysCook=(Path="/Game/Characters/Mannequins/Anims/Unarmed")'
}
$cook=@(
    '[/Script/UnrealEd.ProjectPackagingSettings]',
    '+DirectoriesToAlwaysCook=(Path="/Game/Environment/Common")',
    $mannequins,
    '+DirectoriesToAlwaysCook=(Path="/Engine/BasicShapes")',
    '+DirectoriesToAlwaysCook=(Path="/Engine/EngineSky/VolumetricClouds")',
    '+DirectoriesToAlwaysCook=(Path="/Engine/EngineDebugMaterials")'
)
$rigs=''
if(Test-Path -LiteralPath "$ServerRoot\Content\Rigs" -PathType Container){
    $rigs='+DirectoriesToAlwaysCook=(Path="/Game/Rigs")'+[Environment]::NewLine
}
Assert-PairAppend $game $cook $rigs
if($shipping){
    Assert-PairAppend $engine @(
        '[/Script/EngineSettings.GameMapsSettings]',
        'GlobalDefaultGameMode=/Script/ModArena.ArenaMode',
        'LocalMapOptions=?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Profile=Foundry?Front=Setup'
    )
}
if($CheckArchive){
    $archive=Read-PairInputs $PackageRoot "$PackageRoot\archive-sha256.txt" '' @('Archive\Windows')
    $exe=if($shipping){'ModArena-Win64-Shipping.exe'}else{'ModArena.exe'}
    $required=@('ModArena.exe',"ModArena\Binaries\Win64\$exe",'ModArena\Content\Paks\ModArena-Windows.pak',
        'ModArena\Content\Paks\ModArena-Windows.utoc','ModArena\Content\Paks\ModArena-Windows.ucas')
    foreach($mod in 'Foundry','Orbit','Surge'){$required+=@("ModArena\Mods\$mod.ini","ModArena\Mods\$mod.mod.json")}
    $required+=@('ModArena\Mods\Fortress\Cableworks.map.json','ModArena\Mods\Fortress\Sunlock.map.json')
    foreach($file in $required){
        if(!$archive.ContainsKey("Archive\Windows\$file")){throw "Missing Windows artifact $file"}
    }
    foreach($file in $archive.Keys){
        if($file.StartsWith('Archive\Windows\ModArena\Mods\',[StringComparison]::Ordinal)){
            $rel=$file.Substring('Archive\Windows\ModArena\'.Length)
            if(!$server.ContainsKey($rel) -or $archive[$file] -cne $server[$rel]){throw "Staged mod mismatch $rel"}
        }
    }
    "Verified $($archive.Count) archived Windows files."
}
"Verified $($server.Count) paired inputs for $configuration."
