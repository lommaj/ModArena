#requires -Version 7.4
# Standalone practice. The editor proof checks actual key input, equipment and
# charge accounting. Also require one matching server event per accepted use.
[CmdletBinding()]
param(
    [Alias('Arena','Case')][ValidateSet('PumpHouse','Foundry','Spillway','Sunlock','Cableworks')]
    [string[]]$Arenas=@('PumpHouse','Foundry','Spillway','Sunlock','Cableworks'),
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateSet('Base','Circuit','CircuitAlt')][string]$Pack='Base',
    [ValidateRange(30,600)][int]$WallSeconds=120,
    [switch]$RenderedLaunch,
    [ValidateSet(30,60,144,480)][int]$SimulationHz=60
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $module).Hash
$out=(New-Item -ItemType Directory -Path "$root\Saved\Loadout\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
Write-Output "Loadout proof $out"
Write-Output "Module SHA-256 $sha"
$circuit=$Pack -ne 'Base'
$alternate=$Pack -eq 'CircuitAlt'
if($circuit -and !$PSBoundParameters.ContainsKey('Arenas')){$Arenas='PumpHouse','Spillway','Foundry'}
$type=if($circuit){'CircuitMode'}else{'ArenaMode'}
$results=@()
foreach($requested in ($Arenas|Sort-Object -Unique)){
    $map=@('PumpHouse','Foundry','Spillway','Sunlock','Cableworks') -eq $requested | Select-Object -First 1
    $dir=(New-Item -ItemType Directory -Path "$out\$map").FullName
    $log="$dir\Game.log"
    $url="/Engine/Maps/Entry?game=/Script/ModArena.$($type)?Arena=$($map)?Mode=DM?Practice=1?Front=Match"
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    foreach($arg in @("$root\ModArena.uproject",$url,'-game','-nullrhi','-NoShaderCompile','-NoLiveCoding',
        '-NoSplash','-nosound','-unattended','-nop4','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-MULTIHOME=127.0.0.1','-NoMessaging','-ActionAudioProof','-UseFixedTimeStep',"-FPS=$SimulationHz",'-LobbyProof','-LoadoutProof','-ArenaStats',
        "-UserDir=$dir","-AbsLog=$log")){
        $start.ArgumentList.Add($arg)
    }
    if($RenderedLaunch){
        [void]$start.ArgumentList.Remove('-nullrhi')
        [void]$start.ArgumentList.Remove('-NoShaderCompile')
        foreach($flag in '-LaunchProof','-RenderOffscreen','-windowed','-ResX=1280','-ResY=720','-FixedSeed'){
            $start.ArgumentList.Add($flag)
        }
    }
    if($circuit){$start.ArgumentList.Add('-CircuitProof')}
    if($alternate){$start.ArgumentList.Add('-CircuitAlt')}
    $row=[ordered]@{pack=$Pack;map=$map;simulationHz=$SimulationHz;result='fail';uses=0;problem='';sha256=$sha}
    try{
        if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed during tests'}
        $proc=[Diagnostics.Process]::Start($start)
        try{
            $proc.BeginOutputReadLine()
            if(!$proc.WaitForExit($WallSeconds*1000)){ $proc.Kill($true); throw 'Timeout' }
            if($proc.ExitCode){throw "Exit $($proc.ExitCode)"}
        }finally{$proc.Dispose()}
        $text=Get-Content -LiteralPath $log -Raw
        if(!$text.Contains("-FPS=$SimulationHz ")){throw 'Missing simulation rate argument'}
        $issues=[regex]::Matches($text,'LOADOUT (?:blocked|failed) [^\r\n]+')
        if($issues.Count){throw ($issues.Value -join ' / ')}
        if($text -match 'LogTemp: Error:|Fatal error|Ensure condition failed|COLLECTOR procedural fallback'){
            throw 'Runtime or view model error'
        }
        $items=[regex]::Matches($text,'LOADOUT collected key=(\d) charges=(-?\d+)')
        $verified=[regex]::Matches($text,'LOADOUT verified key=(\d) mesh=(\w+) uses=(\d+) remaining=(-?\d+)')
        if(!$text.Contains("LOADOUT passed map=$map ") -or !$text.Contains("LOCATION $map practice=1") -or
           $items.Count -ne 8 -or $verified.Count -ne 9){throw 'Missing in-game loadout proof'}
        $files=@(Get-ChildItem -LiteralPath $dir -Recurse -File -Filter '*.jsonl')
        if($files.Count -ne 1){throw "Expected one stats stream, got $($files.Count)"}
        $events=@(Get-Content -LiteralPath $files[0].FullName|ConvertFrom-Json)
        if(!$text.Contains("STATS finished events=$($events.Count) dropped=0") -or
           $events[0].event -ne 'round.open' -or $events[-1].event -ne 'round.close'){throw 'Incomplete stats stream'}
        $roster=@($events|Where-Object event -eq 'participant.join')
        if($roster.Count -ne 1 -or $roster[0].actor -lt 0){throw 'Expected one active player'}
        for($i=0;$i -lt $events.Count;++$i){
            $e=$events[$i]
            if($e.seq -ne $i+1 -or $e.session -ne $files[0].BaseName -or $e.map -ne $map){throw "Unexpected event at $i"}
        }
        $pickups=@($events|Where-Object event -eq 'pickup.gear')
        if($pickups.Count -ne 8){throw "Expected eight pickups, got $($pickups.Count)"}
        for($i=0;$i -lt 8;++$i){
            if($pickups[$i].actor -ne $roster[0].actor -or $pickups[$i].value -ne ($i+1)){
                throw "Wrong pickup.gear event at $i"
            }
        }
        $uses=@($events|Where-Object event -eq 'gear.use')
        if(!$uses.Count -or $uses[0].seq -le $pickups[-1].seq){throw 'Expected all pickups before first use'}
        $sounds=[regex]::Matches($text,'ACTION_SOUND source=(\d+) local=(\d+) action=(\w+) alt=(\d+) samples=(\d+)')
        $ids='pulse','fan','burst','orbit','bounce','splash','channel','focus','field'
        if($circuit){
            $ids='duet','loop','vault','chorus','needle','nexus','bloom','wisp','crown'
            $receivers='Duet158','Loop','Vault158','Chorus158','Needle','Nexus','Bloom','Wisp158','Crown'
            $casts=[regex]::Matches($text,'CIRCUIT cast slot=(\d) alt=(\d) lanes=(\d) steps=(\d+)')
            if($casts.Count -ne $uses.Count){throw 'Circuit activation count mismatch'}
        }
        if($sounds.Count -ne $uses.Count){throw "Expected $($uses.Count) launch cues, saw $($sounds.Count)"}
        $next=0
        for($slot=0;$slot -lt 9;++$slot){
            $v=$verified[$slot].Groups
            $key=$slot+1
            $granted=if(!$slot){-1}else{[int]$items[$slot-1].Groups[2].Value}
            $unlimited=!$slot -or (!$circuit -and $slot -eq 3)
            $cost=if($alternate){@(1,2,3,1,1,2,2,2,1)[$slot]}else{1}
            $count=if($unlimited){2}else{$granted/$cost}
            if($alternate -and $slot -eq 5){++$count}
            $remaining=if($unlimited){-1}else{0}
            if(!$circuit -and !$slot -and $v[2].Value -cne 'SM_Pulse158'){throw "Wrong Pulse receiver at key $key"}
            if($circuit -and ($granted -ne @(-1,24,24,45,14,24,16,16,1)[$slot] -or
                $v[2].Value -cne "SM_$($receivers[$slot])")){throw "Wrong Circuit grant or model at key $key"}
            if([int]$v[1].Value -ne $key -or ($slot -and [int]$items[$slot-1].Groups[1].Value -ne $key) -or
                $count -lt 1 -or $count -ne [int]$v[3].Value -or $remaining -ne [int]$v[4].Value){
                throw "Incorrect key or remaining charge for key $key"
            }
            for($j=0;$j -lt $count;++$j){
                $secondary=$alternate -and !($slot -eq 5 -and ($j -eq 1 -or $j -eq $count-1))
                $cue=$sounds[$next].Groups
                if([int]$cue[1].Value -ne $roster[0].actor -or $cue[2].Value -ne '1' -or $cue[3].Value -cne $ids[$slot] -or
                   [int]$cue[4].Value -ne [int]$secondary -or [int]$cue[5].Value -lt 1800){throw "Wrong launch cue at $next for key $key"}
                if($circuit){
                    $lanes=if(!$secondary -and $slot -eq 6){9}elseif($secondary -and $slot -eq 7){3}else{1}
                    $steps=if($secondary){@(0,220,240,0,0,340,220,260,360)[$slot]}else{@(0,280,220,180,0,0,95,260,360)[$slot]}
                    $cast=$casts[$next].Groups
                    if([int]$cast[1].Value -ne $slot -or [int]$cast[2].Value -ne [int]$secondary -or
                       [int]$cast[3].Value -ne $lanes -or [int]$cast[4].Value -ne $steps){throw "Wrong Circuit action at $next"}
                }
                $event=$uses[$next]
                if(!$event -or $event.value -ne $slot -or $event.actor -ne $roster[0].actor -or
                    ($next -and $event.ms -le $uses[$next-1].ms)){throw "Wrong gear.use event at $next for key $key"}
                ++$next
            }
        }
        if($next -ne $uses.Count){throw "Expected $next gear.use events, got $($uses.Count)"}
        if($circuit){
            # Ricochet counts vary with geometry. Splits and combos happen once per activation.
            $expected=@{split=0;child=0;pulse=24;combo=0}
            # The first secondary/primary pair and the last single charge
            # both intersect live Nexus orbs along the same clear lane.
            if($alternate){$expected=@{split=16;child=88;pulse=40;combo=2}}
            foreach($kind in $expected.Keys){
                $actual=[regex]::Matches($text,"CIRCUIT event=$kind ").Count
                if($actual -ne $expected[$kind]){throw "Expected $($expected[$kind]) $kind events, saw $actual"}
            }
            $expected.rebound=[regex]::Matches($text,'CIRCUIT event=rebound ').Count
            $loopRicochets=[regex]::Matches($text,'CIRCUIT event=rebound slot=1 ').Count
            $grenadeBounces=[regex]::Matches($text,'CIRCUIT event=rebound slot=7 ').Count
            if($alternate){
                if($loopRicochets -or !$grenadeBounces -or $grenadeBounces -gt 72){throw 'Explosive disc or grenade bounce mismatch'}
            }elseif(!$loopRicochets -or $loopRicochets -gt 120 -or $grenadeBounces){
                throw 'Disc ricochet or straight rocket mismatch'
            }
            $final=[regex]::Matches($text,'CIRCUIT final primary slot=(\d)')|ForEach-Object {$_.Groups[1].Value}
            if(($final -join ',') -ne $(if($alternate){'5'}else{'1,5,6,7'})){throw 'Single-charge alternate checks missing'}
            $row.interactions=$expected
        }
        $row.cues=$sounds.Count
        $row.uses=$next
        if($RenderedLaunch){
            $row.barrels=& "$PSScriptRoot/ConfirmBarrelLaunch.ps1" -Log $log -Pack $Pack
            Write-Host "Rendered muzzle checks $($row.barrels|ConvertTo-Json -Compress)"
        }
        $row.result='pass'
        Write-Output "PASS $map $Pack pickups=8 models=9 uses=$next cues=$($sounds.Count) cooldowns=9 empty=$(7+[int]$circuit)"
    }catch{
        $row.problem=$_.Exception.Message
        Write-Warning "$map $($row.problem). See $log"
    }
    $results+=[pscustomobject]$row
    $results|ConvertTo-Json -Depth 5 -AsArray|Set-Content -LiteralPath "$out\Results.json"
}
if('fail' -in $results.result){throw "Loadout checks failed. See $out"}
