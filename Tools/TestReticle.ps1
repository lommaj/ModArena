#requires -Version 7.4
[CmdletBinding()]
param(
    [switch]$Render,
    [switch]$Preview,
    [ValidateSet(1024,1440,1920,2560,3840)][ValidateCount(1,5)][int[]]$Widths,
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+\z')][string]$EncodeOnly,
    [string]$MediaTools="$env:ProgramFiles\Virtual Desktop Streamer",
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9"
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$binary="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
if($EncodeOnly){$Preview=$true}
if($Preview){$Render=$true}
if($Widths){
    if($Preview){throw 'The four-frame preview uses its own fixed viewport. Run -Widths separately.'}
    if(@($Widths | Sort-Object -Unique).Count -ne $Widths.Count){throw 'Specify each width once'}
    $Render=$true
}

function Confirm-ReticleMenu($Image,[double]$Scale,[double]$OffsetX,[double]$OffsetY){
    # Sample the unobstructed left margin of all twelve actual setting tiles,
    # each intervening gap and the gutter before the status/navigation area.
    $x=[int][Math]::Floor($OffsetX+98*$Scale)
    foreach($row in 0..11){
        $top=201+$row*40.5
        $tile=$Image.GetPixel($x,[int][Math]::Floor($OffsetY+($top+17)*$Scale))
        $gap=$Image.GetPixel($x,[int][Math]::Floor($OffsetY+($top+37.5)*$Scale))
        if($tile.G -lt 45 -or ($tile.G -gt 160) -ne ($row -eq 8) -or $gap.G -gt 40){
            throw "Missing or overlapping settings tile $row at $($Image.Width) px"
        }
    }
    # Check actual glyphs in Equipment motion, Controls, Back and the footer,
    # independent of the background and neighboring tiles.
    foreach($mid in 582.75,623.25,663.75,738){
        $lit=0
        $left=[int][Math]::Floor($OffsetX+107*$Scale)
        $top=[int][Math]::Floor($OffsetY+($mid-12)*$Scale)
        for($i=0;$i -lt 60;$i++){
            foreach($j in 0..23){
                if($Image.GetPixel(($left+[int]($i*$Scale)),($top+[int]($j*$Scale))).G -ge 135){++$lit}
            }
        }
        if($lit -lt 10){throw "Missing setting or navigation text near y=$mid at $($Image.Width) px"}
    }
}

function Confirm-ReticleFrames([string]$Saved,[int]$Width=1440,[int]$Height=810,[bool]$Clean=$false){
    Add-Type -AssemblyName System.Drawing
    $frames=@(Get-ChildItem -LiteralPath $Saved -File -Filter 'Frame*.png')
    $count=if($Clean){6}else{4}
    if($frames.Count -ne $count){throw "Expected $count frames in $Saved"}
    $scale=[Math]::Min($Width/1440.0,$Height/810.0)
    $ox=($Width-1440*$scale)*.5
    $oy=($Height-810*$scale)*.5
    $proof=foreach($n in 1..$count){
        $path=Join-Path $Saved ('Frame{0:D2}.png' -f $n)
        $image=[Drawing.Bitmap]::new($path)
        try{
            if($image.Width -ne $Width -or $image.Height -ne $Height){throw "Unexpected viewport in $path"}
            $menu=$n -le 2
            $bold=$n -in 2,3,6
            if($n -eq 2){Confirm-ReticleMenu $image $scale $ox $oy}
            $centers=if($menu){935,1199}else{720}
            $y=if($menu){307}else{405}
            $k=if($menu){2*$scale}else{$scale}
            foreach($x in $centers){
                $cx=$ox+$x*$scale
                $cy=$oy+$y*$scale
                $px=[int][Math]::Floor($cx)
                $py=[int][Math]::Floor($cy)
                $center=$image.GetPixel($px,$py)
                if($menu){
                    $back=$image.GetPixel([int][Math]::Floor($cx+89*$scale),$py)
                    if(($x -eq 935 -and $back.R -gt 85) -or ($x -eq 1199 -and $back.R -lt 210)){
                        throw "Preview backdrop missing at x=$x in $path"
                    }
                }
                if($bold -or $n -eq 5){
                    # Check the center, each solid arm and the edge beyond each end.
                    $yellow=0
                    $black=0
                    foreach($v in @(@(0,0),@(13,0),@(-13,0),@(0,13),@(0,-13))){
                        $color=$image.GetPixel([int][Math]::Floor($cx+$v[0]*$k),[int][Math]::Floor($cy+$v[1]*$k))
                        if($color.R -ge 220 -and $color.G -ge 220 -and $color.B -lt 70){++$yellow}
                    }
                    foreach($v in @(@(19,0),@(-19,0),@(0,-19),@(0,19))){
                        $color=$image.GetPixel([int][Math]::Floor($cx+$v[0]*$k),[int][Math]::Floor($cy+$v[1]*$k))
                        if($color.R -le 35 -and $color.G -le 35 -and $color.B -le 35){++$black}
                    }
                    if($n -eq 5){
                        if($yellow -or ($center.G -ge 170 -and $center.B -ge 195 -and $center.R -le 155)){
                            throw "Reticle visible through F7 in $path"
                        }
                    }elseif($yellow -ne 5 -or $black -ne 4){throw "Bold reticle at $x in $path has $yellow yellow samples and $black outlines"}
                }elseif($center.B -lt 195 -or $center.G -lt 170 -or $center.R -gt 155){
                    throw "Expected default cyan center at $x in $path, saw $center"
                }
                [ordered]@{frame=$n;menu=$menu;bold=$bold;hidden=$n -eq 5;center=@($px,$py);color=$center.Name}
            }
        }finally{$image.Dispose()}
    }
    $proof
}

if($EncodeOnly){
    $dir=(Get-Item -LiteralPath "$root\Saved\Reticle\$EncodeOnly").FullName
    $report=Get-Content -LiteralPath "$dir\Report.json" -Raw | ConvertFrom-Json
    if(!$report.render){throw 'A rendered run is required'}
    $null=Confirm-ReticleFrames "$dir\Saved"
}

function Invoke-ReticleCase([string]$dir,[int]$w,[int]$h,[bool]$clean){
    foreach($i in 0,1){
        $log="$dir\Game-$i.log"
        $opts=@("$root\ModArena.uproject",'/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup',
            '-game','-MULTIHOME=127.0.0.1','-NoMessaging','-NoSteam','-nosound','-NoSplash','-unattended','-NoLiveCoding','-nop4',
            '-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
            '-UseFixedTimeStep','-FPS=60','-LobbyProof','-ReticleProof',"-UserDir=$dir","-AbsLog=$log")
        if($Render){$opts+=@('-RenderOffscreen','-d3d12','-windowed','-ForceRes',"-ResX=$w","-ResY=$h",'-ReticleFilm')}
        else{$opts+=@('-nullrhi','-NoShaderCompile')}
        if($clean){$opts+='-ReticleClean'}
        if($i){$opts+='-ReticleRestart'}
        $start=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
        $start.WorkingDirectory=$root
        $start.UseShellExecute=$false
        $start.CreateNoWindow=$true
        $start.WindowStyle='Hidden'
        $start.RedirectStandardOutput=$true
        $start.Environment['TMP']=$start.Environment['TEMP']="$root\Intermediate"
        $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
        foreach($arg in $opts){$start.ArgumentList.Add($arg)}
        $proc=[Diagnostics.Process]::Start($start)
        try{
            $proc.BeginOutputReadLine()
            if(!$proc.WaitForExit(180000)){throw "Reticle timeout in $log"}
            $text=Get-Content -LiteralPath $log -Raw
            $expected=if($clean -and $i){4}elseif($Render){2}else{0}
            if($proc.ExitCode -or !$text.Contains("RETICLE passed restart=$i frames=$expected") -or
               ($Render -and !$text.Contains('LogD3D12RHI: InitD3DDevice:')) -or
               $text -match 'LogTemp: Error:|Fatal error:|Ensure condition failed|RETICLE failed'){
                Select-String -LiteralPath $log -Pattern 'RETICLE |LogTemp: Error:|Fatal error:|Ensure condition failed' |
                    ForEach-Object Line | Select-Object -Last 5
                throw "Reticle failure in $log"
            }
        }finally{
            if(!$proc.HasExited){$proc.Kill($true)}
            $proc.Dispose()
        }
        $settings=@(Get-ChildItem -LiteralPath "$dir\Saved\Config" -Recurse -File -Filter 'GameUserSettings.ini')
        if($settings.Count -ne 1){throw "Expected one disposable profile at $dir"}
        $content=Get-Content -LiteralPath $settings[0].FullName -Raw
        $content|Set-Content -LiteralPath "$dir\Settings-$i.ini"
        $view=[regex]::Match($content,'(?ms)^\[ModArena\.View\]\r?\n([^\[]+)').Groups[1].Value
        $value=if($i){'False'}else{'True'}
        if($view -notmatch "(?m)^ContrastReticle=$value\s*$" -or $view -notmatch '(?m)^Contrast=False\s*$'){
            throw "Unexpected independent settings in $dir\Settings-$i.ini"
        }
        if((Get-FileHash -LiteralPath $binary).Hash -cne $sha){throw 'Editor module changed during the test'}
    }
    $samples=@(if($Render){Confirm-ReticleFrames "$dir\Saved" $w $h $clean})
    [ordered]@{sha256=$sha;render=[bool]$Render;cleanCheck=$clean;size=if($Render){@($w,$h)};samples=$samples} |
        ConvertTo-Json -Depth 6|Set-Content -LiteralPath "$dir\Report.json"
}
if(!$EncodeOnly){
    $dir=(New-Item -ItemType Directory -Path "$root\Saved\Reticle\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    $sha=(Get-FileHash -LiteralPath $binary).Hash
    Write-Host "Reticle evidence $dir"
    if($Widths){
        $heights=@{1024=768;1440=810;1920=1080;2560=1080;3840=2160}
        foreach($w in $Widths){
            $h=$heights[$w]
            $case=(New-Item -ItemType Directory -Path "$dir\$($w)x$h").FullName
            Invoke-ReticleCase $case $w $h $true
            Write-Host "PASS $($w)x$h settings, dark/light previews, F7 hidden and restored, centered gameplay."
        }
    }else{
        Invoke-ReticleCase $dir 1440 810 $false
    }
    Write-Host 'PASS reticle keyboard, separate HUD setting, restart, travel, F7, match pointer, saved restoration and fixed aim.'
}
if(!$Preview){return}
$reviews=New-Item -ItemType Directory -Path "$root\Saved\Reviews" -Force
$out=Join-Path $reviews "ModArena-Reticle-$(Get-Date -Format yyyyMMdd-HHmmss).mp4"
# Four real frames. Show the whole menu, then a centered 2x gameplay crop.
$filter="[0:v]split[a][b];[a]trim=end_frame=2,setpts=PTS-STARTPTS,scale=1120:630,setsar=1,fps=24[menu];[b]trim=start_frame=2:end_frame=4,setpts=PTS-STARTPTS,crop=720:405:360:202,scale=1120:630:flags=lanczos,setsar=1,fps=24[game];[menu][game]concat=n=2:v=1:a=0[v]"
& "$MediaTools\ffmpeg.exe" -hide_banner -loglevel error -framerate 2/3 -start_number 1 -i "$dir\Saved\Frame%02d.png" -filter_complex $filter -map '[v]' -t 6 -c:v libopenh264 -b:v 2900k -pix_fmt yuv420p -movflags +faststart $out
if($LASTEXITCODE){throw "Could not encode. Retry with -EncodeOnly $(Split-Path -Leaf $dir)"}
$stream=(& "$MediaTools\ffprobe.exe" -v error -select_streams v:0 -show_entries stream=codec_name,width,height,nb_frames,duration -of json $out|ConvertFrom-Json).streams[0]
if($stream.codec_name -ne 'h264' -or $stream.width -ne 1120 -or $stream.height -ne 630 -or
   $stream.nb_frames -ne 144 -or [Math]::Abs([double]$stream.duration-6) -gt .05){throw "Unexpected preview stream $out"}
Write-Output $out
