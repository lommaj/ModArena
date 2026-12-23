#requires -Version 7.4
# Presentation comparison. The local practice fixture uses a matched path and
# cosmetic fire cues. Gameplay cover and shot tests run separately.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$MediaTools="$env:ProgramFiles\Virtual Desktop Streamer",
    [string]$WorkRoot='D:\MA\Review150',
    [string]$EncodeOnly
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
if($EncodeOnly){
    $dir=(Get-Item -LiteralPath $EncodeOnly).FullName
}else{
    $dir=(New-Item -ItemType Directory -Force -Path "$WorkRoot\Perspective-$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    $log="$dir\Perspective.log"
    Write-Output "Perspective frames $dir"
    $launch=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
    $launch.WorkingDirectory=$root
    $launch.UseShellExecute=$false
    $launch.WindowStyle='Hidden'
    $launch.CreateNoWindow=$true
    $launch.RedirectStandardOutput=$true
    foreach($arg in @("$root\ModArena.uproject",'/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?Practice=1?Front=Match',
        '-game','-RenderOffscreen','-windowed','-ResX=960','-ResY=540','-NoLiveCoding','-NoSplash','-nosound','-unattended','-nop4','-NoSteam',
        '-NoMessaging','-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol','-UseFixedTimeStep','-FPS=30',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        "-PerspectiveFilm=$dir",'-ExecCmds=Automation RunTests ModArena.Gear.PerspectiveFilm','-TestExit=Automation Test Queue Empty',
        "-UserDir=$dir","-AbsLog=$log")){$launch.ArgumentList.Add($arg)}
    $proc=[Diagnostics.Process]::Start($launch)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit(360000)){ $proc.Kill($true);throw "Perspective timed out. See $log" }
        $code=$proc.ExitCode
    }finally{ $proc.Dispose() }
    if($code -or !(Select-String -Path $log -Pattern 'Result=\{Success\}.*ModArena\.Gear\.PerspectiveFilm' -Quiet)){
        throw "Capture failed. See $log"
    }
}
$files=@(Get-ChildItem -LiteralPath $dir -File -Filter 'Rig???.png')
if($files.Count -ne 540 -or ($files|Where-Object { $_.Length -lt 5000 -or $_.Name -cnotmatch '^Rig[0-9]{3}\.png$' })){
    throw "Incomplete 540-frame comparison in $dir"
}
$labels=@()
$font="fontfile='C\:/Windows/Fonts/arialbd.ttf':fontsize=25:box=1:boxcolor=black@0.66:boxborderw=9:y=22:x=24"
foreach($i in 0,1,2){
    $name=@('Modern Strike   /   Wave','Unreal Shooter   /   Vault','Arena   /   Vortex')[$i]
    $labels+="drawtext=${font}:fontcolor=white:text='$name':enable='between(n,$($i*90),$($i*90+89))'"
}
$labels+="drawtext=$($font.Replace('x=24','x=w-tw-24')):fontcolor=white:text='1.4.1   BEFORE'"
$labels+="drawtext=$($font.Replace('x=24','x=w-tw-24').Replace('y=22','y=562')):fontcolor=0x93f9cd:text='1.5.1   PLAYTEST 04'"
foreach($Y in 270,810){
    $labels+="drawbox=x=476:y=$($Y-4):w=8:h=8:color=black@0.8:t=fill"
    $labels+="drawbox=x=478:y=$($Y-2):w=4:h=4:color=white:t=fill"
}
$filter="[0:v]trim=end_frame=270,setpts=PTS-STARTPTS[a];[1:v]setpts=PTS-STARTPTS[b];[a][b]vstack=shortest=1,"+($labels -join ',')
$out="$dir\ModArena-Perspective.mp4"
& "$MediaTools\ffmpeg.exe" -hide_banner -loglevel error -y -framerate 30 -start_number 0 -i "$dir\Rig%03d.png" -framerate 30 -start_number 270 -i "$dir\Rig%03d.png" -filter_complex $filter -r 30 -frames:v 270 -c:v libopenh264 -b:v 5300k -pix_fmt yuv420p -movflags +faststart $out
if($LASTEXITCODE){throw "Encode failed. Retry with -EncodeOnly '$dir'."}
$info=(& "$MediaTools\ffprobe.exe" -v error -select_streams v:0 -show_entries stream=width,height,nb_frames,duration -of json $out|ConvertFrom-Json).streams[0]
if($LASTEXITCODE -or $info.width -ne 960 -or $info.height -ne 1080 -or $info.nb_frames -ne 270 -or [math]::Abs(9-[double]$info.duration) -gt .04){throw "Invalid perspective preview $out"}
Write-Output $out
