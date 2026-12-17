#requires -Version 5.1
[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
# Supply the same answers as the desktop prompt without starting WSL or networking.
function Read-Host([string]$Prompt){
    if(!$answers.Count){throw "Unexpected prompt $Prompt"}
    $answers.Dequeue()
}
function Test-HostConfiguration([string[]]$Responses,[hashtable]$Expected,[string]$Problem='',[switch]$Conversions,
    [Alias('Release')][ValidateSet('Base','Echo','Circuit','MissingHeader','MissingLabel','Extended')][string]$FixtureKind='Base'){
    $answers=[Collections.Generic.Queue[string]]::new($Responses)
    # Exercise the real menu against simulated release metadata. Never read
    # or replace the installed desktop pair or rely on the live source tree.
    function Test-Path([string]$LiteralPath,[string]$PathType){
        if($LiteralPath.EndsWith('\Saved\DesktopPair.json')){return $FixtureKind -ne 'Base'}
        if($LiteralPath -ceq 'X:\Fixture\Project\Source\ModArena\ArenaFreeze.cpp'){return $FixtureKind -eq 'Extended'}
        if($LiteralPath -ceq 'X:\Fixture\Project\Source\ModArena\Conversion\CircuitMode.h' -and $PathType -eq 'Leaf'){
            return $FixtureKind -in 'Circuit','MissingLabel','Extended'
        }
        if($LiteralPath -ceq 'X:\Fixture\Project\Source\ModArena\Conversion\SaltRun.cpp' -and $PathType -eq 'Leaf'){
            return $FixtureKind -in 'Circuit','Extended'
        }
        throw "Unexpected fixture lookup $LiteralPath"
    }
    function Get-Content([string]$LiteralPath,[switch]$Raw){
        if($Raw -and $LiteralPath -ceq 'X:\Fixture\Project\Source\ModArena\ArenaFreeze.cpp'){return 'ICE reset round='}
        if($Raw -and $LiteralPath -ceq 'X:\Fixture\Project\Source\ModArena\Conversion\SaltRun.cpp'){
            if($FixtureKind -eq 'Extended'){return 'Record(TEXT("salt.overtime"),Salt,4);'}
            if($FixtureKind -eq 'Circuit'){return 'Record(TEXT("salt.round"),Salt,2);'}
            throw 'Read missing Salt Run source'
        }
        if(!$Raw -or !$LiteralPath.EndsWith('\Saved\DesktopPair.json')){throw 'Unexpected fixture read'}
        $fixture=@{Snapshot='Fixture';ImageTag='player-0123456789ab';PackageRoot='X:\Fixture'}
        if($FixtureKind -in 'Echo','MissingLabel'){$fixture.Conversions='SALTRUN,RELAY,SURGE'}
        else{$fixture.Conversions='SALTRUN,RELAY,SURGE,CIRCUIT'}
        $fixture|ConvertTo-Json
    }
    try{
        $plan=& "$PSScriptRoot\HostParty.ps1" -ShowSettings -PreviewConversions:$Conversions 6>$null
        if($Problem){throw 'Incorrectly accepted invalid room'}
    }catch{
        if($Problem -and $_.Exception.Message -like "$Problem*"){return}
        throw
    }
    if($answers.Count){throw 'Unused response'}
    foreach($key in $Expected.Keys){
        if($plan[$key] -cne $Expected[$key]){throw "Wrong $key in $($Responses -join ',')"}
    }
}
Test-HostConfiguration @('','','','','') @{Mode='DM';Profile='Foundry';Arena='PumpHouse';Goal=0;TimeLimit=600;Switches=0}
Test-HostConfiguration @('','ctf','cableworks','3','y','orbit','0','Y','N','','Y') @{Mode='CTF';Profile='Orbit';Arena='Cableworks';Goal=3;TimeLimit=0;Switches=9}
Test-HostConfiguration @('','CTF','','5','') @{Arena='Sunlock';Goal=5}
Test-HostConfiguration @('','TDM','Spillway','30','Y','','60','Y','Y','Y','Y') @{Arena='Spillway';Goal=30;TimeLimit=3600;Switches=15}
Test-HostConfiguration @('','FREEZE','Foundry','Y','','','Y','Y','') @{Mode='FREEZE';Goal=0;Switches=6}
Test-HostConfiguration @('','INSTAFREEZE','','') @{Mode='INSTAFREEZE';Goal=0;Switches=0}
Test-HostConfiguration @('','DM','Sunlock') @{} 'Unknown arena'
Test-HostConfiguration @('','','','31') @{} 'Choose a score'
Test-HostConfiguration @('','','','','Y','','61') @{} 'Choose 0'
Test-HostConfiguration @('','','','','Y','custom') @{} 'Unknown profile'
Test-HostConfiguration @('','Unknown') @{} 'Unknown mode'
Test-HostConfiguration @('WAN') @{} 'Expected Enter'
Test-HostConfiguration @('','SALTRUN','') @{Mode='SALTRUN';Profile='Foundry';Arena='Saltworks';Goal=2;TimeLimit=0;Switches=0} -Conversions
Test-HostConfiguration @('','SALTRUN','Y','Orbit','Y','','Y','Y') @{Profile='Orbit';Goal=2;TimeLimit=0;Switches=13} -Conversions
Test-HostConfiguration @('','RELAY','','3','') @{Mode='RELAY';Arena='Sunlock';Goal=3} -Conversions
Test-HostConfiguration @('','RELAY','Cableworks','2','Y','','0','','Y','','') @{Arena='Cableworks';Goal=2;TimeLimit=0;Switches=2} -Conversions
Test-HostConfiguration @('','RELAY','Foundry') @{} 'Unknown arena' -Conversions
Test-HostConfiguration @('','SURGE','','') @{Mode='SURGE';Arena='Conduit';Profile='Surge';Goal=0;Switches=2} -Conversions
Test-HostConfiguration @('','SURGE','5','Y','2','Y','','Y') @{Arena='Conduit';Goal=5;TimeLimit=120;Switches=11} -Conversions
Test-HostConfiguration @('','CIRCUIT') @{} 'Unknown mode'
Test-HostConfiguration @('','CIRCUIT') @{} 'Unknown mode' -Release Echo
Test-HostConfiguration @('','CIRCUIT') @{} 'Unknown mode' -Release MissingHeader
Test-HostConfiguration @('','CIRCUIT') @{} 'Unknown mode' -Release MissingLabel
Test-HostConfiguration @('','RELAY','','3','') @{Mode='RELAY';Arena='Sunlock'} -Release Echo
Test-HostConfiguration @('','SURGE','','') @{Mode='SURGE';Arena='Conduit';Switches=2} -Release Circuit
Test-HostConfiguration @('','circuit','','','') @{Mode='CIRCUIT';Profile='Foundry';Arena='PumpHouse';Switches=0;Goal=0;TimeLimit=600} -Release Circuit
Test-HostConfiguration @('','Circuit','foundry','1','') @{Mode='CIRCUIT';Arena='Foundry';Goal=1} -Release Circuit
Test-HostConfiguration @('','CIRCUIT','Spillway','30','Y','0','Y','Y','Y','Y') @{Arena='Spillway';Profile='Foundry';Goal=30;TimeLimit=0;Switches=15} -Release Circuit
Test-HostConfiguration @('','CIRCUIT','Sunlock') @{} 'Unknown arena' -Release Circuit
Test-HostConfiguration @('','CIRCUIT','Conduit') @{} 'Unknown arena' -Release Circuit
# Older conversions may lack the source entirely or predate extended series.
# Both must still accept the old movement responses immediately after Profile.
Test-HostConfiguration @('','SALTRUN','Y','','Y','','','') @{Goal=2;Switches=1} -Release Echo
Test-HostConfiguration @('','SALTRUN','Y','Orbit','Y','','Y','Y') @{Goal=2;Profile='Orbit';Switches=13} -Release Circuit
Test-HostConfiguration @('','SALTRUN','') @{Goal=2;TimeLimit=0} -Release Extended
Test-HostConfiguration @('','SALTRUN','Y','','','','','','') @{Goal=2;TimeLimit=0;Switches=0} -Release Extended
Test-HostConfiguration @('','SALTRUN','Y','Orbit','2','','Y','','Y') @{Goal=2;Profile='Orbit';Switches=10} -Release Extended
Test-HostConfiguration @('','SALTRUN','Y','','3','','','','') @{Mode='SALTRUN';Arena='Saltworks';Profile='Foundry';Goal=3;TimeLimit=0;Switches=0} -Release Extended
Test-HostConfiguration @('','saltrun','y','orbit',' 3 ','y','n','y','y') @{Goal=3;Profile='Orbit';Switches=13;TimeLimit=0} -Release Extended
Test-HostConfiguration @('','SALTRUN','Y','','1') @{} 'Choose 2 or 3' -Release Extended
Test-HostConfiguration @('','SALTRUN','Y','','4') @{} 'Choose 2 or 3' -Release Extended
Test-HostConfiguration @('','SALTRUN','Y','','03') @{} 'Choose 2 or 3' -Release Extended
Test-HostConfiguration @('','RELAY','','3','Y','','10','','','','') @{Mode='RELAY';Goal=3;TimeLimit=600} -Release Extended
Test-HostConfiguration @('','FREEZE','','','') @{Goal=3;TimeLimit=0} -Release Extended
Test-HostConfiguration @('','INSTAFREEZE','','5','') @{Goal=5;TimeLimit=0} -Release Extended
Test-HostConfiguration @('','FREEZE','','2') @{} 'Choose 3 to 30' -Release Extended
Test-HostConfiguration @('','INSTAFREEZE','','31') @{} 'Choose 3 to 30' -Release Extended
Test-HostConfiguration @('','Modern Strike','') @{Mode='SALTRUN';Arena='Saltworks'} -Release Extended
Test-HostConfiguration @('','Squad Fortress','','','') @{Mode='RELAY';Arena='Sunlock'} -Release Extended
Test-HostConfiguration @('','Unreal Shooter','','','') @{Mode='CIRCUIT';Arena='PumpHouse'} -Release Extended
"PASS 48 desktop server configurations and refusal cases"
