#requires -Version 7.4
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Directory,
    [Parameter(Mandatory)][ValidateSet('INSTAGIB','INSTAFREEZE','FREEZE')][string]$Mode,
    [switch]$Delay,[switch]$Render)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$server=Get-Content -LiteralPath "$Directory\Game-server.log" -Raw
if($server.Contains('LogNet: PktLag set to 60') -ne [bool]$Delay -or
   $server.Contains('LogNet: PktLagVariance set to 15') -ne [bool]$Delay){throw "Unexpected host packet settings in $Directory"}
$sends=[regex]::Matches($server,'PULSE_SEND style=(\d+) alt=(\d) distance=([\d.]+) contact=(\d) dedicated=1 cloud=0 xyz=([-\d.,]+)')
$expected=if($Mode -eq 'INSTAGIB'){2}else{1}
$peers=if($Mode -eq 'INSTAGIB'){2}else{3}
$action=@{INSTAGIB='lance';INSTAFREEZE='glacier';FREEZE='rime'}[$Mode]
$beam=$Mode -ne 'FREEZE'
$kind=if($beam){'beam'}else{'pulse'}
if($sends.Count -ne $expected -or $server -match 'PULSE_DRAW|PULSE_RECV|cloud=1|Error: SESSION' -or
    [regex]::Matches($server,'PULSE_SEND ').Count -ne $expected){throw "Unexpected dedicated events in $Directory"}
$observations=foreach($index in 1..$peers){
    $text=Get-Content -LiteralPath "$Directory\Game-client$index.log" -Raw
    $reduced=[int]($index -eq 1)
    if($text.Contains('LogD3D12RHI: InitD3DDevice:') -ne [bool]$Render -or
       $text.Contains('LogNet: PktLag set to 60') -ne [bool]$Delay -or
       $text.Contains('LogNet: PktLagVariance set to 15') -ne [bool]$Delay -or
       $text -match 'PULSE_SEND|PULSE_DRAW [^\r\n]*valid=0|PULSE_CLEAR visible=[1-9]|Fatal error|Ensure condition failed|Error: SESSION'){
        throw "Unexpected runtime settings or invalid geometry on client $index in $Directory"
    }
    $receipts=[regex]::Matches($text,'PULSE_RECV action=(\w+) type=(\w+) style=(\d+) alt=(\d) distance=([\d.]+) contact=(\d) reduced=(\d) xyz=([-\d.,]+)')
    $marks=[regex]::Matches($text,'PULSE_DRAW span=(\d) length=([\d.]+) path=([\d.]+) valid=1')
    if($receipts.Count -ne $expected -or !$marks.Count){throw "Client $index received $($receipts.Count) events and drew $($marks.Count) marks in $Directory"}
    for($i=0;$i -lt $expected;$i++){
        $r=$receipts[$i].Groups
        $s=$sends[$i].Groups
        $a=$s[5].Value.Split(',')
        $b=$r[8].Value.Split(',')
        if($a.Count -ne 6 -or $b.Count -ne 6){throw "Missing coordinates on client $index"}
        foreach($j in 0..5){
            if([math]::Abs([double]$a[$j]-[double]$b[$j]) -gt .061){throw "Coordinate $j diverged for event $i on client $index"}
        }
        if($r[1].Value -cne $action -or $r[2].Value -cne $kind -or
           $r[3].Value -ne $s[1].Value -or $r[4].Value -ne $s[2].Value -or
           [math]::Abs([double]$r[5].Value-[double]$s[3].Value) -gt .3 -or
           $r[6].Value -ne $s[4].Value -or [int]$r[7].Value -ne $reduced){
            throw "Event $i diverged on client $index in $Directory"
        }
    }
    $lengths=@($marks|ForEach-Object{[double]$_.Groups[2].Value})
    foreach($m in $marks){
        $length=[double]$m.Groups[2].Value
        $path=[double]$m.Groups[3].Value
        if([int]$m.Groups[1].Value -ne [int]$beam -or $length -le 0 -or
            ($beam -and [math]::Abs($length-$path) -gt .02) -or (!$beam -and $length -gt $path*.25)){
            throw "Invalid shape $($m.Value) in $Directory"
        }
    }
    if(!$beam -and $marks.Count -ne (3-2*$reduced)){throw "Wrong freeze trail count on client $index"}
    if($beam -and $marks.Count -ne $expected*(2-$reduced)){throw "Wrong core and sheath count on client $index"}
    if($beam){
        foreach($s in $sends){
            if(!@($lengths|Where-Object{[math]::Abs($_-[double]$s.Groups[3].Value) -lt .3}).Count){
                throw "Missing full path on client $index"
            }
        }
    }
    $last=[regex]::Matches($text,'PULSE_CLEAR visible=0 pool=(\d+) stop=(\d)')
    if(!$last.Count -or [int]$last[-1].Groups[1].Value -gt 96 -or $last[-1].Index -lt $marks[-1].Index){
        throw "Pool did not drain on client $index in $Directory"
    }
    [ordered]@{client=$index;reduced=$reduced;received=$receipts.Count;lengths=$lengths;pool=[int]$last[-1].Groups[1].Value}
}
[ordered]@{mode=$Mode;delay=[bool]$Delay;render=[bool]$Render;approved=$sends.Count;views=$observations} |
    ConvertTo-Json -Depth 6 | Set-Content -LiteralPath "$Directory\delivery.json"
"PASS $action, $expected authoritative events across $peers views. Endpoints, owner and observer geometry, presets and retirement verified."
