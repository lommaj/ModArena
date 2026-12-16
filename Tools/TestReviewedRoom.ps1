#requires -Version 7.4
# Produce genuine receipts using the installer, then start isolated local
# servers with the same selected bytes the Docker launcher would provide.
[CmdletBinding()]
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(1024,65535)][int]$Port=17918,[switch]$FixtureOnly)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\CommunityHost.ps1"
$root=Split-Path $PSScriptRoot -Parent
$job=(New-Item -ItemType Directory -Path "$root\Saved\ReviewedRoom\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$editor=(Get-Item -LiteralPath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe").FullName
$binary="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$report=[ordered]@{result='incomplete';module=(Get-FileHash -LiteralPath $binary).Hash;cases=@()}
Write-Output "Reviewed room evidence in $job"

function Invoke-ReviewedProcess([string]$Name,[string[]]$GameArgs,[switch]$Reject){
    $path="$job\$Name"
    $log="$path\Game.log"
    $start=[Diagnostics.ProcessStartInfo]::new($editor)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    foreach($option in (@("$root\ModArena.uproject")+$GameArgs+@('-NoSteam','-NoMessaging','-MULTIHOME=127.0.0.1',
        '-nullrhi','-NoShaderCompile','-NoLiveCoding','-NoSplash','-nosound','-unattended','-nop4','-FORCELOGFLUSH',
        '-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        "-UserDir=$path","-AbsLog=$log"))){$start.ArgumentList.Add($option)}
    $p=[Diagnostics.Process]::Start($start)
    try{
        $p.BeginOutputReadLine()
        $deadline=(Get-Date).AddSeconds(100)
        do{
            $null=$p.WaitForExit(250)
            $text=if(Test-Path -LiteralPath $log){[string](Get-Content -LiteralPath $log -Raw)}else{''}
            if($text -match 'Fatal error|Ensure condition failed|Assertion failed'){throw "Engine failure, see $log"}
            if($Name -eq 'Export'){
                if(!$p.HasExited){continue}
                if($p.ExitCode -or $text -notmatch 'HOST_FIXTURE exported packages=4' -or
                    $text -notmatch 'Result=\{Success\}.*CommunityProfiles'){throw "Fixture export failed, see $log"}
                return
            }
            if($Reject){
                if($text -match 'FRONT stage=Room|HOST_PROFILE verified|MOD active foundry@1\.0\.0 rules=' ){throw "Unapproved room active in $Name"}
                if(!$p.HasExited){continue}
                # Windows UnrealEditor-Cmd can return zero on a graceful engine shutdown.
                # Require the explicit refusal, exit request with status 3 and actual
                # process termination without ever opening a room.
                if($text -notmatch 'HOST_PROFILE refused' -or
                   $text -notmatch 'RequestExitWithStatus\(0, 3,' -or
                   $text -notmatch 'Engine exit requested' -or $p.ExitCode -notin 0,3){
                    throw "Missing explicit host failure for $Name, exit $($p.ExitCode)"
                }
                $report.cases+=@{name=$Name;admitted=$false;code=$p.ExitCode}
                return
            }
            if($p.HasExited -or $text -match 'HOST_PROFILE refused|MOD rejected|LogTemp: Error:'){throw "Server startup failed, see $log"}
            if($text -match 'FRONT stage=Room mode=DM arena=PumpHouse' -and $text.Contains("IpNetDriver listening on port $Port")){
                if($text -notmatch 'HOST_PROFILE verified packages=4' -or !$text.Contains($report.chain)){
                    throw 'Room does not match its reviewed profile'
                }
                $sockets=@(Get-NetUDPEndpoint -OwningProcess $p.Id -ErrorAction SilentlyContinue)
                if(!$sockets.Count -or $sockets.LocalAddress -ne '127.0.0.1' -or $Port -notin $sockets.LocalPort){
                    throw 'Expected a loopback-only listening server'
                }
                $report.cases+=@{name=$Name;admitted=$true;port=$Port}
                return
            }
        }while((Get-Date) -lt $deadline)
        throw "Timeout in $Name. See $log"
    }finally{
        if(!$p.HasExited){$p.Kill($true);$null=$p.WaitForExit(10000)}
        $p.Dispose()
    }
}

try{
    $null=New-Item -ItemType Directory -Path "$job\Export"
    Invoke-ReviewedProcess Export @('/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup',
        '-game','-ArenaExportProof','-ExecCmds=Automation RunTests ModArena.Workshop.CommunityProfiles','-TestExit=Automation Test Queue Empty')
    $fixtures="$job\Export\Saved\ReviewedFixture"
    $plan=Get-ArenaReceiptPlan ProofTail $fixtures
    if($plan.Items.Count -ne 4 -or ($plan.Items.Id -join ',') -cne 'ProofBase,ProofWing,ProofLink,ProofTail' -or
       !$plan.Foundry -or $plan.Files.Count -ne 9 -or $plan.Receipt -cnotmatch '^[a-f0-9]{64}(,[a-f0-9]{64}){3}$'){
        throw 'Expected four reviewed packages with one upgraded parent'
    }
    $report.chain='foundry@1.0.0 -> community_proofbase@1.0.0 -> community_proofwing@1.0.0 -> community_prooflink@1.0.0 -> community_prooftail@1.0.0'
    $report.review=$plan.Review
    if(!$FixtureOnly){
        foreach($case in 'Matching','Stale','MissingParent','Unmanaged','Changed'){
            if(Get-NetUDPEndpoint -LocalPort $Port -ErrorAction SilentlyContinue){throw "Port $Port occupied"}
            $dest=(New-Item -ItemType Directory -Path "$job\$case\Saved\CommunityMods").FullName
            $pin=$plan.Receipt
            $stage=New-ArenaHostStage ProofTail $fixtures $pin $plan.Review
            try{
                foreach($name in $stage.Names){
                    if($case -eq 'MissingParent' -and $name.StartsWith('ProofWing.')){continue}
                    if($case -eq 'Unmanaged' -and $name -eq 'ProofLink.profile.json.pin'){continue}
                    [IO.File]::Copy("$($stage.Path)\$name","$dest\$name",$false)
                }
            }finally{Remove-ArenaHostStage $stage}
            if($case -eq 'Stale'){$pin=('0'*64)+$pin.Substring(64)}
            if($case -eq 'Changed'){[IO.File]::AppendAllText("$dest\ProofWing.profile.json",' ')}
            $argsForHost=@('/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Profile=Community_ProofTail?Mode=DM?Front=Room',
                '-server',"-port=$Port",'-HumansOnly','-ArenaMaxPlayers=2',"-ArenaHostReceipt=$pin")
            Invoke-ReviewedProcess $case $argsForHost -Reject:($case -ne 'Matching')
            Write-Output "PASS $case"
        }
    }
    if((Get-ArenaReceiptPlan ProofTail $fixtures).Review -cne $report.review -or (Get-FileHash $binary).Hash -ne $report.module){
        throw 'Fixtures or editor changed during test'
    }
    $report.result='passed'
}finally{
    $report|ConvertTo-Json -Depth 5|Set-Content -LiteralPath "$job\report.json"
}
Write-Output $fixtures
