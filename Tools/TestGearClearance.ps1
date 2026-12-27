#requires -Version 7.4
# Render into a real game viewport without opening an interactive window.
# Only measurements and logs are kept. -ReviewRun reads those logs offline.
# Lance and Glacier use the practice camera's review mount, not DM pickup slots.
[CmdletBinding()]
param(
    [ValidateNotNullOrEmpty()][ValidateSet('PumpHouse','Spillway')][string[]]$Maps=@('PumpHouse','Spillway'),
    [ValidateNotNullOrEmpty()][ValidateSet(720,960,1280,1920)][int[]]$Widths=@(960,1280),
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(30,1200)][int]$WallSeconds=180,
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+\z')][string]$ReviewRun,
    [Alias('Item')][ValidateNotNullOrEmpty()]
    [ValidateSet('All','Pulse','Tide','Nova','Flux','Comet','Vortex','Arc','Prism','Eclipse','Lance','Glacier','Duet','Loop','Vault','Chorus','Needle','Nexus','Bloom','Wisp','Crown','ImpactHammer','Minigun','Translocator','Anchor','Swift','Wrench','Injector','RailPistol')][string[]]$Items,
    [switch]$Motion,
    [switch]$LegacyPulse
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
if($LegacyPulse -and !$ReviewRun){throw 'Use -LegacyPulse only with -ReviewRun for pre-migration evidence.'}
$root=Split-Path -Parent $PSScriptRoot
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$catalog='Pulse','Tide','Nova','Flux','Comet','Vortex','Arc','Prism','Eclipse','Lance','Glacier','Duet','Loop','Vault','Chorus','Needle','Nexus','Bloom','Wisp','Crown','ImpactHammer','Minigun','Translocator','Anchor','Swift','Wrench','Injector','RailPistol'
$pulseMesh=if($LegacyPulse){'Pulse'}else{'Pulse158'}
$models=@{Pulse=$pulseMesh;Lance='LanceSleeve';Glacier='Glacier158';Arc='Arc158';Eclipse='Eclipse158';Flux='Flux158';Prism='Prism158';Vortex='Vortex158';Comet='Comet158';Vault='Vault158';Chorus='Chorus158';Wisp='Wisp158';Duet='Duet158';Minigun='Minigun158';ImpactHammer='ImpactHammer158';Translocator='Translocator158';Anchor='Anchor158';Swift='Swift158';Wrench='Wrench158';Injector='Injector158';RailPistol='RailPistol158'}
$mask=0
$selected=@()
if($Motion -and !$PSBoundParameters.ContainsKey('WallSeconds')){$WallSeconds=600}
if($Motion -and !$PSBoundParameters.ContainsKey('Items')){$Items=@('All')}
if($Motion -or $PSBoundParameters.ContainsKey('Items')){
    if('All' -in $Items -and $Items.Count -gt 1){throw 'Use All alone or select individual items'}
    foreach($name in $catalog){
        if('All' -in $Items -or $name -in $Items){
            $selected+=$name
            $mask=$mask -bor (1 -shl [array]::IndexOf($catalog,$name))
        }
    }
    if(!$mask){throw 'No items selected'}
    Write-Host "Gear batch $($selected -join ', ')"
}
if($ReviewRun){
    $folder=(Resolve-Path -LiteralPath "$root\Saved\GearClearance\$ReviewRun").Path
}else{
    $folder=(New-Item -ItemType Directory -Path "$root\Saved\GearClearance\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    (Get-FileHash -LiteralPath $module).Hash | Set-Content -LiteralPath "$folder\module.sha256"
}
$sha=(Get-Content -Raw -LiteralPath "$folder\module.sha256").Trim()
if($sha -notmatch '^[A-F0-9]{64}$'){throw 'Missing editor module fingerprint'}
Write-Output "Gear clearance evidence $folder"

function Invoke-Clearance([string]$Map,[int]$Width,[string]$Dir){
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor module changed before test'}
    $null=New-Item -ItemType Directory -Path $Dir
    $launch=[Diagnostics.ProcessStartInfo]::new($exe)
    $launch.WorkingDirectory=$root
    $launch.UseShellExecute=$false
    $launch.CreateNoWindow=$true
    $launch.WindowStyle='Hidden'
    $launch.RedirectStandardOutput=$true
    foreach($option in @("$root\ModArena.uproject",
        "/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=${Map}?Mode=DM?Profile=Foundry?Practice=1?Front=Match",
        '-game','-RenderOffscreen','-d3d12','-windowed','-ForceRes',"-ResX=$Width",'-ResY=540',
        '-NoLiveCoding','-NoSplash','-nosound','-unattended','-nop4','-NoSteam','-NoMessaging',
        '-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol','-FORCELOGFLUSH',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-GearClearance','-ExecCmds=t.MaxFPS 60,Automation RunTests ModArena.Gear.Clearance',
        '-TestExit=Automation Test Queue Empty',"-UserDir=$Dir","-AbsLog=$Dir\Game.log")){
        $launch.ArgumentList.Add($option)
    }
    if($mask){$launch.ArgumentList.Add("-ClearanceMask=$mask")}
    if($Motion){$launch.ArgumentList.Add('-ClearanceMotion')}
    $proc=[Diagnostics.Process]::Start($launch)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit(1000*$WallSeconds)){throw "Timed out after $WallSeconds s in $Dir"}
        if($proc.ExitCode){throw "Editor exited $($proc.ExitCode) in $Dir"}
    }finally{
        if(!$proc.HasExited){$proc.Kill($true)}
        $proc.Dispose()
    }
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor module changed during test'}
}

function Confirm-Clearance([string]$Map,[int]$Width,[string]$Log){
    $text=Get-Content -Raw -LiteralPath $Log
    $command=[regex]::Match($text,'LogInit: Command Line: ([^\r\n]*)').Groups[1].Value
    foreach($option in '-game','-RenderOffscreen','-d3d12','-ForceRes',"-ResX=$Width",'-ResY=540',
                       '-MULTIHOME=127.0.0.1','-NoMessaging','-GearClearance'){
        if($option -cnotin $command.Split(' ')){throw "Missing $option in $Log"}
    }
    $masks=@($command.Split(' ') | Where-Object {$_ -like '-ClearanceMask=*'})
    if([bool]$Motion -ne ('-ClearanceMotion' -cin $command.Split(' '))){throw "Wrong -Motion selection in $Log"}
    if(($mask -and ($masks.Count -ne 1 -or $masks[0] -cne "-ClearanceMask=$mask")) -or (!$mask -and $masks.Count)){
        throw "Wrong item selection in $Log. Use the original -Items filter for review."
    }
    if(!$command.Contains("?Arena=${Map}?Mode=DM?Profile=Foundry?Practice=1?Front=Match") -or
       !$text.Contains('LogD3D12RHI: InitD3DDevice:') -or !$text.Contains('t.MaxFPS = "60"') -or
       $text -notmatch 'Result=\{Success\}.*ModArena\.Gear\.Clearance' -or
       $text -match 'LogTemp: Error:|Fatal error|Ensure condition failed|COLLECTOR procedural fallback|MAPFALLBACK|Result=\{Fail'){
        Select-String -LiteralPath $Log -Pattern 'GEAR_CLEAR .*pass=0|GEAR_CLEAR part=|LogAutomationController: Error:' |
            Select-Object -First 8 | ForEach-Object { Write-Warning $_.Line }
        throw "Incomplete rendered automation in $Log"
    }
    $pattern='GEAR_CLEAR site=(\w+) size=(\d+)x540 fov=(\d+) competitive=([01]) reduced=([01]) near=(\d+\.\d+) gap=(\d+\.\d+) coverage=(\d+) core=(\d+) charge=(\d+) spread=(\d+) reticle=(\d+) pass=1\b'
    if(!$mask -or 'Pulse' -in $selected){
        $slots=if($LegacyPulse){'[1-9]\d*'}else{'2'}
        if($text -cnotmatch "COLLECTOR equipped SM_$pulseMesh slots=$slots\b"){throw "Wrong Pulse assembly in $Log"}
    }
    $expected=24
    if($mask){
        $expected=4*$selected.Count
        if($Motion){$expected*=3}
        $pattern+=' slot=([1-9]\d*) item=([A-Z]+)\b'
        if($Motion){$pattern+=' pose=(sprint|rise|drop|land) shift=(\d+\.\d+) moved=(\d+) right=(\d+\.\d+)\b'}
        foreach($name in $selected){
            $mesh=$models[$name] ?? $name
            if($text -cnotmatch "COLLECTOR equipped SM_$mesh slots=[1-9]\d*\b"){throw "Missing equipped $name (SM_$mesh) in $Log"}
        }
    }
    $samples=[regex]::Matches($text,$pattern)
    if($samples.Count -ne $expected -or [regex]::Matches($text,'GEAR_CLEAR site=').Count -ne $expected){throw "Expected $expected cases in $Log"}
    $sites=if($Map -eq 'PumpHouse'){'shutter','corner'}else{'sun','shade'}
    $poses="$($sites[0])/80/0/0","$($sites[1])/125/0/0","$($sites[0])/125/1/1","$($sites[1])/80/1/1"
    if($Motion){
        $poses=foreach($fov in 80,106,125){
            "$($sites[0])/$fov/0/0"
            "$($sites[1])/$fov/0/1"
            "$($sites[0])/$fov/1/0"
            "$($sites[1])/$fov/1/1"
        }
    }
    $seen=@{}
    $lastSample=0
    foreach($sample in $samples){
        $interval=$text.Substring($lastSample,$sample.Index-$lastSample)
        $lastSample=$sample.Index
        $g=$sample.Groups
        $row=[pscustomobject]@{
            Map=$Map; Site=$g[1].Value; Width=[int]$g[2].Value; Fov=[int]$g[3].Value
            Competitive=[int]$g[4].Value; Reduced=[int]$g[5].Value
            NearCM=[double]$g[6].Value; GapCM=[double]$g[7].Value
            Coverage=[int]$g[8].Value; Core=[int]$g[9].Value; Charge=[int]$g[10].Value
            Spread=[int]$g[11].Value; Reticle=[int]$g[12].Value
        }
        $minimumCharge=100
        $key="$($row.Site)/$($row.Fov)/$($row.Competitive)/$($row.Reduced)"
        if($mask){
            $slot=[int]$g[13].Value
            if($slot -gt $catalog.Count){throw "Unexpected slot $slot in $Log"}
            $name=$catalog[$slot-1]
            $label=if($name -ceq 'ImpactHammer'){'HAMMER'}else{$name.ToUpperInvariant()}
            if($name -cnotin $selected -or $g[14].Value -cne $label -or $key -cnotin $poses){
                throw "Unexpected slot $slot, label $($g[14].Value) or pose $key in $Log"
            }
            Add-Member -InputObject $row -NotePropertyMembers @{Item=$name; Slot=$slot}
            if($name -ceq 'Swift'){
                $cells=[regex]::Matches($interval,'SWIFT_CELL index=(\d+) changed=(\d+) area=(\d+)\b')
                if($cells.Count -ne 6){throw "Missing Swift lamps for $key"}
                $minimumCharge=0
                for($i=0;$i -lt 6;$i++){
                    $cell=$cells[$i].Groups
                    $lit=[int]$cell[2].Value
                    $area=[int]$cell[3].Value
                    if([int]$cell[1].Value -ne $i -or $lit -lt 4 -or $lit -gt $area -or 2*$lit -lt $area){
                        throw "Invalid Swift lamp $i for $key"
                    }
                    $minimumCharge+=$lit
                }
                if($row.Charge -ne $minimumCharge){throw "Wrong Swift lamp total for $key"}
            }
            $service=$name -cin 'Wrench','Injector','RailPistol'
            if($service){
                # The wrench's narrow status strip covers fewer than 100 pixels at 540p.
                if($name -ceq 'Wrench'){$minimumCharge=32}
                $lights=[regex]::Matches($interval,'GEAR_CLEAR light changes left=(\d+) right=0 strip=0')
                if($lights.Count -ne 1 -or [int]$lights[0].Groups[1].Value -ne $row.Charge){throw "Wrong service cue for $key"}
            }
            if($Motion){
                if($service -or $name -cin 'Anchor','Swift'){
                    # Both skinned cuffs must clear the bottom in all three
                    # visible phases. The fourth phase is the clean backdrop.
                    $hems=[regex]::Matches($interval,"GRIP_HEM item=$label [^\r\n]*")
                    $hands=if($name -cin 'Wrench','RailPistol'){1}else{2}
                    if($hems.Count -ne (3*$hands)){throw "Missing $name sleeve evidence for $key in $Log"}
                    for($phase=0;$phase -lt (3*$hands);$phase+=$hands){
                        $sides=@{}
                        foreach($hem in $hems[$phase..($phase+$hands-1)]){
                            if($hem.Value -cnotmatch "^GRIP_HEM item=$label side=(right|left) size=${Width}x540 vertices=(\d+) bottomPx=(\d+\.\d+)$" -or
                               [int]$Matches[2] -lt 24 -or [double]$Matches[3] -lt 2. -or ($hands -eq 1 -and $Matches[1] -cne 'right') -or $sides[$Matches[1]]){
                                throw "Invalid $name sleeve evidence for $key in $Log"
                            }
                            $sides[$Matches[1]]=$true
                        }
                    }
                }
                $activity=$g[15].Value
                $shift=[double]$g[16].Value
                $moved=[int]$g[17].Value
                $right=[double]$g[18].Value
                $expectedActivity=@('sprint','rise','drop','land')[[array]::IndexOf($poses,$key)%4]
                if($activity -cne $expectedActivity -or $shift -lt .5 -or $moved -lt 300 -or
                    $moved -gt $row.Coverage -or $right -lt 1 -or $right -gt $Width/2){
                    throw "Invalid gear movement or right edge for $name/$key in $Log"
                }
                Add-Member -InputObject $row -NotePropertyMembers @{Pose=$activity;ShiftPx=$shift;Moved=$moved;RightPx=$right}
            }
            $key="$name/$key"
        }
        if($seen[$key] -or $row.Site -cnotin $sites -or $row.Width -ne $Width -or $row.Fov -notin 80,106,125 -or
           $row.NearCM -le 0 -or $row.GapCM -le 0 -or $row.Coverage -lt 3000 -or $row.Core -lt 480 -or
           $row.Core -gt $row.Coverage -or $row.Charge -gt $row.Core -or $row.Charge -lt $minimumCharge -or
           $row.Spread -lt 35 -or $row.Reticle -gt 25){throw "Invalid case $key in $Log"}
        $seen[$key]=$true
        $row
    }
}

$rows=foreach($map in ($Maps|Select-Object -Unique)){
    foreach($width in ($Widths|Select-Object -Unique)){
        $dir="$folder\$map-$width"
        Write-Host "$map $($width)x540"
        if(!$ReviewRun){Invoke-Clearance $map $width $dir}
        Confirm-Clearance $map $width "$dir\Game.log"
    }
}
if(!$ReviewRun){$rows | Export-Csv -LiteralPath "$folder\measurements.csv"}
$near=($rows.NearCM | Measure-Object -Minimum).Minimum
$gap=($rows.GapCM | Measure-Object -Minimum).Minimum
$charge=($rows.Charge | Measure-Object -Minimum).Minimum
$photos=if($Motion){4}else{3}
"Passed $($rows.Count) cases, $($rows.Count*$photos) rendered frames. Minimum clearance $near cm at near plane and $gap cm at walls. Minimum $charge charge pixels."
if($Motion){
    $minRight=($rows.RightPx|Measure-Object -Minimum).Minimum
    $minShift=($rows.ShiftPx|Measure-Object -Minimum).Minimum
    $minMotion=($rows.Moved|Measure-Object -Minimum).Minimum
    "Minimum right edge $minRight px, movement $minShift px and $minMotion changed model pixels."
}
