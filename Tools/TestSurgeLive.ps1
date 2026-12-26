#requires -Version 7.4
[CmdletBinding()]
param([string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$dir=(New-Item -ItemType Directory -Path "$root/Saved/SurgeLive/$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$log="$dir/Game.log"
Write-Output $log
$url='/Engine/Maps/Entry?game=/Script/ModArena.SurgeMode?Arena=Conduit?Profile=Surge?Mode=DM?Practice=1?Switches=2?Front=Match'
$launch=@("$root/ModArena.uproject",$url,'-game','-SurgeLive','-d3d12','-RenderOffscreen',
    '-windowed','-ForceRes','-ResX=1280','-ResY=720','-UseFixedTimeStep','-FPS=60',
    '-nosound','-unattended','-nop4','-NoSteam','-NoMessaging','-NoSplash','-NoLiveCoding',
    '-DisablePlugins=ModelContextProtocol','-MULTIHOME=127.0.0.1',
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    "-UserDir=$dir","-AbsLog=$log",'-ExecCmds=Automation RunTests ModArena.QA.SurgeLive',
    '-TestExit=Automation Test Queue Empty')
& "$EngineRoot/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" @launch *> "$dir/stdout.txt"
$code=$LASTEXITCODE
$text=Get-Content $log -Raw
if($code -or $text -notmatch 'Result=\{Success\} Name=\{SurgeLive\}' -or
   $text -match 'Ensure condition failed|Fatal error|LogAutomationController: Error:' -or
   $text -notmatch 'LogD3D12RHI:' -or [regex]::Matches($text,'SURGE_LIVE accepted=').Count -ne 6 -or
   $text -notmatch 'SURGE_LIVE complete shots=6 turns=6 points=1\+3 meter=1-3-1'){
    (Select-String -Path $log -Pattern 'SURGE_LIVE|Error:|Fatal error|Ensure condition' | Select-Object -Last 14).Line
    throw 'Conduit gameplay proof failed'
}

# Observe the actual rear display at each projected chevron. An illuminated
# base alone, permanently lit pickup material or missing row must fail.
Add-Type -AssemblyName System.Drawing
$rows=@{}
foreach($name in 'Outer','OuterShot','Charged','ChargedShot','Returned'){
    $im=[Drawing.Bitmap]::new("$dir/Saved/$name.png")
    try{
        if($im.Width -ne 1280 -or $im.Height -ne 720){throw "Wrong size for $name"}
        $lit=0
        for($y=15;$y -lt 720;$y+=30){
            for($x=15;$x -lt 1280;$x+=30){
                $p=$im.GetPixel($x,$y)
                if($p.R+$p.G+$p.B -gt 75){++$lit}
            }
        }
        if($lit -lt 24){throw "Dark or empty $name"}
        if($name.EndsWith('Shot')){continue}
        $rows[$name]=foreach($row in 0..2){
            $point=[regex]::Matches($text,"SURGE_LIVE view=$name row=$row x=(\d+) y=(\d+)")
            if($point.Count -ne 1){throw "Missing or duplicate $name projection for row $row"}
            $cx=[int]$point[0].Groups[1].Value
            $cy=[int]$point[0].Groups[2].Value
            $pink=0
            for($y=$cy-5;$y -le $cy+5;++$y){
                for($x=$cx-5;$x -le $cx+5;++$x){
                    $p=$im.GetPixel($x,$y)
                    if($p.R -gt 145 -and $p.R -gt $p.G+24 -and $p.B -gt 77){++$pink}
                }
            }
            $pink
        }
        "$name pink pixels per row, bottom first $($rows[$name] -join ', ')"
        if($rows[$name][0] -lt 12){throw "Base chevron unreadable in $name"}
    }finally{$im.Dispose()}
}
foreach($row in 1,2){
    $idle=[Math]::Max($rows.Outer[$row],$rows.Returned[$row])
    if($idle -ge 12 -or $rows.Charged[$row] -lt 12 -or $rows.Charged[$row] -lt $idle+10){
        throw "No visible charge and return for row $row"
    }
}
"PASS. Six primary shots, six 45-degree turns, 1+3 points and visible 1-3-1. Five in-game views in $dir/Saved"
