#requires -Version 7.4
[CmdletBinding()]
param(
    [switch]$EncodeOnly,
    [string]$MediaTools="$env:ProgramFiles\Virtual Desktop Streamer",
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9"
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$film="$root\Saved\RelayFilm"
$ffmpeg="$MediaTools\ffmpeg.exe"
$probe="$MediaTools\ffprobe.exe"
foreach($file in $ffmpeg,$probe,'C:\Windows\Fonts\segoeuib.ttf'){
    if(!(Test-Path -LiteralPath $file -PathType Leaf)){throw "Missing $file"}
}
$roles='Courier','Warden'
if($EncodeOnly){
    $dir=Get-ChildItem -LiteralPath $film -Directory |Where-Object {
        $_.Name -match '^[0-9]+$' -and (Test-Path "$($_.FullName)\Warden.txt") -and (Test-Path "$($_.FullName)\Courier.txt")
    }|Sort-Object Name -Descending|Select-Object -First 1 -ExpandProperty FullName
    if(!$dir){throw 'No completed Relay take for encoding.'}
}else{
    $take="$(Get-Date -Format yyyyMMddHHmmssfff)$PID"
    $dir=(New-Item -ItemType Directory -Path "$film\$take").FullName
    foreach($role in $roles){
        $log="$dir\$role.log"
        $start=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
        $start.WorkingDirectory=$root
        $start.UseShellExecute=$false
        $start.WindowStyle='Hidden'
        $start.CreateNoWindow=$true
        $start.RedirectStandardOutput=$true
        $url='/Engine/Maps/Entry?game=/Script/ModArena.RelayMode?Arena=Sunlock?Mode=CTF?Profile=Foundry?Target=2?Front=Match'
        foreach($arg in @("$root\ModArena.uproject",$url,'-game','-RenderOffscreen','-windowed','-ResX=1280','-ResY=720',
            '-NoSplash','-NoLiveCoding','-nosound','-unattended','-nop4','-NoMessaging','-DisablePlugins=ModelContextProtocol',
            '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
            '-MULTIHOME=127.0.0.1','-UseFixedTimeStep','-FPS=60','-NoTeamBots','-RelayFilm',
            "-RelayPass=$role","-RelayTake=$take","-UserDir=$dir\$role","-AbsLog=$log")){
            $start.ArgumentList.Add($arg)
        }
        $process=[Diagnostics.Process]::Start($start)
        try{
            $process.BeginOutputReadLine()
            if(!$process.WaitForExit(300000)){ $process.Kill($true); throw "$role capture timed out. See $log" }
            if($process.ExitCode -or !(Test-Path -LiteralPath "$dir\$role.txt")){throw "$role capture failed. See $log"}
        }finally{$process.Dispose()}
    }
}
foreach($role in $roles){
    if((Get-Content -LiteralPath "$dir\$role.txt" -Raw) -cne "$role Rook E ally cooldown 150"){
        throw "Incomplete Relay take for $role in $dir"
    }
}
$frames=@(Get-ChildItem -LiteralPath $dir -File -Filter 'Frame????.png'|Sort-Object Name)
if($frames.Count -ne 300){throw "Expected 300 game frames in $dir"}
foreach($i in 0..299){
    if($frames[$i].Name -cne ('Frame{0:D4}.png' -f $i) -or $frames[$i].Length -lt 10000){
        throw "Invalid capture at frame $i in $dir"
    }
}
# The header is outside the game frame. Never cover the actual HUD or cooldown.
$font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
$filters=@('pad=1280:792:0:72:color=0x09131E')
foreach($i in 0,1){
    $first=150*$i
    $color=@('0x52F0CA','0xFFC25F')[$i]
    $role=@('COURIER    /    SWIFT','WARDEN    /    BASTION')[$i]
    $ability=@('E    HASTE','E    BARRIER')[$i]
    $result=@('HASTE    /    BOTH RUNNERS','25 SHIELD    /    BOTH RUNNERS')[$i]
    $show="enable='between(n,$first,$($first+149))'"
    $filters+="drawbox=x=29:y=21:w=6:h=30:color=$($color):t=fill:$show"
    $filters+="drawtext=$($font):text='$role':fontsize=30:fontcolor=$($color):x=51:y=(72-th)/2:$show"
    $captions='RELAY    /    SUNLOCK',$ability,$result
    $cuts=0,60,85,150
    foreach($j in 0..2){
        $from=$first+$cuts[$j]
        $to=$first+$cuts[$j+1]-1
        $filters+="drawtext=$($font):text='$($captions[$j])':fontsize=28:fontcolor=white:x=w-tw-30:y=(72-th)/2:enable='between(n,$from,$to)'"
    }
}
$reviews=New-Item -ItemType Directory -Force -Path "$root\Saved\Reviews"
$out=Join-Path $reviews "ModArena-Relay-$(Get-Date -Format yyyyMMdd-HHmmss).mp4"
& $ffmpeg -n -hide_banner -loglevel error -framerate 30 -start_number 0 -i "$dir\Frame%04d.png" -vf ($filters -join ',') -an -c:v libopenh264 -b:v 3400k -pix_fmt yuv420p -movflags +faststart $out
if($LASTEXITCODE){throw 'Relay encoding failed. Retry with -EncodeOnly.'}
$stream=(& $probe -v error -select_streams v:0 -count_frames -show_entries stream=codec_name,width,height,pix_fmt,nb_read_frames,duration,r_frame_rate -of json $out|ConvertFrom-Json).streams[0]
if($LASTEXITCODE -or $stream.codec_name -ne 'h264' -or $stream.width -ne 1280 -or $stream.height -ne 792 -or
   $stream.pix_fmt -ne 'yuv420p' -or $stream.r_frame_rate -ne '30/1' -or $stream.nb_read_frames -ne 300 -or
   [Math]::Abs([double]$stream.duration-10) -gt .02){throw "Invalid preview $out"}
Write-Output $out
