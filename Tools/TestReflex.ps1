#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$PackageRoot,
    [ValidateSet('PumpHouse','Spillway')][string]$Arena='PumpHouse',
    [ValidateRange(100,200)][int]$ScreenPercentage=150
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$dir=(New-Item -ItemType Directory -Path "$root\Saved\Reflex\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID" -Force).FullName
$env:TEMP=$env:TMP="$root\Intermediate"
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor.exe"
$project=@("$root\ModArena.uproject")
if($PackageRoot){
    $exe=(Resolve-Path -LiteralPath "$PackageRoot\Archive\Windows\ModArena\Binaries\Win64\ModArena.exe").Path
    $project=@()
}
Write-Output "Testing $exe in $dir"
$results=@()
foreach($probe in 'Unavailable','Off','Enable','Restore','Disable'){
    $log="$dir\$probe.log"
    $flags=$project+@("/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=$($Arena)?Practice=1",
        '-game','-windowed','-ResX=1920','-ResY=1080','-ForceRes','-NoVSync','-NoSplash','-unattended','-NoLiveCoding',
        '-NoSound','-nop4','-ArenaLatencyTest',"-ReflexProbe=$probe","-UserDir=$dir","-AbsLog=$log",
        "-ExecCmds=r.ScreenPercentage $ScreenPercentage")
    if($probe -eq 'Unavailable'){$flags+=@('-nullrhi','-NoShaderCompile')}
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
        if(!$text.Contains('REFLEX fallback complete')){throw 'Missing unsupported-device check'}
        continue
    }
    if(!$text.Contains("REFLEX available=1 saved=$before active=$before")){throw "Setting did not persist for $probe"}
    if($text -notmatch 'REFLEX samples=(\d+) latency_ms=([\d.]+) p95_ms=([\d.]+) gpu_ms=([\d.]+) frame_ms=([\d.]+)'){
        throw "Missing measurements in $log"
    }
    $results+=[pscustomobject]@{Probe=$probe;Mode=$after;Samples=[int]$Matches[1];MedianMs=[double]$Matches[2];P95Ms=[double]$Matches[3];GpuMs=[double]$Matches[4];FrameMs=[double]$Matches[5]}
    if(!$text.Contains('size=1920x1080') -or !$text.Contains('r.ScreenPercentage = "'+$ScreenPercentage+'"')){
        throw "Unexpected viewport or screen percentage. See $log"
    }
}
$results|Export-Csv "$dir\Results.csv"
if($results.Count -ne 4 -or @($results|Where-Object {$_.Samples -ne 360 -or $_.MedianMs -le 0 -or $_.GpuMs -lt .8*$_.FrameMs}).Count){
    throw "Incomplete latency data or insufficient GPU load. See $dir"
}
Write-Output "Reflex comparison complete $dir"
