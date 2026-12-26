# Films ordinary matches in every mode with the -ReactionReel fixture.
# Each take produces the player's first-person view, a side camera on the
# opponent being shot, a combined side-by-side review and the REEL telemetry.
# Windows PowerShell 5.1 compatible.
[CmdletBinding()]
param(
    [string[]]$Modes=@('ArenaDM','ArenaCTF','Circuit','Relay','Salt','Instagib'),
    [int]$Seconds=40,
    [string]$Stage='D:\MA\Reels',
    [string]$Tag='before',
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$FFmpeg='C:\Program Files\Virtual Desktop Streamer\ffmpeg.exe',
    [switch]$KeepFrames,
    [double]$Exposure=1.6
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$urls=@{
    ArenaDM ='/Script/ModArena.ArenaMode?Arena=Foundry?Mode=DM?Front=Match?Profile=Foundry?TimeLimit=0'
    ArenaCTF='/Script/ModArena.ArenaMode?Arena=Foundry?Mode=CTF?Front=Match?Profile=Foundry?TimeLimit=0'
    Instagib='/Script/ModArena.ArenaMode?Arena=Foundry?Mode=INSTAGIB?Front=Match?Profile=Foundry?TimeLimit=0'
    InstaFreeze='/Script/ModArena.ArenaMode?Arena=Foundry?Mode=INSTAFREEZE?Front=Match?Profile=Foundry?TimeLimit=0'
    Circuit ='/Script/ModArena.CircuitMode?Arena=PumpHouse?Mode=DM?Front=Match?Profile=Foundry?TimeLimit=0'
    Relay   ='/Script/ModArena.RelayMode?Arena=Sunlock?Mode=CTF?Profile=Foundry?Front=Match?TimeLimit=0'
    Salt    ='/Script/ModArena.SaltRunMode?Arena=Saltworks?Mode=SALTRUN?Front=Match?Profile=Foundry'
}
$results=@()
$Modes=@($Modes | ForEach-Object { $_ -split ',' } | Where-Object { $_ })
foreach($mode in $Modes){
    if(!$urls.ContainsKey($mode)){throw "Unknown mode $mode"}
    $dir=Join-Path $Stage ("{0}-{1}-{2}" -f $Tag,$mode,(Get-Date -Format 'yyyyMMdd-HHmmss'))
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
    Write-Output "=== $mode -> $dir"
    $argv=@("$root\ModArena.uproject","/Engine/Maps/Entry?game=$($urls[$mode])",'-game','-RenderOffscreen','-windowed',
        '-ResX=1280','-ResY=720','-NoSplash','-NoLiveCoding','-nosound','-unattended','-nop4','-NoMessaging','-NoSteam',
        '-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-MULTIHOME=127.0.0.1','-UseFixedTimeStep','-FPS=60','-FixedSeed',"-ReactionReel=$dir","-ReelSeconds=$Seconds","-ReelExposure=$Exposure",
        "-UserDir=$dir\User","-AbsLog=$dir\Game.log")
    $env:UE_SKIP_UBT_SDK_SETUP='1'
    $proc=Start-Process -FilePath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList ($argv|ForEach-Object{'"{0}"' -f $_}) -WorkingDirectory $root -WindowStyle Hidden -PassThru
    if(!$proc.WaitForExit(1000*60*25)){ $proc.Kill(); Write-Output "TIMEOUT $mode" }
    $log="$dir\Game.log"
    $finish=if(Test-Path $log){(Select-String -Path $log -Pattern 'REEL finish' | Select-Object -Last 1).Line}else{'no log'}
    Write-Output $finish
    $frames=@(Get-ChildItem -Path "$dir\fp" -Filter 'F*.png' -ErrorAction SilentlyContinue).Count
    $side="$dir\side.bgra"
    $sideFrames=if(Test-Path $side){[int]((Get-Item $side).Length/(1280*720*4))}else{0}
    $n=[Math]::Min($frames,$sideFrames)
    Write-Output "fpFrames=$frames sideFrames=$sideFrames"
    if($n -gt 60){
        $enc=@('-c:v','h264_nvenc','-preset','p5','-cq','19','-b:v','0')
        & $FFmpeg -y -hide_banner -loglevel error -framerate 60 -i "$dir\fp\F%05d.png" -frames:v $n @enc -pix_fmt yuv420p "$dir\fp.mp4"
        & $FFmpeg -y -hide_banner -loglevel error -f rawvideo -pixel_format bgra -video_size 1280x720 -framerate 60 -i $side -frames:v $n @enc -pix_fmt yuv420p "$dir\side.mp4"
        $font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
        $filter="[0:v]scale=960:540[a];[1:v]scale=960:540[b];[a][b]hstack=inputs=2,drawtext=$($font):text='$mode  PLAYER VIEW':fontsize=22:fontcolor=white:x=16:y=12,drawtext=$($font):text='SIDE CAMERA':fontsize=22:fontcolor=0x72e8cb:x=976:y=12,drawtext=$($font):text='%{frame_num}':fontsize=18:fontcolor=0xf3c683:x=w-tw-16:y=h-th-12"
        & $FFmpeg -y -hide_banner -loglevel error -i "$dir\fp.mp4" -i "$dir\side.mp4" -filter_complex $filter @enc -pix_fmt yuv420p "$dir\review-$mode.mp4"
        if(!$KeepFrames){
            Remove-Item -Recurse -Force "$dir\fp"
            Remove-Item -Force $side
        }
    }
    $hits=if(Test-Path $log){@(Select-String -Path $log -Pattern 'REEL hit ').Count}else{0}
    $deaths=if(Test-Path $log){@(Select-String -Path $log -Pattern 'REEL death ').Count}else{0}
    $results+=[pscustomobject]@{Mode=$mode;Frames=$n;Hits=$hits;Deaths=$deaths;Dir=$dir}
}
$results | Format-Table -AutoSize | Out-String -Width 220
