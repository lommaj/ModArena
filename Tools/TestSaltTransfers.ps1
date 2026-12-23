#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(0,65535)][int]$Port=0,
    [ValidateRange(65,420)][int]$TimeoutSeconds=145
)
$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
$editor=(Get-Item -LiteralPath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe").FullName
$uproject=(Get-Item -LiteralPath "$project\ModArena.uproject").FullName
$hash=(Get-FileHash -LiteralPath "$project\Binaries\Win64\UnrealEditor-ModArena.dll").Hash
$run=(New-Item -ItemType Directory -Path "$project\Saved\SaltTransfers\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$owned=[ordered]@{}
$clock=[Diagnostics.Stopwatch]::StartNew()

function Start-SaltPeer([string]$Role){
    $start=[Diagnostics.ProcessStartInfo]::new($editor)
    $start.WorkingDirectory=$project
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.WindowStyle='Hidden'
    $start.Environment['TMP']=$start.Environment['TEMP']="$project\Intermediate"
    $log="$run\$Role.log"
    if($Role -eq 'server'){
        $options=@('/Engine/Maps/Entry?game=/Script/ModArena.SaltRunMode?Arena=Saltworks?Front=Room?Mode=SALTRUN?Profile=Foundry',
            '-server',"-port=$Port",'-HumansOnly','-ArenaMaxPlayers=2','-ArenaStats')
    }else{
        $options=@("127.0.0.1:$Port",'-game')
    }
    foreach($option in @($uproject)+$options+@(
        '-SaltTransferProof','-NoMessaging','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-nullrhi','-nosound','-unattended','-NoSteam','-NoShaderCompile','-NoSplash','-NoLiveCoding',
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
            if($log -match '(?im)^.*(?:Fatal error|Ensure condition failed|Assertion failed|LogTemp: Error:|SALT_TRANSFER failed|COLLECTOR procedural fallback|TravelFailure:|Failed to bind.*port|Actor channel failed).*?$'){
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

function Confirm-SaltTransfers {
    $steps='buy:830','armor:830','early:830','live:830','spent:830',
        'drop:031','far:031','wall:031','oldphase:031','swap:080','stale:080',
        'equipskip:030','dropskip:081','pair:002','closer:002','nearest:801','exhausted:801','reclaim:830'
    $roles=@()
    $summary=''
    foreach($name in $owned.Keys){
        $log=Read-SaltPeer $name
        $matchesFound=[regex]::Matches($log,'SALT_TRANSFER passed role=(server|attack|guard) (attacker=(\d+) defender=(\d+) ids=(\d+),(\d+),(\d+))')
        if($matchesFound.Count -ne 1){throw "Missing or repeated final report for $name"}
        $fields=$matchesFound[0].Groups
        $role=$fields[1].Value
        $roles+=$role
        if($name -eq 'server'){
            if($role -ne 'server' -or !$log.Contains('ROOM dedicated countdown players=2 ready=2 automatic=0 humansOnly=1')){
                throw 'Missing two-player ready check'
            }
            $summary=$fields[2].Value
            $attacker=[int]$fields[3].Value
            $defender=[int]$fields[4].Value
            $ids=5..7 | ForEach-Object {[int]$fields[$_].Value}
            if($attacker -eq $defender -or ($ids | Sort-Object -Unique).Count -ne 3 -or 0 -in $ids){throw "Reused identity $summary"}
        }elseif($summary -cne $fields[2].Value){throw "Participant or drop IDs differ on $name"}
        $observed=foreach($m in [regex]::Matches($log,"SALT_TRANSFER step=(\w+) role=$role a=(\d+) d=(\d+) drops=(\d+)")){
            $m.Result('$1:$2$3$4')
        }
        if(($observed -join ',') -cne ($steps -join ',')){throw "Wrong transfer sequence on $name. $observed"}
    }
    if(($roles | Sort-Object) -join ',' -cne 'attack,guard,server'){throw "Unexpected peer roles $roles"}
    $streams=@(Get-ChildItem -Path "$run\server\Saved\Stats" -Filter '*.jsonl' -File)
    if($streams.Count -ne 1){throw 'Expected a single server stats session'}
    $events=Get-Content -LiteralPath $streams[0].FullName | ForEach-Object {ConvertFrom-Json -InputObject $_}
    $moves=@($events | Where-Object {$_.event -in 'salt.drop','salt.take','salt.return'})
    $sequence=($moves|ForEach-Object {"$($_.event)/$($_.actor)/$($_.value)"}) -join ','
    $expected="salt.return/$attacker/1,salt.drop/$attacker/8,salt.take/$defender/8,salt.drop/$defender/3,salt.drop/$defender/8,salt.take/$attacker/8,salt.take/$defender/3"
    if($sequence -cne $expected){throw "Unexpected authoritative transactions $sequence"}
    $report=[ordered]@{sha256=$hash;session=$streams[0].BaseName;attacker=$attacker;defender=$defender;dropIds=$ids
        checks=$steps;transactions=$moves;port=$Port}
    $report | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath "$run\Report.json"
    "PASS $summary. Both clients confirmed all 18 checkpoints, owner inventory, public models and cleared floor."
}

$reservation=[Net.Sockets.UdpClient]::new()
try{
    $reservation.ExclusiveAddressUse=$true
    $reservation.Client.Bind([Net.IPEndPoint]::new([Net.IPAddress]::Loopback,$Port))
    $Port=$reservation.Client.LocalEndPoint.Port
    $reservation.Dispose()
    "Salt transfer proof on 127.0.0.1:$Port. Evidence $run"
    Start-SaltPeer server
    Wait-SaltPeer server 'FRONT stage=Room mode=SALTRUN arena=Saltworks'
    $bound=@(Get-NetUDPEndpoint -OwningProcess $owned.server.Id -LocalPort $Port -ErrorAction Stop)
    if($bound.Count -ne 1 -or $bound[0].LocalAddress -ne '127.0.0.1'){throw 'Expected a loopback-only server socket'}
    Start-SaltPeer first
    Wait-SaltPeer server 'SALT_TRANSFER first connected'
    Start-SaltPeer second
    foreach($role in $owned.Keys){Wait-SaltPeer $role 'SALT_TRANSFER passed'}
    Confirm-SaltTransfers
}catch{
    foreach($name in $owned.Keys){
        Write-Host "Recent events for $name"
        (Read-SaltPeer $name) -split '\r?\n' | Where-Object {$_ -match 'SALT_TRANSFER|ROOM dedicated|Error:|Warning:.*net|LogNet:.*(Join|Close)'} |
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
