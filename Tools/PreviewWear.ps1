#requires -Version 7.4
[CmdletBinding()]
param(
    [switch]$EncodeOnly,
    [switch]$SaltOnly,
    [switch]$RelayOnly,
    [string]$MediaTools="$env:ProgramFiles\Virtual Desktop Streamer",
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9"
)
$ErrorActionPreference='Stop'
if($RelayOnly -and $SaltOnly){throw 'Choose either -RelayOnly or -SaltOnly.'}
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
if($RelayOnly){$passes=[ordered]@{relay='RelayMode?Arena=Sunlock?Mode=CTF?Profile=Foundry?Practice=0'}}
if($EncodeOnly){
    $dir=Get-ChildItem -LiteralPath $film -Directory | Where-Object {
        $_.Name -match '^[0-9]+$' -and
            ((Test-Path -LiteralPath "$($_.FullName)\relay.txt") -eq $passes.Contains('relay')) -and
            ((Test-Path -LiteralPath "$($_.FullName)\salt.txt") -eq $passes.Contains('salt')) -and
            ((Test-Path -LiteralPath "$($_.FullName)\arena.txt") -eq $passes.Contains('arena'))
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
        if($RelayOnly){$start.ArgumentList.Add('-NoTeamBots')}
        $process=[Diagnostics.Process]::Start($start)
        try{
            $process.BeginOutputReadLine()
            if(!$process.WaitForExit(300000)){ $process.Kill($true); throw "Wear capture timed out. See $log" }
            if($process.ExitCode -or !(Test-Path -LiteralPath "$dir\$pack.txt")){throw "Wear capture failed. See $log"}
        }finally{$process.Dispose()}
    }
}

$base=@(if($passes.Contains('arena')){Get-Content -LiteralPath "$dir\arena.txt"})
if($RelayOnly){
    $relay=Get-Content -LiteralPath "$dir\relay.txt"
    if(($relay -join ' ') -cne 'SWIFT BASTION MENDER ANCHOR KITE WEAVER'){throw "Unexpected Relay selection list in $dir"}
    $labels=@('COURIER  /  SWIFT','WARDEN  /  BASTION','MENDER','ANCHOR','KITE','WEAVER')
    $hold=36
}else{
    $salt=Get-Content -LiteralPath "$dir\salt.txt"
    if((!$SaltOnly -and ($base -join ' ') -cne 'PULSE TIDE NOVA FLUX COMET VORTEX ARC PRISM ECLIPSE') -or
       ($salt -join ' ') -cne 'SPARK WAVE PRISM SKIP REACH FOLD CHIME KNOT VEIL'){throw "Unexpected selection list in $dir"}
    $labels=$base+$salt
    $hold=30
}
$frames=Get-ChildItem -LiteralPath $dir -File -Filter 'Frame????.png'
$startFrame=if($SaltOnly){270}else{0}
$expected=$hold*$labels.Count
if($frames.Count -ne $expected -or ($frames|Measure-Object Length -Minimum).Minimum -lt 10000){
    throw "Expected $expected game frames in $dir"
}
$font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
$filters=@('pad=1280:792:0:72:color=0x09131E',
    'drawbox=x=29:y=21:w=6:h=30:color=0x74EFDD:t=fill',
    "drawtext=$($font):text='ROOK':fontsize=30:fontcolor=white:x=51:y=(72-th)/2")
for($i=0;$i -lt $labels.Count;$i++){
    $map=if($RelayOnly){'RELAY    /    SUNLOCK'}elseif($i -lt $base.Count){'PUMP HOUSE'}else{'SALTWORKS'}
    $key=if($RelayOnly -or $i -lt $base.Count){$i+1}else{@(1,2,3,5,6,7,8,9,0)[$i-$base.Count]}
    $name=('{0}    /    KEY {1}    {2}' -f $map,$key,$labels[$i])
    $filters+="drawtext=$($font):text='$name':fontsize=28:fontcolor=0xBCE0EB:x=w-tw-30:y=(72-th)/2:enable='between(n,$($i*$hold),$(($i+1)*$hold-1))'"
}
$reviews=New-Item -ItemType Directory -Force -Path "$root\Saved\Reviews"
$prefix=if($RelayOnly){'ModArena-RelayWear'}else{'ModArena-Wear'}
$out=Join-Path $reviews "$prefix-$(Get-Date -Format yyyyMMdd-HHmmss).mp4"
& $ffmpeg -n -hide_banner -loglevel error -framerate 30 -start_number $startFrame -i "$dir\Frame%04d.png" -vf ($filters -join ',') -an -c:v libopenh264 -b:v 3400k -pix_fmt yuv420p -movflags +faststart $out
if($LASTEXITCODE){throw 'Wear encoding failed. Retry with -EncodeOnly.'}
$stream=(& $probe -v error -select_streams v:0 -count_frames -show_entries stream=codec_name,width,height,pix_fmt,nb_read_frames,duration,r_frame_rate -of json $out|ConvertFrom-Json).streams[0]
if($LASTEXITCODE -or $stream.codec_name -ne 'h264' -or $stream.width -ne 1280 -or $stream.height -ne 792 -or
   $stream.pix_fmt -ne 'yuv420p' -or $stream.r_frame_rate -ne '30/1' -or $stream.nb_read_frames -ne $expected -or
   [Math]::Abs([double]$stream.duration-($expected/30)) -gt .02){throw "Invalid preview $out"}
Write-Output $out
