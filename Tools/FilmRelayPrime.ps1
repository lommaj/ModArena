#requires -Version 7.4
# Single editor-only D3D exercise. The output stays in the private take
# directory until visual review. Retry a failed encode with -EncodeOnly <take>.
[CmdletBinding()]
param(
    [string]$Root=(Split-Path -Parent $PSScriptRoot),
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [Parameter(Mandatory)][string]$Stage,
    [string]$EncodeOnly,
    [string]$FFmpeg='C:\Program Files\Virtual Desktop Streamer\ffmpeg.exe',
    [ValidatePattern('^[A-Za-z0-9-]+$')][string]$Tag='158',
    [switch]$Split,
    [switch]$KeepFrames
)
$ErrorActionPreference='Stop'
$module=Join-Path $Root 'Binaries\Win64\UnrealEditor-ModArena.dll'
$export=Join-Path $Root 'Tools\ExportPhonePreview.ps1'
$probe=Join-Path (Split-Path $FFmpeg -Parent) 'ffprobe.exe'
foreach($f in $FFmpeg,$probe,$export){
    if(!(Test-Path -LiteralPath $f -PathType Leaf)){throw "Missing $f"}
}
if($EncodeOnly){
    $dir=(Get-Item -LiteralPath $EncodeOnly).FullName
    if((Split-Path $dir -Leaf) -notmatch '^Prime-\d+$'){throw 'Choose the existing Prime take directory.'}
}else{
    $id="$(Get-Date -Format yyyyMMddHHmmssfff)$PID"
    $dir=(New-Item -ItemType Directory -Path (Join-Path $Stage "Prime-$id")).FullName
    $hash=(Get-FileHash -LiteralPath $module).Hash
    $hash|Set-Content -LiteralPath "$dir\module.sha256"
    Write-Host "Prime take $dir"
    $log="$dir\Game.log"
    $exe=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$Root
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.WindowStyle='Hidden'
    $start.RedirectStandardOutput=$true
    $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
    $url='/Engine/Maps/Entry?game=/Script/ModArena.RelayMode?Arena=Sunlock?Mode=CTF?Profile=Foundry?Target=2?TimeLimit=600?Front=Match'
    foreach($a in @("$Root\ModArena.uproject",$url,'-game','-d3d12','-RenderOffscreen','-windowed','-ForceRes',
        '-ResX=1280','-ResY=720','-NoSplash','-NoLiveCoding','-nosound','-unattended','-nop4','-NoMessaging',
        '-DisablePlugins=ModelContextProtocol','-NoTrace','-NoTraceServer','-NoSteam',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-MULTIHOME=127.0.0.1','-UseFixedTimeStep','-FPS=60','-NoTeamBots','-RelayFilm','-RelayFilmUserDir',
        '-RelayPass=Prime',"-RelayTake=$id","-UserDir=$dir","-AbsLog=$log")){
        $start.ArgumentList.Add($a)
    }
    if($Split){$start.ArgumentList.Add('-RelayPrimeSplit')}
    $proc=[Diagnostics.Process]::Start($start)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit(300000)){throw "Timeout. See $log"}
        if($proc.ExitCode){throw "Editor failed. See $log"}
    }finally{
        if(!$proc.HasExited){$proc.Kill($true);[void]$proc.WaitForExit(10000)}
        $proc.Dispose()
    }
    if((Get-FileHash -LiteralPath $module).Hash -cne $hash){throw 'Editor module changed during take'}
}
$count=if($Split){312}else{288}
$expected=if($Split){'G Pyro Napalm Warden MIRV split=4 Weaver reduced observer 312'}else{'G Courier Conc Engineer EMP Mender reduced observer 288'}
$marker=@(Get-ChildItem -LiteralPath $dir -Recurse -File -Filter 'Prime.txt')
if($marker.Count -ne 1 -or (Get-Content -LiteralPath $marker[0].FullName -Raw) -cne $expected){
    throw "Incomplete Prime proof. See $dir\Game.log"
}
$folder=$marker[0].Directory.FullName
$frames=@(Get-ChildItem -LiteralPath $folder -Filter 'Frame????.png' -File|Sort-Object Name)
if($frames.Count -ne $count){throw "Expected $count frames. See $folder"}
for($i=0;$i -lt $frames.Count;++$i){
    if($frames[$i].Name -cne ('Frame{0:D4}.png' -f $i) -or $frames[$i].Length -lt 10000){throw "Invalid capture $i"}
}
$stamp=Get-Date -Format yyyyMMddHHmmssfff
$label=if($Split){'RelaySplit'}else{'RelayPrime'}
$full=Join-Path $dir "ModArena-$label-$Tag-$stamp.mp4"
$phone=Join-Path $dir "Phone\ModArena-$label-$Tag-$stamp-Phone.mp4"
Write-Host "Private review. Retry encode with -EncodeOnly '$dir'$(if($Split){' -Split'})"
& $FFmpeg -n -nostdin -hide_banner -loglevel error -xerror -framerate 30 -start_number 0 -i "$folder\Frame%04d.png" -frames:v $count -an -c:v libopenh264 -b:v 9000k -pix_fmt yuv420p -movflags +faststart $full
if($LASTEXITCODE){throw 'Master encoding failed'}
& $export -Source $full -FFmpeg $FFmpeg -KeepResolution | Out-Host
if((Get-Item -LiteralPath $phone).Length -ge 3000000){
    # Reuse the verified master, retaining the failed copy until success.
    $large=$phone
    & $export -Source $full -FFmpeg $FFmpeg -Directory "$dir\Compact" | Out-Host
    $phone=Join-Path "$dir\Compact" (Split-Path $phone -Leaf)
}
$stream=(& $probe -v error -count_frames -select_streams v:0 -show_entries 'stream=codec_name,pix_fmt,width,height,duration,r_frame_rate,nb_read_frames' -of json $phone | ConvertFrom-Json).streams[0]
if($LASTEXITCODE -or $stream.codec_name -ne 'h264' -or $stream.pix_fmt -ne 'yuv420p' -or
   $stream.r_frame_rate -ne '30/1' -or $stream.nb_read_frames -ne $count -or
   [Math]::Abs([double]$stream.duration-($count/30.0)) -gt .02 -or (Get-Item -LiteralPath $phone).Length -ge 3000000 -or
   $stream.width -lt 852 -or $stream.height -lt 478 -or [Math]::Abs(($stream.width/$stream.height)-16/9) -gt .01){
    throw "Unexpected phone format $phone"
}
$stream|ConvertTo-Json|Set-Content -LiteralPath "$dir\Phone.json"
(Get-FileHash -LiteralPath $phone).Hash|Set-Content -LiteralPath "$dir\Phone.sha256"
if(!$KeepFrames){
    foreach($frame in $frames){Remove-Item -LiteralPath $frame.FullName}
    Remove-Item -LiteralPath $full
    if($large){Remove-Item -LiteralPath $large}
}
Write-Output $phone