param(
    [string]$EngineRoot = "$HOME\Epic Games\UE_5.9",
    [string]$FFmpeg = 'ffmpeg.exe',
    [switch]$EncodeOnly
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
Set-Location -LiteralPath $root
if(!(Get-Command $FFmpeg -ErrorAction SilentlyContinue)){
    $FFmpeg='C:\Program Files\Virtual Desktop Streamer\ffmpeg.exe'
}
$ff=(Get-Command $FFmpeg -ErrorAction Stop).Source
$probe=Join-Path (Split-Path $ff) 'ffprobe.exe'
if(!(Test-Path -LiteralPath $probe)){throw "Expected ffprobe.exe next to FFmpeg"}
$frames="$root\Saved\PreviewFrames"
$reviews="$root\Saved\Reviews"
$log="$root\Saved\LabPreview.log"
New-Item -ItemType Directory -Path $frames,$reviews -Force | Out-Null
if(!$EncodeOnly){
    $env:TMP="$root\Intermediate"
    $env:TEMP=$env:TMP
    $start=Get-Date
    & "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\ModArena.uproject" -game -RenderOffscreen -windowed -ResX=840 -ResY=840 -LabPreview -UseFixedTimeStep -FPS=60 -nosound -unattended -nop4 -NoLiveCoding -NoSplash "-AbsLog=$log"
    if($LASTEXITCODE){throw "Preview capture failed. Check $log"}
}
if(!(Select-String 'PREVIEW complete frames=156' $log -Quiet) -or
    (Select-String 'Error: PREVIEW|Fatal error|Ensure condition failed' $log -Quiet)){throw "Check $log"}
for($i=0;$i -lt 156;$i++){
    $frame=Get-Item -LiteralPath (Join-Path $frames ('Frame{0:D4}.png' -f $i))
    if($frame.Length -lt 1000 -or (!$EncodeOnly -and $frame.LastWriteTime -lt $start)){throw "Missing capture $i"}
}

# One edit for both formats. Only the letterbox areas carry labels.
$font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
$filter=@(
    'trim=end_frame=156',
    'pad=840:1050:0:84:color=0x0C131B',
    'drawbox=x=35:y=25:w=7:h=34:color=0x54E2CB:t=fill',
    "drawtext=${font}:text='MODARENA':fontsize=34:fontcolor=white:x=59:y=29",
    "drawtext=${font}:text='DAMAGE LAB':fontsize=27:fontcolor=0x94B2C2:x=w-tw-35:y=33"
)
$parts=@('Glass fracture','Shard contact','Shockwave')
$bounds=@(0,44,84,156)
for($i=0;$i -lt 3;$i++){
    $when="enable='between(n,$($bounds[$i]),$($bounds[$i+1]-1))'"
    $filter+="drawtext=${font}:text='0$($i+1)':fontsize=36:fontcolor=0x54E2CB:x=35:y=967:$when"
    $filter+="drawtext=${font}:text='$($parts[$i])':fontsize=40:fontcolor=white:x=109:y=964:$when"
}
$filter+="drawtext=${font}:text='0.4x SPEED':fontsize=25:fontcolor=0x94B2C2:x=w-tw-35:y=976"
$filter+='drawbox=x=0:y=1044:w=840:h=6:color=0x54E2CB:t=fill'
$base=Join-Path $reviews ("ModArena-Lab-"+(Get-Date -Format 'yyyyMMdd-HHmmss'))
$encoders=(& $ff -hide_banner -encoders 2>&1 | Out-String)
if($encoders -match 'libx264 '){$codec=@('-c:v','libx264','-crf','19','-preset','fast')}
elseif($encoders -match 'libopenh264 '){$codec=@('-c:v','libopenh264','-b:v','2300k')}
else {throw 'An FFmpeg build with libx264 or libopenh264 is required.'}
& $ff -hide_banner -loglevel error -framerate 24 -i "$frames\Frame%04d.png" -vf ($filter -join ',') @codec -an -pix_fmt yuv420p -movflags +faststart "$base.mp4"
if($LASTEXITCODE){throw 'MP4 encode failed'}
$gif='fps=12,scale=400:500:flags=lanczos,split[a][b];[a]palettegen=stats_mode=diff:max_colors=192[p];[b][p]paletteuse=dither=bayer:bayer_scale=3:diff_mode=rectangle'
& $ff -hide_banner -loglevel error -i "$base.mp4" -filter_complex $gif -loop 0 "$base.gif"
if($LASTEXITCODE){throw 'GIF encode failed'}
foreach($ext in 'gif','mp4'){
    $path="$base.$ext"
    $info=(& $probe -v error -count_frames -select_streams v:0 -show_entries stream=width,height,nb_read_frames,codec_name -of json $path | ConvertFrom-Json).streams[0]
    $expected=if($ext -eq 'gif'){78}else{156}
    if($LASTEXITCODE -or $info.nb_read_frames -ne $expected -or $info.width*5 -ne $info.height*4){throw "Validation failed for $path"}
    Get-Item -LiteralPath $path | Select-Object FullName,Length
}
