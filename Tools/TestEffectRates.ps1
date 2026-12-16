#requires -Version 7.4
# Independent fixed game ticks, not a GPU benchmark or a gameplay FPS cap.
[CmdletBinding()]
param(
    [ValidateSet(30,60,120,144,240,480)][int[]]$Rates=@(30,60,144,480),
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(25,300)][int]$WallSeconds=90,
    [ValidatePattern('^\d{8}-\d{6}-\d+\z')][string]$ReviewRun
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$all=@($Rates|Sort-Object -Unique)
if(!$all.Count){throw 'Supply at least one simulation rate'}

function Invoke-EffectCheck([int]$Hz,[string]$Dir){
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed during rate sweep'}
    $exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
    $url='/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Front=Match?Mode=DM?Arena=PumpHouse?Profile=Foundry?BotSlots=0?Practice=0?Target=3?TimeLimit=600?Switches=0'
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
    foreach($arg in @("$root\ModArena.uproject",$url,'-game','-nullrhi','-NoShaderCompile','-NoLiveCoding',
        '-NoSplash','-nosound','-unattended','-nop4','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-MULTIHOME=127.0.0.1','-NoMessaging','-EffectRateProof','-ActionAudioProof','-UseFixedTimeStep',
        "-FPS=$Hz",'-ArenaStats',"-UserDir=$Dir","-AbsLog=$Dir\Game.log")){
        $start.ArgumentList.Add($arg)
    }
    $proc=[Diagnostics.Process]::Start($start)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit($WallSeconds*1000)){$proc.Kill($true); throw "Timeout at $Hz Hz"}
        if($proc.ExitCode){throw "Editor exited with $($proc.ExitCode) at $Hz Hz"}
    }finally{$proc.Dispose()}
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed during test'}
}

function Confirm-EffectEvents($Rows,[int]$Hz,[double]$Range){
    $player=$Rows[3].actor
    if($player -lt 0 -or $player -ge 10001 -or $Range -lt 850 -or $Range -gt 920){throw 'Bad player or lane'}
    # Relative actor names allow UE to choose a different local player ID.
    $expected=@(
        'round.open/-/0','mod.active/-/3','rules.switches/-/0',
        'participant.join/P/-1','participant.spawn/P/1','participant.join/R/-1','participant.spawn/R/1',
        'pickup.gear/P/5','pickup.gear/P/2','pickup.gear/P/8',
        'gear.use/P/5','impact.damage/R/88','gear.use/P/2','impact.damage/R/12',
        'score.deaths/R/1','score.frags/P/1','participant.spawn/R/2','gear.use/P/8',
        'impact.damage/R/17','impact.damage/R/17','impact.damage/R/17','impact.damage/R/17',
        'impact.damage/R/17','impact.damage/R/15','score.deaths/R/2','score.frags/P/2',
        'participant.spawn/R/3','round.close/-/0'
    )
    if($Rows.Count -ne $expected.Count){throw "Expected $($expected.Count) events at $Hz Hz. Got $($Rows.Count)"}
    $ms=0
    for($i=0;$i -lt $Rows.Count;++$i){
        $e=$Rows[$i]
        $actor=if($e.actor -eq $player){'P'}elseif($e.actor -eq 10001){'R'}elseif($e.actor -eq -1){'-'}else{'?'}
        $key="$($e.event)/$actor/$($e.value)"
        if($key -cne $expected[$i] -or $e.ms -lt $ms -or $e.seq -ne $i+1 -or $e.version -ne 1 -or
           $e.session -cne $Rows[0].session -or $e.map -cne 'PumpHouse' -or $e.profile -cne 'FOUNDRY'){
            throw "Event $($i+1) at $Hz Hz. Expected $($expected[$i]), saw $key"
        }
        $ms=$e.ms
    }
    foreach($i in 13,14,15,24,25){
        if($Rows[$i].ms -ne $Rows[$i-1].ms){throw "Delayed immediate effect or score at event $($i+1)"}
    }
    # Match time increments once per frame. The effect advances at 120 game
    # steps per second and any endpoint is rounded to integer milliseconds.
    $frame=1000.0/$Hz
    $step=1000.0/120
    $vortex=$Rows[11].ms-$Rows[10].ms
    $expect=[Math]::Ceiling($Range*120/1750)*$step
    if([Math]::Abs($vortex-$expect) -gt $frame+$step+1){throw "Vortex travel $vortex ms at $Hz Hz"}
    $pulses=@()
    for($i=0;$i -lt 6;++$i){
        $offset=$Rows[18+$i].ms-$Rows[17].ms
        if([Math]::Abs($offset-(145+30*$i)*$step) -gt $frame+$step+1 -or
           ($i -and [Math]::Abs($offset-$pulses[-1]-250) -gt $frame+1)){
            throw "Eclipse pulse $($i+1) at $offset ms at $Hz Hz"
        }
        $pulses+=$offset
    }
    foreach($i in 16,26){
        if([Math]::Abs($Rows[$i].ms-$Rows[$i-1].ms-1200) -gt $frame+2){throw 'Unexpected respawn interval'}
    }
    [ordered]@{hz=$Hz;session=$Rows[0].session;events=$Rows.Count;lane=$Range;vortexMs=$vortex
        novaMs=$Rows[13].ms-$Rows[12].ms;eclipseMs=$pulses;points=$Rows[25].value}
}

function Read-EffectEvidence([int]$Hz,[string]$Dir){
    $log=Get-Content -LiteralPath "$Dir\Game.log" -Raw
    if($log -match 'EFFECT_RATE failed[^\r\n]*|LogTemp: Error:[^\r\n]*|Fatal error|Ensure condition failed|COLLECTOR procedural fallback'){
        throw "Runtime failure at $Hz Hz. $($Matches[0])"
    }
    $marker=[regex]::Matches($log,"EFFECT_RATE passed hz=$Hz range=([\d.]+) vortex=(\d+) eclipse=(\d+) field=(\d+) pulses=6\b")
    if($marker.Count -ne 1){throw "Missing timing or presentation proof at $Hz Hz"}
    $g=$marker[0].Groups
    $file=@(Get-ChildItem -LiteralPath $Dir -File -Recurse -Filter '*.jsonl')
    if($file.Count -ne 1){throw "Unexpected stats file count at $Hz Hz"}
    $rows=@(Get-Content -LiteralPath $file[0].FullName|ConvertFrom-Json)
    if($file[0].BaseName -cnotmatch '^[A-F0-9]{32}$' -or $file[0].BaseName -cne $rows[0].session -or
       !$log.Contains("STATS finished events=$($rows.Count) dropped=0")){throw "Incomplete stats at $Hz Hz"}
    $result=Confirm-EffectEvents $rows $Hz ([double]$g[1].Value)
    $sounds=[regex]::Matches($log,'ACTION_SOUND source=(\d+) local=(\d+) action=(\w+) alt=(\d+) samples=(\d+)')
    if($sounds.Count -ne 3){throw 'Expected exactly three accepted sounds'}
    for($i=0;$i -lt 3;++$i){
        $sound=$sounds[$i].Groups
        if([int]$sound[1].Value -ne $rows[3].actor -or $sound[2].Value -ne '1' -or
           $sound[3].Value -cne @('splash','burst','field')[$i] -or $sound[4].Value -ne '0' -or
           [int]$sound[5].Value -lt 1800){throw "Unexpected action sound $i at $Hz Hz"}
    }
    $result.frames=@([int]$g[2].Value,[int]$g[3].Value,[int]$g[4].Value)
    # The first frame is used to identify the cast, before counting begins.
    if($result.frames[0] -lt .42*$Hz -or $result.frames[1] -lt 1.1*$Hz -or $result.frames[2] -lt 1.4*$Hz){
        throw "Missing visible travel or field samples at $Hz Hz"
    }
    $result.streamSha256=(Get-FileHash -LiteralPath $file[0].FullName).Hash
    $result.logSha256=(Get-FileHash -LiteralPath "$Dir\Game.log").Hash
    [pscustomobject]$result
}

if($ReviewRun){
    $out="$root\Saved\EffectRates\$ReviewRun"
    $report=Get-Content -LiteralPath "$out\Results.json" -Raw|ConvertFrom-Json
    if(!$PSBoundParameters.ContainsKey('Rates')){$all=@($report.rates.hz)}
    if(!$all.Count -or $report.sha256 -notmatch '^[A-F0-9]{64}$'){throw 'Incomplete evidence'}
}else{
    $out=(New-Item -ItemType Directory -Path "$root\Saved\EffectRates\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    $sha=(Get-FileHash -LiteralPath $module).Hash
}
Write-Host "Effect rate evidence $out"
$results=@()
foreach($hz in $all){
    if($hz -isnot [int] -and $hz -isnot [long]){throw 'Expected numeric rate'}
    $dir="$out\$hz"
    if(!$ReviewRun){
        $null=New-Item -ItemType Directory -Path $dir
        Invoke-EffectCheck $hz $dir
    }
    $r=Read-EffectEvidence $hz $dir
    if($results.Count -and ($r.session -in $results.session -or $r.lane -ne $results[0].lane)){throw 'Reused session or inconsistent contact lane'}
    if($ReviewRun){
        $saved=@($report.rates|Where-Object hz -eq $hz)
        if($saved.Count -ne 1 -or ($saved[0]|ConvertTo-Json -Compress) -cne ($r|ConvertTo-Json -Compress)){throw "Evidence changed at $hz Hz"}
    }
    $results+=$r
    Write-Host "PASS $hz Hz Vortex $($r.vortexMs) ms Nova $($r.novaMs) ms Eclipse $($r.eclipseMs -join ',') ms. Two scores, two respawns."
}
if(!$ReviewRun){
    [ordered]@{sha256=$sha;rates=$results}|ConvertTo-Json -Depth 5|Set-Content -LiteralPath "$out\Results.json"
}
