param(
    [string]$EngineRoot = "$HOME\Epic Games\UE_5.9",
    [switch]$Test,
    [ValidateRange(1,10000)][int[]]$LabRates
)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$project = Join-Path $PSScriptRoot 'ModArena.uproject'
& "$PSScriptRoot\Tools\LargeArt.ps1"
$models = Join-Path $PSScriptRoot 'Content\Characters'
if (!(Test-Path $models)) {
    Copy-Item "$EngineRoot\Templates\TemplateResources\High\Characters\Content" $models -Recurse
}
New-Item -ItemType Directory -Force Intermediate,Saved | Out-Null
$env:TMP = "$PSScriptRoot\Intermediate"
$env:TEMP = $env:TMP
& "$EngineRoot\Engine\Build\BatchFiles\Build.bat" ModArenaEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE "-UbaRootDir=$PSScriptRoot\Intermediate\UBA"
if ($LASTEXITCODE) { throw "Build failed ($LASTEXITCODE)" }
if ($Test -or $LabRates) {
  # Zero denotes the usual variable-delta regression. Extra rates apply to tests only.
  $runs=@()
  if($Test){$runs+=0}
  if($LabRates){$runs+=$LabRates}
  foreach($rate in $runs){
    $timing=@()
    $log = "$PSScriptRoot\Saved\Coverage.log"
    if($rate){
        $timing=@('-UseFixedTimeStep',"-FPS=$rate")
        $log="$PSScriptRoot\Saved\LabRate$rate.log"
    }
    $start=Get-Date
    & "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $project -game -nullrhi -nosound -unattended -nop4 -NoSplash -NoLiveCoding -LabTest -NoShaderCompile @timing "-AbsLog=$log"
    if ($LASTEXITCODE -or (Get-Item $log).LastWriteTime -lt $start -or !(Select-String 'LAB test complete' $log -Quiet) -or (Select-String 'Error: LAB|Fatal error|Ensure condition failed' $log -Quiet)) { throw "Check $log" }
    if($rate){Write-Output "Lab passed at $rate Hz"}
    else{Select-String 'LogTemp: Display: LAB' $log | ForEach-Object Line}
  }
}
