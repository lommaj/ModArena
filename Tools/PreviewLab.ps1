param(
    [string]$EngineRoot = "$HOME\Epic Games\UE_5.9",
    [string]$FFmpeg = 'ffmpeg.exe',
    [switch]$Cases,
    [switch]$Timber,
    [switch]$Forearm,
    [switch]$BothArms,
    [switch]$Motion,
    [switch]$Courier,
    [switch]$Excessive,
    [switch]$Arenas,
    [switch]$Deathmatch,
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
if($BothArms){
    if($Deathmatch -or $Arenas -or $Forearm -or $Cases -or $Timber -or $Motion -or $Excessive){throw 'Use -BothArms on its own'}
    $Courier=$true
    $log="$root\Saved\CourierRelease.log"
    $frames="$root\Saved\CourierReleaseFrames"
}
if($Deathmatch -and $Arenas){throw 'Choose one preview scene'}
if($Deathmatch){$log="$root\Saved\DmPreview.log";$frames="$root\Saved\DmPreviewFrames"}
if($Arenas){$log="$root\Saved\MapPreview.log";$frames="$root\Saved\MapPreviewFrames"}
New-Item -ItemType Directory -Path $frames,$reviews -Force | Out-Null
if(!$EncodeOnly){
    $env:TMP="$root\Intermediate"
    $env:TEMP=$env:TMP
    $start=Get-Date
    $scene=if($BothArms){'-PreviewBothArms'}elseif($Motion){'-PreviewMotion'}elseif($Forearm){'-PreviewForearm'}elseif($Timber){'-PreviewTimber'}elseif($Cases){'-PreviewCases'}else{'-PreviewGlass'}
    $character=if($Courier){'-Courier'}else{'-Relay'}
    $effects=if($Excessive){'-LabExcessive'}else{'-LabHybrid'}
    $target=if($Deathmatch){@("/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse","-ReviewDeathmatch")}elseif($Arenas){@("/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=Sunlock","-Survey","-MapReview")}else{@("-LabPreview",$scene,$character,$effects)}
    & "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\ModArena.uproject" @target -game -RenderOffscreen -windowed -ResX=840 -ResY=840 -UseFixedTimeStep -FPS=60 -nosound -unattended -MULTIHOME=127.0.0.1 -NoMessaging -DisablePlugins=ModelContextProtocol -nop4 -NoLiveCoding -NoSplash "-AbsLog=$log" *> "$root\Saved\LabPreview-console.txt"
    if($LASTEXITCODE){throw "Capture failed. Check Saved\LabPreview-console.txt and $log"}
}
if(!$EncodeOnly -and (Get-Item $log).LastWriteTime -lt $start){throw "Stale log: $log"}
if(!(Select-String 'PREVIEW complete frames=156' $log -Quiet) -or
    (Select-String 'Error: PREVIEW|Fatal error|Ensure condition failed' $log -Quiet)){throw "Check $log"}
if($BothArms){
    foreach($side in 'l','r'){
        if(!(Select-String "PREVIEW release lowerarm_$side frames=78 gap=" $log -Quiet)){throw "Missing Courier release for $side"}
    }
}
for($i=0;$i -lt 156;$i++){
    $frame=Get-Item -LiteralPath (Join-Path $frames ('Frame{0:D4}.png' -f $i))
    if($frame.Length -lt 1000 -or (!$EncodeOnly -and $frame.LastWriteTime -lt $start)){throw "Missing capture $i"}
}

# Keep the approved framing and labels.
$font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
$filter=@(
    'trim=end_frame=156',
    'pad=840:1050:0:84:color=0x0C131B',
    'drawbox=x=35:y=25:w=7:h=34:color=0x54E2CB:t=fill',
    "drawtext=${font}:text='MODARENA':fontsize=34:fontcolor=white:x=59:y=29",
    "drawtext=${font}:text='DAMAGE LAB':fontsize=27:fontcolor=0x94B2C2:x=w-tw-35:y=33"
)
if($Deathmatch){
    $filter[4]=$filter[4].Replace('DAMAGE LAB','PUMP HOUSE')
    $parts=@('Reduced','Hybrid','Excessive')
    $bounds=@(0,52,104,156)
}elseif($Arenas){
    $filter[4]=$filter[4].Replace('DAMAGE LAB','ARENA TOUR')
    $parts=@('Sunlock','Cableworks','Saltworks')
    $bounds=@(0,52,104,156)
}elseif($BothArms){
    $filter[4]=$filter[4].Replace('DAMAGE LAB','COURIER-01')
    $parts=@('Left forearm','Right forearm')
    $bounds=@(0,78,156)
}elseif(Select-String 'PREVIEW motion' $log -Quiet){
    $title=if(Select-String 'PREVIEW courier' $log -Quiet){'Courier-01 idle'}else{'Relay-01 idle'}
    $parts=@($title,'Run and strafe','Jump and land')
    $bounds=@(0,26,104,156)
}elseif(Select-String 'PREVIEW forearm' $log -Quiet){
    $parts=@('Armored forearm','Elbow coupling','Loose module')
    $bounds=@(0,60,98,156)
}elseif(Select-String 'PREVIEW timber' $log -Quiet){
    $parts=@('Split a plank','Wave with cover','Wave after collapse')
    $bounds=@(0,43,99,156)
}elseif(Select-String 'PREVIEW cases' $log -Quiet){
    $parts=@('Arm release','Case collision','Shockwave')
    $bounds=@(0,26,78,156)
}else{
    $parts=@('Glass fracture','Shard contact','Shockwave')
    $bounds=@(0,44,84,156)
}
for($i=0;$i -lt $parts.Count;$i++){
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
if($Deathmatch){$base=$base.Replace('ModArena-Lab','ModArena-Deathmatch')}
if($Arenas){$base=$base.Replace('ModArena-Lab','ModArena-Maps')}
if($BothArms){$base=$base.Replace('ModArena-Lab','ModArena-Courier')}
$path="$base.mp4"
if(Test-Path -LiteralPath $path){throw "Review already exists: $path"}
& $ff -n -hide_banner -loglevel error -framerate 24 -i "$frames\Frame%04d.png" -vf ($filter -join ',') @codec -an -pix_fmt yuv420p -movflags +faststart $path
if($LASTEXITCODE){throw 'MP4 encode failed'}
$info=(& $probe -v error -count_frames -select_streams v:0 -show_entries stream=width,height,nb_read_frames,codec_name,duration,pix_fmt -of json $path | ConvertFrom-Json).streams[0]
if($LASTEXITCODE -or $info.nb_read_frames -ne 156 -or $info.width -ne 840 -or $info.height -ne 1050 -or
    $info.codec_name -ne 'h264' -or $info.pix_fmt -ne 'yuv420p' -or [math]::Abs([double]$info.duration-6.5) -gt .01){
    throw "MP4 validation failed: $path"
}
$bytes=(Get-Item -LiteralPath $path).Length
if($bytes -gt 5MB){throw "Preview exceeds 5 MiB: $path"}
"Verified 6.5s MP4 ($([math]::Round($bytes/1MB,2)) MiB) $path"
