#requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [Parameter(Mandatory)][string]$ServerRoot
)
$ErrorActionPreference='Stop'
$server=@(Get-Content -LiteralPath "$ServerRoot\inputs.txt")
$client=@(Get-Content -LiteralPath "$PackageRoot\arena-snapshot.txt"|ForEach-Object { $_.Replace(' Project\',' ') })
$game='Config\DefaultGame.ini'
$changes=@(Compare-Object $server $client -CaseSensitive |Where-Object { $_.InputObject.Substring(65) -ne $game })
if(!$server.Count -or $server.Count -ne $client.Count -or $changes.Count){
    $example=($changes|Select-Object -First 1).InputObject
    throw "Incompatible package and server inputs. First difference $example"
}
# Windows adds cook directives for assets referenced dynamically. All other
# settings must still match the original, including the project identity.
foreach($side in 'server','client'){
    $root=if($side -eq 'server'){$ServerRoot}else{"$PackageRoot\Project"}
    $list=if($side -eq 'server'){$server}else{$client}
    $hash=(Get-FileHash -LiteralPath "$root\$game").Hash
    if("$hash $game" -notin $list){throw "Missing or altered $side configuration"}
}
$base=(Get-Content -LiteralPath "$ServerRoot\$game" -Raw).TrimEnd()
$full=(Get-Content -LiteralPath "$PackageRoot\Project\$game" -Raw).TrimEnd()
if(!$full.StartsWith($base,[StringComparison]::Ordinal)){throw 'Game configurations disagree'}
$tail=$full.Substring($base.Length).Trim()
foreach($line in ($tail -split '\r?\n')){
    if($line -and $line -cne '[/Script/UnrealEd.ProjectPackagingSettings]' -and
       $line -cnotmatch '^\+DirectoriesToAlwaysCook=\(Path="/(?:Game|Engine)/[A-Za-z0-9_/]+"\)$'){
        throw 'Unexpected Windows configuration change'
    }
}
"Verified $($server.Count) paired inputs with only Windows cooking directives allowed."
