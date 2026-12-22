#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$FFmpeg='ffmpeg.exe',
    [ValidateSet('PumpHouse','Spillway')][string]$Arena='PumpHouse',
    [switch]$EncodeOnly,
    [switch]$CheckOnly
)
$ErrorActionPreference='Stop'
if($EncodeOnly -and $CheckOnly){throw 'Choose capture, check or encode.'}
$root=Split-Path -Parent $PSScriptRoot
$frames="$root\Saved\CuePreviewFrames"
$log=if($CheckOnly){"$root\Saved\CueCheck-$Arena.log"}else{"$root\Saved\CuePreview.log"}
if(!$EncodeOnly){
    $env:TEMP=$env:TMP="$root\Intermediate"
    $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=$($Arena)?Profile=Foundry?Difficulty=Hard"
    $settings=if($CheckOnly){@('-nullrhi','-NoShaderCompile')}else{@('-RenderOffscreen','-windowed','-ResX=1280','-ResY=720')}
    New-Item -ItemType Directory -Path $frames -Force | Out-Null
    $start=Get-Date
    & "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\ModArena.uproject" $url -game -CueReview -BotSeed=7919 -UseFixedTimeStep -FPS=60 -unattended -MULTIHOME=127.0.0.1 -NoMessaging -DisablePlugins=ModelContextProtocol -NoLiveCoding -nosound -NoSplash -nop4 @settings "-AbsLog=$log" *> "$log.console.txt"
    if($LASTEXITCODE -or (Get-Item $log).LastWriteTime -lt $start){throw "Check $log"}
}
$expected=if($CheckOnly){0}else{240}
if(!(Select-String -LiteralPath $log -SimpleMatch "CUES complete mask=63 frames=$expected" -Quiet) -or
   !(Select-String -LiteralPath $log -SimpleMatch "LOCATION $Arena practice=0" -Quiet) -or
   (Select-String -LiteralPath $log -Pattern 'Error: CUES|Fatal error|Ensure condition failed' -Quiet)){
    throw "Missing or conflicting cues. Check $log"
}
if($CheckOnly){Write-Output "PASS $Arena contact, miss, frag, damage, available supply and pickup";return}
$pcm="$frames\Cues.pcm"
for($i=0;$i -lt 240;$i++){
    $frame=Get-Item -LiteralPath (Join-Path $frames ('Frame{0:D4}.png' -f $i))
    if($frame.Length -lt 1000 -or (!$EncodeOnly -and $frame.LastWriteTime -lt $start)){throw "Missing or stale frame $i"}
}
$audio=Get-Item -LiteralPath $pcm
if($audio.Length -ne 384000 -or (!$EncodeOnly -and $audio.LastWriteTime -lt $start)){throw "Expected 8 seconds of fresh 24 kHz mono audio"}

if(!(Get-Command $FFmpeg -ErrorAction SilentlyContinue)){$FFmpeg='C:\Program Files\Virtual Desktop Streamer\ffmpeg.exe'}
$ff=(Get-Command $FFmpeg -ErrorAction Stop).Source
$probe=Join-Path (Split-Path $ff) 'ffprobe.exe'
$font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
$name=if($Arena -eq 'PumpHouse'){'PUMP HOUSE'}else{'SPILLWAY'}
$filter=@('trim=end_frame=240','pad=1280:800:0:80:color=0x0C131B',
    'drawbox=x=32:y=23:w=7:h=34:color=0x54E2CB:t=fill',
    "drawtext=$($font):text='MODARENA':fontsize=34:fontcolor=white:x=54:y=(80-th)/2",
    "drawtext=$($font):text='$name    /    DEATHMATCH':fontsize=28:fontcolor=0xA7C7D9:x=w-tw-32:y=(80-th)/2")
$reviews=Join-Path $root 'Saved\Reviews'
New-Item -ItemType Directory -Path $reviews -Force | Out-Null
$path=Join-Path $frames ("ModArena-Combat-"+(Get-Date -Format 'yyyyMMdd-HHmmss')+'.mp4')
$encoders=(& $ff -hide_banner -encoders 2>&1 | Out-String)
if($encoders -match 'libx264 '){$codec=@('-c:v','libx264','-preset','fast','-b:v','3900k','-maxrate','4300k','-bufsize','4300k')}
elseif($encoders -match 'libopenh264 '){$codec=@('-c:v','libopenh264','-b:v','3900k')}
elseif($encoders -match 'h264_nvenc '){$codec=@('-c:v','h264_nvenc','-preset','p5','-rc','vbr','-b:v','3900k','-maxrate','4200k','-bufsize','4200k')}
else {throw 'Expected FFmpeg with libx264, libopenh264 or h264_nvenc.'}
& $ff -n -hide_banner -loglevel error -framerate 30 -i "$frames\Frame%04d.png" -f s16le -ar 24000 -ac 1 -i $pcm -vf ($filter -join ',') @codec -pix_fmt yuv420p -c:a aac -b:a 80k -movflags +faststart $path
if($LASTEXITCODE){throw 'Encoding failed. Reuse -EncodeOnly with the same arena.'}
$info=(& $probe -v error -count_frames -show_entries stream=width,height,nb_read_frames,codec_name,duration,pix_fmt,r_frame_rate,sample_rate -of json $path|ConvertFrom-Json).streams
$video=$info[0]
if($LASTEXITCODE -or $video.nb_read_frames -ne 240 -or $video.width -ne 1280 -or $video.height -ne 800 -or
    $video.r_frame_rate -ne '30/1' -or $video.codec_name -ne 'h264' -or $video.pix_fmt -ne 'yuv420p' -or
    [math]::Abs([double]$video.duration-8) -gt .01 -or $info[1].codec_name -ne 'aac' -or
    $info[1].sample_rate -ne 24000 -or [math]::Abs([double]$info[1].duration-8) -gt .05){
    throw "Invalid video or sound track. Check $path"
}
$scan=& $ff -nostdin -hide_banner -i $path -vf 'crop=1280:720:0:80,blackdetect=d=0.2' -af volumedetect -f null - 2>&1
if($LASTEXITCODE -or ($scan|Select-String 'black_start' -Quiet) -or
    !(($scan|Out-String) -match 'max_volume:\s+(-?[\d.]+) dB') -or [double]$Matches[1] -lt -35){
    throw "Black frames or missing cue track in $path"
}
$bytes=(Get-Item -LiteralPath $path).Length
if($bytes -gt 5MB){throw "Clip larger than 5 MiB. Check $path"}
$published=Join-Path $reviews (Split-Path $path -Leaf)
[IO.File]::Copy($path,$published,$false)
"Verified 8 s MP4 with game cue audio ($([math]::Round($bytes/1MB,2)) MiB) $published"
