#requires -Version 7.4
<#
    Start the matching dedicated server before running this test. Use a
    private network or publish Docker UDP only on 127.0.0.1. For example,
    .\Tools\TestDockerClients.ps1 -WslRelay -PackageRoot C:\Path\To\Job

    Deathmatch and Reconnect use a fresh server each. Use the Entry map with
    ?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?Practice=0
    and -NetProof -DmProof for Deathmatch or -NetProof -SessionStress for
    Reconnect. For Room append ?Front=Room and use -HumansOnly without
    -NetProof. Only use the project's scoped source-release compatibility
    setting when the actual client and server are built from matching code.
#>
[CmdletBinding()]
param(
    [string]$Address='127.0.0.1',
    [ValidateRange(1024,65535)][int]$Port=7777,
    [ValidateSet('Deathmatch','Reconnect','Room')][string]$Scenario='Deathmatch',
    [string]$PackageRoot,
    [string]$PairedProject,
    [string]$ClientBinary,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$ServerLog,
    [ValidateRange(0,15)][int]$Switches=0,
    [ValidateRange(20,300)][int]$TimeoutSeconds=105,
    [switch]$WslRelay,
    [string]$Distro='ModArenaDocker',
    [string]$Python="$EngineRoot\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
)
$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
if($Address -eq 'localhost'){$Address='127.0.0.1'}
$ip=$null
if(![Net.IPAddress]::TryParse($Address,[ref]$ip) -or $ip.AddressFamily -ne 'InterNetwork'){
    throw 'Use an IPv4 loopback or private test server address.'
}
$Address=$ip.ToString()
$octets=$ip.GetAddressBytes()
$private=($octets[0] -eq 10 -or ($octets[0] -eq 192 -and $octets[1] -eq 168) -or
    ($octets[0] -eq 172 -and $octets[1] -ge 16 -and $octets[1] -le 31))
if(!$private -and $Address -ne '127.0.0.1'){throw 'Use a loopback or private LAN endpoint for this proof.'}
if($WslRelay -and $Address -ne '127.0.0.1'){throw 'The WSL relay is local only.'}
if($PackageRoot -and $ClientBinary){throw 'Choose either PackageRoot or ClientBinary.'}
$prefix=@()
# Keep reproducible checks for archived pairs. Only a frozen source that
# explicitly checks the former counts authorizes a legacy result.
$legacyDM=$false
if($Scenario -eq 'Deathmatch' -and ($PackageRoot -or $PairedProject)){
    $proofSource=if($PackageRoot){Join-Path $PackageRoot 'Project'}else{$PairedProject}
    $runner=Get-Content -LiteralPath (Join-Path $proofSource 'Source\ModArena\ArenaRunner.cpp') -Raw
    $legacyDM=$runner.Contains('Target->SoftPieces.Num()!=(bReduced?0:8)') -and $runner.Contains('Target->Removed.Num()!=3')
}
if($PackageRoot){
    $relative='Archive\Windows\ModArena\Binaries\Win64\ModArena.exe'
    $ClientBinary=Join-Path $PackageRoot $relative
    $hash=(Get-FileHash -LiteralPath $ClientBinary -Algorithm SHA256).Hash
    if("$hash $relative" -notin (Get-Content -LiteralPath "$PackageRoot\archive-sha256.txt")){
        throw 'Packaged client hash mismatch.'
    }
    # A packaged proof is paired with the frozen server project, even after
    # work on the next editor build has started.
    $source=if($PairedProject){$PairedProject}else{$project}
    $headers='ArenaMode.h','Conversion\SaltRun.h'
    foreach($file in $headers){
        $packaged=Get-FileHash -LiteralPath "$PackageRoot\Project\Source\ModArena\$file"
        $current=Get-FileHash -LiteralPath "$source\Source\ModArena\$file"
        if($current.Hash -ne $packaged.Hash){throw "Stale client header $file. Refresh the release pair."}
    }
}
if($ClientBinary){
    $exe=Get-Item -LiteralPath $ClientBinary
    if($exe.Name -ne 'ModArena.exe' -or $exe.Directory.Name -ne 'Win64'){throw 'Expected a staged Win64 ModArena.exe'}
}else{
    $exe=Get-Item -LiteralPath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
    $prefix=@("$project\ModArena.uproject")
    if($PairedProject){
        $prefix=@((Resolve-Path -LiteralPath "$PairedProject\ModArena.uproject").Path)
        if(!(Test-Path -LiteralPath "$PairedProject\Binaries\Win64\UnrealEditor-ModArena.dll")){throw 'Missing paired client DLL'}
    }
}
$folder=(New-Item -ItemType Directory -Path "$project\Saved\DockerClients\$Scenario-$(Get-Date -Format yyyyMMdd-HHmmss)-$([guid]::NewGuid().ToString('N'))").FullName
Write-Output "Testing $Scenario at $Address port $Port using $($exe.FullName)"
Write-Output "Evidence in $folder"
$endpoint="$($Address):$Port"
$stopFile=Join-Path $folder 'StopRelay.flag'
$relay=$null
$jobs=[Collections.Generic.List[object]]::new()
function Start-ArenaPrivateChild([string]$Program,[string[]]$Arguments){
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$Program
    $start.WorkingDirectory=$project
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.UseShellExecute=$false
    $start.RedirectStandardOutput=$true
    foreach($argument in $Arguments){$start.ArgumentList.Add($argument)}
    $result=[Diagnostics.Process]::Start($start)
    $result.BeginOutputReadLine()
    return $result
}
function Start-ArenaDockerClient([string]$Role){
    $dir=(New-Item -ItemType Directory -Path (Join-Path $folder $Role)).FullName
    $log=Join-Path $dir 'Client.log'
    $options=$prefix+@($endpoint,'-game','-nullrhi','-unattended','-nosound','-NoShaderCompile','-NoLiveCoding',
        '-nop4','-NoSplash','-NoSteam','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False','-ExecCmds=t.MaxFPS 120',"-AbsLog=$log","-UserDir=$dir")
    if(!$private){$options+='-MULTIHOME=127.0.0.1'}
    if($Scenario -eq 'Room'){
        $options+='-RoomProof'
    }else{
        $options+=@('-NetProof',"-ExpectSwitches=$Switches")
        if($Role -eq 'First'){$options+='-LowEffects'}
        if($Scenario -eq 'Deathmatch'){$options+='-DmProof'}
        else{
            $options+=@('-SessionStress','-PktLag=60','-PktLagVariance=20','-PktLoss=2')
            if($Role -eq 'Return'){$options+='-ReturnProof'}
        }
    }
    $child=Start-ArenaPrivateChild $exe.FullName $options
    $jobs.Add([pscustomobject]@{Role=$Role;Child=$child;Log=$log})
}

try{
    if($WslRelay){
        $relay=Start-ArenaPrivateChild (Resolve-Path -LiteralPath $Python).Path @(
            '-B',"$PSScriptRoot\DockerLoopback.py",'--distro',$Distro,'--port',"$Port",'--stop-file',$stopFile)
        Start-Sleep -Milliseconds 750
        if($relay.HasExited){throw 'Relay could not start. Check the local port and WSL distro.'}
    }
    $clock=[Diagnostics.Stopwatch]::StartNew()
    Start-ArenaDockerClient 'First'
    if($Scenario -eq 'Reconnect'){Start-Sleep -Seconds 4}
    Start-ArenaDockerClient 'Second'
    while($clock.Elapsed.TotalSeconds -lt $TimeoutSeconds){
        if($relay -and $relay.HasExited){throw 'WSL loopback bridge disconnected'}
        $done=@($jobs | Where-Object {$_.Child.HasExited})
        foreach($job in $done){
            if($job.Child.ExitCode){throw "$($job.Role) exited $($job.Child.ExitCode). See $($job.Log)"}
        }
        if($Scenario -eq 'Reconnect' -and $jobs.Count -eq 2 -and $done.Count){
            if($done.Count -ne 1 -or !(Select-String -LiteralPath $done[0].Log -Pattern 'SESSION client reconnecting' -Quiet)){
                throw 'The first departure did not follow the reconnect handshake'
            }
            Start-Sleep -Seconds 2
            Start-ArenaDockerClient 'Return'
        }
        if($done.Count -eq $jobs.Count){break}
        Start-Sleep -Milliseconds 250
    }
    $ids=@()
    $scores=@()
    $waiting=0
    foreach($job in $jobs){
        if(!$job.Child.HasExited){throw "Timed out after $TimeoutSeconds seconds. See $($job.Log)"}
        $text=Get-Content -LiteralPath $job.Log -Raw
        if(!$text.Contains('Welcomed by server') -or $text -match 'Error: (SESSION|ROOMPROOF)|Fatal error|Ensure condition failed|OutdatedClient|OutdatedServer|NetChecksumMismatch'){
            throw "Connection or gameplay failure. See $($job.Log)"
        }
        if($Scenario -eq 'Room'){
            if($text -notmatch 'ROOMPROOF ready id=\d+ dedicated=1' -or !$text.Contains('ROOMPROOF countdown') -or
               $text -notmatch 'ROOMPROOF live id=(\d+) host=0 humansOnly=1'){
                throw "Missing ready, countdown or players-only live state in $($job.Log)"
            }
            $ids+=$Matches[1]
            if($text.Contains('ROOMPROOF second client observed one ready')){++$waiting}
        }else{
            if($Scenario -eq 'Reconnect' -and $job.Role -ne 'Return' -and $text.Contains('SESSION client reconnecting')){continue}
            if($text -notmatch 'SESSION client complete id=(\d+) score=(\d+) deaths=(\d+) snapshots=(\d+) orb=(\d+) reduced=(\d+)'){
                throw "Missing client completion in $($job.Log)"
            }
            $ids+=$Matches[1]
            $scores+="$($Matches[2])/$($Matches[3])"
            if($Matches[4] -ne '1'){throw "Missing replicated opponents in $($job.Log)"}
            if($Scenario -eq 'Deathmatch'){
                $reduced=[int]($job.Role -eq 'First')
                $visual=if(!$legacyDM){'soft=24 regions=5'}elseif($reduced){'soft=0 regions=3'}else{'soft=8 regions=3'}
                if($Matches[5] -ne '1' -or !$text.Contains("SESSION DM impact reduced=$reduced $visual glass=80") -or
                    !$text.Contains('SESSION DM rematch client verified')){
                    throw "Missing independent effect, bot orb or rematch proof in $($job.Log)"
                }
            }
        }
        Select-String -LiteralPath $job.Log -Pattern 'NetCL:|ROOMPROOF |SESSION (client complete|DM )' | ForEach-Object Line
    }
    if(($ids | Select-Object -Unique).Count -ne 2){throw 'Expected two distinct final player IDs'}
    if($Scenario -eq 'Deathmatch' -and ($scores | Sort-Object) -join ',' -ne '0/2,2/0'){throw "Unexpected rematch scores $scores"}
    if($Scenario -eq 'Reconnect' -and ($jobs.Count -ne 3 -or ($scores | Sort-Object) -join ',' -ne '0/0,1/1')){
        throw "Unexpected reconnect roster or scores $scores"
    }
    if($Scenario -eq 'Room' -and $waiting -ne 1){throw 'The second player did not observe a single ready vote'}
    if($ServerLog){
        $marker=switch($Scenario){
            Deathmatch {'SESSION DM rematch verified'}
            Reconnect {'SESSION reconnect verified'}
            Room {'ROOM dedicated countdown players=2 ready=2 automatic=0 humansOnly=1'}
        }
        $until=(Get-Date).AddSeconds(10)
        do{
            $server=Get-Content -LiteralPath $ServerLog -Raw
            $ok=$server.Contains($marker) -and ($Scenario -eq 'Room' -or $server.Contains('SESSION server complete'))
            if(!$ok){Start-Sleep -Milliseconds 250}
        }until($ok -or (Get-Date) -gt $until)
        if(!$ok -or $server -match 'Error: (SESSION|ROOM)|Fatal error|Ensure condition failed'){throw "Server proof failed. See $ServerLog"}
    }
    Write-Output "PASS $Scenario players=$($ids -join ',') scores=$($scores -join ',')"
}finally{
    foreach($job in $jobs){
        if(!$job.Child.HasExited){$job.Child.Kill($true);$null=$job.Child.WaitForExit(3000)}
        $job.Child.Dispose()
    }
    if($relay){
        New-Item -ItemType File -Path $stopFile -Force | Out-Null
        if(!$relay.WaitForExit(5500)){$relay.Kill($true)}
        $relay.Dispose()
    }
}
