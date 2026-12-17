#requires -Version 7.4
# Local process test. Use loopback only with either editor or staged binaries.
param([switch]$Menu,[switch]$Surge,[switch]$SourceRelease59,[string]$ServerBinary,[string]$ClientBinary,[string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$mods=$clientMods="$root\Mods"
if($ServerBinary){
    $hostFile=Get-Item -LiteralPath $ServerBinary
    if($hostFile.Name -ne 'ModArenaServer.exe' -or $hostFile.Directory.Name -ne 'Win64'){throw 'Select the staged Win64 server'}
    $mods=Join-Path $hostFile.Directory.Parent.Parent.FullName 'Mods'
}
if($ClientBinary){
    $gameFile=Get-Item -LiteralPath $ClientBinary
    if($gameFile.Name -ne 'ModArena.exe' -or $gameFile.Directory.Name -ne 'Win64'){throw 'Select the staged Win64 client'}
    $clientMods=Join-Path $gameFile.Directory.Parent.Parent.FullName 'Mods'
}
if($Menu -and ($ServerBinary -or $ClientBinary -or $Surge)){throw 'Menu listing tests require the shared editor Saved directory'}
$index=if($Surge){2}else{0}
$round=@(& "$PSScriptRoot\TestModsHost.ps1" -ModsRoot $mods -ClientModsRoot $clientMods)[$index]
if ($round.JoinURL -notmatch '^127\.0\.0\.1:17866\?ArenaRulesHash=[0-9a-f]{32}$'){throw 'Restore the bundled loopback host plan first.'}
if (Get-NetUDPEndpoint -LocalPort 17866 -ErrorAction SilentlyContinue) { throw 'Test port 17866 is busy.' }
$jobs=@{}
function Start-ArenaProbe([string]$Role,[string[]]$Options){
    $log="$root\Saved\ModAdmission-$PID-$Role.log"
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$exe
    $project=@("$root\ModArena.uproject")
    if($Role -eq 'server' -and $ServerBinary){$start.FileName=$hostFile.FullName;$project=@()}
    if($Role -ne 'server' -and $ClientBinary){$start.FileName=$gameFile.FullName;$project=@()}
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.WindowStyle=[Diagnostics.ProcessWindowStyle]::Hidden
    $start.Environment['TMP']=$start.Environment['TEMP']=Join-Path $root 'Intermediate'
    foreach($argValue in $project+$Options+@('-MULTIHOME=127.0.0.1','-NoSteam','-nullrhi','-nosound','-unattended','-nop4','-NoSplash','-NoLiveCoding','-NoShaderCompile','-ExecCmds=t.MaxFPS 60',"-AbsLog=$log")){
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
    if($Surge){$serverOptions[0]=$round.HostOptions[0]}
    if($SourceRelease59 -and $ServerBinary){$serverOptions+='-networkversionoverride=61469031'}
    if($Menu){$serverOptions+='-LocalListingGap'}
    Start-ArenaProbe 'server' $serverOptions
    Wait-ArenaMessage 'server' 'Created socket for bind address: 127.0.0.1:17866'
    Wait-ArenaMessage 'server' "MOD active $($round.Profiles) rules=$($round.RulesHash)"
    if($Surge){Wait-ArenaMessage 'server' 'LOCATION Conduit practice=0'}
    $ui=@('/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse','-game','-LocalSession','-LocalUITest')
    if($Menu){Start-ArenaProbe 'bad' ($ui+@('-LocalMismatch'))}
    else{Start-ArenaProbe 'bad' @('127.0.0.1:17866?ArenaRulesHash=invalid','-game')}
    Wait-ArenaMessage 'bad' 'Profile mismatch. Install the host'
    if($Menu){Wait-ArenaMessage 'bad' 'LOCAL recovery verified'}
    Stop-ArenaProbe 'bad'
    if($Menu){Start-ArenaProbe 'good' ($ui+@('-JoinListing=17866','-TestLeaveExpired'))}
    else{Start-ArenaProbe 'good' @($round.JoinURL,'-game')}
    Wait-ArenaMessage 'server' 'SESSION joined slot=0 players=1'
    if($Surge){Wait-ArenaMessage 'good' 'SESSION geometry Conduit'}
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
