#requires -Version 7.4
# A dedicated server with one new player in each of warmup, live and overtime.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(75,300)][int]$TimeoutSeconds=155
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $module).Hash
$port=17908
if(Get-NetUDPEndpoint -LocalPort $port -ErrorAction SilentlyContinue){throw "UDP $port is already occupied"}
$folder=(New-Item -ItemType Directory -Path "$root\Saved\LateClock\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
Write-Output "Late match clock evidence $folder"
Write-Output "Module SHA-256 $sha"
$roles=@('Server','Cobalt','Juniper','Amber')
$children=@()
$logs=@()
$clock=[Diagnostics.Stopwatch]::StartNew()
try{
    for($i=0;$i -lt 4;++$i){
        $role=$roles[$i]
        $dir=(New-Item -ItemType Directory -Path "$folder\$role").FullName
        $log="$dir\Game.log"
        $logs+=$log
        $url=if(!$i){
            '/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?Profile=Foundry?Target=5?TimeLimit=8?Front=Match'
        }else{'/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup'}
        $options=@("$root\ModArena.uproject",$url,'-MULTIHOME=127.0.0.1','-nullrhi','-unattended','-NoSteam',
            '-nosound','-NoShaderCompile','-NoLiveCoding','-nop4','-NoSplash',
            '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
            '-ExecCmds=t.MaxFPS 120','-FORCELOGFLUSH','-DedicatedReplayProof','-LateClock',"-ReplayRole=$i","-ReplaySync=$folder",
            "-UserDir=$dir","-AbsLog=$log")
        if(!$i){$options+=@('-server','-HumansOnly','-ArenaMaxPlayers=3','-ArenaStats',"-port=$port")}
        else{$options+=@('-game',"-ini:GameUserSettings:[ModArena.Identity]:Display=$role")}
        $start=[Diagnostics.ProcessStartInfo]::new($exe)
        $start.WorkingDirectory=$root
        $start.UseShellExecute=$false
        $start.WindowStyle='Hidden'
        $start.CreateNoWindow=$true
        $start.RedirectStandardOutput=$true
        foreach($option in $options){$start.ArgumentList.Add($option)}
        if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed during launch'}
        $proc=[Diagnostics.Process]::Start($start)
        $children+=$proc
        $proc.BeginOutputReadLine()
        if(!$i){
            do{
                if($proc.HasExited -or $clock.Elapsed.TotalSeconds -gt 45){throw "Server never bound UDP $port. See $log"}
                Start-Sleep -Milliseconds 350
                $endpoint=Get-NetUDPEndpoint -OwningProcess $proc.Id -LocalPort $port -ErrorAction SilentlyContinue
            }while(!$endpoint)
            if($endpoint.LocalAddress -ne '127.0.0.1'){throw "Expected loopback-only UDP $port"}
        }
    }
    # The external harness only authorizes travel, a single score and exit.
    $gates=@(
        @{file='join1';phase='waiting';last=3}
        @{file='join2';phase='live';last=1}
        @{file='join3';phase='overtime';last=2}
        @{file='score';phase='ready';last=3}
        @{file='finish';phase='result';last=3}
    )
    $index=0
    while($children|Where-Object {!$_.HasExited}){
        if($clock.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "Late clock timed out at stage $index. See $folder"}
        if($index -lt $gates.Count){
            $gate=$gates[$index]
            $all=$true
            for($i=0;$i -le $gate.last;++$i){
                if(!(Test-Path -LiteralPath $logs[$i]) -or
                   !(Select-String -LiteralPath $logs[$i] -SimpleMatch "LATECLOCK $($gate.phase) role=$i" -Quiet)){
                    $all=$false
                    break
                }
            }
            if($all){
                New-Item -ItemType File -Path "$folder\$($gate.file).ok"|Out-Null
                Write-Output "Confirmed $($gate.phase) through role $($gate.last)"
                ++$index
            }
        }
        for($i=0;$i -lt 4;++$i){
            if(!$children[$i].HasExited){continue}
            if($children[$i].ExitCode -or !(Select-String -LiteralPath $logs[$i] -SimpleMatch "LATECLOCK passed role=$i" -Quiet)){
                throw "Early exit for $($roles[$i]). See $($logs[$i])"
            }
        }
        Start-Sleep -Milliseconds 120
    }
    if($index -ne $gates.Count){throw 'Missing phase confirmation'}
    for($i=0;$i -lt 4;++$i){
        $text=Get-Content -LiteralPath $logs[$i] -Raw
        if($children[$i].ExitCode -or !$text.Contains("LATECLOCK passed role=$i") -or
           $text -match 'Fatal error|Ensure condition failed|LogTemp: Error:|LATECLOCK failed'){throw "Runtime error in $($logs[$i])"}
        $ot=[regex]::Matches($text,"LATECLOCK overtime role=$i serial=(\d+) at=([\d.]+)")
        $ready=[regex]::Matches($text,"LATECLOCK ready role=$i ids=(\d+),(\d+),(\d+) scores=0,0,0 serial=(\d+)")
        $result=[regex]::Matches($text,"LATECLOCK result role=$i winner=(\d+) scores=0,0,1 serial=(\d+)")
        if($ot.Count -ne 1 -or $ready.Count -ne 1 -or $result.Count -ne 1 -or
           $text -notmatch "LATECLOCK joined role=$i .* goal=5 limit=8"){throw "Missing or duplicate observations in $($logs[$i])"}
        if(!$i){
            $server=$text
            $ids=@(1..3|ForEach-Object {[int]$ready[0].Groups[$_].Value})
            $serial=[int]$ot[0].Groups[1].Value
            $stamp=$ot[0].Groups[2].Value
            $frag=[int]$result[0].Groups[2].Value
        }
        for($j=0;$j -lt 3;++$j){
            if($ids[$j] -ne [int]$ready[0].Groups[$j+1].Value){throw "Inconsistent roster in $($logs[$i])"}
        }
        if($ot[0].Index -ge $ready[0].Index -or $ready[0].Index -ge $result[0].Index -or
           [int]$ot[0].Groups[1].Value -ne $serial -or $ot[0].Groups[2].Value -ne $stamp -or
           [int]$ready[0].Groups[4].Value -ne $serial -or [int]$result[0].Groups[1].Value -ne $ids[2] -or
           [int]$result[0].Groups[2].Value -ne $frag -or $frag -le $serial){throw "Inconsistent replication in $($logs[$i])"}
    }
    $streams=@(Get-ChildItem -LiteralPath "$folder\Server" -Recurse -File -Filter '*.jsonl')
    if($streams.Count -ne 1){throw 'Expected a single authoritative stats stream'}
    $events=@(Get-Content -LiteralPath $streams[0].FullName | ForEach-Object {ConvertFrom-Json -InputObject $_})
    if(!$server.Contains("STATS finished events=$($events.Count) dropped=0") -or
       $events[0].event -ne 'round.open' -or $events[-1].event -ne 'round.close'){throw 'Incomplete server stream'}
    for($i=0;$i -lt $events.Count;++$i){
        if($events[$i].seq -ne $i+1 -or $events[$i].session -ne $streams[0].BaseName){throw "Invalid sequence at $i"}
    }
    $key=@($events|Where-Object event -in 'participant.join','round.overtime','score.frags','round.win')
    if(($key.event -join ',') -ne 'participant.join,participant.join,round.overtime,participant.join,score.frags,round.win' -or
       $key[0].actor -ne $ids[0] -or $key[0].ms -ne 0 -or $key[1].actor -ne $ids[1] -or $key[1].ms -le 0 -or
       $key[1].ms -ge 8000 -or $key[2].ms -lt 8000 -or $key[3].actor -ne $ids[2] -or $key[3].ms -lt $key[2].ms -or
       $key[4].actor -ne $ids[2] -or $key[4].value -ne 1 -or $key[5].actor -ne $ids[2] -or $key[5].value -ne 1){
        throw 'Incorrect join phases, score or winner sequence'
    }
    Write-Output "PASS dedicated clock and replicated overtime serial=$serial frag=$frag winner=$($ids[2]) clients=3"
}catch{
    foreach($log in $logs){
        if(Test-Path -LiteralPath $log){
            Select-String -LiteralPath $log -Pattern 'LogTemp: Display: LATECLOCK |Fatal error|LogTemp: Error:|NetworkFailure' |
                Select-Object -Last 6 | ForEach-Object Line
        }
    }
    throw
}finally{
    foreach($child in $children){
        if(!$child.HasExited){$child.Kill($true);$null=$child.WaitForExit(3000)}
        $child.Dispose()
    }
}
