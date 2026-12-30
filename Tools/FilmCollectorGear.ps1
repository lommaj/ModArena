#requires -Version 7.4
# Render the real Circuit pad, the Duet dropped on death and the replenished pad.
[CmdletBinding()]
param(
    [ValidateSet('Vault','Chorus','Wisp')][string]$Weapon='Vault',
    [string]$Stage='C:\MA-Work\Reels',
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$FFmpeg='C:\Program Files\Virtual Desktop Streamer\ffmpeg.exe',
    [string]$CheckOnly,
    [switch]$KeepFrames
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=Split-Path $PSScriptRoot -Parent
$slot,$ammo,$model=switch($Weapon){
    'Vault' {2,24,'SM_Vault158'}
    'Chorus' {3,45,'SM_Chorus158'}
    'Wisp' {7,16,'SM_Wisp158'}
}
$key=$slot+1
$module="$root/Binaries/Win64/UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $module).Hash
$dir=if($CheckOnly){(Resolve-Path -LiteralPath $CheckOnly).Path}else{
    (New-Item -ItemType Directory -Path "$Stage\Collector-$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
}
Write-Host "Collector evidence $dir"
if(!$CheckOnly){
    $sha | Set-Content -LiteralPath "$dir/module.txt"
    $env:UE_SKIP_UBT_SDK_SETUP='1'
    $url='/Engine/Maps/Entry?game=/Script/ModArena.CircuitMode?Arena=PumpHouse?Mode=DM?Front=Match?Profile=Foundry?TimeLimit=0?BotSlots=0'
    $opts=@("$root/ModArena.uproject",$url,'-game','-RenderOffscreen','-windowed','-ForceRes','-ResX=1280','-ResY=720',
        '-NoLiveCoding','-NoSplash','-nosound','-unattended','-nop4','-NoSteam','-NoMessaging','-MULTIHOME=127.0.0.1',
        '-DisablePlugins=ModelContextProtocol','-UseFixedTimeStep','-FPS=60','-FixedSeed','-NoTrace','-NoTraceServer','-d3d12',
        '-CollectorReel',"-CollectorKey=$key","-CollectorDir=$dir","-UserDir=$dir","-AbsLog=$dir\Game.log")
    & "$EngineRoot/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" @opts *> "$dir/stdout.txt"
    if($LASTEXITCODE){throw "Editor exit $LASTEXITCODE"}
}
if((Get-Content -LiteralPath "$dir/module.txt") -cne $sha -or (Get-FileHash $module).Hash -cne $sha){throw 'Editor changed'}
$log=Get-Content -LiteralPath "$dir/Game.log" -Raw
if($log -notmatch "COLLECTOR_REEL start key=$key map=PumpHouse " -or
   $log -notmatch 'COLLECTOR_REEL finish frames=360 reason=complete\b' -or
   $log -match 'Fatal error:|Ensure condition failed|COLLECTOR_REEL fail' -or
   $log -notmatch ("(?s)COLLECTOR_REEL got stage=pad slot=$slot ammo=$ammo dual=0 hidden=1 life=(?<first>\d+)\b.*"+
       "COLLECTOR_REEL death held=$model drop=SM_Duet158 same=0 deaths=1 life=\k<first> respawn=(?<next>\d+)\b.*"+
       'COLLECTOR_REEL got stage=drop slot=0 ammo=-1 dual=1 hidden=1 life=\k<next>\b.*'+
       "COLLECTOR_REEL refill slot=$slot elapsed=(?<wait>\d+\.\d+).*"+
       "COLLECTOR_REEL got stage=refill slot=$slot ammo=$ammo dual=1 hidden=1 life=\k<next>\b")){
    throw "Missing $Weapon acquisition, Duet death drop or $Weapon replenishment"
}
if([int]$Matches.next -ne 2+[int]$Matches.first -or [double]$Matches.wait -lt 11.98){
    throw 'Unexpected inventory life or refill timing'
}
$centers=[regex]::Matches($log,'COLLECTOR_REEL center stage=(pad|refill) player=(\d) [^\r\n]+ drift=(\d+\.\d+)')
if($centers.Count -ne 3){throw 'Missing player, pad or refill center'}
for($i=0;$i -lt 3;++$i){
    $g=$centers[$i].Groups
    if($g[1].Value -cne @('pad','pad','refill')[$i] -or [int]$g[2].Value -ne [int]($i -eq 0) -or
       [double]$g[3].Value -gt $(if($Weapon -eq 'Vault'){2.5}else{.03})){throw "Unexpected pickup center $i"}
}
foreach($stageName in 'pad','refill'){
    if($log -notmatch "COLLECTOR_REEL isolated stage=$stageName hp=(\d+) powers=(\d+)" -or
       [int]$Matches[1] -le 0 -or ($Weapon -eq 'Wisp' -and !([int]$Matches[2] -band 4))){
        throw "Unverified health or power-ups at $stageName"
    }
}
$views=[regex]::Matches($log,'COLLECTOR_REEL player n=(\d+) visible=(\d) clear=(\d) projected=(\d) [^\r\n]+ stock=(\d+) action=(\d+) [^\r\n]+ engine=(\d+)')
if($views.Count -ne 120 -or $views[-1].Index -gt $log.IndexOf('COLLECTOR_REEL frame f=0 ')){
    throw 'Missing first-person lead-in'
}
for($i=0;$i -lt $views.Count;++$i){
    $g=$views[$i].Groups
    if([int]$g[1].Value -ne $i -or [long]$g[7].Value -ne [long]$views[0].Groups[7].Value+$i){
        throw "Player view skipped a tick at $i"
    }
    if($i -ge 90 -and ($g[2].Value -ne '1' -or $g[3].Value -ne '1' -or $g[4].Value -ne '1' -or
        [int]$g[5].Value -lt 1024 -or [int]$g[6].Value -lt 1024)){throw "Player view blurred or obscured at $i"}
}
$playerHash=(Get-FileHash -LiteralPath "$dir/player.png").Hash
$rows=[regex]::Matches($log,'COLLECTOR_REEL frame (.+)')
if($rows.Count -ne 360){throw "Incomplete sequence: $($rows.Count)"}
$width=65536
for($i=0;$i -lt 360;++$i){
    $r=@{}
    foreach($pair in $rows[$i].Groups[1].Value.Trim().Split(' ')){
        $k,$v=$pair.Split('=',2)
        $r.Add($k,$v)
    }
    $stageName=@('pad','drop','refill')[[math]::Floor($i/120)]
    $mesh=if($stageName -eq 'drop'){'SM_Duet158'}else{$model}
    $shown=[int](($i%120) -lt 100)
    if([int]$r.f -ne $i -or [int]$r.n -ne $i%120 -or $r.stage -cne $stageName -or [int]$r.visible -ne $shown){
        throw "Unexpected collector timing at $i"
    }
    if($i%120 -and ([long]$r.engine -ne $previousEngine+1 -or [math]::Abs([double]$r.t-$previousTime-1./60) -gt .0001)){
        throw "Skipped collector tick at $i"
    }
    $previousTime=[double]$r.t
    $previousEngine=[long]$r.engine
    if($shown){
        if($r.mesh -cne $mesh -or $r.action -cne "$($mesh)_Action" -or [int]$r.maps -ne 4 -or
           [int]$r.minWidth -lt 1024 -or [int]$r.clear -ne 1){throw "Incorrect collector assembly at $i"}
        $width=[math]::Min($width,[int]$r.minWidth)
    }
}
$master="$dir/collector.mov"
$phone="$dir/collector-Phone.mp4"
$film="$dir/collector.bgra"
if($CheckOnly){
    $saved=Get-Content "$dir/receipt.json" -Raw|ConvertFrom-Json
    if($saved.frames -ne 360 -or $saved.module -cne $sha -or $saved.minWidth -ne $width -or $saved.playerHash -cne $playerHash -or
       (Get-FileHash -LiteralPath $phone).Hash -cne $saved.phoneHash -or
       (Get-FileHash -LiteralPath "$dir/Game.log").Hash -cne $saved.logHash){throw 'Collector record mismatch'}
}else{
    if((Get-Item -LiteralPath $film).Length -ne 1280*720*4*360){throw 'Incorrect raw size'}
    & $FFmpeg -v error -n -f rawvideo -pixel_format bgra -video_size 1280x720 -framerate 60 -i $film -c:v png -threads 6 -an $master
    if($LASTEXITCODE){throw 'Encode failed'}
    $mobile=& "$PSScriptRoot/ExportPhonePreview.ps1" -Source $master -KeepResolution -Directory $dir -FFmpeg $FFmpeg
    if([math]::Abs($mobile.Seconds-6) -gt .02){throw 'Collector duration'}
}
& $FFmpeg -v error -xerror -i $phone -f null -
if($LASTEXITCODE -or (Get-Item $phone).Length -ge 3000000){throw 'Collector decode or file size'}
if(!$CheckOnly){
    [ordered]@{module=$sha;frames=360;minWidth=$width;playerHash=$playerHash;logHash=(Get-FileHash -LiteralPath "$dir/Game.log").Hash;
        phoneHash=(Get-FileHash -LiteralPath $phone).Hash}|ConvertTo-Json|Set-Content "$dir/receipt.json"
    if(!$KeepFrames){
        Remove-Item -LiteralPath $master
        Remove-Item -LiteralPath $film
    }
}
"PASS Circuit $Weapon pad, Duet drop, $Weapon refill. 300 visible and 60 empty samples. Min width $width."
