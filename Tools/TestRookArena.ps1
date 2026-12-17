#requires -Version 7.4
# Run isolated lit practice worlds or recheck an existing log without launching UE.
[CmdletBinding()]
param(
    [ValidateNotNullOrEmpty()][ValidateSet('PumpHouse','Spillway')][string[]]$Maps=@('PumpHouse','Spillway'),
    [switch]$Shape,
    [switch]$Preview,
    [string]$MediaTools="$env:ProgramFiles\Virtual Desktop Streamer",
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(30,600)][int]$WallSeconds=180,
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+\z')][string]$ReviewRun
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$flags=@('-game','-RenderOffscreen','-d3d12','-windowed','-ForceRes','-ResX=1280','-ResY=720',
    '-NoLiveCoding','-NoSplash','-nosound','-unattended','-nop4','-NoSteam','-NoMessaging',
    '-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol','-FORCELOGFLUSH',
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    '-UseFixedTimeStep','-FPS=60','-RookArena')
if($Preview -and !$Shape){throw 'Use -Shape with -Preview.'}
if($Shape){$flags+='-RookShape'}
if($Preview){$flags+='-RookReel'}
if($ReviewRun){
    $folder=(Resolve-Path -LiteralPath "$root\Saved\RookArena\$ReviewRun").Path
}else{
    $folder=(New-Item -ItemType Directory -Path "$root\Saved\RookArena\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    (Get-FileHash -LiteralPath $module).Hash | Set-Content -LiteralPath "$folder\module.sha256"
}
Write-Host "Rook arena evidence $folder"
$sha=(Get-Content -LiteralPath "$folder\module.sha256" -Raw).Trim()
if($sha -cnotmatch '^[A-F0-9]{64}$'){throw 'Missing editor module fingerprint'}

function Invoke-RookArena([string]$Dir,[string]$Url){
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor module changed before test'}
    $null=New-Item -ItemType Directory -Path $Dir
    $launch=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
    $launch.WorkingDirectory=$root
    $launch.UseShellExecute=$false
    $launch.CreateNoWindow=$true
    $launch.WindowStyle='Hidden'
    $launch.RedirectStandardOutput=$true
    foreach($option in (@("$root\ModArena.uproject",$Url)+$flags+@(
        '-ExecCmds=Automation RunTests ModArena.Cast.RookArena',
        '-TestExit=Automation Test Queue Empty',"-UserDir=$Dir","-AbsLog=$Dir\Game.log"))){
        $launch.ArgumentList.Add($option)
    }
    $proc=[Diagnostics.Process]::Start($launch)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit(1000*$WallSeconds)){throw "Timeout after $WallSeconds seconds in $Dir"}
        if($proc.ExitCode){throw "Editor exited $($proc.ExitCode) in $Dir"}
    }finally{
        if(!$proc.HasExited){$proc.Kill($true)}
        $proc.Dispose()
    }
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor module changed during test'}
}

function Confirm-RookShape([string]$Map,[string]$Text){
    $pattern="ROOK_SHAPE map=$Map run=(\d+) view=(front|rear|left|right) lane=([01]) team=([01]) frame=(10|25|40) cm=(\d+) w=(\d+) h=(\d+) area=(\d+) drift=(\d+) move=(\d+) sd=(\d+) bars=(-?\d+) ring=(-?\d+) win=([01]) pass=1\b"
    $records=[regex]::Matches($Text,$pattern)
    if($records.Count -ne 72 -or [regex]::Matches($Text,'ROOK_SHAPE map=').Count -ne 72){throw "Missing crest views on $Map"}
    $totals=@{}
    for($i=0;$i -lt 72;$i++){
        $g=$records[$i].Groups
        $run,$lane,$team,$frame,$cm,$w,$h,$area,$drift,$move,$sd,$bars,$ring,$win=1,3,4,5,6,7,8,9,10,11,12,13,14,15 |
            ForEach-Object {[int]$g[$_].Value}
        $view=$g[2].Value
        $expected=@('front','rear','left','front','rear','right')[[math]::Floor($i/12)]
        $matchScore,$other=if($team){$ring,$bars}else{$bars,$ring}
        $margin=$matchScore-$other
        $detected=$sd -ge 7 -and $matchScore -ge 200 -and $margin -ge 50
        $key="$run/$lane"
        if($run -ne [math]::Floor($i/6) -or $lane -ne ($i%2) -or $team -ne ($lane -bxor ($run%2)) -or
           $view -cne $expected -or $frame -ne @(10,25,40)[[math]::Floor(($i%6)/2)] -or
           $cm -lt 650 -or $cm -gt 1100 -or $w -lt 5 -or $h -lt 6 -or $area -lt 35 -or $drift -gt 10 -or
           ($frame -eq 40 -and $move -lt 7) -or $sd -gt 128 -or $matchScore -gt 1000 -or $other -gt 1000 -or
           $matchScore -lt -1000 -or $other -lt -1000 -or $detected -ne [bool]$win){
            throw "Invalid crest measurement $Map/$key/$frame"
        }
        if($frame -eq 10){$totals[$key]=@{Wins=0;Margin=0}}
        $totals[$key].Wins+=$win
        $totals[$key].Margin+=$margin
        if($frame -eq 40 -and ($totals[$key].Wins -lt 2 -or $totals[$key].Margin -lt 240)){
            throw "Indistinct crest $Map/$key"
        }
        [pscustomobject]@{Map=$Map;Run=$run;Competitive=[int]($run -ge 6);View=$view;Lane=$lane;Team=$team;
            Frame=$frame;RangeCm=$cm;Width=$w;Height=$h;Area=$area;DriftPx=$drift/100;MovementPx=$move;
            Spread=$sd;Chevron=$bars/1000;Ring=$ring/1000;Margin=$margin/1000;Correct=$win}
    }
}

function Confirm-RookArena([string]$Map,[string]$Url,[string]$Text){
    $command=[regex]::Match($Text,'LogInit: Command Line: ([^\r\n]*)').Groups[1].Value
    foreach($option in $flags){if($option -cnotin $command.Split(' ')){throw "Missing $option for $Map"}}
    if(!$command.Contains($Url) -or !$Text.Contains('LogD3D12RHI: InitD3DDevice:') -or
       !$Text.Contains("LOCATION $Map practice=1") -or
       $Text -notmatch 'Result=\{Success\}.*ModArena\.Cast\.RookArena\b' -or
       $Text -match 'LogTemp: Error:|Fatal error|Ensure condition failed|ROOK skipped|MAPFALLBACK|Result=\{Fail'){
        $Text -split '\r?\n' | Where-Object {$_ -match 'ROOK_(ARENA|SHAPE) .*pass=0|LogAutomationController: Error:'} |
            Select-Object -First 10 | ForEach-Object {Write-Warning $_}
        throw "Incomplete Rook arena automation for $Map"
    }
    $steps=[regex]::Matches($Text,"ROOK_JOG map=$Map run=(\d+) footCM=(\d+\.\d+)\b")
    $runs=if($Shape){12}else{16}
    if($steps.Count -ne $runs -or [regex]::Matches($Text,'ROOK_JOG map=').Count -ne $runs){throw "Missing running poses in $Map"}
    for($i=0;$i -lt $runs;$i++){
        $g=$steps[$i].Groups
        if([int]$g[1].Value -ne $i -or [double]$g[2].Value -lt 10){throw "Invalid jog $i in $Map"}
    }
    if($Shape){Confirm-RookShape $Map $Text; return}
    $pattern="ROOK_ARENA map=$Map style=([0-3]) competitive=([01]) lane=([01]) frame=(10|25|40) x=(\d+) y=(\d+) w=(\d+) h=(\d+) red=(\d+) redOther=(\d+) blue=(\d+) blueOther=(\d+) paired=(\d+) gi=(\d+) reflections=(\d+) shadows=(\d+) pass=1\b"
    $records=[regex]::Matches($Text,$pattern)
    if($records.Count -ne 48 -or [regex]::Matches($Text,'ROOK_ARENA map=').Count -ne 48){throw "Expected 48 comparisons in $Map"}
    $seen=@{}
    foreach($record in $records){
        $look,$cheap,$lane,$frame,$x,$y,$w,$h,$red,$redOther,$blue,$blueOther,$paired,$gi,$refl,$shadow=1..16 |
            ForEach-Object {[int]$record.Groups[$_].Value}
        $key="$look/$cheap/$lane"
        $area=$w*$h
        $low=$gi -eq 32 -and $refl -eq 2 -and $shadow -eq 2
        $offset=[Math]::Abs($x+$w*.5-640)
        if($seen.ContainsKey("$key/$frame") -or $low -ne [bool]$cheap -or $gi -lt 1 -or $refl -lt 1 -or
            $x -le 0 -or $x+$w -ge 1280 -or $y -le 0 -or $y+$h -ge 720 -or
            $w -lt 18 -or $w -ge 64 -or $h -lt 16 -or $h -ge 64 -or
            (!$lane -and $x -le 640) -or ($lane -and $x+$w -ge 640) -or
            $red+$redOther -gt $area -or $blue+$blueOther -gt $area -or
            $red*8 -lt $area -or $blue*8 -lt $area -or $red -le 2*$redOther -or $blue -le 2*$blueOther -or
            $paired*16 -lt $area -or $paired -gt $red -or $paired -gt $blue){
            throw "Invalid chest comparison $Map/$key/$frame"
        }
        $seen["$key/$frame"]=$offset
        [pscustomobject]@{Map=$Map;Style=$look;Competitive=$cheap;Lane=$lane;Frame=$frame;X=$x;Y=$y;Width=$w;Height=$h
            Red=$red;OtherRedPass=$redOther;Blue=$blue;OtherBluePass=$blueOther;Paired=$paired;Pixels=$area
            PairedPercent=[Math]::Round(100*$paired/$area,2);GI=$gi;Reflections=$refl;Shadows=$shadow}
    }
    foreach($look in 0..3){foreach($cheap in 0,1){foreach($lane in 0,1){
        $key="$look/$cheap/$lane"
        if($seen["$key/40"]-$seen["$key/10"] -lt 8){throw "No projected advance on $Map/$key"}
    }}}
}

$rows=@(foreach($map in ($Maps | Select-Object -Unique)){
    $dir="$folder\$map"
    $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=${map}?Mode=DM?Profile=Foundry?Practice=1?Front=Match"
    if(!$ReviewRun){Invoke-RookArena $dir $url}
    Confirm-RookArena $map $url (Get-Content -Raw -LiteralPath "$dir\Game.log")
})
if(!$ReviewRun){$rows | Export-Csv -LiteralPath "$folder\measurements.csv"}
if($Shape){
    $wins=($rows.Correct|Measure-Object -Sum).Sum
    $range=$rows.RangeCm|Measure-Object -Minimum -Maximum
    "Passed grayscale crest checks. $wins/$($rows.Count) classified at $($range.Minimum)-$($range.Maximum) cm."
}else{
    $minimum=($rows.PairedPercent|Measure-Object -Minimum).Minimum
    "Passed $($rows.Count) paired chest measurements. Minimum red-to-blue coverage $minimum percent."
}

if($Preview){
    $font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
    $filters=@('scale=960:540:flags=bicubic','pad=960:600:0:60:color=0x09131E',
        'drawbox=x=478:y=60:w=4:h=540:color=0x09131E:t=fill',
        'drawbox=x=0:y=328:w=960:h=4:color=0x09131E:t=fill',
        "drawtext=$($font):text='ROOK    /    TEAM MARKS':fontsize=24:fontcolor=white:x=24:y=(60-th)/2")
    $previewMaps=@($Maps | Select-Object -Unique)
    $clips=@()
    foreach($map in $previewMaps){
        $clip=Get-Item -LiteralPath "$folder\$map\Rook.bgra"
        if($clip.Length -ne 320*180*4*18){throw "Incomplete preview crop for $map"}
        $clips+=$clip
        $label=if($map -eq 'PumpHouse'){'PUMP HOUSE'}else{'SPILLWAY'}
        foreach($run in 0,2,4,6,8,10){
            $view=@('FRONT','BACK','LEFT','FRONT','BACK','RIGHT')[$run/2]
            $preset=if($run -lt 6){'QUALITY'}else{'COMPETITIVE'}
            $first=18*($clips.Count-1)+3*$run/2
            $filters+="drawtext=$($font):text='$label    /    $view    /    $preset':fontsize=22:fontcolor=0xA1E7E3:x=w-tw-24:y=(60-th)/2:enable='between(n,$first,$($first+2))'"
        }
    }
    $filters+='fps=24'
    $null=New-Item -ItemType Directory -Force -Path "$root\Saved\Reviews"
    $out="$root\Saved\Reviews\ModArena-RookShapes-$(Get-Date -Format yyyyMMdd-HHmmss).mp4"
    $media=[Diagnostics.ProcessStartInfo]::new("$MediaTools\ffmpeg.exe")
    $media.UseShellExecute=$false
    $media.CreateNoWindow=$true
    $media.WindowStyle='Hidden'
    $media.RedirectStandardInput=$true
    foreach($option in @('-hide_banner','-loglevel','error','-n','-f','rawvideo','-pixel_format','bgra',
        '-video_size','320x180','-framerate','4','-i','pipe:0','-vf',($filters -join ','),
        '-an','-c:v','libopenh264','-b:v','2400k','-pix_fmt','yuv420p','-movflags','+faststart',$out)){
        $media.ArgumentList.Add($option)
    }
    $encoder=[Diagnostics.Process]::Start($media)
    try{
        foreach($clip in $clips){
            $block=[IO.File]::ReadAllBytes($clip.FullName)
            $encoder.StandardInput.BaseStream.Write($block,0,$block.Length)
        }
        $encoder.StandardInput.Close()
        if(!$encoder.WaitForExit(60000) -or $encoder.ExitCode -or (Get-Item -LiteralPath $out).Length -lt 10000){
            throw "Preview encoding failed. Retry with -Shape -Preview -ReviewRun $(Split-Path $folder -Leaf)."
        }
    }finally{
        if(!$encoder.HasExited){$encoder.Kill($true)}
        $encoder.Dispose()
    }
    $out
}
