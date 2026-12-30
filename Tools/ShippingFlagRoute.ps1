#requires -Version 7.4
# Dot-source after ShippingWindow.ps1. Start just after FRONT live, with two
# default-profile humans still at their first spawn, facing down the X axis.
# The caller checks the authoritative take, capture, team and winner events.
function Invoke-ShippingFlagRoute {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory)]$Proof,
        [Parameter(Mandatory)]$Carrier,
        [Parameter(Mandatory)]$Other,
        # The two fort walks below fit the retired Sunlock and Cableworks and need new steps for 2Fort.
        [Parameter(Mandatory)][ValidateSet('Foundry')][string]$Arena,
        [Parameter(Mandatory)][ValidateRange(0,1)][int]$Team
    )
    if($Carrier.UI.Game.Id -eq $Other.UI.Game.Id){throw 'A flag route requires two independent game clients'}
    foreach($client in $Carrier,$Other){
        if($client -notin $Proof.Clients -or $client.UI -isnot [ArenaWindowSession] -or !$client.UI.Find()){
            throw 'Expected two running private Shipping windows belonging to this proof'
        }
    }
    # ResetRunner faces red east and blue west. The two northern starts
    # share the same negative Y, so world +Y is D for red and A for blue.
    $plusY=if($Team -eq 0){'D'}else{'A'}
    $minusY=if($Team -eq 0){'A'}else{'D'}
    $codes=@{W=87;A=65;S=83;D=68}
    $speed=if($Arena -eq 'Foundry'){820.0}else{902.0} # Relay Courier, no Haste
    $route=[ordered]@{arena=$Arena;client=$Carrier.Name;team=$Team;speed=$speed;legs=@()}
    if(!$Proof.Report.Contains('flagRoutes')){$Proof.Report.flagRoutes=@()}
    $Proof.Report.flagRoutes+=$route

    function Send-FlagRouteLeg([string]$Key,[int]$Cm,[string]$Landmark,[switch]$Wall){
        if(!$Carrier.UI.Find() -or !$Other.UI.Find()){throw "Lost a game window before $Landmark"}
        # All metered legs start at rest and reach top speed. Integrating
        # UArenaMovement::Accelerate with GroundAccel 11 and Friction 6 gives
        # 59.6 ms of lost travel on startup and 140.8 ms of coast on release.
        # Wall legs deliberately overrun and let collision establish the axis.
        $ms=[int][Math]::Round(1000*$Cm/$speed+$(if($Wall){520}else{-81.2}))
        if(!$codes.ContainsKey($Key) -or $ms -lt 150 -or $ms -gt 12000){throw "Invalid input leg $Landmark"}
        $code=$codes[$Key]
        $clock=[Diagnostics.Stopwatch]::new()
        $Carrier.UI.Key($code,$true)
        try{
            $clock.Start()
            # Sample network bindings during long wall runs. Only the shorter
            # metered holds need precise release timing.
            if($Wall -and $ms -gt 2500){Wait-ShippingStep $Proof ($ms-500)}
            $sleep=[int][Math]::Floor($ms-$clock.Elapsed.TotalMilliseconds-16)
            if($sleep -gt 0){[Threading.Thread]::Sleep($sleep)}
            while($clock.Elapsed.TotalMilliseconds -lt $ms){[Threading.Thread]::SpinWait(40)}
        }finally{
            $Carrier.UI.Key($code,$false)
            $clock.Stop()
        }
        $actual=[Math]::Round($clock.Elapsed.TotalMilliseconds,1)
        $route.legs+=[ordered]@{key=$Key;target=$Landmark;cm=$Cm;wall=$Wall.IsPresent;plannedMs=$ms;actualMs=$actual}
        $Proof.Report.keys+="$($Carrier.Name) $Key held $actual ms ($Landmark)"
        Write-Host "$($Carrier.Name) $Key $actual ms to $Landmark"
        # The longest release to rest is 362 ms. Include at least one
        # controller update on either side of it before changing direction.
        Wait-ShippingStep $Proof 530
    }

    if($Arena -eq 'Foundry'){
        # Both starts and flags are collinear. Even with the defender parked
        # at x=1060 the two capsules touch only after the 105 cm pickup radius.
        Send-FlagRouteLeg W 2190 'enemy flag'
        Send-FlagRouteLeg S 2320 'home capture'
        return
    }

    # Position along the spawn-facing axis is negative on the home side.
    # Cross under or beside the central deck, away from lifts and flags.
    # At the far end, work back from the wall by a short, known distance.
    # Going across the enemy flag toward the southern screen resets Y too.
    if($Arena -eq 'Sunlock'){
        Send-FlagRouteLeg $plusY 805 'north lane y=-475'
        Send-FlagRouteLeg W 8816 'far wall x=4616' -Wall
        Send-FlagRouteLeg S 816 'enemy flag column x=3800'
        Send-FlagRouteLeg $plusY 1471 'through flag to south screen y=996' -Wall
        Send-FlagRouteLeg $minusY 521 'south lane y=475'
        Send-FlagRouteLeg S 8416 'home wall x=-4616' -Wall
        Send-FlagRouteLeg W 816 'home flag column x=-3800'
        Send-FlagRouteLeg $minusY 780 'home capture'
        return
    }

    # Cableworks has 247 cm of usable width between vault and arch after
    # capsule clearance. Score on the elevated gallery, not at the ground flag.
    Send-FlagRouteLeg $plusY 662 'north hall y=-398'
    Send-FlagRouteLeg W 6836 'far wall x=3566' -Wall
    Send-FlagRouteLeg S 606 'enemy flag column x=2960'
    Send-FlagRouteLeg $plusY 1194 'through flag to south screen y=796' -Wall
    Send-FlagRouteLeg $minusY 398 'south hall y=398'
    Send-FlagRouteLeg S 6526 'home wall x=-3566' -Wall
    Send-FlagRouteLeg W 896 'home ramp approach x=-2670'
    Send-FlagRouteLeg $plusY 702 'ramp centerline y=1100'
    Send-FlagRouteLeg S 136 'inside of south screen x=-2806' -Wall
    # Ground movement preserves horizontal speed up the 420 cm rise.
    Send-FlagRouteLeg W 1266 'gallery x=-1540'
    Send-FlagRouteLeg $minusY 1370 'gallery capture'
}
