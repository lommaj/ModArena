#requires -Version 7.4
# Presentation comparison. The local practice fixture uses a matched path and
# cosmetic fire cues. Gameplay cover and shot tests run separately.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$MediaTools="$env:ProgramFiles\Virtual Desktop Streamer",
    [string]$WorkRoot='C:\MA-Work\Playtests158',
    [switch]$RailsOnly,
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
        '-game','-RenderOffscreen','-windowed','-ForceRes','-ResX=960','-ResY=540','-NoLiveCoding','-NoSplash','-nosound','-unattended','-nop4','-NoSteam',
        '-NoMessaging','-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol','-UseFixedTimeStep','-FPS=30',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        "-PerspectiveFilm=$dir",'-ExecCmds=Automation RunTests ModArena.Gear.PerspectiveFilm','-TestExit=Automation Test Queue Empty',
        "-UserDir=$dir","-AbsLog=$log")){$launch.ArgumentList.Add($arg)}
    if($RailsOnly){$launch.ArgumentList.Add('-PerspectiveRailsOnly')}
    $proc=[Diagnostics.Process]::Start($launch)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit(360000)){ $proc.Kill($true);throw "Perspective timed out. See $log" }
        $code=$proc.ExitCode
    }finally{ $proc.Dispose() }
    if($code){throw "Capture failed. See $log"}
}
$log="$dir\Perspective.log"
$text=Get-Content -LiteralPath $log -Raw
if([regex]::Matches($text,'Result=\{Success\}.*Path=\{ModArena\.Gear\.PerspectiveFilm\}').Count -ne 1 -or
   $text -match 'LogTemp: Error:|Fatal error|Ensure condition failed|COLLECTOR procedural fallback|MAPFALLBACK|Result=\{Fail'){
    throw "Incomplete rendered perspective test. See $log"
}
$railCapture=$text -cmatch 'LogInit: Command Line: .* -PerspectiveRailsOnly\b'
if((!$EncodeOnly -or $PSBoundParameters.ContainsKey('RailsOnly')) -and [bool]$RailsOnly -ne $railCapture){
    throw "Wrong -RailsOnly selection in $log"
}
$names=@('Instagib   /   Lance','InstaFreeze   /   Glacier')
if(!$railCapture){$names=@('Modern Strike   /   Wave','Unreal Shooter   /   Vault','Arena   /   Vortex')+$names}
$half=90*$names.Count
$samples=[regex]::Matches($text,'PERSPECTIVE cut=(\d+) frame=(\d+) item=([A-Z]+) legacy=([01])\b')
if($samples.Count -ne 4*$names.Count){throw "Incomplete comparison measurements in $log"}
for($i=0;$i -lt $samples.Count;$i++){
    $cut=$i -shr 1
    $g=$samples[$i].Groups
    $label=($names[$cut%$names.Count] -split ' +')[-1].ToUpperInvariant()
    if([int]$g[1].Value -ne $cut -or [int]$g[2].Value -ne 56*($i%2) -or $g[3].Value -cne $label -or
       [int]$g[4].Value -ne [int]($cut -lt $names.Count)){throw "Incorrect comparison for $label at cut $cut in $log"}
}
$files=@(Get-ChildItem -LiteralPath $dir -File -Filter 'Rig*.png' | Sort-Object Name)
if($files.Count -ne 2*$half){throw "Expected $(2*$half) frames in $dir"}
for($i=0;$i -lt $files.Count;$i++){
    if($files[$i].Name -cne ('Rig{0:D3}.png' -f $i) -or $files[$i].Length -lt 5000){throw "Missing or incomplete frame $i in $dir"}
}
$labels=@()
$font="fontfile='C\:/Windows/Fonts/arialbd.ttf':fontsize=25:box=1:boxcolor=black@0.66:boxborderw=9:y=22:x=24"
for($i=0;$i -lt $names.Count;$i++){
    $name=$names[$i]
    $labels+="drawtext=${font}:fontcolor=white:text='$name':enable='between(n,$($i*90),$($i*90+89))'"
}
$labels+="drawtext=$($font.Replace('x=24','x=w-tw-24')):fontcolor=white:text='Default framing'"
$labels+="drawtext=$($font.Replace('x=24','x=w-tw-24').Replace('y=22','y=562')):fontcolor=0x93f9cd:text='Current framing'"
foreach($Y in 270,810){
    $labels+="drawbox=x=476:y=$($Y-4):w=8:h=8:color=black@0.8:t=fill"
    $labels+="drawbox=x=478:y=$($Y-2):w=4:h=4:color=white:t=fill"
}
$filter="[0:v]trim=end_frame=$half,setpts=PTS-STARTPTS[a];[1:v]setpts=PTS-STARTPTS[b];[a][b]vstack=shortest=1,"+($labels -join ',')
$out="$dir\ModArena-Perspective.mp4"
& "$MediaTools\ffmpeg.exe" -hide_banner -loglevel error -y -framerate 30 -start_number 0 -i "$dir\Rig%03d.png" -framerate 30 -start_number $half -i "$dir\Rig%03d.png" -filter_complex $filter -r 30 -frames:v $half -c:v libopenh264 -b:v 5300k -pix_fmt yuv420p -movflags +faststart $out
if($LASTEXITCODE){throw "Encode failed. Retry with -EncodeOnly '$dir'."}
$info=(& "$MediaTools\ffprobe.exe" -v error -select_streams v:0 -show_entries stream=width,height,nb_frames,duration -of json $out|ConvertFrom-Json).streams[0]
if($LASTEXITCODE -or $info.width -ne 960 -or $info.height -ne 1080 -or $info.nb_frames -ne $half -or [math]::Abs($half/30-[double]$info.duration) -gt .04){throw "Invalid perspective preview $out"}
Write-Output $out
