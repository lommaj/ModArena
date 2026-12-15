#requires -Version 7.4
# Emit an editable JSON template, validate a recipe, or export a rules pair.
[CmdletBinding(DefaultParameterSetName='Template')]
param(
    [Parameter(Mandatory,ParameterSetName='Template')][string]$Id,
    [Parameter(Mandatory,ParameterSetName='Template')][string]$Author,
    [Parameter(Mandatory,ParameterSetName='Template')][string]$Rights,
    [Parameter(ParameterSetName='Template')][string]$Version,
    [Parameter(Mandatory,ParameterSetName='Recipe')][string]$Recipe,
    [Parameter(ParameterSetName='Recipe')][string]$OutputDirectory,
    [string]$ModsRoot=(Join-Path $PSScriptRoot '..\Mods'),
    [switch]$Json
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'ModProfiles.ps1')

function Write-ArenaPair([string]$Folder,[string]$Name,[string]$Manifest,[string]$Ini) {
    $target=[IO.Path]::GetFullPath($Folder,$PWD.Path)
    $null=[IO.Directory]::CreateDirectory($target)
    $files=[ordered]@{"$Name.ini"=$Ini;"$Name.mod.json"=$Manifest}
    foreach($file in Get-ChildItem -LiteralPath $target -Force){
        if($files.Contains($file.Name)){throw "$($file.FullName) already exists. Choose a clean output directory or a new ID."}
    }
    # Exclusive creation protects existing work even if another writer wins a race.
    $created=@()
    try {
        foreach($file in $files.GetEnumerator()){
            $path=Join-Path $target $file.Key
            $stream=[IO.File]::Open($path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
            $created+=$path
            try {$stream.Write([Text.Encoding]::UTF8.GetBytes($file.Value))} finally {$stream.Dispose()}
        }
    } catch {
        foreach($path in $created){Remove-Item -LiteralPath $path}
        throw
    }
    $created
}

try {
    $schema=Get-Content -LiteralPath $recipeSchema -Raw | ConvertFrom-Json -AsHashtable
    $properties=$schema.properties
    $template=$PSCmdlet.ParameterSetName -eq 'Template'
    if($template){
        if(!$PSBoundParameters.ContainsKey('Version')){$Version=$properties.version.default}
        $text=[ordered]@{
            api=$properties.api.const
            id=$Id
            version=$Version
            author=$Author
            rights=$Rights
            dependencies=$properties.dependencies.default
            rules=$properties.rules.default
        } | ConvertTo-Json -Depth 6
        $label='profile template'
    } else {
        $text=Read-ArenaFile $Recipe
        $label=$Recipe
    }
    Assert-ArenaSchema $text $recipeSchema $label
    $draft=$text | ConvertFrom-Json -AsHashtable
    $name=$draft.id
    if($name -match '^(CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])$' -or $name -cmatch '[^a-zA-Z0-9_-]'){
        throw "Invalid /id '$name'. Choose a portable file name, such as Drift."
    }
    $manifest=[ordered]@{
        api=$draft.api
        id=$name
        version=$draft.version
        kind='rules'
        entry="$name.ini"
        author=$draft.author
        rights=$draft.rights
        dependencies=$draft.dependencies
    }
    $descriptor=($manifest | ConvertTo-Json -Depth 6).Replace([Environment]::NewLine,[string][char]10)+[char]10
    Assert-ArenaSchema $descriptor $profileSchema "$name.mod.json"
    # Keep numeric spellings unchanged. PowerShell's floating-point formatting
    # could otherwise change a host digest or produce scientific notation.
    $document=[System.Text.Json.JsonDocument]::Parse($text)
    try {
        $rules=$document.RootElement.GetProperty('rules')
        $keys=[string[]]$draft.rules.Keys
        [array]::Sort($keys,[StringComparer]::Ordinal)
        $ini="[Arena]"+[char]10
        foreach($key in $keys){
            $literal=$rules.GetProperty($key).GetRawText()
            if($literal.Length -gt 24 -or $literal -cnotmatch '^[0-9]+(\.[0-9]+)?$'){
                throw "/rules/$key must use a plain unsigned decimal of up to 24 characters. Write 950 instead of 9.5e2."
            }
            $ini+="$key=$literal"+[char]10
        }
    } finally {$document.Dispose()}
    $resolved=Resolve-ArenaProfile -Folder $ModsRoot -Name $name -Draft @{manifest=$manifest;ini=$ini}
    if($template){
        $text
        return
    }
    $files=@()
    if($PSBoundParameters.ContainsKey('OutputDirectory')){
        if([string]::IsNullOrWhiteSpace($OutputDirectory)){throw 'Set -OutputDirectory to a writable folder.'}
        $files=@(Write-ArenaPair $OutputDirectory $name $descriptor $ini)
    }
    $result=[pscustomobject][ordered]@{
        ok=$true
        api=$draft.api
        id=$name
        version=$draft.version
        order=$resolved.Order
        rulesHash=$resolved.Hash
        resolvedIni=$resolved.CanonicalIni
        files=$files
        option="-ArenaMod=$name"
    }
    if($Json){$result | ConvertTo-Json -Depth 4}else{$result}
} catch {
    if(!$Json){throw}
    [ordered]@{ok=$false;error=$_.Exception.Message} | ConvertTo-Json
    exit 1
}
