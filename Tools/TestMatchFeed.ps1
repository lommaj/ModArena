#requires -Version 7.4
[CmdletBinding()]
param(
    [ValidateSet('CTF','FREEZE','SALTRUN')][string[]]$Modes=@('CTF','FREEZE','SALTRUN'),
    [switch]$Film,[switch]$Render,[switch]$Layout,[switch]$Competitive,
    [int]$Width=1440,[int]$Height=810,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9"
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$out=(New-Item -ItemType Directory -Path "$root\Saved\FeedTest\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
"Match feed evidence $out"
if($Film){New-Item -ItemType Directory -Force -Path "$root\Saved\FeedFilm"|Out-Null}
foreach($mode in $Modes){
    $game=if($mode -eq 'SALTRUN'){'SaltRunMode'}else{'ArenaMode'}
    $map=@{CTF='Sunlock';FREEZE='Foundry';SALTRUN='Saltworks'}[$mode]
    $url="/Engine/Maps/Entry?game=/Script/ModArena.$($game)?Arena=$($map)?Mode=$($mode)?Front=Match?Profile=Foundry?Target=5?TimeLimit=300"
    $log="$out\$mode.log"
    $argsList=@("$root\ModArena.uproject",$url,'-game','-MatchFeedProof','-UseFixedTimeStep','-FPS=30',
        '-nosound','-NoLiveCoding','-NoMessaging','-DisablePlugins=ModelContextProtocol','-unattended','-NoSplash','-nop4','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-MULTIHOME=127.0.0.1',"-UserDir=$out\$mode","-AbsLog=$log")
    if($mode -eq 'CTF'){$argsList+='-NoTeamBots'}
    if($Render -or $Film -or $Layout){$argsList+=@('-RenderOffscreen','-windowed',"-ResX=$Width","-ResY=$Height")}
    else{$argsList+=@('-nullrhi','-NoShaderCompile')}
    if($Layout){
        if($mode -ne 'CTF' -or $Film){throw 'Use -Modes CTF without -Film for layout checks.'}
        $argsList+='-FeedLayout'
    }
    if($Competitive){$argsList+='-CompetitiveProfile'}
    if($Film){$argsList+='-FeedFilm'}
    $start=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    foreach($arg in $argsList){$start.ArgumentList.Add($arg)}
    $p=[Diagnostics.Process]::Start($start)
    try{
        $p.BeginOutputReadLine()
        if(!$p.WaitForExit(240000)){$p.Kill($true);throw "Timeout in $log"}
        if($p.ExitCode){throw "Exit $($p.ExitCode) in $log"}
    }finally{$p.Dispose()}
    $text=Get-Content -LiteralPath $log -Raw
    if($text -match 'LogTemp: Error:|Fatal error|Ensure condition failed' -or
       $text -notmatch "FEED verified $mode step=\d+ serial=[1-9]\d*"){throw "Feed checks failed in $log"}
    "PASS $($Matches[0])"
    if($Layout){
        $size="$($Width)x$Height"
        $policy=[int]$Competitive.IsPresent
        $signals=@("FEED layout $size clock=05:00 target=FIRST TO 5 CAPTURES high=0 competitive=$policy score=0",
            "FEED pair $size height=", "FEED layout standings $size","FEED layout clean",
            "FEED layout $size clock=04:57 target=FIRST TO 5 CAPTURES high=1 competitive=$policy score=1")
        $from=0
        foreach($signal in $signals){
            $index=$text.IndexOf($signal,$from,[StringComparison]::Ordinal)
            if($index -lt 0){throw "Expected '$signal' in $log"}
            $from=$index+$signal.Length
        }
        # Check both sides in the first live HUD and follow the same flag
        # through possession, drop, countdown, capture and return to base.
        foreach($side in 0,1){
            if(!$text.Contains("FEED flag side=$side status=HOME task=TAKE ")){throw "Missing home flag $side in $log"}
        }
        $path=@("FEED F8 $size","FEED flag side=(?<id>[01]) status=YOU CARRY task=DELIVER TO BASE",
            'FEED layout standings','FEED flag side={side} status=DROPPED  /  [1-9][0-9]*s task=GRAB DROPPED FLAG',
            'FEED layout clean','FEED flag side={side} status=HOME task=TAKE ')
        $cursor=0
        $carried=''
        foreach($pattern in $path){
            $needle=$pattern.Replace('{side}',$carried)
            $match=([regex]$needle).Match($text,$cursor)
            if(!$match.Success){throw "Missing flag transition '$needle' in $log"}
            if($match.Groups['id'].Success){$carried=$match.Groups['id'].Value}
            $cursor=$match.Index+$match.Length
        }
        "PASS layout $size competitive=$policy standings clean contrast clock score F8 both-flags take drop countdown return"
    }
}
