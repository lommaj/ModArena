#requires -Version 7.4
[CmdletBinding()]
param(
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
$out=(New-Item -ItemType Directory -Path "$root\Saved\PracticeMenu\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID" -Force).FullName
$log="$out\Menu.log"
$url='/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse'
$argsList=$project+@($url,'-NoShaderCompile','-NoLiveCoding','-game','-MenuTest','-nullrhi','-nosound','-unattended',
    '-NoSplash','-UseFixedTimeStep','-FPS=60',"-UserDir=$out","-AbsLog=$log")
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
if($text -match 'Fatal error|Ensure condition failed|Error: MENU' -or
   $text -notmatch 'PRACTICE difficulty=Hard' -or $text -notmatch 'MENU lab visited' -or
   $text -notmatch 'MENU complete'){throw "Menu regression. Check $log"}
Write-Output "Passed menu focus, resume, Hard difficulty, map, rules, lab return and Free Run. $log"
