#requires -Version 7.4
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [Parameter(Mandatory)][string]$ServerBinary,
    [switch]$SourceRelease59,
    [ValidateSet('Admission','Surge','Reconnect','PumpHouse','Spillway','Sunlock','Cableworks','Carrier','SaltRun','Rejoin','Rotation','Lifecycle','SaltRotation')]
    [string[]]$Case
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$game=Get-Item -LiteralPath "$PackageRoot\Archive\Windows\ModArena\Binaries\Win64\ModArena.exe"
$server=Get-Item -LiteralPath $ServerBinary
if($server.Name -ne 'ModArenaServer.exe' -or $server.Directory.Name -ne 'Win64'){throw 'Use the staged Win64 server executable'}
$pair=@{ClientBinary=$game.FullName;ServerBinary=$server.FullName;SourceRelease59=$SourceRelease59}
$report=New-Item -ItemType Directory -Path "$root\Saved\ReleasePairs\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID" -Force
Write-Output "Report $($report.FullName)"
Get-FileHash -LiteralPath $game.FullName,$server.FullName | ConvertTo-Json | Set-Content "$report\Binaries.json"
$hostMods=Join-Path $server.Directory.Parent.Parent.FullName 'Mods'
$gameMods=Join-Path $game.Directory.Parent.Parent.FullName 'Mods'
foreach($name in 'Sunlock','Cableworks'){
    $file="Fortress\$name.map.json"
    if((Get-FileHash "$hostMods\$file").Hash -ne (Get-FileHash "$gameMods\$file").Hash){throw "$name data mismatch"}
}
foreach($plan in 'local-host','relay-host','salt-host'){
    & "$PSScriptRoot\TestModsHost.ps1" -Config "$root\Mods\$plan.json" -ModsRoot $hostMods -ClientModsRoot $gameMods |
        ConvertTo-Json -Depth 5 | Set-Content "$report\$plan.json"
}
$cases=[ordered]@{
    Admission={ & "$PSScriptRoot\TestModsAdmission.ps1" @pair }
    Surge={ & "$PSScriptRoot\TestModsAdmission.ps1" @pair -Surge }
    Reconnect={ & "$PSScriptRoot\TestLocalSession.ps1" @pair -Stats -Directory -Stress -Port 17880 -Switches 3 }
    PumpHouse={ & "$PSScriptRoot\TestLocalSession.ps1" @pair -Arena PumpHouse -DmProof -Port 17883 }
    Spillway={ & "$PSScriptRoot\TestLocalSession.ps1" @pair -Arena Spillway -DmProof -Port 17884 }
    Sunlock={ & "$PSScriptRoot\TestLocalSession.ps1" @pair -Arena Sunlock -Mode CTF -Relay -Stats -Directory -Port 17885 }
    Cableworks={ & "$PSScriptRoot\TestLocalSession.ps1" @pair -Arena Cableworks -Mode CTF -Relay -Stats -Directory -Port 17886 }
    Carrier={ & "$PSScriptRoot\TestLocalSession.ps1" @pair -Arena Cableworks -Mode CTF -Handoff -Stats -Directory -Port 17881 }
    SaltRun={ & "$PSScriptRoot\TestLocalSession.ps1" @pair -Arena Saltworks -Mode SALTRUN -Stats -Directory -Switches 8 -SaltExitProof -Port 17882 }
    Rejoin={ & "$PSScriptRoot\TestLocalSession.ps1" @pair -Arena Saltworks -Mode SALTRUN -Stats -Directory -Switches 8 -SaltExitProof -Handoff -Port 17887 }
    Rotation={ & "$PSScriptRoot\StartLocalRotation.ps1" -Config "$root\Mods\relay-host.json" -ServerBinary $server.FullName -SourceRelease59:$SourceRelease59 -RoundSeconds 4 }
    Lifecycle={ & "$PSScriptRoot\TestLifecycle.ps1" @pair }
    SaltRotation={ & "$PSScriptRoot\StartLocalRotation.ps1" -Config "$root\Mods\salt-host.json" -ServerBinary $server.FullName -SourceRelease59:$SourceRelease59 -RoundSeconds 4 }
}
$failed=@()
foreach($key in $cases.Keys){
    if($Case -and $key -notin $Case){continue}
    $started=Get-Date
    try{
        & $cases[$key] *> "$report\$key.txt"
        "PASS $key" | Tee-Object -FilePath "$report\Results.txt" -Append
    }catch{
        $failed+=$key
        "FAIL $key $($_.Exception.Message)" | Tee-Object -FilePath "$report\Results.txt" -Append
    }finally{
        foreach($log in Get-ChildItem -LiteralPath "$root\Saved" -Filter '*.log' -File){
            if($log.LastWriteTime -ge $started -and $log.Name -match '^(Standalone-|Rotation-|ModAdmission-)' -and $log.Name -notmatch 'backup'){
                Copy-Item -LiteralPath $log.FullName -Destination "$report\$key-$($log.Name)"
            }
        }
    }
}
if($failed.Count){throw "Failed $($failed -join ', '). See $report"}
