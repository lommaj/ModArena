#requires -Version 7.4
[CmdletBinding()]
param(
    [ValidateSet('FREEZE','INSTAFREEZE')][string]$Mode='FREEZE',
    [switch]$EncodeOnly,
    [string]$MediaTools="$env:ProgramFiles\Virtual Desktop Streamer",
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9"
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$Mode=$Mode.ToUpperInvariant()
$film="$root\Saved\IceFilm"
$ending=' resumed=1 shatter=thaw relocated=1 landing=1'
$ffmpeg="$MediaTools\ffmpeg.exe"
$probe="$MediaTools\ffprobe.exe"
foreach($path in $ffmpeg,$probe){
    if(!(Test-Path -LiteralPath $path -PathType Leaf)){throw "Missing $path"}
}

function Invoke-IceProcess([string]$Exe,[string[]]$Options,[string]$Failure,[int]$Seconds=90){
    $launch=[Diagnostics.ProcessStartInfo]::new($Exe)
    $launch.WorkingDirectory=$root
    $launch.UseShellExecute=$false
    $launch.WindowStyle='Hidden'
    $launch.CreateNoWindow=$true
    $launch.RedirectStandardOutput=$true
    $launch.RedirectStandardError=$true
    foreach($option in $Options){$launch.ArgumentList.Add($option)}
    $proc=[Diagnostics.Process]::Start($launch)
    try{
        $stdout=$proc.StandardOutput.ReadToEndAsync()
        $stderr=$proc.StandardError.ReadToEndAsync()
        if(!$proc.WaitForExit(1000*$Seconds)){throw "Timed out after $Seconds s. $Failure"}
        if($proc.ExitCode){throw "$Failure Exit $($proc.ExitCode). $($stderr.GetAwaiter().GetResult())"}
        $stdout.GetAwaiter().GetResult()
    }finally{
        if(!$proc.HasExited){$proc.Kill($true)}
        $proc.Dispose()
    }
}

if($EncodeOnly){
    $dir=Get-ChildItem -LiteralPath $film -Directory | Where-Object {
        $_.Name -match '^[0-9]+$' -and (Test-Path -LiteralPath "$($_.FullName)\Complete.txt") -and
        (Get-Content -LiteralPath "$($_.FullName)\Complete.txt" -Raw).StartsWith("$Mode ") -and
        (Get-Content -LiteralPath "$($_.FullName)\Complete.txt" -Raw).EndsWith($ending)
    } | Sort-Object Name -Descending | Select-Object -First 1 -ExpandProperty FullName
    if(!$dir){throw 'No completed Foundry capture to encode'}
}else{
    $take="$(Get-Date -Format yyyyMMddHHmmssfff)$PID"
    $dir=(New-Item -ItemType Directory -Path "$film\$take").FullName
    $log="$dir\Game.log"
    $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=Foundry?Mode=${Mode}?Front=Match"
    $opts=@("$root\ModArena.uproject",$url,'-game','-RenderOffscreen','-d3d12','-windowed','-ForceRes',
        '-ResX=1280','-ResY=720','-NoSplash','-NoLiveCoding','-nosound','-unattended','-nop4','-NoSteam',
        '-NoMessaging','-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-UseFixedTimeStep','-FPS=60','-NoTeamBots','-IceFilm',"-IceTake=$take",
        '-SECONDS=90',"-UserDir=$dir\User","-AbsLog=$log")
    $null=Invoke-IceProcess "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $opts "Capture failed. See $log" 300
}
$marker="$dir\Complete.txt"
if(!(Test-Path -LiteralPath $marker) -or
   (Get-Content -LiteralPath $marker -Raw) -cnotmatch "^$Mode Foundry frames=270 panels=9 thaw=(\d+) peak=(\d+)$ending\z" -or
   [int]$Matches[1] -lt 299 -or [int]$Matches[1] -ge 420 -or [int]$Matches[2] -lt 95){
    throw "Missing ice or incomplete rescue. See $dir\Game.log"
}
$delay=[int][Math]::Round(1000.0*[int]$Matches[1]/60.0)
$frames=@(Get-ChildItem -LiteralPath $dir -File -Filter 'Frame????.png' | Sort-Object Name)
if($frames.Count -ne 270){throw "Expected 270 game frames in $dir"}
foreach($i in 0..269){
    if($frames[$i].Name -cne ('Frame{0:D4}.png' -f $i) -or $frames[$i].Length -lt 10000){
        throw "Invalid capture at frame $i in $dir"
    }
}
$reviews=New-Item -ItemType Directory -Force -Path "$root\Saved\Reviews"
$out=Join-Path $reviews "ModArena-IceBreak-$Mode-$(Get-Date -Format yyyyMMdd-HHmmss).mp4"
$opts=@('-n','-hide_banner','-loglevel','error','-framerate','30','-start_number','0','-i',"$dir\Frame%04d.png")
# Match the exported game sample to the first frame after the thaw.
$opts+=@('-i',"$dir\Break.wav",'-af',"adelay=$delay`:all=1,apad=whole_dur=9",'-c:a','aac','-b:a','96k')
$opts+=@('-c:v','libopenh264','-b:v','3200k','-pix_fmt','yuv420p','-movflags','+faststart',$out)
$null=Invoke-IceProcess $ffmpeg $opts 'Ice encoding failed. Retry with -EncodeOnly.'
$opts=@('-v','error','-select_streams','v:0','-count_frames','-show_entries',
    'stream=codec_name,width,height,pix_fmt,nb_read_frames,duration,r_frame_rate','-of','json',$out)
$stream=(Invoke-IceProcess $probe $opts 'Cannot verify preview' | ConvertFrom-Json).streams[0]
if($stream.codec_name -ne 'h264' -or $stream.width -ne 1280 -or $stream.height -ne 720 -or
   $stream.pix_fmt -ne 'yuv420p' -or $stream.r_frame_rate -ne '30/1' -or $stream.nb_read_frames -ne 270 -or
   [Math]::Abs([double]$stream.duration-9) -gt .02){throw "Invalid preview $out"}
$sound=(Invoke-IceProcess $probe @('-v','error','-select_streams','a:0','-show_entries','stream=codec_name,duration','-of','json',$out) 'Cannot verify pop' |ConvertFrom-Json).streams[0]
if($sound.codec_name -ne 'aac' -or [Math]::Abs([double]$sound.duration-9) -gt .1){throw "Missing break sound in $out"}
Write-Output $out
