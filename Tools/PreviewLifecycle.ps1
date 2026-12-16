#requires -Version 7.4
param([string]$EncodeOnly,[string]$FFmpeg='ffmpeg.exe')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
if(!(Get-Command $FFmpeg -ErrorAction SilentlyContinue)){$FFmpeg='C:\Program Files\Virtual Desktop Streamer\ffmpeg.exe'}
$ff=(Get-Command $FFmpeg -ErrorAction Stop).Source
$probe=Join-Path (Split-Path $ff) 'ffprobe.exe'
if(!$EncodeOnly){
    $result=@(& "$PSScriptRoot\TestLifecycle.ps1" -CaptureShop)
    $EncodeOnly=$result[-2]
}
$frames=(Get-Item -LiteralPath $EncodeOnly).FullName
if(!(Test-Path -LiteralPath "$frames\Shop.verified") -or (Get-Content "$frames\Shop.verified" -Raw) -notmatch "including armor"){throw "Expected a successful shop test at $frames"}
foreach($i in 0..23){
    if((Get-Item -LiteralPath ($frames+('\Shop{0:D2}.png' -f $i))).Length -lt 1000){throw "Missing shop capture $i"}
}
# Hold the lobby and the three final states. Each sampled second of Buy lasts four video frames.
$font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
$filter=@("tpad=stop_mode=clone:stop=1,settb=1/24,setpts='if(eq(N,0),0,if(lte(N,21),20+4*N,if(eq(N,22),136,if(eq(N,23),160,192))))'",
    'fps=24,trim=end_frame=192',
    'crop=1000:810:220:0,pad=1000:980:0:76:color=0x0C131B',
    'drawbox=x=30:y=21:w=7:h=34:color=0x54E2CB:t=fill',
    "drawtext=$($font):text='MODARENA':fontsize=32:fontcolor=white:x=53:y=26",
    "drawtext=$($font):text='SALT RUN    /    MULTIPLAYER':fontsize=26:fontcolor=0xA7C7D9:x=w-tw-30:y=29")
$labels=@('Waiting for both teams','Buy opens for 20 seconds','Wave purchased for 2 credits','Armor purchased   /   25 points',
    'Live play   /   Late switch rejected','Opponent left   /   Back to lobby','New opponent   /   Shop reset')
$bounds=@(0,24,44,72,104,136,160,192)
for($i=0;$i -lt $labels.Count;$i++){
    $filter+="drawtext=$($font):text='$($labels[$i])':fontsize=36:fontcolor=white:x=30:y=918:enable='between(n,$($bounds[$i]),$($bounds[$i+1]-1))'"
}
$filter+="drawtext=$($font):text='6x COUNTDOWN':fontsize=24:fontcolor=0x54E2CB:x=w-tw-30:y=925:enable='between(n,24,103)'"
$filter+='drawbox=x=0:y=974:w=1000:h=6:color=0x54E2CB:t=fill'
$folder=Join-Path $root 'Saved\Reviews'
New-Item -ItemType Directory -Path $folder -Force | Out-Null
$path=Join-Path $frames ("ModArena-SaltRun-"+(Get-Date -Format 'yyyyMMdd-HHmmss')+'.mp4')
$encoders=(& $ff -hide_banner -encoders 2>&1 | Out-String)
$codec=if($encoders -match 'libx264 '){'libx264'}elseif($encoders -match 'libopenh264 '){'libopenh264'}else{throw 'No H.264 encoder'}
& $ff -n -hide_banner -loglevel error -framerate 24 -i "$frames\Shop%02d.png" -vf ($filter -join ',') -c:v $codec -b:v 2600k -an -pix_fmt yuv420p -movflags +faststart $path
if($LASTEXITCODE){throw "Encoding failed. Retry with -EncodeOnly '$frames'"}
$info=(& $probe -v error -count_frames -select_streams v:0 -show_entries stream=width,height,nb_read_frames,codec_name,duration,pix_fmt -of json $path | ConvertFrom-Json).streams[0]
$bytes=(Get-Item -LiteralPath $path).Length
if($LASTEXITCODE -or $info.nb_read_frames -ne 192 -or $info.width -ne 1000 -or $info.height -ne 980 -or
    $info.codec_name -ne 'h264' -or $info.pix_fmt -ne 'yuv420p' -or [math]::Abs([double]$info.duration-8) -gt .01 -or $bytes -gt 5MB){
    throw "Invalid video. Check $path"
}
$published=Join-Path $folder (Split-Path $path -Leaf)
[IO.File]::Copy($path,$published,$false)
"Verified 8 s MP4 ($([math]::Round($bytes/1MB,2)) MiB) $published"
