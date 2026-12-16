#requires -Version 7.4
[CmdletBinding()]
param(
    [switch]$EncodeOnly,
    [ValidateSet('16x9','4x3','32x9')][string]$Aspect='16x9',
    [string]$MediaTools="$env:ProgramFiles\Virtual Desktop Streamer",
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9"
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$frames="$root\Saved\LoadoutFilm"
$width,$height,$outputWidth,$outputHeight=switch($Aspect){
    '16x9' {1440,810,1120,630}
    '4x3' {1440,1080,1120,840}
    '32x9' {2560,720,1152,324}
}
if(!$EncodeOnly){
    $dir=(New-Item -ItemType Directory -Force -Path "$frames\Run-$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    $log="$dir\Game.log"
    $url='/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?Practice=1?Front=Match'
    $start=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    foreach($arg in @("$root\ModArena.uproject",$url,'-game','-RenderOffscreen','-windowed',"-ResX=$width","-ResY=$height",'-NoMessaging',
        '-NoSplash','-NoLiveCoding','-nosound','-unattended','-nop4','-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-MULTIHOME=127.0.0.1','-UseFixedTimeStep','-FPS=60','-LobbyProof','-LoadoutProof','-LoadoutFilm',
        "-UserDir=$dir","-AbsLog=$log")){
        $start.ArgumentList.Add($arg)
    }
    $began=Get-Date
    $process=[Diagnostics.Process]::Start($start)
    try{
        $process.BeginOutputReadLine()
        if(!$process.WaitForExit(240000)){ $process.Kill($true); throw "Loadout capture timed out. See $log" }
        if($process.ExitCode){throw "Loadout capture failed. See $log"}
    }finally{$process.Dispose()}
}
$hashes=foreach($i in 1..9){
    $file=Join-Path $frames ('Frame{0:D2}.png' -f $i)
    $f=Get-Item -LiteralPath $file -ErrorAction SilentlyContinue
    if(!$f -or $f.Length -lt 10000 -or (!$EncodeOnly -and $f.LastWriteTime -lt $began)){
        throw "Missing valid loadout frame $i. See $frames"
    }
    $png=[IO.File]::OpenRead($file)
    try{
        $header=[byte[]]::new(24)
        $png.ReadExactly($header,0,24)
        $actualW=[Net.IPAddress]::NetworkToHostOrder([BitConverter]::ToInt32($header,16))
        $actualH=[Net.IPAddress]::NetworkToHostOrder([BitConverter]::ToInt32($header,20))
        if($actualW -ne $width -or $actualH -ne $height){throw "Expected ${width}x${height}, found ${actualW}x${actualH}"}
    }finally{$png.Dispose()}
    (Get-FileHash -LiteralPath $file).Hash
}
if(($hashes|Sort-Object -Unique).Count -ne 9){throw 'Repeated equipment capture'}
$reviews=New-Item -ItemType Directory -Force -Path "$root\Saved\Reviews"
$out=Join-Path $reviews "ModArena-Loadout-$Aspect-$(Get-Date -Format yyyyMMdd-HHmmss).mp4"
& "$MediaTools\ffmpeg.exe" -hide_banner -loglevel error -framerate 1 -start_number 1 -i "$frames\Frame%02d.png" -t 9 -vf "scale=${outputWidth}:${outputHeight},fps=24" -c:v libopenh264 -b:v 2600k -pix_fmt yuv420p -movflags +faststart $out
if($LASTEXITCODE){throw 'Loadout encoding failed. Retry using -EncodeOnly.'}
$stream=(& "$MediaTools\ffprobe.exe" -v error -select_streams v:0 -show_entries stream=codec_name,width,height,nb_frames,duration -of json $out|ConvertFrom-Json).streams[0]
if($LASTEXITCODE -or $stream.codec_name -ne 'h264' -or $stream.width -ne $outputWidth -or $stream.height -ne $outputHeight -or
   $stream.nb_frames -ne 216 -or [Math]::Abs([double]$stream.duration-9) -gt .05){throw "Invalid preview $out"}
Write-Output $out
