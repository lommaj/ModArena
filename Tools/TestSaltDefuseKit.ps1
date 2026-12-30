#requires -Version 7.4
# Actual defender viewport. Keeps Kit0000..Kit0215.png and event labels for a 30 fps local encode.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$Stage='C:\MA-Work\Playtests158',
    [string]$CheckOnly
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$stamp=Get-Content "$root/Source/ModArena/UI/ArenaBuildLabel.h" -Raw
if($stamp -cnotmatch 'TEXT\("(PLAYTEST (\d+))"\)'){throw 'Missing editor marker'}
$iteration=$Matches[1]
$pt=$Matches[2]
$module="$root/Binaries/Win64/UnrealEditor-ModArena.dll"
$hash=(Get-FileHash $module).Hash
if($CheckOnly){
    $dir=(Resolve-Path -LiteralPath $CheckOnly).Path
}else{
    $dir=(New-Item -ItemType Directory -Path "$Stage/PT$pt/Kit-$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    $hash|Set-Content -LiteralPath "$dir/module.txt"
}
$log="$dir/Game.log"
Write-Output "Defuse kit $dir"
if(!$CheckOnly){
    $url='/Engine/Maps/Entry?game=/Script/ModArena.SaltRunMode?Arena=Saltworks?Mode=SALTRUN?Defusal=1?Profile=Foundry?Practice=0?Target=2?TimeLimit=600?Front=Match'
    $launch=@("$root/ModArena.uproject",$url,'-game','-NoTeamBots','-StrikeDefuseKit',
        '-d3d12','-RenderOffscreen','-windowed','-ForceRes','-ResX=1280','-ResY=720','-UseFixedTimeStep','-FPS=60',
        '-nosound','-unattended','-nop4','-NoSteam','-NoMessaging','-NoSplash','-NoLiveCoding',
        '-DisablePlugins=ModelContextProtocol','-MULTIHOME=127.0.0.1',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        "-UserDir=$dir","-AbsLog=$log",'-ExecCmds=Automation RunTests ModArena.QA.StrikeDefuseKit',
        '-TestExit=Automation Test Queue Empty')
    & "$EngineRoot/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" @launch *> "$dir/stdout.txt"
    if($LASTEXITCODE){throw "Unreal exited $LASTEXITCODE. Inspect $log"}
}
if((Get-Content "$dir/module.txt") -cne $hash -or (Get-FileHash $module).Hash -cne $hash){throw 'Editor changed'}
$text=Get-Content $log -Raw
if(!$text.Contains("KIT_FILM build=v1.5.8   /   $iteration owner=") -or
   $text -notmatch 'Set ProjectVersion to 1\.5\.8\.' -or $text -notmatch 'LogD3D12RHI:' -or
   $text -notmatch 'KIT_FILM build=[^\r\n]+ owner=\d+ credits=600\b' -or
   $text -notmatch 'Result=\{Success\} Name=\{StrikeDefuseKit\} Path=\{ModArena.QA.StrikeDefuseKit\}' -or
   $text -match 'Ensure condition failed|Fatal error|LogAutomationController: Error:' -or
   $text -notmatch 'KIT_FILM PASS interrupted=1 resolved=(39[5-9]|40[0-2]) credits=4400 cleanup=1 frames=216\b'){
    (Select-String -Path $log -Pattern 'KIT_FILM|Error:|Ensure condition|Fatal error'|Select-Object -Last 12).Line
    throw 'Defuse kit film did not complete'
}
$resolution=[int]$Matches[1]
$inputs=[regex]::Matches($text,'KIT_FILM input=(up|down) beat=(\d+)')
if(($inputs|ForEach-Object {$_.Groups[1].Value+$_.Groups[2].Value}) -join '/' -cne 'down54/up102/down126/up434'){
    throw 'Wrong interaction sequence'
}
$marks=[regex]::Matches($text,'KIT_FILM pouch=(\d+) x=([\d.]+) y=([\d.]+) progress=(\d+)')
if($marks.Count -ne 4){throw 'Missing kit projections'}
$frames=@(Get-ChildItem -LiteralPath "$dir/Saved" -File -Filter 'Kit????.png'|Sort-Object Name)
if($frames.Count -ne 216){throw "Expected 216 images, received $($frames.Count)"}
Add-Type -AssemblyName System.Drawing
$labels=for($i=0;$i -lt 216;++$i){
    if($frames[$i].Name -cne ('Kit{0:D4}.png' -f $i)){throw "Missing sequence image $i"}
    $im=[Drawing.Bitmap]::new($frames[$i].FullName)
    try{if($im.Width -ne 1280 -or $im.Height -ne 720){throw "Wrong viewport size $i"}}finally{$im.Dispose()}
    $event=if($i -lt 12){'Planted'}elseif($i -lt 36){'First press'}elseif($i -lt 48){'Interrupted'}
        elseif(2*$i -lt $resolution){'Second press'}else{'Resolved'}
    [pscustomobject]@{File=$frames[$i].Name;Seconds=[math]::Round($i/30,4);Event=$event}
}
# Check the projected pouch against the same player's camera during the
# interruption. The active C4 and HUD remain visible in both conditions.
$clear=[Drawing.Bitmap]::new($frames[42].FullName)
try{
    for($i=0;$i -lt 4;++$i){
        $g=$marks[$i].Groups
        $n=[int]$g[1].Value
        $x=[int][double]$g[2].Value
        $y=[int][double]$g[3].Value
        if($n -ne @(30,66,123,192)[$i] -or [math]::Abs([int]$g[4].Value-@(12,12,50,96)[$i]) -gt 3 -or
           $x -lt 80 -or $x -gt 740 -or $y -lt 110 -or $y -gt 560){throw "Invalid kit sample $n"}
        $held=[Drawing.Bitmap]::new($frames[$n].FullName)
        $changed=0
        try{
            foreach($xx in ($x-18)..($x+18)){
                foreach($yy in ($y-13)..($y+13)){
                    $a=$held.GetPixel($xx,$yy)
                    $b=$clear.GetPixel($xx,$yy)
                    if([math]::Abs($a.R-$b.R)+[math]::Abs($a.G-$b.G)+[math]::Abs($a.B-$b.B) -gt 75){++$changed}
                }
            }
        }finally{$held.Dispose()}
        if($changed -lt 120){throw "Insufficient visible change at kit projection $n ($changed of 999)"}
        Write-Output "Pouch $n progress $($g[4].Value)% changed $changed of 999"
    }
}finally{$clear.Dispose()}
if(!$CheckOnly){$labels|Export-Csv -LiteralPath "$dir/Labels.csv" -NoTypeInformation -NoClobber}
"PASS $iteration kit purchase, interrupted hold, full defuse and cleanup. 216 images at 30 fps under $dir/Saved/Kit%04d.png"
