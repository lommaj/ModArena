#requires -Version 7.4
# Render into a real game viewport without opening an interactive window.
# Only measurements and logs are kept. -ReviewRun reads those logs offline.
[CmdletBinding()]
param(
    [ValidateNotNullOrEmpty()][ValidateSet('PumpHouse','Spillway')][string[]]$Maps=@('PumpHouse','Spillway'),
    [ValidateNotNullOrEmpty()][ValidateSet(960,1280)][int[]]$Widths=@(960,1280),
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(30,600)][int]$WallSeconds=180,
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+\z')][string]$ReviewRun,
    [Alias('Item')][ValidateNotNullOrEmpty()]
    [ValidateSet('All','Pulse','Tide','Nova','Flux','Comet','Vortex','Arc','Prism','Eclipse')][string[]]$Items
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$catalog='Pulse','Tide','Nova','Flux','Comet','Vortex','Arc','Prism','Eclipse'
$mask=0
$selected=@()
if($PSBoundParameters.ContainsKey('Items')){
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
    $expected=24
    if($mask){
        $expected=4*$selected.Count
        $pattern+=' slot=([1-9]) item=([A-Z]+)\b'
        foreach($name in $selected){
            if($text -cnotmatch "COLLECTOR equipped SM_$name slots=[1-9]\d*\b"){throw "Missing equipped $name in $Log"}
        }
    }
    $samples=[regex]::Matches($text,$pattern)
    if($samples.Count -ne $expected -or [regex]::Matches($text,'GEAR_CLEAR site=').Count -ne $expected){throw "Expected $expected cases in $Log"}
    $sites=if($Map -eq 'PumpHouse'){'shutter','corner'}else{'sun','shade'}
    $poses="$($sites[0])/80/0/0","$($sites[1])/125/0/0","$($sites[0])/125/1/1","$($sites[1])/80/1/1"
    $seen=@{}
    foreach($sample in $samples){
        $g=$sample.Groups
        $row=[pscustomobject]@{
            Map=$Map; Site=$g[1].Value; Width=[int]$g[2].Value; Fov=[int]$g[3].Value
            Competitive=[int]$g[4].Value; Reduced=[int]$g[5].Value
            NearCM=[double]$g[6].Value; GapCM=[double]$g[7].Value
            Coverage=[int]$g[8].Value; Core=[int]$g[9].Value; Charge=[int]$g[10].Value
            Spread=[int]$g[11].Value; Reticle=[int]$g[12].Value
        }
        $key="$($row.Site)/$($row.Fov)/$($row.Competitive)/$($row.Reduced)"
        if($mask){
            $slot=[int]$g[13].Value
            $name=$catalog[$slot-1]
            if($name -cnotin $selected -or $g[14].Value -cne $name.ToUpperInvariant() -or $key -cnotin $poses){
                throw "Unexpected slot $slot, label $($g[14].Value) or pose $key in $Log"
            }
            Add-Member -InputObject $row -NotePropertyMembers @{Item=$name; Slot=$slot}
            $key="$name/$key"
        }
        if($seen[$key] -or $row.Site -cnotin $sites -or $row.Width -ne $Width -or $row.Fov -notin 80,106,125 -or
           $row.NearCM -le 0 -or $row.GapCM -le 0 -or $row.Coverage -lt 3000 -or $row.Core -lt 480 -or
           $row.Charge -lt 100 -or $row.Spread -lt 35 -or $row.Reticle -gt 25){throw "Invalid case $key in $Log"}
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
"Passed $($rows.Count) cases, $($rows.Count*3) rendered frames. Minimum clearance $near cm at near plane and $gap cm at walls. Minimum $charge charge pixels."
