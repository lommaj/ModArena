#requires -Version 7.4
# Three real client processes are required for a freeze with a living rescuer.
# Inspect registered components, optionally with offscreen D3D12 clients.
# Neither path requests screenshots. The dedicated server stays headless.
# -Motion exercises the blue player after travel. Only in null RHI, the two
# observers force the moving mesh to refresh bones without a rendering pass.
[CmdletBinding()]
param(
    [ValidateSet('FREEZE','INSTAFREEZE')][ValidateNotNullOrEmpty()][string[]]$Modes=@('FREEZE','INSTAFREEZE'),
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(80,360)][int]$TimeoutSeconds=155,
    [switch]$Delayed,
    [switch]$Render,
    [switch]$Motion,
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+\z')][string]$ReviewRun,
    [ValidateCount(3,3)][ValidateSet('Amber','Jade','Orchid','Ash')][string[]]$Appearances
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=Split-Path -Parent $PSScriptRoot
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$roles=@('Server','Frost','Ocean','Ember')
if($ReviewRun){
    $folder=(Resolve-Path -LiteralPath "$root\Saved\FreezeGear\$ReviewRun").Path
}else{
    $folder=(New-Item -ItemType Directory -Path "$root\Saved\FreezeGear\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    (Get-FileHash -LiteralPath $module).Hash | Set-Content -LiteralPath "$folder\module.sha256"
}
$sha=(Get-Content -LiteralPath "$folder\module.sha256" -Raw).Trim()
"Freeze equipment evidence $folder"

function Invoke-IceRoom([string]$Mode,[string]$Dir){
    $reservation=[Net.Sockets.UdpClient]::new()
    $children=@()
    $logs=@()
    $clock=[Diagnostics.Stopwatch]::StartNew()
    try{
        $reservation.ExclusiveAddressUse=$true
        $reservation.Client.Bind([Net.IPEndPoint]::new([Net.IPAddress]::Loopback,0))
        $port=$reservation.Client.LocalEndPoint.Port
        $reservation.Dispose()
        for($i=0;$i -lt 4;++$i){
            $role=$roles[$i]
            $profile=(New-Item -ItemType Directory -Path "$Dir\$role").FullName
            $log="$profile\Game.log"
            $logs+=$log
            $url=if(!$i){
                # Both former short-game options must now resolve to three.
                $requested=if($Mode -eq 'FREEZE'){1}else{2}
                "/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=Foundry?Mode=$($Mode)?Profile=Foundry?Target=$($requested)?Switches=0?TimeLimit=0?Front=Room"
            }else{"127.0.0.1:$port"}
            $options=@("$root\ModArena.uproject",$url,'-MULTIHOME=127.0.0.1','-NoMessaging','-unattended','-NoSteam',
                '-nosound','-NoLiveCoding','-nop4','-NoSplash','-DisablePlugins=ModelContextProtocol',
                '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
                '-ExecCmds=t.MaxFPS 60','-FORCELOGFLUSH','-DedicatedReplayProof','-FreezeGearProof',"-ReplayRole=$i",
                "-ReplaySync=$Dir","-UserDir=$profile","-AbsLog=$log")
            if(!$i){$options+=@('-server','-ArenaStats','-HumansOnly','-ArenaMaxPlayers=3',"-port=$port")}
            else{
                $identity="-ini:GameUserSettings:[ModArena.Identity]:Display=$role"
                if($Appearances){$identity+=",[ModArena.Identity]:Avatar=rook1_$($Appearances[$i-1].ToLowerInvariant())"}
                $options+=@('-game',$identity)
            }
            if($Render -and $i){
                $options+=@('-RenderOffscreen','-d3d12','-windowed','-ForceRes','-ResX=960','-ResY=540')
            }else{$options+=@('-nullrhi','-NoShaderCompile')}
            if($Delayed){$options+=@('-PktLag=60','-PktLagVariance=20','-PktLoss=2')}
            if($Motion){$options+='-FreezeGearMotion'}
            $start=[Diagnostics.ProcessStartInfo]::new($exe)
            $start.WorkingDirectory=$root
            $start.UseShellExecute=$false
            $start.CreateNoWindow=$true
            $start.WindowStyle='Hidden'
            $start.RedirectStandardOutput=$true
            foreach($option in $options){$start.ArgumentList.Add($option)}
            if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed during test'}
            $proc=[Diagnostics.Process]::Start($start)
            $children+=$proc
            $proc.BeginOutputReadLine()
            # Preserve the initial red, blue, red join order. After travel the
            # seats are identified by their aliases regardless of join order.
            $deadline=$clock.Elapsed.TotalSeconds+45
            do{
                if($proc.HasExited -or $clock.Elapsed.TotalSeconds -gt $deadline){throw "Start failure for $role in $log"}
                Start-Sleep -Milliseconds 200
                if(!$i){
                    $bound=@(Get-NetUDPEndpoint -OwningProcess $proc.Id -LocalPort $port -ErrorAction SilentlyContinue)
                    if($bound.Count -and ($bound.Count -ne 1 -or $bound[0].LocalAddress -ne '127.0.0.1')){
                        throw "Expected a single loopback game socket at $port"
                    }
                    $ready=$bound.Count -eq 1 -and (Test-Path -LiteralPath $log) -and
                        (Select-String -LiteralPath $log -SimpleMatch "FRONT stage=Room mode=$Mode arena=Foundry" -Quiet)
                }else{
                    $ready=Select-String -LiteralPath $logs[0] -SimpleMatch "SESSION joined slot=$($i-1) players=$i" -Quiet
                }
            }until($ready)
        }
        # A file only releases the next input. Never set the match timer,
        # votes, inventory, thaw progress, winner or travel URL from the test.
        $gates=@('waiting-1','live-1','frozen-1','thawed-1','waiting-2','live-2')
        if($Motion){$gates+='motion-2'}
        $gate=0
        while($children|Where-Object {!$_.HasExited}){
            if($clock.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "Timeout at gate $gate in $Dir"}
            $all=$true
            for($i=0;$i -lt 4;++$i){
                if($children[$i].HasExited){
                    if($children[$i].ExitCode -or !(Select-String -LiteralPath $logs[$i] -SimpleMatch "ICEGEAR passed role=$i " -Quiet)){
                        throw "Unexpected exit for $($roles[$i]) in $($logs[$i])"
                    }
                }
                if($gate -ge $gates.Count){continue}
                $phase,$room=$gates[$gate].Split('-')
                if(!(Select-String -LiteralPath $logs[$i] -SimpleMatch "ICEGEAR $phase room=$room role=$i " -Quiet)){$all=$false}
            }
            if($all -and $gate -lt $gates.Count){
                New-Item -ItemType File -Path "$Dir\$($gates[$gate]).ok" | Out-Null
                Write-Host "$Mode all four peers confirmed $($gates[$gate])"
                ++$gate
            }
            Start-Sleep -Milliseconds 200
        }
        if($gate -ne $gates.Count -or ($children|Where-Object ExitCode -ne 0)){throw "Incomplete run in $Dir"}
    }catch{
        foreach($log in $logs){
            if(Test-Path -LiteralPath $log){
                Select-String -LiteralPath $log -Pattern 'ICEGEAR |ROOM dedicated |Fatal error|LogTemp: Error:|NetworkFailure' |
                    Select-Object -Last 5 | ForEach-Object Line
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

function Confirm-IceMotion([string]$Dir,[int]$Actor,[int]$Owner){
    $number=[cultureinfo]::InvariantCulture
    $pattern='ICEMOVE summary role=(\d) actor=(\d+) owner=(\d) frames=(\d+) forward=([\d.]+) lateral=([\d.]+) height=([\d.]+) yaw=([\d.]+) world=([\d.]+) pose=([\d.]+) changes=(\d+) error=([\d.]+) angle=([\d.]+) phases=(\d+,\d+,\d+,\d+,\d+,\d+)'
    foreach($index in 0..3){
        $log="$Dir\$($roles[$index])\Game.log"
        $text=Get-Content -LiteralPath $log -Raw
        $rows=[regex]::Matches($text,$pattern)
        $local=[int]($index -eq $Owner)
        if($rows.Count -ne 1 -or !$text.Contains('-FreezeGearMotion') -or
           $rows[0].Index -le $text.IndexOf("ICEGEAR live room=2 role=$index ") -or
           $rows[0].Index -ge $text.IndexOf("ICEGEAR motion room=2 role=$index actor=$Actor")){
            throw "Missing second-room motion report in $log"
        }
        $g=$rows[0].Groups
        $values=foreach($field in 1..13){[double]::Parse($g[$field].Value,$number)}
        $peer,$id,$ownerBit,$frames,$forward,$side,$height,$yaw,$span,$pose,$changes,$errorCm,$angle=$values
        $phases=[int[]]$g[14].Value.Split(',')
        if($peer -ne $index -or $id -ne $Actor -or $ownerBit -ne $local -or
           $forward -lt 150 -or $side -lt 85 -or $height -lt 60 -or $yaw -lt 25 -or
           $phases[0] -lt 3 -or $phases[1] -lt 3 -or $phases[2] -lt 2 -or $phases[3] -lt 2 -or
           $phases[4] -lt 3 -or $phases[5] -lt 3){throw "Incomplete movement in $log"}
        if(!$index){
            if($span -or $changes -or $text.Contains('ICEMOVE sample ')){throw 'Server measured a cosmetic attachment'}
            continue
        }
        $refresh=[int](!$Render -and !$local)
        if(!$text.Contains("ICEMOVE start role=$index actor=$Actor owner=$local refresh=$refresh") -or
           $span -lt 150 -or $errorCm -gt 1 -or $angle -gt 1 -or (!$local -and ($changes -lt 8 -or $pose -lt 2))){
            throw "Stale hand pose or attachment drift in $log"
        }
        $samples=[regex]::Matches($text,"ICEMOVE sample role=$index actor=$Actor stage=(\w+) frame=(\d+) hand=[^\r\n]+ pose=[^\r\n]+ expected=[^\r\n]+ actual=[^\r\n]+")
        $order=foreach($sample in $samples){$sample.Groups[1].Value}
        if(($order -join ',') -cne 'idle,forward,lateral,rise,fall,landed,turn'){throw "Missing pose phase in $log"}
        $prior=0
        foreach($sample in $samples){
            $frame=[int]$sample.Groups[2].Value
            if($frame -le $prior -or $frame -gt $frames){throw "Unordered pose samples in $log"}
            $prior=$frame
        }
        Write-Host "$($roles[$index]) observed actor $Actor, $frames frames, pose span $pose cm, max error $errorCm cm / $angle deg"
    }
}

function Confirm-IceRoom([string]$Mode,[string]$Dir){
    $sequence='waiting-1','live-1','frozen-1','rescue-1','thawed-1','results-1','waiting-2','live-2'
    $ids=@{}
    $returnSpot=$null
    $mesh=if($Mode -eq 'FREEZE'){'SM_Rime158'}else{'SM_Glacier158'}
    for($i=0;$i -lt 4;++$i){
        $log="$Dir\$($roles[$i])\Game.log"
        $text=Get-Content -LiteralPath $log -Raw
        if(!$text.Contains("ICEGEAR passed role=$i rounds=2") -or $text -match 'Fatal error|Ensure condition failed|LogTemp: Error:|ICEGEAR failed|COLLECTOR procedural fallback'){
            throw "Unexpected exit or visual fallback in $log"
        }
        $spot=[regex]::Match($text,"ICEGEAR respawn role=$i x=(-?\d+) y=(-?\d+) distance=(\d+)")
        if(!$spot.Success -or [int]$spot.Groups[3].Value -lt 499){throw "Missing player relocation in $log"}
        $pos=@([int]$spot.Groups[1].Value,[int]$spot.Groups[2].Value)
        if(!$i){$returnSpot=$pos}
        elseif([math]::Abs($pos[0]-$returnSpot[0]) -gt 3 -or [math]::Abs($pos[1]-$returnSpot[1]) -gt 3){
            throw "Client thaw location differs from the authoritative spawn in $log"
        }
        foreach($round in 2,3){
            if(!$text.Contains("ICEGEAR reset role=$i round=$round blue=$($round-1) cleaned=3")){
                throw "Missed replicated point or team reset in $log"
            }
        }
        $command=[regex]::Match($text,'(?m)^LogInit: Command Line: ([^\r\n]+)').Groups[1].Value
        if(!$command.Contains('-MULTIHOME=127.0.0.1') -or !$text.Contains('t.MaxFPS = "60"')){
            throw "Missing loopback or test frame-rate limit in $log"
        }
        if($Render -and $i){
            foreach($option in '-RenderOffscreen','-d3d12','-windowed','-ForceRes','-ResX=960','-ResY=540'){
                if($option -cnotin $command.Split(' ')){throw "Missing $option in $log"}
            }
            if($command -match '-nullrhi|-NoShaderCompile' -or
               !$text.Contains('LogD3D12RHI: Chosen D3D12 Adapter') -or
               !$text.Contains('LogD3D12RHI: Display: Creating D3D12 RHI') -or
               !$text.Contains('LogD3D12RHI: InitD3DDevice:')){
                throw "Offscreen D3D12 did not initialize in $log"
            }
        }elseif(!$command.Contains('-nullrhi') -or $text.Contains('LogD3D12RHI: InitD3DDevice:')){
            throw "Expected a headless process in $log"
        }
        if($Delayed){
            foreach($line in 'PktLag set to 60','PktLagVariance set to 20','PktLoss set to 2'){
                if(!$text.Contains("LogNet: $line")){throw "Missing packet simulation $line in $log"}
            }
        }
        if(!$i){$server=$text}
        else{
            if([regex]::Matches($text,"COLLECTOR equipped $mesh slots=").Count -ne 2){throw "Expected one owner model per match in $log"}
            foreach($room in 1,2){
                $arrival=[regex]::Match($text,"ICEGEAR arrival room=$room role=$i target=\S+ pawn=(\S+)")
                $ready=[regex]::Match($text,"ICEGEAR possessed room=$room role=$i target=(\S+) elapsed=(\d+\.\d+)")
                if(!$arrival.Success -or !$ready.Success -or $arrival.Index -ge $ready.Index -or
                   $ready.Index -ge $text.IndexOf("ICEGEAR waiting room=$room role=$i ") -or
                   $arrival.Groups[1].Value -cne $ready.Groups[1].Value){throw "Missing camera handoff for room $room in $log"}
            }
        }
        $rows=[regex]::Matches($text,'ICEGEAR (\w+) room=(\d) role=(\d) mode=(\w+) ids=(\d+,\d+,\d+) hands=(\d) camera=(\d) frost=(\d+) thaw=(\d+)')
        if($rows.Count -ne $sequence.Count){throw "Missing phase evidence in $log"}
        for($j=0;$j -lt $sequence.Count;++$j){
            $g=$rows[$j].Groups
            $phase=$g[1].Value
            $room=$g[2].Value
            $playing=$phase -notin 'waiting','results'
            $hands=if($i -and $playing){3}else{0}
            $camera=[int]($i -and $playing -and !($i -eq 1 -and $phase -in 'frozen','rescue'))
            $ice=if($i -and $phase -in 'frozen','rescue','thawed','results'){9}else{0}
            $thaw=[int]$g[9].Value
            if(!$i -and $phase -eq 'waiting'){$ids[$room]=$g[5].Value}
            if("$phase-$room" -cne $sequence[$j] -or $g[4].Value -cne $Mode -or [int]$g[3].Value -ne $i -or
               $g[5].Value -ne $ids[$room] -or [int]$g[6].Value -ne $hands -or
               [int]$g[7].Value -ne $camera -or [int]$g[8].Value -ne $ice -or
               ($phase -eq 'rescue' -and $thaw -notin 20..90) -or ($phase -ne 'rescue' -and $thaw)){
                throw "Unexpected $phase in $log $($rows[$j].Value)"
            }
        }
    }
    $sessions=[regex]::Matches($server,'STATS session=([A-F0-9]{32})')
    if($sessions.Count -ne 2 -or $sessions[0].Value -eq $sessions[1].Value -or
       [regex]::Matches($server,'ROOM dedicated ready id=\d+ value=1').Count -ne 6 -or
       [regex]::Matches($server,'ROOM dedicated countdown players=3 ready=3 automatic=0 humansOnly=1').Count -ne 2 -or
       [regex]::Matches($server,'ROOM dedicated rematch players=3').Count -ne 1 -or
       [regex]::Matches($server,"FRONT live $Mode players=3 opponents=0").Count -ne 2 -or
       $server.Contains('ROOM dedicated countdown canceled')){throw "Unexpected lifecycle in $Dir"}
    foreach($room in '1','2'){
        $session=$sessions[[int]$room-1].Groups[1].Value
        $stream="$Dir\Server\Saved\Stats\$session.jsonl"
        $rows=@(Get-Content -LiteralPath $stream|ConvertFrom-Json)
        $seq=0
        foreach($event in $rows){
            if($event.session -cne $session -or $event.seq -ne (++$seq) -or $event.map -ne 'Foundry' -or
               $event.profile -ne 'FOUNDRY'){throw "Corrupt chronology in $stream"}
        }
        $joined=@($rows|Where-Object event -eq participant.join)
        $actors=[int[]]$ids[$room].Split(',')
        if($rows[0].event -ne 'round.open' -or $rows[-1].event -ne 'round.close' -or
           !$server.Contains("STATS finished events=$seq dropped=0") -or $joined.Count -ne 3 -or
           (($joined.actor|Sort-Object) -join ',') -ne (($actors|Sort-Object) -join ',')){throw "Invalid roster or stats in $stream"}
        $events=@($rows|Where-Object {$_.event -match '^(objective\.|score\.|round\.win|impact\.damage|gear\.use)'})
        if($room -eq '2'){
            if($events.Count){throw "Unexpected carry-over in $stream"}
            if($Motion -or $server.Contains('-FreezeGearMotion')){
                $blue=@($joined|Where-Object value -eq 1)
                if($blue.Count -ne 1){throw 'Expected exactly one moving blue player'}
                $owner=1+[array]::IndexOf($actors,[int]$blue[0].actor)
                if(!$owner){throw 'Moving player missing from the rematch roster'}
                Confirm-IceMotion $Dir $blue[0].actor $owner
            }
            continue
        }
        $damage=if($Mode -eq 'FREEZE'){'36,36,28,100,100,100,100,100,100'}else{'100,100,100,100,100,100,100'}
        $hits=@($events|Where-Object event -eq impact.damage)
        $score=@($events|Where-Object event -ne impact.damage)
        $a,$b,$c=$actors
        $thawed=@($rows | Where-Object event -eq 'objective.thaw')
        if($thawed.Count -ne 1 -or $rows[$thawed[0].seq].event -ne 'participant.spawn' -or
           $rows[$thawed[0].seq].actor -ne $a){throw "Missing new life after thaw in $stream"}
        if(($hits.value -join ',') -ne $damage -or ($hits|Where-Object actor -ne $a|Where-Object actor -ne $c) -or
           ($score.event -join ',') -ne ('objective.freeze,objective.thaw,'+'objective.freeze,objective.freeze,score.team,'*3+'round.win') -or
           ($score.actor -join ',') -ne "$a,$a,$a,$c,$b,$a,$c,$b,$a,$c,$b,$b" -or
           ($score.value -join ',') -ne '0,0,0,0,1,0,0,2,0,0,3,3' -or
           $score[7].ms-$score[4].ms -lt 990 -or $score[10].ms-$score[7].ms -lt 990 -or
           $score[1].ms-$score[0].ms -lt 3000 -or $score[2].ms-$score[1].ms -lt 990){
            throw "Invalid server freeze, rescue or scoring in $stream"
        }
    }
    $graphics=if($Render){'offscreen D3D12, 960x540 requested'}else{'headless'}
    "PASS $Mode, three perspectives ($graphics), $mesh retained through freeze and thaw, cleared for results and restored in a fresh match"
}

foreach($name in $Modes){
    $modeName=$name.ToUpperInvariant()
    $dir="$folder\$modeName"
    if(!$ReviewRun){Invoke-IceRoom $modeName $dir}
    Confirm-IceRoom $modeName $dir
    if($Appearances){
        . "$PSScriptRoot\ConfirmGearAppearances.ps1"
        $check=Confirm-GearAppearances -Folder $dir -Mode $modeName -Outfits $Appearances
        if(!$ReviewRun){$check|ConvertTo-Json -Depth 5|Set-Content -LiteralPath "$dir\appearances.json"}
    }
}
