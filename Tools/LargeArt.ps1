#requires -Version 7.4
# Two Inferno meshes are larger than the 100 MB GitHub accepts in Git. They are attached to the release instead.
# LargeArt.ps1 checks them against Docs/Art/Skyline.csv. LargeArt.ps1 -Fetch downloads the missing ones.
[CmdletBinding()]
param(
    [string]$ContentRoot=(Join-Path (Split-Path $PSScriptRoot -Parent) 'Content'),
    [switch]$Fetch,
    [string]$From='https://github.com/lommaj/ModArena/releases/download/v1.5.9'
)
$ErrorActionPreference='Stop'
$packages='Foundry/Skyline/SM_SC_DesertWestR2.uasset','Foundry/Skyline/SM_SC_DesertEastR2.uasset'
$rows=Import-Csv -LiteralPath "$PSScriptRoot\..\Docs\Art\Skyline.csv"
$problems=@(foreach($package in $packages){
    $hash=($rows|Where-Object Package -ceq $package).SHA256
    if($hash -cnotmatch '^[A-F0-9]{64}$'){throw "No checksum for $package in Docs/Art/Skyline.csv"}
    $file=Join-Path $ContentRoot $package
    $name=Split-Path $package -Leaf
    if(Test-Path -LiteralPath $file -PathType Leaf){
        if((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -cne $hash){"Changed: Content/$package"}
        continue
    }
    if(!$Fetch){"Missing: Content/$package";continue}
    $null=New-Item -ItemType Directory -Force -Path (Split-Path $file -Parent)
    $part="$file.part"
    Write-Host "Downloading $name"
    try{
        Invoke-WebRequest -Uri "$From/$name" -OutFile $part
        if((Get-FileHash -LiteralPath $part -Algorithm SHA256).Hash -cne $hash){throw "$name does not match its checksum. Try again."}
        Move-Item -LiteralPath $part -Destination $file
    }finally{
        if(Test-Path -LiteralPath $part){Remove-Item -LiteralPath $part}
    }
})
if($problems.Count){
    throw (@('Large Inferno art is not complete:')+$problems+@(
        'For missing files run: .\Tools\LargeArt.ps1 -Fetch',
        'For a changed file, move it away first, then fetch it again.') -join [Environment]::NewLine)
}
Write-Host "Large Inferno art is complete ($($packages.Count) files)"
