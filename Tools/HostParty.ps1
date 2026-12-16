#requires -Version 5.1
[CmdletBinding()]
param([switch]$Local,[switch]$Check,[switch]$ShowSettings,[Parameter(DontShow=$true)][switch]$PreviewConversions,[Parameter(DontShow=$true)][string]$StopFile)
$ErrorActionPreference='Stop'
$server=Join-Path $PSScriptRoot 'DockerArena.ps1'
$pair=Join-Path (Split-Path $PSScriptRoot -Parent) 'Saved\DesktopPair.json'
$release=@{Snapshot='Party';ArchiveName='ArchiveParty';ImageTag='5.9'}
$conversions=''
if(Test-Path -LiteralPath $pair){
    $choice=Get-Content -LiteralPath $pair -Raw | ConvertFrom-Json
    if($choice.ImageTag -cnotmatch '^(player-[0-9a-f]{12}|5\.9)$' -or $choice.Snapshot -cnotmatch '^[A-Za-z0-9_-]{1,22}$'){
        throw 'Invalid desktop release selection. Run InstallPartyShortcuts with the matching pair.'
    }
    $release=@{Snapshot=$choice.Snapshot;ArchiveName="Archive$($choice.Snapshot)";ImageTag=$choice.ImageTag;PackageRoot=$choice.PackageRoot}
    if($choice.PSObject.Properties['Conversions']){$conversions=$choice.Conversions}
}
if($Check){& $server -Step Status @release;return}
Write-Host 'MODARENA     /     TWO-PLAYER SERVER' -ForegroundColor Cyan
Write-Host 'Keep this window open. Ctrl+C ends the server. No public listing.'
$job=@{Step='Play';Mode='DM';Arena='PumpHouse';Switches=0;Profile='Foundry';Goal=0;TimeLimit=600}+$release
if($StopFile){
    if(!$Local){throw 'Automatic shutdown applies only to local testing.'}
    $job.StopFile=$StopFile
}
if(!$Local){
    Write-Host ''
    Write-Host 'Press Enter for two windows on this PC.'
    Write-Host 'To invite one player on your private LAN, enter LAN.'
    $kind=(Read-Host 'Connection').Trim()
    if($kind -eq 'LAN'){
        Write-Host 'Only this guest IP and the host will be accepted. No firewall rules are changed.'
        $job.LanAddress=(Read-Host 'Your private IPv4 address on this PC').Trim()
        $job.GuestAddress=(Read-Host 'Invited player private IPv4 address').Trim()
        if(!$job.LanAddress -or !$job.GuestAddress){throw 'Both addresses are required.'}
        Write-Host "Guest joins at $($job.LanAddress):7777 through Play Private."
    }elseif($kind){throw 'Expected Enter or LAN.'}
    $modes=@('DM','TDM','CTF','FREEZE','INSTAFREEZE','INSTAGIB')
    if($PreviewConversions -and $ShowSettings){$conversions='SALTRUN,RELAY,SURGE'}
    if($conversions -cin 'SALTRUN,RELAY,SURGE','SALTRUN,RELAY,SURGE,CIRCUIT'){
        $modes+=@('SALTRUN','RELAY','SURGE')
    }
    if($conversions -ceq 'SALTRUN,RELAY,SURGE,CIRCUIT' -and $release.ImageTag.StartsWith('player-') -and
       $release.PackageRoot -and (Test-Path -LiteralPath "$($release.PackageRoot)\Project\Source\ModArena\Conversion\CircuitMode.h" -PathType Leaf)){
        $modes+='CIRCUIT'
    }
    $mode=(Read-Host "Mode $($modes -join ', ') [DM]").Trim().ToUpperInvariant()
    if($mode){
        if($mode -notin $modes){throw 'Unknown mode.'}
        $job.Mode=$mode
    }
    $maps=@('PumpHouse','Foundry','Spillway')
    if($mode -eq 'CTF'){$maps=@('Sunlock','Cableworks')+$maps}
    if($mode -eq 'RELAY'){$maps=@('Sunlock','Cableworks')}
    if($mode -eq 'SALTRUN'){$maps=@('Saltworks');$job.Goal=2;$job.TimeLimit=0}
    if($mode -eq 'SURGE'){$maps=@('Conduit');$job.Profile='Surge';$job.Switches=2}
    $job.Arena=$maps[0]
    $map=''
    if($maps.Count -gt 1){$map=(Read-Host "Arena $($maps -join ', ') [$($job.Arena)]").Trim()}
    else{Write-Host "Arena $($job.Arena)"}
    if($map){
        $job.Arena=$maps|Where-Object {$_ -eq $map}
        if(!$job.Arena){throw 'Unknown arena for this mode.'}
    }
    if($mode -notin 'FREEZE','INSTAFREEZE','SALTRUN'){
        $limit=(Read-Host 'Score limit 1 to 30 [playlist default]').Trim()
        if($limit){
            if($limit -notmatch '^([1-9]|[12][0-9]|30)$'){throw 'Choose a score limit from 1 to 30.'}
            $job.Goal=[int]$limit
        }
    }elseif($mode -eq 'SALTRUN'){Write-Host 'First to two rounds. Buy for 20 seconds, then defend or secure a site.'}
    else{Write-Host 'First team to freeze every opponent wins.'}
    $custom=(Read-Host 'Customize rules, clock or movement? Y / Enter for defaults').Trim()
    if($custom -eq 'Y'){
        $rule=''
        if($mode -notin 'SURGE','CIRCUIT'){$rule=(Read-Host 'Profile Foundry or Orbit [Foundry]').Trim()}
        if($rule -eq 'Orbit'){$job.Profile='Orbit'}
        elseif($rule -and $rule -ne 'Foundry'){throw 'Unknown profile.'}
        if($mode -notin 'FREEZE','INSTAFREEZE','SALTRUN'){
            $clock=(Read-Host 'Minutes 0 to 60, 0 disables the clock [10]').Trim()
            if($clock){
                if($clock -notmatch '^(0|[1-9]|[1-5][0-9]|60)$'){throw 'Choose 0 to 60 minutes.'}
                $job.TimeLimit=60*[int]$clock
            }
        }
        $names=@('Low gravity','Double jump','Rocket jump','Bullet penetration')
        for($i=0;$i -lt $names.Count;$i++){
            if($mode -eq 'SURGE' -and $i -eq 1){Write-Host 'Surge includes double jump.';continue}
            $answer=(Read-Host "$($names[$i]) Y / Enter for off").Trim()
            if($answer -eq 'Y'){$job.Switches=$job.Switches -bor (1 -shl $i)}
            elseif($answer -and $answer -ne 'N'){throw 'Use Y, N or Enter.'}
        }
    }elseif($custom -and $custom -ne 'N'){throw 'Use Y, N or Enter.'}
}
if($ShowSettings){return $job}
Write-Host 'Starting Docker and checking the game files. Cold starts can take a few minutes.'
Write-Host 'Wait for the Windows UDP address before joining.' -ForegroundColor Yellow
Write-Host 'On the host PC launch ModArena and select Join server > Join Docker server.'
Write-Host 'Both players choose Ready up. The three-second countdown starts together.'
& $server @job
