#requires -Version 7.4
# Run sequentially so the three offscreen clients are released between rooms.
[CmdletBinding()]
param(
    [ValidateSet('DM','FREEZE','INSTAFREEZE')][ValidateNotNullOrEmpty()][string[]]$Modes=@('DM','FREEZE'),
    [switch]$Render,
    [switch]$Delayed,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(80,360)][int]$TimeoutSeconds=240,
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+\z')][string]$ReviewRun,
    [switch]$LegacyPulse
)
$ErrorActionPreference='Stop'
if($LegacyPulse -and !$ReviewRun){throw 'Use -LegacyPulse only with -ReviewRun for pre-migration evidence.'}
Set-StrictMode -Version Latest
$root=Split-Path -Parent $PSScriptRoot
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$catalog='Amber','Jade','Orchid','Ash'
$playlists=@($Modes|ForEach-Object {$_.ToUpperInvariant()}|Select-Object -Unique)
if($ReviewRun){
    $folder=(Resolve-Path -LiteralPath "$root\Saved\GearAppearances\$ReviewRun").Path
    $index=Get-Content -LiteralPath "$folder\matrix.json" -Raw|ConvertFrom-Json
    if($index.passed -ne $true -or $index.render -ne [bool]$Render -or $index.delayed -ne [bool]$Delayed -or
       ($index.modes -join ',') -cne ($playlists -join ',') -or $index.runs.Count -ne 4*$playlists.Count){
        throw 'Expected a complete run with the same mode selection, rendering and delay switches'
    }
    $sha=$index.module
}else{
    $folder=(New-Item -ItemType Directory -Path "$root\Saved\GearAppearances\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    $sha=(Get-FileHash -LiteralPath $module).Hash
}
if($sha -cnotmatch '^[A-F0-9]{64}$'){throw 'Missing editor fingerprint'}
Write-Host "Gear appearance evidence $folder"
$runs=@()
$seen=@{}
foreach($mode in $playlists){
    $dm=$mode -eq 'DM'
    $scriptName=if($dm){'TestGearFollow.ps1'}else{'TestFreezeGear.ps1'}
    $base=if($dm){'GearFollow'}else{'FreezeGear'}
    for($i=0;$i -lt 4;$i++){
        # DM rotates every outfit through the first viewer, live switcher and
        # departing focus. Freeze uses the same outfit on both sides so whichever
        # player becomes the blue mover on travel, that outfit is exercised.
        $looks=if($dm){$catalog[$i],$catalog[($i+1)%4],$catalog[($i+2)%4]}
               else{$catalog[$i],$catalog[$i],$catalog[$i]}
        $params=@{Appearances=$looks;Render=$Render;Delayed=$Delayed;TimeoutSeconds=$TimeoutSeconds;EngineRoot=$EngineRoot}
        if(!$dm){$params.Modes=@($mode);$params.Motion=$true}
        if($ReviewRun){
            $record=$index.runs[$runs.Count]
            if($record.mode -cne $mode -or ($record.looks -join ',') -cne ($looks -join ',') -or
               $record.id -cnotmatch '^[0-9]{8}-[0-9]{6}-[0-9]+\z'){
                throw 'Invalid or missing appearance rotation'
            }
            $params.ReviewRun=$record.id
            if($dm){$params.LegacyPulse=$LegacyPulse}
        }elseif((Get-FileHash -LiteralPath $module).Hash -cne $sha){
            throw 'Editor changed between rooms'
        }
        Write-Host "$mode $($i+1)/4   $($looks -join ' / ')"
        $lines=@(& "$PSScriptRoot\$scriptName" @params)
        foreach($line in $lines){Write-Host $line}
        $entry=@($lines|Where-Object {$_ -match '^(Gear follow|Freeze equipment) evidence '})
        if($entry.Count -ne 1 -or $entry[0] -cnotmatch "\\Saved\\$base\\([0-9]{8}-[0-9]{6}-[0-9]+)\z"){
            throw 'Missing evidence path from the child test'
        }
        $id=$Matches[1]
        $digest=(Get-Content -LiteralPath "$root\Saved\$base\$id\module.sha256" -Raw).Trim()
        if($seen.ContainsKey($id) -or $digest -cne $sha -or ($ReviewRun -and $id -cne $record.id)){
            throw 'Repeated, mismatched or stale evidence'
        }
        $seen[$id]=$true
        $runs+=[ordered]@{mode=$mode;looks=$looks;id=$id}
        if(!$ReviewRun){
            [ordered]@{passed=($runs.Count -eq 4*$playlists.Count);module=$sha;render=[bool]$Render;delayed=[bool]$Delayed
                modes=$playlists;runs=$runs}|ConvertTo-Json -Depth 6|Set-Content -LiteralPath "$folder\matrix.json"
        }
    }
}
"Passed $($runs.Count) three-player tests using all four appearances in $($playlists -join ', ')."
