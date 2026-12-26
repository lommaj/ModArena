# Films ordinary matches in every mode with the -ReactionReel fixture.
# Each take produces the player's first-person view, a side camera on the
# opponent being shot, a combined side-by-side review and the REEL telemetry.
# Windows PowerShell 5.1 compatible.
[CmdletBinding()]
param(
    [string[]]$Modes=@('ArenaDM','ArenaCTF','Circuit','Relay','Salt','Instagib','InstaFreeze'),
    [int]$Seconds=40,
    [string]$Stage='D:\MA\Reels',
    [string]$Tag='before',
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$FFmpeg='C:\Program Files\Virtual Desktop Streamer\ffmpeg.exe',
    [switch]$KeepFrames,
    [ValidateRange(0,10)][int]$WeaponKey=0,
    [switch]$Sustain,
    [double]$Exposure=1.6
)
$ErrorActionPreference='Stop'
if($WeaponKey -and ($Modes.Count -ne 1 -or $Modes[0] -ne 'ArenaDM')){throw 'WeaponKey requires ArenaDM alone'}
if($Sustain -and !$WeaponKey){throw 'Sustain needs a WeaponKey'}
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
# Zero on the keyboard selects BFG10K only in arenas with its pickup.
if($WeaponKey -eq 10){$urls.ArenaDM=$urls.ArenaDM.Replace('Arena=Foundry','Arena=CampingGrounds')}

function Assert-FocusedReel([string]$Log,[int]$Count,[int]$Key,[bool]$Continuous){
    $label=@('PULSE','TIDE','NOVA','FLUX','COMET','VORTEX','ARC','PRISM','ECLIPSE','BFG10K')[$Key-1]
    $start=@(Select-String -LiteralPath $Log -Pattern 'REEL focus ')
    $end=@(Select-String -LiteralPath $Log -Pattern 'REEL focusEnd ')
    $shots=@(Select-String -LiteralPath $Log -Pattern 'REEL shot ')
    if($start.Count -ne 1 -or $start[0].Line -cnotmatch "REEL focus key=$Key weapon=$label sustain=$([int]$Continuous)\s*$" -or
       $end.Count -ne 1 -or !$shots.Count -or $end[0].Line -cnotmatch "REEL focusEnd key=$Key accepted=$($shots.Count) stray=0\s*$"){
        throw "Missing or inconsistent accepted $label shot evidence in $Log"
    }
    $slot=$Key-1
    $previous=-1
    $accepted=@{}
    foreach($shot in $shots){
        if($shot.LineNumber -le $start[0].LineNumber -or $shot.LineNumber -ge $end[0].LineNumber -or
           $shot.Line -cnotmatch "REEL shot f=(\d+) key=$Key slot=$slot display=$slot life=(\d+) held=1 heavy=0 valid=1\s*$"){
            throw "Unexpected fire in $Log at line $($shot.LineNumber)"
        }
        $frame=[int]$Matches[1]
        if($frame -le $previous -or $frame -ge $Count){throw "Invalid shot frame $frame in $Log"}
        $previous=$frame
        if($Key -eq 4){$accepted[$frame]=@($shot.LineNumber,$Matches[2])}
    }
    if($Key -eq 4){
        # A valid swing can miss. Require damage to the subject from that
        # exact accepted shot, even if another bot also landed a hit.
        $contact=@(Select-String -LiteralPath $Log -Pattern 'REEL fluxContact ')
        $total=@(Select-String -LiteralPath $Log -Pattern 'REEL fluxEnd ')
        $finish=@(Select-String -LiteralPath $Log -Pattern 'REEL finish ')
        if(!$contact.Count -or $total.Count -ne 1 -or $finish.Count -ne 1 -or
           $total[0].Line -cnotmatch "REEL fluxEnd contacts=$($contact.Count)\s*$" -or
           $total[0].LineNumber -le $shots[-1].LineNumber -or $total[0].LineNumber -ge $end[0].LineNumber -or
           $end[0].LineNumber -ge $finish[0].LineNumber){
            throw "Missing or inconsistent Flux contact evidence in $Log"
        }
        $previous=-1
        foreach($hit in $contact){
            if($hit.Line -cnotmatch 'REEL fluxContact f=(\d+) life=(\d+) subject=[1-9]\d* target=\S+ rangeMm=(\d+) base=55 before=(\d+) after=(\d+)\s*$'){
                throw "Malformed Flux contact at line $($hit.LineNumber) in $Log"
            }
            $frame=[int]$Matches[1]
            if($frame -le $previous -or !$accepted.ContainsKey($frame) -or $accepted[$frame][1] -ne $Matches[2] -or
               $hit.LineNumber -le $accepted[$frame][0] -or $hit.LineNumber -ge $total[0].LineNumber -or
               [int]$Matches[3] -gt 2200 -or [int]$Matches[3] -le 0 -or [int]$Matches[5] -ge [int]$Matches[4]){
                throw "Invalid Flux contact at line $($hit.LineNumber) in $Log"
            }
            $previous=$frame
        }
        Write-Verbose "Flux watched contacts $($contact.Count)"
    }
    Write-Verbose "$label accepted shots $($shots.Count)"
}

function Invoke-ReelEncode([string]$OutputPath,[string[]]$Sources,[int]$Count){
    & $FFmpeg -n -nostdin -hide_banner -loglevel error -xerror @Sources -frames:v $Count -c:v h264_nvenc -preset p5 -cq 19 -b:v 0 -pix_fmt yuv420p $OutputPath
    if($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $OutputPath -PathType Leaf)){
        throw "Encode failed ($LASTEXITCODE) for $OutputPath. Retaining capture sources."
    }
    # Decode the completed stream. A successful process can still have stopped
    # at the first missing numbered input or ended a short stacked review.
    $progress=& $FFmpeg -nostdin -v error -xerror -progress pipe:1 -nostats -i $OutputPath -map 0:v:0 -fps_mode passthrough -f null -
    $code=$LASTEXITCODE
    $lastFrame=$progress | Where-Object {$_ -match '^frame='} | Select-Object -Last 1
    if($code -ne 0 -or $lastFrame -ne "frame=$Count" -or $progress -notcontains 'progress=end'){
        throw "Invalid encode $OutputPath ($code, $lastFrame, expected $Count). Retaining capture sources."
    }
}

function Get-ReelTake([string]$Folder,[int]$Count,[string]$Playlist){
    $log=Join-Path $Folder 'Game.log'
    $finish=@(Select-String -LiteralPath $log -Pattern 'REEL finish ')
    if($finish.Count -ne 1 -or $finish[0].Line -notmatch 'REEL finish frames=(\d+) hits=(\d+) deaths=(\d+) subjects=\d+ teleports=\d+ reason=complete\s*$'){
        throw "Incomplete reel. Check $log"
    }
    $frames=[int]$Matches[1]
    $hits=[int]$Matches[2]
    $deaths=[int]$Matches[3]
    if($WeaponKey){Assert-FocusedReel $log $Count $WeaponKey $Sustain.IsPresent}
    $fp=Join-Path $Folder 'fp'
    $files=@(Get-ChildItem -LiteralPath $fp -File -Filter 'F*.png' | Sort-Object Name)
    $side=Get-Item -LiteralPath (Join-Path $Folder 'side.bgra')
    $bytes=1280*720*4
    if($frames -ne $Count -or $files.Count -ne $Count -or $side.Length -ne [long]$Count*$bytes){
        throw "Frame count mismatch in $Folder (expected $Count, log $frames, fp $($files.Count), side $($side.Length / $bytes))"
    }
    for($i=0;$i -lt $Count;++$i){
        if($files[$i].Name -ne ('F{0:D5}.png' -f $i) -or !$files[$i].Length){
            throw "Missing or empty frame $i in $fp"
        }
    }
    if($hits -ne @(Select-String -LiteralPath $log -Pattern 'REEL hit ').Count -or
       $deaths -ne @(Select-String -LiteralPath $log -Pattern 'REEL death ').Count){
        throw "Inconsistent reaction totals in $log"
    }
    $freezes=@(Select-String -LiteralPath $log -Pattern 'REEL freeze ')
    $mine=@($freezes | Where-Object {$_.Line -match ' mine=1 '}).Count
    $watched=@($freezes | Where-Object {$_.Line -match ' mine=1 watched=1 '}).Count
    if($Playlist -eq 'InstaFreeze' -and ($deaths -or (Select-String -LiteralPath $log -Pattern 'REEL kill ' -Quiet))){
        throw "Freeze classified as a death in $log. Check the editor build."
    }
    return [pscustomobject]@{
        Mode=$Playlist; Frames=$frames; Hits=$hits; Deaths=$deaths; Dir=$Folder
        Freezes=$freezes.Count; Mine=$mine; WatchedMine=$watched; Finish=$finish[0].Line
    }
}

$results=@()
$n=[Math]::Max(5,[Math]::Min(240,$Seconds))*60
$Modes=@($Modes | ForEach-Object { $_ -split ',' } | Where-Object { $_ })
foreach($mode in $Modes){
    if(!$urls.ContainsKey($mode)){throw "Unknown mode $mode"}
    $dir=Join-Path $Stage ("{0}-{1}-{2}" -f $Tag,$mode,(Get-Date -Format 'yyyyMMdd-HHmmss'))
    $dir=(New-Item -ItemType Directory -Path $dir).FullName
    Write-Output "=== $mode -> $dir"
    $argv=@("$root\ModArena.uproject","/Engine/Maps/Entry?game=$($urls[$mode])",'-game','-RenderOffscreen','-windowed',
        '-ResX=1280','-ResY=720','-NoSplash','-NoLiveCoding','-nosound','-unattended','-nop4','-NoMessaging','-NoSteam',
        '-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-MULTIHOME=127.0.0.1','-UseFixedTimeStep','-FPS=60','-FixedSeed',"-ReactionReel=$dir","-ReelSeconds=$Seconds","-ReelExposure=$Exposure",
        "-UserDir=$dir\User","-AbsLog=$dir\Game.log")
    if($WeaponKey){$argv+="-ReelWeaponKey=$WeaponKey"}
    if($Sustain){$argv+='-ReelSustain'}
    $env:UE_SKIP_UBT_SDK_SETUP='1'
    $proc=Start-Process -FilePath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList ($argv|ForEach-Object{'"{0}"' -f $_}) -WorkingDirectory $root -WindowStyle Hidden -PassThru
    if(!$proc.WaitForExit(1000*60*25)){ $proc.Kill(); throw "TIMEOUT $mode in $dir" }
    if($proc.ExitCode -ne 0){throw "Editor exited $($proc.ExitCode) in $dir"}
    $take=Get-ReelTake $dir $n $mode
    Write-Output $take.Finish
    Write-Output "fpFrames=$n sideFrames=$n"
    $side="$dir\side.bgra"
    Invoke-ReelEncode "$dir\fp.mp4" @('-framerate','60','-start_number','0','-i',"$dir\fp\F%05d.png") $n
    Invoke-ReelEncode "$dir\side.mp4" @('-f','rawvideo','-pixel_format','bgra','-video_size','1280x720','-framerate','60','-i',$side) $n
    $font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
    $filter="[0:v]scale=960:540[a];[1:v]scale=960:540[b];[a][b]hstack=inputs=2,drawtext=$($font):text='$mode  PLAYER VIEW':fontsize=22:fontcolor=white:x=16:y=12,drawtext=$($font):text='SIDE CAMERA':fontsize=22:fontcolor=0x72e8cb:x=976:y=12,drawtext=$($font):text='%{frame_num}':fontsize=18:fontcolor=0xf3c683:x=w-tw-16:y=h-th-12"
    Invoke-ReelEncode "$dir\review-$mode.mp4" @('-i',"$dir\fp.mp4",'-i',"$dir\side.mp4",'-filter_complex',$filter) $n
    $results+=$take
    if(!$KeepFrames){
        for($i=0;$i -lt $n;++$i){Remove-Item -LiteralPath ("$dir\fp\F{0:D5}.png" -f $i) -Force}
        Remove-Item -LiteralPath $side -Force
    }
}
$results | Format-Table Mode,Frames,Hits,Deaths,Dir,Freezes,Mine,WatchedMine -AutoSize | Out-String -Width 220
