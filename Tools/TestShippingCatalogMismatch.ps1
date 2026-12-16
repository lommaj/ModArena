#requires -Version 7.4
# Local QA only. Leave one verified player in the room while an empty install
# and a same-version alternate selection try to occupy the other seat.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9_-]{1,22}\z')][string]$Snapshot,
    [Parameter(Mandatory)][ValidatePattern('^qa-[a-z0-9][a-z0-9-]{0,40}\z')][string]$ImageTag,
    [Parameter(Mandatory)][string]$ReviewedFixture,
    [Parameter(Mandatory)][string]$AlternateFixture,
    [switch]$PassThru
)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\ShippingWindow.ps1"
. "$PSScriptRoot\ShippingReviewed.ps1"
$PackageRoot=(Get-Item -LiteralPath $PackageRoot).FullName
$approved=(Get-Item -LiteralPath $ReviewedFixture).FullName
$alternate=(Get-Item -LiteralPath $AlternateFixture).FullName
$vector=Get-ShippingCatalogVector
$plan=Get-ShippingReviewedPlan $approved -CatalogPack
$other=Get-ArenaReceiptPlan CrestDuel $alternate
$otherLeaf='b30c330b2e6e98dc5121bc7abab432380e50518a754d615cdabc140a720fe69a'
if($other.CatalogMask -ne 11 -or $other.Items.Count -ne 1 -or $other.Files.Count -ne 2 -or
   $other.Review -cne '484BAC2142568CDC9607B41E8E396ABCAC6F8CC505F23CDB9CBF58FF3C3C7BD9' -or
   $other.Receipt -cne '6e930547febae404c430a2b5b62da4ac28ebb4b7648a6313da659d6326c0cc5c'){
    throw 'Expected the mask 11 fixture from TestCatalogPack.ps1 -Export -Alternate'
}
if(Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue){throw 'Loopback UDP 7777 is occupied'}
if(& "$PSScriptRoot\DockerArena.ps1" -Step Status -ImageTag $ImageTag -Port 7777){throw 'An isolated QA container is already present'}
$proof=New-ShippingProof $PackageRoot CatalogMismatch -InstallPair
$stopFile="$($proof.Dir)\stop.txt"
$serverLog="$($proof.Dir)\Server.log"
$container="modarena-local-7777-$ImageTag"
$proof.Report.snapshot=$Snapshot
$proof.Report.image="modarena-server:$ImageTag"
$proof.Report.reviews=@($plan.Review,$other.Review)
$proof.Report.receipts=@($plan.Receipt,$other.Receipt)
$denial='LogNet: PreLogin failure: Open Mods for CrestDuel@1.0.0. Retry.'
$ready='LogNet: Join succeeded:'
$job=$null

function Confirm-CatalogRequests([string]$Text,[int]$Rejected){
    $requests=[regex]::Matches($Text,'LogNet: Login request: ([^\r\n]+)')
    if($Text -match 'HOST_PROFILE refused|MOD rejected|Actor channel failed|Ensure condition failed|Fatal error|ROOM dedicated (ready|countdown)|FRONT live|SESSION joined slot=1' -or
       [regex]::Matches($Text,'HOST_PROFILE verified packages=1\b').Count -ne 1 -or
       [regex]::Matches($Text,'MOD active foundry@1\.0\.0 -> community_crestduel@1\.0\.0 rules=142e5282ca1ad4d4832e32904991ac5d\b').Count -ne 1 -or
       [regex]::Matches($Text,'ARENA COMMUNITY_CRESTDUEL opponents=0 speed=950\b').Count -ne 1 -or
       [regex]::Matches($Text,'SESSION joined slot=0 players=1\b').Count -ne 1 -or
       [regex]::Matches($Text,[regex]::Escape($ready)).Count -ne 1 -or
       [regex]::Matches($Text,'PreLogin failure:').Count -ne $Rejected -or
       [regex]::Matches($Text,[regex]::Escape($denial)).Count -ne $Rejected -or
       $requests.Count -ne (1+$Rejected)){throw "Expected one seat and $Rejected precise CrestDuel refusals"}
    for($n=0;$n -lt $requests.Count;++$n){
        $line=$requests[$n].Groups[1].Value
        $equipment=[regex]::Matches($line,'\?ArenaEquipment=([^?\s]*)','IgnoreCase')
        $pins=[regex]::Matches($line,'\?(ArenaCommunity|ArenaBases)=([^?\s]*)','IgnoreCase')
        if($equipment.Count -ne 1 -or $equipment[0].Value -cne "?ArenaEquipment=$($vector.Equipment)"){
            throw "Client $n has an unrelated base catalog mismatch"
        }
        if($n -eq 1){
            if($pins.Count){throw 'Plain guest offered a community profile'}
        }else{
            $expected=if($n -eq 0){$vector.Leaf}else{$otherLeaf}
            if($pins.Count -ne 1 -or $pins[0].Value -cne "?ArenaCommunity=$expected"){
                throw "Client $n did not offer its expected reviewed selection"
            }
        }
    }
}

function Wait-CatalogRequests([int]$Rejected){
    $pattern=if($Rejected){$denial}else{$ready}
    $until=(Get-Date).AddSeconds(40)
    do{
        if($job.State -ne 'Running' -or (Get-Date) -gt $until){throw "No server response for case $Rejected"}
        Wait-ShippingStep $proof 320
        $text=(& wsl.exe -d ModArenaDocker -u root --exec docker logs $container 2>&1) -join [Environment]::NewLine
        if($LASTEXITCODE){throw 'Could not read the isolated server log'}
        if([regex]::Matches($text,'PreLogin failure:').Count -gt $Rejected){throw 'Unexpected refusal'}
    }until([regex]::Matches($text,[regex]::Escape($pattern)).Count -ge [Math]::Max(1,$Rejected) -and
           [regex]::Matches($text,'UNetConnection::Close:').Count -ge $Rejected)
    Confirm-CatalogRequests $text $Rejected
}

function Test-CatalogSeat($Client,[int]$Port=0){
    if(!$Client.UI.Find()){throw "Lost $($Client.Name) window"}
    $udp=@(Get-NetUDPEndpoint |Where-Object OwningProcess -eq $Client.UI.Game.Id)
    if($Port -eq 0){
        if($udp.Count){throw 'Rejected or departed player retained a socket'}
        return
    }
    if($udp.Count -ne 1 -or $udp[0].LocalAddress -ne '127.0.0.1' -or ($Port -gt 0 -and $udp[0].LocalPort -ne $Port)){
        throw 'Matching player lost the original loopback connection'
    }
    $Client.Report.playPort=$udp[0].LocalPort
}

function Exit-RefusedGuest($Guest){
    # A failed pending connection closes before the replacement setup map
    # accepts input. A closed UDP socket alone does not establish menu focus.
    Wait-ShippingStep $proof 9000
    Test-CatalogSeat $Guest
    Test-CatalogSeat $first $originalPort
    # As in the replacement test, use the setup shortcut independent of the
    # selected row. Back from Join explicitly resets Setup to row zero.
    # No Enter is sent on Join, so this can't make a second connection.
    Send-ShippingKeys $proof $Guest J,Escape
    Test-CatalogSeat $Guest
    if(Get-ChildItem -LiteralPath $Guest.Dir -File -Recurse -Filter '*.jsonl'){
        throw 'Unexpected solo session on a refused guest'
    }
    Exit-ShippingSetup $proof $Guest
    Test-CatalogSeat $first $originalPort
}

try{
    $argsForRoom=@{Snapshot=$Snapshot;ArchiveName="Archive$Snapshot";ImageTag=$ImageTag;PackageRoot=$PackageRoot
        CommunityId=$plan.Id;CommunityRoot=$approved;HostReview=$plan.Review;HostReceipt=$plan.Receipt
        StopFile=$stopFile;ServerLog=$serverLog}
    $job=Start-ThreadJob -ArgumentList $PSScriptRoot,$argsForRoom -ScriptBlock {
        param($tools,$settings)
        $ErrorActionPreference='Stop'
        & "$tools\DockerArena.ps1" -Step Play -Port 7777 -Mode DM -Arena Foundry -Goal 1 -Profile Foundry @settings
    }
    try{
        $until=(Get-Date).AddSeconds(240)
        while(!($job.Output -match 'Windows UDP 127\.0\.0\.1:7777 to ModArenaDocker 127\.0\.0\.1:7777')){
            if($job.State -notin 'Running','NotStarted' -or (Get-Date) -gt $until){throw 'Loopback server did not start'}
            Start-Sleep -Milliseconds 400
        }
        $first=Start-ShippingClient $proof First -ReviewedFiles $plan.Files
        Test-CatalogSeat $first
        Send-ShippingKeys $proof $first M,Left,Down,Enter,J,Enter
        Wait-CatalogRequests 0
        Wait-ShippingStep $proof 1800
        Test-CatalogSeat $first -Port (-1)
        $originalPort=$first.Report.playPort
        foreach($case in 1,2){
            if($case -eq 1){
                $guest=Start-ShippingClient $proof Second
                if(Test-Path -LiteralPath "$($guest.Dir)\Saved\CommunityMods\CrestDuel.profile.json"){throw 'Unexpected guest install'}
            }else{
                $guest=Start-ShippingClient $proof Third -ReviewedFiles $other.Files
                Send-ShippingKeys $proof $guest M,Left,Down,Enter
            }
            Test-CatalogSeat $guest
            Send-ShippingKeys $proof $guest J,Enter
            Wait-CatalogRequests $case
            Exit-RefusedGuest $guest
            Write-Host "$($guest.Name) refused and returned to setup. First remains connected."
        }
        Test-CatalogSeat $first $originalPort
        Send-ShippingKeys $proof $first Escape
        Wait-ShippingStep $proof 3600
        Test-CatalogSeat $first
        Exit-ShippingSetup $proof $first
    }finally{
        [IO.File]::WriteAllText($stopFile,'stop')
        $null=Wait-Job -Job $job -Timeout 100
        if($job.State -in 'NotStarted','Running'){throw "Server did not stop. Review $($proof.Dir)"}
        try{Receive-Job -Job $job |Set-Content -LiteralPath "$($proof.Dir)\Bridge.log"}
        finally{Remove-Job -Job $job}
    }
    if(& "$PSScriptRoot\DockerArena.ps1" -Step Status -ImageTag $ImageTag -Port 7777){throw 'QA container still present'}
    if(Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue){throw 'UDP relay still present'}
    Confirm-CatalogRequests (Get-Content -LiteralPath $serverLog -Raw) 2
    $proof.Report.server=[ordered]@{logSha256=(Get-FileHash -LiteralPath $serverLog).Hash;admitted=1;denied=2;
        profile='CrestDuel@1.0.0';approvedMask=7;alternateMask=11;reason=$denial}
    $proof.Report.result='passed'
}finally{
    Close-ShippingProof $proof
}
if($PassThru){[pscustomobject]@{Run=(Split-Path -Leaf $proof.Dir);Admitted=1;Denied=2};return}
"PASS approved selection admitted. Plain and mismatched selections refused. $($proof.Dir)\report.json"
