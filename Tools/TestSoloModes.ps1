#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateSet('FREEZE','INSTAFREEZE','SALTRUN')][string[]]$Mode=@('FREEZE','INSTAFREEZE','SALTRUN'),
    [ValidateRange(10,900)][int]$TimeoutSeconds=180,
    [ValidateSet('Saltworks','DustII')][string]$StrikeMap='Saltworks'
)
$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$editor=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
if(!(Test-Path -LiteralPath $editor -PathType Leaf)){throw "Missing $editor"}
$run=Join-Path $project "Saved\SoloModes\$(Get-Date -Format 'yyyyMMdd-HHmmss')-$([guid]::NewGuid().ToString('N'))"
New-Item -ItemType Directory -Path $run | Out-Null
Write-Output "Solo mode logs and stats in $run"
$failed=0
foreach($name in ($Mode.ToUpperInvariant() | Select-Object -Unique)){
    $folder=(New-Item -ItemType Directory -Path (Join-Path $run $name)).FullName
    $log=Join-Path $folder 'Game.log'
    $salt=$name -eq 'SALTRUN'
    $map=if($salt){$StrikeMap}else{'Foundry'}
    $class=if($salt){'SaltRunMode'}else{'ArenaMode'}
    $goal=if($salt){2}else{3}
    $url="/Engine/Maps/Entry?game=/Script/ModArena.$($class)?Arena=$($map)?Mode=$($name)?Profile=Foundry?Front=Match"
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$editor
    $start.WorkingDirectory=$project
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    foreach($argument in @("$project\ModArena.uproject",$url,'-game','-nullrhi','-nosound','-NoSplash',
        '-NoShaderCompile','-NoLiveCoding','-unattended','-nop4','-UseFixedTimeStep','-FPS=60',
        '-NoSteam','-NoMessaging','-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-TeamBotTest','-ArenaStats',"-UserDir=$folder","-AbsLog=$log")){
        $start.ArgumentList.Add($argument)
    }
    try {
        $child=[Diagnostics.Process]::Start($start)
        try {
            $child.BeginOutputReadLine()
            if(!$child.WaitForExit($TimeoutSeconds*1000)){
                $child.Kill($true)
                $null=$child.WaitForExit(5000)
                throw "Exceeded $TimeoutSeconds seconds"
            }
            if($child.ExitCode){throw "Unreal exited $($child.ExitCode)"}
        } finally { $child.Dispose() }

        $text=Get-Content -LiteralPath $log -Raw
        foreach($check in @("FRONT stage=Match mode=$name arena=$map goal=$goal ",
            "TEAMAI start map=$map mode=$name bots=3 ",'TEAMAI test complete')){
            if(!$text.Contains($check)){throw "Missing log marker '$check'"}
        }
        if($text -match 'Error: (TEAMAI|FLOW|SESSION|ARENA)|Fatal error|Ensure condition failed|MOD rejected' -or
            $text -notmatch 'STATS finished events=\d+ dropped=0'){throw 'Runtime or stats failure'}
        $result=[regex]::Match($text,"TEAMAI result map=$map mode=$name score=(\d+)-(\d+) winner=([01]) rounds=(\d+) buys=(\d+) site=(\d) contacts=(\d+)")
        if(!$result.Success){throw 'No solo match result'}
        $values=$result.Groups
        $winner=[int]$values[3].Value
        if([int]$values[1+$winner].Value -ne $goal -or [int]$values[2-$winner].Value -ge $goal -or
            [int]$values[7].Value -lt 1){throw 'Invalid final score, winner or bot contacts'}

        $stats=@(Get-ChildItem -LiteralPath $folder -Recurse -Filter '*.jsonl' -File)
        if($stats.Count -ne 1){throw "Expected one stats stream, found $($stats.Count)"}
        $events=Get-Content -LiteralPath $stats[0].FullName | ForEach-Object {ConvertFrom-Json -InputObject $_}
        $joins=@($events | Where-Object event -eq 'participant.join')
        $victory=@($events | Where-Object event -eq 'round.win')
        if($joins.Count -ne 4 -or @($joins | Where-Object value -eq 0).Count -ne 2 -or
            @($joins | Where-Object value -eq 1).Count -ne 2 -or $victory.Count -ne 1 -or
            $victory[0].value -ne $goal -or $victory[0].map -ne $map -or
            $victory[0].actor -notin ($joins | Where-Object value -eq $winner).actor){
            throw 'Unexpected roster or winning team in events'
        }
        if($salt){
            $rounds=[int]$values[4].Value
            $economy=[regex]::Match($text,'TEAMAI economy purchases=(\d+) retained=(\d+) armor=(\d+) pistols=(\d+)')
            $purchases=[int]$economy.Groups[1].Value
            $kept=[int]$economy.Groups[2].Value
            $armor=@($events|Where-Object event -in 'salt.armor','salt.helmet')
            $buys=@($events|Where-Object event -eq 'salt.kit')
            $retained=@($events|Where-Object event -eq 'salt.retained')
            $balances=@($events|Where-Object event -eq 'salt.credits')
            if($buys.Count -ne $purchases -or $retained.Count -ne $kept -or
                ($buys+$retained|Where-Object {$_.value -notin 1,2,3,4,5,6,9 -or $_.actor -notin $joins.actor}) -or
                !$balances.Count -or ($balances|Where-Object {$_.value -lt 0 -or $_.value -gt 16000 -or $_.actor -notin $joins.actor})){
                throw 'Invalid kit, retention or credit telemetry'
            }
            if(!($buys|Where-Object value -in 3,4,5,6)){throw 'No expanded Salt kit was purchased by a bot'}
            if(!$economy.Success -or $purchases -ne [int]$values[5].Value -or $purchases -lt 3 -or
                !$armor.Count -or $armor.Count -ne [int]$economy.Groups[3].Value -or
                ($armor|Where-Object {$_.value -ne 100 -or $_.actor -notin $joins.actor}) -or
                $rounds -notin 2,3 -or [int]$economy.Groups[4].Value -ne 3 -or $purchases+$kept -ne 3*($rounds-1) -or [int]$values[6].Value -ne 1 -or
                @($events | Where-Object event -eq 'score.team').Count -ne $rounds -or
                !$text.Contains('FLOW server phase=Results cause=MatchWon') -or
                !$text.Contains('TEAMAI salt phase=Live round=2 attack=1')){
                throw 'Salt Run did not demonstrate kit purchases, site arrival, side swap and Results'
            }
        }else{
            & "$PSScriptRoot\ConfirmFreezeSeries.ps1" -Rows $events -Target $goal
        }
        Write-Output $result.Value
    } catch {
        ++$failed
        Write-Warning "$name failed. $($_.Exception.Message) See $log"
    }
}
if($failed){throw "$failed solo mode test(s) failed. See $run"}
