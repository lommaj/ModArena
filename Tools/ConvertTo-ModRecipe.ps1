#requires -Version 7.4
# Explicit migration from the original manifest-free INI format to recipe API 1.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$LegacyIni,
    [Parameter(Mandatory)][string]$Author,
    [Parameter(Mandatory)][string]$Rights,
    [string]$Version='1.0.0'
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'ModProfiles.ps1')
if([IO.Path]::GetExtension($LegacyIni) -ine '.ini'){throw 'Only an unversioned .ini file can be migrated.'}
$file=Get-Item -LiteralPath $LegacyIni
$id=$file.BaseName
if($id -cnotmatch '\A[A-Za-z0-9_-]{1,40}\z' -or $id -match '^(CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])$'){
    throw 'Choose a portable profile ID for the legacy filename.'
}
if(Test-Path -LiteralPath (Join-Path $file.DirectoryName "$id.mod.json")){
    throw 'This profile already has a manifest. Preserve its pins and change the recipe version deliberately.'
}
$meta=[ordered]@{
    api=1;id=$id;version=$Version;author=$Author;rights=$Rights;dependencies=@()
}
$draft=@{manifest=($meta + @{kind='rules';entry="$id.ini"});ini=(Read-ArenaFile $file.FullName)}
$resolved=Resolve-ArenaProfile -Folder $file.DirectoryName -Name $id -Draft $draft
$fields=foreach($line in $resolved.CanonicalIni.Split([char]10)){
    if(!$line.Contains('=')){continue}
    $key,$number=$line.Split('=')
    if($number -cnotmatch '\A(0|[1-9][0-9]*)(\.[0-9]+)?\z'){
        throw "$key uses a non-JSON decimal. Normalize the source number explicitly and review the changed digest first."
    }
    # Only validated numeric text and canonical keys are interpolated.
    '"'+$key+'":'+$number
}
$text=($meta | ConvertTo-Json -Compress).TrimEnd('}') + ',"rules":{' + ($fields -join ',') + '}}'
Assert-ArenaSchema $text $recipeSchema $file.Name
$text
