#requires -Version 7.4
<#
  Run a third packaged client against the same local two-seat Game proof.
  The proof owns the clients, bridge, temporary server and log capture.
  It runs to completion even if the extra client fails to start.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [ValidateRange(1024,65535)][int]$Port=7777,
    [string]$Snapshot='TeamPlay',
    [ValidatePattern('^Archive[A-Za-z0-9_-]*$')][string]$ArchiveName='ArchiveTeamPlay'
)
$ErrorActionPreference='Stop'
$package=(Resolve-Path -LiteralPath $PackageRoot).Path
$exe=Join-Path $package 'Archive\Windows\ModArena\Binaries\Win64\ModArena.exe'
$reason='Arena full. Choose another host or wait for a free slot.'
# The existing Game proof checks the packaged executable hash, the image label
# and client compatibility before it announces a fresh evidence directory.
$room=Start-ThreadJob -ArgumentList $PSScriptRoot,$package,$Port,$Snapshot,$ArchiveName -ScriptBlock {
    param($tools,$package,$port,$snapshot,$archive)
    $ErrorActionPreference='Stop'
    & "$tools\DockerArena.ps1" -Step Proof -Scenario Game -PackageRoot $package -Port $port -Snapshot $snapshot -ArchiveName $archive
}
$child=$null
$folder=$null
$ready=@()
try {
    while($room.State -in 'NotStarted','Running'){
        if(!$folder){
            $output=Receive-Job -Job $room -Keep -InformationAction Ignore
            foreach($line in $output){
                if($line -match '^Evidence in (.+)$'){$folder=$Matches[1]}
            }
        }
        if($folder){
            $ready=@(foreach($role in 'First','Second'){
                $log=Join-Path $folder "$role\Client.log"
                if((Test-Path -LiteralPath $log) -and (Select-String -LiteralPath $log -SimpleMatch 'Welcomed by server' -Quiet)){$role}
            })
            if($ready.Count -eq 2){break}
        }
        Start-Sleep -Milliseconds 50
    }
    if(!$folder -or $ready.Count -ne 2){
        Receive-Job -Job $room
        throw 'Both initial clients must be welcomed before testing a third connection.'
    }
    $dir=(New-Item -ItemType Directory -Path "$folder\Third").FullName
    $thirdLog=Join-Path $dir 'Client.log'
    $info=[Diagnostics.ProcessStartInfo]::new($exe)
    $info.WorkingDirectory=Split-Path -Parent $PSScriptRoot
    $info.UseShellExecute=$false
    $info.WindowStyle='Hidden'
    $info.CreateNoWindow=$true
    $info.RedirectStandardOutput=$true
    foreach($arg in @("127.0.0.1:$Port",'-MULTIHOME=127.0.0.1','-game','-nullrhi','-unattended',
        '-NoSplash','-NoSteam','-nosound','-nop4','-forcelogflush','-ExecCmds=t.MaxFPS 60',
        "-UserDir=$dir","-AbsLog=$thirdLog")){$info.ArgumentList.Add($arg)}
    $child=[Diagnostics.Process]::Start($info)
    $child.BeginOutputReadLine()
    Write-Output "Third client PID $($child.Id), log $thirdLog"
    $output=Receive-Job -Job $room -Wait
    $output
    $serverLog=foreach($line in $output){
        if($line -match '^Passed Game in (.+)$'){$Matches[1]}
    }
    if(!$serverLog){throw 'Two-player room did not reach live play.'}
    $server=Get-Content -LiteralPath $serverLog -Raw
    $third=Get-Content -LiteralPath $thirdLog -Raw
    if(!$third.Contains("PendingConnectionFailure, ErrorString = $reason") -or
        $third -match 'Welcomed by server|NetChecksumMismatch|OutdatedClient|OutdatedServer|Fatal error|Ensure condition failed'){
        throw "Expected an explicit arena-full message without a welcome. See $thirdLog"
    }
    $joins=[regex]::Matches($server,'LogNet: Join succeeded:')
    $reject=$server.IndexOf("LogNet: PreLogin failure: $reason")
    $live=$server.IndexOf('FRONT live DM players=2 opponents=0')
    if($joins.Count -ne 2 -or $reject -le $joins[1].Index -or $reject -ge $live -or
        $server.Contains('ROOM dedicated countdown canceled')){
        throw "Expected two admissions, then capacity rejection, then uninterrupted live play. See $serverLog"
    }
}finally{
    if($child){
        if(!$child.HasExited){$child.Kill($true)}
        $child.WaitForExit()
        $child.Dispose()
    }
    Wait-Job -Job $room | Out-Null
    Remove-Job -Job $room
}
if(& "$PSScriptRoot\DockerArena.ps1" -Step Status -Port $Port){throw "Container still present on UDP $Port"}
Write-Output "PASS Capacity admitted=2 rejected=1 live=2 bots=0"
