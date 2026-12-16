#requires -Version 7.4
[CmdletBinding()]
param(
    [switch]$EncodeOnly,
    [switch]$SaltOnly,
    [string]$MediaTools="$env:ProgramFiles\Virtual Desktop Streamer",
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9"
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$film="$root\Saved\WearFilm"
$ffmpeg="$MediaTools\ffmpeg.exe"
$probe="$MediaTools\ffprobe.exe"
foreach($file in $ffmpeg,$probe,'C:\Windows\Fonts\segoeuib.ttf'){
    if(!(Test-Path -LiteralPath $file -PathType Leaf)){throw "Missing $file"}
}
$passes=[ordered]@{
    arena='ArenaMode?Arena=PumpHouse?Mode=DM?Practice=1'
    salt='SaltRunMode?Arena=Saltworks?Mode=SALTRUN?Profile=Foundry'
}
if($SaltOnly){$passes.Remove('arena')}
if($EncodeOnly){
    $dir=Get-ChildItem -LiteralPath $film -Directory | Where-Object {
        $_.Name -match '^[0-9]+$' -and (Test-Path "$($_.FullName)\salt.txt") -and
            ((Test-Path "$($_.FullName)\arena.txt") -ne $SaltOnly.IsPresent)
    } | Sort-Object Name -Descending | Select-Object -First 1 -ExpandProperty FullName
    if(!$dir){throw 'No complete wear take for encoding.'}
}else{
    $take="$(Get-Date -Format yyyyMMddHHmmssfff)$PID"
    $dir=(New-Item -ItemType Directory -Path "$film\$take").FullName
    foreach($pack in $passes.Keys){
        $log="$dir\$pack.log"
        $start=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
        $start.WorkingDirectory=$root
        $start.UseShellExecute=$false
        $start.WindowStyle='Hidden'
        $start.CreateNoWindow=$true
        $start.RedirectStandardOutput=$true
        $url="/Engine/Maps/Entry?game=/Script/ModArena.$($passes[$pack])?Front=Match"
        foreach($arg in @("$root\ModArena.uproject",$url,'-game','-RenderOffscreen','-windowed','-ResX=1280','-ResY=720',
            '-NoSplash','-NoLiveCoding','-nosound','-unattended','-nop4','-NoMessaging','-DisablePlugins=ModelContextProtocol',
            '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
            '-MULTIHOME=127.0.0.1','-UseFixedTimeStep','-FPS=60','-LobbyProof','-WearFilm',"-WearTake=$take",
            "-UserDir=$dir\$pack","-AbsLog=$log")){
            $start.ArgumentList.Add($arg)
        }
        $process=[Diagnostics.Process]::Start($start)
        try{
            $process.BeginOutputReadLine()
            if(!$process.WaitForExit(300000)){ $process.Kill($true); throw "Wear capture timed out. See $log" }
            if($process.ExitCode -or !(Test-Path -LiteralPath "$dir\$pack.txt")){throw "Wear capture failed. See $log"}
        }finally{$process.Dispose()}
    }
}

$base=@(if(!$SaltOnly){Get-Content -LiteralPath "$dir\arena.txt"})
$salt=Get-Content -LiteralPath "$dir\salt.txt"
if((!$SaltOnly -and ($base -join ' ') -cne 'PULSE TIDE NOVA FLUX COMET VORTEX ARC PRISM ECLIPSE') -or
   ($salt -join ' ') -cne 'SPARK WAVE PRISM SKIP REACH FOLD CHIME KNOT VEIL'){throw "Unexpected selection list in $dir"}
$frames=Get-ChildItem -LiteralPath $dir -File -Filter 'Frame????.png'
$startFrame=if($SaltOnly){270}else{0}
$expected=540-$startFrame
if($frames.Count -ne $expected -or ($frames|Measure-Object Length -Minimum).Minimum -lt 10000){
    throw "Expected $expected game frames in $dir"
}
$font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
$filters=@('pad=1280:792:0:72:color=0x09131E',
    'drawbox=x=29:y=21:w=6:h=30:color=0x74EFDD:t=fill',
    "drawtext=$($font):text='ROOK':fontsize=30:fontcolor=white:x=51:y=(72-th)/2")
$labels=$base+$salt
for($i=0;$i -lt $labels.Count;$i++){
    $map=if($i -lt $base.Count){'PUMP HOUSE'}else{'SALTWORKS'}
    $key=if($i -lt $base.Count){$i+1}else{@(1,2,3,5,6,7,8,9,0)[$i-$base.Count]}
    $name=('{0}    /    KEY {1}    {2}' -f $map,$key,$labels[$i])
    $filters+="drawtext=$($font):text='$name':fontsize=28:fontcolor=0xBCE0EB:x=w-tw-30:y=(72-th)/2:enable='between(n,$($i*30),$($i*30+29))'"
}
$reviews=New-Item -ItemType Directory -Force -Path "$root\Saved\Reviews"
$out=Join-Path $reviews "ModArena-Wear-$(Get-Date -Format yyyyMMdd-HHmmss).mp4"
& $ffmpeg -n -hide_banner -loglevel error -framerate 30 -start_number $startFrame -i "$dir\Frame%04d.png" -vf ($filters -join ',') -an -c:v libopenh264 -b:v 3400k -pix_fmt yuv420p -movflags +faststart $out
if($LASTEXITCODE){throw 'Wear encoding failed. Retry with -EncodeOnly.'}
$stream=(& $probe -v error -select_streams v:0 -count_frames -show_entries stream=codec_name,width,height,pix_fmt,nb_read_frames,duration,r_frame_rate -of json $out|ConvertFrom-Json).streams[0]
if($LASTEXITCODE -or $stream.codec_name -ne 'h264' -or $stream.width -ne 1280 -or $stream.height -ne 792 -or
   $stream.pix_fmt -ne 'yuv420p' -or $stream.r_frame_rate -ne '30/1' -or $stream.nb_read_frames -ne $expected -or
   [Math]::Abs([double]$stream.duration-($expected/30)) -gt .02){throw "Invalid preview $out"}
Write-Output $out
