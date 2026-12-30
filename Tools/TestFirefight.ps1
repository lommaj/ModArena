#requires -Version 7.4
# Offline editor match with real Pulse input. -Variations shows three
# light leg steps and three upper-body hits in one 15-second exchange.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PhoneDirectory,
    [string]$StageDirectory='C:\MA-Work\Review150',
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$FFmpeg='ffmpeg.exe',
    [switch]$Aftermath,
    [switch]$FallStudy,
    [switch]$Crossfire,
    [switch]$Variations,
    [switch]$CheckOnly,
    [switch]$EncodeOnly
)
$ErrorActionPreference='Stop'
if($CheckOnly -and $EncodeOnly){throw 'Choose check or encode'}
if($Variations -and $Crossfire){throw 'Choose Crossfire or Variations'}
if($Aftermath -and ($Crossfire -or $Variations)){throw 'Choose a single match fixture'}
if($FallStudy -and ($Aftermath -or $Crossfire -or $Variations)){throw 'Choose a single match fixture'}
$frameCount=if($Aftermath){240}elseif($Variations -or $FallStudy){450}elseif($Crossfire){600}else{384}
$root=Split-Path -Parent $PSScriptRoot
if($FFmpeg -eq 'ffmpeg.exe' -and !(Get-Command $FFmpeg -ErrorAction SilentlyContinue)){
    $FFmpeg='C:\Program Files\Virtual Desktop Streamer\ffmpeg.exe'
}
$ff=(Get-Command $FFmpeg -CommandType Application).Source
$probe=Join-Path (Split-Path $ff -Parent) 'ffprobe.exe'
foreach($file in $probe,'C:\Windows\Fonts\segoeuib.ttf'){
    if(!(Test-Path -LiteralPath $file -PathType Leaf)){throw "Missing $file"}
}
$base=(New-Item -ItemType Directory -Force -Path $StageDirectory).FullName
if($EncodeOnly){
    $dir=Get-ChildItem -LiteralPath $base -Directory -Filter 'Firefight-*' |
        Where-Object {$_.Name -match '^Firefight-\d{17}-\d+$' -and !$_.LinkType -and
            (Test-Path -LiteralPath "$($_.FullName)\verified.txt") -and
            (Test-Path -LiteralPath "$($_.FullName)\Frame$('{0:D4}' -f ($frameCount-1)).png") -and
            ((Get-Content -LiteralPath "$($_.FullName)\verified.txt" -Tail 1) -match "^PASS frames=$frameCount ") -and
            (((Get-Content -LiteralPath "$($_.FullName)\verified.txt" -Tail 1) -match 'ordinary=5') -eq [bool]$FallStudy)} |
        Sort-Object Name -Descending | Select-Object -First 1 -ExpandProperty FullName
    if(!$dir){throw 'No completed firefight awaiting encoding.'}
}else{
    $dir=(New-Item -ItemType Directory -Path "$base\Firefight-$(Get-Date -Format yyyyMMddHHmmssfff)-$PID").FullName
    "Evidence $dir"
    $url='/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Front=Match?Mode=CTF?Arena=Foundry?Profile=Foundry?Practice=0?Target=3?TimeLimit=600?Switches=0'
    $launch=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
    $launch.WorkingDirectory=$root
    $launch.UseShellExecute=$false
    $launch.WindowStyle='Hidden'
    $launch.CreateNoWindow=$true
    $launch.RedirectStandardOutput=$true
    $launch.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
    foreach($a in @("$root\ModArena.uproject",$url,'-game','-RenderOffscreen','-windowed','-ResX=1024','-ResY=768',
        '-NoSplash','-NoLiveCoding','-nosound','-unattended','-nop4','-NoMessaging','-NoSteam','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-MULTIHOME=127.0.0.1','-UseFixedTimeStep','-FPS=60','-FixedSeed','-NoTeamBots','-FirefightProof',
        "-FirefightOutput=$dir","-UserDir=$dir\User","-AbsLog=$dir\Game.log")){
        $launch.ArgumentList.Add($a)
    }
    if($Aftermath){$launch.ArgumentList.Add('-FirefightAftermath')}
    if($FallStudy){$launch.ArgumentList.Add('-FallStudy')}
    if($Crossfire){$launch.ArgumentList.Add('-Crossfire')}
    if($Variations){$launch.ArgumentList.Add('-FirefightVariations')}
    if($CheckOnly){$launch.ArgumentList.Add('-CheckFirefight')}
    $proc=[Diagnostics.Process]::Start($launch)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit(360000)){$proc.Kill($true);throw "Timed out. See $dir\Game.log"}
        if($proc.ExitCode){throw "Capture failed. See $dir\Game.log"}
    }finally{$proc.Dispose()}
}
if(!(Test-Path -LiteralPath "$dir\verified.txt")){
    throw "No verified firefight. See $dir\Game.log"
}
$checks=@(Get-Content -LiteralPath "$dir\verified.txt")
if(!$FallStudy -and !$Aftermath -and !$Variations){
    $prefix=if($Crossfire){'^opening '}else{'^PASS frames=384 playerHP=90 opponentHP=60 speed=\d+\.\d+ '}
    $opening=@($checks | Where-Object {$_ -match $prefix})
    $response='guard=([\d.]+) step=([\d.]+) knee=0\.000 collapse=0\.000 dropCm=([\d.]+) followCm=([\d.]+) finalCm=(-?[\d.]+)$'
    if($opening.Count -ne 1 -or $opening[0] -notmatch ($prefix+$response) -or
       [double]$Matches[1] -lt .05 -or [double]$Matches[2] -le .5 -or [double]$Matches[2] -gt 1 -or
       [double]$Matches[3] -lt 12 -or [double]$Matches[3] -ge 22 -or [double]$Matches[4] -le 1 -or
       [Math]::Abs([double]$Matches[5]) -gt 6){throw "Incomplete light-hit opening in $dir"}
}
if($FallStudy){
    if($checks.Count -ne 8 -or $checks[-1] -ne 'PASS frames=450 ordinary=5'){throw 'Missing fall cases'}
    if($checks[0] -notmatch '^followup ageMs=100\.0 drivesBefore=(\d+) drivesAfter=(\d+) hits=1$' -or
       [int]$Matches[1] -lt 3 -or $Matches[1] -ne $Matches[2]){throw 'Missing intact follow-up at 100 ms'}
    foreach($i in 0..4){
        if($checks[$i+1] -notmatch "^case=$i active=[1-9]\d* release=\d+\.\d+ .* drives=0 surface=([01]) " -or
           ($i -eq 4 -and $Matches[1] -ne '1')){throw "Invalid fall or failed control release in case $i"}
    }
    if($checks[6] -notmatch '^wall startGap=\d+\.\d+ closestWrist=(\d+\.\d+)$' -or
       [double]$Matches[1] -gt 15){throw 'Missing wall brace'}
}elseif($Variations){
    if($checks.Count -ne 7 -or $checks[-1] -notmatch '^PASS frames=450 playerHP=\d+ returns=[3-6] steps=3 legDeckIds=3 flinches=3$'){
        throw "Missing variations checks in $dir"
    }
    $legDeckIds=@()
    $flinches=@()
    for($round=0;$round -lt 3;$round++){
        $serial=$round+1
        $health=100-10*$serial
        $leg=300*$round+32
        $upper=300*$round+194
        if($checks[2*$round] -notmatch "^frame=$leg leg serial=$serial region=[23] hp=$health strength=39 upper=([012]) step=([\d.]+) knee=0\.000 dropCm=([\d.]+) finalCm=(-?[\d.]+)$"){
            throw "Invalid leg evidence in $dir"
        }
        $legDeckIds+=$Matches[1]
        if([double]$Matches[2] -le 0.5 -or [double]$Matches[2] -gt 1 -or [double]$Matches[3] -lt 12 -or
           [double]$Matches[3] -ge 22 -or [Math]::Abs([double]$Matches[4]) -gt 6){throw 'Incomplete light step or recovery'}
        $zone=if($round -eq 1){'5'}else{'[01]'}
        if($checks[2*$round+1] -notmatch "^frame=$upper upper serial=$serial region=$zone hp=$health upper=([012]) guard=[\d.]+ turnDeg=[\d.]+$"){
            throw "Invalid arm or torso evidence in $dir"
        }
        $flinches+=$Matches[1]
    }
    if(($legDeckIds|Sort-Object) -join '' -ne '012' -or
       ($flinches|Sort-Object) -join '' -ne '012'){throw "Repeated response in $dir"}
}elseif($Aftermath){
    if($checks[-1] -notmatch '^PASS frames=240 killFrame=\d+ contacts=\d+ detached=[1-9]\d* dropCm=[\d.]+ liveCm=[\d.]+ firstMs=[\d.]+ peakKick=[\d.]+ frags=1 respawnHP=100$'){
        throw "Missing aftermath checks in $dir"
    }
}elseif($Crossfire){
    if($checks[-1] -notmatch '^PASS frames=600 playerHP=\d+ eliminations=2 returns=\d+ bursts=\d+$'){
        throw "Missing crossfire checks in $dir"
    }
}elseif($checks.Count -ne 6 -or $checks[-1] -notmatch '^PASS frames=384 playerHP=90 opponentHP=60 '){
    throw "Unexpected match result in $dir\verified.txt"
}
$checks
if($FallStudy -and $CheckOnly){return}
if($CheckOnly){
    # This run is telemetry only. Exercise the actual hit renderer, including
    # return shots near the local camera, without collecting any image files.
    . "$PSScriptRoot/AssertBallisticContacts.ps1"
    $trace=Get-Content -Raw -LiteralPath "$dir\Game.log"
    if(!(Test-BallisticContactFormat $trace)){throw 'No ballistic contact evidence'}
    $actions=if($Crossfire){'pulse','burst'}else{'pulse'}
    $summary=foreach($action in $actions){
        $contacts=[regex]::Matches($trace,"PULSE_CONTACT action=$action chips=0 delay=[\d.]+ surface=1 first=1").Count
        if($contacts -lt 1){throw "No confirmed body hits for $action"}
        "$action body hits without surface debris = $contacts"
    }
    if($trace -match 'Failed to compile Material.*M_SK_|LogShaderCompilers: Error:'){throw 'Roster material compile failure'}
    $summary|Tee-Object -FilePath "$dir\ballistics.txt"
    return
}
$frames=@(Get-ChildItem -LiteralPath $dir -File -Filter 'Frame????.png'|Sort-Object Name)
if($frames.Count -ne $frameCount){throw "Expected $frameCount frames in $dir"}
for($i=0;$i -lt $frames.Count;$i++){
    $frame=$frames[$i]
    if($frame.Name -cne ('Frame{0:D4}.png' -f $i) -or $frame.Length -lt 10000 -or
       $frame.LinkType -or $frame.DirectoryName -cne $dir){throw "Invalid gameplay frame $i"}
}

# The same uninterrupted 60 Hz take plays once at normal speed and once
# at half speed. Use only captured samples, with no frame interpolation.
$font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
$filter="[0:v]select='not(mod(n,2))',setpts=N/(30*TB)[live];[live][1:v]concat=n=2:v=1:a=0,"
$filter+="pad=iw:ih+70:0:70:color=0x0c141f,drawbox=x=24:y=19:w=6:h=32:color=0x72e8cb:t=fill,"
$filter+="drawtext=$($font):text='FOUNDRY    /    PULSE':fontsize=30:fontcolor=white:x=48:y=(70-th)/2,"
$filter+="drawtext=$($font):text='GAME SPEED':fontsize=29:fontcolor=0x72e8cb:x=w-tw-26:y=(70-th)/2:enable='lt(n,192)',"
$filter+="drawtext=$($font):text='HALF SPEED':fontsize=29:fontcolor=0xf3c683:x=w-tw-26:y=(70-th)/2:enable='gte(n,192)'"
$name=if($FallStudy){'FallStudy'}elseif($Aftermath){'Aftermath'}elseif($Variations){'Variations'}elseif($Crossfire){'Crossfire'}else{'Firefight'}
$version=(Select-String -LiteralPath "$root/Config/DefaultGame.ini" -Pattern '^ProjectVersion=([0-9.]+)$').Matches.Groups[1].Value
$iteration=(Select-String -LiteralPath "$root/Source/ModArena/UI/ArenaBuildLabel.h" -Pattern 'PLAYTEST ([0-9]+)').Matches.Groups[1].Value
if(!$version -or !$iteration){throw 'Missing game version or playtest number'}
$id="v$($version.Replace('.',''))-Playtest$iteration"
$movie=Join-Path $dir "ModArena-$name-$id-$(Get-Date -Format yyyyMMdd-HHmmss).mp4"
$encoders=& $ff -hide_banner -encoders 2>&1 | Out-String
$codec=if($encoders -match 'libx264 '){@('-c:v','libx264','-crf','17')}else{@('-c:v','libopenh264','-b:v','5500k')}
$inputFrames=@('-framerate','30','-i',"$dir\Frame%04d.png")
if($FallStudy){
    $titles='Shoulder hit','Sprint at 8.2 m/s','Interrupted knee drop','Airborne hit','Bracing near a wall'
    $labels=foreach($i in 0..4){
        "drawtext=${font}:text='$($titles[$i])':fontsize=28:fontcolor=white:x=32:y=19:enable='between(n,$($i*90),$($i*90+89))'"
    }
    $study="pad=iw:ih+64:0:64:color=0x101921,"+($labels -join ',')
    & $ff -n -hide_banner -loglevel error @inputFrames -vf $study @codec -an -pix_fmt yuv420p -movflags +faststart $movie
}elseif($Aftermath -or $Crossfire -or $Variations){
    # Alternate frames of the fixed 60 Hz match, in real time with the gameplay HUD.
    & $ff -n -hide_banner -loglevel error @inputFrames @codec -an -pix_fmt yuv420p -movflags +faststart $movie
}else{
    & $ff -n -hide_banner -loglevel error @inputFrames @inputFrames -filter_complex $filter -r 30 @codec -an -pix_fmt yuv420p -movflags +faststart $movie
}
if($LASTEXITCODE){throw 'Encoding failed. Retry with -EncodeOnly.'}
$video=(& $probe -v error -select_streams v:0 -count_frames -show_entries stream=nb_read_frames,duration -of json $movie|ConvertFrom-Json).streams[0]
$expected=if($FallStudy -or $Aftermath -or $Crossfire -or $Variations){$frameCount}else{576}
if($LASTEXITCODE -or $video.nb_read_frames -ne $expected -or [math]::Abs([double]$video.duration-$expected/30) -gt .02){
    throw "Invalid review timing. Keep frames for -EncodeOnly in $dir."
}
& "$PSScriptRoot/ExportPhonePreview.ps1" -Source $movie -Directory $PhoneDirectory -FFmpeg $ff
# Preserve the match evidence, removing just this take's verified source media.
foreach($frame in $frames){Remove-Item -LiteralPath $frame.FullName}
Remove-Item -LiteralPath $movie
