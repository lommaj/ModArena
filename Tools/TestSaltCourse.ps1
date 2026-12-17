#requires -Version 7.4
[CmdletBinding()]
param(
    [ValidateRange(30,1000)][int]$Hz=60,
    [string]$PackageRoot,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9"
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$project=@()
if($PackageRoot){
    $exe=(Resolve-Path -LiteralPath "$PackageRoot\Archive\Windows\ModArena\Binaries\Win64\ModArena.exe").Path
}else{
    $exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
    $project=@("$root\ModArena.uproject")
}
$out=(New-Item -ItemType Directory -Path "$root\Saved\SaltCourse\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID" -Force).FullName
$log="$out\Course.log"
$url='/Engine/Maps/Entry?game=/Script/ModArena.SaltRunMode?Arena=Saltworks?Profile=Foundry'
$argsList=$project+@($url,'-NoShaderCompile','-NoLiveCoding','-game','-CourseTest','-SaltworksCheck','-nullrhi','-nosound','-unattended',
    '-NoSplash','-UseFixedTimeStep',"-FPS=$Hz","-UserDir=$out","-AbsLog=$log")
$start=[Diagnostics.ProcessStartInfo]::new()
$start.FileName=$exe
$start.WorkingDirectory=$root
$start.WindowStyle='Hidden'
$start.UseShellExecute=$false
$start.RedirectStandardOutput=$true
foreach($arg in $argsList){$start.ArgumentList.Add($arg)}
$child=[Diagnostics.Process]::Start($start)
try{
    $child.BeginOutputReadLine()
    if(!$child.WaitForExit(90000)){
        if(!$child.HasExited){$child.Kill()}
        throw "Timeout $out"
    }
    if($child.ExitCode){throw "Exit $($child.ExitCode) in $out"}
}finally{$child.Dispose()}
$text=Get-Content -LiteralPath $log -Raw
if($text -match 'Fatal error|Ensure condition failed|Error: (COURSE|SALT|ARENA)' -or
   $text -notmatch 'SALTWORKS check total=1636 failed=0' -or
   $text -notmatch 'COURSE Saltworks complete arrivals=48'){throw "Check $log"}
$rows=foreach($m in [regex]::Matches($text,'COURSE arrival route=(\d+) slot=(\d+) seconds=([\d.]+) peak=([\d.]+)')){
    $id=[int]$m.Groups[1].Value
    $slot=[int]$m.Groups[2].Value
    $duration=[double]$m.Groups[3].Value
    $peak=[double]$m.Groups[4].Value
    if($id -gt 5 -or $slot -gt 7 -or $duration -le 0 -or $duration -gt 24 -or
        ($id -eq 0 -and $peak -lt 440)){throw "Invalid arrival in $log"}
    [pscustomobject]@{Id=$id;Route=@('High walk','Cooling hall','North rim','South rim','East A','East B')[$id]
        Slot=$slot;Seconds=$duration;Peak=$peak;Hz=$Hz}
}
if($rows.Count -ne 48 -or ($rows|Group-Object Id,Slot).Count -ne 48){throw "Incomplete slot coverage in $log"}
$rows|Export-Csv "$out\Arrivals.csv"
Write-Output "Saltworks results at $Hz Hz in $out"
$rows|Group-Object Route |ForEach-Object {
    $times=$_.Group.Seconds|Measure-Object -Minimum -Maximum
    [pscustomobject]@{Route=$_.Name;Fastest=$times.Minimum;Slowest=$times.Maximum}
}|Format-Table -AutoSize
