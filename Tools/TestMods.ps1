#requires -Version 7.4
[CmdletBinding()]
param(
    [switch]$Runtime,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(30,600)][int]$TimeoutSeconds=120
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$mods=Join-Path $root 'Mods'
$schema=Join-Path $mods 'manifest.schema.json'
$valid=0
$invalid=0
foreach($file in (Get-ChildItem -LiteralPath $mods -Recurse -File -Filter '*.mod.json')){
    $negative=($file.Directory.Name -eq 'Examples') -and ($file.BaseName -in 'Future.mod','Escape.mod')
    $matchesSchema=Test-Json -LiteralPath $file.FullName -SchemaFile $schema -ErrorAction SilentlyContinue
    if ($negative -eq $matchesSchema) {throw "Unexpected schema result for $($file.Name)"}
    if($negative){++$invalid; continue}
    ++$valid
    if($file.DirectoryName -eq $mods){
        $doc=Get-Content -LiteralPath $file.FullName -Raw | ConvertFrom-Json
        if ($file.Name -cne "$($doc.id).mod.json") {throw "Manifest ID mismatch in $file"}
        if ($doc.kind -ceq 'rules' -and ($doc.entry -cne "$($doc.id).ini" -or !(Test-Path -LiteralPath (Join-Path $mods $doc.entry) -PathType Leaf))) {throw "Invalid rules entry in $file"}
    }
}
if ($invalid -ne 2 -or $valid -lt 16) {throw 'Missing bundled schema cases'}
Write-Output "API 1 schema checks passed ($valid valid descriptors, $invalid expected schema failures)."
& (Join-Path $PSScriptRoot 'TestModsCreator.ps1')
if(!$Runtime){return}

$exe=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$project=Join-Path $root 'ModArena.uproject'
if (!(Test-Path -LiteralPath $exe) -or !(Test-Path -LiteralPath (Join-Path $root 'Binaries\Win64\UnrealEditor-ModArena.dll'))) {throw 'Build the ModArena editor target before the runtime test.'}
$log=Join-Path $root "Saved\Surge-$PID.log"
$start=[Diagnostics.ProcessStartInfo]::new()
$start.FileName=$exe
$start.WorkingDirectory=$root
$start.UseShellExecute=$false
$start.CreateNoWindow=$true
$start.WindowStyle=[Diagnostics.ProcessWindowStyle]::Hidden
$start.Environment['TMP']=$start.Environment['TEMP']=Join-Path $root 'Intermediate'
foreach($argValue in @($project,'/Engine/Maps/Entry?game=/Script/ModArena.SurgeMode?Profile=Surge','-game','-nullrhi','-nosound','-unattended','-nop4','-NoSplash','-NoLiveCoding','-NoShaderCompile','-ModSelfTest','-SurgeTest',"-AbsLog=$log")){
    $start.ArgumentList.Add($argValue)
}
$process=[Diagnostics.Process]::Start($start)
try{
    if(!$process.WaitForExit($TimeoutSeconds*1000)){
        $process.Kill($true)
        throw "Test process timed out. Check $log"
    }
    if($process.ExitCode -ne 0){throw "Unexpected process exit $($process.ExitCode). Check $log"}
} finally { $process.Dispose() }
$lines=Get-Content -LiteralPath $log
foreach($required in @('MOD self-test cases=13 failed=0','MOD active foundry@1.0.0 -> surge@1.0.0','SURGE test complete map=Conduit pawn=SurgeRunner hud=SurgeHUD points=1+3 restart=pass')){
    if(!($lines | Select-String -SimpleMatch $required -Quiet)){throw "Missing '$required'. Check $log"}
}
if($lines | Select-String 'Error: (SURGE|MOD)|MOD rejected|Ensure condition failed|Fatal error' -Quiet){throw "Test failed. Check $log"}
Write-Output "Runtime checks passed. See $log"
