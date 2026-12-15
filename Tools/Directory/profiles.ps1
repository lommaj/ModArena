#requires -Version 7.4
# Use the same offline profile resolver as local host preflight.
param([Parameter(Mandatory)][string]$ModsRoot)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot '..\ModProfiles.ps1')
$hashes=[ordered]@{}
$files=Get-ChildItem -LiteralPath $ModsRoot -File -Filter '*.mod.json' | Sort-Object Name | Select-Object -First 128
foreach($file in $files){
    try {
        $doc=Read-ArenaDescriptor $file.FullName $profileSchema
        if($doc.kind -cne 'rules' -or $file.Name -ine "$($doc.id).mod.json"){continue}
        $values=Read-ArenaFile (Join-Path $ModsRoot $doc.entry)
        $profile=Resolve-ArenaProfile -Folder $ModsRoot -Name $doc.id -Draft @{manifest=$doc;ini=$values}
        $hashes[$doc.id.ToUpperInvariant()]=$profile.Hash
    } catch {
        # Incomplete or unsupported profiles remain unavailable in the browser.
        continue
    }
}
$hashes | ConvertTo-Json -Compress
