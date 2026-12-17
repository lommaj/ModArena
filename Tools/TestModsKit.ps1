#requires -Version 7.4
# Build an explicit source-only example archive using project-native files.
[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$entries=@('Source/ModArena/Conversion/SurgeMode.h','Source/ModArena/Conversion/SurgeMode.cpp',
    'Mods/README.md','Mods/manifest.schema.json','Mods/host.schema.json','Mods/local-host.json','Mods/salt-host.json',
    'Docs/Mods/CreatorGuide.md','Docs/Mods/Lifecycle.md','Docs/Mods/Hosting.md','Docs/Mods/Profiles.md','Tools/TestMods.ps1',
    'Tools/ModProfiles.ps1','Tools/New-ModProfile.ps1','Tools/TestModsCreator.ps1','Mods/profile.schema.json',
    'Mods/Fixtures/Drift.profile.json','Mods/Fixtures/Drift.mod.json','Mods/Fixtures/Drift.ini',
    'Docs/Mods/Conversions.md','Mods/Fixtures/Wavelength.profile.json',
    'Tools/ModConversion.ps1','Tools/New-ModConversion.ps1','Tools/Test-ModConversion.ps1',
    'Tools/ConvertTo-ModRecipe.ps1','Tools/TestModsConversions.ps1',
    'Tools/ModSamples/Alternator/Mode.h.in','Tools/ModSamples/Alternator/Mode.cpp.in','Tools/ModSamples/Alternator/Rules.h.in',
    'Tools/ModSamples/Wavelength/recipe.json','Tools/ModSamples/Wavelength/review.json',
    'Tools/ModSamples/Wavelength/Mods/Wavelength.ini','Tools/ModSamples/Wavelength/Mods/Wavelength.mod.json',
    'Tools/ModSamples/Wavelength/Source/ModArena/Conversion/Wavelength/FieldWavelengthMode.h',
    'Tools/ModSamples/Wavelength/Source/ModArena/Conversion/Wavelength/FieldWavelengthMode.cpp',
    'Tools/ModSamples/Wavelength/Source/ModArena/Conversion/Wavelength/FieldWavelengthRules.h',
    'Tools/TestModsHost.ps1','Tools/TestModsHostCases.ps1','Tools/TestModsAdmission.ps1')
foreach($name in 'Foundry','Surge','Orbit'){
    $entries+="Mods/$name.ini"
    $entries+="Mods/$name.mod.json"
}
foreach($name in 'BadPin','BadValue','Base','Content','Diamond','Duplicate','Escape','Future','Left','LoopA','LoopB','Missing','Native','NoIni','Right'){
    $entries+="Mods/Examples/$name.mod.json"
}
foreach($name in 'BadValue','Base','Diamond','Left','Legacy','Right'){
    $entries+="Mods/Examples/$name.ini"
}
$folder=Join-Path $root 'Saved\CreatorKits'
New-Item -ItemType Directory -Path $folder -Force | Out-Null
$file=Join-Path $folder ('ModArena-Surge-Source-'+(Get-Date -Format 'yyyyMMdd-HHmmss')+'.zip')
$zip=[IO.Compression.ZipFile]::Open($file,[IO.Compression.ZipArchiveMode]::Create)
try{
    foreach($entry in $entries){
        $item=Get-Item -LiteralPath (Join-Path $root $entry)
        if($item.LinkType -or $item.PSIsContainer){throw "Unexpected item $entry"}
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,$item.FullName,$entry) | Out-Null
    }
} finally {$zip.Dispose()}
$zip=[IO.Compression.ZipFile]::OpenRead($file)
try {
    if($zip.Entries.Count -ne $entries.Count){ throw 'Unexpected archive file count' }
    foreach($entry in $zip.Entries){
        if($entry.FullName -cnotin $entries -or $entry.Length -le 0){ throw "Invalid entry $($entry.FullName)" }
        $stream=$entry.Open()
        try {$digest=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($stream))} finally {$stream.Dispose()}
        if($digest -ne (Get-FileHash -LiteralPath (Join-Path $root $entry.FullName)).Hash){throw "Archive mismatch $($entry.FullName)"}
    }
} finally {$zip.Dispose()}
$temp=New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ("ModArena-Kit-"+[guid]::NewGuid()))
try {
    [IO.Compression.ZipFile]::ExtractToDirectory($file,$temp.FullName)
    & (Join-Path $temp.FullName 'Tools\TestMods.ps1')
    & (Join-Path $temp.FullName 'Tools\TestModsHostCases.ps1')
    & (Join-Path $temp.FullName 'Tools\TestModsConversions.ps1')
    & (Join-Path $temp.FullName 'Tools\Test-ModConversion.ps1') -Bundle (Join-Path $temp.FullName 'Tools\ModSamples\Wavelength') | Out-Null
    Write-Output "Clean extraction passed with $($entries.Count) allowlisted files."
} finally {
    foreach($entry in $entries) {
        $path=Join-Path $temp.FullName $entry
        if(Test-Path -LiteralPath $path){Remove-Item -LiteralPath $path}
    }
    foreach($d in 'Source/ModArena/Conversion','Source/ModArena','Source','Mods/Examples','Mods/Fixtures','Mods','Docs/Mods','Docs',
        'Tools/ModSamples/Wavelength/Source/ModArena/Conversion/Wavelength','Tools/ModSamples/Wavelength/Source/ModArena/Conversion',
        'Tools/ModSamples/Wavelength/Source/ModArena','Tools/ModSamples/Wavelength/Source','Tools/ModSamples/Wavelength/Mods',
        'Tools/ModSamples/Wavelength','Tools/ModSamples/Alternator','Tools/ModSamples','Tools'){
        $path=Join-Path $temp.FullName $d
        if(Test-Path -LiteralPath $path){[IO.Directory]::Delete($path)}
    }
    [IO.Directory]::Delete($temp.FullName)
}
Get-FileHash -LiteralPath $file | Format-List Path,Hash
