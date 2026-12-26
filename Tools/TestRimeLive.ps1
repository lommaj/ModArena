#requires -Version 7.4
# Measure the three dorsal strips on the first-person Rime during a real primary hit.
[CmdletBinding()]
param(
    [string]$Root=(Split-Path -Parent $PSScriptRoot),
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$Stage=(Join-Path $Root 'Saved\RimeLive'),
    [switch]$Motion
)
$ErrorActionPreference='Stop'
$module=Join-Path $Root 'Binaries\Win64\UnrealEditor-ModArena.dll'
$id="$(Get-Date -Format yyyyMMddHHmmssfff)$PID"
$dir=(New-Item -ItemType Directory -Path (Join-Path $Stage "Rime-$id")).FullName
$hash=(Get-FileHash -LiteralPath $module).Hash
$hash|Set-Content -LiteralPath "$dir\module.sha256"
Write-Host "Rime take $dir"
$log="$dir\Game.log"
$exe=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$start=[Diagnostics.ProcessStartInfo]::new($exe)
$start.WorkingDirectory=$Root
$start.UseShellExecute=$false
$start.CreateNoWindow=$true
$start.WindowStyle='Hidden'
$start.RedirectStandardOutput=$true
$start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
$url='/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=Foundry?Mode=FREEZE?Front=Match'
foreach($a in @("$Root\ModArena.uproject",$url,'-game','-d3d12','-RenderOffscreen','-windowed','-ForceRes',
    '-ResX=1280','-ResY=720','-NoSplash','-NoLiveCoding','-nosound','-unattended','-nop4','-NoMessaging',
    '-DisablePlugins=ModelContextProtocol','-NoTrace','-NoTraceServer','-NoSteam',
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    '-MULTIHOME=127.0.0.1','-UseFixedTimeStep','-FPS=60','-NoTeamBots','-RimeLive',"-UserDir=$dir","-AbsLog=$log")){
    $start.ArgumentList.Add($a)
}
if($Motion){$start.ArgumentList.Add('-RimeMotion')}
$proc=[Diagnostics.Process]::Start($start)
try{
    $proc.BeginOutputReadLine()
    if(!$proc.WaitForExit(150000)){throw "Timeout. See $log"}
    if($proc.ExitCode){throw "Editor failed. See $log"}
}finally{
    if(!$proc.HasExited){$proc.Kill($true);[void]$proc.WaitForExit(10000)}
    $proc.Dispose()
}
if((Get-FileHash -LiteralPath $module).Hash -cne $hash){throw 'Editor module changed during take'}
$run=Get-Content -LiteralPath $log -Raw
if($run -match 'RIME_LIVE failure|Ensure condition failed|Fatal error' -or $run -notmatch 'LogD3D12RHI:' -or
   $run -notmatch 'RIME_LIVE complete accepted=1 damage=36 recovered=1 seated=1'){
    throw "Missing live FREEZE evidence or runtime error. See $log"
}
Add-Type -AssemblyName System.Drawing
$levels=@{}
$images=@{}
if($Motion){
    $files=@(Get-ChildItem -LiteralPath "$dir\Saved" -Filter 'Frame*.png' -File|Sort-Object Name)
    if($files.Count -lt 61 -or $files.Count -gt 65){throw 'Unexpected motion length'}
    for($i=0;$i -lt $files.Count;$i++){
        if($files[$i].Name -cne ('Frame{0:D4}.png' -f $i) -or !$files[$i].Length){throw "Invalid frame $i"}
    }
}
foreach($name in 'Ready','Shot','Spent','Refill','Recovered','Settled'){
    $path="$dir\Saved\$name.png"
    if($Motion){
        $index=[regex]::Matches($run,"RIME_LIVE image=$name index=(\d+)")
        if($index.Count -ne 1){throw "Missing or duplicate $name"}
        $images[$name]=[int]$index[0].Groups[1].Value
        $path=$files[$images[$name]].FullName
    }
    $im=[Drawing.Bitmap]::new($path)
    try{
        if($im.Width -ne 1280 -or $im.Height -ne 720){throw "Wrong size for $name"}
        $levels[$name]=foreach($row in 0..2){
            $point=[regex]::Matches($run,"RIME_LIVE $name row=$row x=(\d+) y=(\d+)")
            if($point.Count -ne 1){throw "Missing or duplicate $name projection for row $row"}
            $cx=[int]$point[0].Groups[1].Value
            $cy=[int]$point[0].Groups[2].Value
            # A bright edge or a single moving highlight cannot carry the sample.
            # Average the brightest 18 pixels over the projected 9 x 9 center.
            $samples=for($x=$cx-4;$x -le $cx+4;++$x){
                for($y=$cy-4;$y -le $cy+4;++$y){
                    $p=$im.GetPixel($x,$y)
                    ($p.R+$p.G+$p.B)/3
                }
            }
            [math]::Round(($samples | Sort-Object -Descending | Select-Object -First 18 | Measure-Object -Average).Average,1)
        }
        Write-Host "$name strip brightness $($levels[$name] -join ', ')"
    }finally{$im.Dispose()}
}
if($Motion -and ($images.Ready -ne 14 -or $images.Shot -ne $files.Count-41 -or
   $images.Spent -ne $images.Shot+2 -or $images.Refill -ne $images.Shot+5 -or
   $images.Recovered -ne $images.Shot+10 -or $images.Settled -ne $images.Shot+38)){
    throw 'Rime timing mismatch'
}
foreach($row in 0..2){
    $high=[math]::Min($levels.Ready[$row],[math]::Min($levels.Recovered[$row],$levels.Settled[$row]))
    $low=[math]::Min($levels.Shot[$row],$levels.Spent[$row])
    if($high -lt 135 -or $low -lt 22 -or $high-$low -lt 24 -or $levels.Refill[$row]-$low -lt 8){
        throw "Strip $row lacks visible dimming and recovery. See $dir"
    }
}
"PASS. Rime owner hit for 36 damage, three strips dimmed and recovered before the fins closed. Six views under $dir\Saved"
