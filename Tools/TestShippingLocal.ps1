#requires -Version 7.4
# Sample the packaged game's own sockets during a headless, unconnected launch.
# Nothing here adjusts firewall rules, profiles or notification settings.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [switch]$Render,
    [ValidateRange(8,90)][int]$Seconds=15
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$relative='Archive\Windows\ModArena\Binaries\Win64\ModArena-Win64-Shipping.exe'
$exe=(Get-Item -LiteralPath "$PackageRoot\$relative").FullName
$hash=(Get-FileHash -LiteralPath $exe).Hash
if("$hash $relative" -notin (Get-Content -LiteralPath "$PackageRoot\archive-sha256.txt")){throw 'Shipping executable hash mismatch'}
$launcher=Get-Content -LiteralPath "$PackageRoot\Archive\Windows\Play ModArena.cmd" -Raw
if($launcher.Trim() -notmatch '(?m)^start "" "%~dp0ModArena\.exe" ([^\r\n]+)$'){throw 'Expected the local Windows launcher'}
$localOptions=$Matches[1].Split(' ',[StringSplitOptions]::RemoveEmptyEntries)
if('-MULTIHOME=127.0.0.1' -notin $localOptions -or '-LocalSession' -notin $localOptions -or
   ($localOptions|Where-Object {$_ -notmatch '^-(?:windowed|Res[XY]=\d+|NoSplash|LocalSession|MULTIHOME=127\.0\.0\.1|port=17866)$'})){
    throw 'Local launcher options changed. Review before running.'
}
$dest=(New-Item -ItemType Directory -Path "$root\Saved\LocalShipping\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$channel='Microsoft-Windows-Windows Firewall With Advanced Security/Firewall'
if(!(Get-WinEvent -ListLog $channel).IsEnabled){throw 'Local firewall event log unavailable'}
$info=[Diagnostics.ProcessStartInfo]::new($exe)
$info.UseShellExecute=$false
$info.CreateNoWindow=$true
$info.WindowStyle='Hidden'
$info.WorkingDirectory=Split-Path $exe -Parent
$display=if($Render){'-RenderOffscreen'}else{'-nullrhi'}
foreach($arg in ($localOptions+@($display,'-unattended','-nosound','-NoSteam',"-UserDir=$dest"))){$info.ArgumentList.Add($arg)}
$start=Get-Date
$proc=[Diagnostics.Process]::Start($info)
$sample=0
$seen=[Collections.Generic.HashSet[string]]::new()
try{
    $timer=[Diagnostics.Stopwatch]::StartNew()
    while($timer.Elapsed.TotalSeconds -lt $Seconds){
        if($proc.HasExited){throw "Game exited prematurely ($($proc.ExitCode))"}
        # Read the complete socket tables so query failures can't be counted as empty results.
        foreach($socket in Get-NetTCPConnection -State Listen | Where-Object OwningProcess -eq $proc.Id){
            [void]$seen.Add("TCP $($socket.LocalAddress) $($socket.LocalPort)")
        }
        foreach($socket in Get-NetUDPEndpoint | Where-Object OwningProcess -eq $proc.Id){
            [void]$seen.Add("UDP $($socket.LocalAddress) $($socket.LocalPort)")
        }
        ++$sample
        Start-Sleep -Milliseconds 200
    }
    if($proc.HasExited -or $sample -lt 5){throw 'Insufficient socket observations'}
}finally{
    if(!$proc.HasExited){$proc.Kill($true);$null=$proc.WaitForExit(5000)}
    $proc.Dispose()
}
Start-Sleep -Milliseconds 1200
$events=@(Get-WinEvent -LogName $channel -MaxEvents 500 | Where-Object {
    $_.TimeCreated -ge $start -and ($_.Message -like "*$exe*" -or $_.Properties.Value -contains $exe)
} | ForEach-Object Id)
$report=[ordered]@{sha256=$hash;display=$display;seconds=$Seconds;samples=$sample;tcpListenersAndUdpBindings=@($seen);firewallEventIds=$events}
$report|ConvertTo-Json|Set-Content -LiteralPath "$dest\report.json"
"Socket report $dest\report.json"
if($seen.Count -or $events.Count){throw 'Review unexpected listeners, UDP endpoints or firewall events.'}
"PASS Shipping local launch, $sample samples over $Seconds seconds, zero TCP listeners, UDP bindings or matching firewall events."
