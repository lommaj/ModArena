#requires -Version 7.4
[CmdletBinding()]
param([switch]$EncodeOnly,[string]$MediaTools="$env:ProgramFiles\Virtual Desktop Streamer",
      [string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$base="$root\Saved\WoundFilm"
$encoder="$MediaTools\ffmpeg.exe"
$probe="$MediaTools\ffprobe.exe"
foreach($file in $encoder,$probe,'C:\Windows\Fonts\segoeuib.ttf'){
    if(!(Test-Path -LiteralPath $file -PathType Leaf)){throw "Missing $file"}
}
if(!$EncodeOnly){
    $take="$(Get-Date -Format yyyyMMddHHmmssfff)$PID"
    $dir=(New-Item -ItemType Directory -Path "$base\$take").FullName
    $start=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
    $url='/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Front=Match?Mode=CTF?Arena=Foundry?Profile=Foundry?Practice=0?Target=3?TimeLimit=600?Switches=0'
    foreach($arg in @("$root\ModArena.uproject",$url,'-game','-RenderOffscreen','-windowed','-ResX=1280','-ResY=720',
        '-NoSplash','-NoLiveCoding','-nosound','-unattended','-nop4','-NoMessaging','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-MULTIHOME=127.0.0.1','-UseFixedTimeStep','-FPS=60','-LobbyProof','-NoTeamBots','-WoundsProof','-WoundFilm',
        "-WoundTake=$take","-UserDir=$dir\User","-AbsLog=$dir\Game.log")){
        $start.ArgumentList.Add($arg)
    }
    $proc=[Diagnostics.Process]::Start($start)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit(240000)){$proc.Kill($true);throw "Timed out. Check $dir\Game.log"}
        if($proc.ExitCode){throw "Capture failed. Check $dir\Game.log"}
    }finally{$proc.Dispose()}
}else{
    $dir=Get-ChildItem -Directory -LiteralPath $base|Where-Object {Test-Path -LiteralPath "$($_.FullName)\verified.txt"}|
        Sort-Object Name -Descending|Select-Object -First 1 -ExpandProperty FullName
}
if(!$dir -or !(Test-Path -LiteralPath "$dir\verified.txt") -or
   (Get-Content -LiteralPath "$dir\verified.txt" -Raw).Trim() -ne 'CTF PERSISTENT GIBS'){
    throw "No verified gameplay capture. Check $dir\Game.log"
}
$frames=@(Get-ChildItem -File -LiteralPath $dir -Filter 'Frame????.png'|Sort-Object Name)
if($frames.Count -ne 240){throw "Expected 240 gameplay frames in $dir"}
for($i=0;$i -lt 240;$i++){
    if($frames[$i].Name -ne ('Frame{0:D4}.png' -f $i) -or $frames[$i].Length -lt 10000){throw "Bad frame $i"}
}
$font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
$filters=@('pad=1280:792:0:72:color=0x09131E','drawbox=x=29:y=21:w=6:h=30:color=0x74EFDD:t=fill',
    "drawtext=$($font):text='CTF    /    FOUNDRY':fontsize=29:fontcolor=white:x=51:y=(72-th)/2",
    "drawtext=$($font):text='FIRST LIFE':fontsize=27:fontcolor=0xBCE0EB:x=w-tw-30:y=(72-th)/2:enable='lt(n,112)'",
    "drawtext=$($font):text='SECOND LIFE    /    DEBRIS STAYS':fontsize=27:fontcolor=0xBCE0EB:x=w-tw-30:y=(72-th)/2:enable='gte(n,112)'")
$reviews=New-Item -ItemType Directory -Force -Path "$root\Saved\Reviews"
$out=Join-Path $reviews "ModArena-Wounds-$(Get-Date -Format yyyyMMdd-HHmmss).mp4"
& $encoder -n -hide_banner -loglevel error -framerate 30 -i "$dir\Frame%04d.png" -vf ($filters -join ',') -an -c:v libopenh264 -b:v 3600k -pix_fmt yuv420p -movflags +faststart $out
if($LASTEXITCODE){throw 'Encoding failed. Retry with -EncodeOnly.'}
$video=(& $probe -v error -select_streams v:0 -count_frames -show_entries stream=codec_name,width,height,pix_fmt,nb_read_frames,duration -of json $out|ConvertFrom-Json).streams[0]
if($LASTEXITCODE -or $video.codec_name -ne 'h264' -or $video.width -ne 1280 -or $video.height -ne 792 -or
    $video.pix_fmt -ne 'yuv420p' -or $video.nb_read_frames -ne 240 -or [Math]::Abs([double]$video.duration-8) -gt .02){
    throw "Invalid preview $out"
}
# Only discard this invocation's own numbered frames after H.264 verification.
# Leave failed captures available for -EncodeOnly.
if(!$EncodeOnly -and $dir -ceq (Join-Path $base $take) -and $take -cmatch '^\d+$'){
    foreach($frame in $frames){
        if($frame.DirectoryName -ceq $dir -and $frame.Name -cmatch '^Frame\d{4}\.png$' -and !$frame.LinkType){
            Remove-Item -LiteralPath $frame.FullName
        }
    }
}
Write-Output $out
