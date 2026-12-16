#requires -Version 5.1
[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
# Supply the same answers as the desktop prompt without starting WSL or networking.
function Read-Host([string]$Prompt){
    if(!$answers.Count){throw "Unexpected prompt $Prompt"}
    $answers.Dequeue()
}
function Test-HostConfiguration([string[]]$Responses,[hashtable]$Expected,[string]$Problem=''){
    $answers=[Collections.Generic.Queue[string]]::new($Responses)
    try{
        $plan=& "$PSScriptRoot\HostParty.ps1" -ShowSettings 6>$null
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
"PASS 12 desktop server configurations and refusal cases"
