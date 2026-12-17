#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$PackageRoot,
    [ValidateSet('PumpHouse','Spillway')][string]$Arena='PumpHouse',
    [ValidateRange(50,200)][int]$ScreenPercentage=150,
    [switch]$FourK
)
$ErrorActionPreference='Stop'
$width,$height=if($FourK){3840,2160}else{1920,1080}
if($FourK -and !$PSBoundParameters.ContainsKey('ScreenPercentage')){ $ScreenPercentage=50 }
if($FourK -and $ScreenPercentage -notin 50,100){ throw 'Use 50 or 100 for the 4K comparison.' }
if(!$FourK -and $ScreenPercentage -lt 100){ throw 'Use -FourK for render scales below 100%.' }
$size="$($width)x$height"
# Compare exact raster sizes when the requested percentage produces integral pixel counts.
$expected=if($FourK -or $ScreenPercentage % 5 -eq 0){
    "$($width*$ScreenPercentage/100)x$($height*$ScreenPercentage/100)"
}
$root=Split-Path $PSScriptRoot -Parent
$dir=(New-Item -ItemType Directory -Path "$root\Saved\Reflex\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID" -Force).FullName
$env:TEMP=$env:TMP="$root\Intermediate"
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor.exe"
$project=@("$root\ModArena.uproject")
if($PackageRoot){
    $exe=(Resolve-Path -LiteralPath "$PackageRoot\Archive\Windows\ModArena\Binaries\Win64\ModArena.exe").Path
    $project=@()
    $hash=(Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash
    if(Test-Path -LiteralPath "$PackageRoot\archive-sha256.txt"){
        $manifest=Get-Content -LiteralPath "$PackageRoot\archive-sha256.txt"
        if("$hash Archive\Windows\ModArena\Binaries\Win64\ModArena.exe" -notin $manifest){throw 'Package hash mismatch'}
    }
    Set-Content -LiteralPath "$dir\client.sha256" -Value $hash
}
Write-Output "Testing $exe in $dir"
$results=@()
foreach($step in 'Unavailable','Off','Enable','ProviderOff','Restore','Disable'){
    $probe=if($step -eq 'ProviderOff'){'Unavailable'}else{$step}
    $log="$dir\$step.log"
    $flags=$project+@("/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=$($Arena)?Practice=1",
        '-game','-windowed',"-ResX=$width","-ResY=$height",'-ForceRes','-NoVSync','-NoSplash','-unattended','-NoLiveCoding',
        '-NoSound','-nop4','-ArenaLatencyTest',"-ReflexProbe=$probe","-UserDir=$dir","-AbsLog=$log")
    if($step -eq 'Unavailable'){$flags+=@('-nullrhi','-NoShaderCompile')}
    elseif($step -eq 'ProviderOff'){
        # Exercise the real renderer with the bundled Reflex handler disabled before startup.
        $flags+='-ini:Engine:[SystemSettings]:t.DisableCustomTickRateHandler=1'
    }else{
        # Enable only the raster observer. -Survey would replace the latency camera.
        $flags+=@('-ArenaBenchmark','-PanStudy','-MeasureRaster',"-ExecCmds=r.ScreenPercentage $ScreenPercentage,ModArena.Benchmark")
    }
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$exe
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.RedirectStandardOutput=$true
    $start.WindowStyle='Hidden'
    foreach($flag in $flags){$start.ArgumentList.Add($flag)}
    $child=[Diagnostics.Process]::Start($start)
    try {
        $child.BeginOutputReadLine()
        if(!$child.WaitForExit(150000)){
            if(!$child.HasExited){$child.Kill()}
            throw "Timeout for $probe. See $log"
        }
        $code=$child.ExitCode
    } finally {$child.Dispose()}
    $text=Get-Content -LiteralPath $log -Raw
    Select-String 'LogTemp: .*REFLEX ' $log|ForEach-Object Line
    $before=[int]($probe -in 'Restore','Disable')
    $after=[int]($probe -in 'Enable','Restore')
    if($code -or $text -match 'Error: REFLEX|Fatal error|Ensure condition failed|Unable to turn on low latency' -or
       !$text.Contains("REFLEX probe=$probe before=$before after=$after") -or !$text.Contains("LOCATION $Arena practice=1")){
        throw "Reflex $probe failed, see $log"
    }
    if($probe -eq 'Unavailable'){
        $saved=[int]($step -eq 'ProviderOff')
        if(!$text.Contains("REFLEX available=0 saved=$saved active=0") -or
           !$text.Contains('status=Unavailable') -or !$text.Contains('REFLEX fallback complete')){
            throw "Unexpected fallback state. See $log"
        }
        if($saved -and !$text.Contains("REFLEX live=0 available=0 cap=0.00 vsync=0 size=$size")){
            throw "Rendered fallback failed. See $log"
        }
        continue
    }
    if(!$text.Contains("REFLEX available=1 saved=$before active=$before")){throw "Setting did not persist for $probe"}
    if($text -notmatch 'REFLEX samples=(\d+) latency_ms=([\d.]+) p95_ms=([\d.]+) gpu_ms=([\d.]+) frame_ms=([\d.]+)'){
        throw "Missing measurements in $log"
    }
    $results+=[pscustomobject]@{Arena=$Arena;Viewport=$size;Scene=$expected;Probe=$probe;Mode=$after;Samples=[int]$Matches[1];MedianMs=[double]$Matches[2];P95Ms=[double]$Matches[3];GpuMs=[double]$Matches[4];FrameMs=[double]$Matches[5]}
    $live="REFLEX live=$after available=1 cap=0.00 vsync=0 size=$size"
    if([regex]::Matches($text,[regex]::Escape($live)).Count -ne 2 -or
       !$text.Contains('r.ScreenPercentage = "'+$ScreenPercentage+'"') -or
       !$text.Contains('RASTER aa=4 dynamic=0') -or
       $text -notmatch "RASTER scene=(\d+x\d+) hud=\d+x\d+ sceneFrames=(\d+) hudFrames=\d+ changes=0" -or
       [int]$Matches[2] -lt 560 -or ($expected -and $Matches[1] -ne $expected)){
        throw "Unexpected viewport, frame limit or render dimensions. See $log"
    }
    $results[-1].Scene=$Matches[1]
    $trace="$dir\Saved\ArenaBenchmark.csv"
    # Move this process's trace aside so a failed write cannot reuse a prior pan.
    Move-Item -LiteralPath $trace -Destination "$dir\$step.csv"
    $records=Import-Csv -LiteralPath "$dir\$step.csv"
    if($records.Count -lt 561){throw "Missing timing samples in $dir\$step.csv"}
    $poses=($records[201..560] | Select-Object x,y,z,pitch,yaw | ConvertTo-Csv) -join "`n"
    if($step -eq 'Off'){ $reference=$poses }
    elseif($poses -cne $reference){throw "Mismatched camera path. See $dir\$step.csv"}
}
if($results.Count -ne 4 -or @($results|Where-Object {$_.Samples -ne 360 -or $_.MedianMs -le 0 -or $_.GpuMs -lt .8*$_.FrameMs}).Count){
    throw "Incomplete latency data or insufficient GPU load. See $dir"
}
$results|Export-Csv "$dir\Results.csv"
Write-Output "Reflex comparison complete $dir"
