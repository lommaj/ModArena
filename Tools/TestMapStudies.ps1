#requires -Version 7.4
[CmdletBinding()]
param(
    [ValidateSet('Sunlock','Cableworks','Saltworks')][string[]]$Map=@('Sunlock','Cableworks','Saltworks'),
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
$out=(New-Item -ItemType Directory -Path "$root\Saved\MapStudies\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID" -Force).FullName
Write-Output "Study folder $out"
foreach($layout in $Map){
    $log="$out\$layout.log"
    $type=if($layout -eq 'Saltworks'){'SaltRunMode'}else{'ArenaMode'}
    $url="/Engine/Maps/Entry?game=/Script/ModArena.$($type)?Arena=$layout"
    $argsList=$project+@($url,'-RenderOffscreen','-windowed','-ResX=960','-ResY=540','-NoLiveCoding','-game','-Survey','-nosound','-unattended',
        '-NoSplash','-UseFixedTimeStep','-FPS=60',"-UserDir=$out\$layout","-AbsLog=$log")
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
    # Salt Run always sets practice to zero to enforce the round rules.
    $practice=[int]($layout -ne 'Saltworks')
    if($text -match 'Fatal error|Ensure condition failed|Error: (ARENA|SURVEY|SALT|FORT)|MAPFALLBACK' -or
       $text -notmatch "LOCATION $layout practice=$practice" -or $text -notmatch 'SURVEY 2 at'){throw "Check $log"}
    foreach($index in 0..2){
        $file="$out\$layout\Saved\$($layout)View$index.png"
        $header=Get-Content -LiteralPath $file -AsByteStream -TotalCount 24
        if(($header[16..23] -join ',') -ne '0,0,3,192,0,0,2,28'){throw "Bad dimensions in $file"}
    }
    Select-String 'SURVEY [0-2] at' $log|ForEach-Object Line
}
