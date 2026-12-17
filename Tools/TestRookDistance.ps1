#requires -Version 7.4
# One isolated, exit-on-completion editor process. No files are written by -ReviewRun.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(30,600)][int]$WallSeconds=180,
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+\z')][string]$ReviewRun
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$flags=@('-game','-RenderOffscreen','-d3d12','-windowed','-ForceRes','-ResX=960','-ResY=540',
    '-NoLiveCoding','-NoSplash','-nosound','-unattended','-nop4','-NoSteam','-NoMessaging',
    '-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol','-FORCELOGFLUSH',
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    '-RookDistance')
$url='/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?Profile=Foundry?Practice=1?Front=Match'
if($ReviewRun){
    $dir=(Resolve-Path -LiteralPath "$root\Saved\RookDistance\$ReviewRun").Path
}else{
    $dir=(New-Item -ItemType Directory -Path "$root\Saved\RookDistance\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    (Get-FileHash -LiteralPath $module).Hash | Set-Content -LiteralPath "$dir\module.sha256"
}
Write-Host "Rook distance evidence $dir"
$sha=(Get-Content -LiteralPath "$dir\module.sha256" -Raw).Trim()
if($sha -cnotmatch '^[A-F0-9]{64}$'){throw 'Missing editor module fingerprint'}
$log="$dir\Game.log"
if(!$ReviewRun){
    $launch=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
    $launch.WorkingDirectory=$root
    $launch.UseShellExecute=$false
    $launch.CreateNoWindow=$true
    $launch.WindowStyle='Hidden'
    $launch.RedirectStandardOutput=$true
    foreach($arg in (@("$root\ModArena.uproject",$url)+$flags+@(
        '-ExecCmds=t.MaxFPS 60,Automation RunTests ModArena.Cast.RookDistance',
        '-TestExit=Automation Test Queue Empty',"-UserDir=$dir","-AbsLog=$log"))){
        $launch.ArgumentList.Add($arg)
    }
    $proc=[Diagnostics.Process]::Start($launch)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit(1000*$WallSeconds)){throw "Timeout after $WallSeconds seconds"}
        if($proc.ExitCode){throw "Editor exited $($proc.ExitCode)"}
    }finally{
        if(!$proc.HasExited){$proc.Kill($true)}
        $proc.Dispose()
    }
    if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor module changed during test'}
}
$text=Get-Content -Raw -LiteralPath $log
$command=[regex]::Match($text,'LogInit: Command Line: (.*)').Groups[1].Value.Split(' ')
foreach($arg in ($flags+@($url))){if($arg -cnotin $command){throw "Missing $arg in $log"}}
if(!$text.Contains('LogD3D12RHI: InitD3DDevice:') -or !$text.Contains('t.MaxFPS = "60"') -or
   $text -notmatch 'Result=\{Success\}.*ModArena\.Cast\.RookDistance\b' -or
   $text -match 'LogTemp: Error:|Fatal error|Ensure condition failed|ROOK skipped|MAPFALLBACK|Result=\{Fail'){
    Select-String -LiteralPath $log -Pattern 'LogTemp: (?:Display|Warning): ROOK_(?:CONTOUR |DISTANCE .*pass=0)|LogAutomationController: Error:' |
        ForEach-Object { Write-Warning $_.Line }
    throw 'Incomplete rendered Rook automation'
}
$pattern='ROOK_DISTANCE style=([0-3]) team=([01]) competitive=([01]) cm=(700|2100) face=(\d+) chest=(\d+) good=(\d+) opposite=(\d+) paired=(\d+) gi=(\d+) reflections=(\d+) shadows=(\d+) pass=1\b'
$samples=[regex]::Matches($text,$pattern)
if($samples.Count -ne 32 -or [regex]::Matches($text,'ROOK_DISTANCE style=').Count -ne 32){throw 'Expected 32 distance cases'}
foreach($look in 0..3){foreach($side in 0,1){
    if([regex]::Matches($text,"ROOK dressed SK_Rook style=$look team=$side bones=\d+ slots=10\b").Count -lt 2){
        throw "Missing Rook dress confirmation for style $look team $side under both presets"
    }
}}
$facePattern='ROOK_CONTOUR case=(\d+) triangles=(\d+) bounds=(-?\d+),(-?\d+),(-?\d+),(-?\d+) warm=(\d+) changed=(\d+) unstable=(\d+) peak=(\d+) face=(\d+) stray=(\d+) depth=(\d+) depthOutside=(\d+) overlap=(\d+)\b'
$poses=[regex]::Matches($text,$facePattern)
if($poses.Count -ne 16){throw 'Expected 16 contour comparisons'}
for($i=0;$i -lt $poses.Count;$i++){
    $case,$tris,$left,$top,$right,$bottom,$warm,$changed,$unstable,$peak,$stable,$stray,$depth,$outside,$overlap=1..15|ForEach-Object {[int]$poses[$i].Groups[$_].Value}
    $area=($right-$left+1)*($bottom-$top+1)
    if($case -ne $i -or $tris -lt 500 -or $left -lt 0 -or $right -ge 512 -or $top -lt 0 -or $bottom -ge 768 -or
       $left -ge $right -or $top -ge $bottom -or $changed -lt $stable -or $changed -gt $area -or $unstable -gt $area -or
       $peak -lt 9 -or $peak -gt 255 -or $warm -gt $area -or $stable -lt 9*$stray -or
       $depth -lt 40 -or $depth -gt $area -or $outside -gt 32 -or $overlap -lt 20 -or
       $overlap -gt $stable -or $overlap -gt $depth){throw "Invalid contour or depth evidence in case $i"}
}
$seen=@{}
$rows=foreach($sample in $samples){
    $style,$team,$competitive,$cm,$face,$chest,$good,$opposite,$paired,$gi,$reflection,$shadow=1..12|ForEach-Object {[int]$sample.Groups[$_].Value}
    $key="$style/$team/$competitive/$cm"
    $diagnostic=$poses[8*$competitive+2*$style+$team].Groups
    $low=$gi -eq 32 -and $reflection -eq 2 -and $shadow -eq 2
    $area=if($cm -eq 700){3952}else{468}
    if($seen[$key] -or $low -ne [bool]$competitive -or $gi -lt 1 -or $reflection -lt 1 -or
       $face -ne [int]$diagnostic[11].Value -or $face -lt 40 -or $face -gt 20000 -or $chest -ne $area -or $good*10 -lt $chest -or
       $good -le 2*$opposite -or $good+$opposite -gt $chest -or $paired -gt $good -or
       (!$team -and $paired) -or ($team -and ($paired*16 -lt $chest -or $paired -gt $seen["$style/0/$competitive/$cm"]))){
        throw "Invalid Rook measurements for $key"
    }
    $seen[$key]=$good
    [pscustomobject]@{Style=$style;Team=$team;Competitive=$competitive;DistanceCM=$cm;Face=$face;Chest=$chest
        Changed=$diagnostic[8].Value;Unstable=$diagnostic[9].Value;Peak=$diagnostic[10].Value;Stray=$diagnostic[12].Value
        Depth=$diagnostic[13].Value;DepthOutside=$diagnostic[14].Value;Overlap=$diagnostic[15].Value
        Good=$good;Opposite=$opposite;Paired=$paired;GI=$gi;Reflections=$reflection;Shadows=$shadow}
}
if(!$ReviewRun){$rows|Export-Csv -LiteralPath "$dir\measurements.csv"}
$minFace=($rows.Face|Measure-Object -Minimum).Minimum
$minPaired=($rows|Where-Object Team -eq 1|Measure-Object Paired -Minimum).Minimum
"Passed $($rows.Count) distance cases. Minimum $minFace stable face pixels and $minPaired red-to-blue chest pixels."
