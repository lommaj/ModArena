#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(0,65535)][int]$Port=0,
    [ValidateRange(45,420)][int]$TimeoutSeconds=115,
    [switch]$Jitter,
    [switch]$Engineer,
    [switch]$ToolProof,
    [switch]$PrimeProof,
    [ValidateSet('Sunlock','Cableworks')][string[]]$Maps=@('Sunlock','Cableworks')
)
$ErrorActionPreference='Stop'
if($PrimeProof -and ($Engineer -or $ToolProof)){throw 'Run the prime proof separately from the engineer and tool checks'}
if($ToolProof -and $Engineer){throw 'Run the workshop and paired tool proofs separately'}
$project=Split-Path $PSScriptRoot -Parent
$editor=(Get-Item -LiteralPath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe").FullName
$uproject=(Get-Item -LiteralPath "$project\ModArena.uproject").FullName
$hash=(Get-FileHash -LiteralPath "$project\Binaries\Win64\UnrealEditor-ModArena.dll").Hash
$folder=(New-Item -ItemType Directory -Path "$project\Saved\RelayRoles\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
if(!$Maps.Count -or ($Maps|Sort-Object -Unique).Count -ne $Maps.Count){throw 'Choose one or both fortresses once'}
$hash | Set-Content -LiteralPath "$folder\module.sha256"

function Start-RelayPeer([string]$Role){
    $start=[Diagnostics.ProcessStartInfo]::new($editor)
    $start.WorkingDirectory=$project
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.WindowStyle='Hidden'
    $start.Environment['TMP']=$start.Environment['TEMP']="$project\Intermediate"
    $log="$run\$Role.log"
    if($Role -eq 'server'){
        $options=@("/Engine/Maps/Entry?game=/Script/ModArena.RelayMode?Arena=$($Map)?Front=Room?Mode=CTF?Profile=Foundry?Target=2?TimeLimit=600",
            '-server',"-port=$Port",'-HumansOnly','-ArenaMaxPlayers=2','-ArenaStats')
    }else{
        $options=@("127.0.0.1:$Port",'-game')
    }
    if($Engineer){$options+=@("-WorkshopNet")}
    if($ToolProof){$options+='-RelayToolNet'}
    if($PrimeProof){
        $options+='-RelayPrimeNet'
        if($Role -eq 'second'){$options+='-RelayPrimeReduced'}
    }
    if($Jitter){$options+=@('-RelayRolesJitter','-PktLag=60','-PktLagVariance=15')}
    foreach($option in @($uproject)+$options+@(
        '-RelayRolesProof','-NoMessaging','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-nullrhi','-nosound','-unattended','-NoSteam','-NoShaderCompile','-NoSplash','-NoLiveCoding',
        '-MULTIHOME=127.0.0.1','-nop4','-ExecCmds=t.MaxFPS 60',"-UserDir=$run\$Role",'-FORCELOGFLUSH',"-AbsLog=$log")){
        $start.ArgumentList.Add($option)
    }
    $owned[$Role]=[Diagnostics.Process]::Start($start)
}

function Read-RelayPeer([string]$Role){
    $path="$run\$Role.log"
    if(!(Test-Path -LiteralPath $path)){return ''}
    $file=[IO.File]::Open($path,'Open','Read',[IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete)
    try{
        $reader=[IO.StreamReader]::new($file)
        try{return $reader.ReadToEnd()}finally{$reader.Dispose()}
    }finally{$file.Dispose()}
}

function Wait-RelayPeer([string]$Role,[string]$Marker){
    while($clock.Elapsed.TotalSeconds -lt $TimeoutSeconds){
        $ready=$false
        foreach($name in $owned.Keys){
            $log=Read-RelayPeer $name
            if($log -match '(?im)^.*(?:Fatal error|Ensure condition failed|Assertion failed|LogTemp: Error:|RELAY_ROLES failed|COLLECTOR procedural fallback|ROOK skipped|MOD rejected|TravelFailure:|Failed to bind.*port|Actor channel failed).*?$'){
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

function Confirm-RelayTools([string]$Role,[string]$Log){
    $actual=@([regex]::Matches($Log,'(?m)RELAY_TOOLS [^\r\n]*')|ForEach-Object Value)
    $expected=@(for($i=0;$i -lt 6;$i++){
        $phase=$i%3
        $swap=[int]($i -ge 3)
        if($Role -eq 'server'){
            "RELAY_TOOLS step=$i peer=server patient=$(30+30*$phase) repair=$(70+35*$phase)"
        }else{
            $tool=if(($Role -eq 'red') -xor [bool]$swap){'heal'}else{'repair'}
            $lit=[int]($phase -eq 2)
            "RELAY_TOOLS step=$i peer=$Role tool=$tool replies=$(2*$swap+$phase) id=$($lit*($swap+1)) lit=$lit idle=1 private=1"
        }
    })
    if(($actual -join ',') -cne ($expected -join ',')){throw "Wrong tool outcomes on $Role. $actual"}
    $actual
}

function Confirm-RelayPrime([string]$Role,[string]$Log){
    $actual=@([regex]::Matches($Log,'(?m)RELAY_PRIME [^\r\n]*')|ForEach-Object Value)
    $expected=@(for($i=0;$i -lt 8;++$i){
        $active=if($i -lt 4){'red'}else{'blue'}
        $phase=$i%4
        $owner=[int]($Role -eq $active)
        $reduced=[int]($Role -eq 'blue')
        $stock=4-[int]($phase -ge 2)
        $held=[int]($owner -and $phase -eq 1)
        $world=[int]($phase -eq 2)
        "RELAY_PRIME step=$i peer=$Role owner=$owner reduced=$reduced stock=$stock hand=$held props=$held world=$world"
    })
    if(($actual -join ',') -cne ($expected -join ',')){throw "Wrong prime acknowledgements on $Role. $actual"}
    $actual
}

function Confirm-RelayRoles {
    $expected=@(
        'start/swift/swift/0','switch1/bastion/weaver/0','switch2/mender/kite/0','switch3/anchor/anchor/0',
        'switch4/kite/mender/0','switch5/weaver/bastion/0','switch6/flamethrower/railpistol/0',
        'switch7/tranquilizer/flamethrower/0','switch8/railpistol/tranquilizer/0','switch9/swift/swift/0',
        'invalid/swift/swift/1','away/swift/swift/1','wounded/swift/swift/1',
        'take/swift/swift/0','carrier/swift/swift/1','rearm/weaver/kite/0','reset/swift/swift/0'
    )
    $kits=@('100/0/36/8','100/35/6/8','100/15/32/0','125/55/4/8','90/10/6/0',
        '150/100/100/8','115/40/80/4','95/10/12/0','100/25/16/0')
    $orders=@{red=@(0,1,2,3,4,5,6,7,8);blue=@(0,5,4,3,2,1,8,6,7)}
    $roles=@()
    $checks=foreach($name in $owned.Keys){
        $log=Read-RelayPeer $name
        if($log.Contains('LogNet: PktLag set to 60') -ne [bool]$Jitter -or
           $log.Contains('LogNet: PktLagVariance set to 15') -ne [bool]$Jitter){
            throw "Unexpected Relay network settings on $name"
        }
        $finish=[regex]::Matches($log,"RELAY_ROLES passed peer=(server|red|blue) map=$Map red=(\d+) blue=(\d+)")
        if($finish.Count -ne 1){throw "Missing or repeated final report for $name"}
        $fields=$finish[0].Groups
        $role=$fields[1].Value
        $roles+=$role
        if($Engineer -and !$log.Contains("WORKSHOP peer=$role replicated gun=150 upgrade=25")){
            throw "Engineer build and upgrade replication failed on $role"
        }
        if($name -eq 'server'){
            if($role -ne 'server' -or !$log.Contains('ROOM dedicated countdown players=2 ready=2 automatic=0 humansOnly=1')){
                throw 'Missing two-player ready check'
            }
            $red=[int]$fields[2].Value
            $blue=[int]$fields[3].Value
            if($red -eq $blue){throw 'A different player is required on each team'}
        }elseif($role -eq 'server' -or $red -ne [int]$fields[2].Value -or $blue -ne [int]$fields[3].Value){
            throw "Participant IDs differ on $name"
        }
        if($role -eq 'server'){
            $sides=@([regex]::Matches($log,'RELAY_ROLES Kite server accepted side=([01]) released=1') | ForEach-Object { $_.Groups[1].Value })
            if(($sides -join ',') -ne '1,0'){throw 'Both Kite shots must be accepted and released on the server'}
        }elseif([regex]::Matches($log,"RELAY_ROLES Kite peer=$role tap=cancelled hold=\d+\.\d+").Count -ne 1){
            throw "Missing or repeated Kite charge check on $name"
        }
        $observed=@(foreach($m in [regex]::Matches($log,"RELAY_ROLES step=(\w+) peer=$role red=(\w+) blue=(\w+) denied=(\d+)")){
            $m.Result('$1/$2/$3/$4')
        })
        if(($observed -join ',') -cne ($expected -join ',')){throw "Wrong role or denial sequence on $name. $observed"}
        $inventory=@()
        if($role -ne 'server'){
            $other=if($role -eq 'red'){'blue'}else{'red'}
            $inventory=@(foreach($m in [regex]::Matches($log,"RELAY_ROLES kit peer=$role role=(\d+) hp=(\d+) armor=(\d+) magazine=(\d+) backup=(\d+) observer=(\d+)")){
                $m.Result('$1/$2/$3/$4/$5/$6')
            })
            $expectedKits=@(for($i=0;$i -lt 9;$i++){
                $own=$orders[$role][$i]
                "$own/$($kits[$own])/$($orders[$other][$i])"
            })
            if(($inventory -join ',') -cne ($expectedKits -join ',')){throw "Wrong owner kit or observer role on $name. $inventory"}
        }
        $tools=@(if($ToolProof){Confirm-RelayTools $role $log})
        $result=[ordered]@{name=$name;peer=$role;steps=$observed;inventory=$inventory;tools=$tools}
        if($PrimeProof){$result.prime=@(Confirm-RelayPrime $role $log)}
        $result
    }
    if(($roles|Sort-Object) -join ',' -cne 'blue,red,server'){throw "Unexpected peer roles $roles"}
    $streams=@(Get-ChildItem -Path "$run\server\Saved\Stats" -Filter '*.jsonl' -File)
    if($streams.Count -ne 1){throw 'Expected a single server stats session'}
    $events=@(Get-Content -LiteralPath $streams[0].FullName | ForEach-Object {ConvertFrom-Json -InputObject $_})
    $joins=@($events|Where-Object event -eq 'participant.join')
    if(($joins.actor -join ',') -cne "$red,$blue" -or ($joins.value -join ',') -cne '0,1'){
        throw 'Expected one human on each team throughout the match'
    }
    $changes=@($events|Where-Object event -eq 'relay.role')
    $flags=@($events|Where-Object event -like 'objective.*')
    foreach($row in $events){
        if($row.map -ne $Map -or $row.session -ne $streams[0].BaseName -or
           $row.event -match '^(score\.|participant\.(leave|team)|round\.win)' -or
           ($row.event -eq 'relay.role' -and $row.actor -notin $red,$blue)){throw "Unexpected event in $Map at $($row.seq)"}
    }
    if($flags.Count -ne 4){throw "Expected two takes and two returns, got $($flags.Count)"}
    foreach($id in $red,$blue){
        $enemy=if($id -eq $red){1}else{0}
        $sequence=@($changes|Where-Object actor -eq $id)
        $moves=@($flags|Where-Object actor -eq $id)
        # Each real spawn announces its starting role. Exclude only those
        # leading zeroes. Any other extra selection, even a zero, is a bug.
        $pattern=if($id -eq $red){'^(?:0,)+1,2,3,4,5,6,7,8,0,5,0$'}else{'^(?:0,)+5,4,3,2,1,8,6,7,0,4,0$'}
        if($Engineer -and $id -eq $red){
            if($sequence[-1].value -ne 8){throw "Engineer selection missing"}
            $sequence=$sequence[0..($sequence.Count-2)]
        }
        if(($sequence.value -join ',') -notmatch $pattern){throw "Wrong selection history for $id. $($sequence.value)"}
        if(($moves.event -join ',') -cne 'objective.take,objective.return' -or ($moves.value -join ',') -cne "$enemy,$enemy" -or
            $sequence[-3].seq -ge $moves[0].seq -or $moves[1].seq -ge $sequence[-2].seq){
            throw "Flag possession did not bracket the refusal for $id"
        }
    }
    if((Get-FileHash -LiteralPath "$project\Binaries\Win64\UnrealEditor-ModArena.dll").Hash -ne $hash){throw 'Editor changed during proof'}
    [ordered]@{sha256=$hash;map=$Map;session=$streams[0].BaseName;port=$Port;red=$red;blue=$blue
        jitter=[bool]$Jitter;toolProof=[bool]$ToolProof;peers=$checks;changes=$changes;flags=$flags} | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath "$run\Report.json"
    if($PrimeProof){"PASS $Map. Both clients held and released a private Conc. The remote camera stayed clear. Both clients verified the public shell, fuse and cleanup under NullRHI."}
    if($ToolProof){"PASS $Map. Both clients treated and repaired with default and matching IDs. Only matched owner displays lit and both expired."}
    "PASS $Map. Both clients verified 17 stages, all nine roles, owner kits, observer roles, private and public models, Kite tap and hold, four refusals and recovery."
}

function Invoke-RelayRoles([string]$Map,[int]$Port){
    $run=(New-Item -ItemType Directory -Path "$folder\$Map").FullName
    $owned=[ordered]@{}
    $clock=[Diagnostics.Stopwatch]::StartNew()
    $reservation=[Net.Sockets.UdpClient]::new()
    try{
        $reservation.ExclusiveAddressUse=$true
        $reservation.Client.Bind([Net.IPEndPoint]::new([Net.IPAddress]::Loopback,$Port))
        $Port=$reservation.Client.LocalEndPoint.Port
        $reservation.Dispose()
        "Relay role proof for $Map on 127.0.0.1:$Port. Evidence $run"
        Start-RelayPeer server
        Wait-RelayPeer server "FRONT stage=Room mode=CTF arena=$Map"
        $bound=@(Get-NetUDPEndpoint -OwningProcess $owned.server.Id -LocalPort $Port -ErrorAction Stop)
        if($bound.Count -ne 1 -or $bound[0].LocalAddress -ne '127.0.0.1'){throw 'Expected a loopback-only server socket'}
        Start-RelayPeer first
        Wait-RelayPeer server 'RELAY_ROLES first connected'
        Start-RelayPeer second
        foreach($role in $owned.Keys){Wait-RelayPeer $role 'RELAY_ROLES passed'}
        Confirm-RelayRoles
    }catch{
        foreach($name in $owned.Keys){
            Write-Host "Recent events for $name"
            (Read-RelayPeer $name) -split '\r?\n' | Where-Object {$_ -match 'RELAY_ROLES|RELAY_TOOLS|RELAY_PRIME|ROOM dedicated|Error:|Warning:.*net|LogNet:.*(Join|Close)'} |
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
}

foreach($layout in $Maps){
    $canonical=if($layout -eq 'Sunlock'){'Sunlock'}else{'Cableworks'}
    Invoke-RelayRoles $canonical $Port
}
