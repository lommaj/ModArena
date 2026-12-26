#requires -Version 7.4
# A rendered listen host fires at a wall. A second local client films its
# replicated copy of the host. No target swapping or local shot injection.
[CmdletBinding()]
param(
    [ValidateSet('INSTAGIB','INSTAFREEZE','DM')][string]$Mode='INSTAGIB',
    [switch]$Reduced,
    [ValidateRange(1024,65535)][int]$Port=17982,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [string]$Stage='D:\MA\Reels',
    [string]$CheckOnly
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=Split-Path $PSScriptRoot -Parent
$Mode=$Mode.ToUpperInvariant()
$setting=if($Reduced){'low'}else{'full'}
$dir=if($CheckOnly){(Resolve-Path -LiteralPath $CheckOnly).Path}else{
    (New-Item -ItemType Directory -Path "$Stage\Remote-$Mode-$setting-$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
}
Write-Host "Peer evidence $dir"
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $module).Hash
if(!$CheckOnly){
    if(Get-NetUDPEndpoint -LocalPort $Port -ErrorAction SilentlyContinue){throw "UDP $Port in use"}
    $sha | Set-Content -LiteralPath "$dir/module.txt"
    $peers=@{}
    $end=[DateTime]::UtcNow.AddSeconds(160)
    try{
        foreach($role in 'host','observer'){
            $url="127.0.0.1:$Port"
            if($role -eq 'host'){
                $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=Foundry?Mode=$Mode"+"?Profile=Foundry?Front=Match?BotSlots=0?Practice=0?Target=10?Switches=0?TimeLimit=600?listen"
            }
            $local=(New-Item -ItemType Directory -Path "$dir\$role").FullName
            $psi=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
            $psi.WorkingDirectory=$root
            $psi.UseShellExecute=$false
            $psi.WindowStyle='Hidden'
            $psi.CreateNoWindow=$true
            $psi.RedirectStandardOutput=$true
            $psi.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
            $opts=@("$root\ModArena.uproject",$url,'-game','-MULTIHOME=127.0.0.1','-NoSteam','-unattended','-NoMessaging',
                '-NoTrace','-NoTraceServer','-NoSplash','-nosound','-NoLiveCoding','-nop4','-NoTeamBots','-HumansOnly',
                '-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False','-RenderOffscreen','-d3d12','-windowed','-ForceRes','-ResX=1280','-ResY=720',
                '-NoVSync','-ExecCmds=t.MaxFPS 60','-PulseProof','-ActionAudioProof','-RemoteReel',"-RemoteDir=$dir",
                "-UserDir=$local","-AbsLog=$dir\$role.log")
            if($role -eq 'host'){$opts+="-port=$Port"}elseif($Reduced){$opts+='-RemoteReduced'}
            foreach($arg in $opts){$psi.ArgumentList.Add($arg)}
            $p=[Diagnostics.Process]::Start($psi)
            $peers[$role]=$p
            $p.BeginOutputReadLine()
            if($role -eq 'host'){
                do{
                    Start-Sleep -Milliseconds 250
                    if($p.HasExited -or [DateTime]::UtcNow -gt $end){throw 'Host failed to join'}
                }until((Test-Path "$dir/host.log") -and (Select-String -LiteralPath "$dir/host.log" -SimpleMatch 'SESSION joined slot=0 players=1' -Quiet))
            }
        }
        while($true){
            $alive=0
            foreach($role in $peers.Keys){
                $p=$peers[$role]
                if(!$p.HasExited){++$alive;continue}
                if($p.ExitCode -or !(Select-String -LiteralPath "$dir/$role.log" -Pattern "REMOTE finish role=$role .* reason=complete\s*$" -Quiet)){
                    throw "Failed $role in $dir"
                }
            }
            if(!$alive){break}
            if([DateTime]::UtcNow -gt $end){throw "Timed out in $dir"}
            Start-Sleep -Milliseconds 250
        }
    }finally{
        foreach($p in $peers.Values){
            if(!$p.HasExited){$p.Kill($true);$null=$p.WaitForExit(15000)}
            $p.Dispose()
        }
    }
}
if((Get-Content -LiteralPath "$dir/module.txt") -cne $sha -or (Get-FileHash $module).Hash -cne $sha){throw 'Editor changed'}
$server=Get-Content -LiteralPath "$dir/host.log" -Raw
$client=Get-Content -LiteralPath "$dir/observer.log" -Raw
$want=if($Mode -eq 'DM'){3}else{1}
$expected=if($Reduced){0}else{$want}
$mesh=@{INSTAGIB='SM_LanceSleeve';INSTAFREEZE='SM_Glacier158';DM='SM_Pulse158'}[$Mode]
$action=@{INSTAGIB='lance';INSTAFREEZE='glacier';DM='pulse'}[$Mode]
$source=[regex]::Match($server,"REMOTE ready role=host mode=$Mode id=(\d+) life=(\d+) guest=(\d+)")
$id=$source.Groups[1].Value
$life=$source.Groups[2].Value
$guest=$source.Groups[3].Value
if(!$source.Success -or $id -eq $guest -or !$client.Contains("REMOTE ready role=observer mode=$Mode id=$id life=$life guest=$guest") -or
   !$server.Contains("REMOTE finish role=host frames=0 accepted=$want reason=complete") -or
   !$client.Contains("REMOTE finish role=observer frames=120 accepted=$expected reason=complete") -or
   $server -notmatch '(?s)REMOTE input LMB down.*REMOTE accepted.*REMOTE input LMB up' -or
   ($server+$client) -match 'PULSE_DROP|Fatal error:|Ensure condition failed'){
    throw 'Peer identity, input or completion mismatch'
}
$accepted=[regex]::Matches($server,"REMOTE accepted n=(\d+) id=$id life=$life slot=0 deadline=(\d+\.\d+)")
$sent=[regex]::Matches($server,'PULSE_SEND style=(\d+) alt=\d distance=[\d.]+ contact=1 dedicated=0 cloud=\d xyz=([-\d.,]+)')
$received=[regex]::Matches($client,"PULSE_RECV action=$action type=\w+ style=(\d+) alt=\d distance=[\d.]+ contact=1 reduced=$([int]$Reduced.IsPresent) xyz=([-\d.,]+)")
$cues=[regex]::Matches($client,"ACTION_SOUND source=$id local=0 action=$action alt=\d samples=[1-9]\d*")
if($accepted.Count -ne $want -or $sent.Count -ne $want -or $received.Count -ne $want -or $cues.Count -ne $want){
    throw "Shot counts (confirmed, sent, received, cues): $($accepted.Count), $($sent.Count), $($received.Count), $($cues.Count)"
}
function Get-PeerDistance([double[]]$A,[double[]]$B){
    if($A.Count -ne 3 -or $B.Count -ne 3){throw 'Bad vector'}
    [math]::Sqrt([math]::Pow($A[0]-$B[0],2)+[math]::Pow($A[1]-$B[1],2)+[math]::Pow($A[2]-$B[2],2))
}
for($i=0;$i -lt $want;++$i){
    $a=$sent[$i].Groups
    $b=$received[$i].Groups
    $from=$a[2].Value.Split(',')
    $to=$b[2].Value.Split(',')
    if([int]$accepted[$i].Groups[1].Value -ne $i+1 -or $a[1].Value -ne $b[1].Value -or
       (Get-PeerDistance $from[0..2] $to[0..2]) -gt .12 -or (Get-PeerDistance $from[3..5] $to[3..5]) -gt .12){
        throw "Mismatch in transmitted shot $i"
    }
}
$rows=[regex]::Matches($client,'REMOTE frame (.+)')
if($rows.Count -ne 120){throw 'Incomplete capture'}
$seen=@{}
$travel=0.
$flash=0.
$first=-1.
$last=-1.
$seq=0
$peakStep=0.
$release=0.
foreach($row in $rows){
    $r=@{}
    foreach($pair in $row.Groups[1].Value.Trim().Split(' ')){
        $k,$v=$pair.Split('=',2)
        $r.Add($k,$v)
    }
    $x=-[double]$r.stroke.Split(',')[0]
    if([int]$r.f -ne $seen.Count -or [double]$r.t -le $last -or $r.id -ne $id -or $r.life -ne $life -or
       $r.mesh -cne $mesh -or $r.action -cne "$($mesh)_Action" -or $r.socket -notin 'hand_r','lowerarm_r' -or
       [int]$r.reduced -ne [int]$Reduced.IsPresent -or [int]$r.clear -ne 1 -or [int]$r.field -ne 1 -or
       [double]$r.span -lt 170 -or [int]$r.fov -ne 48 -or [int]$r.seq -lt $seq -or [int]$r.seq -gt $expected){
        throw "Unexpected pose $($r.f)"
    }
    if($first -lt 0){$first=[double]$r.t}else{$peakStep=[math]::Max($peakStep,[double]$r.t-$last)}
    $last=[double]$r.t
    $travel=[math]::Max($travel,$x)
    $release=$x
    $flash=[math]::Max($flash,[double]$r.flash)
    $seq=[int]$r.seq
    $seen.Add($r.engine,$r)
}
$gap=$null
$time=$last-$first
if($seq -ne $expected -or $release -gt .05 -or $time -le 0 -or $client -match '(?:BEAM|PULSE)_DRAW .*valid=0'){
    throw 'Missing recovery, invalid geometry, or wrong action count'
}
if($Mode -ne 'DM'){
    $draw=[regex]::Matches($client,"REMOTE draw span=$([int]$Reduced.IsPresent) start=([-\d.,]+) end=([-\d.,]+) engine=(\d+)")
    if($draw.Count -ne 1 -or $client -notmatch "REMOTE origin id=$id life=$life delta="){throw 'Missing first rendered beam'}
    $parts=$draw[0].Groups
    $pose=$seen[$parts[3].Value]
    if(!$pose){throw 'First beam is outside the take'}
    $gap=Get-PeerDistance $parts[1].Value.Split(',') $pose.tip.Split(',')
    $endError=Get-PeerDistance $parts[2].Value.Split(',') $to[3..5]
    Write-Host "First beam frame $($pose.f) gap $gap cm, end error $endError cm"
    if($gap -gt .5 -or $endError -gt .05){throw 'Remote beam missed its visible lip or original impact'}
}elseif([regex]::Matches($client,'PULSE_DRAW span=0 .*valid=1').Count -lt $want){
    throw 'Missing Pulse glints'
}
if($Reduced){
    if($flash -gt 0 -or $travel -gt .01){throw 'Unexpected motion in reduced FX'}
}elseif($travel -lt .1){throw 'No visible mechanism motion'}
$film=Get-Item -LiteralPath "$dir/observer.bgra"
if($film.Length -ne 1280*720*4*120){throw 'Invalid film length'}
[ordered]@{mode=$Mode;setting=$setting;module=$sha;shots=$want;player=$id;life=$life;travelCm=$travel;
    muzzleErrorCm=$gap;seconds=$time;peakStepMs=1000*$peakStep;flash=$flash;frames=$rows.Count;
    sha256=(Get-FileHash -LiteralPath $film.FullName).Hash}|ConvertTo-Json|Set-Content "$dir/receipt.json"
"PASS $Mode $setting / $want accepted / $seq observer cycles / $time seconds / $travel cm / flash $flash"
