#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(25,300)][int]$WallSeconds=100,
    [ValidatePattern('^\d{8}-\d{6}-\d+\z')][string]$ReviewRun
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$run=if($ReviewRun){$ReviewRun}else{"$(Get-Date -Format yyyyMMdd-HHmmss)-$PID"}
$out="$root\Saved\Wounds\$run"
if(!$ReviewRun){
    $sha=(Get-FileHash -LiteralPath $module).Hash
    New-Item -ItemType Directory -Path $out | Out-Null
}
Write-Host "Wounds proof in $out"

function Invoke-WoundsProof([string]$Mode,[string]$Dir){
    New-Item -ItemType Directory -Path $Dir | Out-Null
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed before the proof'}
    $start=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
    $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Front=Match?Mode=$($Mode)?Arena=Foundry?Profile=Foundry?Practice=0?Target=3?TimeLimit=600?Switches=0"
    foreach($arg in @("$root\ModArena.uproject",$url,'-game','-nullrhi','-NoShaderCompile','-NoLiveCoding',
        '-NoSplash','-nosound','-unattended','-nop4','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-MULTIHOME=127.0.0.1','-NoMessaging','-NoTeamBots','-LobbyProof','-WoundsProof','-UseFixedTimeStep',
        '-FPS=60','-ArenaStats',"-UserDir=$Dir","-AbsLog=$Dir\Game.log")){
        $start.ArgumentList.Add($arg)
    }
    $proc=[Diagnostics.Process]::Start($start)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit($WallSeconds*1000)){$proc.Kill($true);throw "Wounds timeout in $Mode"}
        if($proc.ExitCode){throw "Editor exited with $($proc.ExitCode) in $Mode"}
    }finally{$proc.Dispose()}
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed during the proof'}
}

function Confirm-WoundsProof([string]$Mode,[string]$Dir){
    $log=Get-Content -LiteralPath "$Dir\Game.log" -Raw
    if($log -match 'WOUNDS failed[^\r\n]*|LogTemp: Error:[^\r\n]*|Fatal error|Ensure condition failed'){
        throw "Runtime failure in $Mode. $($Matches[0])"
    }
    $observed=@([regex]::Matches($log,'WOUNDS [^\r\n]+') | ForEach-Object Value)
    $stats=@(Get-ChildItem -LiteralPath $Dir -File -Recurse -Filter '*.jsonl')
    if($stats.Count -ne 1){throw "Unexpected stats file count in $Mode"}
    $rows=@(Get-Content -LiteralPath $stats[0].FullName | ConvertFrom-Json)
    if(!$log.Contains("STATS finished events=$($rows.Count) dropped=0") -or $rows[-1].event -cne 'round.close'){
        throw "Incomplete stats in $Mode"
    }
    $joins=@($rows | Where-Object event -CEQ 'participant.join')
    if($joins.Count -ne 3 -or $joins[1].actor -ne 10001 -or $joins[2].actor -ne 10002 -or
       $joins[0].value -ne $joins[2].value -or $joins[1].value -eq $joins[0].value){ throw "Invalid roster in $Mode" }
    $owner=$joins[0].actor
    $events=@($rows | Where-Object { $_.event -cmatch '^(impact\.damage|score\..+|objective\.freeze)$' } |
        ForEach-Object { "$($_.event)/$($_.actor)/$($_.value)" })
    $expected=[Collections.Generic.List[string]]::new()
    $expected.Add('WOUNDS friendly denied hp=100 serial=0 score=0')
    $contacts=[Collections.Generic.List[string]]::new()
    $presets=1,1,3,0,2,1,2,0,3
    $ice=$Mode -ceq 'FREEZE'
    for($i=0;$i -lt $presets.Count;++$i){
        $victim=if($i){10001}else{$owner}
        $preset=$presets[$i]
        if($i -lt 5){
            foreach($hit in 1,2){
                $mask=if($ice -or ($i -eq 1 -and $hit -eq 1)){'0'}elseif($i -eq 1){'([1248])'}else{'1'}
                $visible=if($mask -eq '([1248])'){'\1'}else{$mask}
                $expected.Add("WOUNDS live pass=$i hit=$hit hp=$(100-36*$hit) missing=$mask visible=$visible")
                $contacts.Add("impact.damage/$victim/36")
            }
            $contacts.Add("impact.damage/$victim/28")
        }else{$contacts.Add("impact.damage/$victim/100")}
        if($ice){
            $expected.Add('WOUNDS frozen serial=0 visible=0 fall=0')
            $contacts.Add("objective.freeze/$owner/$($joins[0].value)")
            break
        }
        if($i -lt 5){$expected.Add("WOUNDS fall pass=$i preset=$preset hits=3 detached=3 flying=20 soft=14")}
        else{$expected.Add("WOUNDS fall pass=$i preset=$preset hits=1 detached=5 flying=33 soft=24")}
        $expected.Add("WOUNDS restored pass=$i hp=100")
        $score=[Math]::Max($i,1)
        $scorer=if($i){$owner}else{10001}
        $contacts.Add("score.deaths/$victim/$score")
        $contacts.Add("score.frags/$scorer/$score")
    }
    $expected.Add("WOUNDS passed mode=$Mode")
    if($observed.Count -ne $expected.Count){throw "$Mode expected $($expected.Count) markers, got $($observed.Count)"}
    for($i=0;$i -lt $expected.Count;++$i){
        if($observed[$i] -cnotmatch "^$($expected[$i])$"){throw "$Mode expected $($expected[$i]), got $($observed[$i])"}
    }
    if(($contacts -join ',') -cne ($events -join ',')){throw "$Mode incorrect damage or score sequence. $($events -join ', ')"}
    [pscustomobject]@{Mode=$Mode;Checks=$observed.Count;Events=$rows.Count;Session=$rows[0].session;Log="$Dir\Game.log"}
}

foreach($mode in 'CTF','FREEZE'){
    $dir="$out\$mode"
    if(!$ReviewRun){Invoke-WoundsProof $mode $dir}
    Confirm-WoundsProof $mode $dir
}
