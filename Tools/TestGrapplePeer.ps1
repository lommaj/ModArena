#requires -Version 7.4
[CmdletBinding()]
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9",[ValidateRange(1024,65535)][int]$Port=18463,[switch]$Jitter)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$dir=(New-Item -ItemType Directory "$root/Saved/GrapplePeer/$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$exe="$EngineRoot/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
$jobs=@()
$players=@('A','B')
Write-Output $dir
try {
    foreach($id in 'server','A','B'){
        $homeDir=(New-Item -ItemType Directory "$dir/$id").FullName
        $map=if($id -eq 'server'){
            "/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?Practice=0?Front=Match?Switches=16 -server -port=$Port -nullrhi -NoShaderCompile -HumansOnly -NoTeamBots"
        }else{
            "127.0.0.1:$Port -game -d3d12 -RenderOffscreen -windowed -ForceRes -ResX=960 -ResY=540"
        }
        $arg='"'+$root+'\ModArena.uproject" '+$map+' -NetProof -GrapplePeer -unattended -NoSplash -NoSteam -nosound -nop4 -NoLiveCoding -NoMessaging -MULTIHOME=127.0.0.1 -FORCELOGFLUSH -DisablePlugins=ModelContextProtocol -ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False -ExecCmds="t.MaxFPS 60" -AbsLog="'+$homeDir+'\Game.log" -UserDir="'+$homeDir+'"'
        if($Jitter){$arg+=' -PktLag=60 -PktLagVariance=15'}
        $jobs+=Start-Process -FilePath $exe -ArgumentList $arg -WindowStyle Hidden -PassThru
        if($id -eq 'server'){
            $end=(Get-Date).AddSeconds(50)
            while(!(Test-Path "$homeDir/Game.log") -or !(Select-String -Quiet -Path "$homeDir/Game.log" -Pattern "IpNetDriver listening on port $Port\b")){
                if((Get-Date) -gt $end -or $jobs[0].HasExited){throw 'No loopback listener'}
                Start-Sleep -Milliseconds 250
            }
        }
    }
    $end=(Get-Date).AddSeconds(95)
    while($jobs.Where({!$_.HasExited}).Count -gt 0 -and (Get-Date) -lt $end){
        Start-Sleep -Milliseconds 500
    }
    if($jobs.Where({!$_.HasExited -or $_.ExitCode -ne 0}).Count){throw 'Peer timeout or abnormal exit'}
    $all=@{}
    foreach($id in 'server','A','B'){
        $s=Get-Content -Raw "$dir/$id/Game.log"
        $all[$id]=$s
        if($s.Contains('LogNet: PktLag set to 60') -ne [bool]$Jitter -or
           $s.Contains('LogNet: PktLagVariance set to 15') -ne [bool]$Jitter){
            throw "Unexpected packet settings on $id"
        }
        if($s -match 'Ensure condition failed|Fatal error|SESSION timeout|LogTemp: Error:|LogNet: Error:'){
            throw "Runtime error on $id"
        }
        if($id -ne 'server' -and ($s -notmatch 'LogD3D12RHI:' -or $s -notmatch 'HOOKNET client complete')){
            throw "Incomplete D3D12 client $id"
        }
    }
    $hero=@($players.Where({$all[$_] -match 'HOOKNET client complete owner=1 requests=2'}))
    $peer=@($players.Where({$all[$_] -match 'HOOKNET client complete owner=0 requests=0'}))
    if($hero.Count -ne 1 -or $peer.Count -ne 1 -or $hero[0] -eq $peer[0]){throw 'Owner or observer identity'}
    function Assert-HookEvent([string]$Role,[string]$Pattern){
        if([regex]::Matches($all[$Role],$Pattern).Count -ne 1){throw "Expected one $Pattern on $Role"}
    }
    foreach($i in 1..10){
        Assert-HookEvent server "HOOKNET verified step=$i "
        $count=if($i -in 3,6){3}else{0}
        Assert-HookEvent $hero[0] "HOOKNET peer step=$i owner=1 reduced=0 pads=$count "
        Assert-HookEvent $peer[0] "HOOKNET peer step=$i owner=0 reduced=1 pads=$count "
    }
    Assert-HookEvent server 'HOOKNET server complete'
    Assert-HookEvent server 'HOOKNET accepted fire while latched'
    Assert-HookEvent server 'HOOKNET accepted vault'
    Assert-HookEvent server 'HOOKNET authority vault peak='
    Assert-HookEvent $hero[0] 'HOOKNET reply request=1 accepted=1'
    Assert-HookEvent $hero[0] 'HOOKNET reply request=2 accepted=1'
    if($all[$peer[0]] -match 'HOOKNET reply'){throw 'Owner reply leaked to observer'}
    "PASS. Ten stages per peer, fire during pull, release, vault, disabled Q restores previous weapon. Jitter=$Jitter."
}finally{
    foreach($job in $jobs){if(!$job.HasExited){Stop-Process -InputObject $job -Force}}
}
