#requires -Version 7.4
[CmdletBinding()]
param(
    [switch]$Render,
    [switch]$Delayed,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(0,65535)][int]$Port=0,
    [ValidateRange(65,420)][int]$TimeoutSeconds=145
)
$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
$editor=(Get-Item -LiteralPath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe").FullName
$uproject=(Get-Item -LiteralPath "$project\ModArena.uproject").FullName
$hash=(Get-FileHash -LiteralPath "$project\Binaries\Win64\UnrealEditor-ModArena.dll").Hash
$run=(New-Item -ItemType Directory -Path "$project\Saved\SaltFollow\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$owned=[ordered]@{}
$clock=[Diagnostics.Stopwatch]::StartNew()

function Start-SaltPeer([string]$Role){
    $start=[Diagnostics.ProcessStartInfo]::new($editor)
    $start.WorkingDirectory=$project
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.WindowStyle='Hidden'
    $start.Environment['TMP']=$start.Environment['TEMP']="$project\Intermediate"
    $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
    $log="$run\$Role.log"
    if($Role -eq 'server'){
        $options=@('/Engine/Maps/Entry?game=/Script/ModArena.SaltRunMode?Arena=Saltworks?Front=Room?Mode=SALTRUN?Profile=Foundry?Target=3',
            '-server',"-port=$Port",'-HumansOnly','-ArenaMaxPlayers=3','-ArenaStats')
    }else{
        $options=@("127.0.0.1:$Port",'-game')
    }
    if($Role -ne 'server' -and $Render){
        $options+='-RenderOffscreen','-windowed','-ForceRes','-ResX=960','-ResY=540','-d3d12'
    }else{$options+='-nullrhi','-NoShaderCompile'}
    if($Role -ne 'server' -and $Delayed){$options+='-PktLag=60','-PktLagVariance=20','-PktLoss=2'}
    foreach($option in @($uproject)+$options+@(
        '-SaltFollowProof','-NoMessaging','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-nosound','-unattended','-NoSteam','-NoSplash','-NoLiveCoding',
        '-MULTIHOME=127.0.0.1','-nop4','-ExecCmds=t.MaxFPS 60',"-UserDir=$run\$Role",'-FORCELOGFLUSH',"-AbsLog=$log")){
        $start.ArgumentList.Add($option)
    }
    $owned[$Role]=[Diagnostics.Process]::Start($start)
}

function Read-SaltPeer([string]$Role){
    $path="$run\$Role.log"
    if(!(Test-Path -LiteralPath $path)){return ''}
    $file=[IO.File]::Open($path,'Open','Read',[IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete)
    try{
        $reader=[IO.StreamReader]::new($file)
        try{return $reader.ReadToEnd()}finally{$reader.Dispose()}
    }finally{$file.Dispose()}
}

function Wait-SaltPeer([string]$Role,[string]$Marker){
    while($clock.Elapsed.TotalSeconds -lt $TimeoutSeconds){
        $ready=$false
        foreach($name in $owned.Keys){
            $log=Read-SaltPeer $name
            if($log -match '(?im)^.*(?:Fatal error|Ensure condition failed|Assertion failed|LogTemp: Error:|SALT_FOLLOW failed|COLLECTOR procedural fallback|TravelFailure:|Failed to bind.*port|Actor channel failed).*?$'){
                throw "$name failed. $($Matches[0])"
            }
            if($owned[$name].HasExited){throw "$name exited early. Code $($owned[$name].ExitCode)"}
            if($Role -eq $name -and $log.Contains($Marker)){$ready=$true}
        }
        if($ready){return}
        Start-Sleep -Milliseconds 200
    }
    throw "Timed out waiting for $Role to report $Marker"
}

function Confirm-SaltFollow {
    $roles=@()
    $proofs=@()
    $rolesSeen='server','viewer','enemy','mate'
    $summary=''
    foreach($name in $owned.Keys){
        $log=Read-SaltPeer $name

        $role=$rolesSeen[$roles.Count]
        $roles+=$role
        if($role -eq 'server'){
            if(!$log.Contains('ROOM dedicated countdown players=3 ready=3 automatic=0 humansOnly=1') -or
               !$log.Contains('FLOW server phase=Buy cause=Timeout serial=5') -or
               !$log.Contains('FLOW server phase=RoundEnd cause=RoundWon serial=7')){
                throw 'Missing votes, new Buy or second round result'
            }
            $ids=[regex]::Match($log,'SALT_FOLLOW passed role=server ids=(\d+),(\d+),(\d+)')
            $viewer,$enemy,$mate=1..3|ForEach-Object {[int]$ids.Groups[$_].Value}
            if(!$ids.Success -or $viewer -le 0 -or $viewer -ge $enemy -or $enemy -ge $mate){throw 'Invalid participant IDs'}
            $summary="ids=$viewer,$enemy,$mate"
        }elseif($role -eq 'mate'){
            if(!$log.Contains('SALT_FOLLOW depart role=mate') -or !$log.Contains('FRONT stage=Setup mode=DM arena=PumpHouse')){
                throw 'Teammate did not leave to a local setup'
            }
        }elseif(!$log.Contains("SALT_FOLLOW passed role=$role $summary")){
            throw "Unexpected participant identities at $name"
        }
        if($role -ne 'server' -and $Render -and ($log -notmatch 'LogD3D12RHI:' -or !$log.Contains('-RenderOffscreen'))){
            throw "No offscreen D3D12 for $name"
        }
        $checks=[regex]::Matches($log,"SALT_FOLLOW step=(\w+) role=$role kits=(\d{3}) floor=(\d) view=(\d) watching=(\d) retired=(\d+)")
        $plan='buy:1230','armor:1230','live:1230','follow:0231','swap:0213','late:0213','alone:0200','reset:0200','rearm:0210','again:0210','clean:0200'
        if($role -eq 'mate'){$plan=$plan[0..9]}
        if($checks.Count -ne $plan.Count){throw "Missing equipment samples on $name"}
        for($j=0;$j -lt $plan.Count;++$j){
            $m=$checks[$j]
            $stage=$m.Groups[1].Value
            $watching=$role -eq 'viewer' -and $stage -in 'follow','swap','late','again'
            $view=$role -ne 'server' -and !($role -eq 'viewer' -and $stage -in 'alone','clean') -and
                !($role -eq 'mate' -and $stage -eq 'alone')
            if($m.Result('$1:$2$3') -cne $plan[$j] -or [int]$m.Groups[4].Value -ne [int]$view -or
               [int]$m.Groups[5].Value -ne [int]$watching -or
               ($stage -eq 'clean' -and [int]$m.Groups[6].Value -lt @{viewer=6;enemy=2;server=0}[$role])){
                throw "Unexpected equipment state $($m.Value) on $name"
            }
        }
        $proofs+=[ordered]@{role=$role;file="$name.log";samples=@($checks.Value)}
    }
    $files=@(Get-ChildItem -LiteralPath "$run\server\Saved\Stats" -File -Filter '*.jsonl')
    if($files.Count -ne 1){throw 'Expected one authoritative event stream'}
    $events=@(Get-Content -LiteralPath $files[0].FullName|ConvertFrom-Json)
    for($i=0;$i -lt $events.Count;++$i){
        if($events[$i].seq -ne $i+1 -or $events[$i].session -cne $files[0].BaseName -or
           $events[$i].map -cne 'Saltworks' -or ($i -and $events[$i].ms -lt $events[$i-1].ms)){throw "Unexpected event at $i"}
    }
    $sequence=foreach($row in $events){
        if($row.event -in 'participant.join','participant.leave','salt.drop','salt.take','score.deaths','score.team','salt.retained'){
            "$($row.event)/$($row.actor)/$($row.value)"
        }
    }
    $expected="participant.join/$viewer/0,participant.join/$enemy/1,participant.join/$mate/0,salt.drop/$viewer/1,score.deaths/$viewer/1,salt.drop/$mate/3,salt.take/$mate/1,salt.drop/$mate/1,score.deaths/$mate/1,score.team/$enemy/1,salt.retained/$enemy/2,score.deaths/$viewer/2,participant.leave/$mate/0,score.team/$enemy/2"
    if(($sequence -join ',') -cne $expected){throw "Unexpected follow event order $($sequence -join ', ')"}
    foreach($id in $viewer,$enemy,$mate){
        $orders=foreach($row in $events){
            if($row.actor -eq $id -and $row.event -in 'salt.kit','salt.armor'){"$($row.event)/$($row.value)"}
        }
        $want=if($id -eq $viewer){'salt.kit/1,salt.armor/25,salt.armor/25'}
            elseif($id -eq $enemy){'salt.kit/2,salt.armor/25'}else{'salt.kit/3,salt.armor/25,salt.kit/1'}
        if(($orders -join ',') -cne $want){throw "Wrong orders for $id. $orders"}
    }
    if((Get-FileHash -LiteralPath "$project\Binaries\Win64\UnrealEditor-ModArena.dll").Hash -ne $hash){throw 'Editor changed'}
    [ordered]@{sha256=$hash;session=$files[0].BaseName;port=$Port;ids=$summary;render=$Render.IsPresent;delayed=$Delayed.IsPresent
        observed=$sequence;peers=$proofs}|ConvertTo-Json -Depth 6|Set-Content -LiteralPath "$run\Report.json"
    "PASS $summary. Three clients, teammate swap, rejection, lost target, second round and departure."
}

$reservation=[Net.Sockets.UdpClient]::new()
try{
    $reservation.ExclusiveAddressUse=$true
    $reservation.Client.Bind([Net.IPEndPoint]::new([Net.IPAddress]::Loopback,$Port))
    $Port=$reservation.Client.LocalEndPoint.Port
    $reservation.Dispose()
    "Salt follow proof on 127.0.0.1:$Port. Evidence $run"
    Start-SaltPeer server
    Wait-SaltPeer server 'FRONT stage=Room mode=SALTRUN arena=Saltworks'
    $bound=@(Get-NetUDPEndpoint -OwningProcess $owned.server.Id -LocalPort $Port -ErrorAction Stop)
    if($bound.Count -ne 1 -or $bound[0].LocalAddress -ne '127.0.0.1'){throw 'Expected a loopback-only server socket'}
    Start-SaltPeer first
    Wait-SaltPeer server 'SALT_FOLLOW joined=1'
    Start-SaltPeer second
    Wait-SaltPeer server 'SALT_FOLLOW joined=2'
    Start-SaltPeer third
    foreach($role in 'server','first','second'){Wait-SaltPeer $role 'SALT_FOLLOW passed'}
    Wait-SaltPeer third 'FRONT stage=Setup mode=DM arena=PumpHouse'
    Confirm-SaltFollow
}catch{
    foreach($name in $owned.Keys){
        Write-Host "Recent events for $name"
        (Read-SaltPeer $name) -split '\r?\n' | Where-Object {$_ -match 'SALT_FOLLOW|ROOM dedicated|Error:|Warning:.*net|LogNet:.*(Join|Close)'} |
            Select-Object -Last 10 | ForEach-Object {Write-Host $_}
    }
    throw
}finally{
    $reservation.Dispose()
    foreach($process in $owned.Values){
        try{
            if(!$process.HasExited){
                $process.Kill()
                if(!$process.WaitForExit(10000)){Write-Warning "Could not stop owned PID $($process.Id)"}
            }
        }catch{if(!$process.HasExited){Write-Warning "Error stopping owned PID $($process.Id). $_"}}
        finally{$process.Dispose()}
    }
}
