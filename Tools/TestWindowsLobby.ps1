#requires -Version 7.4
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [switch]$FromZip,
    [ValidateRange(30,600)][int]$TimeoutSeconds=120,
    [switch]$LegacyPulse
)
$ErrorActionPreference='Stop'
$job=(Resolve-Path -LiteralPath $PackageRoot).Path
$out=(New-Item -ItemType Directory -Path "$job\LobbyProof-$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
Write-Output "Packaged lobby evidence in $out"
$manifest=Get-Content -LiteralPath "$job\archive-sha256.txt"
$base="$job\Archive"
if($FromZip){
    & "$PSScriptRoot\NewPortableClient.ps1" -PackageRoot $job -VerifyOnly
    # Exercise the path a second PC would use, including spaces and the Windows bootstrap.
    $base="$out\Portable install"
    Expand-Archive -LiteralPath "$job\ModArena-Windows.zip" -DestinationPath $base
    $expanded=Get-ChildItem -LiteralPath $base -Recurse -File -Force | ForEach-Object {
        "$((Get-FileHash -LiteralPath $_.FullName).Hash) Archive\$([IO.Path]::GetRelativePath($base,$_.FullName))"
    }
    if(Compare-Object $manifest $expanded -CaseSensitive){throw 'Extracted files differ from the package'}
    Write-Output "Extracted and checked $($expanded.Count) files in $base"
}
$windows="$base\Windows"
$game="$windows\ModArena"
$exe="$game\Binaries\Win64\ModArena.exe"
$store="$game\Content\Paks\ModArena-Windows"
$runtime=@("$windows\ModArena.exe",$exe,"$windows\Play ModArena.cmd","$windows\Play Private.cmd",
    "$store.utoc","$store.ucas","$store.pak")
foreach($file in $runtime){
    $hash=(Get-FileHash -LiteralPath $file).Hash
    if("$hash Archive\$([IO.Path]::GetRelativePath($base,$file))" -notin $manifest){throw "Archive mismatch at $file"}
}
if($FromZip){$exe="$windows\ModArena.exe"}
foreach($file in 'Foundry.ini','Foundry.mod.json','Orbit.ini','Orbit.mod.json','Surge.ini','Surge.mod.json','Fortress\Sunlock.map.json','Fortress\Cableworks.map.json'){
    if((Get-FileHash "$game\Mods\$file").Hash -ne (Get-FileHash "$job\Project\Mods\$file").Hash){
        throw "Bundled data mismatch at $file"
    }
}
# The installed editor packages with Zen and IoStore. Match every expected
# asset to the cook list, serialized registry and archived IoStore directory.
$cook="$job\Project\Saved\Cooked\Windows\ModArena"
$referenced=Get-Content -LiteralPath "$cook\Metadata\ReferencedSet.txt"
$registry=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes("$cook\AssetRegistry.bin"))
$directory=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes("$store.utoc"))
foreach($dir in 'Rigs\Rook','Pickups\Aegis'){
    $files=@(Get-ChildItem -LiteralPath "$job\Project\Content\$dir" -File -Filter '*.uasset')
    if(!$files){throw "Missing content $dir"}
    if($dir -eq 'Pickups\Aegis' -and (Test-Path -LiteralPath "$job\Project\Source\ModArena\ArenaCatalog.h")){
        # A missing source asset would otherwise also be absent from the expected cook list.
        foreach($model in 'Pulse','Tide','Nova','Flux','Comet','Vortex','Arc','Prism','Eclipse','Aegis'){
            if("SM_$model" -cnotin $files.BaseName){throw "Missing Roster mesh SM_$model"}
        }
    }
    foreach($asset in $files){
        $cooked="/Game/$($dir.Replace('\','/'))/$($asset.BaseName)"
        if($cooked -notin $referenced -or !$registry.Contains($cooked,[StringComparison]::OrdinalIgnoreCase)){throw "Missing cooked $cooked"}
        if(!$directory.Contains($asset.Name,[StringComparison]::OrdinalIgnoreCase)){throw "Missing archived $cooked"}
    }
    Write-Output "Cooked $dir $($files.Count) assets"
}
function Invoke-ClientSmoke([string]$Tag,[string[]]$Options){
    $folder=(New-Item -ItemType Directory -Path "$out\$Tag").FullName
    $log="$folder\Game.log"
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$windows
    $start.CreateNoWindow=$true
    $start.WindowStyle='Hidden'
    $start.UseShellExecute=$false
    $start.RedirectStandardOutput=$true
    foreach($option in ($Options+@('-nullrhi','-nosound','-unattended','-nop4','-NoSplash','-NoSteam','-UseFixedTimeStep','-FPS=60',"-UserDir=$folder","-AbsLog=$log"))){
        $start.ArgumentList.Add($option)
    }
    $proc=[Diagnostics.Process]::Start($start)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit($TimeoutSeconds*1000)){
            $proc.Kill($true)
            throw "Timed out. See $log"
        }
        if($proc.ExitCode){throw "Unexpected exit $($proc.ExitCode) in $log"}
    }finally{$proc.Dispose()}
    $text=Get-Content -LiteralPath $log -Raw
    if($text -match 'Fatal error|Ensure condition failed|LogTemp: Error:|MOD rejected|ROOK skipped|AEGIS mesh unavailable|COLLECTOR procedural fallback'){
        throw "Game error or asset fallback. See $log"
    }
    if(!$text.Contains('SESSION joined slot=0 players=1')){throw "Player not in session. See $log"}
    if($Tag -ne 'Deathmatch'){
        if(!$text.Contains('FRONT stage=Setup mode=DM arena=PumpHouse') -or $text.Contains('FRONT live') -or $text.Contains('ROOK dressed')){
            throw "Wrong initial lobby state in $log"
        }
    }else{
        # The Aegis roster still ships SM_Pulse. Bind the equipped model to its own exact log marker.
        $pulse=if($LegacyPulse){'SM_Pulse'}else{'SM_Pulse158'}
        foreach($marker in 'FRONT stage=Match mode=DM arena=PumpHouse goal=1','FRONT live DM players=1 opponents=4','ROOK dressed SK_Rook','AEGIS ready map=PumpHouse',"COLLECTOR equipped $pulse slots="){
            if(!$text.Contains($marker)){throw "Missing $marker in $log"}
        }
        $stats=@(Get-ChildItem -LiteralPath $folder -File -Recurse -Filter '*.jsonl')
        if($stats.Count -ne 1){throw 'Expected one packaged match stats stream'}
        $events=@(Get-Content -LiteralPath $stats[0].FullName|ForEach-Object {ConvertFrom-Json -InputObject $_})
        $wins=@($events|Where-Object event -eq 'round.win')
        if(!$text.Contains("STATS finished events=$($events.Count) dropped=0") -or $events[-1].event -ne 'round.close' -or
           'score.deaths' -notin $events.event -or 'score.frags' -notin $events.event -or
           $wins.Count -ne 1 -or $wins[0].value -ne 1 -or $wins[0].actor -lt 10001){
            throw "Incomplete DM result in $log"
        }
        Write-Output "DM winner $($wins[0].actor) at $($wins[0].ms) ms, $($events.Count) events"
    }
    Write-Output "PASS $Tag"
}
foreach($launcher in 'Play ModArena','Play Private'){
    $line=Get-Content "$windows\$launcher.cmd" -Raw
    if($line -notmatch 'start "" "%~dp0ModArena\.exe" "([^"]+)" ([^\r\n]+)'){throw "Bad portable launcher $launcher"}
    $options=@($Matches[1])+@($Matches[2].Split(' ',[StringSplitOptions]::RemoveEmptyEntries))
    if(!$options[0].EndsWith('?Front=Setup')){throw "Wrong target for $launcher"}
    if($launcher -eq 'Play ModArena'){
        if('-LocalSession' -notin $options -or '-MULTIHOME=127.0.0.1' -notin $options -or '-PrivateClient' -in $options){throw 'Invalid local flags'}
    }elseif('-PrivateClient' -notin $options -or '-LocalSession' -in $options -or ($options -match '^-MULTIHOME=')){throw 'Invalid private client flags'}
    Invoke-ClientSmoke $launcher ($options+@('-SECONDS=2'))
}
Invoke-ClientSmoke Deathmatch @('/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?Front=Match?Target=1?Profile=Foundry','-ArenaStats','-MULTIHOME=127.0.0.1','-SECONDS=35')
