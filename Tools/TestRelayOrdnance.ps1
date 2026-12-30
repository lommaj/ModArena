#requires -Version 7.4
# Exercise the owner's Frag handoff and the real Well grate in an isolated editor match.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME/Epic Games/UE_5.9",
    [string]$Stage="C:/MA-Work/Playtests158",
    [switch]$Capture,
    [switch]$Grip,
    [string]$CheckOnly
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
if((Get-Content "$root/Source/ModArena/UI/ArenaBuildLabel.h" -Raw) -cnotmatch 'TEXT\("PLAYTEST (\d+)"\)'){throw 'Missing marker'}
$pt=$Matches[1]
$module="$root/Binaries/Win64/UnrealEditor-ModArena.dll"
if($CheckOnly){
    $dir=(Resolve-Path -LiteralPath $CheckOnly).Path
}else{
    $id=Get-Date -Format yyyyMMddHHmmssfff
    $dir=(New-Item -ItemType Directory -Path "$Stage/PT$pt/Ordnance-$id").FullName
    Write-Output $dir
    (Get-FileHash $module).Hash|Set-Content "$dir/module.txt"
    $url='/Engine/Maps/Entry?game=/Script/ModArena.RelayMode?Arena=Well?Mode=CTF?Profile=Foundry?Target=2?TimeLimit=600?Front=Match'
    $launch=@("$root/ModArena.uproject",$url,'-game','-d3d12','-RenderOffscreen','-windowed','-ForceRes','-ResX=1280','-ResY=720',
        '-NoSplash','-NoLiveCoding','-nosound','-unattended','-nop4','-NoMessaging','-DisablePlugins=ModelContextProtocol',
        '-NoTrace','-NoTraceServer','-NoSteam','-MULTIHOME=127.0.0.1','-UseFixedTimeStep','-FPS=60','-NoTeamBots',
        '-RelayFilm','-RelayFilmUserDir','-RelayPass=Ordnance',"-RelayTake=$id","-UserDir=$dir","-AbsLog=$dir/Game.log")
    if($Capture){$launch+='-RelayOrdnanceCapture'}
    if($Grip){$launch+='-RelayGripProof'}
    & "$EngineRoot/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" @launch *> "$dir/stdout.txt"
    if($LASTEXITCODE){throw "Unreal exited $LASTEXITCODE. Check $dir/Game.log"}
}
if((Get-Content "$dir/module.txt") -cne (Get-FileHash $module).Hash){throw 'Editor changed'}
$log=Get-Content "$dir/Game.log" -Raw
if($log -match 'LogTemp: Error:|Ensure condition failed|Fatal error:|RELAYFILM failed' -or
    !$log.Contains("RELAYORD passed map=Well releases=3 expiry=1 disarms=2 breaches=1") -or
    !$log.Contains("RELAYORD build=v1.5.8   /   PLAYTEST $pt ")){
    (Select-String "$dir/Game.log" -Pattern 'RELAYFILM failed|LogTemp: Error:|RELAYORD build=').Line
    throw 'Incomplete ordnance run'
}
foreach($row in '0 role=3','1 role=4','2 role=7'){
    $role=$row[-1]
    if($log -notmatch "RELAYORD handoff role=$role cm=" -or
       $log -notmatch "RELAYORD case=$row fuse=4 bounce=1 expired=0 disarm=0 breach=0 loss=[1-9]\d* cleaned=1"){throw "Missing release $row"}
}
if([regex]::Matches($log,'HANDOFF shell=SM_Crew_Frag prime=1 ').Count -ne 3 -or
   $log -notmatch 'RELAYORD case=3 role=3 fuse=4 bounce=0 expired=1 disarm=0 breach=0 loss=[1-9]\d* cleaned=1'){
    throw 'Check held expiry and release'
}
$events=[regex]::Matches($log,'RELAY detpack (?:planted|disarmed|detonated) [^\r\n]+')
if($events.Count -ne 6){throw 'Expected three placements with independent outcomes'}
for($i=0;$i -lt 3;++$i){
    $fuse=@(20,50,5)[$i]
    $result=if($i -lt 2){'disarmed by=\d+ team=1'}else{'detonated team=0 breached=1'}
    if($events[2*$i].Value -notmatch "planted by=\d+ team=0 fuse=$fuse " -or
       $events[2*$i+1].Value -notmatch $result -or !$log.Contains("RELAYORD case=$($i+4) role=1 fuse=$fuse ")){
        throw "Check placement and outcome for $fuse"
    }
}
if($Grip -and !(Test-Path "$dir/Saved/FragGrip.json" -PathType Leaf)){throw 'Missing grip geometry'}
if($Capture){
    $seq=Get-ChildItem -LiteralPath "$dir/Saved" -Filter 'Frame????.png' -File|Sort-Object Name
    if($seq.Count -ne 150){throw 'Expected five seconds at 30 fps'}
    for($i=0;$i -lt 150;++$i){
        if(!$seq[$i].Length -or $seq[$i].Name -cne ('Frame{0:D4}.png' -f $i)){throw "Check capture $i"}
    }
}
"PASS PT$pt on Well. Three Frag handoffs, held expiry, two Courier disarms and a grate breach."
