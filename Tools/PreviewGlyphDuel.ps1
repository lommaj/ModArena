#requires -Version 7.4
# A local flipbook of the six rendered verification captures.
[CmdletBinding()]
param([ValidatePattern('^\d{8}-\d{6}-\d+\z')][string]$ReviewRun,
    [string]$MediaTools="$env:ProgramFiles\Virtual Desktop Streamer")
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
if(!$ReviewRun){
    $runs=@(Get-ChildItem "$root\Saved\PackReview" -Directory -ErrorAction SilentlyContinue|ForEach-Object Name)
    & "$PSScriptRoot\TestCatalogPack.ps1" -ArtPack -Render|Out-Null
    $new=@(Get-ChildItem "$root\Saved\PackReview" -Directory|Where-Object Name -NotIn $runs)
    if($new.Count -ne 1){throw 'Select the successful render with -ReviewRun'}
    $ReviewRun=$new[0].Name
}
$dir=Get-Item -LiteralPath "$root\Saved\PackReview\$ReviewRun\Saved"
$frames=New-Item -ItemType Directory -Path "$($dir.FullName)\GlyphClip" -Force
$i=0
$hashes=foreach($mode in 0,1){
    foreach($name in 'Beacon','Swell','Flare'){
        $file=Get-Item -LiteralPath "$($dir.FullName)\$name-$mode.png"
        if($file.Length -lt 10000){throw "Incomplete capture $name-$mode"}
        Copy-Item -LiteralPath $file.FullName -Destination "$($frames.FullName)\$i.png" -Force
        ++$i
        (Get-FileHash -LiteralPath $file.FullName).Hash
    }
}
if(($hashes|Sort-Object -Unique).Count -ne 6){throw 'Expected six distinct game views'}
$reviews=New-Item -ItemType Directory -Force -Path "$root\Saved\Reviews"
$file="$($reviews.FullName)\ModArena-GlyphDuel-$ReviewRun.mp4"
& "$MediaTools\ffmpeg.exe" -y -hide_banner -loglevel error -framerate 1 -start_number 0 -i "$($frames.FullName)\%d.png" -t 6 -vf 'crop=800:450:640:360,fps=24' -c:v libopenh264 -b:v 1700k -pix_fmt yuv420p -movflags +faststart $file
if($LASTEXITCODE){throw 'GlyphDuel preview encode failed'}
$meta=(& "$MediaTools\ffprobe.exe" -v error -select_streams v:0 -show_entries stream=codec_name,width,height,nb_frames,duration -of json $file|ConvertFrom-Json).streams[0]
if($meta.codec_name -ne 'h264' -or $meta.width -ne 800 -or $meta.height -ne 450 -or $meta.nb_frames -ne 144 -or [Math]::Abs([double]$meta.duration-6) -gt .05){throw 'Unexpected video format'}
$file
