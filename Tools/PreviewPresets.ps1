#requires -Version 7.4
# Compare the two display presets using the benchmark camera on an existing Windows build.
[CmdletBinding(DefaultParameterSetName='Capture')]
param(
    [Parameter(Mandatory,ParameterSetName='Capture')][string]$PackageRoot,
    [Parameter(Mandatory,ParameterSetName='Encode')][string]$EncodeOnly,
    [string]$FFmpeg='ffmpeg.exe'
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if(!(Get-Command $FFmpeg -ErrorAction SilentlyContinue)){$FFmpeg='C:\Program Files\Virtual Desktop Streamer\ffmpeg.exe'}
$ff=(Get-Command $FFmpeg -ErrorAction Stop).Source
$probe=Join-Path (Split-Path -Parent $ff) 'ffprobe.exe'
if(!(Test-Path -LiteralPath $probe)){throw "Missing $probe"}
$reviews=Join-Path $root 'Saved\Reviews'
$maps='PumpHouse','Spillway'
$presets='Quality','Competitive'
if(!$EncodeOnly){
    $exe=Get-Item -LiteralPath "$PackageRoot\Archive\Windows\ModArena\Binaries\Win64\ModArena.exe"
    $out=(New-Item -ItemType Directory -Path "$root\Saved\PresetMotion\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    Get-FileHash -LiteralPath $exe.FullName | ConvertTo-Json | Set-Content -LiteralPath "$out\Build.json"
    Write-Output "Capturing to $out"
    foreach($map in $maps){
        foreach($preset in $presets){
            $tag="$map-$preset"
            $log="$out\$tag.log"
            $start=[Diagnostics.ProcessStartInfo]::new()
            $start.FileName=$exe.FullName
            $start.WorkingDirectory=$root
            $start.UseShellExecute=$false
            $start.WindowStyle='Hidden'
            $start.CreateNoWindow=$true
            $start.RedirectStandardOutput=$true
            $start.Environment['TMP']=$start.Environment['TEMP']="$root\Intermediate"
            $options=@("/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Profile=Foundry?Arena=$map",
                '-game','-Survey','-PanStudy','-ArenaBenchmark','-MeasureRaster','-DumpMovie',
                '-UseFixedTimeStep','-FPS=30','-RenderOffscreen','-windowed','-ResX=1440','-ResY=810',
                '-NoVSync','-NoSplash','-NoLiveCoding','-NoSteam','-unattended','-nop4','-nosound',
                "-UserDir=$out\$tag","-AbsLog=$log",
                '-ExecCmds=r.DynamicRes.OperationMode 0,r.ScreenPercentage 100,r.AntiAliasingMethod 4,ModArena.Benchmark')
            if($preset -eq 'Competitive'){$options+='-CompetitiveProfile'}
            foreach($arg in $options){$start.ArgumentList.Add($arg)}
            $proc=[Diagnostics.Process]::Start($start)
            try {
                $proc.BeginOutputReadLine()
                if(!$proc.WaitForExit(180000)){
                    if(!$proc.HasExited){$proc.Kill()}
                    throw "Timeout in $log"
                }
                if($proc.ExitCode){throw "Capture failed. See $log"}
            }finally{$proc.Dispose()}
            $images=@(Get-ChildItem -LiteralPath "$out\$tag\Saved" -File -Recurse -Filter 'MovieFrame*.png')
            if($images.Count -lt 175){throw "Expected a complete sequence, found $($images.Count) PNG files for $tag. See $log"}
            Write-Output "$tag captured $($images.Count) frames"
        }
    }
}else{
    $out=(Resolve-Path -LiteralPath $EncodeOnly).Path
}

# Warm up for 1.5 simulated seconds and keep the whole 4.35-second traversal.
# Compare traces before encoding. Movie capture includes an extra startup frame.
$length=132
$inputArgs=@()
$checks=@()
foreach($map in $maps){
    $reference=$null
    $imageCount=0
    foreach($preset in $presets){
        $tag="$map-$preset"
        $saved="$out\$tag\Saved"
        $log="$out\$tag.log"
        $expected=if($preset -eq 'Competitive'){'competitive=1 seed=7919 gi=32 reflections=2 shadows=2'}else{'competitive=0 seed=7919 gi=16 reflections=1 shadows=5'}
        foreach($marker in @("MAPCHECK $map total=\d+ failed=0","BENCH $expected screen=100","RASTER pan complete",
            "RASTER aa=4 dynamic=0","RASTER scene=1440x810 hud=1440x810 sceneFrames=\d+ hudFrames=\d+ changes=0")){
            if(!(Select-String -LiteralPath $log -Pattern $marker -Quiet)){throw "Missing $marker in $log"}
        }
        if(Select-String -LiteralPath $log -Pattern 'Fatal error|Ensure condition failed|MAPFALLBACK|Failed to compile Material|missing usage flag|texture streaming pool over budget' -Quiet){
            throw "Rendering failure in $log"
        }
        $trace=@(Import-Csv -LiteralPath "$saved\ArenaBenchmark.csv")
        $frames=Join-Path $saved 'Screenshots\Windows'
        $images=@(Get-ChildItem -LiteralPath $frames -Filter 'MovieFrame*.png' -File | Sort-Object Name)
        if($trace.Count -ne 191 -or $images.Count -ne ($trace.Count+1)){throw "Unexpected frame counts in $tag. $($trace.Count) poses and $($images.Count) frames"}
        for($i=0;$i -lt $images.Count;$i++){
            if($images[$i].Name -ne ('MovieFrame{0:D5}.png' -f $i) -or $images[$i].Length -lt 1000){throw "Incomplete sequence $tag at $i"}
        }
        $poses=@($trace | ForEach-Object {($_.x,$_.y,$_.z,$_.pitch,$_.yaw) -join ','})
        if(($poses|Sort-Object -Unique).Count -lt 130){throw "Camera did not traverse $map"}
        if(!$reference){
            $reference=$poses
            $imageCount=$images.Count
        }else{
            for($i=0;$i -lt $poses.Count;$i++){
                if($poses[$i] -cne $reference[$i]){throw "Unmatched $map camera at sample $i"}
            }
            if($imageCount -ne $images.Count){throw "Unmatched $map sequences"}
        }
        $samples=@($trace|Where-Object {[long]$_.pool_bytes -gt 0})
        if(!$samples.Count -or ($samples|Where-Object {[long]$_.required_bytes -gt [long]$_.pool_bytes})){
            throw "Check texture streaming for $tag"
        }
        $peak=($samples|Measure-Object -Property required_bytes -Maximum).Maximum
        $checks+=[pscustomobject]@{Arena=$map;Preset=$preset;Samples=$poses.Count;Frames=$images.Count;
            First=$poses[44];Last=$poses[175];PeakRequiredMiB=[math]::Round($peak/1MB,1);
            PoolMiB=[math]::Round(([long]$samples[0].pool_bytes)/1MB,1)}
        $inputArgs+=@('-framerate','30','-start_number','45','-i',"$frames\MovieFrame%05d.png")
    }
}
$checks|Export-Csv -LiteralPath "$out\Review.csv"

New-Item -ItemType Directory -Path $reviews -Force | Out-Null
$path=Join-Path $out ("ModArena-Presets-"+(Get-Date -Format 'yyyyMMdd-HHmmss')+'.mp4')
$graph=@()
$font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
for($i=0;$i -lt 4;$i++){
    $label=if($i%2){'COMPETITIVE'}else{'QUALITY'}
    $room=if($i -lt 2){'PUMP HOUSE'}else{'SPILLWAY'}
    $caption=if($i%2){'MODARENA   /   1x SPEED'}else{$room}
    $graph+="[$i" + ":v]trim=end_frame=$length,setpts=PTS-STARTPTS,scale=960:540:flags=lanczos,setsar=1,"+
        "pad=960:600:0:60:color=0x0C131B,drawbox=x=24:y=14:w=6:h=32:color=0x54E2CB:t=fill,"+
        "drawtext=$($font):text='$label':fontsize=30:fontcolor=white:x=44:y=(60-th)/2,"+
        "drawtext=$($font):text='$caption':fontsize=24:fontcolor=0xA7C7D9:x=w-tw-24:y=(60-th)/2[v$i]"
}
$graph+='[v0][v1]vstack=inputs=2:shortest=1[inside]'
$graph+='[v2][v3]vstack=inputs=2:shortest=1[outside]'
$graph+='[inside][outside]concat=n=2:v=1:a=0,format=yuv420p[video]'
$encoders=(& $ff -hide_banner -encoders 2>&1|Out-String)
if($encoders -match 'libx264 '){$codec=@('-c:v','libx264','-preset','fast','-b:v','3600k','-maxrate','4000k','-bufsize','4000k')}
elseif($encoders -match 'libopenh264 '){$codec=@('-c:v','libopenh264','-b:v','3600k')}
elseif($encoders -match 'h264_nvenc '){$codec=@('-c:v','h264_nvenc','-preset','p5','-rc','vbr','-b:v','3600k','-maxrate','3900k','-bufsize','3900k')}
else {throw 'Expected FFmpeg with libx264, libopenh264 or h264_nvenc.'}
& $ff -n -hide_banner -loglevel error @inputArgs -filter_complex ($graph -join ';') -map '[video]' -an -r 30 -fps_mode cfr @codec -movflags +faststart $path
if($LASTEXITCODE){throw "Encode failed. Retry with -EncodeOnly '$out'"}
$info=(& $probe -v error -count_frames -select_streams v:0 -show_entries stream=width,height,nb_read_frames,codec_name,duration,pix_fmt,r_frame_rate -of json $path | ConvertFrom-Json).streams[0]
$bytes=(Get-Item -LiteralPath $path).Length
if($LASTEXITCODE -or $info.nb_read_frames -ne 2*$length -or $info.width -ne 960 -or $info.height -ne 1200 -or
    $info.r_frame_rate -ne '30/1' -or $info.codec_name -ne 'h264' -or $info.pix_fmt -ne 'yuv420p' -or [math]::Abs([double]$info.duration-8.8) -gt .01 -or $bytes -gt 5MB){
    throw "MP4 validation failed. Check $path"
}
# Ignore the static headings when checking that both moving views survived encoding.
foreach($offset in 60,660){
    $scan=& $ff -nostdin -hide_banner -i $path -vf "crop=960:540:0:$offset,blackdetect=d=0.2,freezedetect=n=-60dB:d=0.3" -an -f null - 2>&1
    if($LASTEXITCODE -or ($scan|Select-String 'freeze_start|black_start' -Quiet)){
        throw "Expected continuous motion in the panel at y=$offset. Check $path"
    }
}
$published=Join-Path $reviews (Split-Path $path -Leaf)
[IO.File]::Copy($path,$published,$false)
"Verified 8.8 s MP4 ($([math]::Round($bytes/1MB,2)) MiB) $published"
