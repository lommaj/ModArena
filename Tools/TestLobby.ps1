#requires -Version 7.4
[CmdletBinding()]
param([ValidateSet('Journey','Units','Pursuit','Film','Catalog')][string]$Case='Journey',[string]$EngineRoot="$HOME\Epic Games\UE_5.9")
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
    foreach($argument in (@("$root\ModArena.uproject")+$Params+@('-NoMessaging','-NoSteam','-nosound','-unattended','-NoSplash','-NoLiveCoding','-nop4','-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',"-UserDir=$out\$Tag","-AbsLog=$log"))){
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
    Units {
        $tests=@('ModArena.Workshop.CommunityProfiles','ModArena.Gear.Selection','ModArena.Lobby.Identity','ModArena.Gear.Armor','ModArena.Gear.Catalog','ModArena.Gear.PulseArt','ModArena.Gear.CorePlay','ModArena.Lobby.Results','ModArena.Lobby.MatchFeed','ModArena.Lobby.FeedNames','ModArena.Lobby.Limits','ModArena.AI.SupplyRoutes','ModArena.Lobby.HostedTeams','ModArena.Cast.TeamCrests','ModArena.AI.FortressPath')
        Invoke-GameCheck Units (@("$($base)PumpHouse?Front=Setup",'-game')+$nullFlags+@('-MULTIHOME=127.0.0.1',"-ExecCmds=Automation RunTests $($tests -join '+')",'-TestExit=Automation Test Queue Empty')) @('Result=\{Success\}.*CommunityProfiles','Result=\{Success\}.*Selection','Result=\{Success\}.*Identity','Result=\{Success\}.*Armor','Result=\{Success\}.*Catalog','Result=\{Success\}.*PulseArt','Result=\{Success\}.*CorePlay','Result=\{Success\}.*Results','Result=\{Success\}.*MatchFeed','Result=\{Success\}.*FeedNames','Result=\{Success\}.*Limits','Result=\{Success\}.*SupplyRoutes','Result=\{Success\}.*HostedTeams','Result=\{Success\}.*TeamCrests','Result=\{Success\}.*FortressPath')
    }
    Catalog {
        Invoke-GameCheck Catalog (@("$($base)PumpHouse?Front=Setup")+$game+$nullFlags+@('-LobbyProof','-LocalSession','-MULTIHOME=127.0.0.1','-port=17866','-CatalogProof')) @('PACK passed rooms=7 forms=10','PACK checked id=salt action=saltprism','PACK checked id=salt action=wave','PACK checked id=relay action=bastion','PACK relay key E confirmed barrier=25','PACK checked id=arena action=pulse')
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
