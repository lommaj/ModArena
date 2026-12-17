#requires -Version 7.4
[CmdletBinding()]
param([switch]$EncodeOnly,[switch]$Circuit,[string]$MediaTools="$env:ProgramFiles\Virtual Desktop Streamer",
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$hash=(Get-FileHash $module).Hash
$film=if($Circuit){'Circuit'}else{'Actions'}
$base=if($Circuit){"$root\Saved\CircuitFilm"}else{"$root\Saved\ActionFilm"}
if(!$EncodeOnly){
    $dir=(New-Item -ItemType Directory -Force -Path "$base\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    $log="$dir\Game.log"
    $url='/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?Practice=1?Front=Match'
    if($Circuit){$url=$url.Replace('ModArena.ArenaMode','ModArena.CircuitMode')}
    $s=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
    $s.WorkingDirectory=$root
    $s.UseShellExecute=$false
    $s.WindowStyle='Hidden'
    $s.CreateNoWindow=$true
    $s.RedirectStandardOutput=$true
    $s.Environment['TMP']=$s.Environment['TEMP']="$root\Intermediate"
    foreach($arg in @("$root\ModArena.uproject",$url,'-game','-RenderOffscreen','-windowed','-ResX=1280','-ResY=720',
        '-DeterministicAudio','-EnableSound','-NoSplash','-NoLiveCoding','-unattended','-nop4','-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-MULTIHOME=127.0.0.1','-NoMessaging','-NoSteam','-UseFixedTimeStep','-FPS=30','-FixedSeed',
        '-LobbyProof','-LoadoutProof','-ActionFilm','-ArenaStats',"-UserDir=$dir","-AbsLog=$log")){
        $s.ArgumentList.Add($arg)
    }
    $p=[Diagnostics.Process]::Start($s)
    try{
        $p.BeginOutputReadLine()
        if(!$p.WaitForExit(270000)){$p.Kill($true);throw "Film timed out. See $log"}
        if($p.ExitCode){throw "Capture failed. See $log"}
    }finally{$p.Dispose()}
    if((Get-FileHash $module).Hash -cne $hash){throw 'Edited module during film'}
    Set-Content "$dir\module.sha256" $hash
}else{
    $dir=(Get-ChildItem -LiteralPath $base -Directory|Sort-Object Name -Descending|Select-Object -First 1).FullName
    if((Get-Content "$dir\module.sha256") -cne $hash){throw 'Different build. Capture again.'}
}
$src="$dir\Saved"
$audio="$src\Actions.wav"
$items=@(Get-ChildItem -LiteralPath $src -Filter 'Action????.png' -File)
if($items.Count -ne 297 -or ($items|Where-Object Length -lt 30000) -or !(Test-Path -LiteralPath $audio)){
    throw "Missing frames or game mix. See $dir\Game.log"
}
$events=Get-ChildItem -LiteralPath $src -Filter '*.jsonl' -Recurse | Get-Content | ConvertFrom-Json
$uses=($events|Where-Object event -eq gear.use).value -join ','
$expected=if($Circuit){'0,1,2,3,4,5,6,7,8'}else{'0,0,1,2,2,2,3,4,5,6,6,6,6,7,8'}
if($uses -ne $expected){throw "Unexpected item order $uses. See $dir\Game.log"}
$font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
$names='PULSE','TIDE','NOVA','FLUX','COMET','VORTEX','ARC','PRISM','ECLIPSE'
$color='52F3C9','41C6FF','FFB22B','B3F846','FF5078','AE82FF','48F1FF','DAC6FF','FFDC63'
$title='SOUND CHECK'
if($Circuit){
    $title='CIRCUIT   /   MOD'
    $names='DUET','LOOP','VAULT','CHORUS','NEEDLE','NEXUS','BLOOM','WISP','CROWN'
    $color='47F4D5','FF698B','FFCB41','FF9140','CB88FF','47DEFF','9EF538','A8C8FF','FFAC36'
}
$filters=@('scale=1120:630','pad=1120:700:0:70:color=0x0C141F',
    "drawtext=$($font):text='MODARENA':fontsize=29:fontcolor=white:x=28:y=(70-th)/2",
    "drawtext=$($font):text='$title':fontsize=20:fontcolor=0x94AEC2:x=214:y=(70-th)/2")
foreach($i in 0..8){
    $when="enable='between(n,$($i*33),$($i*33+32))'"
    $x=438+$i*32
    $filters+="drawbox=x=$($x):y=31:w=26:h=8:color=0x324457:t=fill"
    $filters+="drawbox=x=$($x):y=31:w=26:h=8:color=0x$($color[$i]):t=fill:$when"
    $filters+="drawtext=$($font):text='0$($i+1)    $($names[$i])':fontsize=28:fontcolor=0x$($color[$i]):x=w-tw-28:y=(70-th)/2:$when"
}
$review=(New-Item -ItemType Directory -Force -Path "$root\Saved\Reviews").FullName
$out="$review\ModArena-$film-$(Get-Date -Format yyyyMMdd-HHmmss).mp4"
$ff="$MediaTools\ffmpeg.exe"
& $ff -n -hide_banner -loglevel error -framerate 30 -start_number 1 -i "$src\Action%04d.png" -i $audio -t 9.9 -vf ($filters -join ',') -af 'volume=6dB,apad' -c:a aac -b:a 128k -c:v libopenh264 -b:v 2900k -pix_fmt yuv420p -movflags +faststart $out
if($LASTEXITCODE){throw 'Encoding failed. Retry with -EncodeOnly.'}
$info=(& "$MediaTools\ffprobe.exe" -v error -count_frames -show_entries stream=width,height,nb_read_frames,codec_name,channels,sample_rate,duration -of json $out|ConvertFrom-Json).streams
if($LASTEXITCODE -or $info[0].codec_name -ne 'h264' -or $info[0].nb_read_frames -ne 297 -or $info[0].width -ne 1120 -or
   $info[0].height -ne 700 -or $info[1].codec_name -ne 'aac' -or $info[1].channels -ne 2 -or $info[1].sample_rate -ne 48000 -or
   [Math]::Abs([double]$info[1].duration-9.9) -gt .05 -or (Get-Item $out).Length -gt 5MB){throw "Invalid preview $out"}
$scan=& $ff -nostdin -hide_banner -i $out -vf 'crop=1120:630:0:70,blackdetect=d=0.2' -af volumedetect -f null - 2>&1
if($LASTEXITCODE -or ($scan|Select-String 'black_start' -Quiet) -or !(($scan|Out-String) -match 'max_volume:\s+(-?[\d.]+) dB') -or
   [double]$Matches[1] -lt -35 -or [double]$Matches[1] -ge 0){throw "Black frames, silent or clipped soundtrack in $out"}
Write-Output $out
