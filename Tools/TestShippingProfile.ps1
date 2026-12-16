#requires -Version 7.4
# Keyboard-only Shipping profile journey. Both launches share one fresh -UserDir.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$PackageRoot)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\ShippingWindow.ps1"

function Restart-ShippingProfileClient($Proof,$First){
    # Start-ShippingClient always creates a fresh directory. Use the same
    # isolated desktop helper with the first process's exact user directory.
    if(!$First.Report.normalExit -or !$First.UI.Game.HasExited -or
       $First.Dir -ne (Join-Path $Proof.Dir 'Player')){throw 'Initial session did not exit cleanly'}
    if((Get-FileHash -LiteralPath $Proof.Exe).Hash -ne $Proof.Report.sha256){throw 'Shipping executable changed'}
    $ui=[ArenaWindowSession]::new($Proof.Exe,$First.Dir,$Proof.Options)
    $report=[ordered]@{client='Restart';pid=$ui.Game.Id;samples=0;sockets=@();normalExit=$false}
    $client=[pscustomobject]@{Dir=$First.Dir;Name='Restart';UI=$ui;Report=$report}
    $Proof.Clients+=$client
    $Proof.Report.observations+=$report
    $until=(Get-Date).AddSeconds(70)
    while(!$ui.Find()){
        if($ui.Game.HasExited -or (Get-Date) -gt $until){throw 'Missing restart game window'}
        Wait-ShippingStep $Proof 300
    }
    $report.hwnd=$ui.Window.ToInt64()
    Write-Host "Restart found UnrealWindow $($report.hwnd)"
    Wait-ShippingStep $Proof 9000
    if(!$ui.Find()){throw 'Restart window lost'}
    $client
}

function Read-ShippingIdentity([string]$Settings){
    $values=@{}
    if(!(Test-Path -LiteralPath $Settings -PathType Leaf)){return $values}
    $inProfile=$false
    foreach($line in Get-Content -LiteralPath $Settings){
        $text=$line.Trim()
        if($text -match '^\[.*\]$'){
            $inProfile=$text -eq '[ModArena.Identity]'
        }elseif($inProfile -and $text -match '^(Avatar|Style|Display|Team)\s*=\s*(.*)$'){
            $key=$Matches[1]
            if($values.ContainsKey($key)){throw "Duplicate profile key $key"}
            $values[$key]=$Matches[2].Trim('"')
        }
    }
    return $values
}

function Assert-ShippingIdentity($Proof,$Client,[string]$Phase,[int]$Style,[string]$Avatar){
    $settings=Join-Path $Client.Dir 'Saved\Config\Windows\GameUserSettings.ini'
    $profile=Read-ShippingIdentity $settings
    $Proof.Report.checks+=[ordered]@{phase=$Phase;client=$Client.Name;identity=$profile}
    if($profile.Count -ne 4 -or $profile.Display -cne 'Player' -or $profile.Team -cne '1' -or
       $profile.Style -cne [string]$Style -or $profile.Avatar -cne $Avatar){
        throw "$Phase expected $Avatar, style $Style, blue preference and default alias. Observed $($profile | ConvertTo-Json -Compress)"
    }
    Write-Host "$Phase verified $Avatar and blue preference"
}

$proof=New-ShippingProof $PackageRoot Profile
$proof.Report.checks=@()
try{
    $first=Start-ShippingClient $proof Player
    $ini=Join-Path $first.Dir 'Saved\Config\Windows\GameUserSettings.ini'
    if((Read-ShippingIdentity $ini).Count){throw 'Expected a fresh isolated profile'}

    # Setup wraps from Start to Quit then Settings. Player profile is row zero.
    Send-ShippingKeys $proof $first Up,Up,Enter,Enter
    Wait-ShippingStep $proof 1600
    # Amber -> Jade -> Orchid. Turn to 135 degrees, switch to the portrait
    # camera, then cycle the preview through red and blue with the same pose.
    Send-ShippingKeys $proof $first Enter,Enter,Down
    Send-ShippingKeys $proof $first (@('Enter')*9)
    Send-ShippingKeys $proof $first Down,Enter,Down,Enter,Enter
    # Leave the preview neutral to distinguish it from the saved preference.
    Send-ShippingKeys $proof $first Enter,Down,Enter,Enter
    if((Read-ShippingIdentity $ini).Count){throw 'Draft wrote the profile before Apply'}
    # Skip Paste name, preserving the default alias and the user's clipboard.
    Send-ShippingKeys $proof $first Down,Down,Enter
    Assert-ShippingIdentity $proof $first Applied 2 rook1_orchid
    Send-ShippingKeys $proof $first Escape
    Exit-ShippingSetup $proof $first
    Assert-ShippingIdentity $proof $first FirstExit 2 rook1_orchid

    $second=Restart-ShippingProfileClient $proof $first
    Assert-ShippingIdentity $proof $second Restarted 2 rook1_orchid
    Send-ShippingKeys $proof $second Up,Up,Enter,Enter
    Wait-ShippingStep $proof 1600
    # Wrap up twice to Restore defaults. Cancel the edited draft with Escape.
    Send-ShippingKeys $proof $second Up,Up,Enter,Escape
    Assert-ShippingIdentity $proof $second CanceledDefaults 2 rook1_orchid
    # Reopen and advance one outfit. Ash and blue prove the game loaded the
    # saved fields instead of accepting stale file contents as restart proof.
    Send-ShippingKeys $proof $second Enter
    Wait-ShippingStep $proof 1100
    Send-ShippingKeys $proof $second Enter,Up,Up,Up,Enter
    Assert-ShippingIdentity $proof $second Reapplied 3 rook1_ash
    Send-ShippingKeys $proof $second Escape
    Exit-ShippingSetup $proof $second
    Assert-ShippingIdentity $proof $second SecondExit 3 rook1_ash
    if(Get-ChildItem -LiteralPath $first.Dir -Recurse -File -Filter '*.jsonl'){throw 'Unexpected gameplay session'}
    foreach($client in $proof.Clients){
        if($client.Report.sockets.Count){throw 'Profile session opened a network socket'}
    }
    $proof.Report.result='passed'
}finally{
    Close-ShippingProof $proof
}
"PASS Shipping profile, Apply, restart, cancel defaults and one-step outfit change. Report $($proof.Dir)\report.json"
