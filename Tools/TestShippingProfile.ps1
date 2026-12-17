#requires -Version 7.4
# Keyboard-only Shipping profile and controls journey. Both launches share one fresh -UserDir.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$PackageRoot,[switch]$Reticle)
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

function Assert-EquipmentMotion($Proof,$Client,[string]$Phase,[bool]$Expected){
    $settings=Join-Path $Client.Dir 'Saved\Config\Windows\GameUserSettings.ini'
    $inView=$false
    $values=@(foreach($line in Get-Content -LiteralPath $settings){
        $text=$line.Trim()
        if($text -match '^\[.*\]$'){$inView=$text -eq '[ModArena.View]'}
        elseif($inView -and $text -match '^StableView\s*=\s*(True|False)$'){[bool]::Parse($Matches[1])}
    })
    if($values.Count -ne 1 -or $values[0] -ne $Expected){throw "Unexpected equipment setting at $Phase"}
    $Proof.Report.motion+=[ordered]@{phase=$Phase;stable=$values[0]}
}

function Assert-ShippingReticle($Proof,$Client,[string]$Phase,[bool]$Expected){
    $settings=Join-Path $Client.Dir 'Saved\Config\Windows\GameUserSettings.ini'
    $fields=@{}
    $inView=$false
    foreach($line in Get-Content -LiteralPath $settings){
        $text=$line.Trim()
        if($text -match '^\[.*\]$'){$inView=$text -eq '[ModArena.View]'}
        elseif($inView -and $text -match '^(ContrastReticle|Contrast)\s*=\s*(True|False)$'){
            $fields.Add($Matches[1],[bool]::Parse($Matches[2]))
        }
    }
    if($fields.Count -ne 2 -or $fields.Contrast -or $fields.ContrastReticle -ne $Expected){
        throw "Unexpected reticle or HUD contrast at $Phase"
    }
    $Proof.Report.reticle+=[ordered]@{phase=$Phase;high=$fields.ContrastReticle;hud=$fields.Contrast}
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

function Assert-ShippingBindings($Proof,$Client,[string]$Phase,[ValidateSet('Fresh','One','Two','Defaults')][string]$State){
    $settings=Join-Path $Client.Dir 'Saved\Config\Windows\GameUserSettings.ini'
    $inControls=$false
    $layout=$null
    if(Test-Path -LiteralPath $settings -PathType Leaf){
        foreach($line in Get-Content -LiteralPath $settings){
            $text=$line.Trim()
            if($text -match '^\[.*\]$'){
                $inControls=$text -eq '[ModArena.Bindings]'
            }elseif($inControls -and $text -match '^Layout\s*=\s*(.*)$'){
                if($null -ne $layout){throw "Duplicate controls layout during $Phase"}
                $layout=$Matches[1].Trim('"')
            }
        }
    }
    # Mirror the complete ordered v1 contract. An unrelated remap, lost half
    # of a swap, duplicated key or truncated layout must also fail the journey.
    $expected=$null
    if($State -ne 'Fresh'){
        $actions='W S A D SpaceBar LeftMouseButton RightMouseButton E G Tab One Two Three Four Five Six Seven Eight Nine Zero MouseScrollUp MouseScrollDown'.Split(' ')
        $mapping=switch($State){
            One {@{W='One';One='W'}}
            Two {@{W='Two';One='W';Two='One'}}
            Defaults {@{}}
        }
        $expected='v1'
        foreach($action in $actions){
            $key=if($mapping.ContainsKey($action)){$mapping[$action]}else{$action}
            $expected+="|$($action):$key"
        }
    }
    $Proof.Report.controls+=[ordered]@{phase=$Phase;client=$Client.Name;expected=$State;layout=$layout}
    if($layout -cne $expected){throw "$Phase expected $State controls. Observed '$layout'"}
    Write-Host "$Phase verified controls $State"
}

$proof=New-ShippingProof $PackageRoot Profile
$proof.Report.checks=@()
$proof.Report.controls=@()
$proof.Report.motion=@()
if($Reticle){$proof.Report.reticle=@()}
try{
    $first=Start-ShippingClient $proof Player
    $ini=Join-Path $first.Dir 'Saved\Config\Windows\GameUserSettings.ini'
    if((Read-ShippingIdentity $ini).Count){throw 'Expected a fresh isolated profile'}
    Assert-ShippingBindings $proof $first Initial Fresh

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
    # Wrap past Back and Controls. Enable stable motion and then capture 1 for Forward.
    Send-ShippingKeys $proof $first Up,Up,Up,Enter
    Assert-EquipmentMotion $proof $first Enabled $true
    if($Reticle){
        Assert-ShippingReticle $proof $first Standard $false
        Send-ShippingKeys $proof $first Up,Enter,Down
        Assert-ShippingReticle $proof $first Enabled $true
        Assert-EquipmentMotion $proof $first AfterReticle $true
    }
    Send-ShippingKeys $proof $first Down,Enter,Enter
    Send-ShippingBinding $proof $first 1
    Assert-ShippingBindings $proof $first Unapplied Fresh
    Send-ShippingKeys $proof $first Up,Up,Up,Enter
    Assert-ShippingBindings $proof $first Applied One
    Send-ShippingKeys $proof $first Escape
    Exit-ShippingSetup $proof $first
    Assert-ShippingIdentity $proof $first FirstExit 2 rook1_orchid
    Assert-ShippingBindings $proof $first FirstExit One

    $second=Restart-ShippingProfileClient $proof $first
    Assert-ShippingIdentity $proof $second Restarted 2 rook1_orchid
    Assert-ShippingBindings $proof $second Restarted One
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
    # Toggling back proves that the new process actually loaded Stable.
    Assert-EquipmentMotion $proof $second Reloaded $true
    Send-ShippingKeys $proof $second Up,Up,Up,Enter
    Assert-EquipmentMotion $proof $second Dynamic $false
    if($Reticle){
        Assert-ShippingReticle $proof $second Reloaded $true
        Send-ShippingKeys $proof $second Up,Enter,Down
        Assert-ShippingReticle $proof $second Restored $false
        Assert-EquipmentMotion $proof $second AfterReticle $false
    }
    Send-ShippingKeys $proof $second Down,Enter,Up,Up,Enter
    Assert-ShippingBindings $proof $second DraftDefaults One
    Send-ShippingKeys $proof $second Escape
    Assert-ShippingBindings $proof $second Discarded One
    # Back from Controls leaves that row selected. Swap Forward to 2. The
    # previous Forward binding (1) must move to Slot 2, proving the restarted
    # game loaded the mapping in memory and discarded the reset draft.
    Send-ShippingKeys $proof $second Enter,Enter
    Send-ShippingBinding $proof $second 2
    Assert-ShippingBindings $proof $second PendingSwap One
    Send-ShippingKeys $proof $second Up,Up,Up,Enter
    Assert-ShippingBindings $proof $second ReloadedSwap Two
    # Reopen, reset the draft again and apply the full default layout.
    Send-ShippingKeys $proof $second Enter,Up,Up,Enter
    Assert-ShippingBindings $proof $second PendingReset Two
    Send-ShippingKeys $proof $second Up,Enter
    Assert-ShippingBindings $proof $second Restored Defaults
    Send-ShippingKeys $proof $second Escape
    Exit-ShippingSetup $proof $second
    Assert-ShippingIdentity $proof $second SecondExit 3 rook1_ash
    Assert-ShippingBindings $proof $second SecondExit Defaults
    if($Reticle){Assert-ShippingReticle $proof $second SecondExit $false}
    if(Get-ChildItem -LiteralPath $first.Dir -Recurse -File -Filter '*.jsonl'){throw 'Unexpected gameplay session'}
    foreach($client in $proof.Clients){
        if($client.Report.sockets.Count){throw 'Profile session opened a network socket'}
    }
    $proof.Report.result='passed'
}finally{
    Close-ShippingProof $proof
}
"PASS Shipping profile, restart, stable motion, outfit change, controls swap, discard, reload and default restoration. Report $($proof.Dir)\report.json"
