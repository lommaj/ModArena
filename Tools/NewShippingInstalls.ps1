#requires -Version 7.4
# Materialize separate game trees from the end-user ZIP, with no shared
# writable profile. Retain them beside the package for repeatable checks.
param([Parameter(Mandatory)][string]$PackageRoot)
$ErrorActionPreference='Stop'
$job=(Get-Item -LiteralPath $PackageRoot).FullName
if((Get-Content "$job\configuration.txt" -Raw).Trim() -ne 'Shipping'){throw 'Expected a Shipping package'}
$pair="$job\Test installs"
if(Test-Path -LiteralPath $pair){throw "Preserving earlier test installs at $pair"}
& "$PSScriptRoot\NewPortableClient.ps1" -PackageRoot $job -VerifyOnly
. "$PSScriptRoot\ShippingWindow.ps1"
foreach($seat in 'First','Second'){
    $copy=(New-Item -Path "$pair\$seat" -ItemType Directory).FullName
    Copy-Item -LiteralPath "$job\archive-sha256.txt" -Destination $copy
    Expand-Archive -LiteralPath "$job\ModArena-Windows.zip" -DestinationPath "$copy\Archive"
    $path=Test-ShippingInstall $job $seat
    "Verified $seat at $path"
}
