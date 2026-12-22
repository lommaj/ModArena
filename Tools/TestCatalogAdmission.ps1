#requires -Version 7.4
# Four real logins, in order, against one editor dedicated server. Keep both
# admitted clients connected to prove neither rejected attempt consumed a seat.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateSet('arena','salt','relay','circuit')][string]$Pack='salt',
    [ValidateRange(1024,65535)][int]$Port=19481,
    [ValidateRange(30,180)][int]$TimeoutSeconds=60
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$binary="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
if(!(Test-Path -LiteralPath $exe -PathType Leaf)){throw "Missing $exe"}
if(Get-NetUDPEndpoint -LocalPort $Port -ErrorAction SilentlyContinue){throw "UDP $Port is occupied"}
$Pack=$Pack.ToLowerInvariant()
$required=if($Pack -eq 'arena'){'ArenaEquipment'}else{"ArenaKit_$Pack"}
if($Pack -eq 'arena'){
    $version='1.2.0';$class='ArenaMode';$playlist='DM';$arena='Foundry';$other='salt'
}elseif($Pack -eq 'circuit'){
    $version='1.1.0';$class='CircuitMode';$playlist='DM';$arena='Foundry';$other='salt'
}elseif($Pack -eq 'relay'){
    $version='1.4.0';$class='RelayMode';$playlist='CTF';$arena='Sunlock';$other='salt'
}else{
    $version='1.8.0';$class='SaltRunMode';$playlist='SALTRUN';$arena='Saltworks';$other='relay'
}
$report=[ordered]@{result='incomplete';sha256=(Get-FileHash -LiteralPath $binary).Hash
    host="127.0.0.1:$Port";mode=$playlist;arena=$arena;pack=$Pack;cases=@()}
$dir=(New-Item -ItemType Directory -Path "$root\Saved\CatalogAdmission\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$children=[Collections.Generic.List[Diagnostics.Process]]::new()
$reason=if($Pack -eq 'arena'){'Equipment versions do not match. Install the same ModArena build as the host.'}
    else{"Requires $Pack kit $version. Install the host's version and rejoin."}
$room="FRONT stage=Room mode=$playlist arena=$arena"
$serverLog="$dir\Server\Game.log"
Write-Output "Catalog admission evidence in $dir"

function Start-CatalogPeer([string]$Name,[string]$Flag){
    $user=(New-Item -ItemType Directory -Path "$dir\$Name").FullName
    $url=if($Name -eq 'Server'){
        "/Engine/Maps/Entry?game=/Script/ModArena.$($class)?Arena=$($arena)?Mode=$($playlist)?Profile=Foundry?Front=Room"
    }else{$report.host}
    $options=@("$root\ModArena.uproject",$url,'-MULTIHOME=127.0.0.1','-unattended','-nullrhi','-NoSteam',
        '-NoMessaging','-DisablePlugins=ModelContextProtocol','-NoSplash','-nosound','-NoShaderCompile','-NoLiveCoding','-nop4','-FORCELOGFLUSH',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-CatalogAdmissionProof','-ExecCmds=t.MaxFPS 60',"-UserDir=$user","-AbsLog=$user\Game.log")
    if($Name -eq 'Server'){
        $options+=@('-server',"-port=$Port",'-HumansOnly','-ArenaMaxPlayers=2')
    }else{
        $options+=@('-game',"-ini:GameUserSettings:[ModArena.Identity]:Display=$Name")
        if($Flag){$options+=$Flag}
    }
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    foreach($option in $options){$start.ArgumentList.Add($option)}
    $child=[Diagnostics.Process]::Start($start)
    $children.Add($child)
    $child.BeginOutputReadLine()
    $child
}

function Read-CatalogLog($Process,[string]$Path){
    if($Process.HasExited){throw "Unexpected exit $($Process.ExitCode). See $Path"}
    if(!(Test-Path -LiteralPath $Path)){return ''}
    $text=[string](Get-Content -LiteralPath $Path -Raw)
    if($text -match 'Fatal error|Ensure condition failed|ROOM recovery timed out|OutdatedClient|OutdatedServer|NetChecksumMismatch|Error: (ROOM|SESSION|CATALOG)|FRONT live |ROOM dedicated countdown'){
        throw "Unexpected failure or match start. See $Path"
    }
    $text
}

# Compare the requests actually received by the server with the stock
# login. Do not count an ignored -StaleKit=relay switch as a successful test.
function Assert-CatalogLogins([string]$ServerText){
    $requests=[regex]::Matches($ServerText,'LogNet: Login request: ([^\r\n]+)')
    if($requests.Count -ne 4){throw "Expected four login requests. See $serverLog"}
    $samples=foreach($request in $requests){
        $fields=@{}
        foreach($option in [regex]::Matches($request.Groups[1].Value,'\?(ArenaEquipment|ArenaKit_\w+)=([^?\s]*)')){
            $key=$option.Groups[1].Value
            $value=$option.Groups[2].Value
            if($fields.ContainsKey($key) -or $value -notmatch '^[0-9a-f]{64}$'){throw "Invalid or duplicate $key in login"}
            $fields[$key]=$value
        }
        $fields
    }
    $stock=$samples[3]
    foreach($key in 'ArenaEquipment','ArenaKit_salt','ArenaKit_relay',$required){
        if(!$stock[$key]){throw "Missing stock digest $key"}
    }
    for($i=0;$i -lt 3;$i++){
        $expected=$stock.Clone()
        if($i -eq 0){$expected.Remove($required)}
        else{
            $key=if($i -eq 1){$required}else{"ArenaKit_$other"}
            $prefix=if($stock[$key][0] -eq '0'){'1'}else{'0'}
            $expected[$key]=$prefix+$stock[$key].Substring(1)
        }
        if($samples[$i].Count -ne $expected.Count){throw "Unexpected catalog size on login $($i+1)"}
        foreach($key in $expected.Keys){
            if($samples[$i][$key] -cne $expected[$key]){throw "Unexpected $key on login $($i+1)"}
        }
    }
    $report.stock=$stock
}

try{
    $server=Start-CatalogPeer Server
    $clock=[Diagnostics.Stopwatch]::StartNew()
    do{
        Start-Sleep -Milliseconds 300
        if($clock.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "Server not ready. See $serverLog"}
        $text=Read-CatalogLog $server $serverLog
        $bound=@(Get-NetUDPEndpoint -OwningProcess $server.Id -LocalPort $Port -ErrorAction SilentlyContinue)
    }until($bound.Count -and $text.Contains($room))
    if($bound.Count -ne 1 -or $bound[0].LocalAddress -ne '127.0.0.1'){throw 'Expected a loopback-only bind'}
    $cases=[ordered]@{Missing="-MissingKit=$Pack";Stale="-StaleKit=$Pack";Unused="-StaleKit=$other";Stock=''}
    $joined=0
    foreach($name in $cases.Keys){
        $reject=$name -in 'Missing','Stale'
        $result=if($reject){'rejected'}else{'accepted'}
        $offset=$text.Length
        $client=Start-CatalogPeer $name $cases[$name]
        $path="$dir\$name\Game.log"
        $clock.Restart()
        do{
            Start-Sleep -Milliseconds 250
            $text=Read-CatalogLog $server $serverLog
            $part=$text.Substring($offset)
            $guest=Read-CatalogLog $client $path
            if($clock.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "Timeout for $name. See $path and $serverLog"}
            if($part -match 'CATALOG_ADMIT ' -and !$part.Contains("CATALOG_ADMIT pack=$Pack result=$result")){
                throw "Wrong admission result for $name. See $serverLog"
            }
            if($reject){
                if($guest.Contains('Welcomed by server') -or $part -match 'Join succeeded:|SESSION joined'){
                    throw "Rejected guest $name received a seat"
                }
                $ready=$part.Contains("LogNet: PreLogin failure: $reason") -and
                    $guest.Contains("PendingConnectionFailure, ErrorString = $reason") -and
                    $guest.Contains("CATALOG_NOTICE $reason") -and $guest.Contains('ROOM recovered destination=Setup')
            }else{
                if($guest -match 'PendingConnectionFailure|LOCAL disconnect|CATALOG_NOTICE' -or $part.Contains('PreLogin failure:')){
                    throw "Unexpected refusal for $name. See $path"
                }
                $ready=$guest -match "Welcomed by server .*Game: /Script/ModArena\.$class" -and
                    $part.Contains("SESSION joined slot=$joined players=$($joined+1)") -and $part.Contains("LogNet: Join succeeded: $name")
            }
        }until($ready -and $part.Contains("CATALOG_ADMIT pack=$Pack result=$result"))
        $record=[ordered]@{client=$name;flag=$cases[$name];result=$result}
        if($reject){
            $record.notice=$reason
            $client.Kill($true)
            if(!$client.WaitForExit(5000)){throw "Could not stop $name"}
        }else{
            $record.slot=$joined++
            $record.port=(Get-NetUDPEndpoint -OwningProcess $client.Id -LocalAddress '127.0.0.1' -ErrorAction Stop).LocalPort
        }
        $report.cases+=$record
        Write-Output "$name $Pack kit $result"
    }
    $text=Read-CatalogLog $server $serverLog
    Assert-CatalogLogins $text
    foreach($marker in "CATALOG_ADMIT pack=$Pack result=rejected","CATALOG_ADMIT pack=$Pack result=accepted",
        'LogNet: PreLogin failure:','LogNet: Join succeeded:','SESSION joined slot='){
        if([regex]::Matches($text,[regex]::Escape($marker)).Count -ne 2){throw "Expected two instances of $marker"}
    }
    foreach($i in 2,3){
        $record=$report.cases[$i]
        $peer=$children[$i+1]
        $guest=Read-CatalogLog $peer "$dir\$($record.client)\Game.log"
        if($guest -match 'LOCAL disconnect|PendingConnectionFailure' -or
            !(Get-NetUDPEndpoint -OwningProcess $peer.Id -LocalPort $record.port -LocalAddress '127.0.0.1' -ErrorAction SilentlyContinue)){
            throw "Admitted client $($record.client) disconnected"
        }
    }
    if((Get-FileHash -LiteralPath $binary).Hash -ne $report.sha256){throw 'Editor module changed during the proof'}
    $report.result='passed'
}finally{
    for($i=$children.Count-1;$i -ge 0;$i--){
        $child=$children[$i]
        try{
            if(!$child.HasExited){$child.Kill($true);$null=$child.WaitForExit(5000)}
            if(!$child.HasExited){throw "PID $($child.Id) remained active"}
        }catch{
            Write-Warning $_
            $report.result='cleanup failed'
        }finally{$child.Dispose()}
    }
    $report|ConvertTo-Json -Depth 5|Set-Content -LiteralPath "$dir\report.json"
}
if($report.result -ne 'passed'){throw "Cleanup failed. Check $dir"}
Write-Output "PASS $Pack, missing and stale required kits refused with notices, unused stale and stock clients joined. See $dir\report.json"
