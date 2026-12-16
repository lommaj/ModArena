#requires -Version 7.4
[CmdletBinding()]
param([switch]$Film,[string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$dir=(New-Item -ItemType Directory -Path "$root\Saved\ProfileReview\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$binary="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $binary).Hash
"Profile review $dir"
"Module SHA-256 $sha"
if($Film){$null=New-Item -ItemType Directory -Path "$root\Saved\ProfileFilm" -Force}
foreach($i in 0,1){
    $log="$dir\Profile-$i.log"
    $opts=@("$root\ModArena.uproject",'/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup',
        '-game','-MULTIHOME=127.0.0.1','-NoMessaging','-NoSteam','-nosound','-NoSplash','-unattended','-NoLiveCoding','-nop4',
        '-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-LobbyProof','-ProfileProof',"-UserDir=$dir","-AbsLog=$log")
    if($Film -and !$i){$opts+=@('-RenderOffscreen','-windowed','-ResX=1440','-ResY=810','-ProfileFilm')}
    else{$opts+=@('-nullrhi','-NoShaderCompile','-UseFixedTimeStep','-FPS=60')}
    if($i){$opts+='-ProfileRestart'}
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.WindowStyle='Hidden'
    $start.RedirectStandardOutput=$true
    foreach($arg in $opts){$start.ArgumentList.Add($arg)}
    $proc=[Diagnostics.Process]::Start($start)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit(180000)){$proc.Kill($true);throw "Profile timeout in $log"}
        $text=Get-Content -LiteralPath $log -Raw
        $views=if($Film -and !$i){8}else{0}
        if($proc.ExitCode -or !$text.Contains("PROFILE passed restart=$i views=$views") -or
           $text -match 'LogTemp: Error:|Fatal error:|Ensure condition failed|ROOK skipped|PROFILE failed'){
            Select-String -LiteralPath $log -Pattern 'LogTemp: Display: PROFILE |LogTemp: Error:|Fatal error:|Ensure condition failed|ROOK skipped'|ForEach-Object Line|Select-Object -Last 6
            throw "Profile failure in $log"
        }
    }finally{$proc.Dispose()}
}
if((Get-FileHash -LiteralPath $binary).Hash -ne $sha){throw 'Editor changed during tests'}
"PASS Player profile menu, rotation, portraits, apply and cancel, fresh restart and fallback. $dir"
