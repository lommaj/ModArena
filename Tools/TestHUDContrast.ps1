#requires -Version 7.4
[CmdletBinding()]
param(
    [ValidateSet('1024x768','1440x810','1920x1080','2560x1080','3840x2160')]
    [ValidateNotNullOrEmpty()][string[]]$Sizes=@('1024x768','1920x1080','2560x1080','3840x2160'),
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9"
)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$root=Split-Path $PSScriptRoot -Parent
$out=(New-Item -ItemType Directory -Path "$root\Saved\HUDContrast\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$profileRoot="$out\Player"
"HUD contrast evidence $out"

function Test-YellowPixel([Drawing.Color]$Color) {
    $Color.R -ge 215 -and $Color.G -ge 215 -and $Color.B -le 75
}

function Confirm-HUDFrame([string]$Path,[string]$Phase,[int]$Width,[int]$Height) {
    $frame=[Drawing.Bitmap]::new($Path)
    try {
        if($frame.Width -ne $Width -or $frame.Height -ne $Height){
            throw "Unexpected viewport $($frame.Width)x$($frame.Height) in $Path"
        }
        $k=[Math]::Min($Width/1440.0,$Height/810.0)
        $ox=($Width-1440*$k)*.5
        $oy=($Height-810*$k)*.5
        # Sample solid artwork, never a glyph, cursor or a scene-dependent area.
        if($Phase -in 'Standings','Results'){
            $accent=$frame.GetPixel([int]($ox+250*$k),[int]($oy+57*$k))
            $panel=$frame.GetPixel([int]($ox+144*$k),[int]($oy+108*$k))
            $rematch=$frame.GetPixel([int]($ox+184*$k),[int]($oy+638*$k))
            if((Test-YellowPixel $rematch) -ne ($Phase -eq 'Results')){
                throw "Rematch selection visible in wrong game state in $Path"
            }
        }elseif($Phase -in 'Live','Countdown','Rematch'){
            $accent=$frame.GetPixel([int](26*$k),[int](46*$k))
            $panel=$frame.GetPixel([int](34*$k),[int](46*$k))
            if($Phase -eq 'Live'){
                $selected=0
                for($i=0;$i -lt 9;$i++){
                    $slot=$frame.GetPixel([int]($Width-(293-30*$i)*$k),[int]($Height-94*$k))
                    if(Test-YellowPixel $slot){$selected++}
                }
                if($selected -ne 1){throw "Expected one highlighted equipment slot in $Path, found $selected"}
            }
        }else{
            $accent=$frame.GetPixel([int]($ox+92*$k),[int]($oy+78*$k))
            $panel=$frame.GetPixel([int]($ox+60*$k),[int]($oy+94*$k))
            if($Phase -eq 'Settings'){
                # Default DM settings have the HUD control on row four.
                $selection=$frame.GetPixel([int]($ox+99*$k),[int]($oy+355*$k))
                if(!(Test-YellowPixel $selection)){throw "HUD setting wasn't highlighted in $Path"}
            }
        }
        if($Phase -eq 'Standard'){
            if($accent.G -lt ($accent.R+34) -or $accent.B -lt ($accent.R+25)){
                throw "Expected the standard mint logo before the settings change in $Path, saw $accent"
            }
        }elseif(!(Test-YellowPixel $accent) -or $panel.R -gt 50 -or $panel.G -gt 50 -or $panel.B -gt 50){
            throw "Expected yellow on a dark HUD panel in $Path, saw $accent on $panel"
        }
        [pscustomobject]@{Phase=$Phase;Width=$Width;Height=$Height;Accent=$accent.Name;Backing=$panel.Name}
    }finally{$frame.Dispose()}
}

# Always perform a second cold start with the very same disposable profile.
if($Sizes.Count -eq 1){$Sizes+=$Sizes[0]}
for($index=0;$index -lt $Sizes.Count;$index++){
    $size=$Sizes[$index]
    $width,$height=[int[]]($size.Split('x'))
    $run=(New-Item -ItemType Directory -Path "$out\$index-$size").FullName
    $log="$run\Editor.log"
    $options=@("$root\ModArena.uproject",'/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup',
        '-game','-UseFixedTimeStep','-FPS=30','-LobbyProof','-HUDContrastProof',
        '-RenderOffscreen','-windowed','-ForceRes',"-ResX=$width","-ResY=$height",
        '-LocalSession','-MULTIHOME=127.0.0.1','-port=17866','-NoMessaging','-NoSteam',
        '-NoLiveCoding','-unattended','-NoSplash','-nop4','-nosound','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        "-UserDir=$profileRoot","-AbsLog=$log")
    $phases=@('Lobby','Mods','Countdown','Live','Standings','Results','Rematch','Returned')
    if(!$index){
        $options+='-HUDContrastSet'
        $phases=@('Standard','Settings')+$phases
    }
    $start=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    foreach($option in $options){$start.ArgumentList.Add($option)}
    $worker=[Diagnostics.Process]::Start($start)
    try{
        $worker.BeginOutputReadLine()
        if(!$worker.WaitForExit(240000)){$worker.Kill($true);throw "HUD proof timed out in $log"}
        if($worker.ExitCode){throw "Editor exited $($worker.ExitCode) in $log"}
    }finally{$worker.Dispose()}
    $text=Get-Content -LiteralPath $log -Raw
    if($text -match 'LogTemp: Error:|Fatal error|Ensure condition failed' -or
       $text -notmatch 'LOBBY journey passed' -or $text -notmatch 'FRONT live DM'){
        throw "Lobby journey failed in $log"
    }
    $saved=Get-Content -LiteralPath "$profileRoot\Saved\Config\WindowsEditor\GameUserSettings.ini" -Raw
    if($saved -notmatch '(?im)^\[ModArena\.View\]\s*([^\[]*?)^Contrast=(?:True|1)\s*$'){
        throw "Contrast preference missing from the isolated player settings for $log"
    }
    $observations=foreach($phase in $phases){
        $high=[int]($phase -ne 'Standard')
        if(!$text.Contains("HUD_RENDER phase=$phase high=$high size=$size")){throw "Missing $phase high=$high in $log"}
        $path="$run\$phase.png"
        Move-Item -LiteralPath "$profileRoot\Saved\$phase.png" -Destination $path
        Confirm-HUDFrame $path $phase $width $height
    }
    $observations | Export-Csv -LiteralPath "$run\Rendered.csv"
    "PASS $size, $($phases.Count) frames, settings $(if(!$index){'changed in menu'}else{'restored at startup'})"
}
