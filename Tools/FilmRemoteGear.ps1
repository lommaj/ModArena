#requires -Version 7.4
# A second local client films its replicated copy of the listen host.
# Anchor stages opposing Soldiers in 2Fort. Hammer stages the guest for contact. Translocator aims at open floor.
[CmdletBinding()]
param(
    [ValidateSet('INSTAGIB','INSTAFREEZE','DM','VAULT','WISP','VORTEX','DUET','CHORUS','MINIGUN','HAMMER','TRANSLOCATOR','ANCHOR','RAILPISTOL')][string]$Mode='INSTAGIB',
    [switch]$Reduced,
    [ValidateRange(1024,65535)][int]$Port=17982,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$Stage='C:\MA-Work\Reels',
    [string]$FFmpeg='C:\Program Files\Virtual Desktop Streamer\ffmpeg.exe',
    [switch]$KeepFrames,
    [string]$CheckOnly,
    [switch]$Moving
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=Split-Path $PSScriptRoot -Parent
$Mode=$Mode.ToUpperInvariant()
$vault=$Mode -eq 'VAULT'
$wisp=$Mode -eq 'WISP'
$duet=$Mode -eq 'DUET'
$chorus=$Mode -eq 'CHORUS'
$minigun=$Mode -eq 'MINIGUN'
$hammer=$Mode -eq 'HAMMER'
$translocator=$Mode -eq 'TRANSLOCATOR'
$anchor=$Mode -eq 'ANCHOR'
$pistol=$Mode -eq 'RAILPISTOL'
$circuit=$vault -or $wisp -or $chorus -or $minigun -or $hammer -or $translocator
$vortex=$Mode -eq 'VORTEX'
$launcher=($circuit -and !$minigun -and !$hammer -and !$translocator) -or $vortex -or $anchor
if($Moving -and ($launcher -or $duet -or $minigun -or $hammer -or $translocator -or $pistol)){throw '-Moving supports only DM, INSTAGIB and INSTAFREEZE.'}
$movement=if($Moving){'-moving'}else{''}
$setting=if($Reduced){'low'}else{'full'}
$dir=if($CheckOnly){(Resolve-Path -LiteralPath $CheckOnly).Path}else{
    (New-Item -ItemType Directory -Path "$Stage\Remote-$Mode-$setting$movement-$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
}
Write-Host "Peer evidence $dir"
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $module).Hash
if(!$CheckOnly){
    if(Get-NetUDPEndpoint -LocalPort $Port -ErrorAction SilentlyContinue){throw "UDP $Port in use"}
    $sha | Set-Content -LiteralPath "$dir/module.txt"
    $peers=@{}
    $end=[DateTime]::UtcNow.AddSeconds(160)
    try{
        foreach($role in 'host','observer'){
            $url="127.0.0.1:$Port"
            if($role -eq 'host'){
                $rules=if($anchor -or $pistol){'RelayMode?Arena=2Fort?Mode=CTF'}elseif($circuit -or $duet){'CircuitMode?Arena=Foundry?Mode=DM'}elseif($vortex){'ArenaMode?Arena=Foundry?Mode=DM'}else{"ArenaMode?Arena=Foundry?Mode=$Mode"}
                $url="/Engine/Maps/Entry?game=/Script/ModArena.$rules"+"?Profile=Foundry?Front=Match?BotSlots=0?Practice=0?Target=10?Switches=0?TimeLimit=600?listen"
            }
            $local=(New-Item -ItemType Directory -Path "$dir\$role").FullName
            $psi=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
            $psi.WorkingDirectory=$root
            $psi.UseShellExecute=$false
            $psi.WindowStyle='Hidden'
            $psi.CreateNoWindow=$true
            $psi.RedirectStandardOutput=$true
            $psi.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
            $opts=@("$root\ModArena.uproject",$url,'-game','-MULTIHOME=127.0.0.1','-NoSteam','-unattended','-NoMessaging',
                '-NoTrace','-NoTraceServer','-NoSplash','-nosound','-NoLiveCoding','-nop4','-NoTeamBots','-HumansOnly',
                '-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False','-RenderOffscreen','-d3d12','-windowed','-ForceRes','-ResX=1280','-ResY=720',
                '-NoVSync','-ExecCmds=t.MaxFPS 60','-PulseProof','-ActionAudioProof','-RemoteReel',"-RemoteDir=$dir",
                "-UserDir=$local","-AbsLog=$dir\$role.log")
            if($anchor){$opts+='-RemoteAnchor'}
            if($pistol){$opts+='-RemoteRailPistol'}
            if($duet){$opts+='-RemoteDuet'}
            if($vault){$opts+='-RemoteVault'}
            if($wisp){$opts+='-RemoteWisp'}
            if($chorus){$opts+='-RemoteChorus'}
            if($translocator){$opts+=@('-RemoteTranslocator','-CircuitProof')}
            if($hammer){$opts+=@('-RemoteHammer','-CircuitProof')}
            if($minigun){$opts+='-RemoteMinigun'}
            if($vortex){$opts+='-RemoteVortex'}
            if($Moving){$opts+='-RemoteMoving'}
            if($role -eq 'host'){$opts+="-port=$Port"}elseif($Reduced){$opts+='-RemoteReduced'}
            foreach($arg in $opts){$psi.ArgumentList.Add($arg)}
            $p=[Diagnostics.Process]::Start($psi)
            $peers[$role]=$p
            $p.BeginOutputReadLine()
            if($role -eq 'host'){
                do{
                    Start-Sleep -Milliseconds 250
                    if($p.HasExited -or [DateTime]::UtcNow -gt $end){throw 'Host failed to join'}
                }until((Test-Path "$dir/host.log") -and (Select-String -LiteralPath "$dir/host.log" -SimpleMatch 'SESSION joined slot=0 players=1' -Quiet))
            }
        }
        while($true){
            $alive=0
            foreach($role in $peers.Keys){
                $p=$peers[$role]
                if(!$p.HasExited){++$alive;continue}
                if($p.ExitCode -or !(Select-String -LiteralPath "$dir/$role.log" -Pattern "REMOTE finish role=$role .* reason=complete\s*$" -Quiet)){
                    throw "Failed $role in $dir"
                }
            }
            if(!$alive){break}
            if([DateTime]::UtcNow -gt $end){throw "Timed out in $dir"}
            Start-Sleep -Milliseconds 250
        }
    }finally{
        foreach($p in $peers.Values){
            if(!$p.HasExited){$p.Kill($true);$null=$p.WaitForExit(15000)}
            $p.Dispose()
        }
    }
}
if((Get-Content -LiteralPath "$dir/module.txt") -cne $sha -or (Get-FileHash $module).Hash -cne $sha){throw 'Editor changed'}
$server=Get-Content -LiteralPath "$dir/host.log" -Raw
$client=Get-Content -LiteralPath "$dir/observer.log" -Raw
if($Moving.IsPresent -ne ($client -match 'REMOTE motion ') -or $Moving.IsPresent -ne ($server -match 'REMOTE strafe ')){
    throw 'Moving/stationary evidence mismatch'
}
$want=if($minigun){16}elseif($chorus){12}elseif($duet){4}elseif($circuit -or $anchor -or $pistol){2}elseif($Mode -eq 'DM' -or $vortex){3}else{1}
$expected=if($Reduced -and !$duet -and !$chorus){0}else{$want}
$mesh=@{ANCHOR='SM_Anchor158';TRANSLOCATOR='SM_Translocator158';HAMMER='SM_ImpactHammer158';MINIGUN='SM_Minigun158';CHORUS='SM_Chorus158';DUET='SM_Duet158';INSTAGIB='SM_LanceSleeve';INSTAFREEZE='SM_Glacier158';DM='SM_Pulse158';VAULT='SM_Vault158';WISP='SM_Wisp158';VORTEX='SM_Vortex158'}[$Mode]
$action=@{ANCHOR='anchor';TRANSLOCATOR='translocator';HAMMER='impacthammer';MINIGUN='minigun';CHORUS='chorus';DUET='duet';INSTAGIB='lance';INSTAFREEZE='glacier';DM='pulse';VAULT='vault';WISP='wisp';VORTEX='splash'}[$Mode]
if($pistol){$mesh='SM_RailPistol158'; $action='railpistol'}
$playlist=if($anchor -or $pistol){'CTF'}elseif($launcher -or $duet -or $minigun -or $hammer -or $translocator){'DM'}else{$Mode}
$rows=[regex]::Matches($client,'REMOTE frame (.+)')
$count=$rows.Count
$maxFrames=if($duet){360}elseif($launcher -or $minigun -or $hammer -or $translocator -or $pistol){480}else{120}
$minSpan=if($translocator){45}elseif($duet){100}elseif($pistol){140}else{170}
if($count -lt 120 -or $count -gt $maxFrames){throw 'Incomplete capture'}
$source=[regex]::Match($server,"REMOTE ready role=host mode=$playlist id=(\d+) life=(\d+) guest=(\d+)")
$id=$source.Groups[1].Value
$life=$source.Groups[2].Value
$guest=$source.Groups[3].Value
if(!$source.Success -or $id -eq $guest -or !$client.Contains("REMOTE ready role=observer mode=$playlist id=$id life=$life guest=$guest") -or
   !$server.Contains("REMOTE finish role=host frames=0 accepted=$want reason=complete") -or
   !$client.Contains("REMOTE finish role=observer frames=$count accepted=$expected reason=complete") -or
   $server -notmatch '(?s)REMOTE input LMB down.*REMOTE accepted.*REMOTE input LMB up' -or
   ($server+$client) -match 'PULSE_DROP|Fatal error:|Ensure condition failed'){
    throw 'Peer identity, input or completion mismatch'
}
$slot=if($translocator){11}elseif($hammer){9}elseif($minigun){10}elseif($chorus){3}elseif($wisp){7}elseif($vault){2}elseif($vortex){5}else{0}
$accepted=[regex]::Matches($server,"REMOTE accepted n=(\d+) id=$id life=$life slot=$slot deadline=(\d+\.\d+)")
$sent=[regex]::Matches($server,'PULSE_SEND style=(\d+) alt=\d distance=[\d.]+ contact=1 dedicated=0 cloud=\d xyz=([-\d.,]+)')
$received=[regex]::Matches($client,"PULSE_RECV action=$action type=\w+ style=(\d+) alt=\d distance=[\d.]+ contact=1 reduced=$([int]$Reduced.IsPresent) xyz=([-\d.,]+)")
$cues=[regex]::Matches($client,"ACTION_SOUND source=$id local=0 action=$action alt=\d samples=[1-9]\d*")
if($chorus){
    $sent=[regex]::Matches($server,'PULSE_SEND style=(3) alt=1 distance=[\d.]+ contact=1 dedicated=0 cloud=\d xyz=([-\d.,]+)')
    $received=[regex]::Matches($client,"PULSE_RECV action=chorus type=arc style=(3) alt=1 distance=[\d.]+ contact=1 reduced=$([int]$Reduced.IsPresent) xyz=([-\d.,]+) posed=1")
    if($sent.Count -ne 8 -or $received.Count -ne 8 -or [regex]::Matches($client,'PULSE_RECV action=chorus type=arc ').Count -ne 8){
        throw "Unexpected Chorus links ($($sent.Count) sent, $($received.Count) received)"
    }
}
if($accepted.Count -ne $want -or ((!$launcher -or $anchor) -and ($sent.Count -ne $want -or $received.Count -ne $want)) -or $cues.Count -ne $want){
    throw "Shot counts (confirmed, sent, received, cues): $($accepted.Count), $($sent.Count), $($received.Count), $($cues.Count)"
}
function Get-PeerDistance([double[]]$A,[double[]]$B){
    if($A.Count -ne 3 -or $B.Count -ne 3){throw 'Bad vector'}
    [math]::Sqrt([math]::Pow($A[0]-$B[0],2)+[math]::Pow($A[1]-$B[1],2)+[math]::Pow($A[2]-$B[2],2))
}
for($i=0;(!$launcher -or $chorus -or $anchor) -and $i -lt $sent.Count;++$i){
    $a=$sent[$i].Groups
    $b=$received[$i].Groups
    $from=$a[2].Value.Split(',')
    $to=$b[2].Value.Split(',')
    if([int]$accepted[$i].Groups[1].Value -ne $i+1 -or $a[1].Value -ne $b[1].Value -or
       (Get-PeerDistance $from[0..2] $to[0..2]) -gt .12 -or (Get-PeerDistance $from[3..5] $to[3..5]) -gt .12){
        throw "Mismatch in transmitted shot $i"
    }
}
$seen=@{}
$low=1000.
$high=0.
$lastEngine=-1
$travel=0.
$flash=0.
$first=-1.
$last=-1.
$seq=0
$peakStep=0.
$release=0.
foreach($row in $rows){
    $r=@{}
    foreach($pair in $row.Groups[1].Value.Trim().Split(' ')){
        $k,$v=$pair.Split('=',2)
        $r.Add($k,$v)
    }
    $x=-[double]$r.stroke.Split(',')[0]
    if([int]$r.f -ne $seen.Count -or [double]$r.t -le $last -or $r.id -ne $id -or $r.life -ne $life -or
       $r.mesh -cne $mesh -or $r.action -cne "$($mesh)_Action" -or $r.socket -notin 'hand_r','lowerarm_r' -or
       [int]$r.reduced -ne [int]$Reduced.IsPresent -or [int]$r.clear -ne 1 -or [int]$r.field -ne 1 -or
       [double]$r.span -lt $minSpan -or [int]$r.fov -ne 48 -or [int]$r.seq -lt $seq -or [int]$r.seq -gt $expected){
        throw "Unexpected pose $($r.f)"
    }
    if($first -lt 0){$first=[double]$r.t}else{$peakStep=[math]::Max($peakStep,[double]$r.t-$last)}
    $last=[double]$r.t
    $travel=[math]::Max($travel,$x)
    $release=$x
    $flash=[math]::Max($flash,[double]$r.flash)
    $seq=[int]$r.seq
    $light=($r.signal.Split(',')|Measure-Object -Sum).Sum
    $low=[math]::Min($low,$light)
    $high=[math]::Max($high,$light)
    if($lastEngine -ge 0 -and [long]$r.engine -ne $lastEngine+1){throw 'Skipped a rendered frame'}
    $lastEngine=[long]$r.engine
    $seen.Add($r.engine,$r)
}
if(!$launcher -and !$duet -and !$minigun -and !$hammer -and !$translocator -and !$pistol -and $Mode -ne 'DM' -and ($low -ge 1 -or $light -lt 4)){throw 'Rail signal did not discharge and recover'}
if($Mode -eq 'DM' -and !$Reduced -and ($high -lt 5 -or $light -ge 4)){throw 'Pulse meter did not respond and recover'}
$gap=$null
$time=$last-$first
if($seq -ne $expected -or $release -gt .05 -or $time -le 0 -or $client -match '(?:BEAM|PULSE)_DRAW .*valid=0'){
    throw 'Missing recovery, invalid geometry, or wrong action count'
}
if($chorus){
    $keys=[regex]::Matches($server,'REMOTE (?:input [LR]MB (?:down|up)|accepted .+)')
    if($server -notmatch '(?s)REMOTE pickup slot=3 before=0 after=45 pad=2\b.*REMOTE input Four down.*REMOTE input Four up.*REMOTE input LMB down' -or
       $keys.Count -ne 16 -or $keys[0].Value -ne 'REMOTE input LMB down' -or $keys[5].Value -ne 'REMOTE input LMB up' -or
       $keys[6].Value -ne 'REMOTE input RMB down' -or $keys[15].Value -ne 'REMOTE input RMB up'){throw 'Expected Chorus pickup and two sustained inputs'}
    for($i=0;$i -lt $want;++$i){
        $alt=[int]($i -ge 4)
        $d=[double]$accepted[$i].Groups[2].Value
        $period=if($alt){.065}else{.110}
        if([int]$accepted[$i].Groups[1].Value -ne $i+1 -or $cues[$i].Value -notmatch " alt=$alt " -or
           $keys[1+$i+2*$alt].Value.Trim() -ne "$($accepted[$i].Value) alt=$alt ammo=$(44-$i)" -or
           ($i -and $i -ne 4 -and ($d-$previous -lt $period-.001 -or $d-$previous -gt $period+.04)) -or
           ($i -eq 4 -and $d-$previous -lt .60)){throw "Incorrect Chorus primary or link cadence, debit or cue at $i"}
        $previous=$d
    }
    $banks=[regex]::Matches($client,'REMOTE chorus f=(\d+) seq=(\d+) beam=([01]) lower=([-\d.,]+) angle=([-\d.]+) pivot=([\d.]+) headPx=([\d.]+)')
    $atlases=[regex]::Matches($client,'REMOTE atlas f=(\d+) body=(\d+) rotor=(\d+)')
    if($banks.Count -ne $count -or $atlases.Count -ne $count){throw 'Missing Chorus frame evidence'}
    $turn=0.
    $index=0
    $settled=0
    $onsets=@{}
    $startAngle=0.
    $ceiling=if($Reduced){1.447}else{3.121}
    for($i=0;$i -lt $count;++$i){
        $m=$banks[$i].Groups
        $maps=$atlases[$i].Groups
        $pose=$seen[[regex]::Match($rows[$i].Value,'engine=(\d+)').Groups[1].Value]
        $n=[int]$pose.seq
        $angle=[double]$m[5].Value
        if([int]$maps[1].Value -ne $i -or [int]$maps[2].Value -lt 1024 -or [int]$maps[3].Value -lt 1024 -or
           [int]$m[1].Value -ne $i -or [int]$m[2].Value -ne $n -or [int]$m[3].Value -ne [int]($n -gt 4) -or
           [double]$m[6].Value -gt .01 -or [double]$m[7].Value -lt 160 -or $n -gt $index+1 -or ($i -lt 30 -and $n) -or
           $angle -lt $turn-.02 -or $angle -gt 90*$n+.02 -or ($Reduced -and [math]::Abs($angle) -gt .02)){
            throw "Invalid Chorus mount, collar, sequence or texture at $i"
        }
        [double[]]$top=$pose.signal.Split(',')
        [double[]]$bottom=$m[4].Value.Split(',')
        foreach($rgb in $top,$bottom){
            if($rgb.Count -ne 3 -or $rgb[1] -lt .419 -or $rgb[1] -gt $ceiling -or
               [math]::Abs($rgb[0]-.086*$rgb[1]) -gt .001 -or [math]::Abs($rgb[2]-.47*$rgb[1]) -gt .001){
                throw "Chorus bank color or intensity at $i"
            }
        }
        $idle=$top[1] -le .421 -and $bottom[1] -le .421
        if((!$n -and !$idle) -or ($n -le 4 -and (($n%2 -and $bottom[1] -gt .421) -or (!($n%2) -and $top[1] -gt .421))) -or
           ($n -gt 4 -and ([math]::Abs($top[1]-$bottom[1]) -gt .001 -or ($n -lt 12 -and $top[1] -lt .5)))){
            throw "Chorus bank alternation or continuous link at $i"
        }
        if($n -ne $index){
            if((!$Reduced -and $index -and $turn-$startAngle -lt 45) -or
               [math]::Max($top[1],$bottom[1]) -lt $ceiling*.60){throw "Chorus missing index or initial bank response at $i"}
            $startAngle=$turn
            $onsets.Add($n,$pose)
        }
        if($idle -and $n -eq 12 -and [math]::Abs($angle-$turn) -lt .001){++$settled}else{$settled=0}
        $turn=$angle
        $index=$n
    }
    if($onsets.Count -ne 12 -or $settled -lt 15 -or (!$Reduced -and ($turn -lt 900 -or $turn-$startAngle -lt 45))){
        throw "Chorus incomplete banks, recovery or rotation ($turn degrees)"
    }
    # Recover the rendered path from the connected segments. Draw order can
    # wrap the effect pool. Full FX draws a second layer over the same path.
    $bases=[regex]::Matches($client,"REMOTE origin id=$id life=$life delta=[\d.]+ engine=(\d+)")
    $draws=[regex]::Matches($client,'REMOTE draw span=1 start=([-\d.,]+) end=([-\d.,]+) engine=(\d+)')
    $segments=if($Reduced){4}else{8}
    $layers=if($Reduced){1}else{2}
    if($bases.Count -ne 8 -or $draws.Count -ne 8*$segments*$layers){throw "Expected 8 Chorus paths, got $($bases.Count) origins and $($draws.Count) spans"}
    $beamGap=$beamEnd=0.
    $priorEngine=0
    for($i=0;$i -lt 8;++$i){
        $engine=$bases[$i].Groups[1].Value
        $pose=$seen[$engine]
        $spans=@($draws|Where-Object {$_.Groups[3].Value -eq $engine})
        if(!$pose -or [long]$engine -le $priorEngine -or $onsets[$i+5].engine -ne $engine -or $spans.Count -ne $segments*$layers){
            throw "Missing linked Chorus draw on engine $engine"
        }
        $priorEngine=[long]$engine
        $point=$pose.tip.Split(',')
        $hit=$received[$i].Groups[2].Value.Split(',')[3..5]
        for($j=0;$j -lt $segments;++$j){
            $limit=if($j){.02}else{.5}
            $part=@($spans|Where-Object {(Get-PeerDistance $point $_.Groups[1].Value.Split(',')) -le $limit})
            if($part.Count -ne $layers){throw "Chorus segment $j detached on engine $engine"}
            $next=$part[0].Groups[2].Value.Split(',')
            if((Get-PeerDistance $point $hit)-(Get-PeerDistance $next $hit) -lt 10){throw "Short or reversed Chorus span on engine $engine"}
            foreach($layer in $part){
                if((Get-PeerDistance $next $layer.Groups[2].Value.Split(',')) -gt .02){throw 'Divergent Chorus link layers'}
                if(!$j){$beamGap=[math]::Max($beamGap,(Get-PeerDistance $point $layer.Groups[1].Value.Split(',')))}
            }
            $point=$next
        }
        $beamEnd=[math]::Max($beamEnd,(Get-PeerDistance $point $hit))
        if($beamEnd -gt .05){throw "Chorus link missed contact on engine $engine"}
    }
}elseif($wisp){
    if($server -notmatch "(?s)REMOTE pickup slot=7 before=0 after=16 pad=6\b.*REMOTE input Eight down.*REMOTE input Eight up.*REMOTE input LMB down.*REMOTE accepted n=1 id=$id life=$life slot=7 deadline=[\d.]+ alt=0 cells=6 ammo=10\b.*REMOTE input LMB up.*REMOTE input RMB down.*REMOTE accepted n=2 id=$id life=$life slot=7 deadline=[\d.]+ alt=1 cells=3 ammo=8\b.*REMOTE input RMB up" -or
       $cues[0].Value -notmatch ' alt=0 ' -or $cues[1].Value -notmatch ' alt=1 '){
        throw 'Missing Wisp pickup, primary fan, grenade release or remote cues'
    }
    $meters=[regex]::Matches($client,'REMOTE wisp f=(\d+) count=(\d+) release=([01]) grenades=([01]) drum=([-\d.]+)')
    $atlases=[regex]::Matches($client,'REMOTE atlas f=(\d+) body=(\d+) rotor=(\d+)')
    if($meters.Count -ne $count -or $atlases.Count -ne $count){throw 'Missing Wisp observations'}
    $states=[Collections.Generic.List[string]]::new()
    $turn=0.
    for($i=0;$i -lt $count;++$i){
        $m=$meters[$i].Groups
        $maps=$atlases[$i].Groups
        $angle=[double]$m[5].Value
        $state="$($m[2].Value)/$($m[3].Value)/$($m[4].Value)"
        if(!$states.Count -or $states[-1] -ne $state){$states.Add($state)}
        if([int]$maps[1].Value -ne $i -or [int]$maps[2].Value -lt 1024 -or [int]$maps[3].Value -lt 1024 -or
           [int]$m[1].Value -ne $i -or $rows[$i].Value -notmatch " signal=$($m[2].Value)\.00000,0\.00000,0\.00000 " -or
           $angle -lt $turn-.02 -or $angle -gt 420.02 -or ($Reduced -and [Math]::Abs($angle) -gt .02)){
            throw "Wisp atlas, drum or meter mismatch at $i"
        }
        $turn=$angle
    }
    if(($states -join ',') -ne '0/0/0,1/0/0,2/0/0,3/0/0,4/0/0,5/0/0,6/1/0,0/0/0,3/1/1,0/0/0' -or
       (!$Reduced -and $turn -lt 419.98)){throw "Unexpected Wisp load or recovery $states ($turn degrees)"}
}elseif($vault){
    $turn=& "$PSScriptRoot/ConfirmVaultReel.ps1" -Server $server -Client $client -Poses $seen -Reduced:$Reduced
}elseif($vortex){
    if($server -notmatch '(?s)REMOTE pickup slot=5 before=0 after=12 pad=4\b.*REMOTE input Six down.*REMOTE input Six up.*REMOTE input LMB down' -or
       $server -match 'REMOTE input RMB' -or $client -match 'REMOTE flash ' -or $flash -gt 0){
        throw 'Expected Vortex pad, slot and held primary without a separate flash card'
    }
    $events=[regex]::Matches($server,"REMOTE accepted n=(\d+) id=$id life=$life slot=5 deadline=([\d.]+) alt=0 ammo=(\d+)")
    if($events.Count -ne $want){throw 'Missing Vortex ammo or primary evidence'}
    for($i=0;$i -lt $want;++$i){
        $m=$events[$i].Groups
        if([int]$m[1].Value -ne $i+1 -or [int]$m[3].Value -ne 11-$i -or $cues[$i].Value -notmatch ' alt=0 ' -or
           ($i -and [math]::Abs([double]$m[2].Value-[double]$events[$i-1].Groups[2].Value-.8) -gt .08)){
            throw "Vortex shot $i cadence, trigger or ammo mismatch"
        }
    }
    $drums=[regex]::Matches($client,'REMOTE vortex f=(\d+) drum=([-\d.]+)')
    $atlases=[regex]::Matches($client,'REMOTE atlas f=(\d+) body=(\d+) rotor=(\d+)')
    if($drums.Count -ne $count -or $atlases.Count -ne $count){throw 'Missing Vortex observations'}
    $turn=0.
    $indexingShots=@{}
    for($i=0;$i -lt $count;++$i){
        $maps=$atlases[$i].Groups
        $angle=[double]$drums[$i].Groups[2].Value
        $n=[int][regex]::Match($rows[$i].Value,' seq=(\d+) ').Groups[1].Value
        if([int]$maps[1].Value -ne $i -or [int]$maps[2].Value -lt 1024 -or [int]$maps[3].Value -lt 1024 -or
           [int]$drums[$i].Groups[1].Value -ne $i -or $angle -lt $turn-.02 -or $angle -gt 60*$n+.02){
            throw "Vortex drum or atlas mismatch at $i"
        }
        if($angle -gt 60*($n-1)+1 -and $angle -lt 60*$n-1){$indexingShots[$n]=$true}
        $turn=$angle
    }
    if($indexingShots.Count -ne $expected -or [math]::Abs($turn-60*$expected) -gt .02){throw 'Missing Vortex indexing or recovery'}
}
if($launcher){
    # Pair each first visual with the socket sampled independently on that
    # engine frame. A projectile can precede the skeletal mesh's final tick.
    $proxies=[regex]::Matches($client,"REMOTE proxy f=(\d+) id=(\d+) owner=$id alt=([01]) at=([-\d.,]+) scale=([\d.]+) visible=1 gap=([\d.]+) engine=(\d+) object=(\d+)")
    $flights=if($chorus){4}elseif($wisp){9}else{$want}
    if($proxies.Count -ne $flights){throw "Expected $flights visible first-frame $Mode meshes, got $($proxies.Count)"}
    $samples=[regex]::Matches($client,'REMOTE projection f=(\d+) id=(\d+) gapPx=([\d.]+) headPx=([\d.]+) diameterPx=([\d.]+)')
    if(!$wisp -and $samples.Count -ne $flights){throw 'Missing projected launch samples'}
    $maxPx=0.
    $minPx=$minHead=$minTrail=[double]::PositiveInfinity
    $lastShot=-1.
    $flightIds=@{}
    $objects=@{}
    $gap=0.
    for($i=0;$i -lt $proxies.Count;++$i){
        $proxy=$proxies[$i].Groups
        $flightIds.Add($proxy[2].Value,$true)
        $pose=$seen[$proxy[7].Value]
        if(!$pose -or [int]$pose.f -lt 30 -or $proxy[1].Value -ne $pose.f){throw "$Mode proxy $i outside the take"}
        # Bolt transforms arrive via replicated orbs, independently of the
        # action cue. Keep each launch within half a shot of its own bank.
        if($chorus -and [math]::Abs([double]$pose.t-[double]$onsets[$i+1].t) -gt .055){throw "Chorus bank and bolt out of sync at $i"}
        $at=[double[]]$proxy[4].Value.Split(',')
        $rendered=Get-PeerDistance $at $pose.tip.Split(',')
        $alt=($wisp -and $i -ge 6) -or (($vault -or $anchor) -and $i -eq 1)
        if([int]$proxy[3].Value -ne [int]$alt -or [math]::Abs([double]$proxy[5].Value-.10) -gt .001 -or
           [math]::Abs([double]$proxy[6].Value-$rendered) -gt .001 -or $rendered -gt 4.){
            throw "Incorrect first visible proxy at launch $i, gap $rendered cm"
        }
        $eye=[double[]]$pose.eye.Split(',')
        $look=[double[]]$pose.look.Split(',')
        $depth=0.
        for($j=0;$j -lt 3;++$j){$depth+=($at[$j]-$eye[$j])*($look[$j]-$eye[$j])}
        $depth/=Get-PeerDistance $eye $look
        if(!$wisp){
            $proj=$samples[$i].Groups
            $diameter=if($chorus){13.6}elseif($vault){if($alt){17.28}else{12.8}}else{12.4}
            $size=$diameter*[double]$proxy[5].Value*640/[math]::Tan(24*[math]::PI/180)/$depth
            if($proj[1].Value -ne $pose.f -or $proj[2].Value -ne $proxy[2].Value -or [double]$proj[3].Value -gt 36 -or
               [double]$proj[4].Value -lt 160 -or $size -lt 3 -or [math]::Abs([double]$proj[5].Value-$size) -gt .01 -or
               [double]$pose.t -le $lastShot -or ($vortex -and $i -and [math]::Abs([double]$pose.t-$lastShot-.8) -gt .15)){
                throw "Incorrect first projection or cadence at $i"
            }
            $lastShot=[double]$pose.t
            $maxPx=[math]::Max($maxPx,[double]$proj[3].Value)
            $minHead=[math]::Min($minHead,[double]$proj[4].Value)
            $minPx=[math]::Min($minPx,$size)
        }
        $objects.Add($proxy[8].Value,@{depth=$depth;alt=$proxy[3].Value;engine=$pose.engine;mesh=$false;trail=$false})
        Write-Host "$Mode observer frame $($pose.f) first visible gap $rendered cm"
        $gap=[math]::Max($gap,$rendered)
    }
    $prefix=if($anchor){'EXIT mesh view=world form=Anchor'}elseif($chorus){'EXIT mesh view=world form=Chorus'}elseif($wisp){'WISP mesh view=world'}elseif($vault){'EXIT mesh view=world form=Vault'}else{'EXIT mesh view=world form=Vortex'}
    if($chorus -and [regex]::Matches($client,[regex]::Escape($prefix)).Count -ne $flights){
        throw 'Expected exactly one Chorus exit for each visible bolt'
    }
    foreach($event in [regex]::Matches($client,"$prefix alt=([01]) id=(\d+) engine=(\d+) visible=(\d) scale=([\d.]+) depth=([-\d.]+) gap=([\d.]+)")){
        $m=$event.Groups
        $obj=$objects[$m[2].Value]
        if(!$obj -or $obj.engine -ne $m[3].Value -or $obj.alt -ne $m[1].Value -or $m[4].Value -ne '1' -or
           [math]::Abs([double]$m[5].Value-.10) -gt .001 -or [math]::Abs([double]$m[6].Value-$obj.depth) -gt .1 -or
           [double]$m[7].Value -gt .05){throw "Invalid $Mode mesh sample $event"}
        if($chorus -and $obj.mesh){throw 'Duplicate Chorus exit for the same bolt'}
        $obj.mesh=$true
    }
    $trail=if($wisp){'WISP'}else{'EXIT'}
    foreach($event in [regex]::Matches($client,"$trail trail id=(\d+) ahead=([-\d.]+)")){
        $obj=$objects[$event.Groups[1].Value]
        if(!$obj -or $obj.trail -or [double]$event.Groups[2].Value -lt 0){throw "Invalid first $Mode trail $event"}
        $minTrail=[math]::Min($minTrail,[double]$event.Groups[2].Value)
        $obj.trail=$true
    }
    foreach($obj in $objects.Values){
        if(!$obj.mesh -or $obj.trail -ne (!$Reduced -and !$chorus)){throw "Missing $Mode mesh or incorrect first trail state"}
    }
}elseif(!$duet -and !$minigun -and !$hammer -and !$translocator -and !$pistol -and $Mode -ne 'DM'){
    $draw=[regex]::Matches($client,"REMOTE draw span=$([int]$Reduced.IsPresent) start=([-\d.,]+) end=([-\d.,]+) engine=(\d+)")
    if($draw.Count -ne 1 -or $client -notmatch "REMOTE origin id=$id life=$life delta="){throw 'Missing first rendered beam'}
    $parts=$draw[0].Groups
    $pose=$seen[$parts[3].Value]
    if(!$pose){throw 'First beam is outside the take'}
    $gap=Get-PeerDistance $parts[1].Value.Split(',') $pose.tip.Split(',')
    $endError=Get-PeerDistance $parts[2].Value.Split(',') $to[3..5]
    Write-Host "First beam frame $($pose.f) gap $gap cm, end error $endError cm"
    if($gap -gt .5 -or $endError -gt .05){throw 'Remote beam missed its visible lip or original impact'}
}elseif(!$duet -and !$hammer -and !$translocator -and !$pistol){
    # Pair the trace base with its actual posed tick, before the glint advances.
    $origins=[regex]::Matches($client,"REMOTE origin id=$id life=$life delta=[\d.]+ engine=(\d+)")
    $draws=[regex]::Matches($client,'\[\s*(\d+)\]LogTemp: Display: PULSE_DRAW span=[01] length=[\d.]+ path=[\d.]+ valid=1 origin=([-\d.,]+)')
    if($origins.Count -ne $want -or $draws.Count -ne $want){throw 'Missing Pulse origins or draws'}
    $gap=0.
    for($i=0;$i -lt $want;++$i){
        $engine=$origins[$i].Groups[1].Value
        $pose=$seen[$engine]
        if(!$pose -or [int]$engine%1000 -ne [int]$draws[$i].Groups[1].Value){throw "Pulse draw outside pose $engine"}
        $gap=[math]::Max($gap,(Get-PeerDistance $draws[$i].Groups[2].Value.Split(',') $pose.tip.Split(',')))
    }
    if($gap -gt .5){throw "Remote Pulse missed the animated lip by $gap cm"}
}
$flashes=0
if($Mode -eq 'DM' -or $anchor -or $pistol -or ($circuit -and !$hammer -and !$translocator)){
    $cards=[regex]::Matches($client,'REMOTE flash f=(\d+) visible=(\d) radial=([.\d]+) near=([.\d-]+) far=([.\d-]+)')
    if($cards.Count -ne $count){throw 'Incomplete flash visibility record'}
    $show=$false
    for($i=0;$i -lt $cards.Count;++$i){
        $v=$cards[$i].Groups
        # AddGunFlash's crossed cards run from .22-.70*1.60 to .22+5.60*1.60
        # on Wisp's 1.25x world mount. Verify both endpoints at the actual lip.
        $near=[double]$v[4].Value
        $far=[double]$v[5].Value
        $bad=if($minigun){[Math]::Abs($near+.46875) -gt .01 -or [Math]::Abs($far-6.225) -gt .01}
             elseif($anchor){[Math]::Abs($near+1.02) -gt .01 -or [Math]::Abs($far-10.635) -gt .01}
             elseif($pistol){[Math]::Abs($near+.36375) -gt .01 -or [Math]::Abs($far-5.385) -gt .01}
             elseif($wisp){[Math]::Abs($near+1.125) -gt .01 -or [Math]::Abs($far-11.475) -gt .01}
             else{[Math]::Abs($near) -gt 1 -or $far -gt 9 -or $far -lt 1}
        if([int]$v[1].Value -ne $i -or [double]$v[3].Value -gt .1 -or $bad){throw "Flash geometry outside bore at $i"}
        $lit=$v[2].Value -eq '1'
        if($minigun){
            # A new shot may arrive before the preceding card goes dark.
            $fired=[int]$seen[($lastEngine-$count+1+$i).ToString()].seq -gt $flashes
            if($lit -ne ($fired -or ($i -and [double]$seen[($lastEngine-$count+$i).ToString()].flash -gt 0))){
                throw "Missing or unexpected Minigun flash at $i"
            }
            $record=$seen[($lastEngine-$count+1+$i).ToString()]
            $remaining=if($fired){.038}elseif($i){[double]$seen[($lastEngine-$count+$i).ToString()].flash}else{0.}
            if([math]::Abs([double]$record.flash-[math]::Max(0.,$remaining-[double]$record.dt)) -gt .00002){
                throw "Minigun flash clock mismatch at $i"
            }
            if($fired){++$flashes}
        }elseif($lit -and !$show){++$flashes}
        if($lit -and ($i -lt 30 -or $i -ge $count-1)){throw 'Flash persisted outside firing window'}
        if($lit -and $circuit -and $rows[$i].Value -notmatch " seq=$flashes "){throw "Flash on wrong shot at $i"}
        $show=$lit
    }
    # The grenade lob deliberately suppresses the world flash.
    $litShots=if($chorus){if($Reduced){0}else{4}}elseif(($anchor -or $wisp) -and !$Reduced){1}else{$expected}
    if($flashes -ne $litShots){throw "Observed $flashes mounted flashes, expected $litShots"}
}
if($Reduced){
    if($flash -gt 0 -or $travel -gt .01){throw 'Unexpected motion in reduced FX'}
}elseif(!$launcher -and !$minigun -and !$translocator -and $travel -lt .1){throw 'No visible mechanism motion'}
$summary=[ordered]@{mode=$Mode;setting=$setting;module=$sha;shots=$want;player=$id;life=$life;travelCm=$travel;
    muzzleErrorCm=$gap;seconds=$time;peakStepMs=1000*$peakStep;flash=$flash;visibleFlashes=$flashes;frames=$rows.Count}
# Reproject the stationary 1280x720, 48 degree view from world coordinates.
function Get-PeerPixel($Record, [double[]]$Point, [switch]$WithDepth){
    [double[]]$eyePoint=$Record.eye.Split(',')
    [double[]]$lookPoint=$Record.look.Split(',')
    $lensRange=Get-PeerDistance $eyePoint $lookPoint
    if($lensRange -lt 1 -or $Point.Count -ne 3){throw 'Invalid peer projection inputs'}
    $axis=foreach($k in 0..2){($lookPoint[$k]-$eyePoint[$k])/$lensRange}
    $horizontal=[math]::Sqrt($axis[0]*$axis[0]+$axis[1]*$axis[1])
    if($horizontal -lt .001){throw 'Invalid peer camera orientation'}
    $offset=foreach($k in 0..2){$Point[$k]-$eyePoint[$k]}
    $along=($offset[0]*$axis[0]+$offset[1]*$axis[1])/$horizontal
    $depth=$along*$horizontal+$offset[2]*$axis[2]
    if(![double]::IsFinite($depth) -or $depth -lt 10){throw 'peer sample behind near plane'}
    $focal=640./([math]::Tan([math]::PI*24/180)*$depth)
    640.+$focal*($offset[1]*$axis[0]-$offset[0]*$axis[1])/$horizontal
    360.-$focal*($horizontal*$offset[2]-$along*$axis[2])
    if($WithDepth){$depth}
}
if($anchor -or $pistol){
    function Read-SoldierRows([string]$Text,[string]$Label){
        foreach($m in [regex]::Matches($Text,"REMOTE $Label (.+)")){
            $data=@{}
            foreach($item in $m.Groups[1].Value.Trim().Split(' ')){
                $key,$value=$item.Split('=',2)
                if($value -notmatch '^-?\d+(?:\.\d+)?(?:,-?\d+(?:\.\d+)?)*$'){throw "Malformed Soldier $Label $item"}
                $data.Add($key,$value)
            }
            $data
        }
    }
    function Get-SlideStep([double]$Lo,[double]$Hi,[double]$Value){
        $u=[Math]::Clamp(($Value-$Lo)/($Hi-$Lo),0.,1.)
        $u*$u*(3-2*$u)
    }
}
if($pistol){
    function Get-PistolSeparation([double[]]$A,[double[]]$B){
        if($A.Count -ne 2 -or $B.Count -ne 2){throw 'Missing pistol screen point'}
        [math]::Sqrt([math]::Pow($A[0]-$B[0],2)+[math]::Pow($A[1]-$B[1],2))
    }
    $stageRows=@(Read-SoldierRows $server stage)
    $hits=@(Read-SoldierRows $server impact)
    $poses=@(Read-SoldierRows $client pistol)
    $maps=@(Read-SoldierRows $client atlas)
    $rays=@(Read-SoldierRows $client pistolRay)
    $typed=@([regex]::Matches($server,'REMOTE input (.+)')|ForEach-Object{$_.Groups[1].Value.Trim()})
    $guestKeys=@([regex]::Matches($client,'REMOTE input (.+)')|ForEach-Object{$_.Groups[1].Value.Trim()})
    $lanes=if($Reduced){1}else{2}
    $origins=[regex]::Matches($client,"REMOTE origin id=$id life=$life delta=([\d.]+) engine=(\d+)")
    $draws=[regex]::Matches($client,'\[\s*(\d+)\]LogTemp: Display: PULSE_DRAW span=0 length=32\.00 path=(\d+\.\d+) valid=1\b')
    $receivedAt=[regex]::Matches($client,"\[\s*(\d+)\]LogTemp: Display: PULSE_RECV action=railpistol type=pulse style=8 alt=0 .+ posed=1\b")
    if(($typed -join ',') -ne 'Nine down,Nine up,LMB down,LMB up,LMB down,LMB up' -or ($guestKeys -join ',') -ne 'Six down,Six up' -or
       $stageRows.Count -ne 2 -or $hits.Count -ne 2 -or $poses.Count -ne $count -or $maps.Count -ne $count -or
       $origins.Count -ne 2*$lanes -or $draws.Count -ne 2*$lanes -or $receivedAt.Count -ne 2 -or
       [regex]::Matches($client,'REMOTE origin ').Count -ne $origins.Count -or
       [regex]::Matches($client,'PULSE_DRAW ').Count -ne $draws.Count -or [regex]::Matches($server,'REMOTE accepted ').Count -ne 2 -or
       [regex]::Matches($client,'PULSE_RECV ').Count -ne 2 -or [regex]::Matches($server,'PULSE_SEND ').Count -ne 2 -or
       ($client+$server) -match 'BEAM_DRAW |REMOTE (?:proxy|pickup|draw|glint) |COLLECTOR procedural fallback for .+RailPistol'){
        throw 'Missing or unexpected Engineer input, damage or pulse evidence'
    }
    $targetLife=$stageRows[0].life
    for($i=0;$i -lt 2;++$i){
        $n=$i+1
        $prep=$stageRows[$i]; $hit=$hits[$i]
        if($prep.n -ne "$n" -or $prep.guest -ne $guest -or $prep.life -ne $targetLife -or
           [int]$prep.hp -ne 150-16*$i -or [int]$prep.armor -ne 100-16*$i -or
           (Get-PeerDistance $prep.at.Split(',') @(390.,-800.,90.15)) -gt 1. -or
           $hit.n -ne "$n" -or $hit.guest -ne $guest -or $hit.life -ne $targetLife -or $hit.barrier -ne '0' -or
           [int]$hit.hp -ne 150-16*$n -or [int]$hit.armor -ne 100-16*$n -or
           $server -notmatch "$([regex]::Escape($accepted[$i].Value)) alt=0 role=8 ammo=$(15-$i) spare=64\b" -or
           $cues[$i].Value -notmatch ' alt=0 ' -or ($i -and [double]$accepted[$i].Groups[2].Value-[double]$accepted[0].Groups[2].Value -lt .289)){
            throw "Incorrect Engineer ammo, damage or shooter at shot $n"
        }
        foreach($event in $sent[$i],$received[$i]){
            [double[]]$xyz=$event.Groups[2].Value.Split(',')
            $range=[double]([regex]::Match($event.Value,'distance=([\d.]+)').Groups[1].Value)
            # The guest can still move slightly after the first knockback.
            # Check the ray itself and the target capsule instead of forcing
            # the second contact onto the original surface point.
            if($event.Value -notmatch 'style=8 alt=0 ' -or $xyz.Count -ne 6 -or
               (Get-PeerDistance $xyz[0..2] @(-390.,-800.,156.15)) -gt 1. -or
               [math]::Abs($xyz[3]-356.) -gt 34. -or [math]::Abs($xyz[4]+800.) -gt .1 -or
               [math]::Abs($xyz[5]-$xyz[2]+($xyz[3]-$xyz[0])*[math]::Tan([math]::PI/60)) -gt .15 -or
               [math]::Abs($range-(Get-PeerDistance $xyz[0..2] $xyz[3..5])) -gt .15){
                throw "Off-target pistol transmission $n"
            }
        }
    }
    $base=$lastEngine-$count+1
    $idle=$seen[$base.ToString()]
    $peaks=@(0.,0.,0.); $started=@{}; $damaged=@{}
    $cycle=$state=0; $age=1.; $remain=0.
    $minHead=10000.; $maxSeat=0.; $bodyFloor=$slideFloor=2048; $maxScreenSpan=0.
    for($f=0;$f -lt $count;++$f){
        $pose=$seen[($base+$f).ToString()]
        $p=$poses[$f]; $tex=$maps[$f]
        # Normal world LOD on the compact sidearm. Report the measured
        # residency separately from the full-size owner atlas requirement.
        $bodyFloor=[math]::Min($bodyFloor,[int]$tex.body)
        $slideFloor=[math]::Min($slideFloor,[int]$tex.rotor)
        $maxScreenSpan=[math]::Max($maxScreenSpan,[double]$pose.span)
        if([int]$p.f -ne $f -or $p.engine -ne $pose.engine -or $p.role -ne '8' -or $p.guest -ne $guest -or
           $p.life -ne $targetLife -or $p.barrier -ne '0' -or $pose.socket -cne 'hand_r' -or
           $pose.look -ne $idle.look -or $pose.eye -ne $idle.eye -or [double]$p.rear -lt 0 -or [double]$p.rear -gt .05 -or
           (Get-PeerDistance $p.bore.Split(',') @(27.,0.,1.2)) -gt .01 -or [int]$tex.f -ne $f -or
           $tex.body -notin '512','1024','2048' -or $tex.rotor -notin '512','1024','2048' -or
           [int]$tex.body -lt 2.*[double]$pose.span -or [int]$tex.rotor -lt 2.*[double]$pose.span -or
           $rows[$f].Value -match 'NaN|Infinity|(?i:\binf\b)'){throw "Wrong pistol or grip at $f"}
        $tip=Get-PeerPixel $pose $pose.tip.Split(',')
        $head=Get-PeerPixel $pose $p.head.Split(',')
        $separation=Get-PistolSeparation $tip $head
        if((Get-PistolSeparation $tip $pose.tipPx.Split(',')) -gt .02 -or
           [math]::Abs($separation-[double]$p.headPx) -gt .03 -or $separation -lt 140. -or
           [math]::Abs((Get-PistolSeparation $tip $pose.gripPx.Split(','))-[double]$pose.span) -gt .02){
            throw "Pistol projection or head separation mismatch at $f"
        }
        foreach($point in $tip,$head){
            if($point[0] -lt 48 -or $point[0] -gt 1232 -or $point[1] -lt 64 -or $point[1] -gt 656){throw "Pistol rig outside camera at $f"}
        }
        $minHead=[math]::Min($minHead,$separation)
        $maxSeat=[math]::Max($maxSeat,[double]$p.rear)
        if([int]$p.hp -eq 150-16*($state+1)){++$state; $damaged[$state]=$f}
        if($state -gt 2 -or [int]$p.hp -ne 150-16*$state -or [int]$p.armor -ne 100-16*$state){throw "Wrong replicated pistol damage at $f"}
        if([int]$pose.seq -ne $cycle){
            if([int]$pose.seq -ne $cycle+1 -or $f -lt 30 -or $age -lt 1.){throw "Skipped or early pistol action at $f"}
            ++$cycle; $age=0.; $remain=.038
            $started[$cycle]=$f
        }
        $dt=[double]$pose.dt
        $age=[math]::Min(1.,$age+$dt/.235)
        $stroke=2.4*((Get-SlideStep 0 .27 $age)-(Get-SlideStep .34 1. $age))
        $level=2.6+5.4*[math]::Pow(1.-$age,2.)
        $lit=$remain -gt 0
        $remain=[math]::Max(0.,$remain-$dt)
        if($dt -le 0 -or (Get-PeerDistance $pose.stroke.Split(',') @((-$stroke),0.,0.)) -gt .002 -or
           (Get-PeerDistance $pose.signal.Split(',') @((.06125*$level),(.84687*$level),$level)) -gt .002 -or
           [int]$cards[$f].Groups[2].Value -ne [int]$lit -or [math]::Abs([double]$pose.flash-$remain) -gt .00002){
            throw "Incorrect pistol slide, flash or signal at $f"
        }
        $peaks[$cycle]=[math]::Max($peaks[$cycle],$stroke)
    }
    if($state -ne 2 -or $damaged[2] -gt $count-20 -or $age -lt 1. -or
       (!$Reduced -and [math]::Min($peaks[1],$peaks[2]) -lt 2.)){throw 'Incomplete pistol recoil recovery or two hits'}
    # Each pulse resolves its bore once per drawn strand, then detaches.
    # Reduced FX suppresses slide and flash but retains one visible strand.
    $gap=$maxPx=0.; $minPx=1e6; $lastShot=-1
    foreach($n in 1,2){
        $flight=@($rays|Where-Object {$_.shot -eq "$n"})
        $firstDraw=[int]$flight[0].f
        if($firstDraw -lt 30 -or $firstDraw -le $lastShot -or $firstDraw -gt $count-20 -or
           [math]::Abs($damaged[$n]-$firstDraw) -gt 8 -or (!$Reduced -and [math]::Abs($started[$n]-$firstDraw) -gt 2) -or
           $flight.Count -lt $lanes -or ($flight.Count%$lanes)){throw "Missing or untimed pistol draw $n"}
        $firstPose=$seen[($base+$firstDraw).ToString()]
        [double[]]$start=$firstPose.tip.Split(',')
        [double[]]$xyz=$received[$n-1].Groups[2].Value.Split(',')
        $wire=Get-PeerDistance $xyz[0..2] $start
        $length=Get-PeerDistance $start $xyz[3..5]
        $clockTag=($base+$firstDraw)%1000
        if($wire -lt 20. -or $wire -gt 150. -or [int]$receivedAt[$n-1].Groups[1].Value -ne $clockTag){throw "Wrong pistol wire or receive clock $n"}
        for($j=0;$j -lt $lanes;++$j){
            $i=($n-1)*$lanes+$j
            if([int]$draws[$i].Groups[1].Value -ne $clockTag -or [long]$origins[$i].Groups[2].Value -ne $base+$firstDraw -or
               [math]::Abs([double]$origins[$i].Groups[1].Value-$wire) -gt .03 -or
               [math]::Abs([double]$draws[$i].Groups[2].Value-$length) -gt .03){throw "Wrong pistol strand registration $n"}
        }
        $strands=@{}; $elapsed=0.
        $duration=[math]::Clamp(.038+.000024*(Get-PeerDistance $xyz[0..2] $xyz[3..5]),.042,.095)
        for($i=0;$i -lt $flight.Count;$i+=$lanes){
            $f=[int]($firstDraw+$i/$lanes)
            $record=$seen[($base+$f).ToString()]
            if($i){$elapsed+=[double]$record.dt}
            $phase=$elapsed/$duration
            if($phase -ge 1.001){throw "Expired pistol strand at $f"}
            $along=foreach($axis in 0..2){$start[$axis]+($xyz[$axis+3]-$start[$axis])*$phase}
            for($j=0;$j -lt $lanes;++$j){
                $ray=$flight[$i+$j]
                [double[]]$point=$ray.at.Split(',')
                $cm=Get-PeerDistance $point $record.tip.Split(',')
                $px=Get-PistolSeparation (Get-PeerPixel $record $point) $record.tipPx.Split(',')
                $distance=Get-PeerDistance $point $start
                if($ray.f -ne "$f" -or $ray.engine -ne $record.engine -or $ray.id -notmatch '^[1-9]\d*$' -or
                   [math]::Abs($cm-[double]$ray.gapCm) -gt .002 -or [math]::Abs($px-[double]$ray.gapPx) -gt .02 -or
                   [math]::Abs($distance-[double]$ray.travel) -gt .002 -or [double]$ray.span -le 0 -or
                   [double]$ray.span -gt 1200. -or [double]$ray.gapPx -lt 0 -or [double]$ray.gapCm -lt 0){
                    throw "Inconsistent pistol ray projection at $f"
                }
                if(!$i){
                    if($strands.ContainsKey($ray.id) -or $cm -gt .4 -or $px -gt 4 -or [double]$ray.span -lt 6.){throw "Pistol ray off bore at $f"}
                    $gap=[math]::Max($gap,$cm); $maxPx=[math]::Max($maxPx,$px); $minPx=[math]::Min($minPx,[double]$ray.span)
                }else{
                    $bend=if($Reduced){0.}else{36.*$phase*(1.-$phase)}
                    if(!$strands.ContainsKey($ray.id) -or $strands[$ray.id].f -ne $f-1 -or $distance -le $strands[$ray.id].travel -or
                       [math]::Abs((Get-PeerDistance $point $along)-$bend) -gt .15){throw "Wrong pistol strand motion at $f"}
                }
                $strands[$ray.id]=@{f=$f; travel=$distance}
            }
            $lastShot=$f
        }
        if($elapsed+[double]$seen[($base+$lastShot+1).ToString()].dt -lt $duration-.00002){throw "Early pistol strand loss $n"}
    }
    if(@($rays|Where-Object {$_.shot -notin '1','2'}).Count){throw 'Unexpected pistol pulse'}
    $summary.muzzleErrorCm=$gap
    $summary.maxGapPx=$maxPx
    $summary.minStrandPx=$minPx
    $summary.mapFloorPx=[math]::Min($bodyFloor,$slideFloor)
    $summary.bodyFloorPx=$bodyFloor
    $summary.slideFloorPx=$slideFloor
    $summary.maxGripToBorePx=$maxScreenSpan
    $summary.postLaunchSamples=$rays.Count-$origins.Count
    Write-Host "Peer RailPistol $count frames: body >= $bodyFloor px, slide >= $slideFloor px, grip-to-bore <= $maxScreenSpan px, $($summary.postLaunchSamples) post-launch component samples"
    $summary.minHeadDistancePx=$minHead
    $summary.maxGripCm=$maxSeat
    $summary.registeredStrands=$origins.Count
    $summary.replicaHealth=118
    $summary.replicaArmor=68
}
if($anchor){
    # Staging only relocates the two Soldiers. Cross-check actual E taps,
    # accepted rounds, hits on the opposing capsule and replicated damage.
    $stages=@(Read-SoldierRows $server stage)
    $shots=@(Read-SoldierRows $server rocket)
    $impacts=@(Read-SoldierRows $server impact)
    $poses=@(Read-SoldierRows $client soldier)
    $maps=@(Read-SoldierRows $client atlas)
    $jets=@(Read-SoldierRows $client jet)
    $typed=@([regex]::Matches($server,'REMOTE input (.+)')|ForEach-Object{$_.Groups[1].Value.Trim()})
    $guestKeys=@([regex]::Matches($client,'REMOTE input (.+)')|ForEach-Object{$_.Groups[1].Value.Trim()})
    if(($typed -join ',') -ne 'Four down,Four up,E down,E up,LMB down,LMB up,RMB down,RMB up' -or
       ($guestKeys -join ',') -ne 'Four down,Four up,E down,E up' -or
       $stages.Count -ne 2 -or $shots.Count -ne 2 -or $impacts.Count -ne 2 -or $poses.Count -ne $count -or $maps.Count -ne $count -or
       [regex]::Matches($client,'REMOTE proxy ').Count -ne 2 -or [regex]::Matches($client,'EXIT mesh ').Count -ne 2 -or
       [regex]::Matches($client,'PULSE_RECV ').Count -ne 2 -or [regex]::Matches($server,'PULSE_SEND ').Count -ne 2 -or
       $client -match '(?:BEAM|PULSE)_DRAW |REMOTE draw |COLLECTOR procedural fallback for .+Anchor'){
        throw 'Incomplete or unexpected Soldier inputs, contacts, launches or geometry'
    }
    # The observer sees cues and replicated projectile snapshots on
    # independent channels. Match each cue to the measured pose clock.
    $audio=[regex]::Matches($client,"\[\s*(\d+)\]LogTemp: Display: ACTION_SOUND source=$id local=0 action=anchor alt=([01]) ")
    $field=[regex]::Matches($client,'\[\s*(\d+)\]LogTemp: Display: PULSE_RECV action=anchor type=field style=3 alt=([01]) ')
    if($audio.Count -ne 2 -or $field.Count -ne 2 -or
       $server -notmatch '(?s)REMOTE input E down.+REMOTE input E up.+REMOTE input LMB down.+REMOTE accepted n=1 .+REMOTE input LMB up.+REMOTE impact n=1 .+REMOTE input RMB down.+REMOTE accepted n=2 .+REMOTE input RMB up.+REMOTE impact n=2 ' -or
       $client -notmatch '(?s)REMOTE soldier [^\r\n]+ hp=77 armor=8 barrier=0 .+REMOTE input E down.+REMOTE input E up.+REMOTE soldier [^\r\n]+ hp=77 armor=8 barrier=40 '){
        throw 'Soldier trigger, support or contact order mismatch'
    }
    $targetLife=$stages[0].life
    $hp=@(125,77,10)
    $plate=@(55,8,0)
    $shotFrame=@()
    for($i=0;$i -lt 2;++$i){
        $n=$i+1
        $firing=$shots[$i]
        $hit=$impacts[$i]
        $prep=$stages[$i]
        $shotFrame+=[int]$proxies[$i].Groups[1].Value
        $cost=$hp[$i]+$plate[$i]-$hp[$n]-$plate[$n]+[int]$firing.target-10*$i
        if($prep.n -ne "$n" -or $prep.guest -ne $guest -or $prep.life -ne $targetLife -or
           [int]$prep.hp -ne $hp[$i] -or [int]$prep.armor -ne $plate[$i] -or
           $firing.n -ne "$n" -or [int]$firing.ammo -ne 4-$i -or $firing.host -ne '40' -or [int]$firing.target -ne 40*$i -or
           $hit.n -ne "$n" -or $hit.guest -ne $guest -or $hit.life -ne $targetLife -or $hit.barrier -ne '0' -or
           [int]$hit.hp -ne $hp[$n] -or [int]$hit.armor -ne $plate[$n] -or $cost -ne 95+10*$i -or
           $cues[$i].Value -notmatch " alt=$i " -or $server -notmatch "$([regex]::Escape($accepted[$i].Value)) alt=$i role=3 ammo=$(3-$i) spare=24\b" -or
           ($i -and [double]$accepted[$i].Groups[2].Value-[double]$accepted[0].Groups[2].Value -lt .779)){
            throw "Incorrect Soldier supply, counter, input or damage on $n"
        }
        [double[]]$start=$firing.eye.Split(',')
        [double[]]$targetAt=$prep.at.Split(',')
        $flight=[double]$hit.clock-[double]$firing.trigger
        if([Math]::Abs($targetAt[0]-390) -gt 1 -or [math]::Abs($start[0]+390) -gt 1 -or
           [Math]::Abs($targetAt[2]-90.15) -gt 1 -or [Math]::Abs($start[2]-156.15) -gt 1 -or
           [Math]::Abs($targetAt[1]+800) -gt 1 -or [math]::Abs($start[1]+800) -gt 1 -or
           $flight -lt .34 -or $flight -gt .54){throw "Unexpected Soldier stage or contact clock on $n"}
        # The target can move between trigger and impact after the first
        # knockback. Bound along-ray drift by one capsule radius.
        [double[]]$trace=$firing.hit.Split(',')
        if((Get-PeerDistance $trace @(356.,-800.,($start[2]-746.*[Math]::Tan([Math]::PI/60)))) -gt .10 -or
           [Math]::Abs([double]$accepted[$i].Groups[2].Value-[double]$firing.trigger-.770) -gt .002){
            throw "Soldier muzzle aim or trigger clock mismatch on $n"
        }
        foreach($contact in $sent[$i],$received[$i]){
            [double[]]$xyz=$contact.Groups[2].Value.Split(',')
            $dist=[double]([regex]::Match($contact.Value,'distance=([\d.]+)').Groups[1].Value)
            if($contact.Value -notmatch "style=3 alt=$i " -or $xyz.Count -ne 6 -or
               [math]::Abs((Get-PeerDistance $xyz[0..2] $xyz[3..5])-$dist) -gt .15 -or
               (Get-PeerDistance $xyz[3..5] $trace) -gt 34. -or $dist -gt 15. -or
               [Math]::Abs($xyz[4]+800.) -gt .10 -or [Math]::Abs($xyz[1]+800.) -gt .10 -or
               [Math]::Abs($xyz[5]-$start[2]+($xyz[3]-$start[0])*[Math]::Tan([Math]::PI/60)) -gt .10 -or
               [Math]::Abs($xyz[2]-$start[2]+($xyz[0]-$start[0])*[Math]::Tan([Math]::PI/60)) -gt .10 -or
               (Get-PeerDistance $start $xyz[3..5]) -lt 716 -or (Get-PeerDistance $start $xyz[3..5]) -gt 790){
                throw "Soldier contact differs from crosshair or transmitted distance for shot $n"
            }
        }
        if($client -notmatch "PULSE_RECV action=anchor type=field style=3 alt=$i .+ posed=1\b"){throw "Missing rocket field impact $n"}
    }
    $firstPose=$seen[($lastEngine-$count+1).ToString()]
    $stageIndex=0
    $shieldAt=$otherAt=$firstHit=$lastHit=-1
    $cycle=0
    $age=1.
    $trigger=@()
    $flame=0.
    $peaks=@(0.,0.,0.)
    $rear=$front=$shift=0.
    $floor=8192
    $jetCount=0
    for($f=0;$f -lt $count;++$f){
        $pose=$seen[($lastEngine-$count+1+$f).ToString()]
        $m=$poses[$f]
        $tex=$maps[$f]
        $floor=[Math]::Min($floor,[Math]::Min([int]$tex.body,[int]$tex.rotor))
        if([int]$m.f -ne $f -or $pose.engine -ne $m.engine -or $m.role -ne '3' -or $m.guest -ne $guest -or
           $m.life -ne $targetLife -or $pose.socket -cne 'hand_r' -or [int]$tex.f -ne $f -or $floor -lt 2048 -or
           $pose.look -ne $firstPose.look -or $pose.eye -ne $firstPose.eye -or $m.rockets -notin '0','1' -or
           [double]$m.rear -lt 0 -or [double]$m.support -lt 0 -or [double]$m.move -lt 0 -or
           [double]$m.rear -gt .05 -or [double]$m.support -gt .10 -or [double]$m.move -gt 1 -or
           (Get-PeerDistance $m.bore.Split(',') @(32.63,0,.11)) -gt .02 -or
           $pose.signal -ne $firstPose.signal -or (Get-PeerDistance $pose.signal.Split(',') @(2.6,1.01808,.18294)) -gt .001){
            throw "Invalid Soldier role, grip, pose or maps at $f"
        }
        $rear=[Math]::Max($rear,[double]$m.rear)
        $front=[Math]::Max($front,[double]$m.support)
        $shift=[Math]::Max($shift,[double]$m.move)
        $jetCount+=[int]$m.rockets
        $tipXY=Get-PeerPixel $pose $pose.tip.Split(',')
        [double[]]$observed=$pose.tipPx.Split(',')
        if($observed.Count -ne 2 -or [Math]::Abs($tipXY[0]-$observed[0]) -gt .02 -or [Math]::Abs($tipXY[1]-$observed[1]) -gt .02 -or
           $tipXY[0] -lt 48 -or $tipXY[0] -gt 1232 -or $tipXY[1] -lt 64 -or $tipXY[1] -gt 656){throw "Invalid Soldier tip projection at $f"}
        if($shieldAt -lt 0 -and $m.host -eq '40'){$shieldAt=$f}
        if($otherAt -lt 0 -and $m.barrier -eq '40'){$otherAt=$f}
        if($firstHit -lt 0 -and $m.hp -eq '77'){$firstHit=$f; $stageIndex=1}
        if($lastHit -lt 0 -and $m.hp -eq '10'){$lastHit=$f; $stageIndex=2}
        if([int]$m.hp -ne $hp[$stageIndex] -or [int]$m.armor -ne $plate[$stageIndex] -or
           [int]$m.host -ne 40*[int]($shieldAt -ge 0) -or [int]$m.barrier -ne 40*[int]($otherAt -ge 0 -and $lastHit -lt 0)){
            throw "Wrong replicated host shield, guest barrier or remaining health at $f"
        }
        if([int]$pose.seq -ne $cycle){
            if([int]$pose.seq -ne $cycle+1 -or $f -lt 30 -or $age -lt 1){throw "Early or skipped Soldier cycle at $f"}
            $trigger+=[double]$pose.t
            ++$cycle
            $age=0.
            if($cycle -eq 1){$flame=.038}
        }
        $dt=[double]$pose.dt
        $age=[Math]::Min(1.,$age+$dt/.56)
        $stroke=2.4*((Get-SlideStep 0 .27 $age)-(Get-SlideStep .34 1. $age))
        $lit=$flame -gt 0
        $flame=[Math]::Max(0.,$flame-$dt)
        if((Get-PeerDistance $pose.stroke.Split(',') @((-$stroke),0,0)) -gt .002 -or
           [int]$cards[$f].Groups[2].Value -ne [int]$lit -or [Math]::Abs([double]$pose.flash-$flame) -gt .00002){
            throw "Incorrect Anchor sleeve or flash at $f (stroke $($pose.stroke), expected -$stroke)"
        }
        $peaks[$cycle]=[Math]::Max($peaks[$cycle],-[double]$pose.stroke.Split(',')[0])
    }
    if($shieldAt -lt 30 -or $shieldAt -ge $shotFrame[0] -or $shotFrame[0] -ge $firstHit -or
       $firstHit -ge $otherAt -or $otherAt -ge $shotFrame[1] -or $shotFrame[1] -ge $lastHit -or $lastHit -gt $count-20 -or
       $age -lt 1 -or (!$Reduced -and [Math]::Min($peaks[1],$peaks[2]) -lt 2.36) -or $jetCount -ne $jets.Count){
        throw 'Incomplete Soldier shields, hits, cycles or rocket samples'
    }
    # A 48-degree side camera covers the release, then loses the downrange
    # flight. Track shell and two actual jet sections until removal anyway.
    $index=0
    $inView=@(0,0)
    $endOfFlight=@($firstHit,$lastHit)
    for($i=0;$i -lt 2;++$i){
        $proxy=$proxies[$i].Groups
        $frame=$shotFrame[$i]
        $origin=$seen[$proxy[7].Value]
        $at=[double[]]$proxy[4].Value.Split(',')
        $cueDelta=([int]$audio[$i].Groups[1].Value-[long]$origin.engine%1000+1500)%1000-500
        $cuePose=$seen[([long]$origin.engine+$cueDelta).ToString()]
        if(!$cuePose -or [int]$audio[$i].Groups[2].Value -ne $i -or [math]::Abs([double]$cuePose.t-[double]$origin.t) -gt .10 -or
           (!$Reduced -and [double]$cuePose.t -ne $trigger[$i])){throw "Soldier shot cue outside launch window $i"}
        $projected=Get-PeerPixel $origin $at
        $nose=Get-PeerPixel $origin $origin.tip.Split(',')
        $head=Get-PeerPixel $origin $poses[$frame].head.Split(',')
        $px=Get-PeerDistance ($projected+0.) ($nose+0.)
        $headPx=Get-PeerDistance ($projected+0.) ($head+0.)
        if([Math]::Abs([double]$samples[$i].Groups[3].Value-$px) -gt .01 -or
           [Math]::Abs([double]$samples[$i].Groups[4].Value-$headPx) -gt .01 -or
           (!$Reduced -and [math]::Abs($trigger[$i]-[double]$origin.t) -gt .10)){
            throw "Unexpected projected Soldier launch or cue at $frame"
        }
        $prev=$null
        while($index -lt $jets.Count -and $jets[$index].id -eq $proxy[2].Value){
            $jet=$jets[$index]
            [double[]]$pos=$jet.at.Split(',')
            $record=$seen[$jet.engine]
            $scale=[double]$jet.scale
            $xy=Get-PeerPixel $record $pos -WithDepth
            $inCrop=$xy[0] -ge 0 -and $xy[0] -lt 1280 -and $xy[1] -ge 0 -and $xy[1] -lt 720
            $depthScale=Get-SlideStep 24 524 $xy[2]
            if([int]$jet.f -ne $frame -or [int]$record.f -ne $frame -or [int]$jet.alt -ne $i -or
               $poses[$frame].rockets -ne '1' -or $jet.object -ne $proxy[8].Value -or
               (Get-PeerDistance $jet.velocity.Split(',') @(1747.6,0.,-91.6)) -gt .15 -or
               $scale -lt .10 -or $scale -gt $depthScale+.001 -or [int]$jet.crop -ne [int]$inCrop -or
               [Math]::Abs([double]$jet.outer-50*$scale) -gt .001 -or [Math]::Abs([double]$jet.inner-40*$scale) -gt .001){
                throw "Invalid moving rocket, jet or crop at $frame"
            }
            if($inCrop){++$inView[$i]}
            if(!$prev){
                if((Get-PeerDistance $pos $at) -gt .001 -or [Math]::Abs($scale-.10) -gt .001){throw 'Jet detached at launch'}
            }else{
                # Require a second projected sample that has actually
                # departed along the -3 degree lane and grown off the lip.
                if($inCrop){
                    $forward=($pos[0]-$at[0])*[Math]::Cos([Math]::PI/60)-($pos[2]-$at[2])*[Math]::Sin([Math]::PI/60)
                    $motionPx=Get-PeerDistance ($xy[0..1]+0.) ($projected+0.)
                    if($forward -lt 5. -or $motionPx -lt 10. -or $scale -le .101){
                        throw "Missing visible rocket departure or jet growth at $frame"
                    }
                }
                # During the 240 cm handoff, the lateral and vertical
                # offsets from the aim ray must fade with the same weight.
                $eyeZ=[double]$shots[$i].eye.Split(',')[2]
                $slope=[math]::Tan([math]::PI/60)
                $dy=$at[1]+800.
                $dz=$at[2]-$eyeZ+($at[0]+390.)*$slope
                $offY=$pos[1]+800.
                $offZ=$pos[2]-$eyeZ+($pos[0]+390.)*$slope
                $length=$dy*$dy+$dz*$dz
                if($length -gt .1){
                    $weight=($dy*$offY+$dz*$offZ)/$length
                    if($weight -lt -.02 -or $weight -gt 1.02 -or [math]::Abs($offY*$dz-$offZ*$dy)/[math]::Sqrt($length) -gt .25){
                        throw "Rocket left the visual handoff plane at $frame"
                    }
                }
                $delta=$pos[0]-$prev[0]
                if($delta -le 0 -or $delta -gt 1750*[double]$record.dt+135){throw "Unexpected rocket step at $frame"}
                if($pos[0]-$at[0] -gt 300 -and ([Math]::Abs($pos[1]+800) -gt .1 -or
                   [math]::Abs($pos[2]-[double]$shots[$i].eye.Split(',')[2]+($pos[0]+390.)*[Math]::Tan([math]::PI/60)) -gt .2 -or
                   [math]::Abs($scale-$depthScale) -gt .001)){throw "Rocket left the shot path or lost its jet at $frame"}
            }
            $prev=$pos
            ++$index
            ++$frame
        }
        $fieldDelta=([int]$field[$i].Groups[1].Value-($lastEngine-$count+1+$frame)%1000+1500)%1000-500
        if([int]$field[$i].Groups[2].Value -ne $i -or [math]::Abs($fieldDelta) -gt 4 -or
           $inView[$i] -lt 2 -or $frame-$shotFrame[$i] -lt 4 -or
           [Math]::Abs($frame-$endOfFlight[$i]) -gt 4 -or
           (Get-PeerDistance $prev ($received[$i].Groups[2].Value.Split(',')[3..5])) -gt 145.){
            throw "Rocket $i lacks projected departure or travel to impact"
        }
    }
    if($index -ne $jets.Count){throw 'Unmatched rocket flight'}
    $summary.mapFloorPx=$floor
    $summary.maxRearErrorCm=$rear
    $summary.maxSupportErrorCm=$front
    $summary.maxShooterShiftCm=$shift
    $summary.jetSamples=$jets.Count
    $summary.primaryProjectedFrames=$inView[0]
    $summary.alternateProjectedFrames=$inView[1]
    $summary.hostShieldAt=$shieldAt
    $summary.guestShieldAt=$otherAt
    $summary.guestFinalHP=[int]$impacts[1].hp
    $summary.guestFinalArmor=[int]$impacts[1].armor
}
if($translocator){
    # Two taps, one physical disc. The two utility events mark its floor
    # contact and teleport destination. Neither is a firearm discharge.
    $casts=[regex]::Matches($server,'REMOTE castDisc alt=(\d) t=([\d.]+) at=([-\d.,]+)')
    $keys=[regex]::Matches($server,'REMOTE input (\w+ (?:down|up))')
    $uses=[regex]::Matches($server,"REMOTE accepted n=(\d+) id=$id life=$life slot=11 deadline=([\d.]+) alt=(\d) disc=([1-9]\d*) root=([-\d.,]+)")
    $exits=[regex]::Matches($client,'EXIT mesh view=world form=Translocator alt=0 id=(\d+) engine=(\d+) visible=1 scale=([\d.]+) depth=([\d.]+) gap=([\d.]+)')
    $contacts=@{}
    $vector='-?\d+\.\d+,-?\d+\.\d+,-?\d+\.\d+'
    foreach($line in [regex]::Matches($client,'DISC contact (.+)')){
        if($line.Groups[1].Value.Trim() -notmatch "^id=(\d+) engine=(\d+) before=($vector) hit=($vector)$"){
            throw 'Malformed beacon contact'
        }
        $contacts.Add($Matches[2],@{core=$Matches[1];before=[double[]]$Matches[3].Split(',');hit=[double[]]$Matches[4].Split(',')})
    }
    $originRows=[regex]::Matches($client,'DISC origin id=(\d+) engine=(\d+) first=(-?\d+\.\d+,-?\d+\.\d+,-?\d+\.\d+)\s*$','Multiline')
    if($originRows.Count -ne 1 -or [regex]::Matches($client,'DISC origin ').Count -ne 1 -or
       $casts.Count -ne 2 -or $uses.Count -ne 2 -or $exits.Count -ne 1 -or
       ($keys|ForEach-Object{$_.Groups[1].Value}) -join '/' -cne 'Equals down/Equals up/LMB down/LMB up/RMB down/RMB up' -or
       [regex]::Matches($server,'REMOTE accepted ').Count -ne 2 -or [regex]::Matches($server,'CIRCUIT cast ').Count -ne 2 -or
       [regex]::Matches($server,'PULSE_SEND ').Count -ne 2 -or [regex]::Matches($client,'PULSE_RECV ').Count -ne 2 -or
       [regex]::Matches($client,'EXIT mesh ').Count -ne 1 -or
       $server -notmatch "REMOTE aim id=$id life=$life yaw=[-\d.]+ pitch=-38\.000\b" -or
       ($client+$server) -match 'REMOTE (?:pickup|proxy|draw|origin|glint|flash) |BEAM_DRAW |PULSE_DRAW |EXIT trail '){
        throw 'Unexpected Translocator inputs, utility events, projectile count or firearm effects'
    }
    $discId=$uses[0].Groups[4].Value
    [double[]]$homeRoot=$uses[0].Groups[5].Value.Split(',')
    [double[]]$destination=$uses[1].Groups[5].Value.Split(',')
    [double[]]$landing=$casts[1].Groups[3].Value.Split(',')
    $travelCm=Get-PeerDistance $homeRoot $destination
    # Open floor at Z=0. Simulation stops 2 cm above that plane.
    if([math]::Abs($landing[2]-2.) -gt .01){throw 'Unexpected Foundry beacon surface'}
    $serverHit=@($landing[0],$landing[1],0.)
    $contactFrames=0
    $floorCrossed=$false
    $maxContactError=0.
    if($travelCm -lt 150 -or (Get-PeerDistance $landing $destination) -gt 100 -or
       [math]::Abs($destination[0]-$landing[0]) -gt 5 -or [math]::Abs($destination[1]-$landing[1]) -gt 5 -or
       $destination[2]-$landing[2] -lt 80){throw 'Wrong Translocator destination'}
    for($i=0;$i -lt 2;++$i){
        $use=$uses[$i].Groups
        $cast=$casts[$i].Groups
        $steps=if($i){0}else{220}
        # The teleport pulse is at the fit candidate (88 cm half-height
        # plus 4 cm). Gravity seats the capsule before the next snapshot.
        $target=if($i){@($landing[0],$landing[1],($landing[2]+92.))}else{$landing}
        if($casts[$i].Index -gt $keys[2+2*$i].Index -or $sent[$i].Index -lt $keys[2+2*$i].Index -or
           [int]$use[1].Value -ne $i+1 -or [int]$use[3].Value -ne $i -or [int]$cast[1].Value -ne $i -or
           $use[4].Value -ne $discId -or [math]::Abs([double]$use[2].Value-[double]$cast[2].Value-.410) -gt .0001 -or
           ($i -and [double]$cast[2].Value -lt [double]$uses[0].Groups[2].Value+.749) -or
           $keys[2+2*$i].Index -gt $uses[$i].Index -or $keys[3+2*$i].Index -lt $uses[$i].Index -or
           $server -notmatch "CIRCUIT cast slot=11 alt=$i lanes=1 steps=$steps\b" -or
           $cues[$i].Value -notmatch " alt=$i " -or $sent[$i].Value -notmatch "style=11 alt=$i " -or
           $received[$i].Value -notmatch "type=utility style=11 alt=$i " -or
           $client -notmatch "PULSE_RECV action=translocator .+alt=$i .+ posed=1\b"){
            throw "Invalid Translocator action $i"
        }
        foreach($event in $sent[$i],$received[$i]){
            $xyz=$event.Groups[2].Value.Split(',')
            $dist=[double][regex]::Match($event.Value,'distance=([\d.]+)').Groups[1].Value
            if($xyz.Count -ne 6 -or (Get-PeerDistance $xyz[3..5] $target) -gt .15 -or
               [math]::Abs((Get-PeerDistance $xyz[0..2] $xyz[3..5])-$dist) -gt .15){
                throw "Incorrect utility contact or distance for $i"
            }
        }
    }
    function Get-DiscRows($Label){
        foreach($match in [regex]::Matches($client,"REMOTE $Label (.+)")){
            $record=@{}
            foreach($pair in $match.Groups[1].Value.Trim().Split(' ')){
                $k,$v=$pair.Split('=',2)
                if($v -notmatch '^-?\d+(?:\.\d+)?(?:,-?\d+(?:\.\d+)?)*$'){throw "Bad $Label $k"}
                $record.Add($k,$v)
            }
            $record
        }
    }
    function Get-DiscTilt($Sample){
        if(!$Sample.ContainsKey('up') -or !$Sample.ContainsKey('axis')){throw 'Missing disc axis evidence'}
        [double[]]$normal=$Sample.up.Split(',')
        [double[]]$arrow=$Sample.axis.Split(',')
        if([math]::Abs((Get-PeerDistance $normal @(0.,0.,0.))-1.) -gt .00001 -or
           [math]::Abs((Get-PeerDistance $arrow @(0.,0.,0.))-1.) -gt .00001 -or
           [math]::Abs($normal[0]*$arrow[0]+$normal[1]*$arrow[1]+$normal[2]*$arrow[2]) -gt .00001 -or
           [math]::Abs([math]::IEEERemainder([math]::Atan2($arrow[1],$arrow[0])*180./[math]::PI-[double]$Sample.yaw,360.)) -gt .01){
            throw "Invalid disc orientation at $($Sample.f)"
        }
        [math]::Acos([math]::Clamp($normal[2],-1.,1.))*180./[math]::PI
    }
    # Transport the original arrow through the shortest tilt change and
    # resolve its spin around the local axle. World yaw alone varies with
    # pitch even when the arrow has not turned relative to the disc.
    function Test-DiscFlightAxes($Initial,$Current,[double]$TiltDegrees,[double]$Elapsed){
        [double[]]$n=$Initial.up.Split(',')
        [double[]]$a=$Initial.axis.Split(',')
        $tiltRad=$TiltDegrees*[math]::PI/180.
        $factor=[math]::Sin($tiltRad)/[math]::Sqrt($n[0]*$n[0]+$n[1]*$n[1])
        $u=@(($n[0]*$factor),($n[1]*$factor),[math]::Cos($tiltRad))
        $dot=$n[0]*$u[0]+$n[1]*$u[1]+$n[2]*$u[2]
        $along=($a[0]*$u[0]+$a[1]*$u[1]+$a[2]*$u[2])/(1.+$dot)
        $arm=foreach($j in 0..2){$a[$j]-($n[$j]+$u[$j])*$along}
        $spin=3.*[math]::PI*$Elapsed
        $arrow=foreach($j in 0..2){
            $b=($j+1)%3
            $c=($j+2)%3
            $arm[$j]*[math]::Cos($spin)+($u[$b]*$arm[$c]-$u[$c]*$arm[$b])*[math]::Sin($spin)
        }
        (Get-PeerDistance $Current.up.Split(',') $u) -le .001 -and
            (Get-PeerDistance $Current.axis.Split(',') $arrow) -le .001
    }
    $cradles=@(Get-DiscRows cradle)
    $discs=@(Get-DiscRows disc)
    $atlases=@(Get-DiscRows atlas)
    if($cradles.Count -ne $count -or $atlases.Count -ne $count -or $discs.Count -lt 33){throw 'Missing disc evidence'}
    $begin=[int]$discs[0].f
    $retire=$begin+$discs.Count
    $exitRow=$exits[0].Groups
    $sync=$originRows[0].Groups
    if($sync[1].Value -ne $exitRow[1].Value -or $sync[2].Value -ne $exitRow[2].Value){
        throw 'Unbound Translocator prediction origin'
    }
    [double[]]$origin=$sync[3].Value.Split(',')
    if($begin -lt 30 -or $retire+42 -gt $count -or $discs[0].engine -ne $exitRow[2].Value -or
       $discs[0].core -ne $exitRow[1].Value -or [double]$exitRow[5].Value -gt .01 -or
       [math]::Abs([double]$exitRow[3].Value-1.25) -gt .001){throw 'Wrong beacon launch, exit or recovery window'}
    $peakSeat=$turn=$peakArc=0.
    $levelFrames=$transitionFrames=0
    $minAtlas=$minDisc=1.e9
    $landed=0
    $recover=0
    $join=0.
    $events=0
    for($i=0;$i -lt $count;++$i){
        $held=$cradles[$i]
        $pose=$seen[$held.engine]
        $maps=$atlases[$i]
        $free=$i -ge $begin -and $i -lt $retire
        if(!$pose -or [int]$pose.f -ne $i -or [int]$held.f -ne $i -or [int]$maps.f -ne $i -or
           [int]$maps.body -lt 256 -or $maps.body -ne $maps.rotor -or [int]$held.free -ne [int]$free -or
           $rows[$i].Value -match 'NaN|Inf' -or [double]$pose.dt -le 0 -or
           ($i -and [math]::Abs([double]$pose.t-[double]$prior.t-[double]$pose.dt) -gt .00002) -or
           [int]$held.docked -ne [int](!$free) -or $held.held -ne $cradles[0].held -or [int]$held.held -le 0 -or
           [double]$held.seat -lt 0 -or [double]$held.seat -gt .05 -or [int]$held.flash -ne -1 -or [double]$pose.flash -ne 0 -or
           [math]::Abs([double]$held.scale-1.25) -gt .001 -or $pose.socket -cne 'hand_r' -or
           ($i -and ($pose.eye -ne $prior.eye -or $pose.look -ne $prior.look)) -or
           ($i -lt $retire-3 -and (Get-PeerDistance $held.root.Split(',') $homeRoot) -gt 1)){
            throw "Invalid Translocator grip, visibility, camera or atlas at $i"
        }
        $heldTilt=Get-DiscTilt $held
        $peakSeat=[math]::Max($peakSeat,[double]$held.seat)
        $minAtlas=[math]::Min($minAtlas,[math]::Min([int]$maps.body,[int]$maps.rotor))
        $x,$y=Get-PeerPixel $pose $pose.tip.Split(',')
        [double[]]$uv=$pose.tipPx.Split(',')
        [double[]]$grip=$pose.gripPx.Split(',')
        $span=[math]::Sqrt([math]::Pow($x-$grip[0],2)+[math]::Pow($y-$grip[1],2))
        if($uv.Count -ne 2 -or $grip.Count -ne 2 -or [math]::Abs($x-$uv[0]) -gt .01 -or
           [math]::Abs($y-$uv[1]) -gt .01 -or [math]::Abs($span-[double]$pose.span) -gt .01 -or
           $x -lt 48 -or $x -gt 1232 -or $y -lt 64 -or $y -gt 656){throw "Off-screen or unbound beacon at $i"}
        # A full shot advances the indexed arrow by 90 degrees around
        # (20,0,.5). Its offset must trace this arc even while hidden.
        [double[]]$offset=$pose.stroke.Split(',')
        [double[]]$rgb=$pose.signal.Split(',')
        $angle=[math]::Acos([math]::Clamp(1.-$offset[0]/20.,-1.,1.))*180./[math]::PI
        $seqNow=[int]$pose.seq
        if($seqNow -gt $events){
            $events++
            if($seqNow -ne $events -or [math]::Abs($i-$(if($events -eq 1){$begin}else{$retire})) -gt 5 -or
               $rgb[0] -lt 4){throw "Unexpected beacon cue at $i"}
        }
        if($offset.Count -ne 3 -or [math]::Abs($offset[2]) -gt .001 -or
           [math]::Abs([math]::Pow(20.-$offset[0],2)+$offset[1]*$offset[1]-400.) -gt .01 -or
           $offset[1] -gt .001 -or $angle -lt $turn-.05 -or $angle -gt 90*$seqNow+.05 -or
           $rgb.Count -ne 3 -or $rgb[0] -lt 2.599 -or $rgb[0] -gt 8.001 -or
           [math]::Abs($angle-90.*($seqNow-($rgb[0]-2.6)/5.4)) -gt .05 -or
           [math]::Abs(.24*$rgb[0]-$rgb[1]) -gt .001 -or [math]::Abs(.012*$rgb[0]-$rgb[2]) -gt .001 -or
           ((!$seqNow -or $i -ge $count-12) -and $rgb[0] -gt 2.601)){
            throw "Beacon index or signal at $i"
        }
        $turn=$angle
        if($free){
            $part=$discs[$i-$begin]
            $tilt=Get-DiscTilt $part
            [double[]]$at=$part.at.Split(',')
            [double[]]$sim=$part.sim.Split(',')
            $dx,$dy,$depth=Get-PeerPixel $pose $at -WithDepth
            $diameter=12.*[double]$part.scale*640./([math]::Tan([math]::PI*24/180)*$depth)
            $d=Get-PeerDistance $at $pose.tip.Split(',')
            $px=[math]::Sqrt([math]::Pow($dx-$x,2)+[math]::Pow($dy-$y,2))
            $minDisc=[math]::Min($minDisc,$diameter)
            if([int]$part.f -ne $i -or $part.engine -ne $pose.engine -or $part.id -ne $discId -or
               $part.owner -ne $id -or $part.object -ne $discs[0].object -or $part.core -ne $discs[0].core -or
               [int]$part.object -le 0 -or $part.object -in $part.core,$held.held -or $part.field -notin '0','1' -or
               $part.atlas -ne $maps.rotor -or $dx -lt 32 -or $dx -gt 1248 -or $dy -lt 32 -or $dy -gt 688 -or
               $diameter -lt 24 -or [math]::Abs($diameter-[double]$part.widthPx) -gt .005 -or
               [math]::Abs($px-[double]$part.gapPx) -gt .005 -or [math]::Abs($d-[double]$part.gap) -gt .005 -or
               [math]::Abs((Get-PeerDistance $at $prior.tip.Split(','))-[double]$part.prev) -gt .005){
                throw "Unbound, missing or wrong beacon mesh at $i"
            }
            if($i -eq $begin){
                $hx,$hy=Get-PeerPixel $pose $held.head.Split(',')
                $headPx=[math]::Sqrt([math]::Pow($dx-$hx,2)+[math]::Pow($dy-$hy,2))
                $yawGap=[math]::Abs([math]::IEEERemainder([double]$held.yaw-[double]$part.yaw,360.))
                $hubGap=$d
                $releaseTilt=$heldTilt
                $releaseTime=[double]$pose.t
                $normalError=Get-PeerDistance $held.up.Split(',') $part.up.Split(',')
                $arrowError=Get-PeerDistance $held.axis.Split(',') $part.axis.Split(',')
                $screenGap=$px
                if($part.field -ne '0' -or [math]::Abs($depth-[double]$exitRow[4].Value) -gt .01 -or
                   [math]::Abs([double]$part.scale-[double]$held.scale) -gt .001 -or $yawGap -gt .05 -or
                   $normalError -gt .001 -or $arrowError -gt .001 -or $heldTilt -lt 5 -or
                   $d -gt 4 -or $px -gt 4 -or $headPx -lt 100 -or [double]$part.prev -gt 4){
                    throw 'Disc does not match the rendered cradle'
                }
                # Sync and prediction can both run in the first drawn tick.
                # The visual starts on the posed axle, but the blend starts
                # at the initial predicted point. Bound any intervening
                # motion by one tick at stock speed on this downward shot.
                $syncStep=Get-PeerDistance $origin $sim
                [double[]]$nextSim=$discs[1].sim.Split(',')
                # PredictAt clamps negative snapshot age to zero. If both
                # samples coincide with sync there is no direction yet.
                if((Get-PeerDistance $origin $nextSim) -le .15){
                    if($syncStep -gt .15 -or [int]$discs[2].field){throw 'Invalid repeated beacon origin'}
                    $nextSim=$discs[2].sim.Split(',')
                }
                $vx=$nextSim[0]-$origin[0]
                $vy=$nextSim[1]-$origin[1]
                $length=[math]::Sqrt($vx*$vx+$vy*$vy)
                if($length -lt .15){throw 'Stationary first beacon prediction'}
                $along=(($sim[0]-$origin[0])*$vx+($sim[1]-$origin[1])*$vy)/$length
                $across=(($sim[0]-$origin[0])*$vy-($sim[1]-$origin[1])*$vx)/$length
                if($along -lt -.15 -or $along -gt $length+.15 -or [math]::Abs($across) -gt .15 -or
                   $syncStep -gt 1650.*[double]$pose.dt+.15 -or $origin[2] -lt $sim[2]-.15 -or
                   (Get-PeerDistance $origin $at) -gt 145.){
                    throw 'Prediction origin outside the beacon launch tick'
                }
                $bias=foreach($j in 0..2){$at[$j]-$origin[$j]}
            }
            if([int]$part.field){
                if(!$landed){
                    $floorPoint=$at
                    $groundYaw=[double]$part.yaw
                    if([math]::Abs([math]::IEEERemainder($groundYaw-$priorYaw,360.)) -gt .05){
                        throw "Beacon reset its bearing on landing at $i"
                    }
                }
                # Axle .5 minus LOD0 lower extent -.957 cm. Test the
                # underside against the floor, including the observed scale.
                $clearance=[double]$part.height-1.457*[double]$part.scale
                if($tilt -gt .05 -or [int]$part.launch -ne -1 -or (Get-PeerDistance $sim $landing) -gt .1 -or
                   (Get-PeerDistance $at @($sim[0],$sim[1],($sim[2]-.5))) -gt .02 -or
                   (Get-PeerDistance $at $floorPoint) -gt .01 -or [math]::Abs([double]$part.yaw-$groundYaw) -gt .01 -or
                   $clearance -lt 0 -or $clearance -gt .1 -or [math]::Abs([double]$part.scale-1.) -gt .001){
                    throw "Unstable or misplaced floor beacon at $i"
                }
                $landed++
            }else{
                if($landed -or $part.launch -ne $id -or [double]$part.height -ne 0){throw "Beacon flight restarted at $i"}
                if($i -gt $begin){
                    $distance=Get-PeerDistance $sim $origin
                    $u=[math]::Min(1.,$distance/240.)
                    $v=[math]::Min(1.,$distance/120.)
                    $predicted=foreach($j in 0..2){$sim[$j]+$bias[$j]*(1.-$u*$u*(3.-2.*$u))}
                    $rawPoint=$at
                    if($contacts.ContainsKey($part.engine)){
                        # Until the free segment actually crosses the floor,
                        # a vertical clearance check can lift the hub in place.
                        # Only the first true crossing latches the horizontal hit.
                        $sample=$contacts[$part.engine]
                        $rawPoint=$sample.before
                        $hit=$sample.hit
                        if($sample.core -ne $part.core -or $rawPoint[2] -gt 1.5001 -or $tilt -gt .05 -or
                           [math]::Abs($hit[2]) -gt .01 -or $priorDisc[2] -lt 1.49 -or
                           (Get-PeerDistance $at @($hit[0],$hit[1],($hit[2]+1.5))) -gt .02){
                            throw "Invalid predicted floor contact at $i"
                        }
                        if($floorCrossed){
                            if($rawPoint[2] -gt 0. -or (Get-PeerDistance $at $priorDisc) -gt .02){
                                throw "Predicted beacon slid before the field packet at $i"
                            }
                        }elseif($rawPoint[2] -le 0.){
                            $ratio=$priorDisc[2]/($priorDisc[2]-$rawPoint[2])
                            $sweepHit=foreach($j in 0..1){$priorDisc[$j]+$ratio*($rawPoint[$j]-$priorDisc[$j])}
                            if((Get-PeerDistance ($sweepHit+@(0.)) $hit) -gt .05){
                                throw "Contact off predicted floor sweep at $i"
                            }
                            $floorCrossed=$true
                        }elseif((Get-PeerDistance @($rawPoint[0],$rawPoint[1],0.) $hit) -gt .05){
                            throw "Near-floor correction shifted the disc horizontally at $i"
                        }
                        # Allow for packet quantization, a 120 Hz gravity
                        # substep vs continuous extrapolation, and the 1.5 cm
                        # hub clearance at this angle. Bound the final snap.
                        $maxContactError=[math]::Max($maxContactError,(Get-PeerDistance $hit $serverHit))
                        if($maxContactError -gt 4.){throw "Predicted contact missed server landing at $i"}
                        $contactFrames++
                    }elseif($contactFrames -or $at[2] -lt 1.4999){
                        throw "Missing predicted beacon contact at $i"
                    }
                    $join=[math]::Max($join,(Get-PeerDistance $rawPoint $predicted))
                    $phase=[math]::IEEERemainder([double]$part.yaw-$priorYaw-540.*[double]$pose.dt,360.)
                    # Yaw is a world bearing. It is not the disc's spin
                    # about its own normal while the launch plane levels.
                    $expectedTilt=$releaseTilt*(1.-$v*$v*(3.-2.*$v))
                    if(!(Test-DiscFlightAxes $discs[0] $part $expectedTilt ([double]$pose.t-$releaseTime)) -or
                       $tilt -gt $priorTilt+.05 -or ($distance -ge 120. -and $tilt -gt .05)){
                        throw "Beacon did not level over its first 120 cm at $i"
                    }
                    if($tilt -lt $releaseTilt-.05 -and $tilt -gt .05){$transitionFrames++}
                    if($tilt -le .05 -and $priorTilt -le .05){
                        $levelFrames++
                        if([math]::Abs($phase) -gt .05){throw "Unexpected level spin at $i"}
                    }
                    if($join -gt .1 -or
                       [math]::Abs([double]$part.scale-(1.25-.25*$v*$v*(3.-2.*$v))) -gt .001){
                        throw "Wrong ballistic blend, diameter or spin at $i"
                    }
                }
                $priorYaw=[double]$part.yaw
                $priorTilt=$tilt
            }
            if($i -gt $begin){
                $step=Get-PeerDistance $at $priorDisc
                $peakArc=[math]::Max($step,$peakArc)
                if($step -gt 2600.*[double]$pose.dt+12.){throw "Abrupt beacon step at $i"}
            }
            $priorDisc=$at
        }elseif($i -ge $retire){
            $recover=if((Get-PeerDistance $held.root.Split(',') $destination) -lt 6){$recover+1}else{0}
        }
        if($i -ge $retire+5 -and !$recover){throw "Shooter away from landed beacon at $i"}
        $prior=$pose
    }
    if($contactFrames -ne $contacts.Count){throw 'Orphaned predicted beacon contact'}
    if(!$transitionFrames -or !$levelFrames -or $landed -lt 30 -or $discs.Count-$landed -lt 3 -or $recover -lt 30 -or
       [math]::Abs($turn-90*$expected) -gt .05){throw 'Incomplete Translocator flight, landing or return'}
    $summary.Remove('muzzleErrorCm')
    $summary.Remove('travelCm')
    $summary.beacon=$discId
    $summary.handoffFrame=$begin
    $summary.firstPredictionStepCm=$syncStep
    $summary.predictedContactFrames=$contactFrames
    $summary.predictedFloorCrossing=$floorCrossed
    $summary.maxPredictedContactErrorCm=$maxContactError
    $summary.hubGapCm=$hubGap
    $summary.hubGapPx=$screenGap
    $summary.handoffYawError=$yawGap
    $summary.releaseTiltDegrees=$releaseTilt
    $summary.handoffNormalError=$normalError
    $summary.handoffAxisError=$arrowError
    $summary.headDistancePx=$headPx
    $summary.previousHubGapCm=[double]$discs[0].prev
    $summary.minDiscDiameterPx=$minDisc
    $summary.minResidentWidth=$minAtlas
    $summary.maxGripGapCm=$peakSeat
    $summary.maxBlendErrorCm=$join
    $summary.maxFlightStepCm=$peakArc
    $summary.airborneFrames=$discs.Count-$landed
    $summary.transitionFrames=$transitionFrames
    $summary.levelSpinSteps=$levelFrames
    $summary.landedFrames=$landed
    $summary.teleportCm=$travelCm
    $summary.recoveredFrames=$recover
    $summary.heldIndexDegrees=$turn
}
if($hammer){
    # No barrel discharge. The only allowed pulse geometry is the three cm
    # compression mark on the actual target, in both effects presets.
    $cleared=[regex]::Matches($client,'PULSE_CLEAR visible=0 pool=1 stop=0\b')
    $mega=[regex]::Match($server,"REMOTE mega id=$guest life=(\d+) before=100 after=200 pad=2\b")
    $victimLife=$mega.Groups[1].Value
    $swings=[regex]::Matches($server,"REMOTE accepted n=(\d+) id=$id life=$life slot=9 deadline=([\d.]+) alt=(\d) target=$guest lifeHit=$victimLife before=(\d+) after=(\d+) delay=(\d+)")
    $stages=[regex]::Matches($server,"REMOTE stage n=(\d+) guest=$guest life=$victimLife hp=(\d+) at=([-\d.,]+)")
    $sweeps=[regex]::Matches($server,'REMOTE sweep n=(\d+) range=([\d.]+) from=([-\d.,]+) hit=([-\d.,]+) trigger=([\d.]+)')
    $damage=[regex]::Matches($server,'REMOTE damage n=(\d+) lost=(\d+) clock=([\d.]+)')
    $marks=[regex]::Matches($client,'REMOTE draw span=1 start=([-\d.,]+) end=([-\d.,]+) engine=(\d+)')
    $samples=[regex]::Matches($client,"REMOTE hammer f=(\d+) engine=(\d+) rear=([\d.]+) support=([\d.]+) face=([\d.]+) guest=$guest life=$victimLife hp=(\d+) move=([\d.]+) flash=-1 orbs=0\b")
    $atlas=[regex]::Matches($client,'REMOTE atlas f=(\d+) body=(\d+) rotor=(\d+)')
    $inputs=[regex]::Matches($server,'REMOTE input (\w+ (?:down|up))')
    if(!$mega.Success -or !$victimLife -or $cleared.Count -ne 2 -or $swings.Count -ne 2 -or $stages.Count -ne 2 -or
       $sweeps.Count -ne 2 -or $damage.Count -ne 2 -or $marks.Count -ne 2 -or
       $samples.Count -ne $count -or $atlas.Count -ne $count -or
       ($inputs|ForEach-Object{$_.Groups[1].Value}) -join '/' -cne 'Zero down/Zero up/LMB down/LMB up/RMB down/RMB up' -or
       [regex]::Matches($server,'REMOTE accepted ').Count -ne 2 -or
       [regex]::Matches($server,'PULSE_SEND ').Count -ne 2 -or
       [regex]::Matches($client,'PULSE_RECV ').Count -ne 2 -or
       [regex]::Matches($client,'REMOTE draw ').Count -ne 2 -or
       [regex]::Matches($client,'PULSE_DRAW ').Count -ne 2 -or
       [regex]::Matches($client,'PULSE_DRAW span=1 length=3\.00 path=3\.00 valid=1\b').Count -ne 2 -or
       [regex]::Matches($client,'REMOTE hammer ').Count -ne $count -or
       [regex]::Matches($client,'PULSE_RECV action=impacthammer .+ posed=1\b').Count -ne 2 -or
       [regex]::Matches($server,'CIRCUIT cast ').Count -ne 2 -or
       ($client+$server) -match 'REMOTE (?:pickup|proxy|origin|glint|flash) |EXIT mesh |BEAM_DRAW |PULSE_DRAW span=0'){
        throw 'Missing Hammer staging, hits, cues or poses, or unexpected ranged effects'
    }
    $previousHP=200
    $markError=0.
    $minSeparation=1.e6
    $swingFrames=@()
    for($i=0;$i -lt 2;++$i){
        $n=$i+1
        $hit=$swings[$i].Groups
        $placement=$stages[$i].Groups
        $sweep=$sweeps[$i].Groups
        $dmg=$damage[$i].Groups
        $mark=$marks[$i].Groups
        $before=[int]$hit[4].Value
        $after=[int]$hit[5].Value
        $cost=@(110,35)[$i]
        $delay=@(480,380)[$i]
        $stamp=[double]$hit[2].Value
        # Each isolated tap starts a fresh server cadence. The authority
        # subtracts its stock 10 ms tolerance. Damage is sampled next tick.
        $trigger=[double]$sweep[5].Value
        $now=[double]$dmg[3].Value
        if([int]$placement[1].Value -ne $n -or [int]$sweep[1].Value -ne $n -or [int]$hit[1].Value -ne $n -or
           [int]$dmg[1].Value -ne $n -or [int]$hit[3].Value -ne $i -or [int]$hit[6].Value -ne $delay -or
           $now -lt $trigger -or $now -ge $stamp -or [math]::Abs($stamp-$trigger-.001*$delay+.010) -gt .0001 -or
           $before -gt [int]$placement[2].Value -or [int]$placement[2].Value -gt $previousHP -or
           ($i -and $before -ne $previousHP) -or (!$i -and $before -lt 180) -or
           $before-$after -ne [int]$dmg[2].Value -or $after -le 0 -or
           $before-$after -lt $cost -or $before-$after -gt $cost+(1-$i) -or
           $stages[$i].Index -gt $sweeps[$i].Index -or $sweeps[$i].Index -gt $sent[$i].Index -or
           $sent[$i].Index -gt $swings[$i].Index -or
           $sent[$i].Value -notmatch "style=9 alt=$i " -or
           $received[$i].Value -notmatch "type=contact style=9 alt=$i " -or
           $cues[$i].Value -notmatch " alt=$i " -or
           $server -notmatch "CIRCUIT cast slot=9 alt=$i lanes=1 steps=0\b"){
            throw "Missing Hammer input, deadline, target damage or action for swing $n"
        }
        $previousHP=$after
        $pose=$seen[$mark[3].Value]
        $engineTag=[long]$mark[3].Value%1000
        if($client -notmatch "\[\s*$engineTag\]LogTemp: Display: PULSE_RECV action=impacthammer type=contact style=9 alt=$i " -or
           $client -notmatch "\[\s*$engineTag\]LogTemp: Display: REMOTE draw span=1 .* engine=$($mark[3].Value)\b" -or
           $marks[$i].Index -ge $cleared[$i].Index -or ($i -and $cleared[0].Index -ge $marks[1].Index)){
            throw "Missing registered Hammer mark or cleanup on swing $n"
        }
        $range=[double]$sweep[2].Value
        $begin=$sweep[3].Value.Split(',')
        $surface=$sweep[4].Value.Split(',')
        foreach($packet in $sent[$i],$received[$i]){
            $coords=$packet.Groups[2].Value.Split(',')
            if($coords.Count -ne 6 -or $packet.Value -notmatch '\bdistance=(\d+\.\d+)\b' -or
               [math]::Abs([double]$Matches[1]-(Get-PeerDistance $coords[0..2] $coords[3..5])) -gt .15){
                throw "Incorrect Hammer packet distance on swing $n"
            }
        }
        $wire=$sent[$i].Groups[2].Value.Split(',')
        $localHit=$received[$i].Groups[2].Value.Split(',')[3..5]
        $startMark=$mark[1].Value.Split(',')
        $endMark=$mark[2].Value.Split(',')
        $at=$placement[3].Value.Split(',')
        if(!$pose -or [int]$pose.f -lt 30 -or [int]$pose.f -ge $count-14 -or
           $range -lt 205 -or $range -gt 218 -or [math]::Abs((Get-PeerDistance $begin $at)-211.) -gt .05 -or
           [math]::Abs((Get-PeerDistance $begin $surface)-($range-34.)) -gt .3 -or
           (Get-PeerDistance $begin $wire[0..2]) -gt .04 -or (Get-PeerDistance $surface $wire[3..5]) -gt .04 -or
           [math]::Abs((Get-PeerDistance $startMark $endMark)-3.) -gt .02 -or
           [math]::Abs((Get-PeerDistance $startMark $localHit)-1.) -gt .04 -or
           [math]::Abs((Get-PeerDistance $endMark $localHit)-4.) -gt .04 -or
           [math]::Abs((Get-PeerDistance $begin $endMark)-($range-38.)) -gt .4){
            throw "Incorrect Hammer contact point or compression mark for swing $n"
        }
        # Check that the short mark is projected inside the stationary
        # 48 degree view. The physical piston and the 2.2/2.6 m gameplay
        # sweep do not coincide. Report their separation, not a muzzle gap.
        $screenX,$screenY=Get-PeerPixel $pose $startMark
        if($screenX -lt 8 -or $screenX -gt 1272 -or $screenY -lt 8 -or $screenY -gt 712){
            throw "Hammer contact outside the observer crop on swing $n"
        }
        $minSeparation=[math]::Min($minSeparation,(Get-PeerDistance $localHit $pose.tip.Split(',')))
        $markError=[math]::Max($markError,(Get-PeerDistance $surface $localHit))
        $swingFrames+=[int]$pose.f
    }
    if($swingFrames[1]-$swingFrames[0] -lt 6){throw 'Hammer contacts not separated'}
    $prior=0
    $age=1.
    $rearGap=$supportGap=$maxMove=0.
    $peaks=@(0.,0.)
    $hpDrops=@()
    $atRest=0
    for($i=0;$i -lt $count;++$i){
        $clock=($lastEngine-$count+1+$i).ToString()
        $pose=$seen[$clock]
        $h=$samples[$i].Groups
        $a=$atlas[$i].Groups
        [double[]]$stroke=$pose.stroke.Split(',')
        $x=-$stroke[0]
        $dt=[double]$pose.dt
        $hp=[int]$h[6].Value
        $faceX,$faceY=Get-PeerPixel $pose $pose.tip.Split(',')
        if($pose.tipPx -notmatch '^(-?\d+\.\d+),(-?\d+\.\d+)$' -or
           [math]::Abs($faceX-[double]$Matches[1]) -gt .02 -or [math]::Abs($faceY-[double]$Matches[2]) -gt .02 -or
           $faceX -lt 48 -or $faceX -gt 1232 -or $faceY -lt 64 -or $faceY -gt 656){
            throw "Incorrect Hammer face projection at $i"
        }
        if(!$i){$fixedEye=$pose.eye; $fixedLook=$pose.look; $lastHP=$hp}
        if([int]$h[1].Value -ne $i -or $h[2].Value -ne $clock -or [int]$a[1].Value -ne $i -or
           [int]$a[2].Value -lt 1024 -or [int]$a[3].Value -lt 1024 -or
           $pose.socket -cne 'hand_r' -or [double]$pose.flash -ne 0 -or [double]$h[3].Value -gt .05 -or [double]$h[4].Value -gt .1 -or
           [double]$h[7].Value -gt 1 -or $fixedEye -ne $pose.eye -or $fixedLook -ne $pose.look -or
           [math]::Abs([double]$h[5].Value+$x-42.) -gt .02 -or $stroke.Count -ne 3 -or
           [math]::Abs($stroke[1])+[math]::Abs($stroke[2]) -gt .001 -or $dt -le 0 -or
           ($i -and [math]::Abs([double]$pose.t-$previousTime-$dt) -gt .00001) -or
           $hp -gt $lastHP -or $hp -lt $previousHP -or (!$i -and $hp -lt 180)){
            throw "Incorrect Hammer mount, atlas, life or face position at $i"
        }
        $previousTime=[double]$pose.t
        $rearGap=[math]::Max($rearGap,[double]$h[3].Value)
        $supportGap=[math]::Max($supportGap,[double]$h[4].Value)
        $maxMove=[math]::Max($maxMove,[double]$h[7].Value)
        if($lastHP-$hp -gt 1){
            $s=$hpDrops.Count
            if($s -ge 2 -or [math]::Abs($i-$swingFrames[$s]) -gt 6 -or
               $hp -ne [int]$swings[$s].Groups[5].Value -or
               [math]::Abs($lastHP-[int]$swings[$s].Groups[4].Value) -gt 1){
                throw "Unmatched replicated Hammer damage at $i"
            }
            $hpDrops+=$i
        }
        $lastHP=$hp
        $cycle=[int]$pose.seq
        if($cycle -ne $prior){
            if($cycle -ne $prior+1 -or $atRest -lt 6 -or [math]::Abs($i-$swingFrames[$prior]) -gt 4){
                throw "Hammer cue without corresponding contact at $i"
            }
            $age=0.
        }
        # Independent 360 ms spring slide from the rendered tick sequence.
        $age=[math]::Min(1.,$age+$dt/.36)
        $open=[math]::Min(1.,$age/.27)
        $close=[math]::Max(0.,($age-.34)/.66)
        $distance=7.8*($open*$open*(3.-2.*$open)-$close*$close*(3.-2.*$close))
        $power=2.6+5.4*(1.-$age)*(1.-$age)
        if([math]::Abs($x-$distance) -gt .002 -or
           (Get-PeerDistance $pose.signal.Split(',') @($power,($power*.28315),($power*.0185))) -gt .002){
            throw "Hammer spring or signal mismatch at $i, expected $distance cm and $power"
        }
        if($cycle){$peaks[$cycle-1]=[math]::Max($peaks[$cycle-1],$x)}
        if($age -eq 1.){++$atRest}else{$atRest=0}
        $prior=$cycle
    }
    if($hpDrops.Count -ne 2 -or $lastHP -ne $previousHP -or $atRest -lt 15 -or
       (!$Reduced -and [math]::Min($peaks[0],$peaks[1]) -lt 7.4)){
        throw 'Missing Hammer damage, peak compression or settled tail'
    }
    $summary.Remove('muzzleErrorCm')
    $summary.hits=2
    $summary.primaryTravelCm=$peaks[0]
    $summary.alternateTravelCm=$peaks[1]
    $summary.contactErrorCm=$markError
    $summary.minFaceToImpactCm=$minSeparation
    $summary.maxRearGapCm=$rearGap
    $summary.maxSupportGapCm=$supportGap
    $summary.maxShooterMotionCm=$maxMove
    $summary.targetRestaged=$true
    $summary.finalHP=$previousHP
}
if($duet){
    if($server -notmatch "(?s)REMOTE duetDrop owner=$id victim=$guest dual=0 drops=1\b.*REMOTE duetPickup owner=$id dual=1 drops=0\b.*REMOTE ready role=host" -or
       [regex]::Matches($server,'REMOTE accepted ').Count -ne 4 -or
       [regex]::Matches($server,'PULSE_SEND ').Count -ne 4 -or
       [regex]::Matches($client,'PULSE_RECV ').Count -ne 4){
        throw 'Duet requires one actual death drop, acquisition and exactly four accepted shots'
    }
    $keys=[regex]::Matches($server,'REMOTE (?:input [LR]MB (?:down|up)|accepted n=\d+ id=\d+ life=\d+ slot=0 deadline=[\d.]+ alt=[01] left=[01])')
    $hands=[regex]::Matches($client,'REMOTE duet f=(\d+) engine=(\d+) hand=(hand_[rl]) tip=([-\d.,]+) depth=([\d.]+) headPx=([\d.]+) separationPx=([\d.]+) seat=([\d.]+) atlas=(\d+) flash=([01]) slide=([-\d.]+) lastLeft=([01])')
    $bases=[regex]::Matches($client,"REMOTE origin id=$id life=$life delta=[\d.]+ engine=(\d+)")
    $paths=[regex]::Matches($client,'\[\s*(\d+)\]LogTemp: Display: PULSE_DRAW span=0 length=([\d.]+) path=([\d.]+) valid=1 origin=([-\d.,]+) begin=([-\d.,]+) end=([-\d.,]+)')
    if($keys.Count -ne 12 -or $hands.Count -ne 2*$count -or $bases.Count -ne 4 -or $paths.Count -ne 4 -or
       [regex]::Matches($client,'PULSE_DRAW .* origin=').Count -ne 4){throw 'Incomplete two-hand Duet evidence'}
    $flashes=0
    $minHead=1280.
    $minSplit=1280.
    $leftPeak=0.
    $peak=@(0.,0.,0.,0.)
    $index=0
    $lastLit=$false
    $gap=0.
    $maxGapPx=0.
    for($i=0;$i -lt $count;++$i){
        $right=$hands[2*$i].Groups
        $left=$hands[2*$i+1].Groups
        $engine=$right[2].Value
        $pose=$seen[$engine]
        if(!$pose -or [int]$pose.f -ne $i -or $pose.socket -ne 'hand_r' -or $right[3].Value -ne 'hand_r' -or
           $left[3].Value -ne 'hand_l' -or (Get-PeerDistance $pose.tip.Split(',') $right[4].Value.Split(',')) -gt .001 -or
           [math]::Abs([double]$right[11].Value+[double]$pose.stroke.Split(',')[0]) -gt .001 -or
           ($i -and ($pose.eye -cne $fixedEye -or $pose.look -cne $fixedLook))){
            throw "Mismatched Duet camera or mount at $i"
        }
        $fixedEye=$pose.eye
        $fixedLook=$pose.look
        $fired=[int]$pose.seq -ne $index
        if($fired){
            if([int]$pose.seq -ne $index+1 -or $i -lt 30 -or $bases[$index].Groups[1].Value -ne $engine){
                throw "Missing or out-of-order Duet cue at $i"
            }
            ++$index
        }
        $off=[int]($index -gt 0 -and $index%2 -eq 0)
        for($side=0;$side -lt 2;++$side){
            $m=$hands[2*$i+$side].Groups
            $stroke=[double]$m[11].Value
            $lit=$m[10].Value -eq '1'
            if([int]$m[1].Value -ne $i -or $m[2].Value -ne $engine -or [double]$m[5].Value -le 1 -or
               [double]$m[6].Value -lt 140 -or [double]$m[7].Value -lt 90 -or [double]$m[8].Value -gt .05 -or
               [int]$m[9].Value -lt 1024 -or [int]$m[12].Value -ne $off -or $stroke -lt -.001 -or $stroke -gt 3.001){
                throw "Invalid Duet hand $side at $i"
            }
            $minHead=[math]::Min($minHead,[double]$m[6].Value)
            $minSplit=[math]::Min($minSplit,[double]$m[7].Value)
            if($side){$leftPeak=[math]::Max($leftPeak,$stroke)}
            if(!$index -or $Reduced -or $side -ne $off -or $i -ge $count-1){
                if($lit -or $stroke -gt .001){throw "Unexpected flash or slide on hand $side at $i"}
            }else{
                if($lit -and !$lastLit){++$flashes}
                if($lit -and !$lastLit -and !$fired){throw "Unexpected Duet flash at $i"}
                if($fired -and (!$lit -or $lastLit)){throw "Missing first-frame flash at $i"}
                $peak[$index-1]=[math]::Max($peak[$index-1],$stroke)
                $lastLit=$lit
            }
        }
        if(!$fired){continue}
        $j=$index-1
        $alt=[int]($index -gt 2)
        $button=if($alt){'RMB'}else{'LMB'}
        if($keys[3*$j].Value -ne "REMOTE input $button down" -or
           $keys[3*$j+1].Value -ne "$($accepted[$j].Value) alt=$alt left=$off" -or
           $keys[3*$j+2].Value -ne "REMOTE input $button up" -or $cues[$j].Value -notmatch " alt=$alt " -or
           $sent[$j].Value -notmatch "style=0 alt=$alt " -or $received[$j].Value -notmatch "type=trace style=0 alt=$alt "){
            throw "Wrong Duet input or event on shot $index"
        }
        $tr=$paths[$j].Groups
        $m=$hands[2*$i+$off].Groups
        $actual=[regex]::Matches($client,"REMOTE glint engine=$engine at=([-\d.,]+) dir=([-\d.,]+) length=([\d.]+)")
        if($actual.Count -ne 1 -or [long]$engine%1000 -ne [int]$tr[1].Value){throw "Missing Duet glint at $i"}
        $particle=$actual[0].Groups
        [double[]]$tip=$m[4].Value.Split(',')
        [double[]]$rootPoint=$tr[4].Value.Split(',')
        [double[]]$hit=$received[$j].Groups[2].Value.Split(',')[3..5]
        [double[]]$axis=$particle[2].Value.Split(',')
        [double[]]$at=$particle[1].Value.Split(',')
        $errorCm=Get-PeerDistance $tip $rootPoint
        $bound=1.13*640*$errorCm/([math]::Tan([math]::PI*24/180)*([double]$m[5].Value-$errorCm))
        $gap=[math]::Max($gap,$errorCm)
        $maxGapPx=[math]::Max($maxGapPx,$bound)
        $range=Get-PeerDistance $hit $rootPoint
        $along=Get-PeerDistance $at $rootPoint
        if($errorCm -gt .5 -or $bound -gt 4 -or $range -lt 300 -or $along -lt 76.49 -or $along -gt ($range-4.49) -or
           [math]::Abs([double]$tr[3].Value-($range-81.)) -gt .05 -or [double]$particle[3].Value -le 0 -or
           [math]::Abs([double]$particle[3].Value-[double]$tr[2].Value) -gt .01){throw "Misplaced Duet trace at $i"}
        # Each nine-centimetre glint travels from 72 cm beyond the active
        # lip to the replicated contact, with its center inset at both ends.
        $begin=foreach($k in 0..2){$rootPoint[$k]+76.5*$axis[$k]}
        $endPoint=foreach($k in 0..2){$hit[$k]-4.5*$axis[$k]}
        $center=foreach($k in 0..2){$rootPoint[$k]+$along*$axis[$k]}
        if((Get-PeerDistance $begin $tr[5].Value.Split(',')) -gt .05 -or
           (Get-PeerDistance $endPoint $tr[6].Value.Split(',')) -gt .05 -or
           (Get-PeerDistance $center $at) -gt .05){throw "Duet glint missed original line at $i"}
    }
    if((!$Reduced -and ($flashes -ne 4 -or ($peak|Measure-Object -Minimum).Minimum -lt .1)) -or
       ($Reduced -and $flashes)){throw "Duet missing or stray motion $peak, flashes $flashes"}
    $summary.muzzleErrorCm=$gap
    $summary.muzzleGapBoundPx=$maxGapPx
    $summary.visibleFlashes=$flashes
    $summary.leftTravelCm=$leftPeak
    $summary.minHeadDistancePx=$minHead
    $summary.minSeparationPx=$minSplit
}
if($Moving){
    $steps=[regex]::Matches($server,'REMOTE strafe n=(\d+) speed=([\d.]+) offset=([\d.]+)')
    $motion=[regex]::Matches($client,'REMOTE motion f=(\d+) engine=(\d+) offset=([-\d.]+) step=([-\d.]+) tipStep=([\d.]+) depth=([\d.]+) headPx=([\d.]+)')
    $bases=[regex]::Matches($client,"REMOTE origin id=$id life=$life delta=[\d.]+ engine=(\d+)")
    if($steps.Count -ne $want -or $motion.Count -ne $count -or $bases.Count -ne $want -or
       $server -notmatch '(?s)REMOTE input A down.*REMOTE input LMB down.*REMOTE strafe n=1 .*REMOTE input A up.*REMOTE input LMB up'){
        throw 'Missing moving input, shot or observer evidence'
    }
    if($Mode -eq 'DM'){
        $traces=[regex]::Matches($client,'PULSE_DRAW span=0 length=([\d.]+) path=[\d.]+ valid=1 origin=([-\d.,]+) begin=([-\d.,]+) end=([-\d.,]+)')
        if($traces.Count -ne $want){throw 'Incomplete Pulse glint paths'}
    }elseif($client -match 'REMOTE (flash|glint) |PULSE_DRAW span=0 length=[^\r\n]* origin=' -or $flash -gt 0){
        throw 'Unexpected separate rail flash or glint'
    }
    $minHead=1280.
    $minStep=1e6
    $minTipStepPx=1e6
    $maxGapPx=0.
    for($i=0;$i -lt $count;++$i){
        $m=$motion[$i].Groups
        $pose=$seen[$m[2].Value]
        if(!$pose -or [int]$m[1].Value -ne $i -or [int]$pose.f -ne $i -or [double]$m[7].Value -lt 160 -or
           ($i -and ($pose.eye -cne $fixedEye -or $pose.look -cne $fixedLook))){
            throw "Stationary camera or head visibility failed at $i"
        }
        $fixedEye=$pose.eye
        $fixedLook=$pose.look
        $minHead=[math]::Min($minHead,[double]$m[7].Value)
    }
    for($i=0;$i -lt $want;++$i){
        $engine=$bases[$i].Groups[1].Value
        $pose=$seen[$engine]
        $s=$steps[$i].Groups
        if(!$pose -or [int]$s[1].Value -ne ($i+1) -or [double]$s[2].Value -lt 50 -or [double]$s[3].Value -lt 25){
            throw "Host did not strafe through shot $i"
        }
        $f=[int]$pose.f
        $m=$motion[$f].Groups
        if($f -lt 30 -or [double]$m[3].Value -lt 2 -or [double]$m[4].Value -lt .25 -or [double]$m[5].Value -lt .25 -or
           [double]$m[6].Value -le 1 -or (!$Reduced -and [int]$pose.seq -ne ($i+1))){
            throw "No independent motion or mismatched shot on observer frame $f"
        }
        $minStep=[math]::Min($minStep,[double]$m[4].Value)
        # A stale socket must fall outside the same 4 px tolerance on
        # every shot. Axial motion alone can leave the screen lip still.
        $prior=$seen[([long]$engine-1).ToString()]
        [double[]]$was=$prior.tipPx.Split(',')
        [double[]]$now=$pose.tipPx.Split(',')
        if($was.Count -ne 2 -or $now.Count -ne 2){throw "Missing projected lip at $f"}
        $tipStepPx=[math]::Sqrt([math]::Pow($now[0]-$was[0],2)+[math]::Pow($now[1]-$was[1],2))
        if(![double]::IsFinite($tipStepPx) -or $tipStepPx -le 4){throw "Prior lip within 4 px at $f ($tipStepPx)"}
        $minTipStepPx=[math]::Min($minTipStepPx,$tipStepPx)
        if($Mode -eq 'DM'){
            $tr=$traces[$i].Groups
            $rootPoint=$tr[2].Value.Split(',')
            $particles=[regex]::Matches($client,"REMOTE glint engine=$engine at=([-\d.,]+) dir=([-\d.,]+) length=([\d.]+)")
            if($particles.Count -ne 1 -or (!$Reduced -and ($cards[$f].Groups[2].Value -ne '1' -or $cards[$f-1].Groups[2].Value -eq '1'))){
                throw "Pulse glint or flash missing from first rendered tick $engine"
            }
            # The short glint starts 72 cm clear of the bore. Its 9 cm
            # center path is inset 4.5 cm at either end. Also check the
            # actual registered block against that line, even off camera.
            $particle=$particles[0].Groups
            [double[]]$at=$particle[1].Value.Split(',')
            [double[]]$axis=$particle[2].Value.Split(',')
            [double[]]$hit=$received[$i].Groups[2].Value.Split(',')[3..5]
            $range=Get-PeerDistance $hit $rootPoint
            $along=Get-PeerDistance $at $rootPoint
            if($range -lt 500 -or $along -lt 76.49 -or $along -gt ($range-4.49) -or
               [math]::Abs([double]$particle[3].Value-[double]$tr[1].Value) -gt .01){
                throw "Pulse glint out of range at $f"
            }
            $begin=foreach($k in 0..2){[double]$rootPoint[$k]+76.5*$axis[$k]}
            $endPoint=foreach($k in 0..2){$hit[$k]-4.5*$axis[$k]}
            $center=foreach($k in 0..2){[double]$rootPoint[$k]+$along*$axis[$k]}
            if((Get-PeerDistance $begin $tr[3].Value.Split(',')) -gt .05 -or
               (Get-PeerDistance $endPoint $tr[4].Value.Split(',')) -gt .05 -or
               (Get-PeerDistance $center $at) -gt .05){throw "Misaligned Pulse glint at $f"}
        }else{
            if($parts[3].Value -ne $engine){throw 'Rail origin and rendered beam on different ticks'}
            $rootPoint=$parts[1].Value.Split(',')
        }
        # Conservative projection bound at 1280x720 and 48 degrees HFOV.
        # The corner ray magnification is <1.13, depth may differ by gap.
        $errorCm=Get-PeerDistance $rootPoint $pose.tip.Split(',')
        $bound=1.13*640*$errorCm/([math]::Tan([math]::PI*24/180)*([double]$m[6].Value-$errorCm))
        if($bound -gt 4){throw "Projected muzzle gap above 4 px at $f ($bound)"}
        $maxGapPx=[math]::Max($maxGapPx,$bound)
    }
    $summary.moving=$true
    $summary.minShotStepCm=$minStep
    $summary.minHeadDistancePx=$minHead
    $summary.muzzleGapBoundPx=$maxGapPx
    Write-Host "Moving $Mode / minimum shooter step $minStep cm / minimum lip travel $minTipStepPx px / head separation $minHead px / muzzle gap <= $maxGapPx px"
}
if($minigun){
    $keys=[regex]::Matches($server,'REMOTE (?:input [LR]MB (?:down|up)|accepted .+)')
    $aim=[regex]::Match($server,"REMOTE aim id=$id life=$life yaw=([-\d.]+) pitch=([-\d.]+)")
    if(!$aim.Success -or $server -notmatch '(?s)REMOTE pickup slot=10 before=0 after=60 pad=9\b.*REMOTE input Hyphen down.*REMOTE input Hyphen up.*REMOTE aim .*REMOTE input LMB down' -or
       $keys.Count -ne 20 -or $keys[0].Value -ne 'REMOTE input LMB down' -or $keys[7].Value -ne 'REMOTE input LMB up' -or
       $keys[8].Value -ne 'REMOTE input RMB down' -or $keys[19].Value -ne 'REMOTE input RMB up' -or
       [regex]::Matches($server,'PULSE_SEND ').Count -ne $want -or [regex]::Matches($client,'PULSE_RECV ').Count -ne $want -or
       $client -match 'REMOTE proxy |EXIT mesh |REMOTE draw span=1'){throw 'Expected Minigun pickup, primary and overdrive hitscan bursts'}
    $yaw=[double]$aim.Groups[1].Value*[math]::PI/180.
    $pitch=[double]$aim.Groups[2].Value*[math]::PI/180.
    $forward=@(([math]::Cos($yaw)*[math]::Cos($pitch)),([math]::Sin($yaw)*[math]::Cos($pitch)),[math]::Sin($pitch))
    $drums=[regex]::Matches($client,'REMOTE minigun f=(\d+) seq=(\d+) marker=([-\d.]+) speed=([-\d.]+) target=([-\d.]+) hold=([-\d.]+) rimsCm=([\d.]+) headPx=([\d.]+)')
    $atlas=[regex]::Matches($client,'REMOTE atlas f=(\d+) body=(\d+) rotor=(\d+)')
    $paths=[regex]::Matches($client,'\[\s*(\d+)\]LogTemp: Display: PULSE_DRAW span=0 length=([\d.]+) path=([\d.]+) valid=1 origin=([-\d.,]+) begin=([-\d.,]+) end=([-\d.,]+)')
    if($drums.Count -ne $count -or $atlas.Count -ne $count -or $paths.Count -ne $want){throw 'Incomplete Minigun frame or tracer evidence'}
    $turn=$speed=$target=$hold=0.
    $lastSeq=0
    $onsets=@{}
    $minHead=1280.
    $peak=@(0.,0.)
    $coast=@(0.,0.)
    $idle=0
    for($i=0;$i -lt $count;++$i){
        $m=$drums[$i].Groups
        $pose=$seen[($lastEngine-$count+1+$i).ToString()]
        if($pose.socket -cne 'hand_r'){throw "Wrong Minigun mount at $i"}
        $level=[int]$pose.seq
        $dt=[double]$pose.dt
        $a=$atlas[$i].Groups
        if([int]$m[1].Value -ne $i -or [int]$m[2].Value -ne $level -or [int]$a[1].Value -ne $i -or
           [int]$a[2].Value -lt 2048 -or [int]$a[3].Value -lt 2048 -or [double]$m[7].Value -gt .01 -or
           [double]$m[8].Value -lt 160 -or $dt -le 0 -or $level-$lastSeq -gt 1 -or
           ($i -and ($pose.eye -cne $fixedEye -or $pose.look -cne $fixedLook -or [math]::Abs([double]$pose.t-$priorTime-$dt) -gt .001))){
            throw "Invalid Minigun camera, atlas, cadence or bore at $i"
        }
        $fixedEye=$pose.eye
        $fixedLook=$pose.look
        $priorTime=[double]$pose.t
        $minHead=[math]::Min($minHead,[double]$m[8].Value)
        $burst=[int]($level -gt 6)
        if($level -ne $lastSeq){
            if($i -lt 30 -or ($level -eq 7 -and $idle -lt 6)){throw "Unexpected Minigun cue at $i"}
            $period=if($burst){.055}else{.085}
            $hold=2.*$period+.05
            $target=25./$period
            $onsets.Add($level,$pose)
        }
        # Independently integrate the two portions of this tick, including
        # ticks straddling the end of the drive or the end of the coast.
        $powered=[math]::Min($dt,$hold)
        $hold-=$powered
        $up=[math]::Min($powered,($target-$speed)/2850.)
        $next=$speed+$up*2850.
        $step=.5*($speed+$next)*$up+$next*($powered-$up)
        $down=[math]::Min($dt-$powered,$next/1600.)
        $speed=[math]::Max(0.,$next-$down*1600.)
        $tail=.5*($next+$speed)*$down
        $turn+=$step+$tail
        $peak[$burst]=[math]::Max($peak[$burst],$speed)
        $coast[$burst]+=$tail
        $idle=if($speed -lt .001 -and $hold -lt .00001){$idle+1}else{0}
        $power=2.6+5.4*$speed/520.
        if([math]::Abs([double]$m[3].Value-$turn) -gt .05 -or [math]::Abs([double]$m[4].Value-$speed) -gt .05 -or
           [math]::Abs([double]$m[5].Value-$target) -gt .01 -or [math]::Abs([double]$m[6].Value-$hold) -gt .00005 -or
           $step+$tail -ge 30 -or (Get-PeerDistance $pose.signal.Split(',') @($power,($power*.33245),($power*.03689))) -gt .01){
            throw "Minigun marker, speed, coast or band mismatch at $i (expected angle $turn speed $speed hold $hold)"
        }
        $lastSeq=$level
    }
    if($idle -lt 14 -or (!$Reduced -and ($peak[0] -lt 294 -or $peak[1] -lt 454 -or $coast[0] -lt 26 -or $coast[1] -lt 64))){
        throw 'Missing peak or coast to rest in a Minigun burst'
    }
    $sideFallback=$client -match 'REMOTE side fallback'
    $inCrop=0
    $projected=[regex]::Matches($client,'REMOTE glintView engine=(\d+) x=([-\d.]+) y=([-\d.]+) depth=([-\d.]+) clear=([01])\s*\[[^\r\n]*?REMOTE glint engine=\1 at=([-\d.,]+) dir=([-\d.,]+) length=([\d.]+)')
    if($projected.Count -ne [regex]::Matches($client,'REMOTE glint ').Count -or
       $projected.Count -ne [regex]::Matches($client,'REMOTE glintView ').Count -or
       [regex]::Matches($client,'PULSE_RECV action=minigun .+ posed=1\b').Count -ne $want){throw 'Missing posed Minigun trace or glint projection'}
    # Verify the reported camera projection independently, so a side view
    # cannot pass as a trajectory take by reporting only the lit component.
    [double[]]$eyePoint=$fixedEye.Split(',')
    [double[]]$lookPoint=$fixedLook.Split(',')
    $cameraRange=Get-PeerDistance $eyePoint $lookPoint
    $viewAxis=foreach($k in 0..2){($lookPoint[$k]-$eyePoint[$k])/$cameraRange}
    $horizontal=[math]::Sqrt($viewAxis[0]*$viewAxis[0]+$viewAxis[1]*$viewAxis[1])
    $firstGlint=[long]$origins[0].Groups[1].Value
    $lastGlint=[long]$origins[$want-1].Groups[1].Value
    foreach($draw in $projected){
        $g=$draw.Groups
        $clock=[long]$g[1].Value
        if($clock -lt $firstGlint -or $clock -gt $lastGlint+4 -or !$seen.ContainsKey($clock.ToString())){
            throw 'Minigun glint outside the firing window'
        }
        [double[]]$at=$g[6].Value.Split(',')
        $offset=foreach($k in 0..2){$at[$k]-$eyePoint[$k]}
        $along=($offset[0]*$viewAxis[0]+$offset[1]*$viewAxis[1])/$horizontal
        $depth=$along*$horizontal+$offset[2]*$viewAxis[2]
        $magnification=640./([math]::Tan([math]::PI*24/180)*[math]::Max(1.,$depth))
        $screenX=640.+$magnification*($offset[1]*$viewAxis[0]-$offset[0]*$viewAxis[1])/$horizontal
        $screenY=360.-$magnification*($horizontal*$offset[2]-$along*$viewAxis[2])
        if([math]::Abs([double]$g[2].Value-$screenX) -gt .02 -or [math]::Abs([double]$g[3].Value-$screenY) -gt .02 -or
           [math]::Abs([double]$g[4].Value-$depth) -gt .01){throw "Minigun glint projection mismatch at engine $clock"}
    }
    $minWireGap=1.e6
    $lastDraw=-1
    $maxSpread=@(0.,0.)
    for($i=0;$i -lt $want;++$i){
        $alt=[int]($i -ge 6)
        $period=if($alt){.055}else{.085}
        $d=[double]$accepted[$i].Groups[2].Value
        if($keys[1+$i+2*$alt].Value.Trim() -ne "$($accepted[$i].Value) alt=$alt ammo=$(59-$i)" -or
           $sent[$i].Value -notmatch "style=10 alt=$alt " -or $received[$i].Value -notmatch "type=trace style=10 alt=$alt " -or
           $cues[$i].Value -notmatch " alt=$alt " -or ($i -eq 6 -and $d-$previous -lt .6) -or
           ($i -and $i -ne 6 -and ($d-$previous -lt $period-.001 -or $d-$previous -gt $period+.04))){
            throw "Minigun shot $i input, cadence, cue or debit"
        }
        $previous=$d
        [double[]]$ray=$sent[$i].Groups[2].Value.Split(',')
        $len=Get-PeerDistance $ray[0..2] $ray[3..5]
        $limit=if($alt){4500.}else{5500.}
        $cone=if($alt){2.8}else{1.1}
        $dot=0.
        foreach($k in 0..2){$dot+=($ray[$k+3]-$ray[$k])*$forward[$k]}
        if($len -lt 300 -or $len -gt $limit+.05 -or $dot/$len -lt [math]::Cos(($cone+.02)*[math]::PI/180.)){
            throw "Minigun hit outside the stock aim cone at $i"
        }
        $spread=[math]::Acos([math]::Min(1.,$dot/$len))*180./[math]::PI
        $maxSpread[$alt]=[math]::Max($maxSpread[$alt],$spread)
        $engine=$origins[$i].Groups[1].Value
        $pose=$seen[$engine]
        $tr=$paths[$i].Groups
        if([long]$engine -le $lastDraw -or [int]$pose.f -lt 30 -or [long]$engine%1000 -ne [int]$tr[1].Value -or
           (!$Reduced -and [math]::Abs([long]$engine-[long]$onsets[$i+1].engine) -gt 1)){
            throw "Minigun trace outside its shot at $i"
        }
        $lastDraw=[long]$engine
        [double[]]$rootPoint=$tr[4].Value.Split(',')
        [double[]]$hit=$received[$i].Groups[2].Value.Split(',')[3..5]
        $range=Get-PeerDistance $rootPoint $hit
        $wire=Get-PeerDistance $rootPoint $ray[0..2]
        $minWireGap=[math]::Min($minWireGap,$wire)
        if($wire -lt 30 -or $range -lt 200 -or [math]::Abs([double]$tr[3].Value-($range-81.)) -gt .05 -or
           (Get-PeerDistance $rootPoint $pose.tip.Split(',')) -gt .05){throw "Minigun glint did not originate on the barrel at $i"}
        $axis=foreach($k in 0..2){($hit[$k]-$rootPoint[$k])/$range}
        $startPoint=foreach($k in 0..2){$rootPoint[$k]+76.5*$axis[$k]}
        $endPoint=foreach($k in 0..2){$hit[$k]-4.5*$axis[$k]}
        if((Get-PeerDistance $startPoint $tr[5].Value.Split(',')) -gt .05 -or
           (Get-PeerDistance $endPoint $tr[6].Value.Split(',')) -gt .05){throw "Incorrect Minigun tracer endpoints at $i"}
        # Compare the visible registered component with this shot. Its center
        # may already have advanced toward the impact by the time of capture.
        $glints=@($projected | Where-Object {$_.Groups[1].Value -eq $engine})
        [double[]]$remoteRay=$received[$i].Groups[2].Value.Split(',')
        $distance=Get-PeerDistance $remoteRay[0..2] $remoteRay[3..5]
        $duration=[math]::Clamp(.018+$distance*.000014,.024,.062)
        $age=[double]$pose.dt/$duration
        if($age -ge 1.){$age=.5}
        $matched=0
        foreach($glint in $glints){
            $g=$glint.Groups
            [double[]]$at=$g[6].Value.Split(',')
            $along=Get-PeerDistance $rootPoint $at
            $center=foreach($k in 0..2){$rootPoint[$k]+$along*$axis[$k]}
            if([math]::Abs($along-76.5-$age*($range-81.)) -lt .15 -and
               [math]::Abs([double]$g[8].Value-9.*(1.-.42*$age)) -lt .002 -and
               [math]::Abs([double]$g[8].Value-[double]$tr[2].Value) -lt .011 -and
               (Get-PeerDistance $axis $g[7].Value.Split(',')) -lt .001 -and
               (Get-PeerDistance $at $center) -lt .05){
                $inside=[double]$g[2].Value -ge 5 -and [double]$g[2].Value -le 1275 -and
                    [double]$g[3].Value -ge 5 -and [double]$g[3].Value -le 715 -and
                    [double]$g[4].Value -gt 10 -and $g[5].Value -eq '1'
                if($inside){++$inCrop}elseif(!$sideFallback){throw "Minigun glint outside view or obscured at $i"}
                ++$matched
            }
        }
        if($matched -ne 1){throw "No unique registered Minigun glint at $i"}
    }
    $summary.turnDegrees=$turn
    $summary.sideFallback=$sideFallback
    $summary.inCropGlints=$inCrop
    $summary.allGlintsInView=$inCrop -eq $want
    if($sideFallback){Write-Warning "Minigun side fallback. $inCrop/$want first glints in crop. Remaining paths are verified by component telemetry only."}
    $summary.primaryPeak=$peak[0]
    $summary.overdrivePeak=$peak[1]
    $summary.primaryCoastDegrees=$coast[0]
    $summary.overdriveCoastDegrees=$coast[1]
    $summary.minHeadDistancePx=$minHead
    $summary.minSightOffsetCm=$minWireGap
    $summary.primarySpreadDegrees=$maxSpread[0]
    $summary.overdriveSpreadDegrees=$maxSpread[1]
    $summary.glints=$paths.Count
}
if($launcher){
    if(!$anchor){$summary.turnDegrees=$turn}
    $summary.firstVisibleProxies=$flightIds.Count
    $summary.renderedGapCm=$gap
}
if($chorus){
    $summary.beamTicks=$bases.Count
    $summary.beamSegments=$segments
    $summary.beamGapCm=$beamGap
    $summary.beamEndErrorCm=$beamEnd
}
if($vortex -or $vault -or $chorus -or $anchor){
    $summary.maxGapPx=$maxPx
    $summary.minDiameterPx=$minPx
    $summary.minHeadDistancePx=$minHead
    if(!$Reduced -and !$chorus){$summary.minTrailAheadCm=$minTrail}
}
if($CheckOnly){
    $saved=Get-Content -LiteralPath "$dir/receipt.json" -Raw|ConvertFrom-Json
    foreach($k in $summary.Keys){
        if($saved.$k -cne $summary[$k]){throw "Receipt mismatch for $k"}
    }
    $phone=Get-Item -LiteralPath "$dir/observer-Phone.mp4"
    if($phone.Length -ge 3000000 -or (Get-FileHash -LiteralPath $phone.FullName).Hash -cne $saved.phoneHash){
        throw 'Recheck failed for the recorded observer clip'
    }
    if((Test-Path -LiteralPath "$dir/observer.bgra") -and
       (Get-FileHash -LiteralPath "$dir/observer.bgra").Hash -cne $saved.sha256){throw 'Raw film changed'}
    & $FFmpeg -v error -xerror -i $phone.FullName -f null -
    if($LASTEXITCODE){throw 'Peer decode failed'}
    "PASS rechecked $Mode $setting / $want accepted / $seq observer cycles"
    return
}
$film=Get-Item -LiteralPath "$dir/observer.bgra"
if($film.Length -ne 1280*720*4*$count){throw 'Invalid film length'}
# The peers run in real time. Use each observer timestamp to preserve the
# duration of a flash when readback stalls. Duplicate only to fill 60 Hz.
$lastTick=0
$clock=for($i=1;$i -lt $rows.Count;++$i){
    $tick=[math]::Round(1000000*([double]([regex]::Match($rows[$i].Value,' t=(\d+\.\d+)').Groups[1].Value)-$first))
    "$($tick-$lastTick)*gte(N,$i)"
    $lastTick=$tick
}
$filter="settb=1/1000000,setpts='"+($clock -join '+')+"',fps=60"
$master="$dir/observer.mov"
if(Test-Path -LiteralPath "$dir/observer-Phone.mp4"){throw 'A preview exists. Use a fresh capture directory.'}
& $FFmpeg -v error -n -f rawvideo -pixel_format bgra -video_size 1280x720 -framerate 60 -i $film.FullName -vf $filter -c:v png -threads 6 -an $master
if($LASTEXITCODE){throw 'Peer encode failed'}
$mobile=& "$PSScriptRoot/ExportPhonePreview.ps1" -Source $master -KeepResolution -Directory $dir -FFmpeg $FFmpeg
$phone=Get-Item -LiteralPath "$dir/observer-Phone.mp4"
if($phone.Length -ge 3000000 -or [math]::Abs($mobile.Seconds-$time) -gt .1){throw 'Phone review size or timing'}
& $FFmpeg -v error -xerror -i $phone.FullName -f null -
if($LASTEXITCODE){throw 'Peer decode failed'}
$summary.phoneHash=(Get-FileHash -LiteralPath $phone.FullName).Hash
$summary.sha256=(Get-FileHash -LiteralPath $film.FullName).Hash
$summary|ConvertTo-Json|Set-Content "$dir/receipt.json"
"PASS $Mode $setting / $want accepted / $seq observer cycles / $time seconds / $travel cm / flash $flash"
if(!$KeepFrames){
    Remove-Item -LiteralPath $master
    Remove-Item -LiteralPath $film.FullName
}
