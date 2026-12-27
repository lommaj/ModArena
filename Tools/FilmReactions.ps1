# Films ordinary matches in every mode with the -ReactionReel fixture.
# Each take produces the player's first-person view, a side camera on the
# opponent being shot, a combined side-by-side review and the REEL telemetry.
# Windows PowerShell 5.1 compatible.
[CmdletBinding()]
param(
    [string[]]$Modes=@('ArenaDM','ArenaCTF','Circuit','Relay','Salt','Instagib','InstaFreeze'),
    [int]$Seconds=40,
    [string]$Stage='D:\MA\Reels',
    [string]$Tag='before',
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$FFmpeg='C:\Program Files\Virtual Desktop Streamer\ffmpeg.exe',
    [switch]$KeepFrames,
    [switch]$VortexGripStudy,
    # Owner-only discharge, texture and recoil proof. Leaves other directors unchanged.
    [switch]$OwnerOptics,
    [switch]$OwnerGripStudy,
    # One-based slot. Circuit key 8 uses actual charged volleys, 10 is
    # close-range Hammer, 12 always records one timed launch/teleport cycle.
    [ValidateRange(0,12)][int]$WeaponKey=0,
    [switch]$Sustain,
    # Circuit 1 paired pickup + primary + alternate, 3 auto + manual, 4 continuous beam, 8 fan + tight + grenades, 10 Hammer surface sweep, 11 rotary overdrive.
    [switch]$AlternateHold,
    [double]$Exposure=1.6,
    # Modern Strike, fixed five-second exercise via keyboard and mouse.
    [switch]$Knife,
    # Matched five-second Relay exercises, one actual class tool or pistol per take.
    [ValidateSet('Wrench','Injector','RailPistol')][string]$Service,
    [ValidateSet('Spillway','PumpHouse','Sunlock','Cableworks')][string]$SurfaceArena,
    # 100 frames at 60 Hz. Single uninterrupted discharge and recharge before a round reset.
    [switch]$RailCycle
)
$ErrorActionPreference='Stop'
if($OwnerGripStudy -and !$OwnerOptics){throw 'OwnerGripStudy requires OwnerOptics'}
if($OwnerOptics -and (!$SurfaceArena -or $Modes.Count -ne 1 -or $WeaponKey -ne 1 -or !$Sustain -or
    !(($Modes[0] -eq 'ArenaDM' -and !$RailCycle) -or ($Modes[0] -eq 'InstaFreeze' -and $RailCycle)))){
    throw 'OwnerOptics requires a sustained key 1 surface take in ArenaDM or InstaFreeze with RailCycle'
}
if($VortexGripStudy -and (!$SurfaceArena -or $Modes.Count -ne 1 -or $Modes[0] -ne 'ArenaDM' -or $WeaponKey -ne 6)){
    throw 'VortexGripStudy requires one ArenaDM surface run with WeaponKey 6'
}
$railSurface=$SurfaceArena -and $Modes[0] -in 'Instagib','InstaFreeze' -and $WeaponKey -eq 1
$loadSurface=$SurfaceArena -and $Modes[0] -eq 'Circuit' -and $WeaponKey -in 3,8 -and $AlternateHold -and !$Sustain
$duetSurface=$SurfaceArena -and $Modes[0] -eq 'Circuit' -and $WeaponKey -eq 1 -and ($AlternateHold.IsPresent -xor $Sustain.IsPresent)
$chorusSurface=$SurfaceArena -and $Modes[0] -eq 'Circuit' -and $WeaponKey -eq 4 -and ($AlternateHold.IsPresent -xor $Sustain.IsPresent)
$hammerSurface=$SurfaceArena -and $Modes[0] -eq 'Circuit' -and $WeaponKey -eq 10 -and ($AlternateHold.IsPresent -xor $Sustain.IsPresent)
$miniSurface=$SurfaceArena -and $Modes[0] -eq 'Circuit' -and $WeaponKey -eq 11 -and ($AlternateHold.IsPresent -xor $Sustain.IsPresent)
$discSurface=$SurfaceArena -and $Modes[0] -eq 'Circuit' -and $WeaponKey -eq 12 -and !$Sustain -and !$AlternateHold
$relaySurface=$SurfaceArena -in 'Sunlock','Cableworks' -and $Modes[0] -eq 'Relay' -and !$Sustain -and !$AlternateHold
$anchorSurface=$relaySurface -and $WeaponKey -eq 4
$swiftSurface=$relaySurface -and $WeaponKey -eq 1
if($Service){
    if(!$relaySurface -or $WeaponKey -or $RailCycle -or $Knife -or $Modes.Count -ne 1 -or $Seconds -ne 5){
        throw 'Service requires -Modes Relay -Seconds 5 -SurfaceArena Sunlock or Cableworks without other weapon options'
    }
    $Service=@{Wrench='Wrench';Injector='Injector';RailPistol='RailPistol'}[$Service]
}
if($RailCycle){
    if(!$railSurface -or $PSBoundParameters.ContainsKey('Seconds')){throw 'RailCycle uses a fixed duration with an Instagib or InstaFreeze surface take. Omit Seconds.'}
    $Seconds=5
}
if($SurfaceArena){
    $arenaSurface=$Modes[0] -eq 'ArenaDM' -and $WeaponKey -in 1..9
    if($anchorSurface -or $swiftSurface -or $Service){
        if($Modes.Count -ne 1 -or $Seconds -ne 5 -or $Knife){throw 'Swift and Anchor require one five-second Relay capture'}
        $SurfaceArena=if($SurfaceArena -eq 'Sunlock'){'Sunlock'}else{'Cableworks'}
    }elseif($SurfaceArena -in 'Sunlock','Cableworks'){throw 'Use Relay key 1 or 4, or Service, on Sunlock and Cableworks'}
    elseif($Modes.Count -ne 1 -or $Seconds -ne 5 -or $Knife -or
       (!$duetSurface -and !$chorusSurface -and !$hammerSurface -and !$miniSurface -and !$discSurface -and !$loadSurface -and ((!$arenaSurface -and !$railSurface) -or !$Sustain -or $AlternateHold))){
        throw 'SurfaceArena requires five seconds. Use Sustain for ArenaDM keys 1..9 or rail key 1, AlternateHold for Circuit 3 or 8, Sustain or AlternateHold for Circuit 1, 4, 10 or 11. Circuit 12 uses neither switch.'
    }else{$SurfaceArena=if($SurfaceArena -eq 'Spillway'){'Spillway'}else{'PumpHouse'}}
}
if($WeaponKey -and !$railSurface -and !$anchorSurface -and !$swiftSurface -and ($Modes.Count -ne 1 -or $Modes[0] -notin 'ArenaDM','Circuit' -or
   ($Modes[0] -eq 'ArenaDM' -and $WeaponKey -gt 10))){throw 'WeaponKey requires ArenaDM 1..10 or Circuit 1..12 alone'}
if($Knife -and ($Modes.Count -ne 1 -or $Modes[0] -ne 'Salt' -or $Seconds -ne 5 -or $WeaponKey -or $Sustain -or $AlternateHold)){
    throw 'Knife requires -Modes Salt -Seconds 5 alone'
}
if($Sustain -and !$WeaponKey){throw 'Sustain needs a WeaponKey'}
if($AlternateHold -and ($Sustain -or $Modes[0] -ne 'Circuit' -or (!$hammerSurface -and $WeaponKey -notin 1,3,4,8,11))){
    throw 'AlternateHold requires Circuit WeaponKey 1, 3, 4, 8, 10 (SurfaceArena only) or 11 without Sustain'
}
$root=Split-Path -Parent $PSScriptRoot
$urls=@{
    ArenaDM ='/Script/ModArena.ArenaMode?Arena=Foundry?Mode=DM?Front=Match?Profile=Foundry?TimeLimit=0'
    ArenaCTF='/Script/ModArena.ArenaMode?Arena=Foundry?Mode=CTF?Front=Match?Profile=Foundry?TimeLimit=0'
    Instagib='/Script/ModArena.ArenaMode?Arena=Foundry?Mode=INSTAGIB?Front=Match?Profile=Foundry?TimeLimit=0'
    InstaFreeze='/Script/ModArena.ArenaMode?Arena=Foundry?Mode=INSTAFREEZE?Front=Match?Profile=Foundry?TimeLimit=0'
    Circuit ='/Script/ModArena.CircuitMode?Arena=PumpHouse?Mode=DM?Front=Match?Profile=Foundry?TimeLimit=0'
    Relay   ='/Script/ModArena.RelayMode?Arena=Sunlock?Mode=CTF?Profile=Foundry?Front=Match?TimeLimit=0'
    Salt    ='/Script/ModArena.SaltRunMode?Arena=Saltworks?Mode=SALTRUN?Front=Match?Profile=Foundry'
}
# Zero on the keyboard selects BFG10K only in arenas with its pickup.
if($Modes[0] -eq 'ArenaDM' -and $WeaponKey -eq 10){$urls.ArenaDM=$urls.ArenaDM.Replace('Arena=Foundry','Arena=CampingGrounds')}
if($SurfaceArena){$urls[$Modes[0]]=$urls[$Modes[0]] -replace '\?Arena=[^?]+',"?Arena=$SurfaceArena"}
# A stock one-opponent match leaves room to film the recovery at normal HP.
if($hammerSurface -or $discSurface){$urls.Circuit+='?BotSlots=1'}

# The regular take verifier checks frame files and the side stream. In this
# mode also require a fresh selection, accepted primary presses in Live,
# matching observed recoveries and an attributed HP change in contact range.
function Assert-KnifeReel([string]$Log,[int]$Count){
    $records=@(Select-String -LiteralPath $Log -Pattern 'REEL (knife|subject |approach |finish )')
    if($Count -ne 300 -or $records.Count -lt 8 -or
       $records[0].Line -cnotmatch 'REEL knifeSelect key=3 slot=2 life=(\d+) phase=Live\s*$'){
        throw 'Missing knife selection in a five second take'
    }
    $life=$Matches[1]
    if($records[1].Line -cnotmatch 'REEL subject f=0 kind=pawn ' -or
       $records[2].Line -cnotmatch 'REEL approach f=0 range=(74|78|82|86)\s*$'){
        throw 'Expected a single close start on a live opponent'
    }
    $swings=0
    $contacts=0
    $i=3
    $prior=-42
    while($i -lt $records.Count-2){
        if($records[$i].Line -cnotmatch 'REEL knifeNear f=(\d+) centersMm=([1-9]\d*) leadMm=(\d+) sun=1\s*$' -or
           [int]$Matches[2] -gt 820 -or [int]$Matches[3] -gt 880){
            throw 'Missing close daylight approach at input'
        }
        $f=[int]$Matches[1]
        $i++
        if($f -lt $prior+48 -or $f -gt 276 -or $records[$i].Line -cnotmatch "REEL knifeShot f=$f life=$life mouse=1 heavy=0 before=([1-9]\d*)\s*$"){
            throw "Invalid accepted knife input at frame $f"
        }
        $prior=$f
        $before=[int]$Matches[1]
        $i++
        $hit=$records[$i].Line -cmatch 'REEL knifeHit '
        if($hit){
            if($records[$i].Line -cnotmatch "REEL knifeHit f=$f mm=([1-9]\d*) base=(55|110) before=$before after=(\d+)\s*$" -or
               [int]$Matches[1] -gt 1950 -or [int]$Matches[3] -ge $before){
                throw "Invalid watched contact at frame $f"
            }
            $contacts++
            $i++
        }
        $best=2147483647
        $closest=0
        for($age=0;$age -le 12;$age++){
            if($records[$i].Line -cnotmatch "REEL knifeGap f=$f age=$age tipToSkinMm=(\d+) sideRightMm=(-?\d+) sideUpMm=(-?\d+) depthMm=(-?\d+)\s*$"){
                throw "Missing world knife measurement at frame $f age $age"
            }
            $gap=[int]$Matches[1]
            $length=[Math]::Sqrt([Math]::Pow([double]$Matches[2],2)+[Math]::Pow([double]$Matches[3],2)+[Math]::Pow([double]$Matches[4],2))
            if([Math]::Abs($gap-$length) -gt 1.5){throw "Inconsistent knife distance at frame $f age $age"}
            if($gap -lt $best){$best=$gap; $closest=$f+$age}
            $i++
        }
        Write-Host "Knife input $f hit=$hit closest world tip to posed surface $best mm at $closest"
        if($hit -and $best -gt 50){Write-Warning "Review visible reach before sharing. Nearest tip was $best mm from posed skin."}
        if($records[$i].Line -cnotmatch "REEL knifeCycle f=$f peakMm=(\d+) outDeci=(\d+) backDeci=(\d+) recovered=1\s*$" -or
           [int]$Matches[1] -lt 140 -or [int]$Matches[1] -gt 161 -or [int]$Matches[2] -lt 100 -or
           [int]$Matches[3] -lt 20){
            throw "Missing mounted knife stroke and cord recovery at frame $f"
        }
        $swings++
        $i++
    }
    if(!$contacts -or $i -ne $records.Count-2 -or
       $records[$i].Line -cnotmatch "REEL knifeEnd samples=300 swings=$swings contacts=$contacts cycles=$swings traces=0 stray=0\s*$" -or
       $records[-1].Line -cnotmatch 'REEL finish frames=300 hits=\d+ deaths=[01] subjects=1 teleports=1 reason=complete\s*$'){
        throw 'Incomplete knife evidence, extra relocation or unexpected shot effects'
    }
}

function Assert-FocusedReel([string]$Log,[int]$Count,[int]$Key,[bool]$Continuous,[string]$Playlist='ArenaDM',[bool]$Alt=$false){
    $circuit=$Playlist -eq 'Circuit'
    if($Alt -and (!$circuit -or $Key -notin 1,3,4,8,10,11 -or $Continuous)){throw 'Unsupported alternate hold'}
    $rotary=$Alt -and $Key -eq 11
    $bio=$Alt -and $Key -eq 3
    $hammer=$circuit -and $Key -eq 10
    $beacon=$circuit -and $Key -eq 12
    $melee=$hammer -or (!$circuit -and $Key -eq 4)
    if($circuit){
        $label=@('DUET','LOOP','VAULT','CHORUS','NEEDLE','NEXUS','BLOOM','WISP','CROWN','HAMMER','MINIGUN','TRANSLOCATOR')[$Key-1]
        $action=@('duet','loop','vault','chorus','needle','nexus','bloom','wisp','crown','impacthammer','minigun','translocator')[$Key-1]
    }else{
        $label=@('PULSE','TIDE','NOVA','FLUX','COMET','VORTEX','ARC','PRISM','ECLIPSE','BFG10K')[$Key-1]
    }
    if($Playlist -eq 'Instagib'){$label='LANCE'}
    if($Playlist -eq 'Relay' -and $Key -eq 4){$label='ANCHOR'}
    if($Playlist -eq 'Relay' -and $Key -eq 1){$label='SWIFT'}
    if($Playlist -eq 'InstaFreeze'){$label='GLACIER'}
    if(!$label){throw "No $Playlist item at key $Key"}
    $start=@(Select-String -LiteralPath $Log -Pattern 'REEL focus ')
    $end=@(Select-String -LiteralPath $Log -Pattern 'REEL focusEnd ')
    $shots=@(Select-String -LiteralPath $Log -Pattern 'REEL shot ')
    if($start.Count -ne 1 -or $start[0].Line -cnotmatch "REEL focus key=$Key weapon=$label sustain=$([int]$Continuous)\s*$" -or
       $end.Count -ne 1 -or !$shots.Count -or $end[0].Line -cnotmatch "REEL focusEnd key=$Key accepted=$($shots.Count) stray=0\s*$"){
        throw "Missing or inconsistent accepted $label shot evidence in $Log"
    }
    $items=@(Select-String -LiteralPath $Log -Pattern 'REEL circuit ')
    if($Playlist -eq 'Relay'){
        if($Key -eq 1){
            if($Count -ne 300 -or $Continuous -or $Alt -or $items.Count){throw 'Unexpected Swift capture mode'}
            Assert-SwiftShots $shots.Line
            return
        }
        if($Count -ne 300 -or $Continuous -or $Alt -or $Key -ne 4 -or $items.Count -or $shots.Count -ne 2 -or
           $shots[0].Line -cnotmatch 'REEL shot f=60 key=4 slot=3 display=3 life=(\d+) held=1 heavy=0 valid=1\s*$' -or
           $shots[1].Line -cnotmatch "REEL shot f=144 key=4 slot=3 display=3 life=$($Matches[1]) held=1 heavy=1 valid=1\s*$"){
            throw "Expected two accepted Anchor shots on the same life in $Log"
        }
        return
    }
    $phases=@(Select-String -LiteralPath $Log -Pattern 'REEL beacon ')
    $buttons=@(Select-String -LiteralPath $Log -Pattern 'REEL secondary ')
    $ammo=@(Select-String -LiteralPath $Log -Pattern 'REEL alternate ')
    $beam=@(Select-String -LiteralPath $Log -Pattern 'REEL beam ')
    $cells=@(Select-String -LiteralPath $Log -Pattern 'REEL cells ')
    $drum=@(Select-String -LiteralPath $Log -Pattern 'REEL drum ')
    if(!$rotary -and $drum.Count){throw "Unexpected Minigun markers in $Log"}
    $rockets=@(Select-String -LiteralPath $Log -Pattern 'REEL rocketKey ')
    $paired=$Alt -and $Key -eq 1
    $pairs=@(Select-String -LiteralPath $Log -Pattern 'REEL pair(Drop|Pose|Key) ')
    if(!$paired -and $pairs.Count){throw "Unexpected paired Duet markers in $Log"}
    if($paired){
        if($shots.Count -ne 26 -or $items.Count -ne 26 -or $ammo.Count -ne 26 -or $pairs.Count -ne 41 -or
           $beam.Count -or $cells.Count -or $buttons.Count -or $rockets.Count -or $phases.Count -or $Count -lt 296 -or
           (Select-String -LiteralPath $Log -Pattern 'REEL refill ' -Quiet)){
            throw "Incomplete paired Duet input in $Log"
        }
        $events=@(Select-String -LiteralPath $Log -Pattern 'REEL (pair(Drop|Pose|Key)|shot|circuit|alternate) ')
        $idx=0
        $last=$start[0].LineNumber
        if($events[0].Line -cnotmatch 'REEL pairDrop f=30 life=([1-9]\d*) phase=seed\s*$'){throw "Missing Duet drop in $Log"}
        $life=$Matches[1]
        $expect=@("pairDrop f=30 life=$life phase=seed","pairDrop f=50 life=$life phase=walk",
            "pairDrop f=(?:5[1-9]|[6-8]\d|9[0-6]) life=$life phase=collected","pairDrop f=110 life=$life phase=rest")
        $opening=@()
        $recovery=@()
        for($j=0;$j -lt 26;++$j){
            $heavyInput=[int]($j -ge 4)
            $primary=1-$heavyInput
            $time=if($heavyInput){180+4.125*($j-4)}else{114+14*$j}
            if($j -le 4){$expect+="pairKey f=$time life=$life lmb=$primary rmb=$heavyInput"}
            if($shots[$j].Line -cnotmatch 'REEL shot f=(\d+) '){throw "Missing Duet shot $j in $Log"}
            $f=[int]$Matches[1]
            if([Math]::Abs($time-$f) -gt .999 -or (!$heavyInput -and $time -ne $f) -or
               ($j -gt 4 -and ($f-$prior) -notin 4,5)){throw "Wrong Duet cadence in $Log"}
            # Independent 60 Hz samples in micrometres. One tick into
            # a 180 or 130.625 ms cycle, and five or six ticks into the
            # previous alternate cycle (3 cm travel, cubic in and out).
            $opening+=$(if($heavyInput){13767}else{8165})
            $recovery+=$(if($j -le 4){0}elseif($f-$prior -eq 4){17178}else{8667})
            $prior=$f
            $expect+="shot f=$f key=1 slot=0 display=0 life=$life held=1 heavy=$heavyInput valid=1"
            $expect+="circuit f=$f weapon=DUET action=duet volley=0"
            $expect+="alternate f=$f life=$life rmb=$heavyInput ammo=-1 remaining=-1"
            $left=$j%2
            $expect+="pairPose f=$($f+1) life=$life flash=$($left+1) rightUm=(\d+) leftUm=(\d+)"
            if(!$heavyInput){$expect+="pairKey f=$($f+2) life=$life lmb=0 rmb=0"}
        }
        $expect+="pairKey f=269 life=$life lmb=0 rmb=0"
        $expect+="pairDrop f=295 life=$life phase=rest"
        if($events.Count -ne $expect.Count){throw "Missing paired rig evidence in $Log"}
        $sample=0
        foreach($line in $expect){
            $event=$events[$idx++]
            if($event.LineNumber -le $last -or $event.LineNumber -ge $end[0].LineNumber -or
               $event.Line -cnotmatch "REEL $line\s*$"){throw "Invalid paired event $idx in $Log"}
            $last=$event.LineNumber
            if($line.StartsWith('pairPose')){
                $a=[int]$Matches[1]
                $b=[int]$Matches[2]
                if($line.Contains('flash=2')){$a,$b=$b,$a}
                if([Math]::Abs($a-$opening[$sample]) -gt 10 -or [Math]::Abs($b-$recovery[$sample]) -gt 10){
                    throw "Wrong Duet slide at $idx in $Log"
                }
                ++$sample
            }
        }
        return
    }
    if($Alt -and $Key -eq 8){
        # The full load, tightened pair and lob have different server
        # callbacks. Check actual inputs, chamber counts and spend for each.
        if($shots.Count -ne 3 -or $items.Count -ne 3 -or $ammo.Count -ne 3 -or $rockets.Count -ne 8 -or
           $buttons.Count -or $beam.Count -or $cells.Count -ne 14 -or $Count -lt 300 -or
           (Select-String -LiteralPath $Log -Pattern 'REEL (refill|hammerContact|hammerEnd|fluxContact|fluxEnd|beacon) ' -Quiet)){
            throw "Invalid Wisp cycle in $Log"
        }
        if($shots[0].Line -cnotmatch 'REEL shot f=(\d+) key=8 slot=7 display=7 life=([1-9]\d*) held=1 heavy=0 valid=1\s*$'){
            throw "Missing Wisp full load in $Log"
        }
        $life=$Matches[2]
        $full=[int]$Matches[1]
        if([Math]::Abs($full-165) -gt 1){throw "Incorrect Wisp load time in $Log"}
        $order=@($start[0],$cells[0],$rockets[0]) + $cells[1..5] +
            @($shots[0],$items[0],$ammo[0],$cells[6],$rockets[1],$cells[7],
              $rockets[2],$cells[8],$rockets[3],$rockets[4],$cells[9],$rockets[5],
              $shots[1],$items[1],$ammo[1],$cells[10],$cells[11],$rockets[6],
              $shots[2],$items[2],$ammo[2],$cells[12],$rockets[7],$cells[13],$end[0])
        for($i=1;$i -lt $order.Count;++$i){
            if($order[$i].LineNumber -le $order[$i-1].LineNumber){throw "Out of order Wisp evidence in $Log"}
        }
        for($i=0;$i -lt 8;++$i){
            $f=@(30,($full+1),195,210,216,225,282,287)[$i]
            $left=@(1,0,1,1,1,0,0,0)[$i]
            $right=[int]($i -eq 3 -or $i -eq 6)
            if($rockets[$i].Line -cnotmatch "REEL rocketKey f=$f life=$life lmb=$left rmb=$right\s*$"){
                throw "Invalid Wisp trigger transition in $Log"
            }
        }
        for($i=0;$i -lt 3;++$i){
            $f=@($full,225,282)[$i]
            $left=[int]($i -ne 1)
            $heavy=[int]($i -ne 0)
            $right=[int]($i -eq 2)
            $volley=@(6,2,0)[$i]
            $before=@(16,10,8)[$i]
            $after=@(10,8,6)[$i]
            if($shots[$i].Line -cnotmatch "REEL shot f=$f key=8 slot=7 display=7 life=$life held=$left heavy=$heavy valid=1\s*$" -or
               $items[$i].Line -cnotmatch "REEL circuit f=$f weapon=WISP action=wisp volley=$volley\s*$" -or
               $ammo[$i].Line -cnotmatch "REEL alternate f=$f life=$life rmb=$right ammo=$before remaining=$after\s*$"){
                throw "Unexpected Wisp release or ammo debit in $Log"
            }
        }
        for($i=0;$i -lt 14;++$i){
            $f=@(30,31,58,85,112,139,($full+1),($full+12),196,223,226,237,283,294)[$i]
            $red=@(0,1,2,3,4,5,6,0,1,2,2,0,3,0)[$i]
            $charging=if($i -in 6,10,12){0}else{$red}
            $tolerance=[int]($i -in 2,3,4,5,9)
            if($cells[$i].Line -cnotmatch "REEL cells f=(\d+) life=$life charging=$charging red=$red\s*$" -or
               [Math]::Abs([int]$Matches[1]-$f) -gt $tolerance){throw "Wrong Wisp charge display in $Log"}
        }
        return
    }
    if($rockets.Count){throw "Unexpected rocket input in $Log"}
    if(!$Alt -and ($buttons.Count -or $ammo.Count -or $beam.Count -or $cells.Count)){throw "Unexpected alternate in $Log"}
    if($Alt){
        $edges=if($bio){@(30,0,180,230)}elseif($hammer){@(60,200)}elseif($chorusSurface -or $miniSurface){@(45,189)}else{@(30,174)}
        if($buttons.Count -ne $edges.Count -or $ammo.Count -ne $shots.Count -or
           ($bio -and ($shots.Count -ne 2 -or $beam.Count -or $cells.Count -ne 12)) -or
           ($rotary -and ($shots.Count -ne 44 -or $drum.Count -ne 181 -or $beam.Count -or $cells.Count -or $Count -lt 211)) -or
           ($hammer -and ($shots.Count -ne 7 -or $beam.Count -or $cells.Count -or $Count -ne 300)) -or
           (!$bio -and !$rotary -and !$hammer -and ($shots.Count -lt 30 -or $beam.Count -ne $shots.Count -or $cells.Count)) -or
           (Select-String -LiteralPath $Log -Pattern 'REEL refill ' -Quiet)){
            throw "Incomplete alternate hold in $Log"
        }
        $life=$null
        for($j=0;$j -lt $buttons.Count;++$j){
            $edge=$buttons[$j]
            $down=1-($j%2)
            if($edge.LineNumber -le $start[0].LineNumber -or $edge.LineNumber -ge $end[0].LineNumber -or
               $edge.Line -cnotmatch "REEL secondary f=(\d+) life=([1-9]\d*) down=$down\s*$"){throw "Invalid button in $Log"}
            if(!$j){$life=$Matches[2]}
            if($Matches[2] -ne $life){throw "Interrupted hold in $Log"}
            if(!$edges[$j]){$edges[$j]=[int]$Matches[1]}
            if($edges[$j] -ne [int]$Matches[1]){throw "Incorrect hold duration in $Log"}
        }
        $remaining=if($bio){24}elseif($rotary){60}elseif($hammer){-1}else{45}
        $interval=if($rotary){3.3}elseif($hammer){22.8}else{3.9}
        $stepFrames=if($hammer){22,23}else{3,4}
    }
    if(($circuit -and $items.Count -ne $shots.Count) -or (!$circuit -and $items.Count) -or
       (!$beacon -and $phases.Count) -or ($beacon -and ($shots.Count -ne 2 -or $phases.Count -ne 4)) -or
       (!$hammer -and (Select-String -LiteralPath $Log -Pattern 'REEL hammer(Contact|End) ' -Quiet)) -or
       ($circuit -and (Select-String -LiteralPath $Log -Pattern 'REEL flux(Contact|End) ' -Quiet))){
        throw "Unexpected focused item telemetry in $Log"
    }
    $slot=$Key-1
    $previous=-1
    $accepted=@{}
    $index=0
    $held=if($circuit -and $Key -eq 8){'[01]'}else{'1'}
    foreach($shot in $shots){
        $heavy=[int]($Alt -or ($beacon -and $index -eq 1) -or $Playlist -in 'Instagib','InstaFreeze')
        if($Alt){$held=[int](!$bio -or !$index)}
        if($shot.LineNumber -le $start[0].LineNumber -or $shot.LineNumber -ge $end[0].LineNumber -or
           $shot.Line -cnotmatch "REEL shot f=(\d+) key=$Key slot=$slot display=$slot life=(\d+) held=$held heavy=$heavy valid=1\s*$"){
            throw "Unexpected fire in $Log at line $($shot.LineNumber)"
        }
        $frame=[int]$Matches[1]
        if($frame -le $previous -or $frame -ge $Count){throw "Invalid shot frame $frame in $Log"}
        if($Alt -and ($Matches[2] -ne $life -or
           ($bio -and ((!$index -and ($frame -lt 113 -or $frame -gt 115 -or $edges[1] -ne $frame+1)) -or ($index -and $frame -ne 230))) -or
           (!$bio -and ((!$index -and $frame -ne $edges[0]) -or $frame -ge $edges[1] -or
             ($index -and (($frame-$previous) -notin $stepFrames)) -or [Math]::Abs(($frame-$edges[0])-$interval*$index) -gt 1.01)))){
            throw "Unexpected alternate timing or life in $Log"
        }
        $previous=$frame
        $accepted[$frame]=@($shot.LineNumber,$Matches[2])
        if($circuit){
            $volley=if($bio){@(5,3)[$index]}elseif($Key -eq 8){'[1-6]'}else{'0'}
            $item=$items[$index]
            if($item.LineNumber -le $shot.LineNumber -or $item.LineNumber -ge $end[0].LineNumber -or
               ($index+1 -lt $shots.Count -and $item.LineNumber -ge $shots[$index+1].LineNumber) -or
               $item.Line -cnotmatch "REEL circuit f=$frame weapon=$label action=$action volley=$volley\s*$"){
                throw "Wrong Circuit action in $Log"
            }
        }
        if($Alt){
            $spend=$ammo[$index]
            $after=$remaining-$(if($bio){@(3,2)[$index]}elseif($hammer){0}else{1})
            $next=if($index+1 -lt $shots.Count){$shots[$index+1]}else{$end[0]}
            if($spend.LineNumber -le $item.LineNumber -or $spend.LineNumber -ge $next.LineNumber -or
               $spend.Line -cnotmatch "REEL alternate f=$frame life=$life rmb=$held ammo=$remaining remaining=$after\s*$"){
                throw "Unverified alternate input or ammo debit in $Log"
            }
            $remaining=$after
            if($bio){
                $press=$buttons[2*$index]
                $release=$buttons[2*$index+1]
                if($press.LineNumber -ge $shot.LineNumber -or
                   (!$index -and ($release.LineNumber -le $spend.LineNumber -or $release.LineNumber -ge $buttons[2].LineNumber)) -or
                   ($index -and ($release.LineNumber -ge $shot.LineNumber -or $press.LineNumber -ge $release.LineNumber))){
                    throw "Out of order Vault hold in $Log"
                }
            }elseif($hammer){
                if($buttons[0].LineNumber -ge $shot.LineNumber -or $buttons[1].LineNumber -le $spend.LineNumber){
                    throw "Hammer sweep outside held input in $Log"
                }
            }elseif($rotary){
                if($buttons[0].LineNumber -ge $shot.LineNumber -or $buttons[1].LineNumber -le $spend.LineNumber -or
                   $drum[$frame-30].LineNumber -ge $shot.LineNumber -or $drum[$frame-29].LineNumber -le $spend.LineNumber){
                    throw "Uncredited Minigun shot in $Log"
                }
            }else{
                $mark=$beam[$index]
                if($buttons[0].LineNumber -ge $shot.LineNumber -or $buttons[1].LineNumber -le $mark.LineNumber -or
                   $mark.LineNumber -le $spend.LineNumber -or $mark.LineNumber -ge $next.LineNumber -or
                   $mark.Line -cnotmatch "REEL beam f=$frame life=$life segments=(4|8) lengthMm=([1-9]\d*)\s*$" -or
                   [int]$Matches[2] -lt 10 -or [int]$Matches[2] -gt 11500){throw "Unverified beam event in $Log"}
            }
        }
        ++$index
    }
    if($rotary){
        # 60 Hz pre-actor observations. Predict position by integrating
        # acceleration once, full speed through the final drive window,
        # then a free coast. A stalled or reversed action fails separately
        # from input, ammo, accepted-shot and observer checks.
        $speed=25.0/.055
        $ramp=$speed/2850.0
        $until=($previous-$edges[0])/60.0+.16
        $line=$start[0].LineNumber
        for($sample=0;$sample -le 180;++$sample){
            $f=30+$sample
            $row=$drum[$sample]
            if($row.LineNumber -le $line -or $row.LineNumber -ge $end[0].LineNumber -or
               $row.Line -cnotmatch "REEL drum f=$f life=$life milliDeg=(-?\d+)\s*$" -or
               ($f -eq $edges[0] -and $row.LineNumber -ge $buttons[0].LineNumber) -or
               ($f -eq $edges[1]+1 -and $row.LineNumber -le $buttons[1].LineNumber)){
                throw "Invalid Minigun observation at $f in $Log"
            }
            $line=$row.LineNumber
            $t=[math]::Max(0.,($f-$edges[0])/60.0)
            $rise=[Math]::Min($t,$ramp)
            $coast=[Math]::Min([Math]::Max($t-$until,0.0),$speed/1600.0)
            $expected=1425.0*$rise*$rise+$speed*([Math]::Min($t,$until)-$rise+$coast)-800.0*$coast*$coast
            $seen=[int]$Matches[1]
            $errorDeg=[Math]::Abs((($expected-$seen/1000.0+1980.0)%360.0)-180.0)
            if([Math]::Abs($seen) -gt 180000 -or $errorDeg -gt .20){
                throw "Incorrect mounted Minigun phase at $f in $Log"
            }
        }
    }
    if($Alt -and !$bio -and ($previous -lt $edges[1]-4 -or $previous -ge $edges[1])){throw "Short continuous hold in $Log"}
    if($bio){
        # The pre-actor tick sees the previous input's completed material update.
        $signals=@(0,1,2,3,4,5,0,1,2,3,3,0)
        $times=@(30,31,52,73,94,$edges[1],($edges[1]+11),181,202,223,231,242)
        $lastLine=$start[0].LineNumber
        for($j=0;$j -lt $signals.Count;++$j){
            $mark=$cells[$j]
            $red=$signals[$j]
            $charging=if($j -in 5,10){0}else{$red}
            $tolerance=if($j -in 0,1,5,6,7,10,11){0}else{1}
            if($mark.LineNumber -le $lastLine -or $mark.LineNumber -ge $end[0].LineNumber -or
               $mark.Line -cnotmatch "REEL cells f=(\d+) life=$life charging=$charging red=$red\s*$" -or
               [Math]::Abs([int]$Matches[1]-$times[$j]) -gt $tolerance){
                throw "Incorrect Vault charge, release or reset in $Log"
            }
            $lastLine=$mark.LineNumber
        }
        if($cells[0].LineNumber -ge $buttons[0].LineNumber -or $cells[1].LineNumber -le $buttons[0].LineNumber -or
           $cells[4].LineNumber -ge $shots[0].LineNumber -or $cells[5].LineNumber -le $ammo[0].LineNumber -or
           $cells[5].LineNumber -ge $buttons[1].LineNumber -or $cells[6].LineNumber -le $buttons[1].LineNumber -or
           $cells[6].LineNumber -ge $buttons[2].LineNumber -or $cells[7].LineNumber -le $buttons[2].LineNumber -or
           $cells[9].LineNumber -ge $buttons[3].LineNumber -or $cells[10].LineNumber -le $ammo[1].LineNumber){
            throw "Uncredited Vault display in $Log"
        }
    }
    if($beacon){
        $id=$life=$null
        $last=-1
        for($j=0;$j -lt 4;++$j){
            $phase=@('launch','deployed','teleport','recovered')[$j]
            $mark=$phases[$j]
            $suffix=@(' travelMm=0','',' travelMm=(\d+)','')[$j]
            if($mark.Line -cnotmatch "REEL beacon f=(\d+) life=(\d+) id=([1-9]\d*) phase=$phase$suffix\s*$"){
                throw "Malformed beacon $phase in $Log"
            }
            $f=[int]$Matches[1]
            if(!$j){$life=$Matches[2];$id=$Matches[3]}
            if($Matches[2] -ne $life -or $Matches[3] -ne $id -or $f -le $last -or $f -ge $Count -or
               $mark.LineNumber -ge $end[0].LineNumber -or ($j -and $mark.LineNumber -le $phases[$j-1].LineNumber) -or
               ($j -eq 1 -and $mark.LineNumber -ge $shots[1].LineNumber) -or
               ($j -eq 2 -and ([int]$Matches[4] -lt 500 -or $f-$launch -lt 84)) -or
               ($j -eq 3 -and $f-$last -lt 30)){
                throw "Inconsistent beacon $phase in $Log"
            }
            if($j -eq 0 -or $j -eq 2){
                $i=[int]($j/2)
                if(!$accepted.ContainsKey($f) -or $accepted[$f][0] -ne $shots[$i].LineNumber -or
                   $accepted[$f][1] -ne $life -or $mark.LineNumber -le $items[$i].LineNumber){
                    throw "Uncredited beacon $phase in $Log"
                }
                if(!$j){$launch=$f}
            }
            $last=$f
        }
        if((Select-String -LiteralPath $Log -Pattern 'REEL approach ' -Quiet) -or
           !(Select-String -LiteralPath $Log -Pattern 'REEL finish .* teleports=0 reason=complete\s*$' -Quiet)){
            throw "Director repositioned during beacon sequence in $Log"
        }
    }
    if($melee){
        $kind=if($hammer){'hammer'}else{'flux'}
        $damage=if($hammer -and $Alt){35}elseif($hammer){110}else{55}
        $reachMm=if($hammer -and $Alt){2600}else{2200}
        # A valid swing can miss. Require damage to the subject from that
        # exact accepted shot, even if another bot also landed a hit.
        $contact=@(Select-String -LiteralPath $Log -Pattern "REEL $($kind)Contact ")
        $total=@(Select-String -LiteralPath $Log -Pattern "REEL $($kind)End ")
        $finish=@(Select-String -LiteralPath $Log -Pattern 'REEL finish ')
        if(!$contact.Count -or $total.Count -ne 1 -or $finish.Count -ne 1 -or
           $total[0].Line -cnotmatch "REEL $($kind)End contacts=$($contact.Count)\s*$" -or
           $total[0].LineNumber -le $shots[-1].LineNumber -or $total[0].LineNumber -ge $end[0].LineNumber -or
           $end[0].LineNumber -ge $finish[0].LineNumber){
            throw "Missing or inconsistent $label contact evidence in $Log"
        }
        $previous=-1
        foreach($hit in $contact){
            if($hit.Line -cnotmatch "REEL $($kind)Contact f=(\d+) life=(\d+) subject=[1-9]\d* target=\S+ rangeMm=(\d+) base=$damage before=(\d+) after=(\d+)\s*$"){
                throw "Malformed $label contact at line $($hit.LineNumber) in $Log"
            }
            $frame=[int]$Matches[1]
            if($frame -le $previous -or !$accepted.ContainsKey($frame) -or $accepted[$frame][1] -ne $Matches[2] -or
               $hit.LineNumber -le $accepted[$frame][0] -or $hit.LineNumber -ge $total[0].LineNumber -or
               [int]$Matches[3] -gt $reachMm -or [int]$Matches[3] -le 0 -or [int]$Matches[5] -ge [int]$Matches[4]){
                throw "Invalid $label contact at line $($hit.LineNumber) in $Log"
            }
            $previous=$frame
        }
        Write-Verbose "$label watched contacts $($contact.Count)"
    }
    Write-Verbose "$label accepted shots $($shots.Count)"
}

function Invoke-ReelEncode([string]$OutputPath,[string[]]$Sources,[int]$Count){
    & $FFmpeg -n -nostdin -hide_banner -loglevel error -xerror @Sources -frames:v $Count -c:v h264_nvenc -preset p5 -cq 19 -b:v 0 -pix_fmt yuv420p $OutputPath
    if($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $OutputPath -PathType Leaf)){
        throw "Encode failed ($LASTEXITCODE) for $OutputPath. Retaining capture sources."
    }
    # Decode the completed stream. A successful process can still have stopped
    # at the first missing numbered input or ended a short stacked review.
    $progress=& $FFmpeg -nostdin -v error -xerror -progress pipe:1 -nostats -i $OutputPath -map 0:v:0 -fps_mode passthrough -f null -
    $code=$LASTEXITCODE
    $lastFrame=$progress | Where-Object {$_ -match '^frame='} | Select-Object -Last 1
    if($code -ne 0 -or $lastFrame -ne "frame=$Count" -or $progress -notcontains 'progress=end'){
        throw "Invalid encode $OutputPath ($code, $lastFrame, expected $Count). Retaining capture sources."
    }
}

function Measure-ReelObservations([string]$Log,[int]$WoundChanges,[int]$Deaths){
    # Older and current REEL logs count every wound serial transition, including
    # respawns. Health samples and watched deaths cannot establish shot credit.
    $events=@(Select-String -LiteralPath $Log -Pattern 'REEL hit ')
    if($WoundChanges -ne $events.Count -or
       $Deaths -ne @(Select-String -LiteralPath $Log -Pattern 'REEL death ').Count){
        throw "Inconsistent reaction totals in $Log"
    }
    $losses=@($events | Where-Object {$_.Line -match ' dmg=[1-9]\d* '})
    [pscustomobject]@{WoundChanges=$WoundChanges; HPDropSamples=$losses.Count; WatchedDeaths=$Deaths}
}

function Measure-ReelOptics([string]$Log,[string]$Playlist,[string]$Life,[int]$First,[int]$Last,[int]$Begin,[int]$Frames){
    # On a rail playlist the left trigger is committed as a heavy shot.
    # Measure the actual visible mechanism and material, including recovery.
    $mode=if($Playlist -eq 'ArenaDM'){'DM'}else{$Playlist.ToUpperInvariant()}
    $sleeve=[int]($Playlist -eq 'Instagib')
    $pattern="^mode=$mode life=$Life round=(\d+) arms=$sleeve actions=1 stroke=(-?\d+\.\d+),(-?\d+\.\d+),(-?\d+\.\d+) signal=(\d+\.\d+),(\d+\.\d+),(\d+\.\d+) backing=(\d+\.\d+)$"
    $rows=@(Select-String -LiteralPath $Log -Pattern 'REEL optic ')
    if($rows.Count -ne $Frames){throw "Missing live optical samples in $Log"}
    $shots=@(Select-String -LiteralPath $Log -Pattern 'REEL shot f=(\d+) ' |ForEach-Object {[int]$_.Matches[0].Groups[1].Value})
    $expected=@{DM=2.2;INSTAGIB=1.4;INSTAFREEZE=6.0}[$mode]
    $cyclePeak=0.
    $recovery=if($mode -eq 'DM'){65}else{43}
    $trigger=-1
    $previousTravel=0.
    $redRatio=if($sleeve){.03}else{.045}
    $greenRatio=if($sleeve){.85}else{.72}
    $stroke=0.;$low=1e6;$high=0.
    for($i=$Begin;$i -lt $Frames;++$i){
        if($rows[$i].Line -cnotmatch "REEL optic f=$i (.*)$" -or $Matches[1] -cnotmatch $pattern){
            throw "Incorrect $mode arm or action f=$i in $Log"
        }
        if($i -eq $Begin){$round=$Matches[1]}
        if($Matches[1] -ne $round){throw "Round changed f=$i in $Log"}
        $travel=[Math]::Sqrt([Math]::Pow([double]$Matches[2],2)+[Math]::Pow([double]$Matches[3],2)+[Math]::Pow([double]$Matches[4],2))
        $level=([double]$Matches[5]+[double]$Matches[6]+[double]$Matches[7])
        if($mode -ne 'DM'){
            $blue=[double]$Matches[7]
            $tint=[double]$Matches[8]
            if([Math]::Abs($travel-$previousTravel) -gt .20*$expected -or
               [Math]::Abs([double]$Matches[5]-$redRatio*$blue) -gt .002 -or
               [Math]::Abs([double]$Matches[6]-$greenRatio*$blue) -gt .002){
                throw "Discontinuous rail slide or wrong signal color f=$i in $Log"
            }
            $previousTravel=$travel
            if([Math]::Abs([double]$Matches[3]) -gt .001 -or [Math]::Abs([double]$Matches[4]) -gt .001 -or
               [double]$Matches[2] -gt .001){throw "Rail action left its slide at f=$i in $Log"}
            if($i -in $shots){
                if($blue -gt .20 -or $tint -gt .04 -or ($i -gt $First -and $cyclePeak -lt .9*$expected)){
                    throw "Rail discharge or prior stroke missing f=$i in $Log"
                }
                $cyclePeak=0.
                $trigger=$i
            }
            # 670 ms refill at 60 Hz. Cadence compensation can shift the
            # next recovery by one tick. Check every sample, including mid-stroke.
            $charge=if($trigger -lt 0){1.}else{[Math]::Min(1.,($i-$trigger)/40.2)}
            if([Math]::Abs($blue-(.18+2.72*$charge*$charge)) -gt .16 -or
               [Math]::Abs($tint-(.025+.975*$charge*$charge)) -gt .06 -or
               ($i-$trigger -eq 20 -and $trigger -ge 0 -and ($travel -lt .65*$expected -or $travel -gt .92*$expected))){
                throw "Rail charge and slide disagree at f=$i in $Log"
            }
            $cyclePeak=[Math]::Max($cyclePeak,-[double]$Matches[2])
            if(($i+1 -in $shots -or $i -eq $Frames-1) -and ($blue -lt 2.68 -or $tint -lt .91 -or $travel -gt .05)){
                throw "Rail not ready for next shot after f=$i in $Log"
            }
        }
        if($i -lt $First -or $i -gt $Last+$recovery){
            if($travel -gt .01){throw "Unsettled $mode action f=$i in $Log"}
            if($mode -ne 'DM' -and [double]$Matches[7] -lt 2.89){throw "Rail failed to recharge at f=$i in $Log"}
        }else{
            $stroke=[Math]::Max($stroke,$travel)
            $high=[Math]::Max($high,$level)
            $low=[Math]::Min($low,$level)
        }
    }
    if($mode -ne 'DM' -and $cyclePeak -lt .90*$expected){throw "Incomplete final rail stroke in $Log"}
    if($stroke -lt .90*$expected -or $stroke -gt 1.01*$expected -or $high-$low -lt .5){
        throw "Incomplete $mode cycle travel=$stroke signal=$low..$high in $Log"
    }
    " mode=$mode round=$round travelCm=$([Math]::Round($stroke,3)) signalRGBSum=$([Math]::Round($low,3))..$([Math]::Round($high,3)) recovered"
}

function Measure-OwnerRays([string[]]$Lines,[string[]]$Shots,[hashtable]$Tips,[long]$Clock,[bool]$Rail,[bool]$Duet=$false,[bool]$Minigun=$false){
    # The marker is emitted synchronously inside PresentPulse for the camera
    # owner. Pair only its immediate send and local receive, never a bot's.
    $events=@($Lines -cmatch 'REEL ownerRay |PULSE_(SEND|RECV|DROP) ')
    $marks=@($Lines -cmatch 'REEL (rail|glint) ')
    $draws=@($Lines -cmatch 'PULSE_DRAW span=0 .* origin=')
    $beams=@($Lines -cmatch 'BEAM_DRAW rail=1 ')
    $views=@($Lines -cmatch 'REEL surface f=')
    $n='-?\d+\.\d+'
    $v="$n,$n,$n"
    $kind=if($Rail){'glacier type=beam'}elseif($Duet){'duet type=trace'}elseif($Minigun){'minigun type=trace'}else{'pulse type=trace'}
    $alt=[int]$Rail
    $paired=$short=$seen=0
    $maxPx=0.
    for($i=0;$i -lt $events.Count;++$i){
        if($events[$i] -cnotmatch 'REEL ownerRay '){continue}
        if($seen -ge $Shots.Count -or $Shots[$seen] -cnotmatch 'REEL shot f=(\d+) '){throw 'Unexpected owner ray'}
        $f=[int]$Matches[1];$engine=$Clock+$f
        if($Duet -or $Minigun){
            if($Shots[$seen] -cnotmatch ' heavy=([01]) valid=1\s*$' -or
               !$Tips.ContainsKey($f) -or !$Tips.ContainsKey($f+1)){throw "Missing $kind trigger or lip f=$f"}
            $alt=[int]$Matches[1]
        }
        if($events[$i] -cnotmatch "REEL ownerRay f=$f engine=$engine\s*$" -or
           $events[$i+1] -cnotmatch "PULSE_SEND style=(\d+) alt=$alt distance=(\d+\.\d+) contact=([01]) dedicated=0 cloud=[01] xyz=($v,$v)\s*$"){
            throw "Missing accepted owner ray f=$f"
        }
        $style=$Matches[1];$sent=[double]$Matches[2];$path=$Matches[4];$contact=$Matches[3]
        if($Duet -and $style -ne '0'){throw "Wrong Duet pulse style f=$f"}
        if($Minigun -and ($style -ne '10' -or $sent -gt (5500.-1000.*$alt)+.1)){throw "Wrong Minigun pulse f=$f"}
        if($events[$i+2] -cnotmatch "PULSE_RECV action=$kind style=$style alt=$alt distance=(\d+\.\d+) contact=$contact reduced=0 xyz=$([regex]::Escape($path)) posed=1\s*$" -or
           [math]::Abs([double]$Matches[1]-$sent) -gt .101){
            throw "Wrong local owner ray f=$f"
        }
        ++$seen
        $xyz=[double[]]($path -split ',')
        $end=$xyz[3..5]
        # ArenaGearArt clips the initial glint against the event distance,
        # then rebases it on the first posed muzzle. Its length is variable
        # up to 9 cm. Never grant an exemption using a later recoil pose.
        $eventSq=$muzzleSq=0.
        for($a=0;$a -lt 3;++$a){
            $eventSq+=[math]::Pow($end[$a]-$xyz[$a],2)
            $muzzleSq+=[math]::Pow($end[$a]-$Tips[$f][$a],2)
        }
        if([math]::Abs([math]::Sqrt($eventSq)-$sent) -gt .07){throw "Inconsistent event distance f=$f"}
        $half=[math]::Min(4.5,.11*[math]::Max(0.,$sent-72.))
        $suppressed=!$Rail -and ($sent -le 72. -or [math]::Sqrt($muzzleSq) -le 72.+2.*$half)
        if(!$Rail -and !$suppressed){
            # A straight glint wholly within the eye's 130 cm fade radius
            # never renders. Prove both event ends AND the posed lip at f.
            $sample=@($views -cmatch "REEL surface f=$f ")
            if($sample.Count -eq 1 -and $sample[0] -cmatch " eye=X=($n) Y=($n) Z=($n) "){
                $suppressed=$true
                foreach($point in $xyz,$end,$Tips[$f]){
                    $r2=0.
                    for($a=0;$a -lt 3;++$a){$r2+=[math]::Pow($point[$a]-[double]$Matches[$a+1],2)}
                    if($r2 -gt 130.*130.){$suppressed=$false;break}
                }
            }
        }
        if($Minigun -and !$suppressed -and .018+$sent*.000014 -le .024){
            # At 60 Hz the 24 ms minimum lifetime gives one possible draw.
            # FArenaPulseCloud fades the moving center, not the distant hit.
            # Both possible first-draw poses must put its center inside 130 cm.
            $suppressed=$true
            foreach($tickFrame in $f,($f+1)){
                $sample=@($views -cmatch "REEL surface f=$tickFrame ")
                if($sample.Count -ne 1 -or $sample[0] -cnotmatch " eye=X=($n) Y=($n) Z=($n) "){throw "Missing Minigun eye f=$tickFrame"}
                $tip=$Tips[$tickFrame]
                $range=0.
                for($a=0;$a -lt 3;++$a){$range+=[math]::Pow($end[$a]-$tip[$a],2)}
                $range=[math]::Sqrt($range)
                if($range -le 72.+2.*$half){continue}
                $along=72.+$half+($range-72.-2.*$half)/(60.*.024)
                $r2=0.
                for($a=0;$a -lt 3;++$a){
                    $center=$tip[$a]+($end[$a]-$tip[$a])*$along/$range
                    $r2+=[math]::Pow($center-[double]$Matches[$a+1],2)
                }
                if($r2 -ge 130.*130.){$suppressed=$false;break}
            }
        }
        $found=0
        # The pool can tick just before the shooter. Its first draw must
        # follow within one tick and align with that frame's final pose.
        foreach($frame in $f,($f+1)){
            $tick=$Clock+$frame
            $tip=$Tips[$frame]
            if($suppressed){
                # A draw with our actual origin must not be discarded as a
                # short-range exemption, even if its path is malformed.
                foreach($draw in $draws){
                    if($draw -cnotmatch "\[\s*$($tick%1000)\]LogTemp: Display: PULSE_DRAW .* origin=($v) "){continue}
                    $origin=[double[]]($Matches[1] -split ',')
                    $r2=0.
                    for($a=0;$a -lt 3;++$a){$r2+=[math]::Pow($origin[$a]-$tip[$a],2)}
                    if($r2 -le .16){throw "Unexpected near owner glint f=$frame"}
                }
                continue
            }
            $range=0.
            for($a=0;$a -lt 3;++$a){$range+=[math]::Pow($end[$a]-$tip[$a],2)}
            $range=[math]::Sqrt($range)
            $candidate="REEL (?:rail|glint) f=$frame engine=$tick id=[1-9]\d* gapCm=(\d+\.\d+) gapPx=(\d+\.\d+) "
            foreach($mark in $marks){
                if($Rail){
                    # A persistent rail is sampled twice. Identify its end
                    # before judging the gap, so a bad first draw cannot be
                    # replaced by a better-aligned sample on the next tick.
                    if($mark -cnotmatch "REEL rail f=$frame .* end=($v)\s*$"){continue}
                    $point=[double[]]($Matches[1] -split ',')
                    $error=0.
                    for($a=0;$a -lt 3;++$a){$error+=[math]::Pow($end[$a]-$point[$a],2)}
                    if([math]::Sqrt($error) -gt .05){continue}
                    $matching=@($beams | Where-Object {
                        $_ -cmatch "\[\s*$($tick%1000)\]LogTemp: Display: BEAM_DRAW rail=1 length=(\d+\.\d+) valid=1\s*$" -and
                        [math]::Abs([double]$Matches[1]-$range) -le .45
                    })
                    if($matching.Count -ne 1){throw "Missing or ambiguous first rail draw f=$frame"}
                }else{
                    if($mark -cnotmatch "REEL glint f=$frame .* at=($v) axis=($v) length=($n)\s*$"){continue}
                    $at=[double[]]($Matches[1] -split ',')
                    $axis=[double[]]($Matches[2] -split ',')
                    $len=[double]$Matches[3]
                    $distance=$error=0.
                    for($a=0;$a -lt 3;++$a){
                        $distance+=($end[$a]-$at[$a])*$axis[$a]
                        $error+=[math]::Pow($tip[$a]+$range*$axis[$a]-$end[$a],2)
                    }
                    if($len -le 0 -or $len -gt 2.*$half+.012 -or $distance -lt 0 -or
                       $distance -gt $range-72 -or [math]::Sqrt($error) -gt .4){continue}
                    # PULSE_DRAW reports the glint center path with a half-length
                    # inset at each end. Its first visible span is shortened by fade.
                    $paths=0
                    foreach($draw in $draws){
                        if($draw -cnotmatch "\[\s*$($tick%1000)\]LogTemp: Display: PULSE_DRAW span=0 length=($n) path=(\d+\.\d+) valid=1 origin=($v) begin=($v) end=($v)\s*$" -or
                           [math]::Abs([double]$Matches[1]-$len) -gt .006 -or
                           [math]::Abs([double]$Matches[2]-($range-72.-2.*$half)) -gt .43){continue}
                        $origin=[double[]]($Matches[3] -split ',')
                        $begin=[double[]]($Matches[4] -split ',')
                        $finish=[double[]]($Matches[5] -split ',')
                        $error=0.
                        for($a=0;$a -lt 3;++$a){
                            $error+=[math]::Pow($origin[$a]-$tip[$a],2)
                            $error+=[math]::Pow($end[$a]-$finish[$a]-$half*$axis[$a],2)
                            $error+=[math]::Pow($begin[$a]-$origin[$a]-(72.+$half)*$axis[$a],2)
                        }
                        if([math]::Sqrt($error) -le .4){++$paths}
                    }
                    if($paths -ne 1){continue}
                }
                if($mark -cnotmatch $candidate -or [double]$Matches[1] -gt .4 -or [double]$Matches[2] -gt 4){
                    throw "Owner launch missed the posed muzzle at f=$frame"
                }
                $pixels=[double]$Matches[2]
                ++$found
                $maxPx=[math]::Max($maxPx,$pixels)
            }
            if($found){break}
        }
        if($suppressed -and !$found){++$short;continue}
        if($found -ne 1){throw "Expected exactly one rendered owner path f=$f. Found $found"}
        ++$paired
    }
    if($seen -ne $Shots.Count -or ($Rail -and $paired -ne 1) -or (!$Rail -and $paired -lt 3)){
        throw "Incomplete owner paths. Accepted=$($Shots.Count) emitted=$seen paired=$paired close=$short"
    }
    "ownerPaths=$paired closeNoGlint=$short maxPathPx=$maxPx"
}

function Get-RosterGripSizes([string]$Sample,[string]$ArchivePose,[switch]$Single){
    # LOD0 counts from the clean staged imports. Both sides must be from
    # the same actor. Unreal checks the actual assets and the live MID.
    # Right faces, vertices, left faces, vertices, right and left dorsal faces, Hand faces per side.
    $archive=@{
        CS_CT=@(20115,14573,20114,14592,0,0,0)
        CS_T=@(20533,14954,20498,14960,0,0,0)
        Q3F_Trooper=@(20163,14692,20168,14671,0,0,0)
        Q3_Ranger=@(20160,14627,20297,14697,0,0,0)
        Q3_Visor=@(20148,14642,20213,14663,0,0,0)
        UT_Commando=@(20481,14897,20501,14890,0,0,0)
        UT_Xan=@(20644,15065,20608,15056,0,0,0)
        Variant_Cryo=@(20334,14786,20257,14734,0,0,0)
    }
    $panels=@{
        CS_CT=@(18810,13482,18897,13572,487,575,0)
        CS_T=@(19349,14112,19482,14212,608,776,0)
        Q3F_Trooper=@(19783,14493,19530,14167,1412,1154,0)
        Q3_Ranger=@(19601,14443,19625,14345,1233,1120,0)
        Q3_Visor=@(20933,15877,20418,15030,2577,1997,0)
        UT_Commando=@(19689,14229,19987,14618,1000,1278,0)
        UT_Xan=@(20320,14804,20281,14715,1468,1465,0)
        Variant_Cryo=@(19612,14307,19783,14579,1070,1318,0)
    }
    $current=@{
        CS_CT=@(10510,7289,10597,8454,487,575,3552)
        CS_T=@(11049,7871,11182,8349,608,776,3552)
        Q3F_Trooper=@(11483,10030,11230,8482,1412,1154,3552)
        Q3_Ranger=@(11301,8869,11325,8347,1233,1120,3552)
        Q3_Visor=@(12633,10972,12118,10418,2577,1997,3552)
        UT_Commando=@(11389,8197,11687,8437,1000,1278,3552)
        UT_Xan=@(12020,8665,11981,9141,1468,1465,3552)
        Variant_Cryo=@(11312,8552,11483,9195,1070,1318,3552)
    }
    # PT117 keeps PT114's triangle counts but reconnects Hand UVs.
    # Only for offline replay, select the whole PT114 pair by the first
    # recorded pose. Require the chosen counts on every subsequent export.
    if($ArchivePose){
        $previous=@{
            CS_CT=@(7645,8698)
            CS_T=@(8005,8875)
            Q3F_Trooper=@(10606,8900)
            Q3_Ranger=@(9601,8845)
            Q3_Visor=@(11456,10891)
            UT_Commando=@(8383,8487)
            UT_Xan=@(8902,9598)
            Variant_Cryo=@(8814,9658)
        }
        $first=Get-Content -LiteralPath $ArchivePose -Raw -ErrorAction Stop | ConvertFrom-Json -ErrorAction Stop
        foreach($name in $previous.Keys){
            $n=$current[$name]
            $r,$l=$previous[$name]
            if($first.right.v.Count -eq $r -and ($Single -or $first.left.v.Count -eq $l)){
                $n[1]=$r
                $n[3]=$l
            }
        }
    }
    # Only offline measurements pass a sample. Select an archived pair
    # by exact recorded right-hand geometry, never by timestamp or log path.
    if($Sample -cmatch '(?:(?:OWNER|VORTEX)_GRIP f=\d+ frame=\d+ rotor=\d+ right=|FLUX_GRIP f=\d+ engine=\d+ hand=SK_\w+_R faces=)(\d+) '){
        foreach($older in $archive,$panels){
            foreach($name in $older.Keys){
                if([int]$Matches[1] -eq $older[$name][0]){$current[$name]=$older[$name]}
            }
        }
    }
    return $current
}
function Get-RecordedGrip([string]$Log,[switch]$Live,[string]$FirstExport){
    $sample=Select-String -LiteralPath $Log -Pattern '(OWNER|VORTEX)_GRIP f=' | Select-Object -First 1
    $sizes=if($Live){Get-RosterGripSizes}
        elseif($FirstExport){Get-RosterGripSizes $sample.Line (Join-Path (Split-Path -Parent $Log) $FirstExport)}
        else{Get-RosterGripSizes $sample.Line}
    $record=@(Select-String -LiteralPath $Log -Pattern 'GRIP_ROSTER ')
    if($record.Count -ne 1 -or $record[0].Line -cnotmatch 'GRIP_ROSTER right=SK_(\w+)_R left=SK_\1_L\s*$' -or $Matches[1] -cnotin $sizes.Keys){
        throw "Missing, mixed or unknown grip meshes in $Log"
    }
    $n=$sizes[$Matches[1]]
    if(!$sample -or $sample.Line -cnotmatch " right=$($n[0]) left=$($n[2]) "){throw "Wrong roster geometry in $Log"}
    @{right=@{faces=$n[0];vertices=$n[1];dorsal=$n[4];contact=$n[6]}
      left=@{faces=$n[2];vertices=$n[3];dorsal=$n[5];contact=$n[6]}}
}

function Measure-OwnerOptics([string]$Log,[string]$Playlist,[string]$Life,[int]$Frames){
    # No pre-roll for texture residency. The view may first attach on tick 0 or 1.
    $rail=$Playlist -eq 'InstaFreeze'
    $start=if($rail){58}else{60}
    $release=if($rail){60}else{200}
    $count=if($rail){1}else{24}
    $lines=Get-Content -LiteralPath $Log
    $shots=@($lines -cmatch 'REEL shot f=')
    $optics=@($lines -cmatch 'REEL optic f=')
    $poses=@($lines -cmatch 'REEL bore f=')
    $first=$Frames-$poses.Count
    if($shots.Count -ne $count -or $optics.Count -ne $Frames -or $first -notin 0,1){
        throw "Incomplete $Playlist owner take shots=$($shots.Count) first=$first in $Log"
    }
    $n='-?\d+\.\d+'
    $vec="$n,$n,$n"
    $bore="^engine=(\d+) life=$Life held=([01]) alt=0 shell=(\d+,\d+,\d+,\d+) slide=(\d+,\d+,\d+,\d+) frost=($n) recoil=($n) impulse=($n) tip=($vec) depth=($n) x=($n) y=($n) clear=($n) flash=($n) gapCm=($n) gapPx=($n)\s*$"
    $seated=-1
    $tips=@{}
    $next=0
    $previous=-100
    $minClear=[double]::PositiveInfinity
    $peakFrost=$peakKick=0.
    for($f=$first;$f -lt $Frames;++$f){
        if($poses[$f-$first] -cnotmatch "REEL bore f=$f (.*)$" -or $Matches[1] -cnotmatch $bore){
            throw "Malformed owner pose f=$f in $Log"
        }
        if($f -eq $first){$clock=[long]$Matches[1]-$f}
        if([long]$Matches[1] -ne $clock+$f -or [int]$Matches[2] -ne [int]($f -ge $start -and $f -lt $release)){
            throw "Interrupted owner input or clock f=$f in $Log"
        }
        $widths=[int[]](($Matches[3]+','+$Matches[4]) -split ',')
        foreach($w in $widths){
            if($w -le 0 -or $w -gt 4096 -or ($w -band ($w-1))){throw "Invalid atlas width $w at f=$f"}
        }
        $width=($widths|Measure-Object -Minimum).Minimum
        if($width -ge 2048 -and $seated -lt 0){$seated=$f}
        if($width -lt 2048 -and ($seated -ge 0 -or $f-$first -ge 12)){throw "Owner atlas $width at f=$f in $Log"}
        $frost=[double]$Matches[5]; $kick=[double]$Matches[6]; $impulse=[double]$Matches[7]
        $tips[$f]=[double[]]($Matches[8] -split ',')
        $clear=[double]$Matches[12]; $flash=[double]$Matches[13]
        if($f -ge 32){
            if([double]$Matches[9] -le 10 -or [math]::Abs([double]$Matches[10]) -gt 640 -or
               [math]::Abs([double]$Matches[11]) -gt 360 -or $clear -lt 8 -or
               [double]$Matches[14] -gt .4 -or [double]$Matches[15] -gt 4){
                throw "Muzzle, flash pivot or projected vertex clearance f=$f in $Log"
            }
            $minClear=[math]::Min($clear,$minClear)
        }
        $firing=$next -lt $count -and $shots[$next] -cmatch "REEL shot f=$f "
        if($firing){
            # Pulse fires every 100 ms. Permit one tick of quantization in total.
            if($f -lt $start+6*$next -or $f -gt $start+6*$next+1 -or $impulse -lt 1 -or $flash -lt 6){
                throw "Missing full owner flash, recoil or cadence at shot f=$f in $Log"
            }
            $previous=$f
            ++$next
        }
        $age=$f-$previous
        # A residual float at .035 can keep the rail's collapsed cone one more tick.
        $lit=if($rail){$age -lt 3}else{$age -lt 2}
        if(!($rail -and $age -eq 3) -and ($flash -gt .01) -ne $lit){throw "Incorrect flash duration at f=$f in $Log"}
        if($age -eq 2 -and $kick -le .005){throw "Missing recoil after shot f=$previous in $Log"}
        if($f -eq $Frames-1 -and [math]::Abs($kick) -gt .01){throw "Recoil did not settle in $Log"}
        $peakKick=[math]::Max($peakKick,$kick)
        if($rail){
            # Smooth step from 10% to 93% of the normal .67 s charge.
            # Compare the visible chassis scalar independently of the slit.
            $t=[math]::Max(0.,[math]::Min(1.,($age/40.2-.10)/.83))
            $expected=3.*(1.-$t*$t*(3.-2.*$t))
            if($frost -lt 0 -or [math]::Abs($expected-$frost) -gt .15 -or
               (($previous -lt 0 -or $age -ge 38) -and $frost -gt .001)){
                throw "Incorrect Glacier frost at f=$f in $Log"
            }
            if($age -le 5){$peakFrost=[math]::Max($peakFrost,$frost)}
        }elseif($f -ge 45){
            if($optics[$f] -cnotmatch "REEL optic f=$f .* stroke=($n),($n),($n) signal=($n),($n),($n) "){
                throw "Incomplete Pulse slide f=$f in $Log"
            }
            $slide=-[double]$Matches[1];$meter=[double]$Matches[4]
            if([math]::Abs([double]$Matches[2])+[math]::Abs([double]$Matches[3]) -gt .001 -or
               [math]::Abs([double]$Matches[5]-.27*$meter) -gt .001 -or
               [math]::Abs([double]$Matches[6]-.035*$meter) -gt .001 -or
               ($age -eq 0 -and ($slide -lt 1 -or $meter -lt 5.5)) -or
               ($age -eq 1 -and $slide -lt 1.98) -or ($age -ge 5 -and $slide -gt .01) -or
               ($age -ge 1 -and $slide -gt 2.21) -or $slide -lt -.001 -or
               ($age -ge 2 -and $slide -gt $priorSlide+.01) -or $meter -gt 6.01 -or
               ($age -ge 5 -and $meter -gt 4.5) -or ($age -ge 60 -and ($meter -lt 1.8 -or $meter -gt 2.5))){
                throw "Incorrect Pulse stroke, seat or amber meter at f=$f in $Log"
            }
            $priorSlide=$slide
        }
    }
    if($next -ne $count -or ($rail -and $peakFrost -le .5)){throw "Missing shot or Glacier frost pulse in $Log"}
    $ray=Measure-OwnerRays $lines $shots $tips $clock $rail
    $gripReport=''
    $grips=@($lines -cmatch 'OWNER_GRIP ')
    $summary=@($lines -cmatch 'OWNER_GRIP_STUDY ')
    if($OwnerGripStudy -or $grips.Count -or $summary.Count){
        if($grips.Count -ne $poses.Count -or $summary.Count -ne 1 -or
           $summary[0] -cnotmatch "OWNER_GRIP_STUDY samples=$($poses.Count) rightBlocked=0 leftBlocked=0 dumps=5\s*$" -or
           [array]::LastIndexOf($lines,$summary[0]) -le [array]::LastIndexOf($lines,$grips[-1])){
            throw "Missing, incomplete or blocked owner grip study in $Log"
        }
        $counts=Get-RecordedGrip $Log
        $faces=if($rail){860}else{700}
        $movingMin=$fixedMin=1.
        $fixedMax=0.
        for($i=0;$i -lt $grips.Count;++$i){
            $f=$first+$i
            $engine=$clock+$f
            if($grips[$i] -cnotmatch "OWNER_GRIP f=$f frame=$engine rotor=$faces right=$($counts.right.faces) left=$($counts.left.faces) rGapCm=($n) lGapCm=($n) rHits=0 lHits=0 rFixedCm=($n) lFixedCm=($n) rFixedHits=0 lFixedHits=0\s*$"){
                throw "Invalid or intersecting owner grip at f=$f in $Log"
            }
            # Measurements saturate at 1 cm. A distant slide is fine, but
            # both hands must also approach the stationary receiver.
            foreach($side in 1,2){
                $moving=[double]$Matches[$side]
                $fixed=[double]$Matches[$side+2]
                if($moving -lt .02 -or $moving -gt 1 -or $fixed -lt .02 -or $fixed -ge 1){
                    throw "Invalid moving gap or unseated owner grip at f=$f in $Log"
                }
                $movingMin=[math]::Min($movingMin,$moving)
                $fixedMin=[math]::Min($fixedMin,$fixed)
                $fixedMax=[math]::Max($fixedMax,$fixed)
            }
        }
        $gripReport=" gripSamples=$($grips.Count) fixedCm=$fixedMin..$fixedMax movingMinCm=$movingMin"
    }
    " ownerEquip=$first both2K=$seated vertexMarginPx=$minClear recoilDeg=$peakKick frost=$peakFrost $ray$gripReport"
}

function Measure-ReelVortex([string]$Log,[string]$Life,[int]$Frames){
    $counts=Get-RecordedGrip $Log
    # Cold switch at frame 1. Record the four actual resident widths on BOTH
    # mounts, including the warm-up frames before the ordinary lighting check.
    $records=@(Select-String -LiteralPath $Log -Pattern 'REEL vortex f=')
    $grips=@(Select-String -LiteralPath $Log -Pattern 'VORTEX_GRIP f=')
    $shots=@(foreach($line in (Select-String -LiteralPath $Log -Pattern 'REEL shot f=')){
        if($line.Line -cnotmatch "REEL shot f=(\d+) key=6 slot=5 display=5 life=$Life held=1 heavy=0 valid=1\s*$"){throw "Invalid Vortex shot in $Log"}
        [int]$Matches[1]
    })
    if($shots.Count -ne 3 -or $records.Count -notin @(($Frames-1),$Frames) -or $grips.Count -ne $records.Count){
        throw "Incomplete Vortex switch, shots or grip samples in $Log"
    }
    $exits=@(Select-String -LiteralPath $Log -Pattern 'EXIT mesh view=owner form=Vortex ')
    $barrels=@(Select-String -LiteralPath $Log -Pattern 'REEL barrel f=\d+ mesh=SM_Vortex158 ')
    if($exits.Count -ne $shots.Count -or $barrels.Count -ne $shots.Count){throw "Missing or extra Vortex owner exits in $Log"}
    $seen=@{}
    $start=$Frames-$records.Count
    $near2=$near4=-1
    $gap=$fixedGap=1.
    $summary=@(Select-String -LiteralPath $Log -Pattern 'VORTEX_GRIP_STUDY ')
    if($summary.Count -or $VortexGripStudy){
        if($summary.Count -ne 1 -or $summary[0].Line -cnotmatch "VORTEX_GRIP_STUDY samples=$($grips.Count) rightBlocked=0 leftBlocked=0 dumps=5\s*$"){
            throw "Incomplete Vortex grip study in $Log"
        }
    }
    $lastFrame=-1
    $angle=0.
    $index=0
    for($i=0;$i -lt $records.Count;$i++){
        $f=$i+$start
        if($records[$i].Line -cnotmatch "^.*REEL vortex f=$f life=$Life body=(\d+,\d+,\d+,\d+) drum=(\d+,\d+,\d+,\d+) angle=(-?\d+\.\d+)\s*$"){
            throw "Invalid Vortex mounts at frame $f in $Log"
        }
        $widths=[int[]](($Matches[1]+','+$Matches[2]) -split ',')
        $now=[double]$Matches[3]
        if($now -lt -179.99){$now+=360.}
        foreach($size in $widths){
            if($size -lt 1 -or $size -gt 4096 -or ($size -band ($size-1))){throw "Invalid Vortex resident width $size at f=$f"}
        }
        $width=($widths|Measure-Object -Minimum).Minimum
        if($width -ge 2048 -and $near2 -lt 0){$near2=$f}
        if($width -ge 4096 -and $near4 -lt 0){$near4=$f}
        if(($near2 -ge 0 -and $width -lt 2048) -or ($near4 -ge 0 -and $width -lt 4096)){
            throw "Vortex texture residency regressed at frame $f in $Log"
        }
        # The live .53 s index must traverse one pocket without reversing,
        # teleporting at the shot or turning before the next trigger.
        if($index -lt $shots.Count -and $f -eq $shots[$index]){++$index}
        $target=60.*$index
        $rest=($index -eq 0 -or $f -ge $shots[$index-1]+33)
        if($now -lt $angle-.01 -or $now -gt $angle+3.1 -or $now -gt $target+.01 -or
           ($rest -and [math]::Abs($target-$now) -gt .01)){
            throw "Vortex angle $now after $angle at frame $f for pocket $index in $Log"
        }
        $angle=$now
        if($grips[$i].Line -cnotmatch "VORTEX_GRIP f=$f frame=(\d+) rotor=(37704) right=($($counts.right.faces)) left=($($counts.left.faces)) rGapCm=(\d+\.\d+) lGapCm=(\d+\.\d+) rHits=0 lHits=0 rFixedCm=(\d+\.\d+) lFixedCm=(\d+\.\d+) rFixedHits=0 lFixedHits=0\s*$" -or
           [long]$Matches[1] -le $lastFrame){throw "Vortex grip contact or stale sample f=$f in $Log"}
        $lastFrame=[long]$Matches[1]
        if([double]$Matches[7] -le 0 -or [double]$Matches[7] -ge 1 -or
           [double]$Matches[8] -le 0 -or [double]$Matches[8] -ge 1){throw "Vortex fixed housing separation f=$f in $Log"}
        if([double]$Matches[5] -le 0 -or [double]$Matches[5] -gt 1 -or
           [double]$Matches[6] -le 0 -or [double]$Matches[6] -gt 1){throw "Vortex grip gap out of range f=$f in $Log"}
        $gap=[math]::Min($gap,[math]::Min([double]$Matches[5],[double]$Matches[6]))
        $fixedGap=[math]::Min($fixedGap,[math]::Min([double]$Matches[7],[double]$Matches[8]))
        # Each accepted rocket first appears at the barrel on the next engine tick.
        if($index -gt 0 -and $f -eq $shots[$index-1]){
            if($exits[$index-1].Line -cnotmatch 'EXIT mesh view=owner form=Vortex alt=0 id=([1-9]\d*) engine=(\d+) visible=1 scale=(\d+\.\d+) depth=(\d+\.\d+) gap=(\d+\.\d+)\s*$' -or
               $seen.ContainsKey($Matches[1]) -or [long]$Matches[2] -ne $lastFrame+1 -or
               [double]$Matches[4] -le 10 -or [double]$Matches[3] -gt .10001 -or
               [double]$Matches[3]+.00001 -lt [math]::Min(.1,.0012*[double]$Matches[4]) -or
               [double]$Matches[5] -gt .01){
                throw "Vortex owner rocket missed the muzzle at shot f=$f in $Log"
            }
            $rocket=$Matches[1]
            $tick=$Matches[2]
            $lipScale=[double]$Matches[3]
            $seen[$rocket]=$true
            # Match the actual socket after the final view and recoil update.
            # Apply the same 12.4 cm span and projection bounds as ConfirmBarrelLaunch.
            if($barrels[$index-1].Line -cnotmatch "REEL barrel f=$($f+1) mesh=SM_Vortex158 id=$rocket gapCm=(\d+\.\d+) gapPx=(\d+\.\d+) depth=(\d+\.\d+) focal=(\d+\.\d+) scale=(\d+\.\d+) engine=$tick socket=1\s*$" -or
               [double]$Matches[1] -gt .4 -or [double]$Matches[2] -gt 4 -or [double]$Matches[3] -le 10 -or
               [math]::Abs([double]$Matches[5]-$lipScale) -gt .00001 -or
               12.4*[double]$Matches[4]*[double]$Matches[5]/[double]$Matches[3] -lt 6){
                throw "Vortex final socket or visible size mismatch at shot f=$f in $Log"
            }
        }
    }
    if($near2 -lt 0 -or $near2-$start -gt 12 -or $near4 -lt 0 -or $near4-$start -gt 32){
        throw "Vortex cold texture delay, equipped f=$start 2K f=$near2 4K f=$near4 in $Log"
    }
    " Vortex equipped=$start both2K=$near2 both4K=$near4 angle=$angle exits=$($seen.Count) grips=$($grips.Count) minRotorGapCm=$gap minFixedGapCm=$fixedGap"
}

function Measure-DuetSurface([string]$Log,[string]$Life,[bool]$Pair){
    # Assert-FocusedReel already checks the walk, collection, alternation and
    # slide recovery before the next input. Join the final camera evidence
    # to the acceptance tick itself, including the independently fired side.
    $rows=@(Select-String -LiteralPath $Log -Pattern 'REEL (shot |duetView |surface )')
    $tips=@{}
    $minClear=1.e6
    $n='-?\d+\.\d+'
    $maps='2048,2048,2048,2048'
    $pose="^engine=(\d+) life=$Life round=(\d+) side=([01]) grip=SK_(\w+)_([RL]) shell=$maps slide=$maps stroke=($n) signal=($n) depth=($n) x=($n) y=($n) flash=($n) gapCm=($n) gapPx=($n) lmb=([01]) rmb=([01]) tip=($n,$n,$n) clear=($n)\s*$"
    $shots=$i=$pairedViews=0
    $last=@(-100,-100)
    $peak=@(0.,0.)
    $lo=@(1.e6,1.e6)
    $hi=@(0.,0.)
    $maxGap=0.
    $minFlash=1.e6
    for($f=0;$f -lt 300;++$f){
        $fired=-1
        if($i -lt $rows.Count -and $rows[$i].Line -cmatch "REEL shot f=$f "){
            if(!$Pair -and $f -ne $(if(!$shots){60}else{106+17*($shots-1)})){throw "Unexpected solo Duet shot at $f"}
            $fired=if($Pair){$shots%2}else{0}
            $last[$fired]=$f
            ++$shots
            ++$i
        }
        $lmb=if($Pair){$f -ge 114 -and $f -lt 158 -and ($f-114)%14 -lt 2}
            else{($f -ge 60 -and $f -lt 96) -or ($f -ge 106 -and $f -lt 261 -and ($f-106)%17 -lt 2)}
        $rmb=$Pair -and $f -ge 180 -and $f -lt 269
        $count=0
        while($i -lt $rows.Count -and $rows[$i].Line -cmatch "REEL duetView f=$f (.*)$"){
            if($f -lt 30 -or $Matches[1] -cnotmatch $pose){throw "Malformed Duet assembly or missing 2K maps at $f in $Log"}
            $side=[int]$Matches[3]
            if($f -eq 30 -and !$count){$clock=[long]$Matches[1]-30; $round=$Matches[2]; $actor=$Matches[4]}
            if($side -ne $count -or [long]$Matches[1] -ne $clock+$f -or $Matches[2] -ne $round -or
               $Matches[4] -cne $actor -or $Matches[5] -cne @('R','L')[$side] -or
               [int]$Matches[14] -ne [int]$lmb -or [int]$Matches[15] -ne [int]$rmb){
                throw "Wrong Duet hand, time or input at $f in $Log"
            }
            $stroke=[double]$Matches[6]; $light=[double]$Matches[7]
            $depth=[double]$Matches[8]; $x=[double]$Matches[9]; $y=[double]$Matches[10]
            $flash=[double]$Matches[11]; $cm=[double]$Matches[12]; $gap=[double]$Matches[13]
            $age=$f-$last[$side]
            # Samples one tick apart can show both slides moving. Only the
            # hand that just fired can supply this event's world-space lip.
            if($age -le 1){$tips.Add($f,[double[]]($Matches[16] -split ','))}
            $clear=[double]$Matches[17]
            $minClear=[math]::Min($clear,$minClear)
            # The solo dots recover from .06 to 2.1 over 240 ms (14.4 ticks).
            # The two slides pulse separately from 2.1 to 6.0. Duet's RGB sum
            # is 1.92417 before applying either level.
            if($clear -lt 8 -or $depth -le 10 -or [math]::Abs($x) -ge 640 -or [math]::Abs($y) -ge 360 -or
               (($x -lt 0) -ne [bool]$side) -or $cm -lt 0 -or $cm -ge .01 -or $gap -lt 0 -or $gap -ge .5 -or
               ($age -eq 0 -and ($flash -lt 6 -or $stroke -lt .5)) -or ($age -gt 1 -and $flash -ne 0) -or
               $stroke -lt 0 -or $stroke -gt 3.001 -or ($age -eq 2 -and $stroke -lt 2.9) -or
               ($age -gt 12 -and $stroke -gt .001) -or
               ($Pair -and ($light -lt 4 -or $light -gt 11.6 -or ($age -eq 0 -and $light -lt 11.4) -or
                 ($age -ge 5 -and $light -gt 5.6) -or ($age -gt 12 -and $light -gt 4.1))) -or
               (!$Pair -and [math]::Abs($light-(.06+2.04*[math]::Min(1.,$age/14.4))*1.92417) -gt .03)){
                throw "Wrong Duet cue or bore at $f side=$side in $Log"
            }
            if($age -eq 0){$minFlash=[math]::Min($minFlash,$flash)}
            $maxGap=[math]::Max($maxGap,$gap)
            $peak[$side]=[math]::Max($peak[$side],$stroke)
            $lo[$side]=[math]::Min($lo[$side],$light)
            $hi[$side]=[math]::Max($hi[$side],$light)
            ++$count
            ++$i
        }
        if($i -ge $rows.Count -or $rows[$i].Line -cnotmatch "REEL surface f=$f "){throw "Missing Duet sample at $f"}
        if($f -ge 30){
            if($count -notin 1,2 -or ($count -eq 2 -and (!$Pair -or $f -le 50)) -or
               ($count -eq 1 -and ($pairedViews -or ($Pair -and $f -ge 96))) -or
               $rows[$i].Line -cnotmatch " maps=$(4*$count) complete=1 hands=$count "){
                throw "Missing or extra Duet assembly at $f"
            }
            if($count -eq 2){++$pairedViews}
        }
        ++$i
    }
    if($i -ne $rows.Count -or $shots -ne $(if($Pair){26}else{11})){throw "Incomplete Duet shots or observations in $Log"}
    for($s=0;$s -le [int]$Pair;++$s){
        if($peak[$s] -lt 2.9 -or $hi[$s]-$lo[$s] -lt .1){throw "No full slide stroke or signal change for side=$s"}
    }
    $lines=Get-Content -LiteralPath $Log
    $ray=Measure-OwnerRays $lines @($lines -cmatch 'REEL shot ') $tips $clock $false $true
    " actor=$actor pairedFrames=$pairedViews shots=$shots minFlashPx=$minFlash maxPivotGapPx=$maxGap minClearPx=$minClear $ray"
}

function Measure-ChorusPaths([string[]]$Lines,[hashtable]$Casts,[hashtable]$Tips,[long]$Clock,[bool]$Link,[int]$Life){
    $n='-?\d+\.\d+'
    $v="$n,$n,$n"
    $events=@($Lines -cmatch 'REEL (ownerRay|beam) |PULSE_(SEND|RECV|DROP) |EXIT mesh view=owner ')
    # Impacts carry no projectile ID. Check causal availability without
    # assuming which of several in-flight bolts struck first.
    $launched=[Collections.Generic.Queue[int]]::new()
    $lastImpact=-1
    $ends=@{}
    $impacts=@{}
    $contacts=0
    $total=0
    $alt=[int]$Link
    $type=if($Link){'arc'}else{'field'}
    for($i=0;$i -lt $events.Count;++$i){
        if($events[$i] -cmatch 'EXIT mesh view=owner form=Chorus alt=0 id=\d+ engine=(\d+) '){
            $at=[int]([long]$Matches[1]-$Clock)
            if(!$Casts.ContainsKey($at-1)){throw "Orphan Chorus launch f=$at"}
            $launched.Enqueue($at)
            continue
        }
        if($events[$i] -cnotmatch 'REEL ownerRay '){continue}
        if($events[$i] -cnotmatch 'REEL ownerRay f=(\d+) engine=(\d+)\s*$'){throw 'Invalid Chorus owner marker'}
        $f=[int]$Matches[1]
        if([long]$Matches[2] -ne $Clock+$f -or $i+2 -ge $events.Count -or
           $events[$i+1] -cnotmatch "PULSE_SEND style=3 alt=$alt distance=($n) contact=([01]) dedicated=0 cloud=[01] xyz=($v,$v)\s*$"){throw "Unexpected Chorus effect f=$f"}
        $distance=$Matches[1]; $hit=$Matches[2]; $path=$Matches[3]
        if($events[$i+2] -cnotmatch "PULSE_RECV action=chorus type=$type style=3 alt=$alt distance=$([regex]::Escape($distance)) contact=$hit reduced=0 xyz=$([regex]::Escape($path)) posed=1\s*$"){
            throw "Mismatched Chorus effect f=$f"
        }
        $ray=[double[]]($path -split ',')
        $sq=0.
        for($j=0;$j -lt 3;++$j){$sq+=[math]::Pow($ray[$j+3]-$ray[$j],2)}
        if([math]::Abs([math]::Sqrt($sq)-[double]$distance) -gt .07){throw "Wrong Chorus effect length f=$f"}
        ++$total
        $contacts+=[int]$hit
        if($Link){
            if(!$Casts.ContainsKey($f) -or [double]$distance -gt 1150.1 -or [double]$distance -lt 1. -or
               $i+3 -ge $events.Count -or $events[$i+3] -cnotmatch "REEL beam f=$f life=$Life segments=8 lengthMm=(\d+)\s*$" -or
               [math]::Abs([int]$Matches[1]-10.*[double]$distance) -gt 1.01){throw "Unpaired Chorus link f=$f"}
            $ends.Add($f,$ray[3..5])
        }else{
            if($f -lt $lastImpact -or !$Tips.ContainsKey($f) -or !$launched.Count -or $launched.Dequeue() -gt $f){
                throw "No outstanding Chorus launch for impact f=$f"
            }
            $lastImpact=$f
            # A contact without an ID can explain a missing departure only
            # once every launched bolt has resolved. Older hits can overlap.
            if($hit -eq '1' -and !$launched.Count){$impacts[$f]=$true}
        }
    }
    # Contact signals include map geometry. They are not damage credits.
    $exits=@($Lines -cmatch 'EXIT mesh view=owner ')
    $barrels=@($Lines -cmatch 'REEL barrel ')
    $travel=@($Lines -cmatch 'REEL chorusBolt ')
    $links=@($Lines -cmatch 'REEL chorusLink ')
    $maxGap=0.
    if($Link){
        if($ends.Count -ne $Casts.Count -or $exits.Count -or $barrels.Count -or $travel.Count -or
           @($Lines -cmatch 'REEL beam ').Count -ne $Casts.Count){throw 'Missing link or stray Chorus bolt'}
        # Reconstruct the eight core spans in spatial, not pool order.
        $byFrame=@{}
        foreach($row in $links){
            if($row -cnotmatch "REEL chorusLink f=(\d+) engine=(\d+) id=(\d+) gapCm=($n) gapPx=($n) from=($v) to=($v)\s*$"){throw 'Malformed Chorus span'}
            $f=[int]$Matches[1]
            if(!$Casts.ContainsKey($f) -or [long]$Matches[2] -ne $Clock+$f){throw "Stale Chorus span f=$f"}
            if(!$byFrame.ContainsKey($f)){$byFrame[$f]=@{}}
            $byFrame[$f].Add($Matches[3],@{cm=[double]$Matches[4];px=[double]$Matches[5];a=[double[]]($Matches[6] -split ',');b=[double[]]($Matches[7] -split ',')})
        }
        foreach($f in $Casts.Keys){
            $cursor=$Tips[$f]
            $pool=$byFrame[$f]
            for($seg=0;$seg -lt 8;++$seg){
                $id=$null
                foreach($key in $pool.Keys){
                    $span=$pool[$key]
                    $sq=0.
                    for($j=0;$j -lt 3;++$j){$sq+=[math]::Pow($span.a[$j]-$cursor[$j],2)}
                    if($sq -lt .0004){$id=$key;break}
                }
                if(!$id -or (!$seg -and ($span.cm -gt .4 -or $span.px -gt 4))){throw "Broken Chorus link f=$f segment=$seg"}
                if(!$seg){$maxGap=[math]::Max($maxGap,$span.px)}
                $cursor=$span.b
                $pool.Remove($id)
                for($j=0;$j -lt 3;++$j){
                    $direct=$Tips[$f][$j]+($ends[$f][$j]-$Tips[$f][$j])*($seg+1)/8.
                    # Authored 9.5 cm transverse jitter on two axes, zero at impact.
                    if([math]::Abs($cursor[$j]-$direct) -gt .02+13.44*[math]::Sin([math]::PI*($seg+1)/8.)){
                        throw "Off-path Chorus link f=$f segment=$seg"
                    }
                }
            }
            if($pool.Count){throw "Disconnected Chorus span f=$f"}
        }
        return "linkSegments=$($Casts.Count*8) contacts=$contacts maxLinkGapPx=$maxGap"
    }
    if($links.Count -or $launched.Count -or ($Lines -cmatch 'REEL beam ') -or $exits.Count -ne $Casts.Count -or $barrels.Count -ne $Casts.Count -or
       $total -ne $Casts.Count -or !$contacts){throw 'Incomplete Chorus launch or impact evidence'}
    $tracked=@{}
    foreach($row in $travel){
        if($row -cnotmatch "REEL chorusBolt f=(\d+) engine=(\d+) id=(\d+) age=([1-3]) travel=($n) forward=($n)\s*$"){throw 'Invalid Chorus flight'}
        $f=[int]$Matches[1]; $age=[int]$Matches[4]
        $at=$f-$age
        if([long]$Matches[2] -ne $Clock+$f -or !$Casts.ContainsKey($at-1) -or
           [double]$Matches[5] -gt 60*$age -or [double]$Matches[6] -lt 20*$age -or
           [double]$Matches[6] -gt [double]$Matches[5]+.001){throw "Bad Chorus flight f=$f"}
        $tracked.Add("$at/$age",@{id=$Matches[3];travel=[double]$Matches[5]})
    }
    $minimum=1.e6
    $full=0
    foreach($shot in $Casts.Keys){
        $f=$shot+1; $i=$Casts[$shot]
        if($exits[$i] -cnotmatch "EXIT mesh view=owner form=Chorus alt=0 id=(\d+) engine=$($Clock+$f) visible=1 scale=($n) depth=($n) gap=($n)\s*$" -or
           [double]$Matches[2] -le .001 -or [double]$Matches[3] -le 10 -or [double]$Matches[4] -gt .4){throw "Missing Chorus launch f=$f"}
        $id=$Matches[1]
        if($barrels[$i] -cnotmatch "REEL barrel f=$f mesh=SM_Chorus158 id=$id gapCm=($n) gapPx=($n) depth=($n) focal=($n) scale=($n) engine=$($Clock+$f) socket=1\s*$" -or
           [double]$Matches[1] -gt .4 -or [double]$Matches[2] -gt 4 -or [double]$Matches[3] -le 10){throw "Detached Chorus bolt f=$f"}
        $minimum=[math]::Min($minimum,22.*[double]$Matches[4]*[double]$Matches[5]/[double]$Matches[3])
        $maxGap=[math]::Max($maxGap,[double]$Matches[2])
        $last=0.
        for($age=1;$age -le 3;++$age){
            $point=$tracked["$f/$age"]
            if(!$point -and $impacts.ContainsKey($f+$age)){
                for($later=$age+1;$later -le 3;++$later){
                    if($tracked.ContainsKey("$f/$later")){throw "Chorus flight resumed after impact f=$f age=$later"}
                }
                break
            }
            if(!$point -or $point.id -ne $id -or $point.travel -le $last){throw "Missing Chorus departure f=$f age=$age"}
            $last=$point.travel
            if($age -eq 3){++$full}
        }
    }
    if($minimum -lt 6 -or !$full){throw 'No sustained visible Chorus bolt flight'}
    "exits=$($exits.Count) threeTickFlights=$full contacts=$contacts minBoltEstimatePx=$minimum maxExitGapPx=$maxGap"
}

function Measure-MinigunSurface([string]$Log,[int]$Life,[bool]$Overdrive){
    $lines=Get-Content -LiteralPath $Log
    $poses=@($lines -cmatch 'REEL rotaryView ')
    $shots=@($lines -cmatch 'REEL shot ')
    $grips=@($lines -cmatch 'OWNER_GRIP ')
    $summary=@($lines -cmatch 'MINIGUN_GRIP_STUDY ')
    $counts=Get-RecordedGrip $Log
    $start=if($Overdrive){45}else{60}
    $end=if($Overdrive){189}else{200}
    $period=if($Overdrive){.055}else{.085}
    $expected=[int][math]::Ceiling(($end-$start)/(60.*$period))
    if($poses.Count -ne 270 -or $grips.Count -ne 270 -or $shots.Count -ne $expected -or
       $summary.Count -ne 1 -or $summary[0] -cnotmatch 'MINIGUN_GRIP_STUDY samples=270 blocked=0 dumps=5\s*$' -or
       ($lines -cmatch 'REEL refill |EXIT mesh view=owner |REEL barrel ')){throw 'Incomplete Minigun poses, shots or grips'}
    $casts=@{}
    for($i=0;$i -lt $shots.Count;++$i){
        if($shots[$i] -cnotmatch "REEL shot f=(\d+) key=11 slot=10 display=10 life=$Life held=1 heavy=$([int]$Overdrive) valid=1\s*$"){throw 'Invalid Minigun shot'}
        $f=[int]$Matches[1]
        if((!$i -and $f -ne $start) -or $f -ge $end -or [math]::Abs($f-$start-60.*$period*$i) -gt 1.01){throw "Wrong Minigun cadence f=$f"}
        $casts.Add($f,$i)
    }
    # Integrate a 2850 deg/s² startup, powered rotation until two periods
    # plus 50 ms after the final shot, and a 1600 deg/s² coast down.
    $speed=25./$period
    $ramp=$speed/2850.
    $until=($f-$start)/60.+2.*$period+.05
    $tips=@{}
    $n='-?\d+\.\d+'
    $v="$n,$n,$n"
    $maps='2048,2048,2048,2048'
    $pose="REEL rotaryView f=(\d+) engine=(\d+) life=$Life round=(\d+) lmb=([01]) rmb=([01]) ammo=(\d+) cooldown=($n) shell=$maps rotor=$maps angle=($n) band=($v) tip=($v) depth=($n) x=($n) y=($n) clear=($n) flash=($n) gapCm=($n) gapPx=($n) rimsCm=($n) rimsPx=($n)\s*$"
    $maxRight=$maxLeft=0.
    $minFlash=$minClear=1.e6
    $maxFlash=$maxRim=$worst=0.
    $fired=0
    for($f=30;$f -lt 300;++$f){
        if($poses[$f-30] -cnotmatch $pose){throw "Missing Minigun body, drum maps or signals f=$f"}
        if($f -eq 30){$clock=[long]$Matches[2]-30; $round=$Matches[3]}
        $held=$f -ge $start -and $f -lt $end
        if($casts.ContainsKey($f)){
            ++$fired
            $last=$f
            $minFlash=[math]::Min($minFlash,[double]$Matches[15])
        }
        $tips[$f]=[double[]]($Matches[10] -split ',')
        $minClear=[math]::Min($minClear,[double]$Matches[14])
        $maxFlash=[math]::Max($maxFlash,[double]$Matches[17])
        $maxRim=[math]::Max($maxRim,[double]$Matches[19])
        if([int]$Matches[1] -ne $f -or [long]$Matches[2] -ne $clock+$f -or $round -ne $Matches[3] -or
           [int]$Matches[4] -ne [int]($held -and !$Overdrive) -or [int]$Matches[5] -ne [int]($held -and $Overdrive) -or
           [int]$Matches[6] -ne 60-$fired -or [double]$Matches[11] -le 10 -or
           [math]::Abs([double]$Matches[12]) -ge 640 -or [double]$Matches[13] -lt 20 -or [double]$Matches[13] -ge 360 -or
           [double]$Matches[16] -lt 0 -or [double]$Matches[17] -lt 0 -or [double]$Matches[18] -lt 0 -or [double]$Matches[19] -lt 0 -or
           $minClear -lt 20 -or $minFlash -lt 1 -or [double]$Matches[16] -gt .01 -or $maxFlash -gt .5 -or
           [double]$Matches[18] -gt .02 -or $maxRim -gt .5 -or
           ((!$fired -or $f-$last -gt 1) -and [double]$Matches[15] -ne 0)){throw "Invalid Minigun pose, muzzle, flash or trigger f=$f"}
        $t=[math]::Max(0.,($f-$start+1)/60.)
        $rise=[math]::Min($t,$ramp)
        $coast=[math]::Min([math]::Max($t-$until,0.),$speed/1600.)
        $turn=1425.*$rise*$rise+$speed*([math]::Min($t,$until)-$rise+$coast)-800.*$coast*$coast
        $worst=[math]::Max($worst,[math]::Abs([math]::IEEERemainder($turn-[double]$Matches[8],360.)))
        if($worst -gt .1){throw "Wrong Minigun phase f=$f expected=$turn actual=$($Matches[8])"}
        $drive=(2850.*$rise-1600.*$coast)/520.
        $remaining=[double]$Matches[7]
        if($fired -and [math]::Abs($remaining-($period*$fired-($f-$start)/60.)) -gt .0001){throw "Wrong Minigun cooldown f=$f"}
        $band=[double[]]($Matches[9] -split ',')
        $level=.16+3.4*[math]::Max($drive,[math]::Max(0.,$remaining/$period))
        if([math]::Abs($band[0]-$level) -gt .001 -or [math]::Abs($band[1]-.33245*$level) -gt .001 -or
           [math]::Abs($band[2]-.03689*$level) -gt .001){throw "Wrong Minigun band f=$f"}
        if($grips[$f-30] -cnotmatch "OWNER_GRIP f=$f frame=$($clock+$f) rotor=17140 right=$($counts.right.faces) left=$($counts.left.faces) rGapCm=($n) lGapCm=($n) rHits=0 lHits=0 rFixedCm=($n) lFixedCm=($n) rFixedHits=0 lFixedHits=0\s*$" -or
           [double]$Matches[1] -le 0 -or [double]$Matches[2] -le 0 -or [double]$Matches[3] -le 0 -or [double]$Matches[4] -le 0){throw "Obstructed Minigun hands f=$f"}
        # Both hands sit on the fixed housing, clear of the moving barrel group.
        $maxRight=[math]::Max($maxRight,[double]$Matches[3])
        $maxLeft=[math]::Max($maxLeft,[double]$Matches[4])
        if($maxRight -ge .5 -or $maxLeft -ge .5){throw "Unseated Minigun hands f=$f"}
    }
    $path=Join-Path (Split-Path -Parent $Log) 'OwnerGrip-035.json'
    $study=Get-Content -LiteralPath $path -Raw -ErrorAction Stop | ConvertFrom-Json -ErrorAction Stop
    if($study.frame -ne 35 -or $study.engine -ne $clock+35 -or $study.mesh -cne 'SM_Minigun158' -or
       $study.body.f.Count -ne 27264 -or $study.rotor.f.Count -ne 17140 -or
       $study.right.f.Count -ne $counts.right.faces -or $study.left.f.Count -ne $counts.left.faces){
        throw "Incorrect Minigun grip assembly in $path"
    }
    $paths=Measure-OwnerRays $lines $shots $tips $clock $false $false $true
    " shots=$fired speedDegSec=$speed maxAngleError=$worst gripSamples=270 dumps=5 bodyFaces=27264 rotorFaces=17140 maxRightCm=$maxRight maxLeftCm=$maxLeft minClearPx=$minClear minFlashPx=$minFlash maxFlashGapPx=$maxFlash maxRimGapPx=$maxRim $paths"
}

function Measure-ChorusSurface([string]$Log,[int]$Life,[bool]$Link){
    $lines=Get-Content -LiteralPath $Log
    $poses=@($lines -cmatch 'REEL chorusView ')
    $shots=@($lines -cmatch 'REEL shot ')
    $grips=@($lines -cmatch 'OWNER_GRIP ')
    $summary=@($lines -cmatch 'CHORUS_GRIP_STUDY ')
    $counts=Get-RecordedGrip $Log
    $start=if($Link){45}else{60}
    $end=if($Link){189}else{200}
    $interval=if($Link){3.9}else{6.6}
    $expected=[int][math]::Ceiling(($end-$start)/$interval)
    if($poses.Count -ne 270 -or $grips.Count -ne 270 -or $shots.Count -ne $expected -or
       $summary.Count -ne 1 -or $summary[0] -cnotmatch 'CHORUS_GRIP_STUDY samples=270 blocked=0 dumps=5\s*$' -or
       ($lines -cmatch 'REEL refill |REEL barrel unavailable')){throw 'Incomplete Chorus poses, shots or grips'}
    $casts=@{}
    $n='-?\d+\.\d+'
    $v="$n,$n,$n"
    $maps='2048,2048,2048,2048'
    for($i=0;$i -lt $shots.Count;++$i){
        if($shots[$i] -cnotmatch "REEL shot f=(\d+) key=4 slot=3 display=3 life=$Life held=1 heavy=$([int]$Link) valid=1\s*$"){throw 'Invalid Chorus shot'}
        $f=[int]$Matches[1]
        if((!$i -and $f -ne $start) -or $f -ge $end -or [math]::Abs($f-$start-$interval*$i) -gt 1.01){throw "Chorus cadence f=$f"}
        $casts.Add($f,$i)
    }
    $pose="REEL chorusView f=(\d+) engine=(\d+) life=$Life round=(\d+) lmb=([01]) rmb=([01]) ammo=(\d+) cooldown=($n) shell=$maps wheel=$maps angle=($n) upper=($v) lower=($v) tip=($v) depth=($n) x=($n) y=($n) clear=($n) flash=($n) gapCm=($n) gapPx=($n)\s*$"
    $tips=@{}
    $turn=0.
    $fired=0
    $worst=$maxFlash=0.
    $minFlash=$minClear=1.e6
    for($f=30;$f -lt 300;++$f){
        if($poses[$f-30] -cnotmatch $pose){throw "Missing Chorus body, collar maps or signals f=$f"}
        if($f -eq 30){$clock=[long]$Matches[2]-30; $round=$Matches[3]}
        $held=$f -ge $start -and $f -lt $end
        $shot=$casts.ContainsKey($f)
        if($shot){
            ++$fired
            $last=$f
            $prior=$turn
            # Mechanism.Fire uses remaining local cooldown, including cadence credit.
            $period=[double]$Matches[7]
            if($period*60 -gt $interval+.001 -or $period*60 -lt $interval-1.001){throw "Chorus cooldown f=$f"}
            $minFlash=[math]::Min($minFlash,[double]$Matches[16])
        }
        $tips[$f]=[double[]]($Matches[11] -split ',')
        $minClear=[math]::Min($minClear,[double]$Matches[15])
        $maxFlash=[math]::Max($maxFlash,[double]$Matches[18])
        if([int]$Matches[1] -ne $f -or [long]$Matches[2] -ne $clock+$f -or $round -ne $Matches[3] -or
           [int]$Matches[4] -ne [int]($held -and !$Link) -or [int]$Matches[5] -ne [int]($held -and $Link) -or
           [int]$Matches[6] -ne 45-$fired -or [double]$Matches[12] -le 10 -or
           [double]$Matches[13] -le 0 -or [double]$Matches[13] -ge 640 -or [math]::Abs([double]$Matches[14]) -ge 360 -or
           $minClear -lt 20 -or $minFlash -lt 1 -or [double]$Matches[17] -gt .4 -or $maxFlash -gt 4 -or
           ((!$fired -or $f-$last -gt 1) -and [double]$Matches[16] -ne 0)){throw "Invalid Chorus posture, flash or input f=$f"}
        $level=0.
        if($fired){
            $dt=($f-$last+1)/60.
            $age=[math]::Min(1.,$dt/(.95*$period))
            $turn=$prior+90.*$age*(2.-$age)
            $pulse=if($Link){(.16-$dt)/.05}else{(.10-$dt)/.08}
            $level=2.7*[math]::Max(0.,[math]::Min(1.,$pulse))
        }
        $worst=[math]::Max($worst,[math]::Abs([math]::IEEERemainder($turn-[double]$Matches[8],360.)))
        if($worst -gt .1){throw "Detached or mistimed Chorus collar f=$f expected=$turn actual=$($Matches[8])"}
        foreach($bank in 0,1){
            $signal=[double[]]($Matches[9+$bank] -split ',')
            $power=.42
            if($Link -or ($fired%2) -ne $bank){$power+=$level}
            if([math]::Abs($signal[0]-.086*$power) -gt .001 -or [math]::Abs($signal[1]-$power) -gt .001 -or
               [math]::Abs($signal[2]-.47*$power) -gt .001){throw "Wrong Chorus signal f=$f bank=$bank"}
        }
        if($grips[$f-30] -cnotmatch "OWNER_GRIP f=$f frame=$($clock+$f) rotor=10584 right=$($counts.right.faces) left=$($counts.left.faces) rGapCm=($n) lGapCm=($n) rHits=0 lHits=0 rFixedCm=($n) lFixedCm=($n) rFixedHits=0 lFixedHits=0\s*$" -or
           [double]$Matches[1] -le 0 -or [double]$Matches[2] -le 0 -or [double]$Matches[3] -le 0 -or [double]$Matches[4] -le 0){throw "Obstructed Chorus hands f=$f"}
    }
    $paths=Measure-ChorusPaths $lines $casts $tips $clock $Link $Life
    " turns=$fired linked=$([int]$Link) maxAngleError=$worst gripSamples=270 dumps=5 minClearPx=$minClear minFlashPx=$minFlash maxFlashGapPx=$maxFlash $paths"
}

function Assert-SwiftPoses([string]$Log,[long]$Clock,[double]$Fov,[hashtable]$Tips,[hashtable]$Counts){
    $folder=Split-Path -Parent $Log
    if(@(Get-ChildItem -LiteralPath $folder -Filter 'OwnerGrip-*.json' -File).Count -ne 5){throw 'Expected five Swift poses'}
    $focal=640./[math]::Tan([math]::PI*$Fov/360.)
    foreach($f in 35,61,67,73,115){
        $path=Join-Path $folder ('OwnerGrip-{0:D3}.json' -f $f)
        $s=Get-Content -LiteralPath $path -Raw -ErrorAction Stop|ConvertFrom-Json -ErrorAction Stop
        $pose=$Tips[$f]
        if($s.frame -ne $f -or $s.engine -ne $Clock+$f -or $s.mesh -cne 'SM_Swift158' -or $s.units -cne 'UE collector cm' -or
           $s.body.v.Count -ne 25408 -or $s.rotor.v.Count -ne 1336 -or $s.body.f.Count -ne 30660 -or $s.rotor.f.Count -ne 1448 -or
           $s.leftFinFaces -ne 724 -or $s.leftFinVertices -ne 668 -or $s.camera.Count -ne 4 -or $s.fov -ne $Fov -or
           (SwiftDistance $s.muzzle @(45.,0.,.87)) -gt .001 -or (SwiftDistance $s.muzzleLeft @(45.,-2.055,.87)) -gt .001 -or
           (SwiftDistance $s.muzzleRight @(45.,2.055,.87)) -gt .001 -or $null -eq $s.leftFinCm -or $null -eq $s.rightFinCm -or
           (SwiftDistance @($s.leftFinCm,$s.rightFinCm) $pose.fins) -gt .001){throw "Invalid Swift assembly at f=$f"}
        foreach($side in 'right','left'){Assert-RosterHand $s.$side $side $Counts[$side] $path}
        # Both fins share one occluder, but each must remain on its side and
        # only the selected bank may move. Measure the actual posed geometry.
        foreach($bank in 0,1){
            $base=668*$bank
            $low=[double]::PositiveInfinity
            $high=[double]::NegativeInfinity
            for($i=724*$bank;$i -lt 724*($bank+1);++$i){
                $face=$s.rotor.f[$i]
                if($face.Count -ne 3){throw "Incomplete Swift fin in $path"}
                foreach($ix in $face){
                    if(($ix -isnot [long] -and $ix -isnot [int]) -or $ix -lt $base -or $ix -ge $base+668){
                        throw "Crossed Swift fin indices at f=$f"
                    }
                }
            }
            for($i=$base;$i -lt $base+668;++$i){
                $p=$s.rotor.v[$i]
                $y=$p[1]*(2*$bank-1)
                if($p.Count -ne 3 -or $y -lt .448 -or $y -gt 1.936 -or $p[2] -lt 4.687 -or $p[2] -gt 6.731){
                    throw "Wrong Swift fin mount at f=$f"
                }
                $low=[math]::Min($low,[double]$p[0])
                $high=[math]::Max($high,[double]$p[0])
            }
            $x=$pose.fins[$bank]-4.51*$bank
            if([math]::Abs($low-22.26094-$x) -gt .001 -or [math]::Abs($high-27.243-$x) -gt .001){
                throw "Incorrect Swift fin travel at f=$f"
            }
        }
        foreach($point in $s.camera){
            if($point.Count -ne 3){throw "Missing Swift camera vector at f=$f"}
            foreach($v in $point){if($v -isnot [ValueType] -or !([math]::Abs([double]$v) -lt 1000)){throw "Invalid Swift camera at f=$f"}}
        }
        $ports=foreach($tip in $s.muzzleLeft,$s.muzzleRight){
            $at=[double[]]$s.camera[0]
            foreach($i in 0..2){
                foreach($j in 0..2){$at[$i]+=$tip[$j]*($s.camera[$j+1][$i]-$s.camera[0][$i])}
            }
            if($at[0] -le 10.){throw "Clipped Swift muzzle at f=$f"}
            ,@(($at[1]*$focal/$at[0]),(-$at[2]*$focal/$at[0]))
        }
        if((SwiftDistance $ports[$pose.port] $pose.xy) -gt .01){throw "Incorrect calibrated Swift muzzle f=$f"}
        if($f -eq 35){$rest=$ports}
    }
    # Validate all launches against the independently projected banks,
    # including those without a full geometry dump. The transverse move
    # and recoil may shift the screen X slightly, but never to the bridge.
    $width=$rest[1][0]-$rest[0][0]
    if($width -lt 10.){throw 'Swift ports are not visibly separated'}
    foreach($pose in $Tips.Values){
        if([math]::Abs($pose.xy[0]-$rest[$pose.port][0]) -ge $width/3.){
            throw 'Swift muzzle crossed port lanes'
        }
    }
}

# Relay key 1 is the Courier kit. Haste accelerates movement, not the
# nailgun clock. Carry the 95 ms remainder across the first uninterrupted
# hold, then start the independent 670 ms alternate at the new press.
function Assert-SwiftShots([string[]]$Shots){
    if($Shots.Count -ne 9){throw 'Expected eight Swift primaries and one alternate'}
    for($i=0;$i -lt $Shots.Count;++$i){
        $alt=[int]($i -eq 8)
        $f=if($alt){144}else{60+[math]::Ceiling(5.7*$i)}
        if($Shots[$i] -cnotmatch "REEL shot f=$f key=1 slot=0 display=0 life=([1-9]\d*) held=1 heavy=$alt valid=1\s*$"){
            throw "Missing accepted Swift launch at f=$f"
        }
        if(!$i){$id=$Matches[1]}
        if($Matches[1] -ne $id){throw 'Courier respawned during the hold'}
    }
}

function Measure-SwiftSurface([string]$Log,[int]$Life,[hashtable]$Eyes,[double]$Fov,[string]$Arena,[switch]$Live){
    $lines=Get-Content -LiteralPath $Log
    $views=@($lines -cmatch 'REEL swift ')
    $grips=@($lines -cmatch 'OWNER_GRIP ')
    $summary=@($lines -cmatch 'SWIFT_GRIP_STUDY ')
    $shots=@($lines -cmatch 'REEL shot ')
    $nails=@($lines -cmatch 'REEL nail ')
    $barrels=@($lines -cmatch 'REEL barrel ')
    $exits=@($lines -cmatch 'EXIT mesh view=owner ')
    Assert-SwiftShots $shots
    $counts=Get-RecordedGrip $Log -Live:$Live -FirstExport 'OwnerGrip-035.json'
    if($Life -le 0 -or $Eyes.Count -ne 270 -or $views.Count -ne 270 -or $grips.Count -ne 270 -or
       $barrels.Count -ne $shots.Count -or $nails.Count -ne $shots.Count -or $exits.Count -ne $shots.Count -or
       $summary.Count -ne 1 -or $summary[0] -cnotmatch 'SWIFT_GRIP_STUDY samples=270 blocked=0 dumps=5\s*$' -or
       @($lines -cmatch "TEAMAI start map=$Arena mode=CTF bots=[1-9]\d* ").Count -ne 1 -or
       @($lines -cmatch "REEL armed f=0 life=$Life granted=0\s*$").Count -ne 1 -or
       ($lines -cmatch 'REEL (refill|beam|approach|glint) ')){throw 'Incomplete Courier match or launch evidence'}
    $n='-?\d+\.\d+'
    $v="$n,$n,$n"
    $maps='2048,2048,2048,2048'
    $pattern="REEL swift f=(\d+) engine=(\d+) owner=(\d+) life=$Life round=(\d+) slot=0 ammo=(\d+) reserve=144 hp=(\d+) haste=($n) ready=([01]) next=($n) now=($n) lmb=([01]) rmb=([01]) aid=([01]) maps=$maps left=$maps right=$maps fins=($n),($n) seq=(\d+) port=([01]) signal=($v) tip=($v) xy=($n,$n)\s*$"
    function SwiftDistance([double[]]$A,[double[]]$B){
        if($A.Count -ne $B.Count -or $A.Count -notin 2,3){throw 'Invalid Swift vector'}
        $d=0.
        for($j=0;$j -lt $A.Count;++$j){$d+=($A[$j]-$B[$j])*($A[$j]-$B[$j])}
        [math]::Sqrt($d)
    }
    function SwiftSmooth([double]$T){
        $t=[math]::Max(0.,[math]::Min($T,1.))
        $t*$t*(3.-2.*$t)
    }
    $tips=@{}; $objects=@{}
    $total=$changes=0
    $maxGrip=$maxGap=0.
    $last=-100
    $focal=640./[math]::Tan([math]::PI*$Fov/360.)
    for($f=30;$f -lt 300;++$f){
        if($views[$f-30] -cnotmatch $pattern){throw "Missing Swift telemetry or atlas f=$f"}
        if($f -eq 30){
            $clock=[long]$Matches[2]-30; $owner=$Matches[3]; $round=$Matches[4]
            $start=[double]$Matches[10]; $base=[long]$Matches[16]; $port=[int]$Matches[17]
        }
        $tick=$clock+$f
        $fired=$total -lt $shots.Count -and $shots[$total].Contains("REEL shot f=$f ")
        if($fired){
            if($total -and $port -ne [int]$Matches[17]){++$changes}
            $port=[int]$Matches[17]
            $last=$f; ++$total
        }
        if([int]$Matches[1] -ne $f -or [long]$Matches[2] -ne $tick -or $Matches[3] -ne $owner -or $Matches[4] -ne $round -or
           [int]$Matches[5] -ne 36-$total -or [int]$Matches[6] -notin 1..100 -or [long]$Matches[16] -ne $base+$total -or
           [int]$Matches[17] -ne $port -or [math]::Abs(([double]$Matches[10]-$start)-($f-30)/60.) -gt .001 -or
           [int]$Matches[11] -ne [int]($f -ge 60 -and $f -lt 105) -or [int]$Matches[12] -ne [int]($f -ge 144 -and $f -lt 180) -or
           [int]$Matches[13] -ne [int]($f -in 120,121)){throw "Wrong Swift clock, input, sequence, port or inventory at f=$f"}
        $cast=[int]($f -ge 120)
        if([math]::Abs([double]$Matches[7]-($start+1.5+3)*$cast) -gt .001 -or [int]$Matches[8] -ne 1-$cast -or
           [math]::Abs([double]$Matches[9]-($start+1.5+14)*$cast) -gt .001){throw "Bad Courier haste or cooldown at f=$f"}
        $age=[math]::Min(1.,($f-$last+1)/6.3)
        $stroke=-2.*((SwiftSmooth ($age/.27))-(SwiftSmooth (($age-.34)/.66)))
        $signal=[double[]]($Matches[18] -split ',')
        $fins=[double[]]@($Matches[14],$Matches[15])
        # The steady idle varies with the moving pose. The long alternate
        # briefly drains the lamp until its 670 ms cooldown completes.
        $gain=$signal[0]
        $idle=$f -lt 60 -or ($f -ge 106 -and $f -lt 144) -or $f -ge 185
        $elapsed=$f-$last
        if($gain -lt .23 -or $gain -gt 2.45001 -or ($idle -and ($gain -lt .79 -or $gain -gt .95)) -or
           ($fired -and [math]::Abs($gain-2.45) -gt .00001) -or
           ($f -eq 150 -and ($gain -lt .30 -or $gain -gt .48)) -or
           ($f -ge 151 -and $f -le 184 -and (($gain-$previous) -lt .004 -or ($gain-$previous) -gt .025)) -or
           ($elapsed -in 2..5 -and $gain -ge $previous) -or ($elapsed -ge 4 -and $gain -gt 1.35)){
            throw "Wrong Swift idle, peak or signal decay at f=$f"
        }
        $previous=$gain
        if([math]::Abs($fins[$port]-$stroke) -gt .001 -or [math]::Abs($fins[1-$port]) -gt .001 -or
           [math]::Abs($signal[1]-.34191*$gain) -gt .00001 -or
           [math]::Abs($signal[2]-.03434*$gain) -gt .00001){throw "Wrong Swift fins or signal at f=$f"}
        $tip=[double[]]($Matches[19] -split ',')
        $xy=[double[]]($Matches[20] -split ',')
        $tips[$f]=@{port=$port; xy=$xy; fins=$fins; tip=$tip}
        if($grips[$f-30] -cnotmatch "OWNER_GRIP f=$f frame=$tick rotor=1448 right=$($counts.right.faces) left=$($counts.left.faces) rGapCm=($n) lGapCm=($n) rHits=0 lHits=0 rFixedCm=($n) lFixedCm=($n) rFixedHits=0 lFixedHits=0\s*$" -or
           [double]$Matches[1] -le 0 -or [double]$Matches[2] -le 0 -or [double]$Matches[3] -le 0 -or [double]$Matches[4] -le 0){
            throw "Invalid Swift hand clearance at f=$f"
        }
        $maxGrip=[math]::Max($maxGrip,[math]::Max([double]$Matches[3],[double]$Matches[4]))
        if($maxGrip -ge .5){throw "Unseated Swift grip at f=$f"}
        if(!$fired){continue}
        $i=$total-1
        $alt=[int]($f -eq 144)
        $seq=$base+$total
        if($nails[$i] -cnotmatch "REEL nail f=$f engine=$tick id=([1-9]\d*) carrier=Sphere proxy=SteelGlow port=$port seq=$seq tip=($v) xy=($n,$n)\s*$"){
            throw "Missing visible Swift projectile for port $port at f=$f"
        }
        $id=$Matches[1]
        $pos=[double[]]($Matches[2] -split ',')
        $pixel=[double[]]($Matches[3] -split ',')
        $gap=SwiftDistance $tip $pos
        $px=SwiftDistance $xy $pixel
        $maxGap=[math]::Max($maxGap,$px)
        $depth=(SwiftDistance $pos $Eyes[$f])/[math]::Sqrt(1.+($pixel[0]*$pixel[0]+$pixel[1]*$pixel[1])/($focal*$focal))
        # Actor tick sets size from the camera cache. After camera recoil
        # the independently sampled proxy must sit on the new socket.
        if($exits[$i] -cnotmatch "EXIT mesh view=owner form=Swift alt=$alt id=$id engine=$tick visible=1 scale=($n) depth=($n) gap=($n)\s*$"){
            throw "Unpaired Swift owner exit at f=$f"
        }
        $cached=[double]$Matches[2]
        $scale=[math]::Min(.10,[math]::Max(.0026*$cached,(SwiftSmooth (($cached-24.)/266.))))
        if($objects.ContainsKey($id) -or $gap -gt .01 -or $px -gt .05 -or $depth -le 10. -or
           [math]::Abs($pixel[0]) -gt 640 -or [math]::Abs($pixel[1]) -gt 360 -or
           [math]::Abs($cached-$depth) -gt 2. -or [math]::Abs([double]$Matches[1]-$scale) -gt .00001 -or
           [math]::Abs([double]$Matches[3]) -gt .01 -or
           $barrels[$i] -cnotmatch "REEL barrel f=$f mesh=SM_Swift158 id=$id gapCm=($n) gapPx=($n) depth=($n) focal=($n) scale=($n) engine=$tick socket=1\s*$" -or
           [math]::Abs([double]$Matches[1]-$gap) -gt .0003 -or [math]::Abs([double]$Matches[2]-$px) -gt .002 -or
           [math]::Abs([double]$Matches[3]-$depth) -gt .002 -or [math]::Abs([double]$Matches[4]-$focal) -gt .01 -or
           [math]::Abs([double]$Matches[5]-$scale) -gt .00001){throw "Swift nail or muzzle mismatch at f=$f"}
        $objects[$id]=$true
    }
    # NetId parity belongs to the whole match. Another player's projectile
    # between two of ours may repeat a port, but both feeds must be exercised.
    if($total -ne 9 -or $changes -lt 2 -or (SwiftDistance $Eyes[59] $Eyes[60]) -gt .01 -or
       (SwiftDistance $Eyes[143] $Eyes[144]) -lt 1. -or
       @($lines -cmatch "RELAY support id=$owner role=0 allies=\d+\s*$").Count -ne 1){
        throw 'Incomplete Swift feeds, steady/moving launches or Courier ability'
    }
    Assert-SwiftPoses $Log $clock $Fov $tips $counts
    " swift owner=$owner nails=$total changes=$changes ammo=27 reserve=144 haste=3 maxGapPx=$maxGap maxGripCm=$maxGrip"
}

function Measure-AnchorSurface([string]$Log,[int]$Life,[hashtable]$Eyes,[double]$Fov,[string]$Arena,[switch]$Live){
    $lines=Get-Content -LiteralPath $Log
    $views=@($lines -cmatch 'REEL anchor ')
    $grips=@($lines -cmatch 'OWNER_GRIP ')
    $summary=@($lines -cmatch 'ANCHOR_GRIP_STUDY ')
    $flights=@($lines -cmatch 'REEL anchorFlight ')
    $barrels=@($lines -cmatch 'REEL barrel ')
    $exits=@($lines -cmatch 'EXIT mesh view=owner ')
    $counts=Get-RecordedGrip $Log -Live:$Live -FirstExport 'OwnerGrip-035.json'
    if($Life -le 0 -or $Eyes.Count -ne 270 -or $views.Count -ne 270 -or $grips.Count -ne 270 -or
       $barrels.Count -ne 2 -or $exits.Count -ne 2 -or $summary.Count -ne 1 -or
       $summary[0] -cnotmatch 'ANCHOR_GRIP_STUDY samples=270 blocked=0 dumps=5\s*$' -or
       @($lines -cmatch "TEAMAI start map=$Arena mode=CTF bots=[1-9]\d* ").Count -ne 1 -or
       @($lines -cmatch "REEL armed f=0 life=$Life granted=0\s*$").Count -ne 1 -or
       ($lines -cmatch 'REEL (refill|beam|approach|glint) ')){throw 'Incomplete Anchor round, grip or projectile evidence'}
    $n='-?\d+\.\d+'
    $v="$n,$n,$n"
    $maps='2048,2048,2048,2048'
    $pattern="REEL anchor f=(\d+) engine=(\d+) owner=(\d+) life=$Life round=(\d+) slot=3 ammo=(\d+) reserve=24 hp=(\d+) shield=(\d+) until=($n) ready=([01]) next=($n) now=($n) lmb=([01]) rmb=([01]) aid=([01]) maps=$maps sleeve=$maps stroke=($v) signal=($v) tip=($v) xy=($n,$n)\s*$"
    $tips=@{}; $maxGrip=0.
    $focal=640./[math]::Tan([math]::PI*$Fov/360.)
    function AnchorDistance([double[]]$A,[double[]]$B){
        if($A.Count -ne $B.Count -or $A.Count -notin 2,3){throw 'Invalid Anchor vector'}
        $d=0.
        for($j=0;$j -lt $A.Count;++$j){$d+=($A[$j]-$B[$j])*($A[$j]-$B[$j])}
        return [math]::Sqrt($d)
    }
    function AnchorSmooth([double]$T){
        $t=[math]::Max(0.,[math]::Min($T,1.))
        $t*$t*(3.-2.*$t)
    }
    for($f=30;$f -lt 300;++$f){
        if($views[$f-30] -cnotmatch $pattern){throw "Missing Anchor telemetry or atlas f=$f"}
        if($f -eq 30){$clock=[long]$Matches[2]-30; $owner=$Matches[3]; $round=$Matches[4]; $start=[double]$Matches[11]}
        $now=[double]$Matches[11]
        if([int]$Matches[1] -ne $f -or [long]$Matches[2] -ne $clock+$f -or $Matches[3] -ne $owner -or $Matches[4] -ne $round -or
           [int]$Matches[5] -ne 4-[int]($f -ge 60)-[int]($f -ge 144) -or [int]$Matches[6] -notin 1..125 -or
           [math]::Abs(($now-$start)-($f-30)/60.) -gt .001 -or
           [int]$Matches[12] -ne [int]($f -in 60,61) -or [int]$Matches[13] -ne [int]($f -in 144,145) -or
           [int]$Matches[14] -ne [int]($f -in 120,121)){throw "Wrong Anchor owner, clock, ammo or trigger f=$f"}
        $cast=if($f -ge 120){1}else{0}
        if([int]$Matches[7] -ne 40*$cast -or [int]$Matches[9] -ne 1-$cast -or
           [math]::Abs([double]$Matches[8]-($start+1.5+6)*$cast) -gt .001 -or
           [math]::Abs([double]$Matches[10]-($start+1.5+14)*$cast) -gt .001){throw "Incorrect Anchor self barrier f=$f"}
        $stroke=[double[]]($Matches[15] -split ',')
        $signal=[double[]]($Matches[16] -split ',')
        $tips[$f]=@{tip=[double[]]($Matches[17] -split ',');xy=[double[]]($Matches[18] -split ',');x=$stroke[0]}
        # The support server callback follows the view-model update on f120.
        $gain=if($f -gt 120){.36}else{2.45}
        $age=($f-$(if($f -ge 144){144}else{60})+1)/33.6
        $x=-2.4*((AnchorSmooth ($age/.27))-(AnchorSmooth (($age-.34)/.66)))
        if([math]::Abs($stroke[0]-$x) -gt .001 -or [math]::Abs($stroke[1])+[math]::Abs($stroke[2]) -gt .001 -or
           [math]::Abs($signal[0]-$gain) -gt .001 -or [math]::Abs($signal[1]-.39157*$gain) -gt .001 -or
           [math]::Abs($signal[2]-.07036*$gain) -gt .001){throw "Incorrect Anchor shock collar or ready lamp f=$f"}
        if($grips[$f-30] -cnotmatch "OWNER_GRIP f=$f frame=$($clock+$f) rotor=4320 right=$($counts.right.faces) left=$($counts.left.faces) rGapCm=($n) lGapCm=($n) rHits=0 lHits=0 rFixedCm=($n) lFixedCm=($n) rFixedHits=0 lFixedHits=0\s*$" -or
           [double]$Matches[1] -le 0 -or [double]$Matches[2] -le 0 -or [double]$Matches[1] -gt 1. -or [double]$Matches[2] -gt 1. -or
           [double]$Matches[3] -le 0 -or [double]$Matches[4] -le 0){throw "Invalid Anchor hand clearance f=$f"}
        $maxGrip=[math]::Max($maxGrip,[math]::Max([double]$Matches[3],[double]$Matches[4]))
        if($maxGrip -ge .5){throw "Unseated Anchor grip f=$f"}
    }
    foreach($f in 35,60,65,82,144){
        $path=Join-Path (Split-Path -Parent $Log) ('OwnerGrip-{0:D3}.json' -f $f)
        $s=Get-Content -LiteralPath $path -Raw -ErrorAction Stop | ConvertFrom-Json -ErrorAction Stop
        if($s.frame -ne $f -or $s.engine -ne $clock+$f -or $s.mesh -cne 'SM_Anchor158' -or
           $s.body.v.Count -ne 25524 -or $s.rotor.v.Count -ne 3808 -or
           $s.body.f.Count -ne 29960 -or $s.rotor.f.Count -ne 4320 -or
           $s.right.f.Count -ne $counts.right.faces -or $s.left.f.Count -ne $counts.left.faces -or
           $s.right.v.Count -ne $counts.right.vertices -or $s.left.v.Count -ne $counts.left.vertices -or
           $s.camera.Count -ne 4 -or $s.fov -ne $Fov -or (AnchorDistance $s.muzzle @(32.63,0.,.11)) -gt .001 -or
           $null -eq $s.pistonCm -or [math]::Abs($s.pistonCm-$tips[$f].x) -gt .001){throw "Invalid Anchor readback in $path"}
        foreach($side in 'right','left'){Assert-RosterHand $s.$side $side $counts[$side] $path}
        $nose=[double]::NegativeInfinity
        foreach($p in $s.rotor.v){$nose=[math]::Max($nose,[double]$p[0])}
        if([math]::Abs($nose-.08-$s.pistonCm) -gt .001){throw "Wrong posed Anchor sleeve f=$f"}
        $pt=[double[]]@(0.,0.,0.)
        foreach($i in 0..2){
            $o=$s.camera[0][$i]
            $pt[$i]=$o+32.63*($s.camera[1][$i]-$o)+.11*($s.camera[3][$i]-$o)
        }
        if($pt[0] -le 10. -or [math]::Abs($pt[1]*$focal/$pt[0]-$tips[$f].xy[0]) -gt .01 -or
           [math]::Abs(-$pt[2]*$focal/$pt[0]-$tips[$f].xy[1]) -gt .01){throw "Incorrect calibrated Anchor muzzle f=$f"}
    }
    # The transverse shot is taken during a sidestep, the first at rest.
    if((AnchorDistance $Eyes[59] $Eyes[60]) -gt .01 -or (AnchorDistance $Eyes[143] $Eyes[144]) -lt 1.){
        throw 'Missing steady or moving Anchor launch'
    }
    $flight="REEL anchorFlight f=(\d+) engine=(\d+) shot=(\d+) object=([1-9]\d*) jet=([1-9]\d*) at=($v) xy=($n,$n) depth=($n) scale=($n) tail=($n) head=($n) near=($n) span=($n),($n)\s*$"
    $speed=1750./60.
    $pitch=-11.*[math]::PI/180.
    $yaw=80.*[math]::PI/180.
    $axis=[double[]]@(([math]::Cos($pitch)*[math]::Cos($yaw)),([math]::Cos($pitch)*[math]::Sin($yaw)),[math]::Sin($pitch))
    if($Eyes[60][1] -gt 0.){$axis[1]*=-1}
    $index=0; $maxGap=0.; $minSpan=[double]::PositiveInfinity
    foreach($alt in 0,1){
        $shot=60+84*$alt
        $eye=$Eyes[$shot]; $tip=$tips[$shot].tip
        # Normal soldier simulation begins 28 cm forward and runs to the
        # flat apron. Its rendered offset decays over the first 240 cm.
        $range=-$eye[2]/$axis[2]
        $ticks=[int][math]::Ceiling(($range-28.)/$speed)
        if($ticks -lt 15 -or $ticks -gt 40){throw "Unexpected Anchor launch height f=$shot"}
        for($age=0;$age -lt $ticks;++$age){
            $f=$shot+$age
            if($index -ge $flights.Count -or $flights[$index++] -cnotmatch $flight -or
               [int]$Matches[1] -ne $f -or [long]$Matches[2] -ne $clock+$f -or [int]$Matches[3] -ne $shot){
                throw "Missing Anchor shell age=$age shot=$shot"
            }
            if(!$age){$object=$Matches[4]; $jet=$Matches[5]}
            if($jet -eq $object -or $object -ne $Matches[4] -or $jet -ne $Matches[5]){throw "Exchanged Anchor shell or jet f=$f"}
            $at=[double[]]($Matches[6] -split ','); $xy=[double[]]($Matches[7] -split ',')
            $depth=[double]$Matches[8]; $scale=[double]$Matches[9]
            $tail=[double]$Matches[10]; $head=[double]$Matches[11]; $near=[double]$Matches[12]
            $width=[double]$Matches[13]; $height=[double]$Matches[14]
            $d=$speed*$age
            $blend=AnchorSmooth ($d/240.)
            $expected=$tip.Clone()
            foreach($i in 0..2){$expected[$i]+=$d*$axis[$i]+$blend*($eye[$i]+28.*$axis[$i]-$tip[$i])}
            $rayDepth=(AnchorDistance $at $Eyes[$f])/[Math]::Sqrt(1.+($xy[0]*$xy[0]+$xy[1]*$xy[1])/($focal*$focal))
            if((AnchorDistance $at $expected) -gt .4 -or [math]::Abs($depth-$rayDepth) -gt .01 -or
               $scale -le 0 -or $scale -gt 1.001 -or ($age -and $scale -lt $lastScale-.001) -or
               [math]::Abs($tail+50.*$scale) -gt .001 -or [math]::Abs($head+26.*$scale) -gt .001 -or
               $near -le 10 -or [math]::Abs($near-($depth+$tail)) -gt .05 -or
               $width -lt 6 -or $height -lt 6 -or $width -gt 24 -or $height -gt 24 -or
               [math]::Abs($xy[0])+$width -gt 640 -or [math]::Abs($xy[1])+$height -gt 360){
                throw "Anchor trajectory or exhaust diverged f=$f"
            }
            $lastScale=$scale
            if($age -eq 0){
                $gap=AnchorDistance $at $tip; $px=AnchorDistance $xy $tips[$shot].xy
                $prior=$tips[$shot-1]
                $cached=(AnchorDistance $Eyes[$shot-1] $prior.tip)/[math]::Sqrt(1.+($prior.xy[0]*$prior.xy[0]+$prior.xy[1]*$prior.xy[1])/($focal*$focal))
                $maxGap=[math]::Max($maxGap,$px); $minSpan=[math]::Min($minSpan,[math]::Min($width,$height))
                if($gap -gt .4 -or $px -gt 4 -or
                   $exits[$alt] -cnotmatch "EXIT mesh view=owner form=Anchor alt=$alt id=$object engine=$($clock+$f) visible=1 scale=($n) depth=($n) gap=($n)\s*$" -or
                   [math]::Abs([double]$Matches[1]-$scale) -gt .00001 -or [math]::Abs([double]$Matches[2]-$cached) -gt .01 -or
                   [math]::Abs($scale-.0012*$cached) -gt .00001 -or [double]$Matches[3] -gt .4 -or
                   $barrels[$alt] -cnotmatch "REEL barrel f=$f mesh=SM_Anchor158 id=$object gapCm=($n) gapPx=($n) depth=($n) focal=($n) scale=($n) engine=$($clock+$f) socket=1\s*$" -or
                   [math]::Abs([double]$Matches[1]-$gap) -gt .001 -or [math]::Abs([double]$Matches[2]-$px) -gt .003 -or
                   [math]::Abs([double]$Matches[3]-$depth) -gt .001 -or [math]::Abs([double]$Matches[4]-$focal) -gt .01 -or
                   [math]::Abs([double]$Matches[5]-$scale) -gt .00001){throw "Incorrect first Anchor mesh f=$f"}
            }
        }
        $trail=@($lines -cmatch "EXIT trail id=$object ")
        # Warm exhaust is on the rocket itself. The separate world puff
        # is suppressed until >110 cm eye depth, sampled every .022 s.
        $muzzleAlong=0.
        foreach($i in 0..2){$muzzleAlong+=($tip[$i]-$eye[$i])*$axis[$i]}
        $trailTravel=1750.*3.*.022
        $ahead=$trailTravel+(28.-$muzzleAlong)*(AnchorSmooth ($trailTravel/240.))
        # Owner scale floor is still active on this first puff. Allow
        # .1 cm for camera recoil and interpolation of the emission time.
        $ahead-=30.*.0012*($muzzleAlong+$ahead)
        if($trail.Count -ne 1 -or $trail[0] -cnotmatch "\[\s*(\d+)\]LogTemp: Display: EXIT trail id=$object ahead=($n)\s*$" -or
           [int]$Matches[1] -ne ($clock+$shot+4)%1000 -or [math]::Abs([double]$Matches[2]-$ahead) -gt .1){
            throw "Missing or misplaced forward Anchor trail shot=$shot"
        }
        $tick=($clock+$shot+$ticks)%1000
        $impact=$eye.Clone()
        foreach($i in 0..2){$impact[$i]+=$range*$axis[$i]}
        foreach($kind in 'SEND style=3','RECV action=anchor type=field style=3'){
            $valid=0
            $flags=if($kind.StartsWith('SEND')){'dedicated=0 cloud=[01]'}else{'reduced=0'}
            $suffix=if($kind.StartsWith('SEND')){''}else{' posed=1'}
            foreach($row in $lines -cmatch "\[\s*$tick\]LogTemp: Display: PULSE_$kind alt=$alt "){
                if($row -cmatch "distance=($n) contact=1 $flags xyz=($v),($v)$suffix\s*$" -and
                   [math]::Abs([double]$Matches[1]-(AnchorDistance $at $impact)) -lt .06 -and
                   (AnchorDistance $at ($Matches[2] -split ',')) -lt .02 -and (AnchorDistance $impact ($Matches[3] -split ',')) -lt .02){++$valid}
            }
            if($valid -ne 1){throw "Unmatched Anchor apron contact $kind alt=$alt"}
        }
    }
    if($index -ne $flights.Count){throw 'Extra Anchor flight samples'}
    " anchor owner=$owner rockets=2 apronContacts=2 shield=40 maxGapPx=$maxGap minJetPx=$minSpan maxGripCm=$maxGrip"
}

function Measure-TranslocatorSurface([string]$Log,[int]$Life,[hashtable]$Eyes,[double]$Fov,[switch]$Live){
    $lines=Get-Content -LiteralPath $Log
    $views=@($lines -cmatch 'REEL cradle ')
    $world=@($lines -cmatch 'REEL freeDisc ')
    $poses=@($lines -cmatch 'REEL discPose ')
    $seated=@($lines -cmatch 'REEL seatedDisc ')
    $grips=@($lines -cmatch 'OWNER_GRIP ')
    $summary=@($lines -cmatch 'TRANSLOCATOR_GRIP_STUDY ')
    $roster=@($lines -cmatch 'GRIP_ROSTER ')
    $warps=@($lines -cmatch 'REEL discWarp ')
    $marks=@($lines -cmatch 'REEL beacon ')
    $barrel=@($lines -cmatch 'REEL barrel ')
    $exit=@($lines -cmatch 'EXIT mesh view=owner ')
    $sizes=if($Live){Get-RosterGripSizes}else{
        Get-RosterGripSizes $grips[0] (Join-Path (Split-Path -Parent $Log) 'OwnerGrip-035.json') -Single
    }
    if($views.Count -ne 270 -or $grips.Count -ne 270 -or $Eyes.Count -ne 270 -or
       $summary.Count -ne 1 -or $summary[0] -cnotmatch 'TRANSLOCATOR_GRIP_STUDY samples=270 blocked=0 dumps=5\s*$' -or
       $roster.Count -ne 1 -or $roster[0] -cnotmatch 'GRIP_ROSTER right=SK_(\w+)_R\s*$' -or $Matches[1] -cnotin $sizes.Keys){
        throw 'Incomplete Translocator poses or right hand'
    }
    $actor=$Matches[1]
    $counts=$sizes[$actor]
    if($marks.Count -ne 4 -or $warps.Count -ne 1 -or $barrel.Count -ne 1 -or $exit.Count -ne 1 -or
       @($lines -cmatch 'TEAMAI start map=(Spillway|PumpHouse) mode=DM bots=1 ').Count -ne 1 -or
       @($lines -cmatch "REEL armed f=0 life=$Life granted=0\s*$").Count -ne 1 -or
       ($lines -cmatch 'REEL (refill|beam|approach) ') -or
       $marks[0] -cnotmatch "REEL beacon f=60 life=$Life id=([1-9]\d*) phase=launch travelMm=0\s*$"){throw 'Missing single Translocator owner launch'}
    $id=$Matches[1]
    if($marks[2] -cnotmatch "REEL beacon f=144 life=$Life id=$id phase=teleport travelMm=(\d+)\s*$"){throw 'Wrong Translocator teleport'}
    $travel=[int]$Matches[1]*.1
    if($marks[3] -cnotmatch "REEL beacon f=174 life=$Life id=$id phase=recovered\s*$"){throw 'Missing Translocator recovery'}
    $n='-?\d+\.\d+'
    $v="$n,$n,$n"
    $maps='2048,2048,2048,2048'
    $clock=$round=$null
    $points=@{}
    $angles=@{}
    $maxGrip=0.
    $pattern="REEL cradle f=(\d+) engine=(\d+) life=$Life round=(\d+) id=(\d+) deployed=([01]) docked=([01]) shell=$maps disc=$maps rad=($n) signal=($v) hub=($v) xy=($n,$n) rimPx=($n) lmb=([01]) rmb=([01]) hp=[1-9]\d*\s*$"
    for($f=30;$f -lt 300;++$f){
        if($views[$f-30] -cnotmatch $pattern){throw "Missing controller, disc atlas or signal f=$f"}
        if($f -eq 30){$clock=[long]$Matches[2]-30; $round=$Matches[3]}
        $away=$f -ge 60 -and $f -lt 144
        if([int]$Matches[1] -ne $f -or [long]$Matches[2] -ne $clock+$f -or $Matches[3] -ne $round -or
           $Matches[4] -ne $(if($f -lt 60){'0'}else{$id}) -or [int]$Matches[5] -ne [int]$away -or
           [int]$Matches[6] -ne [int](!$away) -or [int]$Matches[12] -ne [int]($f -eq 60) -or
           [int]$Matches[13] -ne [int]($f -eq 144)){throw "Wrong Translocator identity, trigger or cradle state f=$f"}
        $angle=[double]$Matches[7]
        $angles[$f]=$angle
        $band=[double[]]($Matches[8] -split ',')
        $points[$f]=@{hub=[double[]]($Matches[9] -split ',');xy=[double[]]($Matches[10] -split ',');rim=[double]$Matches[11]}
        if($points[$f].rim -lt 20 -or $band[0] -lt 1.5 -or
           ($f -in 60,144 -and $band[0] -lt 8.) -or ($f -in 59,121,143,174 -and $band[0] -gt 4.) -or
           [math]::Abs($band[1]-.24*$band[0]) -gt .001 -or
           [math]::Abs($band[2]-.012*$band[0]) -gt .001){throw "Incorrect amber cradle signal f=$f"}
        # The action indexes a quarter turn in .33s. It stays mounted but
        # hidden during flight. Signed wrap at pi is an equivalent rotation.
        $turn=0.
        foreach($shot in 60,144){
            $t=[math]::Max(0.,[math]::Min(1.,($f-$shot+1)/19.8))
            $turn+=[Math]::PI*.5*$t*(2.-$t)
        }
        if([math]::Abs([math]::Sin(($angle-$turn)*.5)) -gt .0001){throw "Incorrect disc index f=$f rad=$angle expected=$turn"}
        if($grips[$f-30] -cnotmatch "OWNER_GRIP f=$f frame=$($clock+$f) rotor=15548 right=$($counts[0]) rGapCm=($n) rHits=0 rFixedCm=($n) rFixedHits=0\s*$" -or
           [double]$Matches[1] -le 0 -or [double]$Matches[1] -gt 1. -or [double]$Matches[2] -le 0 -or [double]$Matches[2] -gt .5){throw "Unseated Translocator grip f=$f"}
        $maxGrip=[Math]::Max($maxGrip,[double]$Matches[2])
    }
    $focal=640./[Math]::Tan([Math]::PI*$Fov/360.)
    foreach($f in 35,60,68,144,175){
        $path=Join-Path (Split-Path -Parent $Log) ('OwnerGrip-{0:D3}.json' -f $f)
        $s=Get-Content -LiteralPath $path -Raw -ErrorAction Stop | ConvertFrom-Json -ErrorAction Stop
        if($s.frame -ne $f -or $s.engine -ne $clock+$f -or $s.mesh -cne 'SM_Translocator158' -or
           $s.body.f.Count -ne 21724 -or $s.rotor.f.Count -ne 15548 -or
           $s.body.v.Count -ne 17956 -or $s.rotor.v.Count -ne 11924 -or $s.right.f.Count -ne $counts[0] -or $s.right.v.Count -ne $counts[1] -or
           $s.PSObject.Properties['left'] -or $s.camera.Count -ne 4 -or $s.fov -ne $Fov -or $s.muzzle.Count -ne 3 -or
           $s.muzzle[0] -ne 26 -or $s.muzzle[1] -ne 0 -or $s.muzzle[2] -ne .5 -or
           $s.docked -isnot [bool] -or $s.docked -ne ($f -lt 60 -or $f -ge 144) -or
           $null -eq $s.discRad -or [Math]::Abs([Math]::Sin(($angles[$f]-$s.discRad)*.5)) -gt .00001){throw "Invalid Translocator readback in $path"}
        Assert-RosterHand $s.right right @{faces=$counts[0];vertices=$counts[1];dorsal=$counts[4];contact=$counts[6]} $path
        $point=[double[]]@(0.,0.,0.)
        foreach($i in 0..2){
            $origin=$s.camera[0][$i]
            $point[$i]=$origin+20.*($s.camera[1][$i]-$origin)+.5*($s.camera[3][$i]-$origin)
        }
        if($point[0] -le 10. -or [math]::Abs($point[1]*$focal/$point[0]-$points[$f].xy[0]) -gt .01 -or
           [math]::Abs(-$point[2]*$focal/$point[0]-$points[$f].xy[1]) -gt .01){throw "Incorrect calibrated Translocator hub f=$f"}
        foreach($i in 0..2){$point[$i]+=6.*($s.camera[1][$i]-$s.camera[0][$i])}
        $du=$point[1]*$focal/$point[0]-$points[$f].xy[0]
        $dv=-$point[2]*$focal/$point[0]-$points[$f].xy[1]
        if([math]::Abs([math]::Sqrt($du*$du+$dv*$dv)-$points[$f].rim) -gt .01){throw "Incorrect calibrated Translocator rim f=$f"}
        if($f -eq 60){
            # Independently reproject all already-posed disc vertices in
            # collector space through the exported first-person lens.
            $o=$s.camera[0]
            $x=[double[]]@(0.,0.,0.);$y=$x.Clone();$z=$x.Clone()
            foreach($i in 0..2){
                $x[$i]=$s.camera[1][$i]-$o[$i]; $y[$i]=$s.camera[2][$i]-$o[$i]; $z[$i]=$s.camera[3][$i]-$o[$i]
            }
            $uMin=$vMin=[double]::MaxValue; $uMax=$vMax=[double]::MinValue
            foreach($p in $s.rotor.v){
                if($p.Count -ne 3){throw 'Invalid launch geometry'}
                $d=$o[0]+$x[0]*$p[0]+$y[0]*$p[1]+$z[0]*$p[2]
                if($d -le 10.){throw 'Clipped launch geometry'}
                $u=($o[1]+$x[1]*$p[0]+$y[1]*$p[1]+$z[1]*$p[2])*$focal/$d
                $w=($o[2]+$x[2]*$p[0]+$y[2]*$p[1]+$z[2]*$p[2])*$focal/$d
                $uMin=[Math]::Min($uMin,$u); $uMax=[Math]::Max($uMax,$u)
                $vMin=[Math]::Min($vMin,$w); $vMax=[Math]::Max($vMax,$w)
            }
            $heldWidth=$uMax-$uMin; $heldHeight=$vMax-$vMin
        }
    }

    # Match the registered detached part to the hand's disc hub, not the
    # authored Muzzle socket six centimetres farther forward on the rim.
    function DiscDistance([double[]]$A,[double[]]$B){
        if($A.Count -ne $B.Count -or $A.Count -notin 2,3){throw 'Invalid disc vector'}
        $d=0.
        for($j=0;$j -lt $A.Count;++$j){$d+=($A[$j]-$B[$j])*($A[$j]-$B[$j])}
        return [Math]::Sqrt($d)
    }
    function DiscDepth([int]$Frame,[double[]]$Pos,[double[]]$Screen){
        $radius2=$Screen[0]*$Screen[0]+$Screen[1]*$Screen[1]
        return (DiscDistance $Eyes[$Frame] $Pos)/[Math]::Sqrt(1.+$radius2/($focal*$focal))
    }
    if($marks[1] -cnotmatch "REEL beacon f=61 life=$Life id=$id phase=deployed\s*$" -or
       $world.Count -ne 84 -or $poses.Count -ne 84 -or $seated.Count -ne 1){
        throw 'Expected one visible detached disc from launch f60 through f143'
    }
    $land=0
    $free="REEL freeDisc f=(\d+) engine=(\d+) id=$id object=([1-9]\d*) part=([1-9]\d*) maps=$maps at=($v) xy=($n,$n) depth=($n) scale=($n) span=($n),($n) gapCm=($n) gapPx=($n) yaw=($n) seat=($n) floor=($n)\s*$"
    for($f=60;$f -lt 144;++$f){
        if($world[$f-60] -cnotmatch $free -or [int]$Matches[1] -ne $f -or [long]$Matches[2] -ne $clock+$f){throw "Missing disc mesh or atlas f=$f"}
        $at=[double[]]($Matches[5] -split ',')
        $xy=[double[]]($Matches[6] -split ',')
        $depth=[double]$Matches[7]; $scale=[double]$Matches[8]
        $width=[double]$Matches[9]; $height=[double]$Matches[10]
        $cm=[double]$Matches[11]; $px=[double]$Matches[12]
        $yaw=[double]$Matches[13]; $seat=[double]$Matches[14]; $floor=[double]$Matches[15]
        $currentObject=$Matches[3]; $currentPart=$Matches[4]
        if($poses[$f-60] -cnotmatch "REEL discPose f=$f engine=$($clock+$f) part=$currentPart scale=($n),($n),($n) level=($n) twist=($n)\s*$"){
            throw "Missing disc orientation f=$f"
        }
        $scaleY=[double]$Matches[2]; $scaleZ=[double]$Matches[3]
        $level=[double]$Matches[4]; $twist=[double]$Matches[5]
        # The disc stays rigid while its normal levels out.
        # Spin around the transported normal is independent of world yaw.
        if([double]$Matches[1] -ne $scale -or [Math]::Abs($scaleY-$scale) -gt .00001 -or [Math]::Abs($scaleZ-$scale) -gt .00001 -or
           $level -le 0 -or $level -gt 1 -or
           ($f -eq 60 -and $level -gt .98) -or
           ($f -gt 60 -and [math]::Abs([math]::Acos($level)-[math]::Acos($prevLevel)) -gt [math]::PI/9.) -or
           ($f -gt 60 -and ($level -lt $prevLevel-.001 -or $scaleY -lt $prevY-.001 -or $scaleZ -lt $prevZ-.001)) -or
           ($f -ge 66 -and ($level -lt .9999 -or $scale -lt .999 -or $scaleY -lt .999 -or $scaleZ -lt .999)) -or
           ($f -eq 60 -and [math]::Abs($twist) -gt .01) -or
           ($f -gt 60 -and $seat -eq 0 -and [math]::Abs($twist-9.) -gt .1) -or
           ($seat -ne 0 -and [math]::Abs($twist) -gt 9.1)){throw "Disc spin, tilt or scale discontinuity f=$f"}
        $prevLevel=$level; $prevY=$scaleY; $prevZ=$scaleZ
        if([math]::Abs((DiscDistance $at $points[$f].hub)-$cm) -gt .001 -or
           [math]::Abs((DiscDistance $xy $points[$f].xy)-$px) -gt .003 -or
           [math]::Abs((DiscDepth $f $at $xy)-$depth) -gt .003 -or
           $depth -lt 10 -or $width -lt 10 -or $height -lt 5 -or $scale -le 0 -or $scale -gt 1.001 -or
           [math]::Abs($xy[0])+$width -gt 640 -or [math]::Abs($xy[1])+$height -gt 360){
            throw "Unverified disc path or visibility f=$f"
        }
        if($f -eq 60){
            $object=$currentObject; $part=$currentPart
            $diameter=[Math]::Max($width,$height)
            if($seated[0] -cnotmatch "REEL seatedDisc f=60 engine=$($clock+60) id=$id part=$part span=($n),($n)\s*$" -or
               [math]::Abs([double]$Matches[1]-$heldWidth) -gt .01 -or [math]::Abs([double]$Matches[2]-$heldHeight) -gt .01 -or
               [math]::Abs($width-$heldWidth) -gt [math]::Max(2.,.05*$heldWidth) -or
               [math]::Abs($height-$heldHeight) -gt [math]::Max(2.,.05*$heldHeight)){
                throw "Disc changes size on release, held $heldWidth x $heldHeight px, free $width x $height px"
            }
            # EXIT samples the cached view before recoil. The two late
            # measurements below must agree with the final f60 camera.
            $cachedDepth=DiscDepth 59 $points[59].hub $points[59].xy
            if($part -eq $object -or $seat -ne 0 -or $diameter -lt 20 -or $cm -gt .4 -or $px -gt 4 -or
               $exit[0] -cnotmatch "EXIT mesh view=owner form=Translocator alt=0 id=$object engine=$($clock+$f) visible=1 scale=($n) depth=($n) gap=($n)\s*$" -or
               [math]::Abs([double]$Matches[1]-$scale) -gt .00001 -or [math]::Abs([double]$Matches[2]-$cachedDepth) -gt .003 -or [double]$Matches[3] -gt .4 -or
               $barrel[0] -cnotmatch "REEL barrel f=$f mesh=SM_Translocator158 id=$object gapCm=($n) gapPx=($n) depth=($n) focal=($n) scale=($n) engine=$($clock+$f) socket=1\s*$" -or
               [math]::Abs([double]$Matches[1]-$cm) -gt .001 -or [math]::Abs([double]$Matches[2]-$px) -gt .003 -or
               [math]::Abs([double]$Matches[3]-$depth) -gt .001 -or [math]::Abs([double]$Matches[4]-$focal) -gt .01 -or
               [math]::Abs([double]$Matches[5]-$scale) -gt .00001){throw 'Translocator did not exit at the held disc hub'}
        }else{
            $step=DiscDistance $last $at
            $turn=($yaw-$prevYaw+540.)%360.-180.
            if($currentObject -ne $object -or $currentPart -ne $part -or $scale -lt $prevScale-.001 -or
               $step -gt 40. -or [Math]::Abs($turn) -gt 25. -or ($land -and ($step -gt .01 -or [Math]::Abs($turn) -gt .01)) -or
               (!$land -and $seat -eq 0 -and ($step -lt 1 -or ($f -gt 66 -and [Math]::Abs($turn-9.) -gt .1))) -or
               ($seat -ne 0 -and [Math]::Abs($turn) -gt 9.1)){throw "Disc swapped, stalled or snapped f=$f"}
        }
        if($seat -ne 0){
            if(!$land){$land=$f; $landing=$at; $entry=$last}
            if($scale -ne 1 -or $seat -ne .5 -or $floor -lt 0 -or $floor -gt .1 -or
               (DiscDistance $landing $at) -gt .01){throw "Beacon moved, floated or clipped f=$f"}
        }elseif($land -or $floor -ne -1){throw "Unexpected beacon state f=$f"}
        $last=$at; $prevYaw=$yaw; $prevScale=$scale
    }
    if($land -lt 66 -or $land -gt 104 -or $warps[0] -cnotmatch "REEL discWarp f=144 engine=$($clock+144) id=$id from=($v) to=($v)\s*$"){throw 'Missing planted beacon or warp'}
    $from=[double[]]($Matches[1] -split ','); $to=[double[]]($Matches[2] -split ',')
    $start=$from.Clone(); $start[2]+=66.
    $end=$to.Clone(); $end[2]+=66.
    if($travel -lt 100. -or [math]::Abs((DiscDistance $from $to)-$travel) -gt .051 -or
       (DiscDistance $start $Eyes[143]) -gt .01 -or (DiscDistance $end $Eyes[144]) -gt .01 -or
       (DiscDistance $to[0..1] $landing[0..1]) -gt .01 -or [math]::Abs($to[2]-$landing[2]-92.5) -gt .01){
        throw 'Camera or player did not teleport to the measured disc'
    }
    # Landing and recall use the proxy/support point and actor position,
    # respectively. Other players can also emit utility pulses in this match.
    $contact=$landing.Clone(); $contact[2]+=.5
    foreach($alt in 0,1){
        if($alt){$a=$start; $b=$to; $pulseFrame=144}else{$a=$entry; $b=$contact; $pulseFrame=$land}
        $tick=($clock+$pulseFrame)%1000
        $d=DiscDistance $a $b
        foreach($kind in 'SEND style=11','RECV action=translocator type=utility style=11'){
            $valid=0
            $flags=if($kind.StartsWith('SEND')){'dedicated=0 cloud=[01]'}else{'reduced=0'}
            $tail=if($kind.StartsWith('SEND')){''}else{' posed=1'}
            foreach($row in $lines -cmatch "\[\s*$tick\]LogTemp: Display: PULSE_$kind alt=$alt "){
                if($row -cmatch "distance=($n) contact=1 $flags xyz=($v),($v)$tail\s*$" -and
                   [math]::Abs([double]$Matches[1]-$d) -le .051 -and
                   (DiscDistance $a ($Matches[2] -split ',')) -lt .01 -and (DiscDistance $b ($Matches[3] -split ',')) -lt .01){++$valid}
            }
            if($valid -ne 1){throw "Wrong Translocator pulse $kind alt=$alt"}
        }
    }
    " translocator owner=$actor disc=$id launchPx=$diameter landed=$land travelCm=$travel maxGripCm=$maxGrip"
}

function Measure-HammerSurface([string]$Log,[int]$Life,[bool]$Sweep,[switch]$Live){
    $lines=Get-Content -LiteralPath $Log
    $bots=@($lines -cmatch 'TEAMAI start ')
    $dodge=@($lines -cmatch 'REEL hammerDodge ')
    $edges=if($Sweep){'149 right=1 jump=0','262 right=0 jump=0'}else{
        '127 right=1 jump=0','206 right=1 jump=1','211 right=1 jump=0','238 right=0 jump=0'
    }
    if($bots.Count -ne 1 -or $bots[0] -cnotmatch 'TEAMAI start map=(Spillway|PumpHouse) mode=DM bots=1 ' -or
       $dodge.Count -ne $edges.Count){throw 'Expected one live opponent and a held strafe after contact'}
    for($i=0;$i -lt $edges.Count;++$i){
        if($dodge[$i] -cnotmatch "REEL hammerDodge f=$($edges[$i])\s*$"){throw 'Incorrect Hammer strafe or jump input'}
    }
    $views=@($lines -cmatch 'REEL hammerView ')
    $shots=@($lines -cmatch 'REEL shot ')
    $contacts=@($lines -cmatch 'REEL hammerContact ')
    $marks=@($lines -cmatch 'REEL hammerMark ')
    $grips=@($lines -cmatch 'OWNER_GRIP ')
    $summary=@($lines -cmatch 'HAMMER_GRIP_STUDY ')
    $armed=@($lines -cmatch 'REEL armed ')
    $counts=Get-RecordedGrip $Log -Live:$Live -FirstExport 'OwnerGrip-035.json'
    $period=if($Sweep){22.8}else{28.8}
    $reach=if($Sweep){260}else{220}
    $expected=[int][math]::Ceiling(140./$period)
    if($views.Count -ne 270 -or $grips.Count -ne 270 -or $shots.Count -ne $expected -or !$contacts.Count -or
       $armed.Count -ne 1 -or $armed[0] -cnotmatch "REEL armed f=0 life=$Life granted=0\s*$" -or
       $summary.Count -ne 1 -or $summary[0] -cnotmatch 'HAMMER_GRIP_STUDY samples=270 blocked=0 dumps=5\s*$' -or
       ($lines -cmatch 'REEL refill |EXIT mesh view=owner |REEL (barrel|beam|approach) ')){throw 'Incomplete Hammer starter, contacts or grips'}
    $casts=@{}
    for($i=0;$i -lt $shots.Count;++$i){
        if($shots[$i] -cnotmatch "REEL shot f=(\d+) key=10 slot=9 display=9 life=$Life held=1 heavy=$([int]$Sweep) valid=1\s*$"){throw 'Invalid Hammer strike'}
        $f=[int]$Matches[1]
        if((!$i -and $f -ne 60) -or $f -ge 200 -or [math]::Abs($f-60-$period*$i) -gt 1.01){throw "Wrong Hammer cadence f=$f"}
        $casts.Add($f,0)
    }
    $n='-?\d+\.\d+'
    $v="$n,$n,$n"
    $maps='2048,2048,2048,2048'
    $pattern="REEL hammerView f=(\d+) engine=(\d+) life=$Life round=(\d+) shell=$maps head=$maps tipCm=($n) x=($n) y=($n) signal=($v) lmb=([01]) rmb=([01]) hp=[1-9]\d*\s*$"
    $last=-100
    $maxError=$maxRight=$maxLeft=0.
    $cycles=0
    $tips=@{}
    $screen=@{}
    for($f=30;$f -lt 300;++$f){
        if($views[$f-30] -cnotmatch $pattern){throw "Missing Hammer head, shell maps or signal f=$f"}
        if($f -eq 30){$clock=[long]$Matches[2]-30; $round=$Matches[3]}
        $held=$f -ge 60 -and $f -lt 200
        if([int]$Matches[1] -ne $f -or [long]$Matches[2] -ne $clock+$f -or $round -ne $Matches[3] -or
           [math]::Abs([double]$Matches[5]) -ge 640 -or [math]::Abs([double]$Matches[6]) -ge 360 -or
           [int]$Matches[8] -ne [int]($held -and !$Sweep) -or [int]$Matches[9] -ne [int]($held -and $Sweep)){
            throw "Wrong Hammer view or held input f=$f"
        }
        $tips[$f]=[double]$Matches[4]
        $screen[$f]=[double[]]@($Matches[5],$Matches[6])
        # At 1280x720 keep the pad center at least 100 px down and right
        # of aim by radial distance. The rim can come closer.
        $xy=$screen[$f]
        if($xy[0] -le 0 -or $xy[1] -le 0 -or $xy[0]*$xy[0]+$xy[1]*$xy[1] -lt 10000){
            throw "Hammer face crossed the aim lane f=$f"
        }
        $band=[double[]]($Matches[7] -split ',')
        if($casts.ContainsKey($f)){$last=$f}
        # Both inputs deliver an immediate strike. The physical piston then
        # compresses and returns over .36 s, independently of cooldown.
        $age=($f-$last+1)/21.6
        $push=[math]::Min(1.,$age/.27)
        $back=[math]::Min(1.,[math]::Max(0.,($age-.34)/.66))
        $tip=42.-7.8*($push*$push*(3.-2.*$push)-$back*$back*(3.-2.*$back))
        $maxError=[math]::Max($maxError,[Math]::Abs($tips[$f]-$tip))
        if($maxError -gt .01){throw "Wrong Hammer face position f=$f expected=$tip actual=$($tips[$f])"}
        if($f-$last -eq 21){++$cycles}
        # Gain includes a slow idle oscillation. Both modes still peak on
        # the accepted strike and settle during each piston return.
        $elapsed=$f-$last
        if($band[0] -lt 1.7 -or $band[0] -gt 15. -or [math]::Abs($band[1]-.28315*$band[0]) -gt .001 -or
           [math]::Abs($band[2]-.0185*$band[0]) -gt .001 -or (!$elapsed -and $band[0] -lt 8.) -or
           ($elapsed -ge 1 -and $elapsed -le 12 -and $band[0] -ge $previousGain) -or
           ($elapsed -ge 12 -and $band[0] -gt 3.8) -or
           (($f -lt 60 -or $f -ge 245) -and ($band[0] -lt 2.5 -or $band[0] -gt 3.))){
            throw "Wrong Hammer charge ring f=$f"
        }
        $previousGain=$band[0]
        if($grips[$f-30] -cnotmatch "OWNER_GRIP f=$f frame=$($clock+$f) rotor=10408 right=$($counts.right.faces) left=$($counts.left.faces) rGapCm=($n) lGapCm=($n) rHits=0 lHits=0 rFixedCm=($n) lFixedCm=($n) rFixedHits=0 lFixedHits=0\s*$" -or
           [double]$Matches[1] -le 0 -or [double]$Matches[2] -le 0 -or [double]$Matches[1] -gt 1. -or [double]$Matches[2] -gt 1. -or
           [double]$Matches[3] -le 0 -or [double]$Matches[4] -le 0){throw "Invalid Hammer hand clearance f=$f"}
        $maxRight=[math]::Max($maxRight,[double]$Matches[3])
        $maxLeft=[math]::Max($maxLeft,[double]$Matches[4])
        if($maxRight -ge .5 -or $maxLeft -ge .5){throw "Unseated Hammer hands f=$f"}
    }
    if($cycles -ne $expected){throw 'Incomplete Hammer piston cycles'}
    # Reproject the moving face from the five posed readbacks. The fixed
    # 42 cm socket alone cannot establish that the head actually traveled.
    foreach($f in 35,60,65,74,82){
        $path=Join-Path (Split-Path -Parent $Log) ('OwnerGrip-{0:D3}.json' -f $f)
        $study=Get-Content -LiteralPath $path -Raw -ErrorAction Stop | ConvertFrom-Json -ErrorAction Stop
        if($study.frame -ne $f -or $study.engine -ne $clock+$f -or $study.mesh -cne 'SM_ImpactHammer158' -or
           $study.body.v.Count -ne 16368 -or $study.rotor.v.Count -ne 7400 -or
           $study.right.v.Count -ne $counts.right.vertices -or $study.left.v.Count -ne $counts.left.vertices -or
           $study.body.f.Count -ne 21124 -or $study.rotor.f.Count -ne 10408 -or
           $study.right.f.Count -ne $counts.right.faces -or $study.left.f.Count -ne $counts.left.faces -or
           $null -eq $study.pistonCm -or [Math]::Abs(42.+$study.pistonCm-$tips[$f]) -gt .001){
            throw "Incorrect Hammer grip assembly or travel in $path"
        }
        foreach($side in 'right','left'){Assert-RosterHand $study.$side $side $counts[$side] $path}
        $front=[double]::NegativeInfinity
        foreach($vertex in $study.rotor.v){$front=[math]::Max($front,[double]$vertex[0])}
        if([math]::Abs($front-$tips[$f]) -gt .001 -or $study.camera.Count -ne 4 -or
           $study.fov -lt 80 -or $study.fov -gt 125){throw "Invalid sampled Hammer head f=$f"}
        $point=[double[]]@(0.,0.,0.)
        foreach($i in 0..2){
            $origin=$study.camera[0][$i]
            $point[$i]=$origin+$front*($study.camera[1][$i]-$origin)
        }
        if($point[0] -le 10.){throw "Hammer face behind camera f=$f"}
        $scale=640./([math]::Tan([Math]::PI*$study.fov/360.)*$point[0])
        if([math]::Abs($point[1]*$scale-$screen[$f][0]) -gt .01 -or
           [math]::Abs(-$point[2]*$scale-$screen[$f][1]) -gt .01){throw "Mismatched Hammer projection f=$f"}
    }
    # Owner sends are synchronous on the solo authority. Other players may
    # hit the same target during this tick, so match the actual contact point.
    $events=@($lines -cmatch 'REEL ownerRay |PULSE_(SEND|RECV|DROP) ')
    $hits=@{}
    for($i=0;$i -lt $events.Count;++$i){
        if($events[$i] -cnotmatch 'REEL ownerRay '){continue}
        if($events[$i] -cnotmatch 'REEL ownerRay f=(\d+) engine=(\d+)\s*$'){throw 'Malformed Hammer owner marker'}
        $f=[int]$Matches[1]
        if(!$casts.ContainsKey($f) -or $casts[$f] -ne 0 -or [long]$Matches[2] -ne $clock+$f -or $i+2 -ge $events.Count -or
           $events[$i+1] -cnotmatch "PULSE_SEND style=9 alt=$([int]$Sweep) distance=($n) contact=([01]) dedicated=0 cloud=[01] xyz=($v,$v)\s*$"){
            throw "Missing or extra Hammer owner event f=$f"
        }
        $distance=$Matches[1]; $hit=$Matches[2]; $xyz=$Matches[3]
        if($events[$i+2] -cnotmatch "PULSE_RECV action=impacthammer type=contact style=9 alt=$([int]$Sweep) distance=$([regex]::Escape($distance)) contact=$hit reduced=0 xyz=$([regex]::Escape($xyz)) posed=1\s*$"){
            throw "Missing Hammer contact or stray firearm event f=$f"
        }
        $ray=[double[]]($xyz -split ',')
        $sq=0.
        foreach($j in 0..2){$sq+=[Math]::Pow($ray[$j+3]-$ray[$j],2)}
        $range=[Math]::Sqrt($sq)
        if($range -lt 1 -or $range -gt $reach+.03 -or [Math]::Abs($range-[double]$distance) -gt .07 -or
           ($hit -eq '0' -and [math]::Abs($range-$reach) -gt .03)){throw "Invalid Hammer sweep length f=$f"}
        ++$casts[$f]
        if($hit -eq '0'){continue}
        $hits.Add($f,@{range=$range;vertical=[Math]::Abs($ray[5]-$ray[2]);ray=$ray})
        foreach($age in 1..3){
            $frame=$f+$age-1
            $matched=0
            foreach($mark in $marks){
                if($mark -cnotmatch "REEL hammerMark f=$frame engine=$($clock+$frame) hit=($v) width=($n)\s*$"){continue}
                $point=[double[]]($Matches[1] -split ',')
                if([math]::Abs([double]$Matches[2]-2.1*(1.-.42*$age/(60.*.065))) -gt .001){continue}
                $error=0.
                foreach($j in 0..2){$error+=[math]::Pow($point[$j]-$ray[$j+3],2)}
                if($error -lt .02*.02){++$matched}
            }
            if($matched -ne 1){throw "Missing or duplicate Hammer compression mark f=$frame"}
        }
    }
    if($casts.Values -contains 0){throw 'Missing owner Hammer strike'}
    # A miss must not mint an extra floating compression mark. Allow the
    # opponent's real contacts too, including partial marks at take edges.
    $received=@($events -cmatch 'PULSE_RECV action=impacthammer type=contact style=9 alt=[01] distance=\S+ contact=1 ')
    if($marks.Count -gt 3*$received.Count){throw 'Orphan Hammer compression mark'}
    # One fresh unarmored runner on a flat approach. Around sweeps between
    # actor centers, whereas its marked ray ends on the 34 cm radius capsule.
    $damage=if($Sweep){35}else{110}
    foreach($contact in $contacts){
        if($contact -cnotmatch "REEL hammerContact f=(\d+) life=$Life subject=[1-9]\d* target=\S+ rangeMm=(\d+) base=$damage before=(\d+) after=(\d+)\s*$"){
            throw 'Malformed Hammer contact callback'
        }
        $f=[int]$Matches[1]
        if(!$hits.ContainsKey($f) -or $hits[$f].vertical -gt .02 -or
           [Math]::Abs(.1*[int]$Matches[2]-$hits[$f].range-34.) -gt .07){
            throw "Hammer marker does not match target capsule f=$f"
        }
        if([int]$Matches[4] -ne [Math]::Max(0,[int]$Matches[3]-$damage)){
            throw "Hammer damage does not match unarmored target f=$f"
        }
        # Around starts at actor center for a confirmed pawn contact. A miss
        # or wall strike uses the eye trace and does not enter this check.
        $surface=@($lines -cmatch "REEL surface f=$f ")
        if($surface.Count -ne 1 -or $surface[0] -cnotmatch " eye=X=($n) Y=($n) Z=($n) fov=" -or
           [math]::Abs([double]$Matches[1]-$hits[$f].ray[0]) -gt .01 -or
           [math]::Abs([double]$Matches[2]-$hits[$f].ray[1]) -gt .01 -or
           [math]::Abs([double]$Matches[3]-66.-$hits[$f].ray[2]) -gt .01){
            throw "Hammer contact did not start at the owner's center f=$f"
        }
    }
    " strikes=$expected contacts=$($contacts.Count) markedHits=$($hits.Count) cycles=$cycles maxPistonErrorCm=$maxError gripSamples=270 dumps=5 maxRightCm=$maxRight maxLeftCm=$maxLeft"
}

function Measure-FluxSurface([string[]]$Lines,[int]$Life){
    # The contact callback in Assert-FocusedReel proves the watched HP loss.
    # Independently test the physical index, including accepted misses.
    $views=@($Lines -cmatch 'REEL fluxView ')
    $shots=@($Lines -cmatch 'REEL shot ')
    $arcs=@($Lines -cmatch 'REEL fluxArc ')
    $events=@($Lines -cmatch 'REEL ownerRay |PULSE_(SEND|RECV|DROP) ')
    $contacts=@($Lines -cmatch 'REEL fluxContact ')
    $grips=@($Lines -cmatch 'FLUX_GRIP ')
    $handles=@($Lines -cmatch 'FLUX_HANDLE ')
    $summary=@($Lines -cmatch 'FLUX_GRIP_STUDY ')
    $sizes=Get-RosterGripSizes $grips[0]
    if($grips.Count -ne 270 -or $handles.Count -ne 270 -or $summary.Count -ne 1 -or
       $summary[0] -cnotmatch 'FLUX_GRIP_STUDY samples=270 blocked=0 dumps=5\s*$'){throw 'Incomplete or obstructed Flux grip study'}
    if($views.Count -ne 270 -or $shots.Count -ne 7 -or !$contacts.Count){throw 'Incomplete Flux primary, pose or contact evidence'}
    $n='-?\d+\.\d+'
    $v="$n,$n,$n"
    $maps='2048,2048,2048,2048'
    $pattern="REEL fluxView f=(\d+) engine=(\d+) life=$Life round=(\d+) grip=SK_(\w+)_R shell=$maps wheel=$maps angle=($n) pivot=($n) x=($n) y=($n) signal=($n) lmb=([01]) rmb=0 hp=([1-9]\d*)\s*$"
    $casts=@{}
    $index=0
    foreach($shot in $shots){
        if($shot -cnotmatch "REEL shot f=(\d+) key=4 slot=3 display=3 life=$Life held=1 heavy=0 valid=1\s*$"){throw 'Invalid Flux trigger'}
        $f=[int]$Matches[1]
        if((!$index -and $f -ne 60) -or [math]::Abs($f-60-$index*21.6) -gt 1.01){throw "Wrong Flux cadence f=$f"}
        $casts.Add($f,0)
        ++$index
    }
    $turns=0
    $peakError=0.
    $minRotor=$minGuard=1.e6
    $maxHandle=0.
    for($f=30;$f -lt 300;++$f){
        if($views[$f-30] -cnotmatch $pattern){throw "Missing Flux grip, 2K maps or primary inputs f=$f"}
        if($f -eq 30){$clock=[long]$Matches[2]-30; $round=$Matches[3]; $actor=$Matches[4]}
        if([int]$Matches[1] -ne $f -or [long]$Matches[2] -ne $clock+$f -or $Matches[3] -ne $round -or
           $Matches[4] -cne $actor -or [double]$Matches[6] -lt 0 -or [double]$Matches[6] -gt .01 -or
           [double]$Matches[7] -le 0 -or [double]$Matches[7] -ge 640 -or [math]::Abs([double]$Matches[8]) -ge 360 -or
           [int]$Matches[10] -ne [int]($f -ge 60 -and $f -lt 200)){
            throw "Wrong Flux actor, axle, framing or input f=$f"
        }
        if($casts.ContainsKey($f)){$start=$f;++$turns}
        $expected=0.
        if($turns){
            # A 340 ms turn covers 120 degrees, with a 16% coast to rest.
            $age=[math]::Min(1.,($f-$start+1)/20.4)
            $tail=[math]::Max(0.,($age-.84)/.16)
            $expected=120.*($turns-1+($age-.08*$tail*$tail)/.92)
            # The first-person trim combines the wheel pulse with pose glow:
            # normalized 360 ms refill, 85 ms trigger, idle drift, hit feedback
            # and at most one tick of retained cadence credit.
            $ticks=$f-$start
            $refill=[math]::Min(1.,$ticks/21.6)
            $glow=.75+1.44*$refill+4.*[math]::Max(0.,1.-$ticks/5.1)
            # Feedback() sets Confirm to .22 s. Advance() normalizes over .17 s.
            $feedback=1.7*[math]::Max(0.,[math]::Min(1.,(.22-$ticks/60.)/.17))
            $credit=1.44*([math]::Min(1.,($ticks+1)/21.6)-$refill)
            $level=([double]$Matches[9]/1.79513-5.4*(1.-$age)*(1.-$age))/1.24
            if($level -lt $glow-.161 -or $level -gt $glow+.161+$feedback+$credit){throw "Wrong Flux index signal f=$f"}
        }
        $errorDeg=[math]::Abs([math]::IEEERemainder([double]$Matches[5]-$expected,360.))
        if($errorDeg -gt .1){throw "Wrong Flux angle or recovery f=$f error=$errorDeg"}
        $peakError=[math]::Max($peakError,$errorDeg)
        if($actor -cnotin $sizes.Keys -or $grips[$f-30] -cnotmatch
           "FLUX_GRIP f=$f engine=$($clock+$f) hand=SK_$($actor)_R faces=$($sizes[$actor][0]) rotorCm=($n) guardCm=($n) rotorHits=0 guardHits=0\s*$" -or
           [double]$Matches[1] -le 0 -or [double]$Matches[2] -le 0){throw "Missing or obstructed Flux grip f=$f"}
        $minRotor=[math]::Min($minRotor,[double]$Matches[1])
        $minGuard=[math]::Min($minGuard,[double]$Matches[2])
        if($handles[$f-30] -cnotmatch "FLUX_HANDLE f=$f gapCm=($n)\s*$" -or
           [double]$Matches[1] -le 0 -or [double]$Matches[1] -gt .25){throw "Unseated Flux handle f=$f"}
        $maxHandle=[math]::Max($maxHandle,[double]$Matches[1])
    }
    # A single swing can reach several opponents. Require a real registered
    # cyan contact arc for each owner send, without counting other shooters.
    $paths=0
    $ownerHits=@{}
    for($i=0;$i -lt $events.Count;++$i){
        if($events[$i] -cnotmatch 'REEL ownerRay '){continue}
        if($events[$i] -cnotmatch 'REEL ownerRay f=(\d+) engine=(\d+)\s*$'){throw 'Malformed Flux owner marker'}
        $f=[int]$Matches[1]
        if(!$casts.ContainsKey($f) -or [long]$Matches[2] -ne $clock+$f -or $i+2 -ge $events.Count -or
           $events[$i+1] -cnotmatch "PULSE_SEND style=3 alt=0 distance=($n) contact=([01]) dedicated=0 cloud=[01] xyz=($v,$v)\s*$"){
            throw "Missing Flux owner event f=$f"
        }
        $distance=$Matches[1]; $hit=$Matches[2]; $path=$Matches[3]
        if($events[$i+2] -cnotmatch "PULSE_RECV action=orbit type=contact style=3 alt=0 distance=$([regex]::Escape($distance)) contact=$hit reduced=0 xyz=$([regex]::Escape($path)) posed=1\s*$"){
            throw "Missing contact or stray firearm event f=$f"
        }
        $ray=[double[]]($path -split ',')
        $sq=0.
        for($a=0;$a -lt 3;++$a){$sq+=[math]::Pow($ray[$a+3]-$ray[$a],2)}
        $range=[math]::Sqrt($sq)
        if($range -lt 1 -or $range -gt 220.03 -or [math]::Abs($range-[double]$distance) -gt .07){throw "Invalid Flux event range f=$f"}
        $reach=[math]::Min(135.,$range)
        $span=[math]::Min(38.,.34*$reach)
        $matched=$false
        foreach($frame in $f,($f+1)){
            foreach($arc in $arcs){
                if($arc -cnotmatch "REEL fluxArc f=$frame engine=$($clock+$frame) at=($v) size=($n),($n)\s*$"){continue}
                $point=[double[]]($Matches[1] -split ',')
                # Recover time from the measured taper. Compare the forward
                # and transverse components of the actual curved sweep.
                $size=[double]$Matches[3]/3.
                $t=(1.-$size)/.42
                if($t -lt -.001 -or $t -gt 1.001 -or [math]::Abs([double]$Matches[2]-.90*$span*$size) -gt .03){continue}
                $along=$sq=0.
                for($a=0;$a -lt 3;++$a){
                    $delta=$point[$a]-$ray[$a]
                    $along+=$delta*($ray[$a+3]-$ray[$a])/$range
                    $sq+=$delta*$delta
                }
                $bend=4.*$t*(1.-$t)
                $radial=$span*[math]::Sqrt([math]::Pow(2.*$t-1.,2)+[math]::Pow(.24*$bend,2))
                if([math]::Abs($along-.73*$reach-.85*$span*$bend) -lt .1 -and
                   [math]::Abs([math]::Sqrt([math]::Max(0.,$sq-$along*$along))-$radial) -lt .1){$matched=$true;break}
            }
            if($matched){break}
        }
        if(!$matched){throw "Missing registered Flux sweep f=$f"}
        if($hit -eq '1'){$ownerHits[$f]=$true}
        ++$paths
        ++$casts[$f]
    }
    if($casts.Values -contains 0){throw 'Missing owner sweep on accepted Flux swing'}
    # Watched damage must have a matching owner hit. Other opponents can
    # also be struck, so an owner hit need not have a watched callback.
    foreach($contact in $contacts){
        if($contact -cnotmatch "REEL fluxContact f=(\d+) life=$Life "){throw 'Malformed Flux contact callback'}
        $f=[int]$Matches[1]
        if(!$ownerHits.ContainsKey($f)){throw "Missing owner hit for watched Flux contact f=$f"}
    }
    " actor=$actor turns=$turns contacts=$($contacts.Count) ownerSweeps=$paths maxAngleError=$peakError gripSamples=270 dumps=5 minRotorCm=$minRotor minGuardCm=$minGuard maxHandleCm=$maxHandle"
}

# The rendered accessory must be the same live pose as the one in the contact
# log. The five dumps include rest, onset, both working strokes and recovery.
function Assert-ServicePoses([string]$Log,[long]$Clock,[double]$Fov,[hashtable]$Tips,[hashtable]$Counts,[hashtable]$Spec){
    $folder=Split-Path -Parent $Log
    if(@(Get-ChildItem -LiteralPath $folder -Filter 'OwnerGrip-*.json' -File).Count -ne 5){throw 'Expected five service poses'}
    $focal=640./[math]::Tan([math]::PI*$Fov/360.)
    foreach($f in 35,60,67,151,299){
        $path=Join-Path $folder ('OwnerGrip-{0:D3}.json' -f $f)
        $s=Get-Content -LiteralPath $path -Raw -ErrorAction Stop | ConvertFrom-Json -ErrorAction Stop
        $pose=$Tips[$f]
        if($s.frame -ne $f -or $s.engine -ne $Clock+$f -or $s.mesh -cne $Spec.mesh -or $s.units -cne 'UE collector cm' -or
           $s.body.f.Count -ne $Spec.body -or $s.rotor.f.Count -ne $Spec.rotor -or
           $s.body.v.Count -ne $Spec.vertices -or $s.rotor.v.Count -ne $Spec.moving -or
           $s.camera.Count -ne 4 -or $s.fov -ne $Fov -or $s.muzzle.Count -ne 3 -or
           (!$Counts.left -and $s.PSObject.Properties['left'])){throw "Invalid service geometry in $path"}
        foreach($side in $Counts.Keys){Assert-RosterHand $s.$side $side $Counts[$side] $path}
        foreach($p in $s.camera){
            if($p.Count -ne 3){throw "Missing camera basis in $path"}
            foreach($v in $p){if($v -isnot [ValueType] -or !([math]::Abs([double]$v) -lt 1000)){throw "Bad camera in $path"}}
        }
        $pt=[double[]]$s.camera[0].Clone()
        foreach($i in 0..2){
            if($s.muzzle[$i] -isnot [ValueType] -or [math]::Abs($s.muzzle[$i]-$Spec.tip[$i]) -gt .001){throw "Wrong service socket in $path"}
            foreach($j in 0..2){$pt[$j]+=$s.muzzle[$i]*($s.camera[$i+1][$j]-$s.camera[0][$j])}
        }
        if($pt[0] -le 10 -or [math]::Abs($pt[0]-$pose.depth) -gt .01 -or
           [math]::Abs($pt[1]*$focal/$pt[0]-$pose.xy[0]) -gt .01 -or
           [math]::Abs(-$pt[2]*$focal/$pt[0]-$pose.xy[1]) -gt .01){throw "Incorrect projected service socket in $path"}
        # Authored rest envelope in collector centimetres. The jaw descends,
        # while the plunger and slide both travel towards the owner.
        $lo=1e5; $hi=-1e5
        foreach($v in $s.rotor.v){
            if($v.Count -ne 3){throw "Missing action coordinates in $path"}
            $a=[double]$v[$Spec.axis]
            if($a -lt $lo){$lo=$a}
            if($a -gt $hi){$hi=$a}
        }
        if([math]::Abs($lo+$pose.motion-$Spec.lo) -gt .003 -or [math]::Abs($hi+$pose.motion-$Spec.hi) -gt .003){
            throw "Incorrect service stroke or mount in $path"
        }
    }
}

function Measure-ServiceSurface([string]$Log,[int]$Life,[hashtable]$Eyes,[double]$Fov,[string]$Arena,[string]$Item,[switch]$Live){
    $spec=switch -CaseSensitive ($Item){
        Wrench     {@{key=9; slot=10; body=21428; rotor=2512; vertices=19373; moving=2228; tip=@(32.,0.,0.);  axis=2; lo=-9.01685; hi=-3.9475; stroke=1.7; period=.37}}
        Injector   {@{key=3; slot=13; body=31480; rotor=3072; vertices=26789; moving=2193; tip=@(43.,0.,1.15);axis=0; lo=6.589; hi=10.227; stroke=3.3; period=.21}}
        RailPistol {@{key=9; slot=8; body=29544; rotor=4800; vertices=25204; moving=3840; tip=@(27.,0.,1.2);  axis=0; lo=14.116; hi=17.712; stroke=2.4; period=.235}}
        default    {throw 'Unknown service item'}
    }
    $spec.mesh="SM_$($Item)158"
    $rail=$Item -eq 'RailPistol'
    $medic=$Item -eq 'Injector'
    $label=$Item.ToUpperInvariant()
    $lines=Get-Content -LiteralPath $Log
    $views=@($lines -cmatch 'REEL service ')
    $grips=@($lines -cmatch 'OWNER_GRIP ')
    $summary=@($lines -cmatch '_GRIP_STUDY ')
    $rays=@($lines -cmatch 'REEL serviceRay ')
    $aims=@($lines -cmatch 'REEL serviceAim ')
    $shots=@($lines -cmatch 'REEL shot ')
    if($Life -le 0 -or $Eyes.Count -ne 270 -or $views.Count -ne 270 -or $grips.Count -ne 270 -or $shots.Count -ne 2 -or
       $summary.Count -ne 1 -or $summary[0] -cnotmatch "$($label)_GRIP_STUDY samples=270 blocked=0 dumps=5\s*$" -or
       @($lines -cmatch "REEL focus key=$($spec.key) weapon=$label sustain=0\s*$").Count -ne 1 -or
       @($lines -cmatch "REEL focusEnd key=$($spec.key) accepted=2 stray=0\s*$").Count -ne 1 -or
       @($lines -cmatch "REEL armed f=0 life=$Life granted=0\s*$").Count -ne 1 -or
       ($lines -cmatch 'TEAMAI start |REEL (refill|beam|approach|death) ')){throw "Incomplete $Item service match on $Arena"}
    if(($Live -or $rail -or $aims.Count) -and $aims.Count -ne 2){throw "Missing $Item target traces"}
    foreach($i in 0,1){
        $f=60+$i*84
        if($aims.Count){
            $pos='X=(-?\d+\.\d+) Y=(-?\d+\.\d+) Z=(-?\d+\.\d+)'
            if($aims[$i] -cnotmatch "REEL serviceAim f=$f eye=$pos target=$pos direct=1 blocker=(\w+)\s*$" -or
               $Matches[7] -eq 'None' -or ($i -and $blocker -ne $Matches[7])){
                throw "Missing direct $Item aim f=$f"
            }
            $blocker=$Matches[7]
            $rangeSq=0.
            foreach($j in 0..2){
                # The diagnostic trace starts at GetPawnViewLocation, two
                # centimetres below the in-game camera and actual firing ray.
                $src=[double]$Matches[($j+1)]
                if([math]::Abs($src-$Eyes[$f][$j]+2*[int]($j -eq 2)) -gt .2){throw "Wrong $Item aim origin f=$f"}
                $rangeSq+=[math]::Pow($src-[double]$Matches[($j+4)],2.)
            }
            if($rangeSq -lt 10000 -or $rangeSq -gt $(if($rail){160000}else{40000})){throw "Unexpected $Item target range f=$f"}
        }
        if($shots[$i] -cnotmatch "REEL shot f=$f key=$($spec.key) slot=$($spec.slot) display=$($spec.key-1) life=$Life held=1 heavy=0 valid=1\s*$"){
            throw "Expected an accepted $Item primary at f=$f"
        }
    }
    $n='-?\d+\.\d+'
    if($medic){
        $counts=Get-RecordedGrip $Log -Live:$Live -FirstExport 'OwnerGrip-035.json'
        $grip="left=$($counts.left.faces) rGapCm=($n) lGapCm=($n) rHits=0 lHits=0 rFixedCm=($n) lFixedCm=($n) rFixedHits=0 lFixedHits=0"
    }else{
        $roster=@($lines -cmatch 'GRIP_ROSTER ')
        $sizes=if($Live){Get-RosterGripSizes}else{
            Get-RosterGripSizes $grips[0] (Join-Path (Split-Path -Parent $Log) 'OwnerGrip-035.json') -Single
        }
        if($roster.Count -ne 1 -or $roster[0] -cnotmatch 'GRIP_ROSTER right=SK_(\w+)_R\s*$' -or $Matches[1] -cnotin $sizes.Keys){
            throw "Unknown $Item roster"
        }
        $hand=$sizes[$Matches[1]]
        $counts=@{right=@{faces=$hand[0];vertices=$hand[1];dorsal=$hand[4];contact=$hand[6]}}
        $grip="rGapCm=($n) rHits=0 rFixedCm=($n) rFixedHits=0"
    }
    $maps='2048,2048,2048,2048'
    $pattern="REEL service f=(?<frame>\d+) engine=(?<tick>\d+) item=$Item owner=(?<actor>\d+) life=$Life round=(?<round>\d+) slot=$($spec.slot) "+
        "ammo=(?<ammo>\d+) reserve=(?<reserve>\d+) hp=100 shield=(?<shield>\d+) ready=(?<ready>[01]) lmb=(?<fire>[01]) rmb=0 aid=(?<aid>[01]) "+
        "maps=$maps action=$maps motion=(?<travel>$n) signal=(?<rgb>$n,$n,$n) tip=(?<tip>$n,$n,$n) xy=(?<xy>$n,$n) "+
        "target=(?<target>\d+) health=(?<health>\d+) armor=(?<armor>\d+) barrier=(?<barrier>\d+) replies=(?<replies>\d+) echo=(?<echo>\d+) "+
        "outcome=(?<outcome>\d+) pulse=(?<pulse>$n) support=(?<support>$n) socket=1 flashes=(?<flashes>[01]) rays=(?<rays>\d+) "+
        "flash=(?<flash>$n) gapCm=(?<cm>$n) gapPx=(?<px>$n)\s*$"
    function ServiceSmooth([double]$T){
        $t=[math]::Min(1.,[math]::Max(0.,$T))
        $t*$t*(3.-2.*$t)
    }
    $tips=@{}; $maxGrip=$maxFlash=0.
    $focal=640./[math]::Tan([math]::PI*$Fov/360.)
    for($f=30;$f -lt 300;++$f){
        if($views[$f-30] -cnotmatch $pattern){throw "Invalid $Item telemetry or maps f=$f"}
        $m=$Matches
        if($f -eq 30){
            $clock=[long]$m.tick-30; $actor=$m.actor; $target=$m.target; $round=$m.round
        }
        $tick=$clock+$f
        $total=[int]($f -ge 60)+[int]($f -ge 144)
        $age=if(!$total){999}elseif($total -eq 1){$f-60}else{$f-144}
        $aid=[int]($rail -and $f -ge 200)
        if([int]$m.frame -ne $f -or [long]$m.tick -ne $tick -or $m.actor -ne $actor -or $m.round -ne $round -or
           [int]$actor -le 0 -or [int]$round -le 0 -or $target -ne '10002' -or
           $m.target -ne $target -or $actor -eq $target -or [int]$m.fire -ne [int]($age -lt 4) -or
           [int]$m.aid -ne [int]($rail -and $f -in 200,201) -or [int]$m.ready -ne 1-$aid -or
           [int]$m.shield -ne 25*$aid -or [int]$m.ammo -ne [int]$rail*(16-$total) -or [int]$m.reserve -ne 64*[int]$rail -or
           [int]$m.rays -ne [int]$rail*$total){throw "Incorrect $Item clock, identity, inputs or inventory f=$f"}
        # Compare both accepted pulses with the recipient, independently of the owner's UI.
        $damage=16*$total*[int]$rail
        $health=if($medic){65+30*$total}else{150-$damage}
        $barrier=if($Item -eq 'Wrench'){[math]::Min(25,15*$total)}else{0}
        if([int]$m.health -ne $health -or [int]$m.armor -ne 100-$damage -or [int]$m.barrier -ne $barrier -or
           [int]$m.replies -ne [int](!$rail)*$total -or [int]$m.echo -ne [int](!$rail)*$total){throw "Wrong $Item recipient or feedback f=$f"}
        $u=[math]::Min(1.,($age+1)/(60.*$spec.period))
        $travel=$spec.stroke*((ServiceSmooth ($u/.27))-(ServiceSmooth (($u-.34)/.66)))
        $pulse=if($rail){0.}else{[math]::Max(0.,1.-$age/16.8)}
        $support=if($aid){[math]::Max(0.,1.-($f-200)/25.2)}else{0.}
        $outcome=if($pulse -gt 0.){5+[int]$medic}else{0}
        if([math]::Abs([double]$m.travel-$travel) -gt .001 -or [int]$m.outcome -ne $outcome -or
           [math]::Abs([double]$m.pulse-$pulse) -gt .001 -or [math]::Abs([double]$m.support-$support) -gt .001){
            throw "Incorrect $Item stroke or feedback clock f=$f"
        }
        if($rail){
            # The pistol's spring slide advances even on its first tick.
            $chamber=(1.-$u)*(1.-$u)
            # Authority applies E after the view tick. Mint starts on the next pose.
            $light=if($f -eq 200){0.}else{$support}
            $gain=(1.6-1.2*$chamber)*(1.-$light)
            $want=@((.06125*$gain+.34*$light),(.84687*$gain+3.4*$light),($gain+1.54*$light))
        }elseif($medic){
            $want=if($outcome){@(0.,1.,(1.-$pulse))}else{@(1.,0.,0.)}
        }else{
            $want=@((.82-.70*$pulse),(.34+.64*$pulse),(.042+2.438*$pulse))
        }
        $signal=[double[]]($m.rgb -split ',')
        $tip=[double[]]($m.tip -split ',')
        $xy=[double[]]($m.xy -split ',')
        $distanceSq=0.
        foreach($j in 0..2){
            if([math]::Abs($signal[$j]-$want[$j]) -gt .002){throw "Wrong $Item owner signal f=$f"}
            $delta=$tip[$j]-$Eyes[$f][$j]
            $distanceSq+=$delta*$delta
        }
        $depth=[math]::Sqrt($distanceSq/(1.+($xy[0]*$xy[0]+$xy[1]*$xy[1])/($focal*$focal)))
        if($depth -lt 10. -or $depth -gt 130. -or [math]::Abs($xy[0]) -ge 640 -or [math]::Abs($xy[1]) -ge 360){
            throw "$Item tip outside owner view f=$f"
        }
        if($f -gt 30){
            $prior=$tips[($f-1)]
            $stepSq=$pxSq=0.
            foreach($j in 0..2){$stepSq+=[math]::Pow($tip[$j]-$prior.tip[$j],2.)}
            foreach($j in 0..1){$pxSq+=[math]::Pow($xy[$j]-$prior.xy[$j],2.)}
            if($stepSq -gt 16. -or $pxSq -gt 2500.){throw "$Item socket jumped f=$f"}
        }
        if($f -eq 144 -and ([math]::Abs($xy[0]-$tips[60].xy[0]) -gt 4. -or [math]::Abs($xy[1]-$tips[60].xy[1]) -gt 4.)){
            throw "Inconsistent $Item trigger poses"
        }
        $tips[$f]=@{xy=$xy; depth=$depth; tip=$tip; motion=[double]$m.travel}
        if([int]$m.flashes){
            if(!$rail -or $age -gt 1 -or [double]$m.flash -lt 2 -or [double]$m.flash -gt 75 -or
               [double]$m.cm -lt 0 -or [double]$m.cm -gt .4 -or
               [double]$m.px -lt 0 -or [double]$m.px -gt 4){throw "Unregistered $Item flash f=$f"}
            $maxFlash=[math]::Max($maxFlash,[double]$m.px)
        }elseif(($rail -and $age -lt 2) -or [double]$m.flash -or [double]$m.cm -or [double]$m.px){
            throw "Incorrect $Item flash visibility f=$f"
        }
        if($grips[$f-30] -cnotmatch "OWNER_GRIP f=$f frame=$tick rotor=$($spec.rotor) right=$($counts.right.faces) $grip\s*$"){
            throw "Missing $Item hand clearance f=$f"
        }
        foreach($j in 1..$counts.Count){
            $fixed=[double]$Matches[($j+$counts.Count)]
            if([double]$Matches[$j] -le 0 -or $fixed -le 0 -or $fixed -gt .5){throw "Unseated $Item hand f=$f"}
            $maxGrip=[math]::Max($maxGrip,$fixed)
        }
    }
    # Match each real pulse request with its local receive, and check the
    # rebased path to contact independently from the procedural flash.
    $events=@($lines -cmatch 'REEL ownerRay |PULSE_(SEND|RECV|DRAW) ')
    if($events.Count -ne 10*[int]$rail){throw "Missing or unexpected $Item pulse events"}
    if($rail){
        foreach($i in 0,1){
            $shot=60+$i*84
            $k=5*$i
            if($events[$k] -cnotmatch "REEL ownerRay f=$shot engine=$($clock+$shot)\s*$" -or
               $events[$k+1] -cnotmatch "PULSE_SEND style=8 alt=0 distance=($n) contact=1 dedicated=0 cloud=[01] xyz=($n,$n,$n,$n,$n,$n)\s*$"){
                throw "Missing authoritative pistol contact f=$shot"
            }
            $range=$Matches[1]; $coords=$Matches[2]
            if($events[$k+2] -cnotmatch "PULSE_RECV action=railpistol type=pulse style=8 alt=0 distance=$([regex]::Escape($range)) contact=1 reduced=0 xyz=$([regex]::Escape($coords)) posed=1\s*$"){
                throw "Unmatched pistol receive f=$shot"
            }
            $xyz=[double[]]($coords -split ',')
            $sendSq=$drawSq=0.
            foreach($j in 0..2){
                if([math]::Abs($Eyes[$shot][$j]-$xyz[$j]) -gt .02){throw "Bad pistol sight f=$shot"}
                $sendSq+=[math]::Pow($xyz[$j+3]-$xyz[$j],2.)
                $drawSq+=[math]::Pow($xyz[$j+3]-$tips[$shot].tip[$j],2.)
            }
            if([math]::Abs([math]::Sqrt($sendSq)-[double]$range) -gt .07){throw "Incorrect pistol range f=$shot"}
            $tips[$shot].draw=[math]::Sqrt($drawSq)
            $tips[$shot].reach=[math]::Sqrt($sendSq)
            foreach($j in 3,4){
                if($events[$k+$j] -cnotmatch "PULSE_DRAW span=0 length=32\.00 path=($n) valid=1\s*$" -or
                   [math]::Abs([double]$Matches[1]-[math]::Sqrt($drawSq)) -gt .42){throw "Wrong posed pistol path f=$shot"}
            }
        }
    }
    # RailPistol draws two curved strands. Both must originate at the
    # barrel before travelling together. Pool identities may repeat on shot 2.
    $paths=@{}; $ranges=@{}
    foreach($line in $rays){
        if(!$rail -or $line -cnotmatch "REEL serviceRay f=(\d+) engine=(\d+) shot=(\d+) id=([1-9]\d*) gapCm=($n) gapPx=($n) travel=($n)\s*$"){
            throw "Unexpected $Item service ray"
        }
        $f=[int]$Matches[1]; $shot=[int]$Matches[3]; $id=$Matches[4]
        $cm=[double]$Matches[5]; $px=[double]$Matches[6]; $travel=[double]$Matches[7]
        if([long]$Matches[2] -ne $clock+$f -or $shot -notin 60,144 -or $f -lt $shot -or $f -ge $shot+6 -or
           $cm -lt 0 -or $px -lt 0 -or $travel -lt 0){throw "Unpaired pistol draw f=$f shot=$shot"}
        if(!$paths.ContainsKey($shot)){$paths[$shot]=@{first=$f; ids=@{}}}
        $driftSq=0.
        foreach($j in 0..2){$driftSq+=[math]::Pow($tips[$f].tip[$j]-$tips[$shot].tip[$j],2.)}
        if([math]::Abs($cm-$travel) -gt [math]::Sqrt($driftSq)+.02 -or $travel -gt $tips[$shot].draw+1. -or
           ($f -gt $shot -and ($px -lt 1. -or $px -gt 768.))){throw "Wrong pistol flight displacement f=$f"}
        if(!$ranges.ContainsKey($f)){$ranges[$f]=@()}
        $ranges[$f]+=$travel
        $path=$paths[$shot]
        if($f -eq $path.first){
            if($f -ne $shot -or $cm -gt .4 -or $px -gt 4 -or $travel -gt .4 -or $path.ids.ContainsKey($id)){
                throw "Misaligned or duplicate pistol ray f=$f"
            }
        }elseif(!$path.ids.ContainsKey($id) -or $path.ids[$id].f -ne $f-1 -or $travel -le $path.ids[$id].travel){
            throw "Broken pistol path at f=$f"
        }
        $path.ids[$id]=@{f=$f;travel=$travel}
    }
    if($rail){
        foreach($shot in 60,144){
            $path=$paths[$shot]
            $pair=@($path.ids.Values)
            if($pair.Count -ne 2 -or $pair[0].f -ne $shot+2 -or $pair[0].f -ne $pair[1].f -or
               [math]::Abs($pair[0].travel-$pair[1].travel) -gt 1.){throw "Missing paired pistol travel at f=$shot"}
            # Opposite bends cancel in the mean squared range. The wire
            # distance sets speed, the rebased muzzle sets visible length.
            $reach=$tips[$shot].reach
            $duration=[math]::Max(.042,[math]::Min(.095,.038+$reach*.000024))
            foreach($step in 1,2){
                $t=$step/(60.*$duration)
                $bend=4.*$t*(1.-$t)*[math]::Min(9.,.032*$reach)
                $want=[math]::Sqrt([math]::Pow($tips[$shot].draw*$t,2.)+$bend*$bend)
                $pair=$ranges[($shot+$step)]
                if($pair.Count -ne 2 -or [math]::Abs([math]::Sqrt(($pair[0]*$pair[0]+$pair[1]*$pair[1])*.5)-$want) -gt .05){
                    throw "Wrong pistol bend or travel at shot=$shot step=$step"
                }
            }
        }
    }
    Assert-ServicePoses $Log $clock $Fov $tips $counts $spec
    " item=$Item target=$target health=$health armor=$($m.armor) barrier=$barrier replies=$($m.replies) selfShield=$($m.shield) paths=$($paths.Count) maxFlashPx=$maxFlash gripSamples=270 dumps=5 maxGripCm=$maxGrip"
}

function Measure-ReelSurface([string]$Log,[string]$Arena,[int]$Key,[string]$Playlist='ArenaDM',[bool]$Cycle=$false,[switch]$Live,[string]$ServiceItem){
    # Assert-FocusedReel already checks the actual button, weapon and accepted shot sequence.
    $mesh=if($Key -in 1..9){@('SM_Pulse158','SM_Tide','SM_Nova','SM_Flux158','SM_Comet158','SM_Vortex158','SM_Arc158','SM_Prism158','SM_Eclipse158')[$Key-1]}
    if($Playlist -eq 'Instagib'){$mesh='SM_LanceSleeve'}
    if($Playlist -eq 'InstaFreeze'){$mesh='SM_Glacier158'}
    $anchor=$Playlist -eq 'Relay' -and $Key -eq 4
    if($anchor){$mesh='SM_Anchor158'; $anchorEyes=@{}}
    $swift=$Playlist -eq 'Relay' -and $Key -eq 1
    if($swift){$mesh='SM_Swift158'; $swiftEyes=@{}}
    $hands=if($Playlist -eq 'Instagib'){0}else{2}
    if($ServiceItem){
        if($Key -or $Cycle -or $Playlist -ne 'Relay' -or $Arena -notin 'Sunlock','Cableworks' -or
           $ServiceItem -cnotin 'Wrench','Injector','RailPistol'){throw 'Invalid Relay service context'}
        $mesh="SM_${ServiceItem}158"
        $hands=if($ServiceItem -eq 'Injector'){2}else{1}
        $serviceEyes=@{}
    }
    $circuit=$Playlist -eq 'Circuit'
    $wisp=$circuit -and $Key -eq 8
    $vault=$circuit -and $Key -eq 3
    $duet=$circuit -and $Key -eq 1
    $chorus=$circuit -and $Key -eq 4
    $hammer=$circuit -and $Key -eq 10
    $mini=$circuit -and $Key -eq 11
    $disc=$circuit -and $Key -eq 12
    if($disc){$discEyes=@{}}
    $flux=$Playlist -eq 'ArenaDM' -and $Key -eq 4
    if($flux -or $disc){$hands=1}
    if($circuit){
        if((!$vault -and !$wisp -and !$duet -and !$chorus -and !$hammer -and !$mini -and !$disc) -or $Cycle){throw 'Expected Duet, Vault, Chorus, Hammer, Minigun, Translocator or Wisp for Circuit surface evidence'}
        $mesh=if($duet){'SM_Duet158'}elseif($wisp){'SM_Wisp158'}elseif($chorus){'SM_Chorus158'}elseif($hammer){'SM_ImpactHammer158'}elseif($mini){'SM_Minigun158'}elseif($disc){'SM_Translocator158'}else{'SM_Vault158'}
        if($duet){$hands='[12]'}
    }
    $lens=if($circuit -or $anchor -or $swift -or $ServiceItem){74}elseif($Playlist -eq 'Instagib'){53}else{76}
    $events=@(Select-String -LiteralPath $Log -Pattern 'REEL (focus |surface\b|shot |approach |focusEnd |finish )')
    $frames=if($Cycle){100}else{300}
    $begin=if($Cycle){32}elseif($wisp -or $duet -or $flux -or $chorus -or $mini -or $hammer -or $disc -or $anchor -or $swift -or $ServiceItem){30}else{45}
    $samples=$frames-$begin
    if(!$mesh -or $events.Count -lt ($samples+4) -or $events[0].Line -cnotmatch 'REEL focus ' -or
       $events[-2].Line -cnotmatch 'REEL focusEnd ' -or
       $events[-1].Line -cnotmatch "REEL finish frames=$frames .* teleports=0 reason=complete\s*$"){
        throw "Expected a $frames frame $Arena surface take with no scripted teleport for $mesh in $Log"
    }
    $coordinate='(-?\d+(?:\.\d+)?)'
    $proof="^map=$Arena mesh=$mesh hud=1 reduced=0 stable=0 fx=[1-9]\d* maps=(\d+) complete=1 hands=$hands " +
           "direct=([01]) eye=X=$coordinate Y=$coordinate Z=$coordinate fov=(\d+(?:\.\d+)?) fp=$lens\.00\s*$"
    $maxStep=0.
    $maxDrift=0.
    $previous=-1
    $next=$begin
    $direct=0
    $first=-1
    $last=-1
    for($i=1;$i -lt $events.Count-2;++$i){
        $event=$events[$i]
        if($event.Line -cmatch 'REEL shot f=(\d+) key=\d+ slot=\d+ display=\d+ life=(\d+) '){
            $shot=[int]$Matches[1]
            # Input opens at 60 and closes after 199. Allow up to three ticks for release.
            if(($Cycle -and ($shot -lt 58 -or $shot -gt 59 -or $first -ge 0)) -or
               ($vault -and (($first -lt 0 -and $shot -notin 113,114,115) -or ($first -ge 0 -and $shot -ne 230))) -or
               ($wisp -and (($first -lt 0 -and $shot -notin 164,165,166) -or ($first -ge 0 -and $shot -notin 225,282))) -or
               (!$Cycle -and !$circuit -and ($shot -lt 60 -or $shot -gt 202))){throw "Shot outside surface input window f=$shot in $Log"}
            if($shot -ne $next){throw "Expected shot f=$shot immediately before its post-actor sample in $Log"}
            if($first -lt 0){$first=$shot; $life=$Matches[2]}
            if($Matches[2] -ne $life){throw "Inventory life changed at surface shot f=$shot in $Log"}
            $last=$shot
            continue
        }
        if($event.Line -cnotmatch 'REEL surface f=(\d+) (.*)$' -or [int]$Matches[1] -le $previous){
            throw "Unexpected surface event in $Log at line $($event.LineNumber)"
        }
        $previous=[int]$Matches[1]
        $fields=$Matches[2]
        if($previous -lt $begin){continue} # Weapon selection, streaming and hand reveal.
        if($previous -ne $next -or $previous -ge $frames -or $fields -cnotmatch $proof){
            throw "Expected a settled $Arena $mesh surface frame $next in $Log at line $($event.LineNumber). Found $($event.Line)"
        }
        # Only Tide and Nova still bind the legacy collection of small maps.
        $maps=[int]$Matches[1]
        if($maps -lt 4 -or ($maps -ne 4 -and !($duet -and $maps -eq 8) -and ($circuit -or $Key -notin 2,3))){
            throw "Unexpected $mesh texture count $maps at surface frame $next in $Log"
        }
        $direct+=[int]$Matches[2]
        $eye=[double[]]@($Matches[3],$Matches[4],$Matches[5])
        if($next -eq $begin){
            $fov=[double]$Matches[6]
            $startEye=$priorEye=$eye
        }
        if($fov -lt 80 -or $fov -gt 125 -or [double]$Matches[6] -ne $fov){
            throw "Invalid or changing surface FOV at frame $next in $Log"
        }
        # Allow real knockback. Track peak travel from the settled eye and
        # reject discontinuities over one metre in one 60 Hz tick.
        $step=0.
        $drift=0.
        for($axis=0;$axis -lt 3;++$axis){
            $step+=[Math]::Pow($eye[$axis]-$priorEye[$axis],2)
            $drift+=[Math]::Pow($eye[$axis]-$startEye[$axis],2)
        }
        # The real teleport is measured against the successful server warp.
        # It is the only tick allowed to displace this eye over a metre.
        if($disc){$discEyes[$next]=$eye}
        if($anchor){$anchorEyes[$next]=$eye}
        if($swift){$swiftEyes[$next]=$eye}
        if($ServiceItem){$serviceEyes[$next]=$eye}
        if(!$disc -or $next -ne 144){$maxStep=[Math]::Max($maxStep,[Math]::Sqrt($step))}
        $maxDrift=[Math]::Max($maxDrift,[Math]::Sqrt($drift))
        if($maxStep -gt 100){throw "Surface eye jumped $maxStep cm at frame $next in $Log"}
        $priorEye=$eye
        ++$next
    }
    if($next -ne $frames -or $first -lt 0){throw "Incomplete surface evidence for $mesh through f=$($next-1) in $Log"}
    if($direct -ne ($samples*[int]($Arena -in 'Spillway','Sunlock'))){throw "Unexpected direct light at $direct of $samples samples on $Arena in $Log"}
    if($vault -or $wisp){
        # The hold verifier credits each input, ammo debit and pre-tick display.
        # Pair its next-tick read with the actual rendered meter and collar.
        $model=if($wisp){'wisp'}else{'vault'}
        $poses=@(Select-String -LiteralPath $Log -Pattern "REEL $model ")
        if($poses.Count -ne $samples -or $last -ne $(if($wisp){282}else{230})){throw "Incomplete $model surface cycle in $Log"}
        $levels=@{}
        foreach($line in (Select-String -LiteralPath $Log -Pattern 'REEL cells ')){
            if($line.Line -cnotmatch "REEL cells f=(\d+) life=$life charging=\d red=(\d)\s*$"){throw "Unpaired $model cells in $Log"}
            $levels[([int]$Matches[1]-1)]=[int]$Matches[2]
        }
        $angle=0.
        $cells=0
        $steps=0
        for($f=0;$f -lt $frames;++$f){
            $prior=$cells
            if($levels.ContainsKey($f)){$cells=$levels[$f]}
            if($f -lt $begin){continue}
            if($wisp){
                # A new chamber indexes on load. The tightened pair is already
                # indexed at release. Three alternate lanes index only once.
                if($cells -gt $prior){$indexAt=$f; ++$steps}
                $grenades=[int]($f -ge 282 -and $f -lt 293)
                $released=[int](($f -ge $first -and $f -lt $first+11) -or ($f -ge 225 -and $f -lt 236) -or $grenades)
                if(!$steps -or $poses[$f-$begin].Line -cnotmatch "REEL wisp f=$f life=$life actions=1 angle=(-?\d+\.\d+) cells=$cells\.0000 released=$released grenades=$grenades body=(\d+) drum=(\d+)\s*$" -or
                   [int]$Matches[2] -lt 2048 -or [int]$Matches[3] -lt 2048){throw "Invalid Wisp signal, body or drum at f=$f in $Log"}
                # Unwrap the actual rotation. One tick of sampling tolerance
                # across a 450 ms interval with a 95% mechanical stroke.
                $now=$angle+(([double]$Matches[1]-$angle+900.)%360.)-180.
                $base=60.*($steps-1)
                $low=[math]::Min(1.,($f-$indexAt)/25.65)
                $high=[math]::Min(1.,($f-$indexAt+1)/25.65)
                if($now -lt $angle-.01 -or $now -lt $base+60*$low*(2-$low)-.01 -or $now -gt $base+60*$high*(2-$high)+.01){
                    throw "Wrong Wisp drum angle $now at f=$f in $Log"
                }
                $angle=$now
                continue
            }
            if($poses[$f-$begin].Line -cnotmatch "REEL vault f=$f life=$life actions=1 angle=(-?\d+\.\d+) cells=$cells\.0000\s*$"){
                throw "Unmatched Vault pose or charge at f=$f in $Log"
            }
            # Two 60-degree indexes at .43 s per release. Allow one tick of
            # uncertainty on the first advancement, never a reversal.
            $tick=if($f -ge $last){$f-$last}else{$f-$first}
            $base=if($f -ge $last){60.}else{0.}
            $low=[math]::Max(0.,[math]::Min(1.,$tick/25.8))
            $high=[math]::Max(0.,[math]::Min(1.,($tick+1)/25.8))
            $now=[double]$Matches[1]
            if($now -lt $angle-.01 -or $now -lt $base+60*$low*(2-$low)-.01 -or $now -gt $base+60*$high*(2-$high)+.01){
                throw "Wrong Vault collar angle at f=$f in $Log"
            }
            $angle=$now
        }
        if($wisp -and ($steps -ne 9 -or $cells)){throw "Incomplete Wisp drum or meter reset in $Log"}
    }
    # The camera sample is a lighting observation. A reviewer judges the rendered finish.
    $optics=if($duet){Measure-DuetSurface $Log $life $AlternateHold.IsPresent}
        elseif($chorus){Measure-ChorusSurface $Log $life $AlternateHold.IsPresent}
        elseif($hammer){Measure-HammerSurface $Log $life $AlternateHold.IsPresent -Live:$Live}
        elseif($disc){Measure-TranslocatorSurface $Log $life $discEyes $fov -Live:$Live}
        elseif($anchor){Measure-AnchorSurface $Log $life $anchorEyes $fov $Arena -Live:$Live}
        elseif($swift){Measure-SwiftSurface $Log $life $swiftEyes $fov $Arena -Live:$Live}
        elseif($ServiceItem){Measure-ServiceSurface $Log $life $serviceEyes $fov $Arena $ServiceItem -Live:$Live}
        elseif($mini){Measure-MinigunSurface $Log $life $AlternateHold.IsPresent}
        elseif($flux){Measure-FluxSurface (Get-Content -LiteralPath $Log) $life}
        elseif($Key -eq 1){Measure-ReelOptics $Log $Playlist $life $first $last $begin $frames}
        elseif(!$circuit -and $Key -eq 6){Measure-ReelVortex $Log $life $frames}
    if($OwnerOptics){$optics+=Measure-OwnerOptics $Log $Playlist $life $frames}
    if($Live -and ($flux -or $chorus -or $mini -or $hammer -or $disc -or $anchor -or $swift -or $mesh -eq 'SM_Vortex158')){
        Assert-LiveRoster $Log $mesh
    }
    "surface map=$Arena mesh=$mesh frames=$begin..$($frames-1) direct=$direct other=$($samples-$direct) preShot=$($first-$begin) shots=$first..$last postShot=$($frames-1-$last) life=$life fov=$fov fp=$lens maxStepCm=$([Math]::Round($maxStep,2)) maxDisplacementCm=$([Math]::Round($maxDrift,2)) no scripted teleport$optics"
}

function Measure-VaultDamage([string]$Log,[int]$Count,[bool]$Alt){
    $shots=@(Select-String -LiteralPath $Log -Pattern 'REEL shot ')
    $events=@(Select-String -LiteralPath $Log -Pattern 'REEL bio')
    $roots=@{}
    $origin=@{}
    $targets=@{}
    $hits=$loss=$watched=0
    $last=-1
    $owner=$null
    foreach($event in $events){
        if($event.Line -cmatch 'REEL bioCast f=(\d+) owner=(-?\d+) life=(\d+) root=([1-9]\d*) alt=([01]) cells=([1-5])\s*$'){
            $f,$source,$life,$rootId,$trigger,$cells=$Matches[1],$Matches[2],$Matches[3],$Matches[4],$Matches[5],$Matches[6]
            if(!$roots.Count){$owner=$source}
            $i=$roots.Count
            $expected=if($Alt){@(5,3)[$i]}else{1}
            if($i -ge $shots.Count -or $origin.ContainsKey($rootId) -or $source -ne $owner -or
               [int]$f -ge $Count -or
               [int]$trigger -ne [int]$Alt -or [int]$cells -ne $expected -or [int]$f -lt $last -or
               $shots[$i].Line -cnotmatch "REEL shot f=$f key=3 slot=2 display=2 life=$life held=[01] heavy=$trigger valid=1\s*$"){
                throw "Unmatched owner Vault cast in $Log"
            }
            $last=[int]$f
            $roots[$rootId]=$life
            $origin[$rootId]=$rootId
        }elseif($event.Line -cmatch 'REEL bioDamage f=(\d+) owner=(-?\d+) life=(\d+) root=([1-9]\d*) orb=([1-9]\d*) shard=([01]) path=(direct|splash|field) target=(\S+) generation=(\d+) before=([1-9]\d*) after=(\d+) watched=([01])\s*$'){
            $f=[int]$Matches[1]
            $lossHere=[int]$Matches[10]-[int]$Matches[11]
            $key="$($Matches[5])/$($Matches[8])/$($Matches[9])"
            if($f -lt $last -or $f -ge $Count -or $Matches[2] -ne $owner -or
               ($origin.ContainsKey($Matches[5]) -and $origin[$Matches[5]] -ne $Matches[4]) -or
               $roots[$Matches[4]] -ne $Matches[3] -or ($Matches[4] -ne $Matches[5]) -ne [bool][int]$Matches[6] -or
               (!$Alt -and [int]$Matches[6]) -or $targets.ContainsKey($key) -or $lossHere -le 0){
                throw "Uncredited Vault damage in $Log at line $($event.LineNumber)"
            }
            $last=$f
            $origin[$Matches[5]]=$Matches[4]
            $targets[$key]=$true
            ++$hits
            $loss+=$lossHere
            $watched+=[int]$Matches[12]
        }elseif($event.LineNumber -ne $events[-1].LineNumber -or
                $event.Line -cnotmatch "REEL bioEnd hits=$hits hp=$loss watched=$watched\s*$"){
            throw "Unexpected Vault attribution in $Log"
        }
    }
    if(!$events.Count -or $events[-1].Line -cnotmatch 'REEL bioEnd ' -or !$roots.Count -or $roots.Count -ne $shots.Count){
        throw "Missing Vault attribution in $Log"
    }
    "Vault owner casts=$($roots.Count) damageEvents=$hits hpLoss=$loss watchedEvents=$watched"
}

function Assert-ContactSkin($Hand,[string]$Side,[string]$Path){
    # The Hand material covers six independently closed surfaces. The old
    # palm, thumb and four finger overlays must not pass on face count alone.
    $digits='index','middle','ring','pinky','thumb'
    $names=@('cuff','hand')+@(foreach($digit in $digits){foreach($segment in '01','02','03'){"${digit}_$segment"}})
    foreach($i in 2..18){
        if($Hand.bones[$i][0] -cne $names[$i-2]){throw "Unexpected $Side Hand joint $i in $Path"}
    }
    $joints=[int[]]::new($Hand.v.Count)
    $blended=[bool[]]::new(19)
    $faces=[int[]]::new(6)
    $tested=$precise=0
    for($i=[int]$Hand.sections[8][1];$i -lt $Hand.f.Count;++$i){
        $face=$Hand.f[$i]
        if($face.Count -ne 3){throw "Missing $Side Hand triangle in $Path"}
        $group=0
        foreach($index in $face){
            if(($index -isnot [int] -and $index -isnot [long]) -or $index -lt 0 -or $index -ge $Hand.v.Count){
                throw "Bad $Side Hand index in $Path"
            }
            if(!$joints[$index]){
                $weights=$Hand.weights[$index]
                if($weights.Count -notin 1,2){throw "Wrong $Side Hand influence count in $Path"}
                $lo=19
                $hi=$total=0
                foreach($w in $weights){
                    if($w.Count -ne 2 -or ($w[0] -isnot [int] -and $w[0] -isnot [long]) -or
                       ($w[1] -isnot [int] -and $w[1] -isnot [long]) -or $w[0] -lt 2 -or $w[0] -gt 18 -or $w[1] -lt 1){
                        throw "Invalid $Side Hand influence in $Path"
                    }
                    $total+=$w[1]
                    if($lo -gt $w[0]){$lo=$w[0]}
                    if($hi -lt $w[0]){$hi=$w[0]}
                }
                if($total -ne 65535){throw "Wrong $Side Hand skin weight in $Path"}
                if($weights.Count -eq 2){
                    $parent=if($hi -in 4,7,10,13,16){3}else{$hi-1}
                    if($lo -ne $parent){throw "Non-adjacent $Side Hand weights in $Path"}
                    $blended[$hi]=$true
                }
                $joints[$index]=$hi
                foreach($value in $Hand.uv[$index]){
                    if($value -lt 0 -or $value -gt 1){throw "Out-of-atlas $Side Hand UV in $Path"}
                    if($value -lt .0625){continue}
                    ++$tested
                    $grid=$value*16384.
                    if([math]::Abs($grid-[math]::Round($grid)) -gt .004){++$precise}
                }
            }
            if($joints[$index] -gt 3){
                $digit=[int][math]::Floor(($joints[$index]-1)/3.)
                if($group -and $group -ne $digit){throw "Cross-digit $Side Hand face in $Path"}
                $group=$digit
            }
        }
        ++$faces[$group]
        $a=$Hand.uv[$face[0]]; $b=$Hand.uv[$face[1]]; $c=$Hand.uv[$face[2]]
        foreach($j in 0,1){
            if([math]::Abs($b[$j]-$a[$j]) -gt .025 -or [math]::Abs($c[$j]-$a[$j]) -gt .025 -or
               [math]::Abs($c[$j]-$b[$j]) -gt .025){throw "Stretched $Side Hand UV in $Path"}
        }
        $area=[math]::Abs(($b[0]-$a[0])*($c[1]-$a[1])-($b[1]-$a[1])*($c[0]-$a[0]))
        if($area -lt 1e-12){throw "Collapsed $Side Hand UV triangle in $Path"}
    }
    # Palm = 528 plus 84 finger-base cap triangles entirely on the palm
    # joint. The remaining faces have at least one digit influence.
    if(($faces -join ',') -ne '612,560,560,560,560,700' -or $blended[3..18] -contains $false){
        throw "Wrong $Side Hand regions or articulation in $Path"
    }
    if($tested -lt 1000 -or $precise -lt .9*$tested){throw "Insufficient full precision $Side Hand UVs in $Path"}
}

function Assert-RosterHand($Hand,[string]$Side,[hashtable]$Expected,[string]$Path){
    $rig=if($Side -eq 'left'){'WristRig_L'}else{'WristRig_R'}
    $slots='Woven','Rubber','Leather','Ceramic','Binding','Titanium','Signal','Outfit'
    if($Expected.contact){$slots+='Hand'}
    if($Hand.f.Count -ne $Expected.faces -or $Hand.v.Count -ne $Expected.vertices -or $Hand.uv.Count -ne $Hand.v.Count -or
       $Hand.weights.Count -ne $Hand.v.Count -or $Hand.bones.Count -ne 19 -or $Hand.sections.Count -ne $slots.Count -or
       $Hand.bones[0][0] -cne $rig -or $Hand.bones[2][0] -cne 'cuff' -or $Hand.bones[3][0] -cne 'hand'){
        throw "Incomplete $Side glove in $Path"
    }
    # The seven retained materials are independent of the wearer. The
    # transplanted hand back replaces four rows of detail on the old glove.
    $counts=if($Expected.contact){656,1344,2408,640,200,160,500}
        elseif($Expected.dorsal){4944,4748,6008,800,600,160,500}else{4944,5388,5880,1440,1240,160,500}
    $end=0
    for($i=0;$i -lt $slots.Count;++$i){
        $s=$Hand.sections[$i]
        $count=if($i -lt 7){$counts[$i]}elseif($i -eq 7){$Expected.faces-$end-[int]$Expected.contact}else{$Expected.contact}
        if($s.Count -ne 3 -or $s[0] -cne $slots[$i] -or $s[1] -isnot [ValueType] -or $s[2] -isnot [ValueType] -or
           $s[1] -ne $end -or $s[2] -ne $count -or $count -lt 1){
            throw "Incorrect $Side $($slots[$i]) coverage in $Path"
        }
        $end+=$count
    }
    # Field and Tactical materials can tile. The character atlases cannot.
    $varU=$varV=$false
    foreach($uv in $Hand.uv){
        if($uv.Count -ne 2 -or $uv[0] -isnot [ValueType] -or $uv[1] -isnot [ValueType] -or
           !([math]::Abs([double]$uv[0]) -le 65504 -and [math]::Abs([double]$uv[1]) -le 65504)){
            throw "Invalid $Side UV in $Path"
        }
        $varU=$varU -or $uv[0] -ne $Hand.uv[0][0]
        $varV=$varV -or $uv[1] -ne $Hand.uv[0][1]
    }
    if(!$varU -or !$varV){throw "Collapsed $Side UVs in $Path"}

    # Check every Outfit corner, regardless of visibility or triangle order.
    # Index 2 = source garment, 3 = native dorsal. Never interpolate across the wrist.
    $faces=0,0,0,0
    $area=0.,0.,0.,0.
    $tested=0,0,0,0
    $precise=0,0,0,0
    $outfitEnd=$end-[int]$Expected.contact
    for($i=[int]$Hand.sections[7][1];$i -lt $outfitEnd;++$i){
        $face=$Hand.f[$i]
        if($face.Count -ne 3){throw "Missing $Side Outfit triangle in $Path"}
        $bone=-1
        foreach($index in $face){
            if(($index -isnot [int] -and $index -isnot [long]) -or $index -lt 0 -or $index -ge $Hand.v.Count){
                throw "Bad $Side Outfit index in $Path"
            }
            $w=$Hand.weights[$index]
            if($w.Count -ne 1 -or $w[0].Count -ne 2 -or $w[0][0] -notin 2,3 -or $w[0][1] -isnot [ValueType] -or
               $w[0][1] -ne 65535 -or ($bone -ge 0 -and $w[0][0] -ne $bone)){
                throw "Mixed or invalid $Side Outfit influence in $Path"
            }
            $bone=[int]$w[0][0]
            $uv=$Hand.uv[$index]
            if($uv[0] -lt -.001 -or $uv[0] -gt 1.001 -or $uv[1] -lt -.001 -or $uv[1] -gt 1.001){
                throw "Out-of-atlas $Side Outfit UV in $Path"
            }
            # The GPU vertex buffer is read back to seven decimal places.
            # Half floats >= 1/16 land on a 1/16384 grid or a coarser one.
            # JSON rounding can move a grid point by at most .00082 steps.
            if($Expected.dorsal){
                foreach($value in $uv){
                    if($value -lt .0625){continue}
                    ++$tested[$bone]
                    $grid=$value*16384.
                    if([math]::Abs($grid-[math]::Round($grid)) -gt .004){++$precise[$bone]}
                }
            }
        }
        ++$faces[$bone]
        $a=$Hand.uv[$face[0]]; $b=$Hand.uv[$face[1]]; $c=$Hand.uv[$face[2]]
        if($bone -eq 3){
            # Subdivided dorsal triangles must stay on one native atlas
            # island. A bad source projection can stretch a single corner.
            $prev=$c
            foreach($next in $a,$b,$c){
                $du=$next[0]-$prev[0]; $dv=$next[1]-$prev[1]
                # NativeHand's .025 limit plus half-float UV rounding.
                if($du*$du+$dv*$dv -gt .026*.026){throw "Stretched $Side dorsal UV in $Path"}
                $prev=$next
            }
        }
        $area[$bone]+=[math]::Abs(($b[0]-$a[0])*($c[1]-$a[1])-($b[1]-$a[1])*($c[0]-$a[0]))
    }
    # Twice the area in UV space, not screen area. A sleeve or dorsal
    # panel may legitimately be out of frame or obscured by the weapon.
    if($faces[2] -le 0 -or $faces[2] -ne $Hand.sections[7][2]-$Expected.dorsal -or $faces[3] -ne $Expected.dorsal -or
       !$area[2] -or ($Expected.dorsal -and ($area[3] -lt .001 -or $area[3] -gt .010))){
        throw "Wrong $Side Outfit split or collapsed UVs (sleeve=$($faces[2]) dorsal=$($faces[3])) in $Path"
    }
    if($Expected.dorsal){
        foreach($bone in 2,3){
            # Check each region separately. Native samples are >97% off
            # grid among tested coordinates, versus zero for a half UV buffer.
            if($tested[$bone] -lt 3*$faces[$bone] -or $precise[$bone] -lt .9*$tested[$bone]){
                throw "Insufficient full precision $Side Outfit UVs bone=$bone offGrid=$($precise[$bone])/$($tested[$bone]) in $Path"
            }
        }
    }
    if($Expected.contact){Assert-ContactSkin $Hand $Side $Path}
}

# At capture time the five large diagnostic exports must be present. Archived
# logs remain independently checkable after the study geometry is retired.
function Assert-OwnerGripExports([string]$Log,[bool]$Rail,[switch]$Live,[switch]$Vortex){
    $folder=Split-Path -Parent $Log
    $prefix=if($Vortex){'Vortex'}else{'Owner'}
    $files=@(Get-ChildItem -LiteralPath $folder -File -Filter "$($prefix)Grip-*.json")
    if($files.Count -ne 5){throw "Expected five owner grip exports in $folder"}
    $mesh=if($Vortex){'SM_Vortex158'}elseif($Rail){'SM_Glacier158'}else{'SM_Pulse158'}
    $bodyFaces,$actionFaces,$sample=if($Vortex){78152,37704,63}elseif($Rail){12212,860,58}else{30156,700,63}
    $tip=if($Vortex){41.76,0.,-.81}elseif($Rail){65.12,0.,-1.31}else{48.81,0.,-1.86}
    $counts=Get-RecordedGrip $Log -Live:$Live -FirstExport "${prefix}Grip-001.json"
    $lines=Get-Content -LiteralPath $Log
    foreach($f in 1,45,$sample,70,83){
        $path=Join-Path $folder ('{0}Grip-{1:D3}.json' -f $prefix,$f)
        $data=Get-Content -LiteralPath $path -Raw -ErrorAction Stop | ConvertFrom-Json -ErrorAction Stop
        if($Vortex){
            $grip=@($lines -cmatch "VORTEX_GRIP f=$f ")
            if($grip.Count -ne 1 -or $grip[0] -cnotmatch "VORTEX_GRIP f=$f frame=(\d+) rotor=$actionFaces "){
                throw "Missing matching Vortex sample for $path"
            }
            $engine=[long]$Matches[1]
        }else{
            $bore=@($lines -cmatch "REEL bore f=$f ")
            if($bore.Count -ne 1 -or $bore[0] -cnotmatch "REEL bore f=$f engine=(\d+) .* depth=(\d+\.\d+) x=(-?\d+\.\d+) y=(-?\d+\.\d+) "){
                throw "Missing matching owner bore for $path"
            }
            $engine=[long]$Matches[1]
            $depth=[double]$Matches[2]; $x=[double]$Matches[3]; $y=[double]$Matches[4]
        }
        if($data.frame -ne $f -or $data.engine -ne $engine -or $data.mesh -cne $mesh -or
           $data.units -cne 'UE collector cm' -or $data.fov -ne 106 -or $data.camera.Count -ne 4 -or
           $data.muzzle.Count -ne 3 -or $data.body.f.Count -ne $bodyFaces -or $data.rotor.f.Count -ne $actionFaces -or
           !$data.body.v.Count -or !$data.rotor.v.Count){throw "Invalid owner grip header or assembly in $path"}
        # Camera points already include the first-person correction. Recover
        # the muzzle in camera space, then apply the ordinary viewport lens.
        $camera=$data.camera
        foreach($point in $camera){
            if($point.Count -ne 3){throw "Missing camera point in $path"}
            foreach($c in $point){
                if($c -isnot [ValueType] -or !([math]::Abs([double]$c) -lt 1000)){throw "Bad camera value in $path"}
            }
        }
        $at=[double[]]$camera[0]
        for($i=0;$i -lt 3;++$i){
            if($data.muzzle[$i] -isnot [ValueType] -or !([math]::Abs($data.muzzle[$i]-$tip[$i]) -lt .001)){throw "Invalid muzzle in $path"}
            for($j=0;$j -lt 3;++$j){$at[$j]+=$data.muzzle[$i]*($camera[$i+1][$j]-$camera[0][$j])}
        }
        $focal=640./[math]::Tan($data.fov*[math]::PI/360.)
        if($Vortex){
            # Vortex logs the actual shot exits separately, without a REEL bore
            # row. Require a valid camera basis and a visible settled muzzle.
            $a,$b,$c=foreach($i in 1..3){
                ,@(foreach($j in 0..2){$camera[$i][$j]-$camera[0][$j]})
            }
            $det=$a[0]*($b[1]*$c[2]-$b[2]*$c[1])-$a[1]*($b[0]*$c[2]-$b[2]*$c[0])+$a[2]*($b[0]*$c[1]-$b[1]*$c[0])
            if($det -lt .00001 -or $at[0] -le 0 -or ($f -gt 1 -and
                ([math]::Abs($focal*$at[1]/$at[0]) -gt 640 -or [math]::Abs($focal*$at[2]/$at[0]) -gt 360))){
                throw "Invalid Vortex camera or muzzle projection in $path"
            }
        }elseif($at[0] -le 0 -or [math]::Abs($at[0]-$depth) -gt .001 -or
           [math]::Abs($focal*$at[1]/$at[0]-$x) -gt .01 -or [math]::Abs(-$focal*$at[2]/$at[0]-$y) -gt .01){
            throw "Grip camera disagrees with live muzzle in $path"
        }
        foreach($side in 'left','right'){
            Assert-RosterHand $data.$side $side $counts[$side] $path
        }
    }
}

# The surface measurements accept archived logs by exact recorded geometry.
# At creation, insist on the current installation even for a Vortex take
# without geometry exports. Hammer, Swift, Anchor and Disc check all five
# posed hands while projecting their moving parts. Check the other sets here.
function Assert-LiveRoster([string]$Log,[string]$Mesh){
    $folder=Split-Path -Parent $Log
    $sizes=Get-RosterGripSizes
    $lines=Get-Content -LiteralPath $Log
    $single=$Mesh -in 'SM_Flux158','SM_Translocator158'
    if($single){
        $roster=if($Mesh -eq 'SM_Flux158'){@($lines -cmatch 'FLUX_GRIP f=')[0]}else{@($lines -cmatch 'GRIP_ROSTER ')[0]}
        if(!$roster -or $roster -cnotmatch '(?:hand|right)=SK_(\w+)_R(?: |$)' -or $Matches[1] -cnotin $sizes.Keys){
            throw "Wrong single-hand roster in $Log"
        }
        $n=$sizes[$Matches[1]]
        $sample=@($lines -cmatch '(OWNER|FLUX)_GRIP f=')[0]
        if(!$sample -or $sample -cnotmatch " (faces|right)=$($n[0]) "){throw "Wrong single-hand geometry in $Log"}
        $counts=@{right=@{faces=$n[0];vertices=$n[1];dorsal=$n[4];contact=$n[6]}}
    }else{
        $counts=Get-RecordedGrip $Log -Live
    }
    if($Mesh -eq 'SM_Vortex158'){
        if($VortexGripStudy){Assert-OwnerGripExports $Log $false -Live -Vortex}
        return
    }
    if(@(Get-ChildItem -LiteralPath $folder -File -Filter 'OwnerGrip-*.json').Count -ne 5){
        throw "Expected five owner grip exports in $folder"
    }
    $frames=switch($Mesh){
        'SM_Flux158' {45,60,65,71,83}
        'SM_Chorus158' {45,60,71,200,213}
        'SM_Minigun158' {35,60,145,201,213}
    }
    foreach($f in $frames){
        $path=Join-Path $folder ('OwnerGrip-{0:D3}.json' -f $f)
        $data=Get-Content -LiteralPath $path -Raw -ErrorAction Stop | ConvertFrom-Json -ErrorAction Stop
        $ticks=@($lines -cmatch "(?:FLUX_GRIP f=$f engine|OWNER_GRIP f=$f frame)=(\d+) ")
        if($ticks.Count -ne 1 -or $ticks[0] -cnotmatch '(?:engine|frame)=(\d+) ' -or $data.engine -ne [long]$Matches[1] -or
           $data.frame -ne $f -or $data.mesh -cne $Mesh -or ($single -and $data.PSObject.Properties['left'])){
            throw "Wrong pose or unexpected support hand in $path"
        }
        foreach($side in $counts.Keys){Assert-RosterHand $data.$side $side $counts[$side] $path}
    }
}

function Get-ReelTake([string]$Folder,[int]$Count,[string]$Playlist){
    $log=Join-Path $Folder 'Game.log'
    $finish=@(Select-String -LiteralPath $log -Pattern 'REEL finish ')
    if($finish.Count -ne 1 -or $finish[0].Line -notmatch 'REEL finish frames=(\d+) hits=(\d+) deaths=(\d+) subjects=\d+ teleports=\d+ reason=complete\s*$'){
        throw "Incomplete reel. Check $log"
    }
    $frames=[int]$Matches[1]
    $hits=[int]$Matches[2]
    $deaths=[int]$Matches[3]
    if($Knife){Assert-KnifeReel $log $Count}
    if($WeaponKey){Assert-FocusedReel $log $Count $WeaponKey $Sustain.IsPresent $Playlist $AlternateHold.IsPresent}
    if($SurfaceArena){$surface=Measure-ReelSurface $log $SurfaceArena $WeaponKey $Playlist $RailCycle.IsPresent -Live -ServiceItem $Service}
    if($OwnerGripStudy){Assert-OwnerGripExports $log $RailCycle.IsPresent -Live}
    if($SurfaceArena -and $Playlist -eq 'Circuit' -and $WeaponKey -eq 8){
        & "$PSScriptRoot/ConfirmWispExit.ps1" -Log $log | Write-Host
    }
    $fp=Join-Path $Folder 'fp'
    $files=@(Get-ChildItem -LiteralPath $fp -File -Filter 'F*.png' | Sort-Object Name)
    $side=Get-Item -LiteralPath (Join-Path $Folder 'side.bgra')
    $bytes=1280*720*4
    if($frames -ne $Count -or $files.Count -ne $Count -or $side.Length -ne [long]$Count*$bytes){
        throw "Frame count mismatch in $Folder (expected $Count, log $frames, fp $($files.Count), side $($side.Length / $bytes))"
    }
    for($i=0;$i -lt $Count;++$i){
        if($files[$i].Name -ne ('F{0:D5}.png' -f $i) -or !$files[$i].Length){
            throw "Missing or empty frame $i in $fp"
        }
    }
    $observed=Measure-ReelObservations $log $hits $deaths
    $freezes=@(Select-String -LiteralPath $log -Pattern 'REEL freeze ')
    $mine=@($freezes | Where-Object {$_.Line -match ' mine=1 '}).Count
    $watched=@($freezes | Where-Object {$_.Line -match ' mine=1 watched=1 '}).Count
    if($Playlist -eq 'InstaFreeze' -and ($deaths -or (Select-String -LiteralPath $log -Pattern 'REEL kill ' -Quiet))){
        throw "Freeze classified as a death in $log. Check the editor build."
    }
    $take=[pscustomobject]@{
        Mode=$Playlist; Frames=$frames; WoundChanges=$observed.WoundChanges; Dir=$Folder
        HPDropSamples=$observed.HPDropSamples; WatchedDeaths=$observed.WatchedDeaths
        Freezes=$freezes.Count; Mine=$mine; WatchedMine=$watched; Finish=$finish[0].Line
    }
    if($SurfaceArena){$take | Add-Member -NotePropertyName Surface -NotePropertyValue $surface}
    if($Playlist -eq 'Circuit' -and $WeaponKey -eq 3){
        $take | Add-Member -NotePropertyName VaultDamage -NotePropertyValue (Measure-VaultDamage $log $Count $AlternateHold.IsPresent)
    }
    return $take
}

$results=@()
$n=[Math]::Max(5,[Math]::Min(240,$Seconds))*60
if($RailCycle){$n=100}
$Modes=@($Modes | ForEach-Object { $_ -split ',' } | Where-Object { $_ })
foreach($mode in $Modes){
    if(!$urls.ContainsKey($mode)){throw "Unknown mode $mode"}
    $dir=Join-Path $Stage ("{0}-{1}-{2}" -f $Tag,$mode,(Get-Date -Format 'yyyyMMdd-HHmmss'))
    $dir=(New-Item -ItemType Directory -Path $dir).FullName
    Write-Output "=== $mode -> $dir"
    $argv=@("$root\ModArena.uproject","/Engine/Maps/Entry?game=$($urls[$mode])",'-game','-RenderOffscreen','-windowed',
        '-ResX=1280','-ResY=720','-NoSplash','-NoLiveCoding','-nosound','-unattended','-nop4','-NoMessaging','-NoSteam',
        '-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-MULTIHOME=127.0.0.1','-UseFixedTimeStep','-FPS=60','-FixedSeed',"-ReactionReel=$dir","-ReelSeconds=$Seconds","-ReelExposure=$Exposure",
        "-UserDir=$dir\User","-AbsLog=$dir\Game.log")
    if($WeaponKey){$argv+="-ReelWeaponKey=$WeaponKey"}
    if($VortexGripStudy){$argv+='-VortexGripStudy'}
    if($OwnerGripStudy){$argv+='-OwnerGripStudy'}
    if($OwnerOptics){$argv+='-ReelOwnerOptics','-PulseProof'}
    if($duetSurface){$argv+='-ReelDuetSurface','-PulseProof'}
    if($chorusSurface){$argv+='-ChorusGripStudy','-PulseProof'}
    if($hammerSurface){$argv+='-HammerGripStudy','-PulseProof'}
    if($discSurface){$argv+='-TranslocatorGripStudy','-PulseProof','-LaunchProof'}
    if($anchorSurface){$argv+='-AnchorGripStudy','-PulseProof','-LaunchProof'}
    if($swiftSurface){$argv+='-SwiftGripStudy','-PulseProof','-LaunchProof'}
    if($Service){$argv+="-ReelService=$Service",'-ServiceGripStudy','-PulseProof','-LaunchProof','-NoTeamBots'}
    if($miniSurface){$argv+='-MinigunGripStudy','-PulseProof'}
    if($SurfaceArena -and $mode -eq 'ArenaDM' -and $WeaponKey -eq 4){$argv+='-FluxGripStudy','-PulseProof'}
    if($SurfaceArena){$argv+="-ReelSurface=$SurfaceArena"}
    if($RailCycle){$argv+='-ReelRailCycle'}
    if($Knife){$argv+='-ReelKnife'}
    if($Sustain){$argv+='-ReelSustain'}
    if($AlternateHold){$argv+='-ReelAlternateHold'}
    $env:UE_SKIP_UBT_SDK_SETUP='1'
    $proc=Start-Process -FilePath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList ($argv|ForEach-Object{'"{0}"' -f $_}) -WorkingDirectory $root -WindowStyle Hidden -PassThru
    if(!$proc.WaitForExit(1000*60*25)){ $proc.Kill(); throw "TIMEOUT $mode in $dir" }
    if($proc.ExitCode -ne 0){throw "Editor exited $($proc.ExitCode) in $dir"}
    $take=Get-ReelTake $dir $n $mode
    if($SurfaceArena){Write-Output $take.Surface}
    if($mode -eq 'Circuit' -and $WeaponKey -eq 3){Write-Output $take.VaultDamage}
    Write-Output ($take.Finish.Replace(' hits=',' woundChanges=').Replace(' deaths=',' watchedDeaths=')+" hpDropSamples=$($take.HPDropSamples)")
    Write-Output "fpFrames=$n sideFrames=$n"
    $side="$dir\side.bgra"
    Invoke-ReelEncode "$dir\fp.mp4" @('-framerate','60','-start_number','0','-i',"$dir\fp\F%05d.png") $n
    Invoke-ReelEncode "$dir\side.mp4" @('-f','rawvideo','-pixel_format','bgra','-video_size','1280x720','-framerate','60','-i',$side) $n
    $font="fontfile='C\:/Windows/Fonts/segoeuib.ttf'"
    $filter="[0:v]scale=960:540[a];[1:v]scale=960:540[b];[a][b]hstack=inputs=2,drawtext=$($font):text='$mode  PLAYER VIEW':fontsize=22:fontcolor=white:x=16:y=12,drawtext=$($font):text='SIDE CAMERA':fontsize=22:fontcolor=0x72e8cb:x=976:y=12,drawtext=$($font):text='%{frame_num}':fontsize=18:fontcolor=0xf3c683:x=w-tw-16:y=h-th-12"
    Invoke-ReelEncode "$dir\review-$mode.mp4" @('-i',"$dir\fp.mp4",'-i',"$dir\side.mp4",'-filter_complex',$filter) $n
    $results+=$take
    if(!$KeepFrames){
        for($i=0;$i -lt $n;++$i){Remove-Item -LiteralPath ("$dir\fp\F{0:D5}.png" -f $i) -Force}
        Remove-Item -LiteralPath $side -Force
    }
}
$results | Format-Table Mode,Frames,WoundChanges,HPDropSamples,WatchedDeaths,Dir,Freezes,Mine,WatchedMine -AutoSize | Out-String -Width 220
