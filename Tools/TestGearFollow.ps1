#requires -Version 7.4
# Real 3-client DM follow, permission loss and target departure. Commands
# never select a camera. Script gates release only after all peers agree.
[CmdletBinding()]
param(
    [switch]$Delayed,
    [switch]$Render,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(80,360)][int]$TimeoutSeconds=160,
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+\z')][string]$ReviewRun,
    [ValidateCount(3,3)][ValidateSet('Amber','Jade','Orchid','Ash')][string[]]$Appearances,
    [switch]$LegacyPulse
)
$ErrorActionPreference='Stop'
if($LegacyPulse -and !$ReviewRun){throw 'Use -LegacyPulse only with -ReviewRun for pre-migration evidence.'}
Set-StrictMode -Version Latest
$root=Split-Path -Parent $PSScriptRoot
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$roles='Server','Aster','Birch','Cedar'
$phases='ready','follow','switch','handoff','departed','respawn'
if($ReviewRun){
    $folder=(Resolve-Path -LiteralPath "$root\Saved\GearFollow\$ReviewRun").Path
}else{
    $folder=(New-Item -ItemType Directory -Path "$root\Saved\GearFollow\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    (Get-FileHash -LiteralPath $module).Hash | Set-Content -LiteralPath "$folder\module.sha256"
}
$sha=(Get-Content -LiteralPath "$folder\module.sha256" -Raw).Trim()
$logs=@($roles|ForEach-Object{"$folder\$_\Game.log"})
"Gear follow evidence $folder"

function Invoke-GearFollow {
    $reservation=[Net.Sockets.UdpClient]::new()
    $children=@()
    $clock=[Diagnostics.Stopwatch]::StartNew()
    try{
        $reservation.ExclusiveAddressUse=$true
        $reservation.Client.Bind([Net.IPEndPoint]::new([Net.IPAddress]::Loopback,0))
        $port=$reservation.Client.LocalEndPoint.Port
        $reservation.Dispose()
        for($i=0;$i -lt 4;++$i){
            $role=$roles[$i]
            $profile=(New-Item -ItemType Directory -Path "$folder\$role").FullName
            $url=if(!$i){
                '/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Match?Mode=DM?Profile=Foundry?TimeLimit=0'
            }else{"127.0.0.1:$port"}
            $options=@("$root\ModArena.uproject",$url,'-GearProof','-GearFollow',"-FollowRole=$i",
                '-MULTIHOME=127.0.0.1','-NoMessaging','-unattended','-NoSteam','-nosound','-NoLiveCoding',
                '-nop4','-NoSplash','-DisablePlugins=ModelContextProtocol','-ExecCmds=t.MaxFPS 60','-FORCELOGFLUSH',
                '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
                "-UserDir=$profile","-AbsLog=$($logs[$i])")
            if(!$i){
                $options+=@('-server','-ArenaStats','-HumansOnly','-ArenaMaxPlayers=3',"-port=$port","-FollowSync=$profile")
            }else{
                $identity="-ini:GameUserSettings:[ModArena.Identity]:Display=$role"
                if($Appearances){$identity+=",[ModArena.Identity]:Avatar=rook1_$($Appearances[$i-1].ToLowerInvariant())"}
                $options+=@('-game',$identity,"-FollowSync=$folder")
            }
            if($Render -and $i){
                $options+=@('-RenderOffscreen','-d3d12','-windowed','-ForceRes','-ResX=960','-ResY=540')
            }else{$options+=@('-nullrhi','-NoShaderCompile')}
            if($Delayed){$options+=@('-PktLag=60','-PktLagVariance=20','-PktLoss=2')}
            $start=[Diagnostics.ProcessStartInfo]::new($exe)
            $start.WorkingDirectory=$root
            $start.UseShellExecute=$false
            $start.CreateNoWindow=$true
            $start.WindowStyle='Hidden'
            $start.RedirectStandardOutput=$true
            foreach($option in $options){$start.ArgumentList.Add($option)}
            if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor module changed'}
            $proc=[Diagnostics.Process]::Start($start)
            $children+=$proc
            $proc.BeginOutputReadLine()
            $deadline=$clock.Elapsed.TotalSeconds+45
            do{
                Start-Sleep -Milliseconds 250
                if($proc.HasExited -or $children[0].HasExited -or $clock.Elapsed.TotalSeconds -gt $deadline){
                    throw "Startup failure for $role"
                }
                if(!$i){
                    $bound=@(Get-NetUDPEndpoint -OwningProcess $proc.Id -LocalPort $port -ErrorAction SilentlyContinue)
                    if($bound.Count -and ($bound.Count -ne 1 -or $bound[0].LocalAddress -ne '127.0.0.1')){
                        throw "Expected a loopback game socket at $port"
                    }
                    $ready=$bound.Count -eq 1 -and (Test-Path -LiteralPath $logs[0]) -and
                        (Select-String -LiteralPath $logs[0] -SimpleMatch 'FRONT stage=Match mode=DM arena=PumpHouse' -Quiet)
                }else{
                    $ready=Select-String -LiteralPath $logs[0] -SimpleMatch "SESSION joined slot=$($i-1) players=$i" -Quiet
                }
            }until($ready)
        }
        $gate=0
        while($children|Where-Object {!$_.HasExited}){
            if($clock.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "Timed out at gate $gate"}
            $all=$true
            for($i=0;$i -lt 4;++$i){
                $log=$logs[$i]
                if($children[$i].HasExited -and ($children[$i].ExitCode -or
                   !(Select-String -LiteralPath $log -SimpleMatch "GEARFOLLOW passed role=$i " -Quiet))){
                    throw "Unexpected exit for $($roles[$i])"
                }
                if($gate -ge $phases.Count -or ($i -eq 3 -and $gate -ge 4)){continue}
                if(!(Select-String -LiteralPath $log -SimpleMatch "GEARFOLLOW check role=$i phase=$($phases[$gate]) " -Quiet)){
                    $all=$false
                }
            }
            if($all -and $gate -lt $phases.Count){
                $phase=$phases[$gate++]
                Write-Host "Confirmed $phase"
                $null=New-Item -ItemType File -Path "$folder\$phase.ok"
                if($phase -eq 'respawn'){
                    # Preserve the active world until both clients read the last gate.
                    foreach($i in 1,2){
                        if(!$children[$i].WaitForExit(12000)){throw "Client $i did not close"}
                    }
                }
                $null=New-Item -ItemType File -Path "$folder\Server\$phase.ok"
            }
            Start-Sleep -Milliseconds 200
        }
        if($gate -ne $phases.Count -or ($children|Where-Object ExitCode -ne 0)){throw 'Incomplete follow journey'}
    }catch{
        foreach($log in $logs){
            if(Test-Path -LiteralPath $log){
                Select-String -LiteralPath $log -Pattern 'GEARFOLLOW |LogTemp: Error:|Fatal error|NetworkFailure' |
                    Select-Object -Last 4 | ForEach-Object { Write-Warning $_.Line }
            }
        }
        throw
    }finally{
        $reservation.Dispose()
        foreach($child in $children){
            if(!$child.HasExited){$child.Kill($true);$null=$child.WaitForExit(5000)}
            $child.Dispose()
        }
    }
}

function Confirm-GearFollow {
    $slots='0,1,2','-1,1,2','-1,0,2','-1,-1,2','-1,-1,-1','0,0,-1'
    $ids=''
    $server=''
    $pattern='GEARFOLLOW check role=(\d+) phase=(\w+) ids=(\d+,\d+,\d+) watch=(\d+) visible=(\d+) slots=([-\d,]+) retired=(\d+)'
    for($i=0;$i -lt 4;++$i){
        $log=$logs[$i]
        $text=Get-Content -LiteralPath $log -Raw
        $n=if($i -eq 3){4}else{6}
        if(!$text.Contains("GEARFOLLOW passed role=$i stages=$n") -or
           $text -match 'GEARFOLLOW failed|Ensure condition failed|Fatal error|Assertion failed|COLLECTOR procedural fallback|TravelFailure:|LogTemp: Error:'){
            throw "Unexpected failure in $log"
        }
        if($i -in 1,2){
            foreach($phase in 'follow','switch','respawn'){
                if(!$text.Contains("GEARFOLLOW motion role=$i phase=$phase moving=$($i-1)")){
                    throw "Missing viewer motion evidence for $phase in $log"
                }
            }
        }
        $cmd=[regex]::Match($text,'LogInit: Command Line: (.*)').Groups[1].Value.TrimEnd()
        foreach($option in '-MULTIHOME=127.0.0.1','-NoMessaging','-GearFollow','-GearProof','-DisablePlugins=ModelContextProtocol',"-FollowRole=$i"){
            if($option -cnotin $cmd.Split(' ')){throw "Missing $option in $log"}
        }
        if(!$text.Contains('t.MaxFPS = "60"')){throw "Missing test frame cap in $log"}
        if($Render -and $i){
            foreach($option in '-RenderOffscreen','-d3d12','-windowed','-ForceRes','-ResX=960','-ResY=540'){
                if($option -cnotin $cmd.Split(' ')){throw "Missing $option in $log"}
            }
            if(!$text.Contains('LogD3D12RHI: InitD3DDevice:')){throw "Missing D3D12 device in $log"}
        }elseif(!$cmd.Contains('-nullrhi') -or $text.Contains('LogD3D12RHI: InitD3DDevice:')){throw "Expected headless $log"}
        foreach($line in 'PktLag set to 60','PktLagVariance set to 20','PktLoss set to 2'){
            if($text.Contains("LogNet: $line") -ne [bool]$Delayed){throw "Unexpected transport settings in $log"}
        }
        if(!$i){
            $server=$text
            if($text -match 'ROOK dressed|COLLECTOR equipped'){throw 'Dedicated server presented client art'}
        }
        $keys=@([regex]::Matches($text,"GEARFOLLOW key role=$i key=(\w+)")|ForEach-Object {$_.Groups[1].Value})
        if(($keys -join ',') -cne @('','','Two,One','Three')[$i]){throw "Unexpected gameplay keys in $log"}
        $rows=[regex]::Matches($text,$pattern)
        if($rows.Count -ne $n){throw "Unexpected check count in $log"}
        for($j=0;$j -lt $n;++$j){
            $g=$rows[$j].Groups
            if(!$ids){$ids=$g[3].Value}
            $watch=if($i -eq 1 -and $j -in 1,2){2}elseif($i -eq 2 -and $j -eq 3){3}else{0}
            $visible=[int]($i -ne 0 -and ($j -lt 3 -or $j -eq 5 -or ($j -eq 3 -and $i -ne 1)))
            $retired=if($j -lt 4 -or !$i){0}elseif($i -eq 1){2}elseif($i -eq 2){6}else{7}
            if([int]$g[1].Value -ne $i -or $g[2].Value -cne $phases[$j] -or $g[3].Value -cne $ids -or
               [int]$g[4].Value -ne $watch -or [int]$g[5].Value -ne $visible -or $g[6].Value -cne $slots[$j] -or
               [int]$g[7].Value -lt $retired -or (!$retired -and [int]$g[7].Value)){
                throw "Unexpected follow state in $log $($rows[$j].Value)"
            }
        }
    }
    $a,$b,$c=[int[]]$ids.Split(',')
    $sessions=[regex]::Matches($server,'STATS session=([A-F0-9]{32})')
    if($sessions.Count -ne 1 -or $a -eq $b -or $a -eq $c -or $b -eq $c){throw 'Invalid server session or roster'}
    $session=$sessions[0].Groups[1].Value
    $events=@(Get-Content -LiteralPath "$folder\Server\Saved\Stats\$session.jsonl" | ConvertFrom-Json)
    $seq=0
    foreach($event in $events){
        if($event.session -cne $session -or $event.seq -ne (++$seq) -or $event.map -ne 'PumpHouse' -or
           $event.profile -ne 'FOUNDRY'){throw "Corrupt event $seq"}
    }
    $joins=@($events|Where-Object event -eq participant.join)
    $scores=@($events|Where-Object event -Like 'score.*'|ForEach-Object{"$($_.event)/$($_.actor)/$($_.value)"})
    $pickups=@($events|Where-Object event -eq pickup.gear|ForEach-Object{"$($_.actor)/$($_.value)"})
    $leaves=@($events|Where-Object event -eq participant.leave)
    $spawns=@($events|Where-Object event -eq participant.spawn)
    if($events[0].event -ne 'round.open' -or $events[-1].event -ne 'round.close' -or
       !$server.Contains("STATS finished events=$seq dropped=0") -or ($joins.actor -join ',') -ne $ids -or
       ($scores -join ',') -ne "score.deaths/$a/1,score.frags/$b/1,score.deaths/$b/1,score.frags/$c/1" -or
       ($pickups -join ',') -ne "$b/1,$c/2" -or !$leaves.Count -or $leaves[0].actor -ne $c -or
       $spawns.Count -ne 5 -or $spawns[3].seq -le $leaves[0].seq -or $spawns[3].actor -notin $a,$b -or
       $spawns[4].actor -notin $a,$b -or $spawns[3].actor -eq $spawns[4].actor){throw 'Unexpected server event history'}
    [ordered]@{result='passed';sha256=$sha;session=$session;players=$ids;render=[bool]$Render;delayed=[bool]$Delayed
        phases=$phases;events=$seq;scores=$scores;pickups=$pickups;departed=$c;restored=@($spawns[3].actor,$spawns[4].actor)}
}

if(!$ReviewRun){Invoke-GearFollow}
$report=Confirm-GearFollow
if($Appearances){
    . "$PSScriptRoot\ConfirmGearAppearances.ps1"
    $report.appearances=Confirm-GearAppearances -Folder $folder -Mode DM -Outfits $Appearances -LegacyPulse:$LegacyPulse
}
if(!$ReviewRun){$report | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath "$folder\report.json"}
"PASS DM follow, viewer motion preference, live switch, permission loss, watched player leaving and two respawns. Server session $($report.session)."
