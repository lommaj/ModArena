#requires -Version 7.4
[CmdletBinding()]
param(
    [ValidateSet('1024x768','1440x810','1920x1080','2560x1080','3840x2160')]
    [ValidateNotNullOrEmpty()][string[]]$Sizes=@('1024x768','1920x1080','2560x1080','3840x2160'),
    [ValidateSet('Sunlock','Cableworks')][string]$Arena='Sunlock',
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+$')][string]$ReviewRun
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
Add-Type -AssemblyName System.Drawing
$root=Split-Path -Parent $PSScriptRoot
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
if($ReviewRun){
    $folder=(Resolve-Path -LiteralPath "$root\Saved\RelayHUD\$ReviewRun").Path
}else{
    $folder=(New-Item -ItemType Directory -Path "$root\Saved\RelayHUD\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    (Get-FileHash -LiteralPath $module).Hash | Set-Content -LiteralPath "$folder\module.sha256"
}
$sha=(Get-Content -LiteralPath "$folder\module.sha256" -Raw).Trim()
"Relay HUD evidence $folder"

function Invoke-RelayFrameTest([string]$Dir,[int]$Width,[int]$Height){
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor module changed during the run'}
    New-Item -ItemType Directory -Path $Dir | Out-Null
    $url="/Engine/Maps/Entry?game=/Script/ModArena.RelayMode?Arena=$($Arena)?Profile=Foundry?Mode=CTF?Practice=0?Switches=0?Target=2?TimeLimit=600?Front=Match"
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.WindowStyle='Hidden'
    $start.RedirectStandardOutput=$true
    foreach($option in @("$root\ModArena.uproject",$url,'-game','-NoTeamBots','-RelayHUDProof',
        '-RenderOffscreen','-windowed','-ForceRes',"-ResX=$Width","-ResY=$Height",
        '-LocalSession','-MULTIHOME=127.0.0.1','-port=17893','-NoMessaging','-NoSteam',
        '-NoLiveCoding','-unattended','-NoSplash','-nop4','-nosound','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-UseFixedTimeStep','-FPS=30','-SECONDS=30',"-UserDir=$Dir","-AbsLog=$Dir\Editor.log")){
        $start.ArgumentList.Add($option)
    }
    $worker=[Diagnostics.Process]::Start($start)
    try{
        $worker.BeginOutputReadLine()
        if(!$worker.WaitForExit(240000)){throw "Timed out in $Dir"}
        if($worker.ExitCode){throw "Editor exited $($worker.ExitCode) in $Dir"}
    }finally{
        if(!$worker.HasExited){$worker.Kill($true);$worker.WaitForExit()}
        $worker.Dispose()
    }
}

function Confirm-RelayFrame([string]$Path,[int]$Width,[int]$Height,[int]$Role,[bool]$High){
    $frame=[Drawing.Bitmap]::new($Path)
    try{
        if($frame.Width -ne $Width -or $frame.Height -ne $Height){throw "Wrong pixel dimensions in $Path"}
        $s=[Math]::Min($Width/1440.0,$Height/810.0)
        $left=$Width/2-320*$s
        # Sample all six underlines, including the inactive slots. A detached,
        # clipped or stale selection must fail even if the printed role is right.
        for($i=0;$i -lt 6;$i++){
            $pixel=$frame.GetPixel([int][Math]::Floor($left+(60+104*$i)*$s),[int][Math]::Floor(157*$s))
            if($i -eq $Role){
                $accent=$pixel.Name
                if($pixel.G -lt 195 -or ($High -and ($pixel.R -lt 195 -or $pixel.B -gt 85)) -or
                   (!$High -and ($pixel.R -gt 155 -or $pixel.B -lt 105))){throw "Wrong highlight $pixel in $Path"}
            }elseif($pixel.R -gt 110 -or $pixel.G -gt 110 -or $pixel.B -gt 110){throw "Stale role $i in $Path"}
        }
        # Check for actual glyph pixels in each of the three rows. The
        # cooldown and buff indicators must never displace the RMB label.
        $cells=@(@(15,94,155),@(180,94,250),@(438,94,82),@(15,119,290),@(318,119,309))
        for($i=0;$i -lt 6;$i++){$cells+=,@((10+104*$i),143,100)}
        foreach($cell in $cells){
            $x0=[int]($left+$cell[0]*$s)
            $x1=[int]($left+($cell[0]+$cell[2])*$s)
            $y0=[int](($cell[1]-9)*$s)
            $y1=[int](($cell[1]+9)*$s)
            $ink=0
            for($y=$y0;$y -le $y1 -and $ink -lt 10;$y++){
                for($x=$x0;$x -lt $x1;$x++){
                    if($frame.GetPixel($x,$y).G -gt 160){$ink++}
                }
            }
            if($ink -lt 10){throw "Missing text near ($x0,$y0) in $Path"}
        }
        $accent
    }finally{$frame.Dispose()}
}

$phases=@('Courier','Warden','Mender','Full','Anchor','Kite','Weaver','Shield','Shared')
$roles=@(0,1,2,2,3,4,5,5,0)
foreach($size in $Sizes){
    $width,$height=[int[]]($size.Split('x'))
    $dir="$folder\$Arena-$size"
    if(!$ReviewRun){Invoke-RelayFrameTest $dir $width $height}
    $text=Get-Content -LiteralPath "$dir\Editor.log" -Raw
    $rows=[regex]::Matches($text,'RELAY_HUD phase=(\w+) role=(\d) high=(\d) size=(\d+x\d+) pixels=([\d.]+) status=(\w+) denied=(\d) detail=([^\r\n]+)')
    if($rows.Count -ne $phases.Count -or $text -notmatch 'RELAY_HUD complete' -or
       $text -match 'LogTemp: Error:|Fatal error|Ensure condition failed|RELAY_HUD failed'){throw "Journey incomplete in $dir\Editor.log"}
    $observations=for($i=0;$i -lt $phases.Count;$i++){
        $row=$rows[$i]
        $phase=$phases[$i]
        $g=$row.Groups
        $high=$i -gt 0
        $px=[double]::Parse($g[5].Value,[cultureinfo]::InvariantCulture)
        $status=$g[6].Value
        $detail=$g[8].Value
        if($g[1].Value -cne $phase -or [int]$g[2].Value -ne $roles[$i] -or [int]$g[3].Value -ne [int]$high -or
           $g[4].Value -ne $size -or $px -lt 11.97 -or [int]$g[7].Value -ne [int]($phase -eq 'Full') -or
           ($i -lt 7 -and $status -ne 'READY') -or ($i -ge 7 -and $status -notmatch '^1[234]s$') -or
           ($phase -eq 'Full' -and $detail -notmatch 'Team at full health') -or
           ($phase -eq 'Shield' -and $detail -notmatch 'Shield 12\s+[34]s') -or
           ($phase -eq 'Shared' -and $detail -match 'Shield')){throw "Unexpected $phase in $dir $($row.Value)"}
        $accent=Confirm-RelayFrame "$dir\Saved\$phase.png" $width $height $roles[$i] $high
        [pscustomobject]@{Phase=$phase;Role=$roles[$i];Size=$size;MinPixels=$px;Accent=$accent;Status=$status;Detail=$detail}
    }
    if(!$ReviewRun){$observations | Export-Csv -LiteralPath "$dir\Rendered.csv"}
    "PASS $Arena $size, $($observations.Count) frames, six selections, heal refused, shield active, cooldown retained"
}
