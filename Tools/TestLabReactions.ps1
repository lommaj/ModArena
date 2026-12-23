#requires -Version 7.4
# The default run replays the same five takes against both versions of the reaction.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [int]$Seed=7919,
    [ValidateSet('upperarm','lowerarm','spine_03','thigh','calf')][string]$Bone,
    [ValidateSet('l','r')][string]$Side='l',
    [ValidatePattern('^((upperarm|lowerarm|thigh|calf)_[lr]|spine_03)$')][string]$Follow,
    [ValidateCount(3,3)][double[]]$Point,
    [ValidateCount(3,3)][double[]]$Travel=@(1,.21,.1),
    [ValidateRange(0.01,1)][double]$Impulse=.85,
    [ValidateRange(1,8)][int]$Count=1,
    [ValidateRange(0,3)][double]$Delay=.4,
    [ValidateRange(.05,2)][double]$Gap=.23,
    [switch]$Run,[switch]$Slow,[switch]$Swing,
    [switch]$Film,[string]$PhoneDirectory,
    [string]$FFmpeg='ffmpeg.exe'
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
if(!$Bone -and ($PSBoundParameters.Keys|Where-Object {$_ -in 'Side','Follow','Point','Travel','Impulse','Count','Delay','Gap','Run','Slow','Swing'})){
    throw 'Choose -Bone for a custom impact. Omit all impact options for the five-take suite.'
}
if($Follow -and $Count -lt 2){throw 'Choose at least two impacts with -Follow.'}
if($Film -and $Bone){throw 'The comparison film uses the matched suite. Run custom probes without -Film.'}
if($Film -and !$PhoneDirectory){throw 'Set -PhoneDirectory to the local review folder.'}
if($Film -and !(Get-Command $FFmpeg -ErrorAction SilentlyContinue)){$FFmpeg='C:\Program Files\Virtual Desktop Streamer\ffmpeg.exe'}
$dir=(New-Item -ItemType Directory -Path "$root\Saved\ReactionTests\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
"Evidence $dir"
$frames=@()
foreach($version in 'Legacy','Current'){
    $log="$dir\$version.log"
    $argsList=@("$root\ModArena.uproject",'/Engine/Maps/Entry?game=/Script/ModArena.GoreLab',
        '-game','-unattended','-nop4','-NoSplash','-NoSteam','-NoLiveCoding','-NoMessaging','-nosound','-MULTIHOME=127.0.0.1',
        '-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-UseFixedTimeStep','-FPS=30','-ReactionReplay',"-ReactionSeed=$Seed", "-AbsLog=$log")
    if($version -eq 'Legacy'){$argsList+='-NoArenaReactions'}
    if($Film){$argsList+=@('-ReactionFilm','-RenderOffscreen','-windowed','-ResX=480','-ResY=600')}
    else{$argsList+=@('-nullrhi','-NoShaderCompile')}
    if(!$Bone){$argsList+='-ReactionSuite'}
    else{
        $argsList+=@("-ReactionBone=$Bone","-ReactionSide=$Side","-ReactionCount=$Count","-ReactionDelay=$Delay",
            "-ReactionTravel=$($Travel -join ',')","-ReactionImpulse=$Impulse","-ReactionGap=$Gap")
        if($Point){$argsList+="-ReactionPoint=$($Point -join ',')"}
        if($Follow){$argsList+="-ReactionFollow=$Follow"}
        if($Run){$argsList+='-ReactionRun'}
        if($Slow){$argsList+='-ReactionSlow'}
        if($Swing){$argsList+='-ReactionSwing'}
    }
    $launch=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
    $launch.WindowStyle='Hidden'
    $launch.UseShellExecute=$false
    $launch.CreateNoWindow=$true
    $launch.WorkingDirectory=$root
    $launch.RedirectStandardOutput=$true
    foreach($a in $argsList){$launch.ArgumentList.Add($a)}
    $p=[Diagnostics.Process]::Start($launch)
    try{
        $p.BeginOutputReadLine()
        if(!$p.WaitForExit(300000)){$p.Kill();throw "Timeout $log"}
        $frameRoot="$root\Saved\Reactions\$($p.Id)"
        $result=Get-Content -LiteralPath $log -Raw
        $expected=if($Bone){"takes=1 frames=\d+"}else{'takes=5 frames=546'}
        $legacy=[int]($version -eq 'Legacy')
        if($p.ExitCode -or $result -match 'Fatal error|Ensure condition failed|Error: REACTION' -or
           $result -notmatch "REACTION complete $expected legacy=$legacy"){throw "Failed $version impact replay. See $log"}
        $shots=[regex]::Matches($result,'REACTION contact=([^\r\n]+)')
        if($shots.Count -ne $(if($Bone){$Count}else{8}) -or
            @($shots|Where-Object {$_.Value -notlike "*legacyBlend=$(if($legacy){'0.80'}else{'0.00'})*"}).Count){
            throw "Incorrect contact count or partial physics blend in $log"
        }
        ($result -split '\r?\n'|Where-Object {$_ -match 'REACTION (contact|result|take)='}) |Set-Content "$dir/$version.txt"
        if($Film){
            if(@(Get-ChildItem -LiteralPath $frameRoot -File -Filter 'Frame????.png').Count -ne 546){throw "Incomplete render $frameRoot"}
            $frames+=$frameRoot
        }
        "PASS $version $($shots.Count) contacts"
    }finally{$p.Dispose()}
}
if(!$Film){return}
$font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
$filters=@('hstack=inputs=2','pad=960:730:0:64:color=0x0c141f',
    'drawbox=x=479:y=64:w=2:h=600:color=0x0c141f:t=fill',
    "drawtext=$($font):text='1.4.1   /   BEFORE':fontsize=26:fontcolor=0xb3c7d4:x=30:y=18",
    "drawtext=$($font):text='1.5.1   /   AFTER':fontsize=26:fontcolor=0x62e5ca:x=510:y=18")
$titles='Forearm hit    /    Game speed','Running    /    Two hits at half speed','Leg hit    /    Game speed','Interrupted recovery    /    Half speed','Step and brace    /    Game speed'
$edges=0,78,186,276,456,546
foreach($i in 0..4){
    $filters+="drawtext=$($font):text='$($titles[$i])':fontsize=29:fontcolor=white:x=(w-tw)/2:y=680:enable='between(n,$($edges[$i]),$($edges[$i+1]-1))'"
}
$movie="$dir\ModArena-Impact-Recovery.mp4"
$encoders=& $FFmpeg -hide_banner -encoders 2>&1|Out-String
$codec=if($encoders -match 'libx264 '){@('-c:v','libx264','-crf','18')}else{@('-c:v','libopenh264','-b:v','4000k')}
& $FFmpeg -n -hide_banner -loglevel error -framerate 30 -i "$($frames[0])\Frame%04d.png" -framerate 30 -i "$($frames[1])\Frame%04d.png" -filter_complex ($filters -join ',') @codec -an -pix_fmt yuv420p -movflags +faststart $movie
if($LASTEXITCODE){throw 'Comparison encode failed'}
& "$PSScriptRoot/ExportPhonePreview.ps1" -Source $movie -Directory $PhoneDirectory -FFmpeg $FFmpeg
foreach($frameRoot in $frames){
    foreach($i in 0..545){Remove-Item -LiteralPath (Join-Path $frameRoot ('Frame{0:D4}.png' -f $i))}
}
Remove-Item -LiteralPath $movie
