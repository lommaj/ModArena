#requires -Version 7.4
# Sparse, private D3D captures of the Warden's live remote mine.
[CmdletBinding()]
param(
    [string]$Root=(Split-Path -Parent $PSScriptRoot),
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$Stage=(Join-Path $Root 'Saved\RelayDetpipe'),
    [switch]$Motion
)
$ErrorActionPreference='Stop'
$module=Join-Path $Root 'Binaries\Win64\UnrealEditor-ModArena.dll'
$id="$(Get-Date -Format yyyyMMddHHmmssfff)$PID"
$dir=(New-Item -ItemType Directory -Path (Join-Path $Stage "Detpipe-$id")).FullName
$hash=(Get-FileHash -LiteralPath $module).Hash
$hash|Set-Content -LiteralPath "$dir\module.sha256"
Write-Host "Detpipe take $dir"
$log="$dir\Game.log"
$exe=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$start=[Diagnostics.ProcessStartInfo]::new($exe)
$start.WorkingDirectory=$Root
$start.UseShellExecute=$false
$start.CreateNoWindow=$true
$start.WindowStyle='Hidden'
$start.RedirectStandardOutput=$true
$start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
$url='/Engine/Maps/Entry?game=/Script/ModArena.RelayMode?Arena=Sunlock?Mode=CTF?Profile=Foundry?Target=2?TimeLimit=600?Front=Match'
foreach($a in @("$Root\ModArena.uproject",$url,'-game','-d3d12','-RenderOffscreen','-windowed','-ForceRes',
    '-ResX=1280','-ResY=720','-NoSplash','-NoLiveCoding','-nosound','-unattended','-nop4','-NoMessaging',
    '-DisablePlugins=ModelContextProtocol','-NoTrace','-NoTraceServer','-NoSteam',
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    '-MULTIHOME=127.0.0.1','-UseFixedTimeStep','-FPS=60','-NoTeamBots','-RelayFilm','-RelayFilmUserDir',
    '-RelayPass=Pipe',"-RelayTake=$id","-UserDir=$dir","-AbsLog=$log")){
    $start.ArgumentList.Add($a)
}
if($Motion){$start.ArgumentList.Add('-RelayPipeMotion')}
$proc=[Diagnostics.Process]::Start($start)
try{
    $proc.BeginOutputReadLine()
    if(!$proc.WaitForExit(300000)){throw "Timeout. See $log"}
    if($proc.ExitCode){throw "Editor failed. See $log"}
}finally{
    if(!$proc.HasExited){$proc.Kill($true);[void]$proc.WaitForExit(10000)}
    $proc.Dispose()
}
if((Get-FileHash -LiteralPath $module).Hash -cne $hash){throw 'Editor module changed during take'}
$run=Get-Content -LiteralPath $log -Raw
if($run -match 'RELAYFILM failed|Ensure condition failed|Fatal error' -or $run -notmatch 'LogD3D12RHI' -or
    $run -notmatch 'RELAYFILM pipe RMB=1 flight=1 stuck=1 Z=1 cleared=1 damage=[1-9]\d*'){
    throw "Missing rendered detonation or runtime failure. See $log"
}
Add-Type -AssemblyName System.Drawing
# The continuous take starts at beat 36 and ends at 204 inclusive.
$indices=@{Ready=8;Launch=18;Flight=28;Seated=58;Armed=76;Burst=85;Empty=168}
if($Motion){
    $take=Join-Path $dir 'Saved'
    $files=@(Get-ChildItem -LiteralPath $take -File -Filter 'Frame*.png'|Sort-Object Name)
    if($files.Count -ne 169){throw "Expected 169 continuous frames, got $($files.Count)"}
    for($i=0;$i -lt $files.Count;$i++){
        if($files[$i].Name -cne ('Frame{0:D4}.png' -f $i) -or !$files[$i].Length){throw "Invalid frame $i"}
    }
}
$frames=@{}
try{
    foreach($name in 'Ready','Launch','Flight','Seated','Armed','Burst','Empty'){
        $file=if($Motion){@($files[$indices[$name]])}else{Get-ChildItem -LiteralPath $dir -Recurse -File -Filter "$name.png"}
        $file=@($file)
        if($file.Count -ne 1){throw "Missing or duplicate $name in $dir"}
        $bmp=$frames[$name]=[Drawing.Bitmap]::new($file[0].FullName)
        if($bmp.Width -ne 1280 -or $bmp.Height -ne 720){throw "Unexpected size for $name"}
        $lit=0
        for($x=10;$x -lt 1280;$x+=30){for($y=10;$y -lt 720;$y+=30){
            $c=$bmp.GetPixel($x,$y)
            if($c.R+$c.G+$c.B -gt 70){++$lit}
        }}
        if($lit -lt 24){throw "Blank $name"}
    }
    # Look for the casing's cyan inlays next to the amber bands. Either color
    # alone is also present in Sunlock, the HUD and the hit decals.
    # Seated and Empty use the same camera, so compare the actual inlay pixels.
    $cleared=0
    foreach($name in 'Flight','Seated','Empty'){
        $cyan=0
        for($x=446;$x -lt 776;$x+=2){for($y=276;$y -lt 486;$y+=2){
            $c=$frames[$name].GetPixel($x,$y)
            if($c.R -ge 130 -or $c.G -le 70 -or $c.G -le $c.R+25 -or $c.B -le $c.R+25){continue}
            $amber=$false
            for($dx=-48;$dx -le 48;$dx+=4){
                $a=$frames[$name].GetPixel($x+$dx,$y)
                if($a.R -gt 175 -and $a.R -gt $a.G+28 -and $a.R -gt $a.B+32){$amber=$true;break}
            }
            if(!$amber){continue}
            ++$cyan
            if($name -eq 'Seated'){
                $b=$frames.Empty.GetPixel($x,$y)
                if($b.R -lt 130 -and $b.G -gt 70 -and $b.G -gt $b.R+25 -and $b.B -gt $b.R+25){continue}
                if([Math]::Abs($c.R-$b.R)+[Math]::Abs($c.G-$b.G)+[Math]::Abs($c.B-$b.B) -gt 85){++$cleared}
            }
        }}
        Write-Host "$name paired inlay samples $cyan"
        if($name -eq 'Empty'){
            if($cyan -gt 40){throw 'Casing still visible after detonation'}
        }elseif($cyan -lt 100){throw "No visible casing in $name"}
    }
    Write-Host "Inlay samples cleared $cleared"
    if($cleared -lt 100){throw 'No visible casing removal'}
    # Each pair uses the same view, first the trapped floor then the owner's sightline.
    foreach($pair in 'Seated,Empty','Armed,Burst'){
        $first,$second=$pair.Split(',')
        $changed=0
        for($x=530;$x -lt 750;$x+=2){for($y=250;$y -lt 470;$y+=2){
            $a=$frames[$first].GetPixel($x,$y)
            $b=$frames[$second].GetPixel($x,$y)
            if([Math]::Abs($a.R-$b.R)+[Math]::Abs($a.G-$b.G)+[Math]::Abs($a.B-$b.B) -gt 85){++$changed}
        }}
        Write-Host "$pair changed samples $changed"
        if($changed -lt 90){throw "Insufficient center change in $pair"}
    }
}finally{
    foreach($bmp in $frames.Values){$bmp.Dispose()}
}
Write-Host "PASS Warden RMB flight, seat, Z damage and cleanup. Motion=$Motion. Review under $dir"
