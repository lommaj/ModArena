#requires -Version 7.4
# Fresh ZIP. Default checks an included example. -Switchback exports a reviewed
# numeric preset to a new user inbox. No gameplay commands or clipboard use.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$PackageRoot,[switch]$Switchback)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\ShippingWindow.ps1"
. "$PSScriptRoot\ShippingSolo.ps1"
. "$PSScriptRoot\CommunityHost.ps1"
$proof=New-ShippingProof $PackageRoot RecipeFiles -InstallPair
try{
    $src="$PackageRoot\Test installs\First\Archive\Windows\Examples\CadenceDuel.json"
    $player=Start-ShippingClient $proof First
    $id='CadenceDuel'
    $map='PumpHouse'
    if($Switchback){
        $id='Switchback'
        $map='Sunlock'
        $inbox=(New-Item -ItemType Directory -Path "$($player.Dir)\Saved\ModInbox").FullName
        & "$PSScriptRoot\ContentPlan\ExportExample.ps1" -Work "$($proof.Dir)\Example" -Inbox $inbox
        $src="$inbox\Switchback.json"
    }
    $profile='COMMUNITY_'+$id.ToUpperInvariant()
    $digest=(Get-FileHash -LiteralPath $src).Hash
    $root="$($player.Dir)\Saved\CommunityMods"
    $file="$root\$id.profile.json"
    Send-ShippingKeys $proof $player M,Up,Up,Enter
    if($Switchback){Send-ShippingKeys $proof $player Right,Right,Right,Right}
    Send-ShippingKeys $proof $player Down,Enter,Escape
    if(Test-Path -LiteralPath $file){throw 'Cancel published a profile'}
    Send-ShippingKeys $proof $player Down,Enter,Enter,Left
    if(Test-Path -LiteralPath $file){throw 'Review published a profile'}
    # This is a local file. Right clamps at the last of its detail pages.
    Send-ShippingKeys $proof $player Right,Right,Right,Right,Right,Down,Enter
    if(!(Test-Path -LiteralPath "$file.pin") -or (Get-FileHash -LiteralPath $file).Hash -cne $digest){
        throw 'Expected the exact reviewed recipe and a managed receipt'
    }
    $plan=Get-ArenaReceiptPlan $id $root
    if($Switchback -and ($plan.Items.Count -ne 1 -or $plan.Items[0].Rules -cne 'Goal=5, Gravity=1.3, Speed=930' -or
        $plan.Items[0].Rights -cnotmatch '0895b6bf2d9e5ea315d5cccf60276d556c231938f4663a6cb9378b82bae0a73c')){
        throw 'Missing resolved settings or package provenance'
    }
    if((!$Switchback -and $plan.CatalogIntervals -cne '700:920|850:1200|125:240') -or $plan.Items[0].Origin -cne 'local'){
        throw 'Unexpected local plan'
    }
    if(@(Get-ShippingStats $player).Count){throw 'The file should not start a game on install'}
    $proof.Report.example=$digest
    $proof.Report.receipt=$plan.Receipt
    Send-ShippingKeys $proof $player Down,Enter
    if($Switchback){Send-ShippingKeys $proof $player Down,Right,Right,Up}
    Send-ShippingKeys $proof $player Enter
    $deadline=(Get-Date).AddSeconds(38)
    do{
        Wait-ShippingStep $proof 440
        $rows=@(Get-ShippingStats $player)
        if($player.UI.Game.HasExited -or (Get-Date) -gt $deadline){throw "Expected a score under $id"}
    }until('score.frags' -in $rows.event)
    $first=$rows|Where-Object event -eq score.frags|Select-Object -First 1
    if(!$Switchback){$null=Confirm-ShippingSoloRoster $PackageRoot $rows $first}
    else{
        $joins=@($rows|Where-Object event -eq participant.join)
        if(!@($joins|Where-Object value -eq 0).Count -or !@($joins|Where-Object value -eq 1).Count){
            throw 'Expected two teams in the fortress'
        }
    }
    if($rows[0].event -cne 'round.open' -or $rows[0].profile -cne $profile -or $rows[0].map -cne $map){
        throw 'Selected example was not used for play'
    }
    Send-ShippingKeys $proof $player Escape,Down,Down,Enter
    $deadline=(Get-Date).AddSeconds(16)
    do{
        Wait-ShippingStep $proof 420
        $rows=@(Get-ShippingStats $player)
        if($player.UI.Game.HasExited -or (Get-Date) -gt $deadline){throw 'No return to lobby'}
    }until($rows[-1].event -ceq 'round.close')
    $seq=0
    foreach($row in $rows){
        if($row.seq -ne (++$seq) -or $row.session -ne $rows[0].session -or $row.profile -cne $profile -or
          (!$Switchback -and $row.event -eq 'gear.use' -and $row.value -notin 0,1,2)){throw 'Unexpected event or item outside the selected catalog'}
    }
    if('gear.use' -notin $rows.event){throw 'No item usage in the round'}
    $proof.Report.events=$seq
    $proof.Report.botScoreMs=$first.ms
    Wait-ShippingStep $proof 4500
    # Restore stock, reopen at the first bundled entry, wrap to the one installed profile and remove it.
    Send-ShippingKeys $proof $player M,Down,Down,Enter,M,Left,Down,Down,Down,Down,Enter
    if((Test-Path -LiteralPath $file) -or (Test-Path -LiteralPath "$file.pin") -or (Get-FileHash -LiteralPath $src).Hash -cne $digest){
        throw 'Removal should affect only the local installation'
    }
    Send-ShippingKeys $proof $player Escape
    Exit-ShippingSetup $proof $player
    if($player.Report.sockets.Count){throw 'Offline play opened a socket'}
    $null=Test-ShippingInstall $PackageRoot First
    $proof.Report.result='passed'
}finally{
    Close-ShippingProof $proof
}
"PASS $id cancel, review, install, play, restore and removal in $($proof.Dir)"
