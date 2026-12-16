#requires -Version 7.4
[CmdletBinding()]
param([ValidateSet('Journey','Units','Pursuit','Film','Catalog','ActionAudio','ActionMixer','ActionJourney')][string]$Case='Journey',[string]$EngineRoot="$HOME\Epic Games\UE_5.9")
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
    if($Tag -ne 'ActionMixer'){$Params+='-nosound'}
    foreach($argument in (@("$root\ModArena.uproject")+$Params+@('-NoMessaging','-NoSteam','-unattended','-NoSplash','-NoLiveCoding','-nop4','-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',"-UserDir=$out\$Tag","-AbsLog=$log"))){
        $s.ArgumentList.Add($argument)
    }
    Write-Output $log
    $p=[Diagnostics.Process]::Start($s)
    try{
        $p.BeginOutputReadLine()
        if(!$p.WaitForExit(240000)){ $p.Kill($true);throw "Timeout $Tag" }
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
    ActionAudio {
        Invoke-GameCheck ActionAudio (@("$($base)PumpHouse?Front=Setup",'-game')+$nullFlags+@('-MULTIHOME=127.0.0.1',
            '-ActionAudioReview','-ExecCmds=Automation RunTests ModArena.Gear.ActionAudio','-TestExit=Automation Test Queue Empty')) @(
            'Result=\{Success\}.*ActionAudio','ACTION_AUDIO actions=27 clips=54 hashes=54','ACTION_AUDIO_REVIEW .*clips=54')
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
    Units {
        $tests=@('ModArena.Gear.CircuitBudget','ModArena.Gear.CircuitPlay','ModArena.Gear.ActionAudio','ModArena.Workshop.CommunityProfiles','ModArena.Gear.Selection','ModArena.Lobby.Identity','ModArena.Gear.Armor','ModArena.Gear.Catalog','ModArena.Gear.PulseArt','ModArena.Gear.CorePlay','ModArena.Lobby.Results','ModArena.Lobby.MatchFeed','ModArena.Lobby.FeedNames','ModArena.Lobby.Limits','ModArena.AI.SupplyRoutes','ModArena.Lobby.HostedTeams','ModArena.Cast.TeamCrests','ModArena.Cast.FragmentOutfit','ModArena.AI.FortressPath')
        Invoke-GameCheck Units (@("$($base)PumpHouse?Front=Setup",'-game')+$nullFlags+@('-MULTIHOME=127.0.0.1',"-ExecCmds=Automation RunTests $($tests -join '+')",'-TestExit=Automation Test Queue Empty')) @('Result=\{Success\}.*CircuitBudget','Result=\{Success\}.*CircuitPlay','Result=\{Success\}.*ActionAudio','Result=\{Success\}.*CommunityProfiles','Result=\{Success\}.*Selection','Result=\{Success\}.*Identity','Result=\{Success\}.*Armor','Result=\{Success\}.*Catalog','Result=\{Success\}.*PulseArt','Result=\{Success\}.*CorePlay','Result=\{Success\}.*Results','Result=\{Success\}.*MatchFeed','Result=\{Success\}.*FeedNames','Result=\{Success\}.*Limits','Result=\{Success\}.*SupplyRoutes','Result=\{Success\}.*HostedTeams','Result=\{Success\}.*TeamCrests','Result=\{Success\}.*FragmentOutfit','Result=\{Success\}.*FortressPath')
    }
    Catalog {
        Invoke-GameCheck Catalog (@("$($base)PumpHouse?Front=Setup")+$game+$nullFlags+@('-LobbyProof','-LocalSession','-MULTIHOME=127.0.0.1','-port=17866','-CatalogProof')) @('PACK passed rooms=8 forms=11','PACK checked id=salt action=saltprism','PACK checked id=salt action=wave','PACK checked id=relay action=bastion','PACK relay key E confirmed barrier=25','PACK checked id=circuit action=duet','PACK Circuit F4 retained Duet','PACK checked id=arena action=pulse')
    }
    Pursuit {
        foreach($map in 'Foundry','PumpHouse','Spillway'){
            Invoke-GameCheck $map (@("$base$($map)?Mode=DM?Profile=Foundry?Front=Match")+$game+$nullFlags+@('-BotMatch','-BotPatrol','-DuelBotTest')) @('DUEL movement complete','ROOK dressed')
        }
    }
    default {
        $render=$nullFlags
        if($Case -eq 'Film'){
            $render=@('-LobbyFilm','-RenderOffscreen','-windowed','-ResX=1440','-ResY=810')
            New-Item -ItemType Directory -Force -Path "$root\Saved\LobbyFilm"|Out-Null
        }
        Invoke-GameCheck $Case (@("$($base)PumpHouse?Front=Setup")+$game+$render+@('-LobbyProof','-LocalSession','-MULTIHOME=127.0.0.1','-port=17866')) @('LOBBY journey passed','ROOK dressed','FRONT live DM')
    }
}
