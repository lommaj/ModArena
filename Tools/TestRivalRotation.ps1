#requires -Version 7.4
# A start permutation spreads access to existing routes. It cannot equalize
# route lengths, pickup strength, first scores or wins across physical lanes.
[CmdletBinding()]
param([switch]$Offline,[string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest

function Confirm-RivalRotation([string]$Text,[string]$Map,[int]$Seed,[int]$Count,[bool]$Observer,[bool]$Cycle){
    $first=[int](!$Observer)
    $laps=if($Cycle){$Count+1}else{1}
    $offset=if($Seed -eq 9371 -and $Count -eq 4){1}else{0}
    $expected=@(
        for($round=0;$round -lt $laps;++$round){
            for($i=0;$i -lt $Count;++$i){
                $startIndex=$first+(($offset+$i+$round)%$Count)
                "round=$round id=$(10001+$i) slot=$($first+$i) home=$startIndex"
            }
            "checked map=$Map round=$round seed=$Seed rivals=$Count human=$first"
        }
        'passed'
    )
    $seen=@([regex]::Matches($Text,'LogTemp: Display: RIVAL_ROTATION ([^\r\n]+)')|ForEach-Object {$_.Groups[1].Value})
    if(($seen -join '|') -cne ($expected -join '|') -or
       $Text -match 'LogTemp: Error:|Fatal error:|Ensure condition failed|MAPFALLBACK|MOD rejected'){
        throw "Wrong start, roster or round sequence on $Map seed $Seed"
    }
}

if($Offline){
    # Independent examples for the validator. Never create a game report here.
    $rows=@(
        'round=0 id=10001 slot=1 home=1','round=0 id=10002 slot=2 home=2',
        'checked map=PumpHouse round=0 seed=7919 rivals=2 human=1',
        'round=1 id=10001 slot=1 home=2','round=1 id=10002 slot=2 home=1',
        'checked map=PumpHouse round=1 seed=7919 rivals=2 human=1',
        'round=2 id=10001 slot=1 home=1','round=2 id=10002 slot=2 home=2',
        'checked map=PumpHouse round=2 seed=7919 rivals=2 human=1','passed'
    )
    $sample=($rows|ForEach-Object {"LogTemp: Display: RIVAL_ROTATION $_"}) -join [Environment]::NewLine
    Confirm-RivalRotation $sample PumpHouse 7919 2 $false $true
    foreach($bad in @($sample.Replace('home=1','home=0'),$sample.Replace('id=10002','id=10001'),
       $sample.Replace('home=2','home=1'),$sample.Replace('round=2','round=0'),$sample.Replace('passed','failed'))){
        $caught=$false
        try{Confirm-RivalRotation $bad PumpHouse 7919 2 $false $true}catch{$caught=$true}
        if(!$caught){throw 'Invalid example accepted'}
    }
    'PASS offline report validator, one complete rotation and five refusals. Unreal was not run.'
    return
}

$root=Split-Path $PSScriptRoot -Parent
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$dll="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$hash=(Get-FileHash -LiteralPath $dll).Hash
$folder=(New-Item -ItemType Directory -Path "$root\Saved\RivalRotation\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
Write-Host "Evidence $folder"

function Invoke-RivalRotation([string]$Kind,[string]$Map,[int]$Seed,[int]$Count=4){
    $dir=(New-Item -ItemType Directory -Path "$folder\$Kind-$Map-$Seed").FullName
    $log="$dir\Game.log"
    $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Mode=DM?Front=Match?Arena=$($Map)?BotSlots=$Count"
    $opts=@("$root\ModArena.uproject",$url,'-game','-nullrhi','-NoShaderCompile','-NoLiveCoding','-NoMessaging',
        '-DisablePlugins=ModelContextProtocol','-MULTIHOME=127.0.0.1','-NoTrace','-NoTraceServer','-nosound','-NoSplash','-unattended','-nop4',
        '-UseFixedTimeStep','-FPS=60','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        "-BotSeed=$Seed","-UserDir=$dir","-AbsLog=$log")
    if($Kind -eq 'Units'){
        $opts+=@('-ExecCmds=Automation RunTests ModArena.AI.RivalRotation','-TestExit=Automation Test Queue Empty')
    }else{
        $opts+='-RivalRotationProof'
        if($Kind -eq 'Observer'){$opts+='-ActiveBotMatch'}
        if($Kind -eq 'Cycle'){$opts+='-RotationCycle'}
    }
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    foreach($arg in $opts){$start.ArgumentList.Add($arg)}
    $process=[Diagnostics.Process]::Start($start)
    try{
        $process.BeginOutputReadLine()
        # Observe only this standalone child. Stock Development editor builds
        # may bind a Trace diagnostic port even with -NoTraceServer.
        $timer=[Diagnostics.Stopwatch]::StartNew()
        $bindings=[Collections.Generic.HashSet[string]]::new()
        $samples=0
        while(!$process.WaitForExit(450)){
            if($timer.Elapsed.TotalSeconds -gt 180){throw "Timed out in $log"}
            & "$env:SystemRoot\System32\netstat.exe" -ano | Where-Object {
                $_ -match "\s$($process.Id)\s*$" -and $_ -match '^\s*(?:TCP\s+.*LISTENING|UDP\s+)'
            } | ForEach-Object {[void]$bindings.Add($_.Trim())}
            if($LASTEXITCODE){throw "Unable to check editor bindings in $dir"}
            ++$samples
        }
        @("pid=$($process.Id) samples=$samples";$bindings) | Set-Content "$dir\Bindings.txt"
        $text=Get-Content -LiteralPath $log -Raw
        if($process.ExitCode -ne 0 -or (Get-FileHash -LiteralPath $dll).Hash -ne $hash){throw "Editor failed or changed in $log"}
        foreach($entry in $bindings){
            if($entry -match '^TCP\s+0\.0\.0\.0:(\d+)\s' -and $text -match "Control listening on port $($Matches[1])\b"){continue}
            throw "Unexpected editor binding $entry in $log"
        }
        if($Kind -eq 'Units'){
            if($text -notmatch 'Result=\{Success\}.*RivalRotation' -or $text -match 'Result=\{Fail|Fatal error:|Ensure condition failed'){
                throw "Missing automation pass in $log"
            }
        }else{
            Confirm-RivalRotation $text $Map $Seed $Count ($Kind -eq 'Observer') ($Kind -eq 'Cycle')
        }
        "PASS $Kind $Map seed=$Seed"
    }finally{
        if(!$process.HasExited){$process.Kill($true);[void]$process.WaitForExit(10000)}
        $process.Dispose()
    }
}

Invoke-RivalRotation Units PumpHouse 7919
Invoke-RivalRotation Cycle PumpHouse 7919
Invoke-RivalRotation Cycle PumpHouse 9371
Invoke-RivalRotation Observer Foundry 7919
Invoke-RivalRotation Observer Spillway 9371
Invoke-RivalRotation Duel Foundry 9371 1
