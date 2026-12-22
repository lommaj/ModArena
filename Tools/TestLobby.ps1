#requires -Version 7.4
[CmdletBinding()]
param([ValidateSet('Journey','Aim','ModLaunch','Units','Pursuit','Film','Catalog','ActionAudio','ActionMixer','RoomMixer','ActionJourney','SaltInventory')][string]$Case='Journey',[switch]$SunlockLaunch,[string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$out=(New-Item -ItemType Directory -Path "$root\Saved\LobbyTest\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID-$Case" -Force).FullName
function Invoke-GameCheck($Tag,$Params,$Checks){
    $log="$out\$Tag.log"
    $s=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
    $s.UseShellExecute=$false
    $s.WindowStyle='Hidden'
    $s.CreateNoWindow=$true
    $s.RedirectStandardOutput=$true
    $s.WorkingDirectory=$root
    if($Tag -ne 'ActionMixer' -and $Case -ne 'RoomMixer'){$Params+='-nosound'}
    foreach($argument in (@("$root\ModArena.uproject")+$Params+@('-NoMessaging','-NoSteam','-unattended','-NoSplash','-NoLiveCoding','-nop4','-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',"-UserDir=$out\$Tag","-AbsLog=$log"))){
        $s.ArgumentList.Add($argument)
    }
    Write-Output $log
    $p=[Diagnostics.Process]::Start($s)
    try{
        $p.BeginOutputReadLine()
        $deadline=if($Tag -eq 'SaltInventory'){420000}else{240000}
        if(!$p.WaitForExit($deadline)){ $p.Kill($true);throw "Timeout $Tag" }
        if($p.ExitCode){throw "Failed $Tag exit $($p.ExitCode)"}
    }finally{$p.Dispose()}
    $t=Get-Content -Raw -LiteralPath $log
    if($t -match 'LogTemp: Error:|Fatal error:|Ensure condition failed|ROOK skipped|Result=\{Fail'){throw "Error in $log"}
    foreach($str in $Checks){ if($t -notmatch $str){throw "Missing $str in $Tag"} }
    Write-Output "Passed $Tag"
}
$base='/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena='
$game=@('-game','-UseFixedTimeStep','-FPS=60')
$nullFlags=@('-nullrhi','-NoShaderCompile')
switch($Case){
    Aim {
        foreach($row in 'DM arena','CTF arena','FREEZE freeze','INSTAFREEZE instafreeze','INSTAGIB beam','DM circuit'){
            $mode,$pack=$row.Split(' ')
            $type=if($pack -eq 'circuit'){'CircuitMode'}else{'ArenaMode'}
            $url="/Engine/Maps/Entry?game=/Script/ModArena.$($type)?Front=Match?Arena=Foundry?Mode=$($mode)?Target=3?Profile=Foundry"
            Invoke-GameCheck "Aim-$mode-$pack" (@($url)+$game+$nullFlags+@(
                '-LobbyProof','-AimProof','-NoTeamBots','-MULTIHOME=127.0.0.1')) @("AIM passed pack=$pack ")
        }
    }
    ModLaunch {
        Invoke-GameCheck ModLaunch (@("$($base)PumpHouse?Front=Setup")+$game+$nullFlags+@(
            '-LobbyProof','-ModLaunchProof','-MULTIHOME=127.0.0.1',$(if($SunlockLaunch){'-SunlockLaunch'}else{'-TwinLaunch'}))) @('MOD_LAUNCH passed bundled=7 local=1 base=1')
        $log=Get-Content -LiteralPath "$out\ModLaunch.log" -Raw
        $live=[regex]::Matches($log,'MOD_LAUNCH live index=(\d+) pack=(\w+) mode=(\w+) profile=(\w+) input=(\w+)')
        $expected=@('beam/INSTAGIB/enter','freeze/FREEZE/pointer','instafreeze/INSTAFREEZE/enter',
            'salt/SALTRUN/pointer','surge/DM/enter','relay/CTF/pointer','circuit/DM/enter','arena/TDM/pointer','arena/DM/setup')
        if($live.Count -ne $expected.Count){throw "Expected nine matches. See $out\ModLaunch.log"}
        for($i=0;$i -lt $expected.Count;++$i){
            $fields=$live[$i].Groups
            if([int]$fields[1].Value -ne $i -or "$($fields[2].Value)/$($fields[3].Value)/$($fields[5].Value)" -cne $expected[$i]){
                throw "Unexpected match $i. $($live[$i].Value)"
            }
        }
        if($live[7].Groups[4].Value -cne 'COMMUNITY_CADENCEDUEL' -or $live[8].Groups[4].Value -cne 'FOUNDRY'){
            throw 'Approved profile or stock restoration missing'
        }
    }
    ActionAudio {
        Invoke-GameCheck ActionAudio (@("$($base)PumpHouse?Front=Setup",'-game')+$nullFlags+@('-MULTIHOME=127.0.0.1',
            '-ActionAudioReview','-ExecCmds=Automation RunTests ModArena.Gear.ActionAudio','-TestExit=Automation Test Queue Empty')) @(
            'Result=\{Success\}.*ActionAudio','ACTION_AUDIO actions=37 clips=74 hashes=74','ACTION_AUDIO_REVIEW .*clips=74')
        $cues=Import-Csv -LiteralPath "$root\Saved\Reviews\ModArena-ActionAudio.tsv" -Delimiter ([char]9)
        $salt=@($cues.label | Where-Object {$_ -clike 'salt/*'})
        $expected=foreach($id in 'spark','wave','saltprism','skip','reach','fold','chime','knot','veil'){
            "salt/$id.primary"
            "salt/$id.alternate"
        }
        if($cues.Count -ne 74 -or ($salt -join ',') -cne ($expected -join ',')){
            throw "Unexpected Salt Run action audio cue sheet $salt"
        }
    }
    RoomMixer {
        foreach($map in 'PumpHouse','Spillway'){
            Invoke-GameCheck $map (@("$base$($map)?Front=Match?Mode=DM?Profile=Foundry?Practice=1",'-game','-UseFixedTimeStep','-FPS=30')+$nullFlags+@(
                '-LobbyProof','-RoomMixerProof','-MULTIHOME=127.0.0.1','-DeterministicAudio','-EnableSound','-FixedSeed')) @(
                "ROOM_MIX passed map=$map loop=1 volume=1 mute=1 restored=1 teardown=1")
        }
    }
    ActionMixer {
        # The offline mixer initializes with a 1/30 s tick. Keep world time
        # aligned with that clock in this proof only. The probe checks the actual
        # device mode before it emits a single cue or records the main submix.
        Invoke-GameCheck ActionMixer (@("$($base)PumpHouse?Front=Match?Mode=DM?Profile=Foundry?Practice=1",'-game','-UseFixedTimeStep','-FPS=30')+$nullFlags+@(
            '-LobbyProof','-ActionMixerProof','-ActionAudioProof','-MULTIHOME=127.0.0.1',
            '-DeterministicAudio','-EnableSound','-FixedSeed')) @(
            'ACTION_MIX passed windows=15 unique=10 channels=2 active=2 rate=\d+ frames=\d+',
            'ACTION_MIX window=4 action=pulse alt=0 channels=2 active=0')
        $wave=Get-Item -LiteralPath "$out\ActionMixer\Saved\ActionMix.wav"
        if($wave.Length -lt 450000){throw 'Missing or incomplete stereo output'}
        Write-Output $wave.FullName
    }
    ActionJourney {
        Invoke-GameCheck ActionJourney (@("$($base)PumpHouse?Front=Setup")+$game+$nullFlags+@(
            '-LobbyProof','-CatalogProof','-ActionJourney','-ActionAudioProof','-MULTIHOME=127.0.0.1')) @(
            'PACK passed rooms=8 forms=11','PACK relay key E confirmed barrier=25')
        $text=Get-Content -LiteralPath "$out\ActionJourney.log" -Raw
        $heard=[regex]::Matches($text,'ACTION_SOUND source=\d+ local=1 action=(\w+) alt=(\d+) samples=\d+')
        $order=($heard|ForEach-Object {$_.Groups[1].Value+'.'+$_.Groups[2].Value}) -join ','
        if($order -cne 'spark.0,wave.0,saltprism.0,swift.0,bastion.0,lance.1,rime.0,glacier.1,surge.0,duet.0,pulse.0'){
            throw "Unexpected launch audio across modes $order"
        }
        Write-Output "Verified all conversion actions and return to base. $order"
    }
    SaltInventory {
        # Nine full Buy windows, one per loadout. The standalone proof sets
        # sides in the two restricted rounds, prepares an injured ally and
        # moves the Veil user away from spawn before the alternate action.
        Invoke-GameCheck SaltInventory (@("$($base)PumpHouse?Front=Setup")+$game+$nullFlags+@(
            '-LobbyProof','-CatalogProof','-SaltInventory','-PulseProof','-ActionAudioProof','-MULTIHOME=127.0.0.1')) @(
            'INVENTORY denied key=0 reason=Attackers only credits=4 kit=0',
            'INVENTORY denied key=8 reason=Defenders only credits=4 kit=0',
            'INVENTORY armor key=4 kit=1 credits=0 armor=25',
            'INVENTORY restored action=pulse','INVENTORY passed kits=9 live=18 base=1')
        $text=Get-Content -LiteralPath "$out\SaltInventory.log" -Raw
        $kits='spark','wave','saltprism','skip','reach','fold','chime','knot','veil'
        $keys='One','Two','Three','Five','Six','Seven','Eight','Nine','Zero'
        $balances=4,2,0,3,1,1,1,3,2
        $expected=foreach($i in 0..8){
            $name=$kits[$i]
            $spent=[int]($name -in 'chime','veil')
            if($text -notmatch "INVENTORY buy key=$($keys[$i]) kit=$i action=$name credits=$($balances[$i]) hands=1 view=1" -or
               !$text.Contains("INVENTORY live kit=$i action=$name primary=1 toggle=1 spent=$spent")){
                throw "Missing inventory or live proof for $name in $out\SaltInventory.log"
            }
            foreach($alt in 0..$spent){
                $kind=if($name -eq 'knot'){'contact'}elseif($alt -and $spent){'utility'}else{'trace'}
                $contact=[int]($kind -ne 'contact')
                $pattern="PULSE_RECV action=$name type=$kind style=$($i+9) alt=$alt distance=([\d.]+) contact=$contact reduced=0"
                $lanes=[regex]::Matches($text,$pattern)
                $count=if($name -eq 'fold'){5}elseif($name -eq 'chime' -and $alt){2}else{1}
                if(!$spent){$count*=2}
                if($lanes.Count -ne $count){throw "Missing $kind or unexpected lane count for $name.$alt"}
                if($name -eq 'fold' -and @($lanes|ForEach-Object {$_.Groups[1].Value}|Sort-Object -Unique).Count -lt 2){
                    throw "Fold resolved to identical distances"
                }
            }
            "$name.0"
            "$name.$spent"
        }
        $contacts=[regex]::Matches($text,'PULSE_CONTACT action=(\w+) chips=(\d) delay=([\d.]+)')
        $marks=[regex]::Matches($text,'PULSE_DRAW span=0 length=([\d.]+) path=([\d.]+) valid=1')
        if($contacts.Count -ne 23 -or $marks.Count -ne 25 -or $text -match 'PULSE_DRAW span=1|PULSE_DRAW .*valid=0|PULSE_CLEAR visible=[1-9]'){
            throw 'Unexpected contact or path geometry in Salt inventory'
        }
        foreach($effect in $contacts){
            $g=$effect.Groups
            $chips=if($g[1].Value -eq 'fold'){2}else{4}
            if([int]$g[2].Value -ne $chips -or ([double]$g[3].Value -lt .038 -or [double]$g[3].Value -gt .085)){throw "Invalid contact $effect"}
        }
        foreach($mark in $marks){
            $length=[double]$mark.Groups[1].Value
            if($length -le 0 -or $length -gt 32 -or $length -ge .5*[double]$mark.Groups[2].Value){throw "Invalid glint or sweep $mark"}
        }
        $expected+='pulse.0'
        $heard=[regex]::Matches($text,'ACTION_SOUND source=\d+ local=1 action=(\w+) alt=(\d+) samples=([1-9]\d*)')
        $order=($heard|ForEach-Object {$_.Groups[1].Value+'.'+$_.Groups[2].Value}) -join ','
        if($order -cne ($expected -join ',')){throw "Wrong Salt inventory sound sequence $order"}
        Write-Output "PASS 9 Salt kits, 2 side locks, armor, 18 live actions and base return. $order"
    }
    Units {
        $tests=@('ModArena.Audio.IcePop','ModArena.Lobby.Bindings','ModArena.Lobby.Reticle','ModArena.Lobby.InactiveProfiles','ModArena.Lobby.JoinAddress','ModArena.HUD.DamageArcs','ModArena.Lobby.TopNavAndGore','ModArena.Net.LagComp','ModArena.Audio.Ambience','ModArena.Gear.SlotArt','ModArena.Gear.Cadence','ModArena.Gear.RelayWard','ModArena.Gear.StableView','ModArena.Gear.ResourceGrammar','ModArena.Gear.ResourcePolicy','ModArena.Salt.ShopLayout','ModArena.Lobby.RoomReadability','ModArena.Lobby.FlagReadout','ModArena.AI.RivalRotation','ModArena.AI.PrismOpening','ModArena.AI.BotAim','ModArena.AI.TeamTiming','ModArena.Cast.RookHair','ModArena.Cast.RelayInsignia','ModArena.Salt.Continuity','ModArena.Salt.SeatAdmission','ModArena.Salt.Series','ModArena.Gear.CircuitBudget','ModArena.Gear.CircuitPlay','ModArena.Gear.ActionAudio','ModArena.Gear.ActionBatch','ModArena.Workshop.CommunityProfiles','ModArena.Gear.Selection','ModArena.Lobby.Identity','ModArena.Gear.Armor','ModArena.Gear.Catalog','ModArena.Gear.PulseArt','ModArena.Gear.PulsePool','ModArena.Gear.CorePlay','ModArena.Lobby.Results','ModArena.Lobby.MatchFeed','ModArena.Lobby.FeedNames','ModArena.Lobby.Limits','ModArena.AI.SupplyRoutes','ModArena.Lobby.HostedTeams','ModArena.Cast.TeamCrests','ModArena.Cast.FragmentOutfit','ModArena.AI.FortressPath')
        Invoke-GameCheck Units (@("$($base)PumpHouse?Front=Setup",'-game')+$nullFlags+@('-MULTIHOME=127.0.0.1',"-ExecCmds=Automation RunTests $($tests -join '+')",'-TestExit=Automation Test Queue Empty')) @('Result=\{Success\}.*IcePop','Result=\{Success\}.*Bindings','Result=\{Success\}.*Reticle','Result=\{Success\}.*InactiveProfiles','Result=\{Success\}.*JoinAddress','Result=\{Success\}.*DamageArcs','Result=\{Success\}.*TopNavAndGore','Result=\{Success\}.*LagComp','Result=\{Success\}.*Ambience','Result=\{Success\}.*SlotArt','Result=\{Success\}.*Cadence','Result=\{Success\}.*RelayWard','Result=\{Success\}.*StableView','Result=\{Success\}.*ResourceGrammar','Result=\{Success\}.*ResourcePolicy','Result=\{Success\}.*ShopLayout','Result=\{Success\}.*RoomReadability','Result=\{Success\}.*FlagReadout','Result=\{Success\}.*RivalRotation','Result=\{Success\}.*PrismOpening','Result=\{Success\}.*BotAim','Result=\{Success\}.*TeamTiming','Result=\{Success\}.*RookHair','Result=\{Success\}.*RelayInsignia','Result=\{Success\}.*Continuity','Result=\{Success\}.*SeatAdmission','Result=\{Success\}.*Series','Result=\{Success\}.*CircuitBudget','Result=\{Success\}.*CircuitPlay','Result=\{Success\}.*ActionAudio','Result=\{Success\}.*ActionBatch','Result=\{Success\}.*CommunityProfiles','Result=\{Success\}.*Selection','Result=\{Success\}.*Identity','Result=\{Success\}.*Armor','Result=\{Success\}.*Catalog','Result=\{Success\}.*PulseArt','Result=\{Success\}.*PulsePool','Result=\{Success\}.*CorePlay','Result=\{Success\}.*Results','Result=\{Success\}.*MatchFeed','Result=\{Success\}.*FeedNames','Result=\{Success\}.*Limits','Result=\{Success\}.*SupplyRoutes','Result=\{Success\}.*HostedTeams','Result=\{Success\}.*TeamCrests','Result=\{Success\}.*FragmentOutfit','Result=\{Success\}.*FortressPath')
    }
    Catalog {
        Invoke-GameCheck Catalog (@("$($base)PumpHouse?Front=Setup")+$game+$nullFlags+@('-LobbyProof','-LocalSession','-MULTIHOME=127.0.0.1','-port=17866','-CatalogProof')) @('PACK passed rooms=8 forms=11','PACK checked id=salt action=saltprism','PACK checked id=salt action=wave','PACK checked id=relay action=bastion','PACK relay key E confirmed barrier=25','PACK checked id=circuit action=duet','PACK Circuit F4 retained Duet','PACK checked id=arena action=pulse')
    }
    Pursuit {
        foreach($map in 'Foundry','PumpHouse','Spillway'){
            Invoke-GameCheck $map (@("$base$($map)?Mode=DM?Profile=Foundry?Front=Match")+$game+$nullFlags+@('-BotMatch','-BotPatrol','-DuelBotTest')) @('DUEL movement complete','ROSTER dressed SK_Q3_(Ranger|Visor) ')
        }
    }
    default {
        $render=$nullFlags
        if($Case -eq 'Film'){
            $render=@('-LobbyFilm','-RenderOffscreen','-windowed','-ResX=1440','-ResY=810')
            New-Item -ItemType Directory -Force -Path "$root\Saved\LobbyFilm"|Out-Null
        }
        Invoke-GameCheck $Case (@("$($base)PumpHouse?Front=Setup")+$game+$render+@('-LobbyProof','-LocalSession','-MULTIHOME=127.0.0.1','-port=17866')) @('LOBBY journey passed','ROSTER dressed SK_Q3_Ranger ','ROSTER dressed SK_Q3_Visor ','ROSTER dressed SK_Variant_Cryo ','FRONT live DM')
    }
}
