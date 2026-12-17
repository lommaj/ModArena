#requires -Version 7.4
[CmdletBinding()]
param([switch]$Export,[switch]$Alternate,[switch]$Recovery,[string]$EngineRoot="$HOME\Epic Games\UE_5.9",
      [switch]$ArtPack,[switch]$Render,[switch]$ResourcePack)
if($ResourcePack){$ArtPack=[switch]$true}
$ErrorActionPreference='Stop'
if($Recovery -and (!$Export -or $Alternate -or $ArtPack)){throw 'Use -Recovery with a stock CrestDuel -Export'}
if($Alternate -and !$Export){throw 'Use -Alternate with -Export'}
if($Render -and (!$ArtPack -or $Export)){throw 'Use -Render with -ArtPack without -Export'}
$root=Split-Path $PSScriptRoot -Parent
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$dir=(New-Item -ItemType Directory -Path "$root\Saved\PackReview\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$binary="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $binary).Hash
$id=if($ResourcePack){'TempoDuel'}elseif($ArtPack){'GlyphDuel'}else{'CrestDuel'}
$fixture="$root\Mods\Fixtures\$id.profile.json"
$recipe=(Get-FileHash -LiteralPath $fixture).Hash
$log="$dir\Game.log"
$where="$dir\Saved\CommunityMods"
$path="$where\$id.profile.json"
if(!$Export){"Pack check $dir"}

function Invoke-PackRun([string]$LogPath,[switch]$Restart){
    $opts=@("$root\ModArena.uproject",'/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup',
        '-game','-MULTIHOME=127.0.0.1','-NoMessaging','-NoSteam','-nosound','-NoSplash','-unattended','-NoLiveCoding','-nop4',
        '-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-LobbyProof','-PackProof',"-UserDir=$dir","-AbsLog=$LogPath",'-UseFixedTimeStep','-FPS=60')
    if($Recovery){$opts+='-PackRecovery'}
    if($Export){$opts+='-PackExport'}
    if($Alternate){$opts+='-PackAlternate'}
    if($ArtPack){$opts+='-PackArt','-ActionAudioProof'}
    if($ResourcePack){$opts+='-PackResources'}
    if($Restart){$opts+='-PackRestart'}
    if($Restart -and $Render){
        $opts+='-PackIcons','-RenderOffscreen','-windowed','-ForceRes','-ResX=1440','-ResY=810'
    }else{$opts+='-nullrhi','-NoShaderCompile'}
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$root
    $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.WindowStyle='Hidden'
    $start.RedirectStandardOutput=$true
    foreach($arg in $opts){$start.ArgumentList.Add($arg)}
    $proc=[Diagnostics.Process]::Start($start)
    try{
        $proc.BeginOutputReadLine()
        if(!$proc.WaitForExit(180000)){$proc.Kill($true);throw "Timeout in $LogPath"}
        $content=Get-Content -LiteralPath $LogPath -Raw
        if($proc.ExitCode -or !$content -or $content -match 'LogTemp: Error:|Fatal error:|Ensure condition failed|PACK failed|MOD rejected|MAPFALLBACK'){
            $tail=Select-String -LiteralPath $LogPath -Pattern 'PACK |LogTemp: Error:|Fatal error:|Ensure condition failed|MOD rejected'|ForEach-Object Line|Select-Object -Last 6
            throw "Pack failure in $LogPath. $($tail -join ' ')"
        }
        if((Get-FileHash -LiteralPath $binary).Hash -ne $sha -or (Get-FileHash -LiteralPath $fixture).Hash -ne $recipe){
            throw 'Inputs changed during tests'
        }
        return $content
    }finally{$proc.Dispose()}
}

function Confirm-PackActions([string]$Text,[switch]$Restart){
    $uses=[regex]::Matches($Text,'PACK use run=(\d+) mode=(\w+) slot=(\d) name=(\w+) remaining=(-?\d+) actor=(\d+)')
    $sounds=[regex]::Matches($Text,'ACTION_SOUND source=(\d+) local=1 action=(\w+) alt=(\d) samples=(\d+)')
    $modes='DM','TDM','CTF'
    $names='Beacon','Swell','Flare'
    $actions='pulse','fan','burst'
    $remaining=if($ResourcePack){-1,3,15}else{-1,11,51}
    $count=if($Restart){3}else{9}
    if($uses.Count -ne $count -or $sounds.Count -ne $count){throw "Expected $count actions, got $($uses.Count) uses and $($sounds.Count) local sounds"}
    for($i=0;$i -lt $count;$i++){
        $u=$uses[$i].Groups
        $s=$sounds[$i].Groups
        $slot=$i%3
        $match=[math]::Floor($i/3)
        $run=if($Restart){0}else{1+$match}
        if([int]$u[1].Value -ne $run -or $u[2].Value -cne $modes[$match] -or [int]$u[3].Value -ne $slot -or
           $u[4].Value -cne $names[$slot] -or [int]$u[5].Value -ne $remaining[$slot] -or $u[6].Value -ne $s[1].Value -or
           $s[2].Value -cne $actions[$slot] -or $s[3].Value -ne '0' -or [int]$s[4].Value -le 0 -or
           $sounds[$i].Index -gt $uses[$i].Index -or ($i -gt 0 -and $sounds[$i].Index -lt $uses[$i-1].Index)){
            throw "Unexpected local action $($uses[$i].Value) with $($sounds[$i].Value)"
        }
    }
}

function Confirm-PackIcons($Rows){
    Add-Type -AssemblyName System.Drawing
    # Independent 1440x810 reference. Each MSB-first cell covers 3x3 pixels.
    # Test its center in both palettes, including ALL unlit cells.
    foreach($row in $Rows){
        $bits=[Convert]::ToUInt64($row.icon,16)
        foreach($high in 0,1){
            $file="$dir\Saved\$($row.name)-$high.png"
            $image=[Drawing.Bitmap]::new($file)
            try{
                if($image.Width -ne 1440 -or $image.Height -ne 810){throw "Wrong screenshot resolution in $file"}
                $lit=if($high){[Drawing.Color]::Yellow}else{[Drawing.ColorTranslator]::FromHtml('#'+$row.rgb)}
                for($y=0;$y -lt 8;$y++){
                    for($x=0;$x -lt 8;$x++){
                        $on=($bits -shr (63-8*$y-$x)) -band 1
                        $want=if($on){$lit}else{[Drawing.Color]::Black}
                        $got=$image.GetPixel((1440-278+($x-4)*3+1),(810-44+($y-4)*3+1))
                        foreach($channel in 'R','G','B'){
                            if([math]::Abs([int]$got.$channel-[int]$want.$channel) -gt 16){
                                throw "HUD mismatch at ($x,$y) in $file. Expected $want, received $got"
                            }
                        }
                    }
                }
            }finally{$image.Dispose()}
        }
    }
}

$text=Invoke-PackRun $log
if($ArtPack){
    $source=if($Export){'download'}else{'paste'}
    if(!$text.Contains("PACK pending id=$id source=$source art=1") -or $text -notmatch "PACK reviewed id=$id pages=[2-9]\b"){
        throw "Missing paged artwork review in $log"
    }
    $expected=Get-Content -LiteralPath $fixture -Raw|ConvertFrom-Json
    if($ResourcePack -and $Alternate){$expected.catalog.resources[1].charges=5}
    elseif($Alternate){$expected.catalog.art[0].icon='183C7E1818183C01'}
    $installed=Get-Content -LiteralPath $path -Raw|ConvertFrom-Json
    if($ResourcePack -and ($installed.catalog.resources|ConvertTo-Json -Compress) -cne ($expected.catalog.resources|ConvertTo-Json -Compress)){
        throw "Changed resource values in $path"
    }
    if($installed.api -ne $expected.api -or $installed.id -cne $id -or $installed.catalog.art.Count -ne 3 -or
       ($installed.catalog.actions -join ',') -cne 'pulse,fan,burst' -or !(Test-Path -LiteralPath "$path.pin" -PathType Leaf)){
        throw "Missing installed $id recipe or pin at $path"
    }
    foreach($i in 0..2){
        foreach($field in 'name','icon','rgb'){
            if($installed.catalog.art[$i].$field -cne $expected.catalog.art[$i].$field){throw "Incorrect $field in installed slot $i"}
        }
    }
}
if($Export){
    $mask=if($Alternate -and !$ArtPack){11}else{7}
    if(!$text.Contains("PACK export mask=$mask art=$([int]$ArtPack.IsPresent)") -or
       !(Test-Path -LiteralPath $path -PathType Leaf) -or !(Test-Path -LiteralPath "$path.pin" -PathType Leaf)){
        throw "Pack export failed in $log"
    }
    if($Recovery -and ($text -notmatch 'PACK recovery pages=[2-9]' -or
       !(Test-Path -LiteralPath "$path.b" -PathType Leaf) -or
       @(Get-ChildItem -LiteralPath $where -Directory -Filter 'Recovery-*').Count -ne 1)){
        throw "Missing explicit review or recovery snapshot in $dir"
    }
    return $where
}
$played=[regex]::Matches($text,'PACK run=(\d+) mode=(\w+) mask=(\d+) elapsed=([\d.]+) checks=(\d+) art=(\d)')
if(!$text.Contains('PACK passed install=1 runs=5 refill=36 restore=511') -or $played.Count -ne 5){
    throw "Missing play or restore in $log"
}
$modes='DM','DM','TDM','CTF','DM'
foreach($i in 0..4){
    $g=$played[$i].Groups
    $mask=if($i -eq 4){511}else{7}
    if([int]$g[1].Value -ne $i -or $g[2].Value -cne $modes[$i] -or [int]$g[3].Value -ne $mask -or
       [int]$g[6].Value -ne [int]($ArtPack -and $i -lt 4) -or
       [int]$g[5].Value -lt 30 -or ($i -eq 0 -and ([double]$g[4].Value -lt 36 -or [int]$g[5].Value -lt 2000))){
        throw "Unexpected live state at run $i"
    }
    $played[$i].Value
}
if($ArtPack){
    if($ResourcePack){
        foreach($slot in 1,2){
            $delay=$expected.catalog.resources[$slot].seconds
            $observations=[regex]::Matches($text,"PACK respawn slot=$slot elapsed=([\d.]+)")
            if(!$observations.Count){throw "Missing pickup respawn for $slot"}
            foreach($event in $observations){
                if([math]::Abs([double]$event.Groups[1].Value-$delay) -gt .055){throw "Wrong respawn delay for $slot"}
            }
            "PASS slot $slot replenished after $delay seconds"
        }
    }
    Confirm-PackActions $text
    $before=(Get-FileHash -LiteralPath $path,"$path.pin").Hash -join '/'
    $cold=Invoke-PackRun "$dir\Restart.log" -Restart
    $icons=if($Render){6}else{0}
    if(!$cold.Contains("PACK restart passed id=$id art=1 actions=3 icons=$icons") -or $cold.Contains('PACK pending') -or
       ((Get-FileHash -LiteralPath $path,"$path.pin").Hash -join '/') -ne $before){
        throw "Cold restart failed in $dir\Restart.log"
    }
    Confirm-PackActions $cold -Restart
    if($Render){
        Confirm-PackIcons $expected.catalog.art
        'PASS 384 rendered HUD bitmap cells across standard and high contrast'
    }
    "PASS $id reviewed artwork, all three local actions and audio events across DM, TDM, CTF and cold restart"
}
"PASS reviewed catalog, restricted inventory and respawn, DM rematch, TDM, CTF and full base restore. Module $sha"
