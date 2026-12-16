#requires -Version 7.4
# Run isolated lit practice worlds or recheck an existing log without launching UE.
[CmdletBinding()]
param(
    [ValidateNotNullOrEmpty()][ValidateSet('PumpHouse','Spillway')][string[]]$Maps=@('PumpHouse','Spillway'),
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(30,600)][int]$WallSeconds=180,
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+\z')][string]$ReviewRun
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$flags=@('-game','-RenderOffscreen','-d3d12','-windowed','-ForceRes','-ResX=1280','-ResY=720',
    '-NoLiveCoding','-NoSplash','-nosound','-unattended','-nop4','-NoSteam','-NoMessaging',
    '-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol','-FORCELOGFLUSH',
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    '-UseFixedTimeStep','-FPS=60','-RookArena')
if($ReviewRun){
    $folder=(Resolve-Path -LiteralPath "$root\Saved\RookArena\$ReviewRun").Path
}else{
    $folder=(New-Item -ItemType Directory -Path "$root\Saved\RookArena\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    (Get-FileHash -LiteralPath $module).Hash | Set-Content -LiteralPath "$folder\module.sha256"
}
Write-Host "Rook arena evidence $folder"
$sha=(Get-Content -LiteralPath "$folder\module.sha256" -Raw).Trim()
if($sha -cnotmatch '^[A-F0-9]{64}$'){throw 'Missing editor module fingerprint'}

function Invoke-RookArena([string]$Dir,[string]$Url){
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor module changed before test'}
    $null=New-Item -ItemType Directory -Path $Dir
    $launch=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
    $launch.WorkingDirectory=$root
    $launch.UseShellExecute=$false
    $launch.CreateNoWindow=$true
    $launch.WindowStyle='Hidden'
    $launch.RedirectStandardOutput=$true
    foreach($option in (@("$root\ModArena.uproject",$Url)+$flags+@(
        '-ExecCmds=Automation RunTests ModArena.Cast.RookArena',
        '-TestExit=Automation Test Queue Empty',"-UserDir=$Dir","-AbsLog=$Dir\Game.log"))){
        $launch.ArgumentList.Add($option)
    }
    $proc=[Diagnostics.Process]::Start($launch)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit(1000*$WallSeconds)){throw "Timeout after $WallSeconds seconds in $Dir"}
        if($proc.ExitCode){throw "Editor exited $($proc.ExitCode) in $Dir"}
    }finally{
        if(!$proc.HasExited){$proc.Kill($true)}
        $proc.Dispose()
    }
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor module changed during test'}
}

function Confirm-RookArena([string]$Map,[string]$Url,[string]$Text){
    $command=[regex]::Match($Text,'LogInit: Command Line: ([^\r\n]*)').Groups[1].Value
    foreach($option in $flags){if($option -cnotin $command.Split(' ')){throw "Missing $option for $Map"}}
    if(!$command.Contains($Url) -or !$Text.Contains('LogD3D12RHI: InitD3DDevice:') -or
       !$Text.Contains("LOCATION $Map practice=1") -or
       $Text -notmatch 'Result=\{Success\}.*ModArena\.Cast\.RookArena\b' -or
       $Text -match 'LogTemp: Error:|Fatal error|Ensure condition failed|ROOK skipped|MAPFALLBACK|Result=\{Fail'){
        $Text -split '\r?\n' | Where-Object {$_ -match 'ROOK_ARENA .*pass=0|LogAutomationController: Error:'} |
            Select-Object -First 10 | ForEach-Object {Write-Warning $_}
        throw "Incomplete Rook arena automation for $Map"
    }
    $steps=[regex]::Matches($Text,"ROOK_JOG map=$Map run=(\d+) footCM=(\d+\.\d+)\b")
    if($steps.Count -ne 16 -or [regex]::Matches($Text,'ROOK_JOG map=').Count -ne 16){throw "Missing running poses in $Map"}
    for($i=0;$i -lt 16;$i++){
        $g=$steps[$i].Groups
        if([int]$g[1].Value -ne $i -or [double]$g[2].Value -lt 10){throw "Invalid jog $i in $Map"}
    }
    $pattern="ROOK_ARENA map=$Map style=([0-3]) competitive=([01]) lane=([01]) frame=(10|25|40) x=(\d+) y=(\d+) w=(\d+) h=(\d+) red=(\d+) redOther=(\d+) blue=(\d+) blueOther=(\d+) paired=(\d+) gi=(\d+) reflections=(\d+) shadows=(\d+) pass=1\b"
    $records=[regex]::Matches($Text,$pattern)
    if($records.Count -ne 48 -or [regex]::Matches($Text,'ROOK_ARENA map=').Count -ne 48){throw "Expected 48 comparisons in $Map"}
    $seen=@{}
    foreach($record in $records){
        $look,$cheap,$lane,$frame,$x,$y,$w,$h,$red,$redOther,$blue,$blueOther,$paired,$gi,$refl,$shadow=1..16 |
            ForEach-Object {[int]$record.Groups[$_].Value}
        $key="$look/$cheap/$lane"
        $area=$w*$h
        $low=$gi -eq 32 -and $refl -eq 2 -and $shadow -eq 2
        $offset=[Math]::Abs($x+$w*.5-640)
        if($seen.ContainsKey("$key/$frame") -or $low -ne [bool]$cheap -or $gi -lt 1 -or $refl -lt 1 -or
            $x -le 0 -or $x+$w -ge 1280 -or $y -le 0 -or $y+$h -ge 720 -or
            $w -lt 18 -or $w -ge 64 -or $h -lt 16 -or $h -ge 64 -or
            (!$lane -and $x -le 640) -or ($lane -and $x+$w -ge 640) -or
            $red+$redOther -gt $area -or $blue+$blueOther -gt $area -or
            $red*8 -lt $area -or $blue*8 -lt $area -or $red -le 2*$redOther -or $blue -le 2*$blueOther -or
            $paired*16 -lt $area -or $paired -gt $red -or $paired -gt $blue){
            throw "Invalid chest comparison $Map/$key/$frame"
        }
        $seen["$key/$frame"]=$offset
        [pscustomobject]@{Map=$Map;Style=$look;Competitive=$cheap;Lane=$lane;Frame=$frame;X=$x;Y=$y;Width=$w;Height=$h
            Red=$red;OtherRedPass=$redOther;Blue=$blue;OtherBluePass=$blueOther;Paired=$paired;Pixels=$area
            PairedPercent=[Math]::Round(100*$paired/$area,2);GI=$gi;Reflections=$refl;Shadows=$shadow}
    }
    foreach($look in 0..3){foreach($cheap in 0,1){foreach($lane in 0,1){
        $key="$look/$cheap/$lane"
        if($seen["$key/40"]-$seen["$key/10"] -lt 8){throw "No projected advance on $Map/$key"}
    }}}
}

$rows=@(foreach($map in ($Maps | Select-Object -Unique)){
    $dir="$folder\$map"
    $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=${map}?Mode=DM?Profile=Foundry?Practice=1?Front=Match"
    if(!$ReviewRun){Invoke-RookArena $dir $url}
    Confirm-RookArena $map $url (Get-Content -Raw -LiteralPath "$dir\Game.log")
})
if(!$ReviewRun){$rows | Export-Csv -LiteralPath "$folder\measurements.csv"}
$minimum=($rows.PairedPercent|Measure-Object -Minimum).Minimum
"Passed $($rows.Count) paired chest measurements. Minimum red-to-blue coverage $minimum percent."
