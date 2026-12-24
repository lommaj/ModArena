#requires -Version 7.4
# Produce a fast-start MP4 sibling for remote playback. Keep the source intact.
[CmdletBinding()]
param(
    [Parameter(Mandatory,Position=0)][string]$Source,
    [string]$Directory,
    [string]$FFmpeg='ffmpeg.exe',
    [switch]$KeepResolution
)
$ErrorActionPreference='Stop'
$inputFile=Get-Item -LiteralPath $Source
if(!$Directory){$Directory=Join-Path $inputFile.DirectoryName 'Phone'}
if($FFmpeg -eq 'ffmpeg.exe' -and !(Get-Command $FFmpeg -ErrorAction SilentlyContinue)){
    $FFmpeg='C:\Program Files\Virtual Desktop Streamer\ffmpeg.exe'
}
$ff=(Get-Command $FFmpeg -CommandType Application).Source
$probe=Join-Path (Split-Path $ff -Parent) 'ffprobe.exe'
function Get-PreviewStreams([string]$Path){
    $info=& $probe -v error -show_entries 'stream=codec_type,codec_name,pix_fmt,width,height,duration,nb_frames' -of json $Path | ConvertFrom-Json
    if($LASTEXITCODE){throw "Cannot read $Path"}
    return $info.streams
}
$streams=Get-PreviewStreams $inputFile.FullName
$video=@($streams | Where-Object codec_type -eq video)[0]
$seconds=[double]$video.duration
if($seconds -le 0){throw 'Expected a video with a known duration'}
$audio=($streams.codec_type -contains 'audio')
# Reserve space for the MP4 container and AAC. Aim below 3 MB with a 4 MB ceiling.
$ceiling=if($KeepResolution){4500}else{950}
$rate=[math]::Min($ceiling,[math]::Floor(22400/$seconds)-80*[int]$audio)
if($rate -lt 320){throw 'Split this review into shorter clips for mobile playback'}
$encoders=& $ff -hide_banner -encoders 2>&1 | Out-String
if($encoders -match 'libx264 '){$codec=@('-c:v','libx264','-preset','medium')}
elseif($encoders -match 'h264_nvenc '){$codec=@('-c:v','h264_nvenc','-preset','p6','-rc','vbr','-multipass','fullres','-spatial-aq','1')}
elseif($encoders -match 'libopenh264 '){$codec=@('-c:v','libopenh264')}
else{throw 'An H.264 encoder is required'}
$scale=if($video.width -ge $video.height){'854:480'}else{'480:854'}
$vf="scale=${scale}:force_original_aspect_ratio=decrease:force_divisible_by=2:flags=lanczos,setsar=1"
if($KeepResolution){$vf="setsar=1"}
$null=New-Item -ItemType Directory -Path $Directory -Force
$file=Join-Path $Directory ($inputFile.BaseName+'-Phone.mp4')
if(Test-Path -LiteralPath $file){throw "Already exists $file"}
& $ff -n -hide_banner -loglevel error -i $inputFile.FullName -map 0:v:0 -map '0:a:0?' -vf $vf @codec -b:v "${rate}k" -maxrate "${rate}k" -bufsize "$($rate*2)k" -pix_fmt yuv420p -c:a aac -ac 2 -b:a 80k -movflags +faststart $file
if($LASTEXITCODE){throw "Encode failed for $file"}
$encoded=Get-PreviewStreams $file
$check=@($encoded | Where-Object codec_type -eq video)[0]
$bytes=(Get-Item -LiteralPath $file).Length
if($KeepResolution -and ($check.width -ne $video.width -or $check.height -ne $video.height)){throw "Resolution changed for $file"}
if($bytes -gt 4000000 -or $check.codec_name -ne 'h264' -or $check.pix_fmt -ne 'yuv420p' -or
   $audio -ne ($encoded.codec_type -contains 'audio') -or
   [math]::Abs([double]$check.duration-$seconds) -gt 0.05 -or
   ($video.nb_frames -and $check.nb_frames -ne $video.nb_frames)){
    throw "Check size, duration and streams for $file"
}
& $ff -hide_banner -v error -xerror -i $file -f null -
if($LASTEXITCODE){throw "Decode failed for $file"}
[pscustomobject]@{Name=(Split-Path $file -Leaf);MB=[math]::Round($bytes/1e6,2);Seconds=$seconds;Frames=$check.nb_frames;Audio=$audio}
