#requires -Version 7.4
[CmdletBinding()]
param([switch]$EncodeOnly,[string]$MediaTools="$env:ProgramFiles\Virtual Desktop Streamer")
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$frames="$root\Saved\ReturnVoteFilm"
$start=Get-Date
if(!$EncodeOnly){ & "$PSScriptRoot\TestReturnVote.ps1" -Film -TimeoutSeconds 240 | Out-Null }
$hashes=foreach($i in 1..8){
    $f=Get-Item -LiteralPath (Join-Path $frames ('Frame{0:D2}.png' -f $i))
    if((!$EncodeOnly -and $f.LastWriteTime -lt $start) -or $f.Length -lt 10000){throw "Missing fresh game capture $i"}
    (Get-FileHash -LiteralPath $f.FullName).Hash
}
if(($hashes | Sort-Object -Unique).Count -lt 7){throw 'Repeated game capture'}
$reviews=New-Item -ItemType Directory -Force -Path "$root\Saved\Reviews"
$out=Join-Path $reviews "ModArena-ReturnVote-$(Get-Date -Format yyyyMMdd-HHmmss).mp4"
& "$MediaTools\ffmpeg.exe" -hide_banner -loglevel error -framerate 1 -start_number 1 -i "$frames\Frame%02d.png" -t 8 -vf 'scale=1120:630,fps=24' -c:v libopenh264 -b:v 2600k -pix_fmt yuv420p -movflags +faststart $out
if($LASTEXITCODE){throw 'Return vote encoding failed. Retry using -EncodeOnly.'}
$stream=(& "$MediaTools\ffprobe.exe" -v error -select_streams v:0 -show_entries stream=codec_name,width,height,nb_frames,duration -of json $out|ConvertFrom-Json).streams[0]
if($stream.codec_name -ne 'h264' -or $stream.width -ne 1120 -or $stream.height -ne 630 -or $stream.nb_frames -ne 192 -or [Math]::Abs([double]$stream.duration-8) -gt .05){throw "Invalid preview $out"}
Write-Output $out
