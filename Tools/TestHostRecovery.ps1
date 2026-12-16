#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(1024,65535)][int]$Port=17892,
    [ValidateSet('Waiting','Results','DuringTravel','Travel')][string[]]$Cases=@('Waiting','Results','DuringTravel','Travel')
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$editor="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$folder=(New-Item -ItemType Directory -Path "$root\Saved\Recovery\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
Write-Output "Evidence in $folder"
foreach($scenario in $Cases){
    if(Get-NetUDPEndpoint -LocalPort $Port -ErrorAction SilentlyContinue){throw "UDP port $Port in use"}
    $solo=$scenario -eq 'Travel'
    $roles=if($solo){'Client'}else{'Listen','Client'}
    $children=@()
    $clock=[Diagnostics.Stopwatch]::StartNew()
    try{
        foreach($role in $roles){
            $dir=(New-Item -ItemType Directory -Path "$folder\$scenario\$role" -Force).FullName
            $log="$dir\Game.log"
            $entry='/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?Target=1?Profile=Foundry'
            $url=if($solo){"${entry}?Front=Setup"}elseif($role -eq 'Listen'){"${entry}?Front=Room?listen"}else{"127.0.0.1:$Port"}
            $options=@("$root\ModArena.uproject",$url,'-game','-MULTIHOME=127.0.0.1','-nullrhi','-NoSteam','-unattended',
                '-nosound','-NoShaderCompile','-NoLiveCoding','-nop4','-NoSplash','-ExecCmds=t.MaxFPS 120',
                '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
                '-HostRecoveryProof',"-RecoveryCase=$scenario","-UserDir=$dir","-AbsLog=$log")
            if($role -eq 'Listen'){$options+=@('-RecoveryHost',"-port=$Port",'-HumansOnly')}
            if($scenario -eq 'DuringTravel' -and $role -eq 'Client'){
                $options+='-ini:Engine:[/Script/OnlineSubsystemUtils.IpNetDriver]:InitialConnectTimeout=4.0'
            }
            $start=[Diagnostics.ProcessStartInfo]::new($editor)
            $start.WorkingDirectory=$root
            $start.UseShellExecute=$false
            $start.WindowStyle='Hidden'
            $start.CreateNoWindow=$true
            $start.RedirectStandardOutput=$true
            foreach($option in $options){$start.ArgumentList.Add($option)}
            $child=[Diagnostics.Process]::Start($start)
            $children+=$child
            $child.BeginOutputReadLine()
            if($role -eq 'Listen'){
                do{
                    if($child.HasExited -or $clock.Elapsed.TotalSeconds -gt 45){throw "Listen host unavailable. See $log"}
                    Start-Sleep -Milliseconds 300
                    $ep=Get-NetUDPEndpoint -LocalPort $Port -OwningProcess $child.Id -ErrorAction SilentlyContinue
                }while(!$ep)
                if($ep.LocalAddress -ne '127.0.0.1'){throw 'Expected loopback only'}
            }
        }
        while(($children |Where-Object {!$_.HasExited}) -and $clock.Elapsed.TotalSeconds -lt 85){
            Start-Sleep -Milliseconds 250
        }
        foreach($child in $children){
            if(!$child.HasExited -or $child.ExitCode){throw "Timed out or exit failure for $scenario. See $folder"}
        }
        $client=Get-Content -LiteralPath "$folder\$scenario\Client\Game.log" -Raw
        Select-String -LiteralPath "$folder\$scenario\Client\Game.log" -Pattern 'RECOVERY |ROOM recovered|ROOM travel failed' |ForEach-Object Line
        if(!$client.Contains("RECOVERY passed case=$scenario live=Spillway") -or
            $client -match 'RECOVERY failed|ROOM recovery timed out|Fatal error|Ensure condition failed' -or
            [regex]::Matches($client,'ROOM recovered destination=Setup').Count -ne 1){
            throw "Recovery failed in $scenario. See $folder"
        }
        if($solo){
            if(!$client.Contains('ROOM travel failed PackageMissing') -or !$client.Contains('RECOVERY setup notice=Arena unavailable.')){
                throw 'Missing package did not show the expected travel notice'
            }
        }else{
            $listener=Get-Content -LiteralPath "$folder\$scenario\Listen\Game.log" -Raw
            $closed=if($scenario -eq 'DuringTravel'){'RECOVERY host exited during travel'}else{'RECOVERY host closed room'}
            if($scenario -eq 'DuringTravel' -and [regex]::Matches($client,'LogNet: Browse: 127\.0\.0\.1').Count -lt 2){
                throw 'Guest did not start traveling before host departure'
            }
            if(!$listener.Contains($closed) -or !$client.Contains('Welcomed by server') -or
                !$client.Contains('RECOVERY in waiting room') -or $client -notmatch 'RECOVERY setup notice=.+host' -or
                $client.Contains('RECOVERY saw results') -ne ($scenario -eq 'Results')){
                throw "Wrong room state or departure reason in $scenario"
            }
        }
        Write-Output "PASS $scenario to setup and fresh match"
    }finally{
        foreach($child in $children){
            if(!$child.HasExited){$child.Kill($true);$null=$child.WaitForExit(4000)}
            $child.Dispose()
        }
    }
}
