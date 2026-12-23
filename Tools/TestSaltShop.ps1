#requires -Version 7.4
# Standalone, offscreen Salt Run. All inputs stay inside the test process.
[CmdletBinding()]
param(
    [switch]$Render,
    [ValidateSet('720x1280','1024x768','1280x720','1920x1080','3840x2160','3440x1440')]
    [string[]]$Resolution=@('1920x1080','1024x768','3440x1440','3840x2160','720x1280'),
    [ValidatePattern('^\d{8}-\d{6}-\d+\z')][string]$ReviewRun,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(30,300)][int]$WallSeconds=120
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"

function Invoke-ShopRun([string]$Size,[string]$Dir){
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Module changed before launch'}
    $exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
    $url='/Engine/Maps/Entry?game=/Script/ModArena.SaltRunMode?Arena=Saltworks?Profile=Foundry?Mode=SALTRUN?Practice=0?Target=2?TimeLimit=600?Front=Match'
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
    foreach($arg in @("$root\ModArena.uproject",$url,'-game','-NoLiveCoding',
        '-NoSplash','-nosound','-unattended','-nop4','-NoSteam','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-MULTIHOME=127.0.0.1','-NoMessaging','-ActionAudioProof','-UseFixedTimeStep','-FPS=60',
        '-SaltShopPointer','-ArenaStats',"-UserDir=$Dir","-AbsLog=$Dir\Game.log")){
        $start.ArgumentList.Add($arg)
    }
    if($Size -eq 'headless'){$opts='-nullrhi','-NoShaderCompile'}
    else{
        $w,$h=$Size -split 'x'
        $opts='-SaltShopCapture','-RenderOffscreen','-windowed','-ForceRes',"-ResX=$w","-ResY=$h"
    }
    foreach($arg in $opts){$start.ArgumentList.Add($arg)}
    $proc=[Diagnostics.Process]::Start($start)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit(1000*$WallSeconds)){$proc.Kill($true);throw "Timeout at $Size"}
        if($proc.ExitCode){throw "Exit $($proc.ExitCode) at $Size"}
    }finally{$proc.Dispose()}
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Module changed during launch'}
}

function Confirm-ShopPixels([string]$Dir,[string]$Size){
    Add-Type -AssemblyName System.Drawing
    $w,$h=[int[]]($Size -split 'x')
    $columns=if($w -lt 1.08*$h){3}else{5}
    $width=208*$columns-8
    $yDenom=if($columns -eq 3){860}else{700}
    $scale=[math]::Min($w/($width+40),$h/$yDenom)
    $base=[math]::Min($w/1440,$h/810)
    $origin=($w-$width*$scale)/2
    $first=if($columns -eq 3){72}else{48}
    foreach($shot in 'Shop','Confirmed','Buy'){
        $file="$Dir\Saved\$shot.png"
        $image=[Drawing.Bitmap]::new($file)
        try{
            if($image.Width -ne $w -or $image.Height -ne $h){throw "Wrong capture size in $file"}
            # The mint top bar marks ownership. The header can be shifted
            # down by an active notice, or by the F8 controls panel.
            $headers=if($shot -eq 'Buy'){162,188}else{90,112}
            $active=if($shot -eq 'Shop'){0}else{1}
            $top=$null
            foreach($header in $headers){
                $color=$image.GetPixel([math]::Floor($origin+(208*$active+75)*$scale),[math]::Floor($header*$base+($first+2)*$scale))
                if($color.G -gt 211 -and $color.R -lt 174 -and $color.B -gt 123){$top=$header*$base;break}
            }
            if($null -eq $top){throw "No active kit highlight in $file"}
            for($card=0;$card -lt 15;$card++){
                $col=$card%$columns
                $x=$origin+$col*208*$scale
                $y=$top+($first+94*[math]::Floor($card/$columns))*$scale
                if($card -eq 8 -and $shot -ne 'Shop'){
                    $bar=$image.GetPixel([math]::Floor($x+75*$scale),[math]::Floor($y+2*$scale))
                    if($bar.G -le 211 -or $bar.R -ge 174 -or $bar.B -le 123){throw "Armor confirmation missing in $file"}
                }
                foreach($mid in 21,44,68){
                    $hits=0
                    for($dy=$mid-7;$dy -le $mid+7 -and $hits -lt 6;$dy++){
                        for($dx=9;$dx -lt 135 -and $hits -lt 6;$dx+=2){
                            $p=$image.GetPixel([math]::Floor($x+$dx*$scale),[math]::Floor($y+$dy*$scale))
                            if($p.G -gt 118 -and ($p.R -gt 100 -or $p.B -gt 120)){++$hits}
                        }
                    }
                    if($hits -lt 6){throw "Empty card $card text band $mid in $file"}
                }
            }
        }finally{$image.Dispose()}
        (Get-FileHash -LiteralPath $file).Hash
    }
}

function Read-ShopRun([string]$Dir,[string]$Size){
    $log=Get-Content -LiteralPath "$Dir\Game.log" -Raw
    if($log -match 'SHOP_INPUT failed[^\r\n]*|LogTemp: Error:[^\r\n]*|Fatal error|Ensure condition failed'){
        throw "Shop failure in $Dir. $($Matches[0])"
    }
    $pass=[regex]::Matches($log,'SHOP_INPUT passed owner=(\d+) fresh=wave time=([\d.]+)')
    if($pass.Count -ne 1 -or [double]$pass[0].Groups[2].Value -lt 20 -or
       !$log.Contains('SHOP_INPUT rebind=F autoclose=1 toggleB=1 gap=clean standings=clean esc=dismiss') -or
       !$log.Contains('SHOP_INPUT held=blocked cursor=hidden kit=1 credits=1650 armor=100') -or
       !$log.Contains('FLOW server phase=Live cause=Timeout')){throw "Incomplete focus or lifecycle in $Dir"}
    $actor=[int]$pass[0].Groups[1].Value
    $cues=[regex]::Matches($log,'ACTION_SOUND source=(\d+) local=1 action=(\w+) alt=(\d+) samples=(\d+)')
    if($cues.Count -ne 1 -or [int]$cues[0].Groups[1].Value -ne $actor -or $cues[0].Groups[2].Value -cne 'wave' -or
       $cues[0].Groups[3].Value -ne '0' -or [int]$cues[0].Groups[4].Value -lt 1800 -or
       $cues[0].Index -lt $log.IndexOf('SHOP_INPUT held=blocked') -or $cues[0].Index -gt $pass[0].Index){
        throw "Expected exactly one fresh Live action after release in $Dir"
    }
    $files=@(Get-ChildItem -LiteralPath $Dir -File -Filter '*.jsonl' -Recurse)
    if($files.Count -ne 1){throw "Expected one event stream in $Dir"}
    $rows=@(Get-Content -LiteralPath $files[0].FullName|ConvertFrom-Json)
    if($rows[0].event -ne 'round.open' -or $rows[-1].event -ne 'round.close' -or
       !$log.Contains("STATS finished events=$($rows.Count) dropped=0")){throw "Incomplete event stream in $Dir"}
    for($i=0;$i -lt $rows.Count;++$i){
        if($rows[$i].seq -ne $i+1 -or $rows[$i].session -cne $files[0].BaseName -or $rows[$i].map -cne 'Saltworks' -or
           ($i -and $rows[$i].ms -lt $rows[$i-1].ms)){throw "Unexpected event $i in $Dir"}
    }
    $own=@($rows|Where-Object actor -eq $actor)
    $ledger=@($own|Where-Object event -like 'salt.*')
    $sequence=@($ledger|ForEach-Object {"$($_.event)/$($_.value)"}) -join ','
    if($own[0].event -ne 'participant.join' -or $own[0].value -notin 0,1 -or
       $sequence -cne 'salt.credits/800,salt.kit/4,salt.credits/1700,salt.kit/1,salt.credits/2300,salt.armor/100,salt.credits/1650' -or
       $ledger[-1].ms -ge 20000){throw "Unexpected purchase ledger in $Dir. $sequence"}
    $locked=if($own[0].value -eq 0){'Defenders only'}else{'Attackers only'}
    $denials=@([regex]::Matches($log,'SHOP_INPUT denied=([A-Za-z ]+?)(?= width=|\r?$)','Multiline')|ForEach-Object {$_.Groups[1].Value})
    if(($denials -join ',') -cne "$locked,Armor already full,Not enough cash"){throw "Missing decline feedback in $Dir"}
    $captures=@()
    if($Size -ne 'headless'){
        $w,$h=[int[]]($Size -split 'x')
        $n=if($w -lt 1.08*$h){3}else{5}
        if(!$log.Contains("width=$w height=$h columns=$n")){throw "Unexpected HUD dimensions in $Dir"}
        $captures=@(Confirm-ShopPixels $Dir $Size)
        if(@($captures|Sort-Object -Unique).Count -ne 3){throw 'Expected three distinct rendered phases'}
    }
    [pscustomobject][ordered]@{size=$Size;session=$files[0].BaseName;owner=$actor;ledger=$sequence;denied=$denials
        log=(Get-FileHash -LiteralPath "$Dir\Game.log").Hash;stats=(Get-FileHash -LiteralPath $files[0].FullName).Hash
        images=$captures}
}

if($ReviewRun){
    $out="$root\Saved\SaltShop\$ReviewRun"
    $saved=Get-Content -LiteralPath "$out\Results.json" -Raw|ConvertFrom-Json
    $sizes=@($saved.runs.size)
    if(!$sizes.Count -or $saved.sha256 -cnotmatch '^[A-F0-9]{64}$'){throw 'Incomplete report'}
}else{
    $out=(New-Item -ItemType Directory -Path "$root\Saved\SaltShop\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    $sha=(Get-FileHash -LiteralPath $module).Hash
    $sizes=if($Render){$Resolution|Select-Object -Unique}else{'headless'}
}
Write-Host "Shop proof $out"
$runs=@()
foreach($size in $sizes){
    if($size -cnotmatch '^(?:headless|[0-9]{3,4}x[0-9]{3,4})\z'){throw 'Invalid viewport'}
    $dir="$out\$size"
    if(!$ReviewRun){
        $null=New-Item -ItemType Directory -Path $dir
        Invoke-ShopRun $size $dir
    }
    $result=Read-ShopRun $dir $size
    if($ReviewRun -and ($result|ConvertTo-Json -Compress) -cne ($saved.runs[$runs.Count]|ConvertTo-Json -Compress)){
        throw "Shop evidence changed in $dir"
    }
    $runs+=$result
    Write-Host "PASS $size purchases, denials, pointer, rebind, overlay, countdown release, fresh Live input"
}
if(!$ReviewRun){[ordered]@{sha256=$sha;runs=$runs}|ConvertTo-Json -Depth 5|Set-Content -LiteralPath "$out\Results.json"}
