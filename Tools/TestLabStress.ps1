param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(1,60)][int]$Cycles=6,
    [switch]$Rendered,
    [ValidateRange(0,60000)][double]$MaxP99Ms=0
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$editor=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$tag=[DateTime]::UtcNow.Ticks.ToString()
$out=Join-Path $root "Saved\LabStress\$tag"
New-Item -ItemType Directory -Path $out | Out-Null
$log=Join-Path $out 'LabStress.log'
$frames=Join-Path $out 'Frames.csv'
$mode=if($Rendered){'Rendered-1280x720'}else{'NullRHI'}
$flags=if($Rendered){@('-RenderOffscreen','-windowed','-ResX=1280','-ResY=720','-NoVSync')}else{@('-nullrhi','-NoShaderCompile')}
$env:TMP=Join-Path $root 'Intermediate'
$env:TEMP=$env:TMP
Write-Output "Lab stress $mode. Results in $out"
& $editor "$root\ModArena.uproject" -game -LabStress "-LabStressCycles=$Cycles" "-LabStressRun=$tag" -UseFixedTimeStep -FPS=60 -unattended -nosound -nop4 -NoLiveCoding -NoSplash @flags "-AbsLog=$log" *> "$out\Console.txt"
if($LASTEXITCODE -or !(Test-Path -LiteralPath $log) -or
    (Select-String -LiteralPath $log -Pattern 'Error: LAB|Fatal error|Ensure condition failed' -Quiet) -or
    !(Select-String -LiteralPath $log -Pattern "LABSTRESS complete cycles=$Cycles frames=$($Cycles*150) " -Quiet)){
    throw "Combined simulation failed. See $log and $out\Console.txt"
}
$rows=@(Import-Csv -LiteralPath $frames)
if($rows.Count -ne 150*$Cycles){throw "Unexpected sample count in $frames"}
$times=New-Object 'double[]' $rows.Count
for($i=0;$i -lt $rows.Count;$i++){
    $row=$rows[$i]
    if([int]$row.cycle -ne [math]::Floor($i/150) -or [int]$row.frame -ne $i%150){throw "Missing or unordered sample $i"}
    $times[$i]=[double]::Parse($row.wall_ms,[Globalization.CultureInfo]::InvariantCulture)
    if(!($times[$i] -gt 0) -or [double]::IsInfinity($times[$i])){throw "Invalid wall time at sample $i"}
}
[Array]::Sort($times)
$stats=[ordered]@{
    mode=$mode
    simulationHz=60
    excludedWarmupCycles=1
    cycles=$Cycles
    frames=$rows.Count
    models=@($rows.model | Sort-Object -Unique)
    peak=@{}
    wallMs=@{}
    p99BudgetMs=$MaxP99Ms
}
foreach($key in 'effects','drops','stains','soft','shards','embedded','moving_hits','loose','cuts'){
    $stats.peak[$key]=[int](($rows | ForEach-Object {[int]$_.$key} | Measure-Object -Maximum).Maximum)
}
foreach($p in 50,95,99,100){
    $stats.wallMs["p$p"]=$times[[int][math]::Ceiling($times.Length*$p/100)-1]
}
$stats | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath "$out\Summary.json" -Encoding UTF8
Write-Output "Combined lab passed. $($rows.Count) intervals, p99 $($stats.wallMs.p99) ms, peak $($stats.wallMs.p100) ms. $out"
if($MaxP99Ms -gt 0 -and $stats.wallMs.p99 -gt $MaxP99Ms){
    throw "Lab p99 exceeded $MaxP99Ms ms. See $out\Summary.json"
}
