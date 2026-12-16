#requires -Version 7.4
# Play on a listen host with four DM runners and a real guest replacement.
[CmdletBinding()]
param(
    [switch]$Delayed,
    [ValidateRange(1024,65535)][int]$Port=19844,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidatePattern('^[0-9]{8}-[0-9]{6}-[0-9]+$')][string]$ReviewRun
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=Split-Path $PSScriptRoot -Parent
. "$PSScriptRoot\CommunityHost.ps1"
$names=@('Harbor','Beach','Coast')
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$dll="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
function Read-RivalLog([int]$Seat){
    $log="$dir\$($names[$Seat])\Game.log"
    if(!(Test-Path -LiteralPath $log)){return ''}
    $text=[string](Get-Content -LiteralPath $log -Raw)
    if($text -match 'HOSTRIVAL seat=\d error=|LogTemp: Error:|Fatal error:|Ensure condition failed|OutdatedClient|OutdatedServer|NetChecksumMismatch'){
        throw "Listen test failure in $log"
    }
    return $text
}
function Invoke-ListenRivals {
    if(Get-NetUDPEndpoint -LocalPort $Port -ErrorAction SilentlyContinue){throw 'Port is occupied'}
    $sha=(Get-FileHash -LiteralPath $dll).Hash
    $fixture=& "$PSScriptRoot\TestCatalogPack.ps1" -EngineRoot $EngineRoot -Export
    $plan=Get-ArenaReceiptPlan CrestDuel $fixture
    if($plan.CatalogMask -ne 7 -or $plan.Files.Count -ne 2){throw 'Expected stock reviewed install'}
    [ordered]@{module=$sha;receipt=$plan.Receipt;delay=[bool]$Delayed} | ConvertTo-Json | Set-Content "$dir\start.json"
    $procs=[Collections.Generic.List[Diagnostics.Process]]::new()
    try{
        foreach($i in 0..2){
            $user=(New-Item -ItemType Directory -Path "$dir\$($names[$i])").FullName
            $mods=(New-Item -ItemType Directory -Path "$user\Saved\CommunityMods").FullName
            foreach($key in 'CrestDuel.profile.json','CrestDuel.profile.json.pin'){
                [IO.File]::WriteAllBytes("$mods\$key",$plan.Files[$key])
            }
            $url=if($i){"127.0.0.1:$Port"}else{
                '/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=Foundry?Mode=DM?BotSlots=4?Target=30?TimeLimit=600?Profile=Community_CrestDuel?Front=Room?listen'
            }
            $argsList=@("$root\ModArena.uproject",$url,'-game','-nullrhi','-NoSteam','-unattended','-nop4',
                '-NoLiveCoding','-nosound','-NoShaderCompile','-NoMessaging','-NoSplash','-NoTraceServer',
                '-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol','-ListenRivalsProof',"-RivalSeat=$i",
                '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
                '-CommunityJoinProof=CrestDuel',"-ini:GameUserSettings:[ModArena.Identity]:Display=$($names[$i])",
                '-ExecCmds=t.MaxFPS 60','-FORCELOGFLUSH',"-UserDir=$user","-AbsLog=$user\Game.log")
            if(!$i){$argsList+=@("-port=$Port",'-LocalSession','-ArenaStats')}
            if($Delayed){$argsList+=@('-PktLag=60','-PktLagVariance=20','-PktLoss=2')}
            $info=[Diagnostics.ProcessStartInfo]::new($exe)
            $info.WorkingDirectory=$root
            $info.UseShellExecute=$false
            $info.CreateNoWindow=$true
            $info.WindowStyle='Hidden'
            $info.RedirectStandardOutput=$true
            $info.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
            foreach($arg in $argsList){$info.ArgumentList.Add($arg)}
            $p=[Diagnostics.Process]::Start($info)
            $procs.Add($p)
            $p.BeginOutputReadLine()
            $deadline=(Get-Date).AddSeconds(72)
            while($true){
                if((Get-Date) -gt $deadline){throw "Timeout in $user"}
                $hostText=Read-RivalLog 0
                if(!$i){
                    if($p.HasExited){throw "No host in $dir"}
                    $udp=Get-NetUDPEndpoint -LocalPort $Port -OwningProcess $p.Id -ErrorAction SilentlyContinue
                    if($udp){
                        if($udp.LocalAddress -ne '127.0.0.1'){throw 'Unexpected game socket'}
                        break
                    }
                }else{
                    $guestText=Read-RivalLog $i
                    $done=if($i -eq 1){$hostText.Contains('HOSTRIVAL departed id=')}else{$hostText.Contains('HOSTRIVAL pass seat=0')}
                    if($done -and $guestText.Contains("HOSTRIVAL pass seat=$i")){break}
                    if(($p.HasExited -and !$guestText.Contains("HOSTRIVAL pass seat=$i")) -or ($procs[0].HasExited -and !$done)){
                        throw "Premature exit in $user"
                    }
                }
                Start-Sleep -Milliseconds 250
            }
            "Stage $i verified in $user"
        }
        foreach($p in $procs){if(!$p.WaitForExit(15000) -or $p.ExitCode){throw "Unclean exit $($p.Id)"}}
        if((Get-FileHash -LiteralPath $dll).Hash -ne $sha){throw 'Build changed during test'}
    }finally{
        foreach($p in $procs){
            if(!$p.HasExited){$p.Kill($true);$null=$p.WaitForExit(6000)}
            $p.Dispose()
        }
    }
}
function Confirm-ListenRivals {
    $meta=Get-Content "$dir\start.json" -Raw|ConvertFrom-Json
    $hostText=Read-RivalLog 0
    if($hostText -notmatch 'HOSTRIVAL departed id=(\d+)' -or !$hostText.Contains('HOSTRIVAL pass seat=0')){throw 'No departure'}
    $oldId=[int]$Matches[1]
    if($hostText -notmatch 'HOSTRIVAL replaced id=(\d+)'){throw 'No replacement'}
    $newId=[int]$Matches[1]
    if($oldId -eq $newId){throw 'Stale guest'}
    $samples='HOSTRIVAL sample guest=(\d+) id=(\d+) score=(\d+) deaths=(\d+) slot=(\d+) health=(-?\d+)'
    $valid=[Collections.Generic.HashSet[string]]::new()
    $outcomes=[Collections.Generic.HashSet[string]]::new()
    foreach($i in 0..2){
        $text=Read-RivalLog $i
        if($meta.delay){
            foreach($option in 'PktLag set to 60','PktLoss set to 2','PktLagVariance set to 20'){
                if(!$text.Contains("LogNet: $option")){throw "Missing confirmed emulation setting in seat $i ($option)"}
            }
        }
        $plan=Get-ArenaReceiptPlan CrestDuel "$dir\$($names[$i])\Saved\CommunityMods"
        if($meta.receipt -cne $plan.Receipt -or $plan.CatalogMask -ne 7 -or !$text.Contains("HOSTRIVAL pass seat=$i")){
            throw "Seat $i did not finish with the original selection"
        }
        if($i -lt 2 -and !$text.Contains("HOSTRIVAL vote seat=$i")){throw 'Missing ready action'}
        $guest=if($i -eq 1){$oldId}else{$newId}
        if($i -and !$text.Contains("HOSTRIVAL connected seat=$i guest=$guest local=$guest")){throw 'Wrong guest'}
        $agreed=@{}
        $credit=$false
        foreach($m in [regex]::Matches($text,$samples)){
            $id=[int]$m.Groups[2].Value
            $slot=[int]$m.Groups[5].Value
            if($id -lt 10001 -or $id -gt 10004 -or $slot -gt 2){throw 'Unknown rival or restricted equipment'}
            if(!$i){
                $null=$valid.Add($m.Value)
                $null=$outcomes.Add("$id/$($m.Groups[3].Value)")
                continue
            }
            if([int]$m.Groups[1].Value -ne $guest){throw 'Wrong remote identity'}
            if($valid.Contains($m.Value)){
                $agreed[$id]=1
                if([int]$m.Groups[3].Value -gt 0){$credit=$true}
            }
        }
        if($i -and ($agreed.Count -ne 4 -or !$credit)){throw "Missing score, health or equipment agreement for guest $guest"}
    }
    $files=@(Get-ChildItem "$dir\Harbor" -Recurse -Filter '*.jsonl')
    if(!$files.Count){throw 'Missing server history'}
    $games=0
    foreach($file in $files){
        $rows=@(Get-Content -LiteralPath $file.FullName|ConvertFrom-Json)
        $points=@($rows|Where-Object event -eq score.frags)
        if(!$points.Count){continue}
        $games++
        $seq=0
        $mutual=0
        $verified=0
        $prior=$null
        $counts=@{}
        foreach($row in $rows){
            if($row.seq -ne (++$seq)){throw 'Gap in server history'}
            if($row.event -eq 'score.frags'){
                if(!$prior -or $prior.event -ne 'score.deaths' -or $row.ms -ne $prior.ms -or $row.actor -eq $prior.actor){
                    throw 'Unmatched frag'
                }
                $counts[$row.actor]=1+[int]$counts[$row.actor]
                if($row.value -ne $counts[$row.actor]){throw 'Incorrect total'}
                if($row.actor -in 10001..10004 -and $prior.actor -in 10001..10004){$mutual++}
                if($outcomes.Contains("$($row.actor)/$($row.value)")){$verified++}
            }
            $prior=$row
        }
        $humans=@($rows|Where-Object {$_.event -eq 'participant.join' -and $_.actor -lt 10001})
        $left=@($rows|Where-Object {$_.event -eq 'participant.leave' -and $_.actor -eq $oldId})
        $replacement=@($humans|Where-Object actor -eq $newId)
        if($humans.Count -ne 3 -or $left.Count -ne 1 -or $replacement.Count -ne 1 -or
           $left[0].seq -ge $replacement[0].seq -or !$mutual -or !$verified){throw 'Missing replacement or mutual scores'}
        $summary=[ordered]@{module=$meta.module;delayed=$meta.delay;guest=$oldId;replacement=$newId;
            events=$seq;points=$points.Count;mutual=$mutual;sampledScores=$verified;result='passed'}
    }
    if($games -ne 1){throw 'Expected exactly one live session'}
    if(!$ReviewRun){$summary|ConvertTo-Json|Set-Content "$dir\report.json"}
    [pscustomobject]$summary
}
if($ReviewRun){$dir=(Get-Item -LiteralPath "$root\Saved\ListenRivals\$ReviewRun").FullName}
else{
    $dir=(New-Item -ItemType Directory -Path "$root\Saved\ListenRivals\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    "Listen rivalry evidence $dir"
    Invoke-ListenRivals
}
Confirm-ListenRivals
