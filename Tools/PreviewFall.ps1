#requires -Version 7.4
# Three real editor clients on loopback. Only the first viewport is rendered.
[CmdletBinding()]
param(
    [switch]$EncodeOnly,
    [ValidatePattern('^[a-f0-9]{32}$')][string]$Take,
    [string]$MediaTools="$env:ProgramFiles\Virtual Desktop Streamer"
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$encoder="$MediaTools\ffmpeg.exe"
$probe="$MediaTools\ffprobe.exe"
foreach($file in $encoder,$probe,'C:\Windows\Fonts\segoeuib.ttf'){
    if(!(Test-Path -LiteralPath $file -PathType Leaf)){throw "Missing $file"}
}
if(!$EncodeOnly){
    if($Take){throw 'Pass -EncodeOnly with a previous take.'}
    $result=& "$PSScriptRoot\TestGear.ps1" -Circuit -LateJoin -FallFilm -TimeoutSeconds 180
    $Take=Split-Path $result.Logs -Leaf
}
if(!$Take){throw 'Supply -Take with the verified gear session ID.'}
$dir="$root\Saved\Gear\$Take"
$proof=Get-Content "$dir\report.json" -Raw|ConvertFrom-Json
if(!$proof.follow.restored -or $proof.follow.item.action -cne 'loop' -or !$proof.lateJoin){throw 'Missing verified fall and return'}
$inputs=@()
$steps=@()
$font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
$labels='CROWN    /    BEFORE THE FALL','SPECTATOR    /    HALF SPEED','DUET    /    BACK IN PLAY'
$counts=54,72,45
foreach($i in 0..2){
    $frames=@(Get-ChildItem -LiteralPath $dir -Filter "Take$i-????.bgra" -File|Sort-Object Name)
    if($frames.Count -lt 12 -or @($frames|Where-Object Length -ne 3686400).Count){throw "Incomplete take $i in $dir"}
    for($j=0;$j -lt $frames.Count;$j++){
        if($frames[$j].Name -ne ('Take{0}-{1:D4}.bgra' -f $i,$j)){throw "Missing frame $i/$j"}
    }
    $inputs+=@('-f','image2','-video_size','1280x720','-pixel_format','bgra','-vcodec','rawvideo','-framerate',"$($frames.Count * 30)/$($counts[$i])",'-i',"$dir\Take$i-%04d.bgra")
    $steps+="[$($i):v]fps=30,tpad=stop_mode=clone:stop_duration=0.2,trim=end_frame=$($counts[$i]),setpts=PTS-STARTPTS,pad=1280:792:0:72:color=0x09131E,drawbox=x=29:y=21:w=6:h=30:color=0x74EFDD:t=fill,drawtext=$($font):text='CIRCUIT    /    PUMP HOUSE':fontsize=28:fontcolor=white:x=51:y=(72-th)/2,drawtext=$($font):text='$($labels[$i])':fontsize=27:fontcolor=0xBCE0EB:x=w-tw-30:y=(72-th)/2[p$i]"
}
$steps+='[p0][p1][p2]concat=n=3:v=1:a=0[out]'
$reviews=New-Item -ItemType Directory -Force -Path "$root\Saved\Reviews"
$out=Join-Path $reviews "ModArena-Fall-$(Get-Date -Format yyyyMMdd-HHmmss).mp4"
& $encoder -n -hide_banner -loglevel error @inputs -filter_complex ($steps -join ';') -map '[out]' -r 30 -an -c:v libopenh264 -b:v 3400k -pix_fmt yuv420p -movflags +faststart $out
if($LASTEXITCODE){throw "Encoding failed. Retry with -EncodeOnly -Take $Take"}
$stream=(& $probe -v error -select_streams v:0 -count_frames -show_entries stream=codec_name,width,height,pix_fmt,nb_read_frames,duration -of json $out|ConvertFrom-Json).streams[0]
if($LASTEXITCODE -or $stream.codec_name -ne 'h264' -or $stream.width -ne 1280 -or $stream.height -ne 792 -or
   $stream.pix_fmt -ne 'yuv420p' -or $stream.nb_read_frames -ne 171 -or
   [Math]::Abs([double]$stream.duration-5.7) -gt .03){throw "Invalid preview $out"}
Write-Output $out
