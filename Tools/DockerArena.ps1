#requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('Build','Start','Stop','Status','Play','Proof')][string]$Step,
    [string]$Job='D:\MA\Linux59',
    [ValidatePattern('^[A-Za-z0-9_-]{1,22}$')][string]$Snapshot='Party',
    [ValidatePattern('^Archive[A-Za-z0-9_-]*$')][string]$ArchiveName='ArchiveParty',
    [ValidateSet('Game','RoundProof','Reconnect')][string]$Scenario='Game',
    [ValidateRange(1024,65535)][int]$Port=7777,
    [ValidateSet('DM','TDM','CTF','FREEZE','INSTAGIB','INSTAFREEZE','SALTRUN','SURGE','RELAY','CIRCUIT')][string]$Mode='DM',
    [ValidateSet('PumpHouse','Spillway','Foundry','Well','2Fort','Saltworks','Conduit','Sunlock','Cableworks')][string]$Arena='PumpHouse',
    [ValidateSet('Foundry','Orbit','Surge')][string]$Profile='Foundry',
    [string]$CommunityId,
    [string]$HostReceipt,
    [string]$HostReview,
    [Parameter(DontShow=$true)][string]$CommunityRoot,
    [ValidateRange(0,30)][int]$Goal=0,
    [ValidateRange(2,16)][int]$Slots=8,
    [ValidateRange(0,86400)][int]$TimeLimit=600,
    [ValidateRange(0,15)][int]$Switches=0,
    [string]$LanAddress,
    [string]$GuestAddress,
    [Parameter(DontShow=$true)][string]$StopFile,
    [string]$PackageRoot,
    [string]$Distro='ModArenaDocker',
    [ValidatePattern('^(?-i:5\.9|qa-[a-z0-9][a-z0-9-]{0,40}|player-[a-f0-9]{12})\z')][string]$ImageTag='5.9',
    [string]$ServerLog
)
$ErrorActionPreference='Stop'
$Mode=$Mode.ToUpperInvariant()
if($Arena -in 'Sunlock','Cableworks'){$Arena='2Fort'} # retired
$Arena=@('PumpHouse','Spillway','Foundry','Well','2Fort','Saltworks','Conduit') -eq $Arena | Select-Object -First 1
$Profile=@('Foundry','Orbit','Surge') -eq $Profile | Select-Object -First 1
if($Step -in 'Play','Start','Proof'){
    if($Mode -eq 'SALTRUN'){
        if(!$PSBoundParameters.ContainsKey('Arena')){$Arena='Saltworks'}
        if($Arena -ne 'Saltworks' -or $Goal -notin 0,2,3){throw 'Salt Run uses Saltworks with a two or three win target.'}
        if(!$Goal){$Goal=2}
        $TimeLimit=0
    }elseif($Mode -eq 'RELAY'){
        if(!$PSBoundParameters.ContainsKey('Arena')){$Arena='2Fort'}
        if($Arena -notin '2Fort','Well'){throw 'Relay requires 2Fort or Well.'}
    }elseif($Mode -eq 'CIRCUIT'){
        if($Profile -ne 'Foundry' -or $Arena -notin 'PumpHouse','Foundry','Spillway'){
            throw 'Circuit requires Foundry rules on PumpHouse, Foundry or Spillway.'
        }
        if($Scenario -ne 'Game' -or $Step -eq 'Proof'){throw 'Circuit requires a playable room.'}
    }elseif($Mode -eq 'SURGE'){
        if(!$PSBoundParameters.ContainsKey('Arena')){$Arena='Conduit'}
        if(!$PSBoundParameters.ContainsKey('Profile')){$Profile='Surge'}
        if($Arena -ne 'Conduit' -or $Profile -ne 'Surge'){throw 'Surge requires Conduit and the Surge profile.'}
        $Switches=$Switches -bor 2
    }elseif($Arena -in 'Saltworks','Conduit' -or ($Arena -in '2Fort','Well' -and $Mode -ne 'CTF')){
        throw 'Unsupported arena for this mode.'
    }
    if($Profile -eq 'Surge' -and $Mode -ne 'SURGE'){throw 'Surge profile requires Surge mode.'}
}
$isolated=$ImageTag.StartsWith('qa-')
$candidate=$isolated -and $ImageTag -cnotin 'qa-shipping','qa-nodebug'
$player=$ImageTag.StartsWith('player-')
$community=$PSBoundParameters.ContainsKey('CommunityId') -or $PSBoundParameters.ContainsKey('HostReceipt') -or
    $PSBoundParameters.ContainsKey('CommunityRoot') -or $PSBoundParameters.ContainsKey('HostReview')
if($community){
    . "$PSScriptRoot\CommunityHost.ps1"
    if($Step -ne 'Play' -or !($player -or $candidate) -or $Scenario -ne 'Game' -or
       $Mode -notin 'DM','TDM','CTF' -or $Profile -ne 'Foundry'){
        throw 'Community rules require a paired Play room using DM, TDM or CTF without another profile.'
    }
    Assert-ArenaHostId $CommunityId
    if($HostReceipt -cnotmatch '\A[0-9a-f]{64}(,[0-9a-f]{64}){0,3}\z' -or
       ($HostReview -and $HostReview -cnotmatch '\A[A-F0-9]{64}\z')){throw 'Expected a reviewed community receipt chain.'}
    if($CommunityRoot -and !$candidate){throw 'Custom community folders are available only for isolated QA.'}
    if(!$CommunityRoot){$CommunityRoot=Get-ArenaCommunityRoot}
}
$circuitLabel='SALTRUN,RELAY,SURGE,CIRCUIT'
$circuitHeader='Source\ModArena\Conversion\CircuitMode.h'
$debuggerOff='-ini:Engine:[ConsoleVariables]:GameplayDebugger.AutoCreateGameplayDebuggerManager=0'
if($candidate -and $Step -notin 'Status','Stop'){
    if(!$PackageRoot){throw 'A candidate requires its paired Windows Shipping package.'}
    if($Scenario -ne 'Game' -or $Step -eq 'Proof'){throw 'Use real menu input with a Shipping candidate.'}
}
if($player){
    if($Step -notin 'Start','Play','Status','Stop' -or $Scenario -ne 'Game'){
        throw 'A player tag can only run a promoted Game image.'
    }
    if($Step -in 'Start','Play' -and !$PackageRoot){throw 'Player activation requires the verified Shipping package root.'}
}
if($isolated -and ($LanAddress -or $GuestAddress)){throw 'QA images use loopback only.'}
if($ServerLog -and (!$isolated -or $Step -ne 'Play' -or $ServerLog -notmatch '^[a-zA-Z]:[\\/].+\.log$' -or (Test-Path -LiteralPath $ServerLog))){
    throw 'Use a fresh absolute .log path with QA Play.'
}
if($ServerLog){
    $statsPath=[IO.Path]::ChangeExtension($ServerLog,'stats')
    if(!(Test-Path -LiteralPath (Split-Path -Parent $ServerLog) -PathType Container) -or (Test-Path -LiteralPath $statsPath)){
        throw 'Select an existing report directory with space for a new .stats folder.'
    }
}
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
$image="modarena-server:$ImageTag"
$name="modarena-local-$Port"
if($isolated -or $player){$name+="-$ImageTag"}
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
function Test-CommunitySnapshot {
    $manifest=Get-Content -LiteralPath "$Job\$Snapshot\inputs.txt"
    foreach($file in 'ArenaModBrowser.cpp','Foundry.cpp'){
        $path="Source\ModArena\$file"
        $frozen="$Job\$Snapshot\$path"
        if(!(Test-Path -LiteralPath $frozen -PathType Leaf) -or
           "$((Get-FileHash -LiteralPath $frozen).Hash) $path" -cnotin $manifest){return $false}
        $marker=if($file -eq 'Foundry.cpp'){'HOST_PROFILE verified'}else{'-ArenaHostReceipt='}
        if(!(Select-String -LiteralPath $frozen -Quiet -SimpleMatch $marker)){return $false}
    }
    return $true
}
function Test-CatalogSnapshot {
    if(!(Test-CommunitySnapshot)){return $false}
    $manifest=Get-Content -LiteralPath "$Job\$Snapshot\inputs.txt"
    foreach($component in 'ArenaModBrowser','ArenaRunner','ArenaGear'){
        $path="Source\ModArena\$component.cpp"
        $file="$Job\$Snapshot\$path"
        if(!(Test-Path -LiteralPath $file -PathType Leaf) -or
           "$((Get-FileHash -LiteralPath $file).Hash) $path" -cnotin $manifest -or
           !(Select-String -LiteralPath $file -Quiet -SimpleMatch 'CatalogMask')){return $false}
    }
    return $true
}
function Test-ArtSnapshot {
    . "$PSScriptRoot\CommunityHost.ps1"
    return (Test-CatalogSnapshot) -and (Test-ArenaArtSource "$Job\$Snapshot" -Pinned)
}
function Test-ResourceSnapshot {
    . "$PSScriptRoot\CommunityHost.ps1"
    return (Test-CatalogSnapshot) -and (Test-ArenaResourceSource "$Job\$Snapshot" -Pinned)
}
function Test-IntervalSnapshot {
    . "$PSScriptRoot\CommunityHost.ps1"
    return (Test-CatalogSnapshot) -and (Test-ArenaIntervalSource "$Job\$Snapshot" -Pinned)
}
function Test-SeriesSnapshot {
    $path='Source\ModArena\Conversion\SaltRun.cpp'
    $source="$Job\$Snapshot\$path"
    if(!(Test-Path -LiteralPath $source -PathType Leaf)){return $false}
    $pin="$((Get-FileHash -LiteralPath $source).Hash) $path"
    return $pin -cin (Get-Content -LiteralPath "$Job\$Snapshot\inputs.txt") -and
        (Select-String -LiteralPath $source -Quiet -SimpleMatch 'TEXT("salt.overtime")')
}
$extended=$Mode -eq 'SALTRUN' -and $Goal -eq 3
if($extended -and $Step -in 'Start','Play','Proof' -and
   (!($candidate -or $player) -or !(Test-SeriesSnapshot))){
    throw 'The longer Salt Run series needs a paired release that supports overtime.'
}
function Test-CircuitSnapshot {
    # Never infer support from the live editor tree. The paired input check
    # verifies both frozen source trees and the archived client separately.
    $header="$Job\$Snapshot\$circuitHeader"
    if(!(Test-Path -LiteralPath $header -PathType Leaf)){return $false}
    $line="$((Get-FileHash -LiteralPath $header).Hash) $circuitHeader"
    return $line -cin (Get-Content -LiteralPath "$Job\$Snapshot\inputs.txt")
}
if($Mode -eq 'CIRCUIT' -and $Step -in 'Start','Play','Build' -and
   (!($candidate -or $player) -or !(Test-CircuitSnapshot))){
    throw 'Circuit needs a paired Shipping release that includes CircuitMode.h.'
}
function Assert-Snapshot {
    $manifest="$Job\$ArchiveName\stage-complete.txt"
    if(!(Test-Path $manifest) -or (Get-FileHash -LiteralPath $manifest).Hash -ne (Get-FileHash -LiteralPath "$Job\$Snapshot\inputs.txt").Hash){throw "Unverified stage $stage"}
    $stamp=(Get-FileHash -LiteralPath $manifest).Hash.ToLowerInvariant()
    if($player -and $ImageTag -cne ('player-'+$stamp.Substring(0,12))){
        throw "Player tag does not match the frozen $Snapshot manifest."
    }
    if($PackageRoot){
        & "$PSScriptRoot\TestPartyPair.ps1" -PackageRoot $PackageRoot -ServerRoot "$Job\$Snapshot" -CheckArchive | Out-Host
        $shipping=(Test-Path -LiteralPath "$PackageRoot\configuration.txt") -and
            (Get-Content -LiteralPath "$PackageRoot\configuration.txt" -Raw).Trim() -ceq 'Shipping'
        if($player -and !$shipping){throw 'Player activation requires a Shipping package.'}
        if($candidate -and !$shipping){throw 'A candidate requires a Shipping package.'}
        if($Step -eq 'Proof' -and $shipping){
            throw 'Shipping uses -Step Play and real menu input. Development automation switches are unavailable.'
        }
    }
    # Play runs the packaged release. Later editor work must not invalidate that pair.
    $client=if($isolated -or $player -or $Step -in @('Proof','Play')){"$Job\Cook-$Snapshot\Project"}else{$root}
    foreach($row in Get-Content $manifest){
        $path=$row.Substring(65)
        if($path -like 'Source*' -and $path -like '*.h' -and (Get-FileHash -LiteralPath (Join-Path $client $path)).Hash -ne $row.Substring(0,64)){
            throw "Server and Windows client differ at $path"
        }
    }
    return $stamp
}
function Assert-ArenaImage([string]$image,[string]$stamp,[string]$ExpectedConversions){
    $config=Invoke-LocalDocker image inspect --format '{{json .Config}}' $image | ConvertFrom-Json
    if($config.Labels.'io.modarena.inputs' -cne $stamp){throw "Image $image does not match the complete $Snapshot manifest."}
    if(($player -or $isolated) -and $config.WorkingDir -cne '/opt/shipping'){throw 'Unexpected Shipping runtime location.'}
    if(($community -or ($Step -eq 'Build' -and $candidate -and $supportReceipts)) -and
       ($config.Labels.'io.modarena.community' -cne 'receipts-v1' -or $config.User -cne '19001:19001')){
        throw 'The selected server image does not support reviewed community profiles.'
    }
    if($Step -eq 'Build' -and $candidate -and $supportCatalog -and $config.Labels.'io.modarena.catalog' -cne 'arena@1'){
        throw 'The selected server image does not support reviewed equipment packs.'
    }
    if($Step -eq 'Build' -and $candidate -and $supportArt){
        . "$PSScriptRoot\CommunityHost.ps1"
        Assert-ArenaArtImage $config
        if($supportResources){Assert-ArenaResourceImage $config}
        if($supportIntervals){Assert-ArenaIntervalImage $config}
    }
    if(($extended -or ($Step -eq 'Build' -and $candidate -and $supportSeries)) -and
       $config.Labels.'io.modarena.series' -cne 'overtime-v1'){
        throw 'The selected server image does not support Salt Run overtime.'
    }
    if($Mode -eq 'CIRCUIT' -and $config.Labels.'io.modarena.conversions' -cne $circuitLabel){
        throw 'The selected server image does not advertise Circuit.'
    }
    if($ExpectedConversions -and $config.Labels.'io.modarena.conversions' -cne $ExpectedConversions){
        throw 'Candidate conversions do not match the verified snapshot.'
    }
}
function Start-ArenaContainer {
    $stamp=Assert-Snapshot
    if($community -and !(Test-CommunitySnapshot)){throw 'The paired game lacks community host receipt checks.'}
    Assert-ArenaImage $image $stamp
    $build=Get-Content "$engine\Build\Build.version" -Raw|ConvertFrom-Json
    if($build.MajorVersion -ne 5 -or $build.MinorVersion -ne 9 -or $build.Changelist -ne 61469031){throw 'Recheck the source and installed client network versions.'}
    $opts=@('run','-d','--name',$name,'--label','io.modarena.local=1','--cap-drop=ALL','--security-opt','no-new-privileges:true',
        '--init','--stop-timeout','20','--log-opt','max-size=12m','--log-opt','max-file=3',
        '-p',"127.0.0.1:$($Port):7777/udp",'-e',"SCENARIO=$Scenario",'-e',"MODE=$Mode",'-e',"ARENA=$Arena",
        '-e',"GOAL=$Goal",'-e',"SWITCHES=$Switches",'-e',"PROFILE=$Profile",'-e',"TIME_LIMIT=$TimeLimit",'-e','NETWORK_VERSION=61469031')
    $opts+=@('-e',"SLOTS=$Slots")
    if($isolated -or $player){$opts+='--pull=never'}
    if(!$isolated -and $Step -ne 'Proof'){
        $runtime=if($player){'/opt/shipping'}else{'/opt/modarena'}
        $opts+=@('-v',"modarena-save-$($Port):$runtime/ModArena/Saved")
    }
    if($community){
        $script:communityStage=New-ArenaHostStage $CommunityId $CommunityRoot $HostReceipt $HostReview
        if($communityStage.CatalogMask){
            $label=Invoke-LocalDocker image inspect --format '{{index .Config.Labels "io.modarena.catalog"}}' $image
            if(!(Test-CatalogSnapshot) -or $label -cne 'arena@1'){
                throw 'This server does not support arena@1 packs. Use a matching build or a numeric profile.'
            }
        }
        if($communityStage.CatalogArt.Count){
            if(!(Test-ArtSnapshot)){throw 'The paired server lacks API 3 artwork support.'}
            $imageConfig=Invoke-LocalDocker image inspect --format '{{json .Config}}' $image | ConvertFrom-Json
            Assert-ArenaArtImage $imageConfig
            # Art stays in the reviewed read-only mount. Pass the capability only.
            $opts+=@('-e','COMMUNITY_ART=glyphs-v1')
            if($communityStage.CatalogResources){
                if(!(Test-ResourceSnapshot)){throw 'The paired server lacks API 4 resource support.'}
                Assert-ArenaResourceImage $imageConfig
                $opts+=@('-e','COMMUNITY_RESOURCES=charges-v1')
                if($communityStage.CatalogIntervals){
                    if(!(Test-IntervalSnapshot)){throw 'The paired server lacks API 5 action timing support.'}
                    Assert-ArenaIntervalImage $imageConfig
                    $opts+=@('-e','COMMUNITY_INTERVALS=intervals-v1')
                }
            }
        }
        $source=Get-WSLDirectory $communityStage.Path
        $opts+=@('--mount',"type=bind,src=$source,dst=/opt/shipping/ModArena/Saved/CommunityMods,readonly",
            '-e',"COMMUNITY_ID=$($communityStage.Id)",'-e',"HOST_RECEIPT=$HostReceipt")
    }
    $id=Invoke-LocalDocker @opts $image
    Write-Host "Container $id"
    $script:created=$id
    # A cold Linux filesystem can take over a minute to page in the
    # server. Exit promptly on a stopped container and wait for real health.
    $startup=[Diagnostics.Stopwatch]::StartNew()
    $nextNotice=15
    while($startup.Elapsed.TotalSeconds -lt 150){
        $state=Invoke-LocalDocker inspect --format '{{.State.Status}} {{.State.Health.Status}}' $id
        if($state -eq 'running healthy'){
            if($community){
                $count=$HostReceipt.Split(',').Length
                $startupLog=Invoke-LocalDocker logs $id 2>&1
                if($startupLog -match 'HOST_PROFILE refused'){throw 'The server refused the community plan.'}
                if(!($startupLog -match "HOST_PROFILE verified packages=$count\b")){
                    Start-Sleep -Seconds 1
                    continue
                }
            }
            if($Step -eq 'Play'){Write-Host 'Linux server ready. Connecting the Windows game port...'}
            else{Write-Host "Linux server ready on UDP $Port."}
            return
        }
        if($state -notlike 'running *'){break}
        if($startup.Elapsed.TotalSeconds -ge $nextNotice){
            Write-Host "Waiting for the Linux game server ($([int]$startup.Elapsed.TotalSeconds) seconds)..."
            $nextNotice+=15
        }
        Start-Sleep -Seconds 1
    }
    Invoke-LocalDocker logs --tail 30 $id
    throw "Server failed startup ($state)"
}
function Stop-ArenaContainer([string]$which){
    $owner=(Invoke-LocalDocker inspect --format '{{json .Config.Labels}}' $which | ConvertFrom-Json).'io.modarena.local'
    if($owner -ne '1'){throw 'This is not a managed ModArena instance.'}
    Invoke-LocalDocker stop -t 20 $which
    try{
        if($Step -eq 'Play' -and $ServerLog){
            Invoke-LocalDocker logs $which 2>&1 | Set-Content -LiteralPath $ServerLog -Encoding UTF8
            if(Select-String -LiteralPath $ServerLog -SimpleMatch 'STATS session=' -Quiet){
                $stats=New-Item -ItemType Directory -Path $statsPath
                Invoke-LocalDocker cp "${which}:/opt/shipping/ModArena/Saved/Stats/." (Get-WSLDirectory $stats.FullName)
            }
        }
    }finally{Invoke-LocalDocker rm $which}
}
$created=$null
$communityStage=$null
switch($Step){
    Build {
        $stamp=Assert-Snapshot
        if(!(Test-Path "$stage\ModArena\Binaries\Linux\ModArenaServer")){throw 'Missing ELF server'}
        $path=Get-WSLDirectory $stage
        $context=Get-WSLDirectory $dir
        $options=@()
        if($ImageTag -ceq 'qa-nodebug'){
            if(!$PackageRoot){throw 'Check the matching Shipping package before deriving the server.'}
            $parent='modarena-server:qa-shipping'
            Assert-ArenaImage $parent $stamp
            $original=Invoke-LocalDocker image inspect --format '{{.Id}}' $parent
            $before=@(Invoke-LocalDocker run --rm --pull=never --network none $parent --check)
            $file=(Get-WSLDirectory $PSScriptRoot)+'/ShippingPairNoDebug.Dockerfile'
            Invoke-LocalDocker build --network=none --pull=false -f $file -t $image $context
            if($original -ne (Invoke-LocalDocker image inspect --format '{{.Id}}' $parent)){
                throw 'The QA base image changed during derivation.'
            }
            Assert-ArenaImage $image $stamp
            $after=@(Invoke-LocalDocker run --rm --pull=never --network none $image --check)
            if(@($after -ceq $debuggerOff).Count -ne 1 -or (($after -cne $debuggerOff) -join "`n") -cne ($before -join "`n")){
                throw 'Unexpected changes to server startup arguments.'
            }
            $after
            break
        }
        if($isolated){
            # Reuse the existing runtime without rebuilding apt dependencies.
            # Its tag, assets, named container and persistent save volume stay intact.
            $base=Invoke-LocalDocker image inspect --format '{{.Id}}' modarena-server:5.9
            $file=(Get-WSLDirectory $PSScriptRoot)+'/ShippingPair.Dockerfile'
            $target='shipping'
            if($candidate){
                if(Invoke-LocalDocker image ls --quiet --filter "reference=$image"){
                    throw "Candidate $image already exists. Choose a fresh QA tag."
                }
                $target='candidate'
            }
            $options=@('--network=none','--pull=false','--target',$target,'-f',$file)
            if($candidate){
                $conversions=if(Test-CircuitSnapshot){$circuitLabel}else{'SALTRUN,RELAY,SURGE'}
                $options+=@('--build-arg',"MODARENA_CONVERSIONS=$conversions")
                $supportSeries=Test-SeriesSnapshot
                if($supportSeries){$options+=@('--build-arg','MODARENA_SERIES=overtime-v1')}
                $supportCatalog=Test-CatalogSnapshot
                if($supportCatalog){$options+=@('--build-arg','MODARENA_CATALOG=arena@1')}
                $supportArt=$supportCatalog -and (Test-ArtSnapshot)
                if($supportArt){$options+=@('--build-arg','MODARENA_ART=glyphs-v1')}
                $supportResources=$supportArt -and (Test-ResourceSnapshot)
                if($supportResources){$options+=@('--build-arg','MODARENA_RESOURCES=charges-v1')}
                $supportIntervals=$supportResources -and (Test-IntervalSnapshot)
                if($supportIntervals){$options+=@('--build-arg','MODARENA_INTERVALS=intervals-v1')}
                $supportReceipts=Test-CommunitySnapshot
                if($supportReceipts){$options+=@('--build-arg','MODARENA_COMMUNITY=receipts-v1')}
            }
        }
        Invoke-LocalDocker build @options --build-context "stage=$path" --label "io.modarena.inputs=$stamp" -t $image $context
        if($candidate){Assert-ArenaImage $image $stamp $conversions}
        $startup=@(Invoke-LocalDocker run --rm --pull=never --network none $image --check)
        if($candidate -and (@($startup -ceq $debuggerOff).Count -ne 1 -or '-HumansOnly' -cnotin $startup)){
            throw 'Candidate failed the debugger or human-only server startup check.'
        }
        $startup
        if($isolated -and $base -ne (Invoke-LocalDocker image inspect --format '{{.Id}}' modarena-server:5.9)){
            throw 'The desktop image changed during QA packaging.'
        }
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
        }finally{
            if($created){Stop-ArenaContainer $created}
            if($communityStage){Remove-ArenaHostStage $communityStage}
        }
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
