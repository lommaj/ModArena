#requires -Version 5.1
# Offline regression checks with tiny disposable inputs. All mutations occur
# under Saved; this does not start UE or contact Docker.
[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
$fixture=Join-Path (Split-Path $PSScriptRoot -Parent) ("Saved\ShippingPairChecks\"+[guid]::NewGuid().ToString('N'))
$server="$fixture\Server"
$package="$fixture\Windows"
$client="$package\Project"
foreach($side in $server,$client){
    foreach($part in 'Source','Content\Rigs','Mods','Config'){New-Item -ItemType Directory -Path "$side\$part" | Out-Null}
    foreach($item in 'Source\Module.cpp','Content\Rigs\Rig.uasset','Mods\Foundry.ini','ModArena.uproject'){
        [IO.File]::WriteAllText("$side\$item",$item)
    }
    foreach($item in 'DefaultGame.ini','DefaultEngine.ini'){
        [IO.File]::WriteAllText("$side\Config\$item",'[Test]')
    }
}
Set-Content -LiteralPath "$package\configuration.txt" -Value 'Shipping'
Add-Content -LiteralPath "$client\Config\DefaultGame.ini" -Value @'

[/Script/UnrealEd.ProjectPackagingSettings]
+DirectoriesToAlwaysCook=(Path="/Game/Environment/Common")
+DirectoriesToAlwaysCook=(Path="/Game/Characters/Mannequins/Anims/Unarmed")
+DirectoriesToAlwaysCook=(Path="/Engine/BasicShapes")
+DirectoriesToAlwaysCook=(Path="/Engine/EngineSky/VolumetricClouds")
+DirectoriesToAlwaysCook=(Path="/Engine/EngineDebugMaterials")
'@
Add-Content -LiteralPath "$client\Config\DefaultGame.ini" -Value '+DirectoriesToAlwaysCook=(Path="/Game/Rigs")'
Add-Content -LiteralPath "$client\Config\DefaultEngine.ini" -Value @'

[/Script/EngineSettings.GameMapsSettings]
GlobalDefaultGameMode=/Script/ModArena.ArenaMode
LocalMapOptions=?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Profile=Foundry?Front=Setup
'@
function Write-FixtureManifest([string]$root,[string]$base,[string]$output){
    $lines=foreach($file in Get-ChildItem -LiteralPath $root -File -Recurse){
        "$((Get-FileHash -LiteralPath $file.FullName).Hash) $($file.FullName.Substring($base.Length+1))"
    }
    $lines|Set-Content -LiteralPath $output
}
function Test-FixturePair {
    & "$PSScriptRoot\TestPartyPair.ps1" -ServerRoot $server -PackageRoot $package
}
function Assert-FixtureRefused([string]$file,[string]$text,[switch]$Stale){
    $path="$client\$file"
    $prior=[IO.File]::ReadAllBytes($path)
    try{
        Add-Content -LiteralPath $path -Value $text
        if(!$Stale){Write-FixtureManifest $client $package "$package\arena-snapshot.txt"}
        try{Test-FixturePair |Out-Null}
        catch{
            if($_.Exception.Message -notlike "*$file*"){throw}
            Write-Output "PASS refused $file ($text)"
            return
        }
        throw "Wrongly accepted $file"
    }finally{
        [IO.File]::WriteAllBytes($path,$prior)
        Write-FixtureManifest $client $package "$package\arena-snapshot.txt"
    }
}
Write-FixtureManifest $server $server "$server\inputs.txt"
Write-FixtureManifest $client $package "$package\arena-snapshot.txt"
Test-FixturePair
Assert-FixtureRefused 'Source\Module.cpp' 'source change'
Assert-FixtureRefused 'Content\Rigs\Rig.uasset' 'content change'
Assert-FixtureRefused 'Mods\Foundry.ini' 'stale digest' -Stale
Assert-FixtureRefused 'Config\DefaultGame.ini' '+DirectoriesToAlwaysCook=(Path="/Game/Unexpected")'
Assert-FixtureRefused 'Config\DefaultEngine.ini' 'LocalMapOptions=?Front=Match'
Test-FixturePair
Write-Output "PASS offline pairing checks in $fixture"
