#requires -Version 7.4
[CmdletBinding()]
param([string]$EngineRoot="$HOME/Epic Games/UE_5.9",[switch]$Render)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$folder="$root/Saved/Workshop/$(Get-Date -Format yyyyMMdd-HHmmss)-$PID"
foreach($map in '2Fort','Dustbowl'){
    $mode=if($map -eq '2Fort'){'CTF'}else{'AD'}
    $url="/Engine/Maps/Entry?game=/Script/ModArena.RelayMode?Arena=$($map)?Profile=Foundry?Mode=$($mode)?Practice=0?Switches=0?Target=3?TimeLimit=600?Front=Match"
    $dest=(New-Item -ItemType Directory -Path "$folder/$map").FullName
    $log="$dest/run.log"
    Write-Output $log
    & "$EngineRoot/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$root/ModArena.uproject" $url -game -WorkshopCheck -NoTeamBots -nullrhi -NoShaderCompile -nosound -unattended -nop4 -NoSteam -NoMessaging -NoSplash -NoLiveCoding -DisablePlugins=ModelContextProtocol '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False' "-UserDir=$dest" "-AbsLog=$log" '-ExecCmds=Automation RunTests ModArena.Fortress.Workshop' '-TestExit=Automation Test Queue Empty' *> "$dest/stdout.txt"
    $code=$LASTEXITCODE
    $text=Get-Content $log -Raw
    if($code -or $text -notmatch 'Result=\{Success\} Name=\{Workshop\}' -or $text -match 'Ensure condition failed|Fatal error'){
        (Select-String -Path $log -Pattern 'Error:|Fatal error|Ensure condition'|Select-Object -First 10).Line
        throw "$map Workshop failed"
    }
    Write-Output "$map Workshop passed"
}

if(!$Render){return}
$dest=(New-Item -ItemType Directory -Path "$folder/Rendered").FullName
$log="$dest/run.log"
$url='/Engine/Maps/Entry?game=/Script/ModArena.RelayMode?Arena=2Fort?Profile=Foundry?Mode=CTF?Practice=0?Switches=0?Target=3?TimeLimit=600?Front=Match'
Write-Output $log
$launch=@("$root/ModArena.uproject",$url,'-game','-WorkshopCheck','-WorkshopFilm','-NoTeamBots',
    '-d3d12','-RenderOffscreen','-windowed','-ForceRes','-ResX=1280','-ResY=720','-UseFixedTimeStep','-FPS=60',
    '-nosound','-unattended','-nop4','-NoSteam','-NoMessaging','-NoSplash','-NoLiveCoding',
    '-DisablePlugins=ModelContextProtocol','-MULTIHOME=127.0.0.1',
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    "-UserDir=$dest","-AbsLog=$log",'-ExecCmds=Automation RunTests ModArena.Fortress.Workshop',
    '-TestExit=Automation Test Queue Empty')
& "$EngineRoot/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" @launch *> "$dest/stdout.txt"
$code=$LASTEXITCODE
$text=Get-Content $log -Raw
if($code -or $text -notmatch 'Result=\{Success\} Name=\{Workshop\}' -or
   $text -match 'Ensure condition failed|Fatal error|LogAutomationController: Error:' -or
   $text -notmatch 'LogD3D12RHI:' -or $text -notmatch 'WORKSHOP_FILM sentry=1,2,3 ammo=99 direct=1'){
    (Select-String -Path $log -Pattern 'WORKSHOP_FILM|Error:|Fatal error|Ensure condition'|Select-Object -Last 14).Line
    throw 'Rendered Workshop simulation failed'
}

# Region checks are evaluated after capture. A successful RPC or a live
# particle in the pool cannot pass these without visible screen changes.
Add-Type -AssemblyName System.Drawing
$shots=@{}
function Get-WorkshopPoints([string]$Tag,[int]$N){
    $points=[regex]::Matches($text,"WORKSHOP_POINT $Tag (\d+) (\d+)")
    if($points.Count -ne $N){throw "Missing $Tag projections"}
    foreach($m in $points){[Drawing.Point]::new([int]$m.Groups[1].Value,[int]$m.Groups[2].Value)}
}
function Measure-WorkshopChange([string]$Lit,[string]$Base,[Drawing.Point]$Center,[int]$Radius,[int]$Stride=1,[switch]$Brighter){
    $a=$shots[$Lit]
    $b=$shots[$Base]
    if($Center.X -lt $Radius -or $Center.Y -lt $Radius -or
       $Center.X+$Radius -ge $a.Width -or $Center.Y+$Radius -ge $a.Height){
        throw "Projection for $Lit outside the $Radius pixel sample margin at $Center"
    }
    $count=0
    for($y=$Center.Y-$Radius;$y -le $Center.Y+$Radius;$y+=$Stride){
        for($x=$Center.X-$Radius;$x -le $Center.X+$Radius;$x+=$Stride){
            $p=$a.GetPixel($x,$y)
            $q=$b.GetPixel($x,$y)
            $r=$p.R-$q.R
            $g=$p.G-$q.G
            $blue=$p.B-$q.B
            if($Brighter){
                if($r+$g+$blue -ge 85){++$count}
            }elseif([math]::Abs($r)+[math]::Abs($g)+[math]::Abs($blue) -ge 95){++$count}
        }
    }
    return $count
}
function Measure-WorkshopPath([string]$Lit,[string]$Base,[object[]]$Points){
    $count=0
    foreach($p in $Points){
        if((Measure-WorkshopChange $Lit $Base $p 9 -Brighter) -ge 3){++$count}
    }
    return $count
}
$failures=@()
try{
    foreach($name in 'Quiet','ServiceA','ServiceB','ServiceC','Cleared','Unlinked','Ready','Transit','After',
                         'Cooling','Recovered','Sentry1','Sentry2','Sentry3','SentryShot'){
        $im=[Drawing.Bitmap]::new("$dest/Saved/$name.png")
        $shots[$name]=$im
        if($im.Width -ne 1280 -or $im.Height -ne 720){throw "Wrong size for $name"}
        $light=0
        for($y=15;$y -lt 720;$y+=30){
            for($x=15;$x -lt 1280;$x+=30){
                $p=$im.GetPixel($x,$y)
                if($p.R+$p.G+$p.B -gt 80){++$light}
            }
        }
        if($light -lt 25){throw "Dark or empty $name"}
    }
    $beam=@(Get-WorkshopPoints beam 7)
    $on=foreach($shot in 'ServiceA','ServiceB','ServiceC'){Measure-WorkshopPath $shot Quiet $beam}
    $off=Measure-WorkshopPath Cleared Quiet $beam
    "Projected supply path, changed samples of 7. Active $on. After $off."
    if(($on|Measure-Object -Maximum).Maximum -lt 5 -or $off -gt 2){$failures+='supply path'}
    foreach($pad in 'in','out'){
        $center=Get-WorkshopPoints $pad 1
        $tag=if($pad -eq 'in'){'entryRing'}else{'exitRing'}
        $arc=Measure-WorkshopPath Transit After @(Get-WorkshopPoints $tag 24)
        $ready=Measure-WorkshopChange Ready Cooling $center 68 2 -Brighter
        $recovered=Measure-WorkshopChange Recovered Cooling $center 68 2 -Brighter
        "Pad $pad. Ring samples $arc/24. Bright samples ready $ready, recovered $recovered."
        if($arc -lt 8){$failures+="$pad transit ring"}
        if($ready -lt 10 -or $recovered -lt 10){$failures+="$pad recharge"}
        if($pad -eq 'in' -and (Measure-WorkshopChange Ready Unlinked $center 68 2 -Brighter) -lt 10){
            $failures+='unpaired entry'}
    }
    $gun=[Drawing.Point]::new(640,360)
    $up1=Measure-WorkshopChange Sentry2 Sentry1 $gun 220 3
    $up2=Measure-WorkshopChange Sentry3 Sentry2 $gun 220 3
    $shotChange=Measure-WorkshopChange SentryShot Sentry3 $gun 220 3
    "Sentry visible change samples. Twin $up1, pods $up2, firing $shotChange."
    if($up1 -lt 35 -or $up2 -lt 35 -or $shotChange -lt 20){$failures+='sentry cues'}
}finally{foreach($im in $shots.Values){$im.Dispose()}}
if($failures.Count){throw "Unverified visible cues ($failures). Inspect $dest/Saved"}
"Rendered Workshop passed. Review $dest/Saved for framing, contacts and legibility."
