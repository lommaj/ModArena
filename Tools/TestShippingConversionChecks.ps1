#requires -Version 7.4
$ErrorActionPreference='Stop'
. "$PSScriptRoot/ShippingConversionChecks.ps1"
function Assert-Rejected($Action,[string]$Pattern){
    try{& $Action | Out-Null}
    catch{if($_.Exception.Message -match $Pattern){return};throw}
    throw "Expected failure matching $Pattern"
}
$discovery=@{LocalAddress='0.0.0.0';LocalPort=17869}
$game=@{LocalAddress='127.0.0.1';LocalPort=51822}
$foreign=@{LocalAddress='0.0.0.0';LocalPort=51822}
Get-ConversionPort @() $false 0 Test
Get-ConversionPort @($discovery) $false 0 Test
if((Get-ConversionPort @($game) $true 0 Test) -ne 51822 -or
   (Get-ConversionPort @($discovery,$game) $true 51822 Test) -ne 51822){throw 'Game socket was not retained'}
Assert-Rejected {Get-ConversionPort @($game) $false 51822 Test} 'outside play'
Assert-Rejected {Get-ConversionPort @($discovery,$foreign) $true 0 Test} 'stable loopback'
Assert-Rejected {Get-ConversionPort @($discovery) $true 0 Test} 'stable loopback'
Assert-Rejected {Get-ConversionPort @($game) $true 1234 Test} 'stable loopback'
Assert-Rejected {Get-ConversionPort @($game,$game) $true 0 Test} 'stable loopback'
Assert-Rejected {Get-ConversionPort @($discovery,$discovery) $false 0 Test} 'duplicate discovery'
$stage='FRONT stage=Room'
$id='cf38cc5ac2ee400c828ac4acd6632734'
$room="$stage`nGame class is 'SaltRunMode'`nLOCATION Saltworks practice=0"
function Wait-ConversionMarker($Pattern){
    if($Pattern -eq $stage){return $room}
    if($stream -notmatch $Pattern){throw "Timeout waiting for $Pattern"}
    $stream
}
$stream="$room`nSTATS session=$id"
if((Wait-ConversionSession $stage SaltRunMode Saltworks) -cne $id){throw 'Delayed ID was lost'}
Assert-Rejected {Wait-ConversionSession $stage RelayMode Saltworks} 'game class'
Assert-Rejected {Wait-ConversionSession $stage SaltRunMode Sunlock} 'Expected arena'
foreach($stream in $room,"$room`nSTATS session=bogus"){
    Assert-Rejected {Wait-ConversionSession $stage SaltRunMode Saltworks} 'Timeout waiting for STATS'
}
'PASS discovery, stable game port, invalid listeners, delayed and missing session, class and map'
