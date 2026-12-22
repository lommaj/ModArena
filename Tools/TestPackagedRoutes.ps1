#requires -Version 7.4
# Run the ordinary movement course in a packaged Development client. Keep the
# temporary caps, settings, CSV files and logs isolated from normal play.
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [switch]$IncludeUncapped,
    [string]$CheckOnly
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$job=(Resolve-Path -LiteralPath $PackageRoot).Path
$exe='Archive\Windows\ModArena\Binaries\Win64\ModArena.exe'
$manifest=Get-Content -LiteralPath "$job\archive-sha256.txt"
$artifacts=foreach($file in @($exe,'Archive\Windows\ModArena\Mods\Foundry.ini','Archive\Windows\ModArena\Mods\Orbit.ini',
    'Archive\Windows\ModArena\Mods\Foundry.mod.json','Archive\Windows\ModArena\Mods\Orbit.mod.json')){
    $digest=(Get-FileHash -LiteralPath "$job\$file").Hash
    if("$digest $file" -notin $manifest){throw "Build mismatch for $file"}
    "$digest $file"
}
if($CheckOnly){
    $out=(Resolve-Path -LiteralPath $CheckOnly).Path
    if(Compare-Object $artifacts (Get-Content -LiteralPath "$out\inputs.txt")){throw 'Different package inputs'}
}else{
    $out=(New-Item -ItemType Directory -Path "$root\Saved\Movement\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    $artifacts | Set-Content -LiteralPath "$out\inputs.txt"
}
Write-Host "Movement review $out"
function Start-RouteRun($Arena,$Profile,$Cap,$Path){
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName="$job\$exe"
    $start.WorkingDirectory=$root
    $start.Environment['TMP']=$start.Environment['TEMP']="$root\Intermediate"
    $start.WindowStyle='Hidden'
    $start.UseShellExecute=$false
    $start.RedirectStandardOutput=$true
    foreach($item in @("/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Profile=$($Profile)?Arena=$Arena",
        '-game','-CourseTest','-windowed','-ResX=1440','-ResY=810','-RenderOffscreen','-NoVSync',
        '-NoSplash','-NoLiveCoding','-unattended','-nop4','-nosound','-ArenaBenchmark','-BenchmarkQueue',
        "-ExecCmds=t.MaxFPS $Cap,r.DynamicRes.OperationMode 0,r.ScreenPercentage 100,ModArena.Benchmark",
        "-UserDir=$Path","-AbsLog=$Path.log")){
        $start.ArgumentList.Add($item)
    }
    $p=[Diagnostics.Process]::Start($start)
    try{
        $p.BeginOutputReadLine()
        if(!$p.WaitForExit(140000)){
            if(!$p.HasExited){$p.Kill()}
            throw "Route timed out. Check $Path.log"
        }
        if($p.ExitCode){throw "Route exited with $($p.ExitCode). Check $Path.log"}
    }finally{$p.Dispose()}
}
$caps=if($IncludeUncapped){60,120,0}else{60,120}
$cases=foreach($map in 'PumpHouse','Spillway'){
    foreach($rules in 'Foundry','Orbit'){
        foreach($fps in $caps){
            $path="$out\$map-$rules-$fps"
            if(!$CheckOnly){
                Write-Host "Rendering $map $rules at $fps"
                Start-RouteRun $map $rules $fps $path
            }
            [pscustomobject]@{Arena=$map;Profile=$rules;Cap=$fps;Path=$path}
        }
    }
}

$results=foreach($case in $cases){
    $path=$case.Path
    $text=Get-Content -LiteralPath "$path.log" -Raw
    $id=$case.Profile.ToLowerInvariant()
    $loadedProfile=[regex]::Match($text,"MOD active [^\r\n]*\b$id@[\d.]+ rules=([0-9a-f]{32})")
    $speed=Select-String -LiteralPath "$job\Archive\Windows\ModArena\Mods\$id.ini" -Pattern '^Speed=([\d.]+)'
    if(!$speed -or !$loadedProfile.Success){throw "Missing profile or speed for $path"}
    if($text -match 'Error: COURSE|Fatal error|Ensure condition failed|MOD rejected|MAPFALLBACK|UseFixedTimeStep' -or
        !$text.Contains("LOCATION $($case.Arena) practice=1") -or
        !$text.Contains('LogD3D12RHI: Chosen D3D12 Adapter') -or
        !$text.Contains('r.ScreenPercentage = "100"') -or !$text.Contains('r.DynamicRes.OperationMode = "0"') -or
        !$text.Contains('t.MaxFPS = "'+$case.Cap+'"') -or !$text.Contains('BENCH offscreen GPU queue depth 2')){
        throw "Unexpected course settings. Check $path.log"
    }
    # Stage 5 emits COURSE complete only on the lower floor after the drop.
    $expected=@('3/0','3/1','3/2','3/3','4/0','4/1','4/2')
    if($case.Arena -eq 'PumpHouse'){$expected+=@('4/3','4/4','4/5','4/6')}
    $checkpoints=[regex]::Matches($text,'COURSE waypoint (\d+/\d+) at ') | ForEach-Object {$_.Groups[1].Value}
    if(($checkpoints -join ',') -ne ($expected -join ',') -or
       $text -notmatch '(?s)METRIC route=3 .*METRIC route=4 .*COURSE complete.*BENCH samples=(\d+)'){
        throw "Incomplete route. Check $path.log"
    }
    $count=[int]$Matches[1]
    $run=[regex]::Match($text,'METRIC speed=([\d.]+) stop=([\d.]+)')
    $hops=[regex]::Match($text,'METRIC hops=3 height=([\d.]+) time=([\d.]+) hz=([\d.]+)')
    $lower=[regex]::Match($text,'METRIC route=3 elapsed=([\d.]+) highest=([\d.]+)')
    $upper=[regex]::Match($text,'METRIC route=4 elapsed=([\d.]+) highest=([\d.]+)')
    if(!$run.Success -or !$hops.Success -or !$lower.Success -or !$upper.Success -or
        [double]$upper.Groups[2].Value -lt 370 -or ($case.Arena -eq 'Spillway' -and [double]$lower.Groups[2].Value -lt 370)){
        throw "Missing speed, jump or elevation evidence. Check $path.log"
    }
    if([math]::Abs([double]$run.Groups[1].Value - [double]$speed.Matches[0].Groups[1].Value) -gt .1){
        throw "Unexpected profile speed. Check $path.log"
    }
    $frames=Import-Csv -LiteralPath "$path\Saved\ArenaBenchmark.csv"
    if($frames.Count -ne $count -or $count -lt 2 -or [double]$frames[-1].seconds -le [double]$frames[0].seconds){
        throw "Incomplete frame trace for $path"
    }
    $hz=($count-1)/([double]$frames[-1].seconds-[double]$frames[0].seconds)
    $hopHz=[double]$hops.Groups[3].Value
    if($hopHz -le 0 -or $hz -le 0){throw "Missing measured input rate for $path"}
    if($case.Cap -and ([math]::Abs($hopHz-$case.Cap) -gt $case.Cap*.05 -or [math]::Abs($hz-$case.Cap) -gt $case.Cap*.05)){
        throw "Requested $($case.Cap) Hz, measured $hopHz during jumps and $hz overall. Check $path"
    }
    [pscustomobject]@{
        Arena=$case.Arena;Profile=$case.Profile;RulesHash=$loadedProfile.Groups[1].Value
        Cap=$case.Cap;ActualHz=[math]::Round($hz,2);HopHz=$hopHz
        Speed=[double]$run.Groups[1].Value;StopCm=[double]$run.Groups[2].Value
        JumpCm=[double]$hops.Groups[1].Value;HopsSec=[double]$hops.Groups[2].Value
        LoopSec=[double]$lower.Groups[1].Value;DropRouteSec=[double]$upper.Groups[1].Value
        FinalViewX=[double]$frames[-1].x;FinalViewY=[double]$frames[-1].y;FinalViewZ=[double]$frames[-1].z
        HighCm=[double]$upper.Groups[2].Value;Waypoints=$checkpoints.Count;Frames=$count
    }
}
foreach($pair in ($results|Group-Object Arena,Profile)){
    $a=$pair.Group | Where-Object Cap -eq 60
    foreach($b in $pair.Group | Where-Object Cap -ne 60){
        if($a.RulesHash -ne $b.RulesHash -or [math]::Abs($a.Speed-$b.Speed) -gt .1 -or [math]::Abs($a.StopCm-$b.StopCm) -gt .5 -or
           [math]::Abs($a.JumpCm-$b.JumpCm) -gt .5 -or
           [math]::Abs($a.HopsSec-$b.HopsSec) -gt (4/[math]::Min($a.HopHz,$b.HopHz)+.005)){
            throw "Movement differs at 60 Hz and $($b.ActualHz) Hz for $($pair.Name)"
        }
    }
}
$results|Export-Csv -LiteralPath "$out\Routes.csv"
$results
