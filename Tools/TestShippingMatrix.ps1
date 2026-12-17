#requires -Version 7.4
# Run or resume two-winner checks for every available playlist on ONE frozen
# pair. Explicitly named reports must pass the same re-audit as a fresh run.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9_-]{1,22}\z')][string]$Snapshot,
    [Parameter(Mandatory)][ValidatePattern('^(?-i:qa-[a-z0-9][a-z0-9-]{0,40})\z')][string]$ImageTag,
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+\z')][string[]]$ResumeRuns=@(),
    [switch]$LegacySalt
)
$ErrorActionPreference='Stop'
$pair=@{PackageRoot=$PackageRoot;Snapshot=$Snapshot;ImageTag=$ImageTag}
$review="$PSScriptRoot\TestPairedReports.ps1"
$checks=@{RequireLifecycle=(!$LegacySalt)}
$bindings=Test-Path -LiteralPath "$PackageRoot\Project\Source\ModArena\ArenaBindings.h"
$done=@{}
$ids=@($ResumeRuns)
if($ids.Count){
    foreach($row in (& $review @pair @checks -Runs $ids)){
        if($row.Sessions -ne 3){throw "Expected a full two-match room for $($row.Run)"}
        $record=Get-Content "$PSScriptRoot\..\Saved\ShippingRoom\$($row.Run)\report.json" -Raw|ConvertFrom-Json
        if($row.Mode -eq 'SALTRUN' -and [bool]$record.armor -eq [bool]$LegacySalt){throw 'Salt economy differs from the requested matrix'}
        if($bindings -and $row.Mode -eq 'DM' -and !$record.rebindFirst){throw 'DM needs the mixed-control run for this build'}
        $key="$($row.Mode)/$($row.Arena)"
        if($done.ContainsKey($key)){throw "Repeated room $key"}
        $done[$key]=$row.Run
    }
}
$modes='SALTRUN','DM','TDM','CTF','INSTAGIB','FREEZE','INSTAFREEZE','SURGE','RELAY'
if(Test-Path -LiteralPath "$PackageRoot\Project\Source\ModArena\Conversion\CircuitMode.h"){$modes+='CIRCUIT'}
foreach($mode in $modes){
    $maps=switch($mode){SALTRUN{'Saltworks'} SURGE{'Conduit'} RELAY{'Sunlock','Cableworks'} default{'Foundry'}}
    foreach($map in $maps){
        if($done.ContainsKey("$mode/$map")){continue}
        $opts=@{Mode=$mode;Arena=$map;Replacement=($mode -in 'DM','TDM');Armor=($mode -eq 'SALTRUN' -and !$LegacySalt)}
        if($bindings -and $mode -eq 'DM'){$opts.RebindFirst=$true}
        $run=& "$PSScriptRoot\TestShippingRoom.ps1" @pair @opts -ArchiveName "Archive$Snapshot" -InstallPair -BackToBase -PassThru
        if($run.Mode -ne $mode -or $run.Arena -ne $map -or !$run.Run){throw "No matching report for $mode on $map"}
        $ids+=$run.Run
        Write-Host "Verified runs so far for -ResumeRuns $($ids -join ',')"
    }
}
& $review @pair @checks -Runs $ids -FullMatrix -RequireBindings:$bindings
