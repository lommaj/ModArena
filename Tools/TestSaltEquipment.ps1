#requires -Version 7.4
[CmdletBinding()]
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9",[switch]$Reduced,[switch]$CaptureMotion)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$dir=(New-Item -ItemType Directory -Path "$root/Saved/SaltEquipment/$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$log="$dir/Game.log"
Write-Output $log
$url='/Engine/Maps/Entry?game=/Script/ModArena.SaltRunMode?Arena=Saltworks?Mode=SALTRUN?Defusal=1?Profile=Foundry?Practice=0?Target=2?TimeLimit=600?Front=Match'
$launch=@("$root/ModArena.uproject",$url,'-game','-NoTeamBots','-StrikeEquipment',
    '-d3d12','-RenderOffscreen','-windowed','-ForceRes','-ResX=1280','-ResY=720','-UseFixedTimeStep','-FPS=60',
    '-nosound','-unattended','-nop4','-NoSteam','-NoMessaging','-NoSplash','-NoLiveCoding',
    '-DisablePlugins=ModelContextProtocol','-MULTIHOME=127.0.0.1',
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    "-UserDir=$dir","-AbsLog=$log",'-ExecCmds=Automation RunTests ModArena.QA.StrikeEquipment',
    '-TestExit=Automation Test Queue Empty')
if($Reduced){$launch+='-StrikeEquipmentReduced'}
if($CaptureMotion){$launch+='-StrikeEquipmentFilm'}
& "$EngineRoot/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" @launch *> "$dir/stdout.txt"
$code=$LASTEXITCODE
$text=Get-Content $log -Raw
$lighting=if($Reduced){'STRIKE_FLASH reduced=1 lights=0'}else{'STRIKE_FLASH reduced=0 lights=1'}
if($code -or $text -notmatch 'Result=\{Success\} Name=\{StrikeEquipment\}' -or
   $text -match 'Ensure condition failed|Fatal error|LogAutomationController: Error:' -or
   $text -notmatch $lighting -or $text -notmatch 'LogD3D12RHI:' -or $text -notmatch 'STRIKE_EQUIP elevated=105 recovered=1 planted=0 pulse=both' -or
   $text -notmatch 'STRIKE_EQUIP flash=expired smoke=expired inventory=0'){
    (Select-String -Path $log -Pattern 'STRIKE_|Error:|Fatal error|Ensure condition'|Select-Object -Last 14).Line
    throw 'Strike equipment simulation failed'
}

Write-Output $lighting
if($CaptureMotion){
    $frames=@(Get-ChildItem -LiteralPath "$dir/Saved" -File -Filter 'Equip????.png')
    if($frames.Count -ne 211){throw "Expected 211 motion frames, got $($frames.Count)"}
    foreach($mark in [regex]::Matches($text,'STRIKE_EQUIP capture=([A-Za-z]+) frame=(\d+)')){
        $label=$mark.Groups[1].Value
        $src="$dir/Saved/Equip{0:D4}.png" -f [int]$mark.Groups[2].Value
        if(Test-Path -LiteralPath $src){Copy-Item -LiteralPath $src -Destination "$dir/Saved/$label.png"}
    }
}
Add-Type -AssemblyName System.Drawing
$shots=@{}
function Measure-Equipment([string]$Current,[string]$Before,[int]$X,[int]$Y,[int]$Radius,[string]$Mode,[int]$Stride=2){
    $a=$shots[$Current]
    $b=$shots[$Before]
    if($X -lt $Radius -or $Y -lt $Radius -or $X+$Radius -ge $a.Width -or $Y+$Radius -ge $a.Height){
        throw "Projection margin for $Current at $X,$Y"
    }
    $pixels=0
    for($j=$Y-$Radius;$j -le $Y+$Radius;$j+=$Stride){
        for($i=$X-$Radius;$i -le $X+$Radius;$i+=$Stride){
            $p=$a.GetPixel($i,$j)
            $q=$b.GetPixel($i,$j)
            $r=$p.R-$q.R
            $g=$p.G-$q.G
            $blue=$p.B-$q.B
            if($Mode -eq 'red'){
                if($p.R -gt $p.G+40 -and $p.R -gt $p.B+40 -and $r-$g -gt 26){++$pixels}
            }elseif($Mode -eq 'bright'){
                if($r+$g+$blue -gt 75){++$pixels}
            }elseif([math]::Abs($r)+[math]::Abs($g)+[math]::Abs($blue) -gt 95){++$pixels}
        }
    }
    $pixels
}
try{
    foreach($name in 'Dropped','Armed','Pulse','FlashLane','FlashA','FlashB','FlashBefore','FlashBurst','FlashClear',
                     'SmokeLane','SmokeA','SmokeB','SmokeBefore','SmokeBloom','SmokeClear'){
        $im=[Drawing.Bitmap]::new("$dir/Saved/$name.png")
        $shots[$name]=$im
        if($im.Width -ne 1280 -or $im.Height -ne 720){throw "Wrong size for $name"}
        $lit=0
        for($y=15;$y -lt 720;$y+=30){
            for($x=15;$x -lt 1280;$x+=30){
                $p=$im.GetPixel($x,$y)
                if($p.R+$p.G+$p.B -gt 75){++$lit}
            }
        }
        if($lit -lt 24){throw "Dark or empty $name"}
    }
    $red=Measure-Equipment Pulse Dropped 640 360 284 red 3
    $pulse=Measure-Equipment Pulse Armed 640 360 284 bright 3
    "Elevated core. Red samples $red. Pulse samples $pulse."
    if($red -lt 12 -or $pulse -lt 8){throw 'No clear armed signal or pulse'}
    foreach($kind in 'Flash','Smoke'){
        foreach($pos in 'A','B'){
            $tag=$kind+$pos
            $point=[regex]::Matches($text,"STRIKE_AIR body=$tag x=(\d+) y=(\d+)")
            if($point.Count -ne 1){throw "Expected single $tag projection"}
            $xy=$point[0].Groups
            $count=Measure-Equipment $tag ($kind+'Lane') $xy[1].Value $xy[2].Value 55 change
            "Visible $tag samples $count"
            if($count -lt 45){throw "$tag flight not visible"}
        }
        $point=[regex]::Matches($text,"STRIKE_PAYLOAD kind=$kind visible=\d+ x=(\d+) y=(\d+)")
        if($point.Count -ne 1){throw "Expected single $kind burst projection"}
        $xy=$point[0].Groups
        $payload=if($kind -eq 'Smoke'){'SmokeBloom'}else{'FlashBurst'}
        $mode=if($kind -eq 'Smoke'){'change'}else{'bright'}
        $active=Measure-Equipment $payload ($kind+'Before') $xy[1].Value $xy[2].Value 95 $mode
        $late=Measure-Equipment $payload ($kind+'Clear') $xy[1].Value $xy[2].Value 95 $mode
        "$kind visible difference at burst $active and against cleared view $late"
        if($active -lt 180 -or $late -lt 180){throw "Indistinct $kind payload"}
        if($kind -eq 'Flash'){
            # Above the ground reflection, against both matched references.
            $airY=[int]$xy[2].Value-65
            foreach($ref in 'FlashBefore','FlashClear'){
                $air=Measure-Equipment $payload $ref $xy[1].Value $airY 30 bright
                "Flash above ground against $ref samples $air"
                if($air -lt 48){throw "Flash only lit the ground against $ref"}
            }
        }
    }
}finally{foreach($im in $shots.Values){$im.Dispose()}}
"PASS. Review the 15 matched stills in $dir/Saved"
