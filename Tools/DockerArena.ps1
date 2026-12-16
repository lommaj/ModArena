#requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('Build','Start','Stop','Status','Play','Proof')][string]$Step,
    [string]$Job='D:\MA\Linux59',
    [string]$Snapshot='Party',
    [ValidatePattern('^Archive[A-Za-z0-9_-]*$')][string]$ArchiveName='ArchiveParty',
    [ValidateSet('Game','RoundProof','Reconnect')][string]$Scenario='Game',
    [ValidateRange(1024,65535)][int]$Port=7777,
    [ValidateSet('DM','TDM','CTF','FREEZE','INSTAGIB','INSTAFREEZE')][string]$Mode='DM',
    [ValidateSet('PumpHouse','Spillway','Foundry','Cableworks','Sunlock')][string]$Arena='PumpHouse',
    [ValidateSet('Foundry','Orbit')][string]$Profile='Foundry',
    [ValidateRange(0,30)][int]$Goal=0,
    [ValidateRange(0,86400)][int]$TimeLimit=600,
    [ValidateRange(0,15)][int]$Switches=0,
    [string]$LanAddress,
    [string]$GuestAddress,
    [Parameter(DontShow=$true)][string]$StopFile,
    [string]$PackageRoot,
    [string]$Distro='ModArenaDocker'
)
$ErrorActionPreference='Stop'
if($StopFile -and ($Step -ne 'Play' -or $LanAddress -or $GuestAddress -or $StopFile -notmatch '^[a-zA-Z]:[\\/]')){
    throw 'The stop file requires local Play and an absolute drive path.'
}
if(($LanAddress -or $GuestAddress) -and ($Step -ne 'Play' -or !$LanAddress -or !$GuestAddress)){
    throw 'To invite one LAN guest use -Step Play with both -LanAddress and -GuestAddress.'
}
if($Step -eq 'Proof' -and $PSVersionTable.PSVersion -lt [Version]'7.4'){throw 'Test automation requires PowerShell 7.4.'}
$root=Split-Path $PSScriptRoot -Parent
$dir="$root\Deploy\Docker"
$stage="$Job\$ArchiveName\LinuxServer"
$image='modarena-server:5.9'
$name="modarena-local-$Port"
$engine="$HOME\Epic Games\UE_5.9\Engine"
$python="$engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
function Invoke-LocalDocker {
    & wsl.exe -d $Distro -u root --exec docker @args
    if($LASTEXITCODE){ throw "Docker operation failed ($($args[0]))."}
}
function Get-WSLDirectory([string]$folder){
    $p=(Resolve-Path -LiteralPath $folder).Path
    if($p -notmatch '^([a-zA-Z]):\\'){throw "Expected local drive for $folder"}
    return '/mnt/'+$Matches[1].ToLowerInvariant()+$p.Substring(2).Replace('\','/')
}
function Assert-Snapshot {
    $manifest="$Job\$ArchiveName\stage-complete.txt"
    if(!(Test-Path $manifest) -or (Get-FileHash -LiteralPath $manifest).Hash -ne (Get-FileHash -LiteralPath "$Job\$Snapshot\inputs.txt").Hash){throw "Unverified stage $stage"}
    if($Step -eq 'Proof' -and $PackageRoot){
        & "$PSScriptRoot\TestPartyPair.ps1" -PackageRoot $PackageRoot -ServerRoot "$Job\$Snapshot" | Out-Host
    }
    # Play runs the packaged release. Later editor work must not invalidate that pair.
    $client=if($Step -in @('Proof','Play')){"$Job\Cook-$Snapshot\Project"}else{$root}
    foreach($row in Get-Content $manifest){
        $path=$row.Substring(65)
        if($path -like 'Source*' -and $path -like '*.h' -and (Get-FileHash -LiteralPath (Join-Path $client $path)).Hash -ne $row.Substring(0,64)){
            throw "Server and Windows client differ at $path"
        }
    }
    return (Get-FileHash $manifest).Hash.ToLowerInvariant()
}
function Start-ArenaContainer {
    $stamp=Assert-Snapshot
    $label=(Invoke-LocalDocker image inspect --format '{{json .Config.Labels}}' $image | ConvertFrom-Json).'io.modarena.inputs'
    if($label -ne $stamp){throw "Container is stale. Run -Step Build for $Snapshot."}
    $build=Get-Content "$engine\Build\Build.version" -Raw|ConvertFrom-Json
    if($build.MajorVersion -ne 5 -or $build.MinorVersion -ne 9 -or $build.Changelist -ne 61469031){throw 'Recheck the source and installed client network versions.'}
    $opts=@('run','-d','--name',$name,'--label','io.modarena.local=1','--cap-drop=ALL','--security-opt','no-new-privileges:true',
        '--init','--stop-timeout','20','--log-opt','max-size=12m','--log-opt','max-file=3',
        '-p',"127.0.0.1:$($Port):7777/udp",'-e',"SCENARIO=$Scenario",'-e',"MODE=$Mode",'-e',"ARENA=$Arena",
        '-e',"GOAL=$Goal",'-e',"SWITCHES=$Switches",'-e',"PROFILE=$Profile",'-e',"TIME_LIMIT=$TimeLimit",'-e','NETWORK_VERSION=61469031')
    if($Step -ne 'Proof'){$opts+=@('-v',"modarena-save-$($Port):/opt/modarena/ModArena/Saved")}
    $id=Invoke-LocalDocker @opts $image
    Write-Host "Container $id"
    $script:created=$id
    for($i=0;$i -lt 65;$i++){
        $state=Invoke-LocalDocker inspect --format '{{.State.Status}} {{.State.Health.Status}}' $id
        if($state -eq 'running healthy'){Write-Host "Server listening on Windows via the local bridge on UDP $Port"; return}
        if($state -notlike 'running *'){break}
        Start-Sleep -Seconds 1
    }
    Invoke-LocalDocker logs --tail 30 $id
    throw "Server failed startup ($state)"
}
function Stop-ArenaContainer([string]$which){
    $owner=(Invoke-LocalDocker inspect --format '{{json .Config.Labels}}' $which | ConvertFrom-Json).'io.modarena.local'
    if($owner -ne '1'){throw 'This is not a managed ModArena instance.'}
    Invoke-LocalDocker stop -t 20 $which
    Invoke-LocalDocker rm $which
}
$created=$null
switch($Step){
    Build {
        $stamp=Assert-Snapshot
        if(!(Test-Path "$stage\ModArena\Binaries\Linux\ModArenaServer")){throw 'Missing ELF server'}
        $path=Get-WSLDirectory $stage
        $context=Get-WSLDirectory $dir
        Invoke-LocalDocker build --build-context "stage=$path" --label "io.modarena.inputs=$stamp" -t $image $context
        Invoke-LocalDocker run --rm --network none $image --check
    }
    Start {Start-ArenaContainer}
    Status {Invoke-LocalDocker ps -a --filter "name=^/$name$" --format '{{.Names}} {{.Status}} {{.Ports}}'}
    Stop {Stop-ArenaContainer $name}
    Play {
        try{
            Start-ArenaContainer
            $bridge=@('-B',"$PSScriptRoot\DockerLoopback.py",'--distro',$Distro,'--port',"$Port")
            if($StopFile){$bridge+=@('--stop-file',$StopFile)}
            if($LanAddress){$bridge+=@('--lan-address',$LanAddress,'--guest-address',$GuestAddress)}
            & $python @bridge
            if($LASTEXITCODE){throw 'Loopback bridge exited.'}
        }finally{if($created){Stop-ArenaContainer $created}}
    }
    Proof {
        $result=New-Item -ItemType Directory -Path "$root\Saved\DockerProof\$(Get-Date -Format yyyyMMdd-HHmmss)-$Scenario-$PID" -Force
        $serverLog=Join-Path $result Server.log
        $test=@{Game='Room'; RoundProof='Deathmatch'; Reconnect='Reconnect'}[$Scenario]
        try{
            Start-ArenaContainer
            $clientOptions=@{PairedProject="$Job\Cook-$Snapshot\Project"}
            if($PackageRoot){$clientOptions.PackageRoot=$PackageRoot}
            & "$PSScriptRoot\TestDockerClients.ps1" -WslRelay -Distro $Distro -Scenario $test @clientOptions -Port $Port -Switches $Switches
        }finally{
            if($created){
                try{ Invoke-LocalDocker logs $created 2>&1 | Set-Content -LiteralPath $serverLog }
                finally{Stop-ArenaContainer $created}
            }
        }
        $text=Get-Content $serverLog -Raw
        $marker=@{Game='ROOM dedicated countdown players=2 ready=2 automatic=0 humansOnly=1';RoundProof='SESSION DM rematch verified';Reconnect='SESSION reconnect verified'}[$Scenario]
        if(!$text.Contains($marker) -or $text -match 'Error: (ROOM|SESSION)|Fatal error|Ensure condition failed' -or ($Scenario -ne 'Game' -and !$text.Contains('SESSION server complete'))){throw "Server proof failed in $serverLog"}
        Write-Output "Passed $Scenario in $serverLog"
    }
}
