#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateSet('Unit','PumpHouse','Foundry','Spillway','Sunlock','Cableworks')][string[]]$Case=@('Unit','PumpHouse','Foundry','Spillway','Sunlock','Cableworks')
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$bin="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
if((Get-Item $bin).LastWriteTime -lt (Get-Item "$root\Source\ModArena\ArenaGear.cpp").LastWriteTime -or !(Select-String -Path "$root\Source\ModArena\ArenaSession.cpp" -Quiet -Pattern 'UArenaGear::Absorb')){throw 'Awaiting matching build'}
$out=(New-Item -ItemType Directory -Path "$root\Saved\ShieldForge\Tests\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID" -Force).FullName
Write-Output $out
foreach($Tag in $Case){
    $log="$out\$Tag.log"
    $s=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
    $s.UseShellExecute=$false
    $s.WindowStyle='Hidden'
    $s.CreateNoWindow=$true
    $s.RedirectStandardOutput=$true
    $s.WorkingDirectory=$root
    $params=if($Tag -eq 'Unit'){@('/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup','-ExecCmds=Automation RunTests ModArena.Gear.Armor','-TestExit=Automation Test Queue Empty')}else{@("/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=$($Tag)?Practice=1?Front=Match",'-ArmorProof','-UseFixedTimeStep','-FPS=60')}
    foreach($argument in (@("$root\ModArena.uproject")+$params+@('-game','-nullrhi','-NoShaderCompile','-nosound','-unattended','-NoSplash','-NoLiveCoding','-nop4','-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',"-UserDir=$out\$Tag","-AbsLog=$log"))){
        $s.ArgumentList.Add($argument)
    }
    $p=[Diagnostics.Process]::Start($s)
    try{
        $p.BeginOutputReadLine()
        if(!$p.WaitForExit(90000)){ $p.Kill($true);throw "Timeout $Tag" }
        if($p.ExitCode){throw "Failed $Tag exit $($p.ExitCode)"}
    }finally{$p.Dispose()}
    $t=Get-Content -Raw -LiteralPath $log
    if($t -match 'LogTemp: Error:|Fatal error:|Ensure condition failed|Result=\{Fail'){Select-String -Path $log -Pattern 'AEGIS|Error:|Fatal error:|Ensure condition failed|Result=\{Fail'|Select-Object -Last 6|ForEach-Object Line;throw "Error in $log"}
    if($t -notmatch "AEGIS passed map=$Tag" -and $t -notmatch 'Result=\{Success\}.*Gear.Armor'){throw "Missing check in $Tag"}
    Write-Output "Passed $Tag"
}
