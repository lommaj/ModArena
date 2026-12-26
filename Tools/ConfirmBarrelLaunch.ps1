#requires -Version 7.4
# Pair each accepted round with a visible component after the last camera update.
# Object IDs alone are recycled during long pickups / charge-drain tests.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Log,
    [Parameter(Mandatory)][ValidateSet('Base','Circuit','CircuitAlt','Relay')][string]$Pack
)
$ErrorActionPreference='Stop'
$text=Get-Content -Raw -LiteralPath $Log
if($text.Contains('REEL barrel unavailable')){throw 'Missing visible projectile or muzzle'}
$expected=@{}
$cue=[Collections.Generic.Queue[object]]::new()
if($Pack -eq 'Relay'){
    foreach($row in [regex]::Matches($text,'RELAYCREW batch=\w+ item=(Swift|Mender|Bastion|Anchor|Incendiary) slot=\d first=\d+ accepted=(\d+)')){
        $expected[$row.Groups[1].Value+'/0']=[int]$row.Groups[2].Value
    }
}elseif($Pack -eq 'Base'){
    $forms=@{bounce='Comet';splash='Vortex';field='Eclipse'}
    foreach($sound in [regex]::Matches($text,'\[\s*(\d+)\]LogTemp: Display: ACTION_SOUND source=\d+ local=1 action=(bounce|splash|field) alt=0 ')){
        $cue.Enqueue(@{key=$forms[$sound.Groups[2].Value]+'/0';tick=([int]$sound.Groups[1].Value+1)%1000})
    }
    foreach($name in 'Comet','Vortex','Eclipse'){
        $uses=[regex]::Matches($text,"LOADOUT verified key=\d mesh=SM_${name}158 uses=(\d+)")
        if($uses.Count -ne 1){throw "Missing or repeated $name slot"}
        $expected["$name/0"]=[int]$uses[0].Groups[1].Value
    }
}else{
    $names='Duet','Loop','Vault','Chorus','Needle','Nexus','Bloom','Wisp','Crown'
    if($text.Contains('CIRCUIT cast slot=1 alt=1 ') -ne ($Pack -eq 'CircuitAlt')){throw "Wrong trigger rotation for $Pack"}
    foreach($cast in [regex]::Matches($text,'\[\s*(?<tick>\d+)\]LogTemp: Display: CIRCUIT cast slot=(\d) alt=(\d) lanes=(\d) steps=(\d+)')){
        $g=$cast.Groups
        # Guided Crown replaces the owner's view with a missile camera.
        if([int]$g[4].Value -eq 0 -or ($g[1].Value -eq '8' -and $g[2].Value -eq '1')){continue}
        $key=$names[[int]$g[1].Value]+'/'+$g[2].Value
        $expected[$key]+=[int]$g[3].Value
        for($i=0;$i -lt [int]$g[3].Value;$i++){
            $cue.Enqueue(@{key=$key;tick=([int]$g['tick'].Value+1)%1000})
        }
    }
}
$pending=@{}
$seen=@{}
foreach($shot in [regex]::Matches($text,'(?:EXIT mesh view=owner form=(\w+)|WISP mesh view=owner) alt=(\d) id=(\d+) engine=(\d+) visible=(\d) scale=([\d.]+) depth=([-\d.]+) gap=([\d.]+)')){
    $g=$shot.Groups
    $name=if($g[1].Success){$g[1].Value}else{'Wisp'}
    $key="$name/$($g[2].Value)"
    $id=$g[3].Value+'@'+$g[4].Value
    if($pending.ContainsKey($id) -or !$expected.ContainsKey($key) -or $g[5].Value -ne '1' -or
       [double]$g[6].Value -le .001 -or [double]$g[7].Value -le 10 -or [double]$g[8].Value -gt .4){
        throw "Unexpected, duplicated or detached muzzle launch $key $id"
    }
    if($Pack -ne 'Relay'){
        $trigger=$cue.Dequeue()
        if($trigger.key -cne $key -or [int]$g[4].Value%1000 -ne $trigger.tick){throw "Out-of-sequence $key $id"}
    }
    $pending[$id]=$key
    $seen[$key]++
}
foreach($key in $expected.Keys){
    if($seen[$key] -ne $expected[$key]){throw "$key expected $($expected[$key]) launches, got $([int]$seen[$key])"}
}
if($cue.Count){throw 'Unpaired trigger'}
# Only the fixed clear firing lane guarantees room for a first puff.
$smoke=@{}
$puffs=0
if($Pack -ne 'Relay' -and $text.Contains('LOADOUT passed map=PumpHouse ')){
    foreach($event in [regex]::Matches($text,'(?:EXIT|WISP) (?:mesh view=owner(?: form=(\w+))? alt=(\d) id=(\d+)|trail id=(\d+) ahead=([-\d.]+))')){
        $g=$event.Groups
        if($g[4].Success){
            if(!$smoke.ContainsKey($g[4].Value) -or [double]$g[5].Value -le 0){throw "Unexpected or rearward $event"}
            $smoke.Remove($g[4].Value)
            ++$puffs
        }else{
            $name=if($g[1].Success){$g[1].Value}else{'Wisp'}
            if($smoke.ContainsKey($g[3].Value)){throw "Missing first puff before ID reuse $event"}
            if($name -in 'Vortex','Comet','Wisp','Vault','Crown' -or ($name -eq 'Bloom' -and $g[2].Value -eq '1')){
                $smoke[$g[3].Value]=$name
            }
        }
    }
    if($smoke.Count -or !$puffs){throw "Incomplete first trails $($smoke.Values -join ',')"}
}
# Conservative reference widths in cm, used to reject tiny proxy spheres.
# This estimates screen coverage from depth, not the number of lit pixels.
$width=@{Comet=16; Vortex=12.4; Eclipse=22; Loop=31; Vault=13.6; Chorus=22; Nexus=48; Bloom=10.4; Wisp=12.4; Crown=20}
$width+=@{Swift=5.6;Mender=5.6;Bastion=16;Anchor=12.4;Incendiary=12.4}
$maxPx=0.
$minSpan=[double]::PositiveInfinity
$samples=[regex]::Matches($text,'REEL barrel f=-?\d+ mesh=SM_(\w+?)(?:158)? id=(\d+) gapCm=([\d.]+) gapPx=([\d.]+) depth=([-\d.]+) focal=([\d.]+) scale=([\d.]+) engine=(\d+)')
foreach($sample in $samples){
    $g=$sample.Groups
    $id=$g[2].Value+'@'+$g[8].Value
    $name=$g[1].Value
    if(!$pending.ContainsKey($id) -or $pending[$id].Split('/')[0] -cne $name){throw "Unmatched $name component $id"}
    $span=if($pending[$id] -eq 'Bloom/1'){18.2}else{$width[$name]}
    $pending.Remove($id)
    $depth=[double]$g[5].Value
    if($depth -le 10 -or [double]$g[3].Value -gt .4 -or [double]$g[4].Value -gt 4){throw "Off muzzle $($sample.Value)"}
    $pixels=$span*[double]$g[6].Value*[double]$g[7].Value/$depth
    if($pixels -lt 6){throw "Undersized shell $pixels px $($sample.Value)"}
    $minSpan=[math]::Min($minSpan,$pixels)
    $maxPx=[math]::Max($maxPx,[double]$g[4].Value)
}
if(!$samples.Count -or $pending.Count){throw "Incomplete muzzle evidence, unmatched $($pending.Count)"}
[pscustomobject]@{launches=$samples.Count;byWeapon=$seen;forwardPuffs=$puffs;maxGapPx=$maxPx;minEstimatedSpanPx=[math]::Round($minSpan,2)}
