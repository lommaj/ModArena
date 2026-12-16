#requires -Version 7.4
[CmdletBinding()]
param([switch]$Export,[switch]$Alternate,[switch]$Recovery,[string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$dir=(New-Item -ItemType Directory -Path "$root\Saved\PackReview\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$binary="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $binary).Hash
$fixture="$root\Mods\Fixtures\CrestDuel.profile.json"
$recipe=(Get-FileHash -LiteralPath $fixture).Hash
$log="$dir\Game.log"
if($Recovery -and (!$Export -or $Alternate)){throw 'Use -Recovery with a stock -Export'}
if($Alternate -and !$Export){throw 'Use -Alternate with -Export'}
if(!$Export){"Pack check $dir"}
$opts=@("$root\ModArena.uproject",'/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup',
    '-game','-MULTIHOME=127.0.0.1','-NoMessaging','-NoSteam','-nosound','-NoSplash','-unattended','-NoLiveCoding','-nop4',
    '-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    '-LobbyProof','-PackProof',"-UserDir=$dir","-AbsLog=$log",'-nullrhi','-NoShaderCompile','-UseFixedTimeStep','-FPS=60')
if($Recovery){$opts+='-PackRecovery'}
if($Export){$opts+='-PackExport'}
if($Alternate){$opts+='-PackAlternate'}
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
    if(!$proc.WaitForExit(180000)){$proc.Kill($true);throw "Timeout in $log"}
    $text=Get-Content -LiteralPath $log -Raw
    if($Export){
        $mask=if($Alternate){11}else{7}
        $where="$dir\Saved\CommunityMods"
        $path="$where\CrestDuel.profile.json"
        if($proc.ExitCode -or !$text.Contains("PACK export mask=$mask") -or $text -match 'LogTemp: Error:|Fatal error:|Ensure condition failed|PACK failed|MOD rejected' -or
           !(Test-Path -LiteralPath $path -PathType Leaf) -or !(Test-Path -LiteralPath "$path.pin" -PathType Leaf) -or
           (Get-FileHash -LiteralPath $binary).Hash -ne $sha -or (Get-FileHash -LiteralPath $fixture).Hash -ne $recipe){
            throw "Pack export failed in $log"
        }
        if($Recovery -and ($text -notmatch 'PACK recovery pages=[2-9]' -or
           !(Test-Path -LiteralPath "$path.b" -PathType Leaf) -or
           @(Get-ChildItem -LiteralPath $where -Directory -Filter 'Recovery-*').Count -ne 1)){
            throw "Missing explicit review or recovery snapshot in $dir"
        }
        return $where
    }
    $played=[regex]::Matches($text,'PACK run=(\d+) mode=(\w+) mask=(\d+) elapsed=([\d.]+) checks=(\d+)')
    if($proc.ExitCode -or !$text.Contains('PACK passed install=1 runs=5 refill=36 restore=511') -or
       $text -match 'LogTemp: Error:|Fatal error:|Ensure condition failed|PACK failed|MOD rejected|MAPFALLBACK' -or $played.Count -ne 5){
        Select-String -LiteralPath $log -Pattern 'PACK |LogTemp: Error:|Fatal error:|Ensure condition failed|MOD rejected'|ForEach-Object Line|Select-Object -Last 6
        throw "Pack failure in $log"
    }
    $expected='DM','DM','TDM','CTF','DM'
    foreach($i in 0..4){
        $g=$played[$i].Groups
        $mask=if($i -eq 4){511}else{7}
        if([int]$g[1].Value -ne $i -or $g[2].Value -cne $expected[$i] -or [int]$g[3].Value -ne $mask -or
           [int]$g[5].Value -lt 30 -or ($i -eq 0 -and ([double]$g[4].Value -lt 36 -or [int]$g[5].Value -lt 2000))){
            throw "Unexpected live state at run $i"
        }
        $played[$i].Value
    }
}finally{$proc.Dispose()}
if((Get-FileHash -LiteralPath $binary).Hash -ne $sha -or (Get-FileHash -LiteralPath $fixture).Hash -ne $recipe){
    throw 'Inputs changed during tests'
}
"PASS reviewed catalog, restricted inventory and respawn, DM rematch, TDM, CTF and full base restore. Module $sha"
