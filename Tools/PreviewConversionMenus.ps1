#requires -Version 7.4
# Encode already validated menu captures without relaunching Unreal.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^\d{8}-\d{6}-\d+$')][string]$RelayRun,
    [Parameter(Mandatory)][ValidatePattern('^\d{8}-\d{6}-\d+$')][string]$SaltRun,
    [string]$MediaTools="$env:ProgramFiles\Virtual Desktop Streamer"
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$relay="$root\Saved\RelayMenu\$RelayRun"
$salt="$root\Saved\SaltShop\$SaltRun"
$shops=@(Get-ChildItem -Path $salt -Filter Shop.png -File -Recurse | Sort-Object Length -Descending)
if(!$shops){throw "Render the shop before encoding"}
$shop=($shops | Where-Object FullName -Match '(1440x810|1920x1080)' | Select-Object -First 1) ?? $shops[0]
$grid=$shop.DirectoryName
$frames=@(
    "$grid\Shop.png","$grid\Confirmed.png","$grid\Buy.png",
    "$relay\Sunlock\Saved\01-Courier.png","$relay\Sunlock\Saved\04-Full.png",
    "$relay\Cableworks\Saved\07-Weaver.png","$relay\Cableworks\Saved\08-Shield.png",
    "$relay\Cableworks\Saved\13-Contrast.png"
)
$hashes=foreach($file in $frames){(Get-FileHash -LiteralPath $file).Hash}
if(@($hashes | Sort-Object -Unique).Count -ne $frames.Count){throw 'Duplicate menu capture'}
$reviews=New-Item -ItemType Directory -Path "$root\Saved\Reviews" -Force
$out=Join-Path $reviews "ModArena-ConversionMenus-$(Get-Date -Format yyyyMMdd-HHmmss).mp4"
$inputs=@()
$filters=@()
$labels=''
for($i=0;$i -lt $frames.Count;$i++){
    $inputs+=@('-loop','1','-framerate','24','-t','1.5','-i',$frames[$i])
    $filters+="[$($i):v]scale=1280:720:force_original_aspect_ratio=decrease,pad=1280:720:(ow-iw)/2:(oh-ih)/2,setsar=1,format=yuv420p[p$i]"
    $labels+="[p$i]"
}
$filters+=$labels+'concat=n=8:v=1:a=0[v]'
& "$MediaTools\ffmpeg.exe" -hide_banner -loglevel error -n @inputs -filter_complex ($filters -join ';') -map '[v]' -an -c:v libopenh264 -b:v 2200k -movflags +faststart $out
if($LASTEXITCODE){throw 'Menu encoding failed'}
$video=(& "$MediaTools\ffprobe.exe" -v error -select_streams v:0 -show_entries stream=codec_name,width,height,nb_frames,duration -of json $out | ConvertFrom-Json).streams[0]
if($video.codec_name -ne 'h264' -or $video.nb_frames -ne 288 -or $video.width -ne 1280 -or $video.height -ne 720 -or [math]::Abs([double]$video.duration-12) -gt .05){throw 'Unexpected video format'}
Get-Item -LiteralPath $out | Select-Object FullName,Length
