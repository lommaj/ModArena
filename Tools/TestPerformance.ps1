param(
    [string]$PackageRoot,
    [string]$Budget,
    [switch]$MeasureRaster,
    [ValidateSet(50,100)][int]$ScreenPercentage=100,
    [string]$EngineRoot = "$HOME\Epic Games\UE_5.9",
    [ValidateSet('Foundry','Lab','PumpHouse','Spillway')][string[]]$Scene = @('Foundry','Lab','PumpHouse','Spillway'),
    [ValidateSet('Quality','Competitive')][string[]]$Preset = @('Quality','Competitive'),
    [switch]$Capture,[switch]$FinishFrame,[switch]$BenchmarkQueue,
    [ValidateRange(1,8)][int]$Repeats = 1,
    [ValidateRange(0.25,3)][double]$Warmup = 1.5,
    [ValidateRange(640,7680)][int]$Width = 2560,
    [ValidateRange(360,4320)][int]$Height = 1440
)
$ErrorActionPreference='Stop'
if(!$MeasureRaster -and $ScreenPercentage -ne 100){throw 'Use -MeasureRaster for scaled measurements.'}
if($MeasureRaster){
    if(!$PSBoundParameters.ContainsKey('Scene')){$Scene=@('PumpHouse','Spillway')}
    if($Capture -or @($Scene|Where-Object {$_ -notin 'PumpHouse','Spillway'}).Count){
        throw 'Use -MeasureRaster only on the two pan routes without screenshot capture.'
    }
    if(($Width*$ScreenPercentage)%100 -or ($Height*$ScreenPercentage)%100){throw 'Expected integral input dimensions.'}
}
$project=Split-Path $PSScriptRoot -Parent
$env:TMP="$project\Intermediate"
$env:TEMP=$env:TMP
$engine="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$arguments=@("$project\ModArena.uproject")
$binary="$project\Binaries\Win64\UnrealEditor-ModArena.dll"
if($PackageRoot){
    $PackageRoot=(Resolve-Path -LiteralPath $PackageRoot).Path
    $engine=(Resolve-Path -LiteralPath "$PackageRoot\Archive\Windows\ModArena\Binaries\Win64\ModArena.exe").Path
    $binary=$engine
    $arguments=@()
}
$out="$project\Saved\Performance\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID"
New-Item -Path $out -ItemType Directory -Force | Out-Null
Write-Output "Writing $out"
$git=(Get-Command git -ErrorAction SilentlyContinue).Source
if(!$git){$git='C:\Program Files\Git\cmd\git.exe'}
$info=[ordered]@{
    benchmarkQueue=[bool]$BenchmarkQueue
    measureRaster=[bool]$MeasureRaster
    screenPercentage=$ScreenPercentage
    courseCapture=[bool]$Capture; finishCurrentFrame=[bool]$FinishFrame
    utc=[datetime]::UtcNow.ToString('o')
    commit=(& $git -C $project rev-parse HEAD)
    sourceStatus=@(& $git -C $project status --short -- Source Config)
    packageRoot=$PackageRoot
    binary=$binary
    binarySHA256=(Get-FileHash -LiteralPath $binary).Hash
    dllSHA256=if(!$PackageRoot){(Get-FileHash -LiteralPath $binary).Hash}
    cpu=(Get-CimInstance Win32_Processor | Select-Object Name,NumberOfCores,NumberOfLogicalProcessors)
    gpu=@(Get-CimInstance Win32_VideoController | Select-Object Name,DriverVersion)
    os=(Get-CimInstance Win32_OperatingSystem | Select-Object Caption,BuildNumber,TotalVisibleMemorySize)
    resolution="${Width}x${Height}"; warmupSeconds=$Warmup; seed=7919
    measurement='Observational'
}
$info | ConvertTo-Json -Depth 6 | Set-Content "$out\Run.json"

function Measure-BenchmarkSeries($Data,[string]$Column){
    [double[]]$values=@(foreach($row in $Data){ if([double]$row.$Column -gt 0){[double]$row.$Column} })
    if(!$values.Length){throw "No positive $Column samples in $out"}
    [Array]::Sort($values)
    $result=@{}
    foreach($p in 50,95,99,100){
        $result[$p]=[Math]::Round($values[[int][Math]::Ceiling($values.Length*$p/100)-1],3)
    }
    return $result
}

$failures=@()
foreach($name in $Scene){
    foreach($setting in $Preset){
        $fast=$setting -eq 'Competitive'
        foreach($pass in 1..$Repeats){
            $tag="$name-$setting-$pass"
            $log="$out\$tag.log"
            $flags=@()
            $pan=$name -in 'PumpHouse','Spillway'
            if($name -eq 'Lab'){
                $flags+='-LabTest'
                $end='LAB test complete'
            }else{
                $flags+="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Profile=Foundry?Arena=$name"
                if($pan){
                    $flags+=@('-Survey','-PanStudy')
                    $end='SURVEY 2 at'
                    if($MeasureRaster){$flags+='-MeasureRaster';$end='RASTER pan complete'}
                }else{
                    $flags+='-CourseTest'
                    $end='COURSE complete'
                }
            }
            if($BenchmarkQueue){$flags+='-BenchmarkQueue'}
            if($fast){$flags+='-CompetitiveProfile'}
            if($name -eq 'Foundry' -and $Capture){$flags+='-CourseCapture'}
            $saved="$project\Saved"
            if($PackageRoot){
                $flags+="-UserDir=$out\$tag"
                $saved="$out\$tag\Saved"
            }
            $commands="-ExecCmds=t.MaxFPS 0,r.DynamicRes.OperationMode 0,r.ScreenPercentage $ScreenPercentage"
            if($MeasureRaster){$commands+=',r.AntiAliasingMethod 4'}
            $commands+=',ModArena.Benchmark'
            if($FinishFrame){$commands+=',r.FinishCurrentFrame 1'}
            $start=Get-Date
            $startInfo=[Diagnostics.ProcessStartInfo]::new()
            $startInfo.FileName=$engine
            $startInfo.WorkingDirectory=$project
            $startInfo.WindowStyle='Hidden'
            $startInfo.UseShellExecute=$false
            $startInfo.RedirectStandardOutput=$true
            $launch=$arguments+$flags+@('-game','-RenderOffscreen','-windowed',"-ResX=$Width","-ResY=$Height",
                '-NoVSync','-NoSplash','-NoLiveCoding','-ArenaBenchmark','-unattended','-nop4','-nosound',$commands,"-AbsLog=$log")
            foreach($item in $launch){$startInfo.ArgumentList.Add($item)}
            $stdout=[IO.File]::Create("$out\$tag-console.txt")
            try{
                $proc=[Diagnostics.Process]::Start($startInfo)
                try{
                    $copy=$proc.StandardOutput.BaseStream.CopyToAsync($stdout)
                    if(!$proc.WaitForExit(240000)){
                        if(!$proc.HasExited){$proc.Kill()}
                        throw "Timeout in $log"
                    }
                    $copy.GetAwaiter().GetResult()|Out-Null
                    $exitCode=$proc.ExitCode
                }finally{$proc.Dispose()}
            }finally{$stdout.Dispose()}
            if($exitCode -or !(Select-String $end $log -Quiet) -or
                !(Select-String "BENCH competitive=$([int]$fast) seed=7919" $log -Quiet) -or
                (Select-String 'Fatal error|Ensure condition failed|MAPFALLBACK|Failed to compile Material|missing usage flag' $log -Quiet)){
                throw "Incomplete benchmark. Check $log"
            }
            if($BenchmarkQueue -and !(Select-String 'BENCH offscreen GPU queue depth 2' $log -Quiet)){throw "Missing benchmark pacing in $log"}
            if($PackageRoot){
                foreach($settingCheck in 'r.DynamicRes.OperationMode = "0"','t.MaxFPS = "0"',('r.ScreenPercentage = "'+$ScreenPercentage+'"')){
                    if(!(Select-String -SimpleMatch $settingCheck $log -Quiet)){throw "Missing $settingCheck in $log"}
                }
            }
            if(Select-String 'Error: (ARENA|LAB|COURSE)' $log -Quiet){$failures+="Gameplay failure in $log"}
            if($fast -and !(Select-String "BENCH competitive=1 seed=7919 gi=32 reflections=2 shadows=2 screen=$ScreenPercentage" $log -Quiet)){
                $failures+="Competitive graphics settings missing in $log"
            }
            if(!$fast -and !(Select-String "BENCH competitive=0 seed=7919 gi=16 reflections=1 shadows=5 screen=$ScreenPercentage" $log -Quiet)){
                $failures+="Quality graphics settings differ from the reference in $log"
            }
            if($name -eq 'Foundry' -and !(Select-String 'METRIC route=3' $log -Quiet)){throw "Missing lap in $log"}
            if($pan){
                if(!(Select-String "MAPCHECK $name total=\d+ failed=0" $log -Quiet)){throw "Check geometry in $log"}
            }
            if($MeasureRaster){
                $sceneSize='{0}x{1}' -f ($Width*$ScreenPercentage/100),($Height*$ScreenPercentage/100)
                $hudSize="$($Width)x$Height"
                $raster=Select-String "RASTER scene=$sceneSize hud=$hudSize sceneFrames=(\d+) hudFrames=(\d+) changes=0$" $log
                if(!$raster -or !(Select-String 'RASTER aa=4 dynamic=0' $log -Quiet) -or
                   [int]$raster.Matches[0].Groups[1].Value -lt 100 -or [int]$raster.Matches[0].Groups[2].Value -lt 100){
                    throw "Expected stable TSR $sceneSize and HUD $hudSize, see $log"
                }
                Write-Output $raster.Line
            }elseif($pan){
                foreach($index in 0..2){
                    $shot=Get-Item -LiteralPath "$saved\${name}View$index.png"
                    if($shot.LastWriteTime -lt $start -or $shot.Length -lt 1000){throw "Missing fresh image for $tag view $index"}
                    $bytes=[IO.File]::ReadAllBytes($shot.FullName)
                    $size=[Convert]::ToHexString($bytes,16,8)
                    if($size -ne ('{0:X8}{1:X8}' -f $Width,$Height)){throw "Unexpected output dimensions for $tag view $index"}
                    Copy-Item -LiteralPath $shot.FullName -Destination "$out\$tag-$index.png"
                }
            }
            if($name -eq 'Foundry' -and $Capture){
                foreach($index in 0..2){
                    $shot=Get-Item -LiteralPath "$saved\FoundryLap$index.png"
                    if($shot.LastWriteTime -lt $start -or $shot.Length -lt 1000){throw "Missing lap frame $index"}
                    Copy-Item -LiteralPath $shot.FullName -Destination "$out\$tag-$index.png"
                }
            }
            $trace=Get-Item -LiteralPath "$saved\ArenaBenchmark.csv"
            if($trace.LastWriteTime -lt $start){throw "Stale trace for $tag"}
            Copy-Item -LiteralPath $trace.FullName -Destination "$out\$tag.csv"
            $records=Import-Csv "$out\$tag.csv"
            if($MeasureRaster){
                # A stable viewport from a stalled camera is not a completed benchmark.
                $axis=if($name -eq 'PumpHouse'){'y'}else{'x'}
                $origin,$destination=if($name -eq 'PumpHouse'){1510,100}else{16,1786}
                $angle,$turn=if($name -eq 'PumpHouse'){-75,69}else{-10,-42}
                $previous=0
                foreach($sample in $records){
                    $t=([double]$sample.$axis-$origin)/($destination-$origin)
                    if($t -lt $previous-.0001 -or $t -gt $previous+.01 -or
                        [Math]::Abs([double]$sample.yaw-($angle+$turn*$t)) -gt .02){
                        throw "Unexpected camera path at $($sample.seconds) s in $tag"
                    }
                    $previous=$t
                }
                if($previous -lt .999){throw "Incomplete camera traversal in $tag"}
                if([Math]::Abs([int]$raster.Matches[0].Groups[1].Value-$records.Count) -gt 4 -or
                   [Math]::Abs([int]$raster.Matches[0].Groups[2].Value-$records.Count) -gt 4){
                    throw "Incomplete scene or HUD coverage in $tag"
                }
            }
            $cold=@($records | Where-Object {[double]$_.seconds -le $Warmup})
            $warm=@($records | Where-Object {[double]$_.seconds -gt $Warmup})
            $warm | Sort-Object {[double]$_.frame_ms} -Descending | Select-Object -First 12 |
                Export-Csv -LiteralPath "$out\$tag-outliers.csv"
            if($warm.Count -lt 100){ throw "Insufficient steady samples in $log" }
            foreach($phase in 'Cold','Warm'){
                $interval=if($phase -eq 'Cold'){$cold}else{$warm}
                $wall=Measure-BenchmarkSeries $interval frame_ms
                $game=Measure-BenchmarkSeries $interval game_ms
                $render=Measure-BenchmarkSeries $interval render_ms
                $gpu=Measure-BenchmarkSeries $interval gpu_ms
                $resident=Measure-BenchmarkSeries $interval resident_bytes
                $pool=($interval | Measure-Object pool_bytes -Maximum).Maximum
                $required=($interval | Measure-Object required_bytes -Maximum).Maximum
                $row=[pscustomobject][ordered]@{
                    Run=$tag; Phase=$phase; Frames=$interval.Count
                    Peak=$wall[100]; P50=$wall[50]; P95=$wall[95]; P99=$wall[99]
                    Game95=$game[95]; Game99=$game[99]; Render95=$render[95]; Render99=$render[99]; GPU95=$gpu[95]; GPU99=$gpu[99]
                    ResidentMiB=[Math]::Round($resident[100]/1MB)
                    PoolMiB=[Math]::Round($pool/1MB); RequiredMiB=[Math]::Round($required/1MB)
                }
                $row | Export-Csv "$out\Summary.csv" -Append
                Write-Output "$tag $phase p95=$($wall[95]) ms p99=$($wall[99]) ms"
            }
        }
    }
}
if($failures.Count){throw ($failures -join [Environment]::NewLine)}
if($Budget){ & "$PSScriptRoot\TestPerformanceBudget.ps1" -Report $out -Budget $Budget }
