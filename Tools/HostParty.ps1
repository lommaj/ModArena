#requires -Version 5.1
[CmdletBinding()]
param([switch]$Local,[switch]$Check,[switch]$ShowSettings,[Parameter(DontShow=$true)][switch]$PreviewConversions,
    [Parameter(DontShow=$true)][string]$PreviewCommunityRoot,[Parameter(DontShow=$true)][string]$StopFile)
$ErrorActionPreference='Stop'
if($PreviewCommunityRoot -and !$ShowSettings){throw 'The preview folder is only for ShowSettings.'}
$server=Join-Path $PSScriptRoot 'DockerArena.ps1'
$pair=Join-Path (Split-Path $PSScriptRoot -Parent) 'Saved\DesktopPair.json'
$release=@{Snapshot='Party';ArchiveName='ArchiveParty';ImageTag='5.9'}
$conversions=''
if(Test-Path -LiteralPath $pair){
    $choice=Get-Content -LiteralPath $pair -Raw | ConvertFrom-Json
    if($choice.ImageTag -cnotmatch '^(player-[0-9a-f]{12}|5\.9)$' -or $choice.Snapshot -cnotmatch '^[A-Za-z0-9_-]{1,22}$'){
        throw 'Invalid desktop release selection. Run InstallPartyShortcuts with the matching pair.'
    }
    $release=@{Snapshot=$choice.Snapshot;ArchiveName="Archive$($choice.Snapshot)";ImageTag=$choice.ImageTag;PackageRoot=$choice.PackageRoot}
    if($choice.PSObject.Properties['Conversions']){$conversions=$choice.Conversions}
}
if($Check){& $server -Step Status @release;return}
Write-Host 'MODARENA     /     TWO-PLAYER SERVER' -ForegroundColor Cyan
Write-Host 'Keep this window open. Ctrl+C ends the server. No public listing.'
$job=@{Step='Play';Mode='DM';Arena='PumpHouse';Switches=0;Profile='Foundry';Goal=0;TimeLimit=600}+$release
if($StopFile){
    if(!$Local){throw 'Automatic shutdown applies only to local testing.'}
    $job.StopFile=$StopFile
}
if(!$Local){
    Write-Host ''
    Write-Host 'Press Enter for two windows on this PC.'
    Write-Host 'To invite one player on your private LAN, enter LAN.'
    $kind=(Read-Host 'Connection').Trim()
    if($kind -eq 'LAN'){
        Write-Host 'Only this guest IP and the host will be accepted. No firewall rules are changed.'
        $job.LanAddress=(Read-Host 'Your private IPv4 address on this PC').Trim()
        $job.GuestAddress=(Read-Host 'Invited player private IPv4 address').Trim()
        if(!$job.LanAddress -or !$job.GuestAddress){throw 'Both addresses are required.'}
        Write-Host "Guest joins at $($job.LanAddress):7777 through Play Private."
    }elseif($kind){throw 'Expected Enter or LAN.'}
    $modes=@('DM','TDM','CTF','FREEZE','INSTAFREEZE','INSTAGIB')
    if($PreviewConversions -and $ShowSettings){$conversions='SALTRUN,RELAY,SURGE'}
    if($conversions -cin 'SALTRUN,RELAY,SURGE','SALTRUN,RELAY,SURGE,CIRCUIT'){
        $modes+=@('SALTRUN','RELAY','SURGE')
    }
    if($conversions -ceq 'SALTRUN,RELAY,SURGE,CIRCUIT' -and $release.ImageTag.StartsWith('player-') -and
       $release.PackageRoot -and (Test-Path -LiteralPath "$($release.PackageRoot)\Project\Source\ModArena\Conversion\CircuitMode.h" -PathType Leaf)){
        $modes+='CIRCUIT'
    }
    $labels=@{SALTRUN='Modern Strike';RELAY='Squad Fortress';CIRCUIT='Unreal Shooter'}
    $names=foreach($id in $modes){if($labels[$id]){$labels[$id]}else{$id}}
    $mode=(Read-Host "Mode $($names -join ', ') [DM]").Trim().ToUpperInvariant()
    foreach($id in $labels.Keys){if($mode -eq $labels[$id]){$mode=$id; break}}
    if($mode){
        if($mode -notin $modes){throw 'Unknown mode.'}
        $job.Mode=$mode
    }
    $maps=@('PumpHouse','Foundry','Spillway')
    if($mode -eq 'CTF'){$maps=@('Sunlock','Cableworks')+$maps}
    if($mode -eq 'RELAY'){$maps=@('Sunlock','Cableworks')}
    if($mode -eq 'SALTRUN'){$maps=@('Saltworks');$job.Goal=2;$job.TimeLimit=0}
    if($mode -eq 'SURGE'){$maps=@('Conduit');$job.Profile='Surge';$job.Switches=2}
    $job.Arena=$maps[0]
    $map=''
    if($maps.Count -gt 1){$map=(Read-Host "Arena $($maps -join ', ') [$($job.Arena)]").Trim()}
    else{Write-Host "Arena $($job.Arena)"}
    if($map){
        $job.Arena=$maps|Where-Object {$_ -eq $map}
        if(!$job.Arena){throw 'Unknown arena for this mode.'}
    }
    if($mode -notin 'FREEZE','INSTAFREEZE','SALTRUN'){
        $limit=(Read-Host 'Score limit 1 to 30 [playlist default]').Trim()
        if($limit){
            if($limit -notmatch '^([1-9]|[12][0-9]|30)$'){throw 'Choose a score limit from 1 to 30.'}
            $job.Goal=[int]$limit
        }
    }elseif($mode -eq 'SALTRUN'){Write-Host 'First to two rounds by default. Buy for 20 seconds, then defend or secure a site.'}
    else{
        # Match the installed pair. Older packages stop at the first wipe.
        $source=if($release.PackageRoot){"$($release.PackageRoot)\Project\Source\ModArena\ArenaFreeze.cpp"}
        if($source -and (Test-Path -LiteralPath $source -PathType Leaf) -and
           (Get-Content -LiteralPath $source -Raw).Contains('ICE reset round=')){
            $job.Goal=3
            $job.TimeLimit=0
            $points=(Read-Host 'Team points to win, 3 to 30 [3]. Freeze the whole team to score').Trim()
            if($points){
                if($points -notmatch '^([3-9]|[12][0-9]|30)$'){throw 'Choose 3 to 30 team points.'}
                $job.Goal=[int]$points
            }
        }else{Write-Host 'This older build ends after the first team freeze.'}
    }
    $custom=(Read-Host 'Customize rules, clock or movement? Y / Enter for defaults').Trim()
    if($custom -eq 'Y'){
        $rule=''
        $allowCommunity=$job.Mode -in 'DM','TDM','CTF' -and $release.ImageTag.StartsWith('player-') -and
            $release.PackageRoot -and [IO.File]::Exists("$($release.PackageRoot)\Project\Source\ModArena\ArenaModBrowser.cpp") -and
            (Select-String -LiteralPath "$($release.PackageRoot)\Project\Source\ModArena\ArenaModBrowser.cpp" -Quiet -SimpleMatch '-ArenaHostReceipt=')
        if($allowCommunity){$rule=(Read-Host 'Profile Foundry, Orbit or Community [Foundry]').Trim()}
        elseif($mode -notin 'SURGE','CIRCUIT'){$rule=(Read-Host 'Profile Foundry or Orbit [Foundry]').Trim()}
        if($allowCommunity -and $rule -eq 'Community'){
            . "$PSScriptRoot\CommunityHost.ps1"
            $recipes=if($PreviewCommunityRoot){$PreviewCommunityRoot}else{Get-ArenaCommunityRoot}
            $plan=Get-ArenaReceiptPlan (Read-Host 'Installed community profile ID from Mods').Trim() $recipes
            if($plan.CatalogMask){
                Write-Host "Equipment from the built-in catalog ($($plan.Catalog)): $($plan.CatalogNames)" -ForegroundColor Yellow
                if($plan.CatalogArt.Count){
                    if(!(Test-ArenaArtSource "$($release.PackageRoot)\Project")){
                        throw 'This release lacks API 3 artwork support. Use a compatible pair or a profile without artwork.'
                    }
                    Write-Host 'Equipment labels, colors and 8x8 icons in action order'
                    foreach($art in $plan.CatalogArt){
                        Write-Host "  $($art.Stock) ($($art.Action))  /  $($art.Name)  /  #$($art.Rgb)  /  $($art.Icon)"
                    }
                    if($plan.CatalogResources){
                        if(!(Test-ArenaResourceSource "$($release.PackageRoot)\Project")){
                            throw 'This release lacks API 4 resource support. Use a compatible pair or a profile without custom resources.'
                        }
                        Write-Host 'Pickup charges and return times in action order'
                        if($plan.CatalogIntervals){
                            if(!(Test-ArenaIntervalSource "$($release.PackageRoot)\Project")){
                                throw 'This release lacks API 5 action timing support. Use a matching pair.'
                            }
                            foreach($time in $plan.IntervalRows){
                                Write-Host "  $($time.Name) ($($time.Action))  /  primary $($time.PrimaryMs) ms  /  alternate $($time.AlternateMs) ms"
                            }
                        }
                        foreach($resource in $plan.ResourceRows){
                            $count=if(!$resource.Charges){'unlimited'}elseif($resource.Charges -eq 1){'1 charge'}else{"$($resource.Charges) charges"}
                            $timer=if($resource.Seconds){"returns in $($resource.Seconds)s"}else{'starter'}
                            Write-Host "  $($resource.Name) ($($resource.Action))  /  $count  /  $timer"
                        }
                    }
                }
            }else{
                Write-Host 'Numeric rules only.'
            }
            Write-Host 'Load order follows. Later profiles override earlier settings.'
            if($plan.Foundry){Write-Host 'Foundry@1.0.0  (bundled)'}
            foreach($item in $plan.Items){
                Write-Host "$($item.Id)@$($item.Version)  /  $($item.Origin)" -ForegroundColor Cyan
                Write-Host "  Author  $($item.Author)"
                Write-Host "  Rights  $($item.Rights)"
                Write-Host "  Rules   $($item.Rules)"
                Write-Host "  BLAKE3  $($item.Receipt)"
            }
            if($job.Goal){Write-Host "The selected score limit $($job.Goal) overrides the recipe goal."}
            if((Read-Host 'Host these reviewed versions? Type YES to approve').Trim() -ne 'YES'){throw 'Community hosting canceled.'}
            $job.CommunityId=$plan.Id
            $job.HostReceipt=$plan.Receipt
            $job.HostReview=$plan.Review
            Write-Host "Both players must select $($plan.Id) in Mods before joining." -ForegroundColor Yellow
        }elseif($rule -eq 'Orbit'){$job.Profile='Orbit'}
        elseif($rule -and $rule -ne 'Foundry'){throw 'Unknown profile.'}
        if($mode -eq 'SALTRUN' -and $release.PackageRoot -and $release.ImageTag.StartsWith('player-')){
            # Check the paired client snapshot. The working copy may be newer.
            $saltSource="$($release.PackageRoot)\Project\Source\ModArena\Conversion\SaltRun.cpp"
            if((Test-Path -LiteralPath $saltSource -PathType Leaf) -and
               ([string](Get-Content -LiteralPath $saltSource -Raw)).Contains('TEXT("salt.overtime")')){
                Write-Host 'An extended series goes to overtime at 2-2. First to four wins in overtime.'
                $series=(Read-Host 'Series 2 for first to two, 3 for first to three with overtime [2]').Trim()
                if($series -eq '3'){$job.Goal=3}
                elseif($series -and $series -ne '2'){throw 'Choose 2 or 3 for the Salt Run series.'}
            }
        }
        if($mode -notin 'FREEZE','INSTAFREEZE','SALTRUN'){
            $clock=(Read-Host 'Minutes 0 to 60, 0 disables the clock [10]').Trim()
            if($clock){
                if($clock -notmatch '^(0|[1-9]|[1-5][0-9]|60)$'){throw 'Choose 0 to 60 minutes.'}
                $job.TimeLimit=60*[int]$clock
            }
        }
        $names=@('Low gravity','Double jump','Rocket jump','Bullet penetration')
        for($i=0;$i -lt $names.Count;$i++){
            if($mode -eq 'SURGE' -and $i -eq 1){Write-Host 'Surge includes double jump.';continue}
            $answer=(Read-Host "$($names[$i]) Y / Enter for off").Trim()
            if($answer -eq 'Y'){$job.Switches=$job.Switches -bor (1 -shl $i)}
            elseif($answer -and $answer -ne 'N'){throw 'Use Y, N or Enter.'}
        }
    }elseif($custom -and $custom -ne 'N'){throw 'Use Y, N or Enter.'}
}
if($ShowSettings){return $job}
Write-Host 'Starting Docker and checking the game files. Cold starts can take a few minutes.'
Write-Host 'Wait for the Windows UDP address before joining.' -ForegroundColor Yellow
Write-Host 'On the host PC launch ModArena and select Join server > Join Docker server.'
Write-Host 'Both players choose Ready up. The three-second countdown starts together.'
& $server @job
