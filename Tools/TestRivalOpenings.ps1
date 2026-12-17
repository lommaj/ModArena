#requires -Version 7.4
# Standalone DM. Repeat the same settings through one complete rotation
# and one wrap. Each transition waits for an ordinary ten-point result.
[CmdletBinding()]
param(
    [ValidateSet('Foundry','PumpHouse','Spillway')][string[]]$Maps=@('Foundry','PumpHouse'),
    [ValidateSet('Normal','Hard')][string]$Difficulty='Normal',
    [ValidateSet(7919,9371)][int]$Seed=7919,
    [ValidatePattern('^\d{8}-\d{6}-\d+\z')][string]$ReviewRun,
    [switch]$SelfTest,
    [switch]$RequirePrismDelay,
    [switch]$Forward,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidatePattern('^\d{8}-\d{6}-\d+\z')][string]$CompareRun,
    [switch]$RequireFullReplay
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=Split-Path $PSScriptRoot -Parent
$base="$root\Saved\RivalOpenings"
if($ReviewRun){
    $dir=(Resolve-Path -LiteralPath "$base\$ReviewRun").Path
}else{
    if($Forward){
        if($PSBoundParameters.ContainsKey('Maps') -and ($Maps.Count -ne 1 -or $Maps[0] -cne 'Foundry')){
            throw 'Forward is a Foundry-only route test.'
        }
        $Maps=@('Foundry')
    }
    $module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
    $sha=(Get-FileHash -LiteralPath $module).Hash
    $dir=(New-Item -ItemType Directory -Path "$base\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    [ordered]@{sha256=$sha;maps=$Maps;difficulty=$Difficulty;seed=$Seed;forward=[bool]$Forward}|ConvertTo-Json|Set-Content "$dir\run.json"
    Write-Host "Evidence $dir"
    foreach($map in $Maps){
        $out=(New-Item -ItemType Directory -Path "$dir\$map").FullName
        $log="$out\Game.log"
        $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=$($map)?Mode=DM?Difficulty=$($Difficulty)?Profile=Foundry?Front=Match?BotSlots=4?Target=10?TimeLimit=600"
        $argsList=@("$root\ModArena.uproject",$url,'-game','-nullrhi','-NoShaderCompile','-NoLiveCoding',
            '-NoMessaging','-DisablePlugins=ModelContextProtocol','-NoTrace','-NoTraceServer','-MULTIHOME=127.0.0.1',
            '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
            '-NoSteam','-nosound','-NoSplash','-nop4','-unattended','-UseFixedTimeStep','-FPS=60','-ArenaStats',
            '-RivalRotationProof','-RotationCycle','-RotationScoring',"-BotSeed=$Seed","-UserDir=$out","-AbsLog=$log")
        if($Forward){$argsList+='-RivalForward'}
        $start=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
        $start.WorkingDirectory=$root
        $start.UseShellExecute=$false
        $start.WindowStyle='Hidden'
        $start.CreateNoWindow=$true
        $start.RedirectStandardOutput=$true
        $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
        foreach($option in $argsList){$start.ArgumentList.Add($option)}
        $proc=[Diagnostics.Process]::Start($start)
        try{
            $proc.BeginOutputReadLine()
            if(!$proc.WaitForExit(360000)){throw "Timeout in $log"}
            if($proc.ExitCode -or (Get-FileHash -LiteralPath $module).Hash -cne $sha){throw "Editor failed or changed in $log"}
        }finally{
            if(!$proc.HasExited){$proc.Kill($true);[void]$proc.WaitForExit(10000)}
            $proc.Dispose()
        }
        Write-Host "Finished $map, $log"
    }
}
. "$PSScriptRoot\RivalOpeningAudit.ps1"
$rows=@(Read-RivalContest $dir -SelfTest:$SelfTest)
if($RequireFullReplay){
    foreach($group in $rows|Group-Object Map){
        if($group.Group[0].GameplaySHA256 -cne $group.Group[4].GameplaySHA256){throw "Full gameplay changed on wrap in $($group.Name)"}
    }
}
if($Forward -and 'Wms' -notin $rows[0].PSObject.Properties.Name){throw 'Expected a forward route run'}
if($RequirePrismDelay){
    $foundry=@($rows|Where-Object Map -eq Foundry)
    $grants=@($foundry|Where-Object {$null -ne $_.PrismMs})
    if(!$grants.Count -or @($grants|Where-Object PrismMs -lt 2250).Count){
        throw 'Expected Foundry to grant Prism only after 2,250 ms of live play'
    }
}
if(!$ReviewRun){$rows|ConvertTo-Json -Depth 5|Set-Content "$dir\Results.json"}
if($CompareRun){
    . "$PSScriptRoot\CompareRivalOpenings.ps1"
    $comparison=Compare-RivalOpenings "$base\$CompareRun" $dir $rows -RequirePrismDelay:$RequirePrismDelay -SelfTest:$SelfTest -RequireFullReplay:$RequireFullReplay
    if(!$ReviewRun){$comparison|ConvertTo-Json -Depth 8|Set-Content "$dir\Comparison.json"}
    $comparison.summary|Format-Table Map,Build,FirstVictim,FirstEclipse,Alive2417,LocalDeaths,Points,MeanFirstMs,MeanFinishMs,OpenerHomes,WinnerHomes -AutoSize
    $comparison.rounds|Format-Table Map,Round,PatrolX,FirstTargets,LocalFocus,BeforeVictim,AfterVictim,BeforeFirstMs,AfterFirstMs -AutoSize
    $comparison.replay|Format-Table Map,Build,PrefixMs,FullReplay,FirstDifferenceMs,FirstEvent,RepeatEvent -AutoSize
    Write-Output "Compared $($comparison.rounds.Count) distinct opening pairs. All openings matched exactly on wrap. Baseline $CompareRun."
}
$rows|Format-Table Map,Round,PickupMs,PrismHome,PrismMs,FirstDamageMs,OpeningMs,Opener,Home,Victim,Slot,Winner,WinnerHome,WinMs -AutoSize
if('Wms' -in $rows[0].PSObject.Properties.Name){
    $rows|Format-Table Round,Wms,ClosestCm,SampleMs,SampleGapCm,AliveAtSample,LocalPrism,VictimHome -AutoSize
}
foreach($group in $rows|Group-Object Map){
    # Exclude the wrap so the starting permutation is not weighted twice.
    $sample=$group.Group[0..3]
    $spread=($sample|Group-Object Home|ForEach-Object {"$($_.Name)=$($_.Count)"}) -join ', '
    $unique=@($sample.Opener|Sort-Object -Unique).Count
    $near=@($sample|Where-Object AdjacentPrism).Count
    $wrap=$group.Group[0].GameplaySHA256 -ceq $group.Group[4].GameplaySHA256
    Write-Output "$($group.Name) first four openers by start [$spread], $unique unique rivals, $near adjacent Prism openings. Exact gameplay replay on wrap = $wrap."
}
"PASS $($rows.Count) ordinary ten-point contests. Evidence $dir"
