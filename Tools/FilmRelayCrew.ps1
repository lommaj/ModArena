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
    [Parameter(Mandatory)][ValidateSet('Service','Launch','Precision','Fire','Shared')][string]$Batch,
    [switch]$KeepFrames
)
$ErrorActionPreference='Stop'
$Batch=$Batch.Substring(0,1).ToUpperInvariant()+$Batch.Substring(1).ToLowerInvariant()
$module=Join-Path $Root 'Binaries\Win64\UnrealEditor-ModArena.dll'
$export=Join-Path $Root 'Tools\ExportPhonePreview.ps1'
$probe=Join-Path (Split-Path $FFmpeg -Parent) 'ffprobe.exe'
foreach($f in $FFmpeg,$probe,$export){
    if(!(Test-Path -LiteralPath $f -PathType Leaf)){throw "Missing $f"}
}
if($EncodeOnly){
    $dir=(Get-Item -LiteralPath $EncodeOnly).FullName
    if((Split-Path $dir -Leaf) -notmatch "^Crew-$Batch-\d+$"){throw 'Choose the existing Crew take directory.'}
}else{
    $id="$(Get-Date -Format yyyyMMddHHmmssfff)$PID"
    $dir=(New-Item -ItemType Directory -Path (Join-Path $Stage "Crew-$Batch-$id")).FullName
    $hash=(Get-FileHash -LiteralPath $module).Hash
    $hash|Set-Content -LiteralPath "$dir\module.sha256"
    Write-Host "Crew $Batch take $dir"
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
        '-RelayPass=Crew','-LaunchProof',"-CrewBatch=$Batch" ,"-RelayTake=$id","-UserDir=$dir","-AbsLog=$log")){
        $start.ArgumentList.Add($a)
    }
    $proc=[Diagnostics.Process]::Start($start)
    try{
        $proc.BeginOutputReadLine()
        $watch=[Diagnostics.Stopwatch]::StartNew()
        while(!$proc.WaitForExit(3000)){
            if($watch.Elapsed.TotalSeconds -ge 300){throw "Timeout. See $log"}
            if(Test-Path -LiteralPath $log){
                $travel=@(Select-String -LiteralPath $log -Pattern 'LogNet: Browse: ')
                if($travel.Count -gt 1){throw "Unexpected travel during $Batch. $($travel[-1].Line)"}
            }
        }
        if($proc.ExitCode){throw "Editor failed. See $log"}
    }finally{
        if(!$proc.HasExited){$proc.Kill($true);[void]$proc.WaitForExit(10000)}
        $proc.Dispose()
    }
    if((Get-FileHash -LiteralPath $module).Hash -cne $hash){throw 'Editor module changed during take'}
}
$shared=$Batch -eq 'Shared'
$takes=if($shared){6}else{3}
$count=90*$takes
$items=@{
    Service=@('Wrench','Injector','RailPistol')
    Launch=@('Mender','Bastion','Anchor')
    Precision=@('Swift','Kite','Tranquilizer')
    Fire=@('Weaver','Flamethrower','Incendiary')
    Shared=@('TideCourier','TideWarden','TideAnchor','TideWeaver','KnotFront','KnotRear')
}
$record=Get-Content -LiteralPath "$dir\Game.log"
if($Batch -eq 'Shared' -and @($record -match 'RELAY_CHAT draft cancelled without class action').Count -ne 1){
    throw 'Missing shared chat guard evidence'
}
$complete=@($record | Where-Object {$_ -cmatch 'RELAYCREW_COMPLETE '})
if($complete.Count -ne 1 -or $complete[0] -cnotmatch "RELAYCREW_COMPLETE batch=$Batch version=(v[0-9.]+) iteration=PLAYTEST ([0-9]+) frames=$count$"){
    throw 'Missing crew version or completion evidence'
}
$build=$Matches[1]
$iteration=$Matches[2]
$legacyShared=$shared -and $EncodeOnly -and $build -ceq 'v1.5.8' -and $iteration -cin '67','68'
$expected=if($legacyShared){'owner Shared 6x90 HUD Q LMB R Z'}elseif($shared){'owner Shared 6x90 HUD Q WHEEL LMB R Z'}else{"owner $Batch 3x90 HUD LMB"}
$marker=@(Get-ChildItem -LiteralPath $dir -Recurse -File -Filter 'Crew.txt')
if($marker.Count -ne 1 -or (Get-Content -LiteralPath $marker[0].FullName -Raw) -cne $expected){
    throw "Incomplete $Batch proof. See $dir\Game.log"
}
if($Tag -match '-PT(\d+)$' -and $Matches[1] -cne $iteration){throw 'Playtest label does not match capture'}
$rows=@($record | Where-Object {$_ -cmatch 'RELAY(CREW|SHARED) '})
if($rows.Count -ne $takes -or ($record -match 'RELAYFILM failed|Fatal error:|Unhandled Exception:|Assertion failed:|Ensure condition failed:')){
    throw 'Missing, duplicate or failed shots'
}
$minimum=@{Wrench=2;Injector=2;RailPistol=2;Mender=3;Bastion=1;Anchor=1;Swift=3;Kite=1;Tranquilizer=2;Weaver=4;Flamethrower=4;Incendiary=1}
for($i=0;$i -lt $takes;++$i){
    if($shared){
        $item=$items[$Batch][$i]
        if($rows[$i] -cnotmatch "RELAYSHARED item=$item role=(\d+) switch=(\d+) first=(\d+) clip=(\d+) spare=(\d+) loss=(\d+) armor=(\d+) deaths=(\d+) mask=(-?\d+) reveal=(-?\d+) reload=(-?\d+) filled=(-?\d+) action10=(\d+) rack10=(\d+) reach10=(\d+) frames=90$"){
            throw "Wrong shared item/order at cut $i"
        }
        $role,$swap,$first,$clip,$spare,$loss,$plate,$deaths,$mask,$reveal,$reload,$filled,$action,$rack,$reach=1..15 | ForEach-Object { [int]$Matches[$_] }
        if($role -ne @(0,1,3,5,7,7)[$i] -or $swap -notin (9..14) -or $deaths -ne [int]($i -eq 5)){
            throw "Wrong role, Q switch or death count for $item"
        }
        if($i -lt 4){
            if($clip -ne 8 -or $spare -ne 31 -or $first -notin (41..46) -or $loss -ne 30 -or $plate -ne 24 -or $mask -ne -1 -or $reveal -ne -1 -or $reach -or
               $reload -notin (77..82) -or ($filled-$reload) -notin (89..92) -or $action -lt 40 -or $rack -lt 40){
                throw "Incomplete six-pellet damage, pump or R reload for $item"
            }
        }elseif($clip -or $spare -or $first -notin (121..126) -or $mask -notin (49..54) -or $reveal -ne $first -or $action -lt 80 -or $rack -or
            $reload -ne -1 -or $filled -ne -1 -or $reach -lt 100 -or
            ($i -eq 4 -and ($loss -ne 28 -or $plate -ne 27)) -or
            ($i -eq 5 -and ($loss -ne 150 -or $plate -ne 100))){
            throw "Incomplete disguise, thrust, cord motion or damage for $item"
        }
        continue
    }
    $item=$items[$Batch][$i]
    if($rows[$i] -cnotmatch "RELAYCREW batch=$Batch item=$item slot=(\d) first=(\d+) accepted=(\d+) spent=(\d+) loss=(-?\d+) armor=(\d+) barrier=(\d+) motion=(\d+) signals=(\d+) charge=(\d+) status=(\d+) frames=90$"){
        throw "Wrong item/order for $Batch shot $i"
    }
    $slot,$first,$fired,$spent,$loss,$armor,$barrier,$motion,$signals,$charge,$status=1..11 | ForEach-Object { [int]$Matches[$_] }
    $tool=$item -in 'Wrench','Injector'
    $hold=$item -in 'Kite','Weaver'
    $dual=$item -in 'Mender','Swift'
    if($slot -ne [int]($tool -or $item -eq 'Incendiary') -or $motion -ne (1+2*[int]$dual) -or
        $fired -lt $minimum[$item] -or ($minimum[$item] -le 2 -and $fired -ne $minimum[$item]) -or
        ($hold -and ($charge -lt 2 -or $first -lt 58 -or $first -gt 65)) -or
        (!$hold -and ($first -lt 31 -or $first -gt 36)) -or
        ($item -in 'Tranquilizer','Flamethrower','Incendiary' -and !$status)){
        throw "Invalid $item slot, accepted count, cadence, handling or status"
    }
    if($tool){
        if($signals -ne 3 -or $spent -or $armor -or
           ($item -eq 'Wrench' -and ($loss -or $barrier -ne 25)) -or
           ($item -eq 'Injector' -and ($loss -ne -60 -or $barrier))){throw "Missing paired $item successes"}
    }elseif($spent -ne $fired -or $loss -le 0 -or $armor -le 0 -or $signals -or $barrier){
        throw "No funded impact for $item"
    }
}
$hook=@($record -cmatch 'RELAY_HOOK heldChat=0 freshRequests=1 released=1 swap=wheel$')
if($shared -and !$legacyShared -and $hook.Count -ne 1){throw 'Missing Warden hook and wheel input proof'}
@($complete[0])+$hook+$rows | Set-Content -LiteralPath "$dir\CrewProof.txt"
Write-Host "Verified $build PT$iteration $Batch owner HUD, trigger, motion and outcomes"
if($Batch -in 'Launch','Precision','Fire' -and (!$EncodeOnly -or $iteration -ge 95)){
    $barrels=& "$PSScriptRoot/ConfirmBarrelLaunch.ps1" -Log "$dir/Game.log" -Pack Relay
    $barrels|ConvertTo-Json -Depth 4|Set-Content "$dir/Barrels.json"
    Write-Host "Relay launches $($barrels.launches), maximum gap $($barrels.maxGapPx) px"
}
$folder=$marker[0].Directory.FullName
$frames=@(Get-ChildItem -LiteralPath $folder -Filter 'Frame*.png' -File|Sort-Object Name)
if($frames.Count -ne $count){throw "Expected $count frames. See $folder"}
for($i=0;$i -lt $frames.Count;++$i){
    if($frames[$i].Name -cne ('Frame{0:D4}.png' -f $i) -or $frames[$i].Length -lt 10000){throw "Invalid capture $i"}
}
$stamp=Get-Date -Format yyyyMMddHHmmssfff
$label="Relay$Batch"
$full=Join-Path $dir "ModArena-$label-$Tag-$stamp.mp4"
$phone=Join-Path $dir "Phone\ModArena-$label-$Tag-$stamp-Phone.mp4"
Write-Host "Private review. Retry encode with -EncodeOnly '$dir' -Batch $Batch"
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
if(!$KeepFrames -and !$EncodeOnly){
    foreach($frame in $frames){Remove-Item -LiteralPath $frame.FullName}
    Remove-Item -LiteralPath $full
    if($large){Remove-Item -LiteralPath $large}
}
Write-Output $phone
