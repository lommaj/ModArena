# Fetch licensed CC0 texture inputs for the optional DustII scene.
# Usage: ./Tools/Skyline/FetchRiad.ps1 -Atelier C:/MA-Work/Skyline/MyStage
[CmdletBinding()]
param([string]$Atelier=$env:MA_ATELIER)
$ErrorActionPreference='Stop'
if(!$Atelier){throw 'Set MA_ATELIER or specify -Atelier.'}
$dir=Join-Path $Atelier Surfaces
[IO.Directory]::CreateDirectory($dir)|Out-Null
$catalog=Get-Content -LiteralPath (Join-Path $PSScriptRoot Riad.json) -Raw | ConvertFrom-Json -AsHashtable
foreach($name in $catalog.Keys){
    $id=$catalog[$name][0]
    $meta=Invoke-RestMethod "https://api.polyhaven.com/files/$id" -UserAgent ModArenaArt/1.0
    foreach($channel in 'Diffuse','nor_dx','arm','Displacement'){
        $size=if($channel -eq 'arm'){'1k'}else{'2k'}
        $item=$meta.$channel.$size.jpg
        if(!$item.url){throw "Missing $channel for $id"}
        $file=Join-Path $dir "T_Riad_${name}_$channel.jpg"
        if(!(Test-Path -LiteralPath $file) -or (Get-Item -LiteralPath $file).Length -ne $item.size){
            Invoke-WebRequest -Uri $item.url -OutFile $file -UserAgent ModArenaArt/1.0
        }
        if((Get-Item -LiteralPath $file).Length -ne $item.size){throw "Incomplete texture $file"}
    }
}
