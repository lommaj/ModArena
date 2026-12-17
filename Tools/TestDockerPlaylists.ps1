#requires -Version 7.4
# One fresh container and two isolated packaged clients per row on loopback.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [ValidateRange(1024,65535)][int]$Port=17779,
    [string]$Snapshot='Party',
    [string]$ArchiveName='ArchiveParty',
    [ValidateSet('DM','TDM','CTF','FREEZE','INSTAFREEZE','INSTAGIB')]
    [string[]]$Modes=@('DM','TDM','CTF','FREEZE','INSTAFREEZE','INSTAGIB')
)
$ErrorActionPreference='Stop'
$cases=@(
    'DM PumpHouse Foundry 3 0'
    'TDM Spillway Orbit 5 3'
    'CTF Sunlock Foundry 2 1'
    'CTF Cableworks Orbit 3 8'
    'INSTAGIB Foundry Foundry 10 4'
    'FREEZE PumpHouse Orbit 5 2'
    'INSTAFREEZE Spillway Foundry 2 15'
)
foreach($row in $cases){
    $mode,$map,$profile,$goal,$bits=$row.Split(' ')
    if($mode -notin $Modes){continue}
    $options=@{Step='Proof';Scenario='Game';Port=$Port;Snapshot=$Snapshot;ArchiveName=$ArchiveName
        PackageRoot=$PackageRoot;Mode=$mode;Arena=$map;Profile=$profile;Goal=$goal;Switches=$bits}
    Write-Output "Checking $row"
    $server=$clients=$null
    & "$PSScriptRoot\DockerArena.ps1" @options | ForEach-Object {
        if($_ -match '^Evidence in (.+)$'){$clients=$Matches[1]}
        if($_ -match '^Passed Game in (.+)$'){$server=$Matches[1]}
    }
    if(!$server -or !$clients){throw "No log locations for $row"}
    Write-Output "Server $server"
    Write-Output "Clients $clients"
    $log=Get-Content -LiteralPath $server -Raw
    $actualGoal=if($mode -like '*FREEZE'){
        $src="$PackageRoot\Project\Source\ModArena\ArenaFreeze.cpp"
        if((Test-Path -LiteralPath $src) -and (Get-Content -LiteralPath $src -Raw).Contains('ICE reset round=')){
            [Math]::Max(3,[int]$goal)
        }else{1}
    }else{$goal}
    $markers=@(
        "FRONT stage=Room mode=$mode arena=$map goal=$actualGoal bits=$bits"
        "LOCATION $map practice=0"
        "ARENA $($profile.ToUpperInvariant()) opponents=0"
        'ROOM dedicated countdown players=2 ready=2 automatic=0 humansOnly=1'
        "FRONT live $mode players=2 opponents=0"
    )
    $offset=0
    foreach($marker in $markers){
        $pattern=[regex]::Escape($marker)+'(?=\s|$)'
        $hits=[regex]::Matches($log,$pattern)
        if($hits.Count -ne 1 -or $hits[0].Index -lt $offset){throw "Expected '$marker' once and in order in $server"}
        $offset=$hits[0].Index
    }
    foreach($player in 'First','Second'){
        $file=Join-Path $clients "$player\Client.log"
        $client=Get-Content -LiteralPath $file -Raw
        if($client -notmatch "SESSION geometry $map targets=0\b"){throw "Wrong arena or bot count in $file"}
    }
    "PASS $mode $map $profile goal=$actualGoal switches=$bits players=2"
}
