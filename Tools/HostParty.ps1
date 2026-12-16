#requires -Version 5.1
[CmdletBinding()]
param([switch]$Local,[switch]$Check,[Parameter(DontShow=$true)][string]$StopFile)
$ErrorActionPreference='Stop'
$server=Join-Path $PSScriptRoot 'DockerArena.ps1'
if($Check){& $server -Step Status;return}
Write-Host 'MODARENA     /     TWO-PLAYER SERVER' -ForegroundColor Cyan
Write-Host 'Keep this window open. Ctrl+C ends the server. No public listing.'
$job=@{Step='Play';Snapshot='TeamPlay';ArchiveName='ArchiveTeamPlay'}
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
    $mode=(Read-Host 'Mode DM, TDM, CTF, FREEZE, INSTAFREEZE or INSTAGIB [DM]').Trim().ToUpperInvariant()
    if($mode){$job.Mode=$mode}
    if($mode -eq 'CTF'){$job.Arena='Sunlock'}
    $map=(Read-Host 'Arena PumpHouse, Foundry, Spillway, or for CTF Sunlock and Cableworks [default]').Trim()
    if($map){
        $job.Arena=@('PumpHouse','Foundry','Spillway','Sunlock','Cableworks')|Where-Object {$_ -eq $map}
        if(!$job.Arena){throw 'Unknown arena.'}
    }
    $limit=(Read-Host 'Score limit 1 to 30 [playlist default]').Trim()
    if($limit){$job.Goal=[int]$limit}
}
Write-Host 'On the host PC launch ModArena and select Join server > Join Docker server.'
Write-Host 'Both players choose Ready up. The three-second countdown starts together.'
& $server @job
