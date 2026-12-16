#requires -Version 7.4
# Local process test. Use only the compiled editor module and loopback-only sockets.
param([switch]$Menu,[string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$round=@(& "$PSScriptRoot\TestModsHost.ps1")[0]
if ($round.JoinURL -notmatch '^127\.0\.0\.1:17866\?ArenaRulesHash=[0-9a-f]{32}$'){throw 'Restore the bundled loopback host plan first.'}
if (Get-NetUDPEndpoint -LocalPort 17866 -ErrorAction SilentlyContinue) { throw 'Test port 17866 is busy.' }
$jobs=@{}
function Start-ArenaProbe([string]$Role,[string[]]$Options){
    $log="$root\Saved\ModAdmission-$PID-$Role.log"
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$exe
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.WindowStyle=[Diagnostics.ProcessWindowStyle]::Hidden
    $start.Environment['TMP']=$start.Environment['TEMP']=Join-Path $root 'Intermediate'
    foreach($argValue in @("$root\ModArena.uproject")+$Options+@('-MULTIHOME=127.0.0.1','-NoSteam','-nullrhi','-nosound','-unattended','-nop4','-NoSplash','-NoLiveCoding','-NoShaderCompile','-ExecCmds=t.MaxFPS 60',"-AbsLog=$log")){
        $start.ArgumentList.Add($argValue)
    }
    $jobs[$Role]=@{Process=[Diagnostics.Process]::Start($start);Log=$log}
}
function Wait-ArenaMessage([string]$Role,[string]$Text){
    $job=$jobs[$Role]
    $until=(Get-Date).AddSeconds(110)
    while((Get-Date) -lt $until){
        if ((Test-Path $job.Log) -and (Select-String -LiteralPath $job.Log -SimpleMatch $Text -Quiet)) { Write-Output "$Role passed $Text"; return }
        if ($job.Process.HasExited) {break}
        Start-Sleep -Milliseconds 400
    }
    throw "Expected '$Text' in $($job.Log)"
}
function Stop-ArenaProbe([string]$Role){
    $process=$jobs[$Role].Process
    if(!$process.HasExited){$process.Kill();$process.WaitForExit(8000) | Out-Null}
    $process.Dispose()
    $jobs.Remove($Role)
}
try{
    $serverOptions=@('/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=Foundry?Profile=Foundry?Practice=1','-server','-ArenaDirectory','-port=17866','-ArenaMaxPlayers=1',"-RequireProfileHash=$($round.RulesHash)")
    if($Menu){$serverOptions+='-LocalListingGap'}
    Start-ArenaProbe 'server' $serverOptions
    Wait-ArenaMessage 'server' 'Created socket for bind address: 127.0.0.1:17866'
    Wait-ArenaMessage 'server' "MOD active foundry@1.0.0 rules=$($round.RulesHash)"
    $ui=@('/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse','-game','-LocalSession','-LocalUITest')
    if($Menu){Start-ArenaProbe 'bad' ($ui+@('-LocalMismatch'))}
    else{Start-ArenaProbe 'bad' @('127.0.0.1:17866?ArenaRulesHash=invalid','-game')}
    Wait-ArenaMessage 'bad' 'Profile mismatch. Install the host'
    if($Menu){Wait-ArenaMessage 'bad' 'LOCAL recovery verified'}
    Stop-ArenaProbe 'bad'
    if($Menu){Start-ArenaProbe 'good' ($ui+@('-JoinListing=17866','-TestLeaveExpired'))}
    else{Start-ArenaProbe 'good' @($round.JoinURL,'-game')}
    Wait-ArenaMessage 'server' 'SESSION joined slot=0 players=1'
    if($Menu){Start-ArenaProbe 'full' $ui}
    else{Start-ArenaProbe 'full' @($round.JoinURL,'-game')}
    Wait-ArenaMessage 'full' 'Arena full. Choose another host'
    if($Menu){Wait-ArenaMessage 'full' 'LOCAL recovery verified'}
    if((Select-String -LiteralPath $jobs.server.Log 'SESSION joined' | Measure-Object).Count -ne 1){throw 'Unexpected player admitted'}
    if($Menu){
        Wait-ArenaMessage 'good' 'LOCAL listing restored'
        Stop-ArenaProbe 'server'
        Wait-ArenaMessage 'good' 'LOCAL leaving expired listing'
        Wait-ArenaMessage 'good' 'LOCAL recovery verified'
        foreach($role in 'full','good'){
            if(Select-String -LiteralPath $jobs[$role].Log 'Error: LOCAL|Fatal error|Ensure condition failed' -Quiet){throw "Check $role"}
        }
    }
    Write-Output "PASS. See Saved/ModAdmission-$PID-*.log."
} finally {
    foreach($name in @($jobs.Keys)){Stop-ArenaProbe $name}
}
