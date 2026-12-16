#requires -Version 7.4
# Run with a current editor build. This test checks actual replicated components
# and input on two clients. Pixel-level appearance needs a rendered review.
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(0,65535)][int]$Port=0,
    [ValidateRange(20,600)][int]$TimeoutSeconds=100
)
$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
$editor=(Get-Item -LiteralPath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe").FullName
$uproject=(Get-Item -LiteralPath "$project\ModArena.uproject").FullName
$run=Join-Path $project "Saved\Gear\$([guid]::NewGuid().ToString('N'))"
New-Item -Path $run -ItemType Directory -Force | Out-Null
$owned=[ordered]@{}
$clock=[Diagnostics.Stopwatch]::StartNew()

function Start-GearPeer([string]$Role){
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$editor
    $start.WorkingDirectory=$project
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.WindowStyle=[Diagnostics.ProcessWindowStyle]::Hidden
    $log=Join-Path $run "$Role.log"
    $start.Environment['TMP']=$start.Environment['TEMP']="$project\Intermediate"
    if($Role -eq 'server'){
        $argsList=@('/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Match?Mode=TDM?Profile=Foundry?TimeLimit=0','-server',"-port=$Port")
    }else{
        $argsList=@("127.0.0.1:$Port",'-game')
        if($Role -eq 'first'){$argsList+='-GearFirst'}
    }
    foreach($arg in @($uproject)+$argsList+@(
        '-GearProof','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False','-DisablePlugins=ModelContextProtocol','-nullrhi','-nosound','-unattended','-NoSteam','-NoShaderCompile',
        '-NoSplash','-NoLiveCoding','-MULTIHOME=127.0.0.1','-nop4','-ExecCmds=t.MaxFPS 60',
        "-UserDir=$run\$Role",'-FORCELOGFLUSH',"-AbsLog=$log"
    )){ $start.ArgumentList.Add($arg) }
    $process=[Diagnostics.Process]::Start($start)
    $owned[$Role]=@{Process=$process; Path=$log}
    Write-Host "Started $Role (PID $($process.Id))"
}

function Read-GearLog([string]$Path){
    if(!(Test-Path -LiteralPath $Path)){return ''}
    $stream=[IO.File]::Open($Path,'Open','Read',[IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete)
    try {
        $reader=[IO.StreamReader]::new($stream)
        try{return $reader.ReadToEnd()}finally{$reader.Dispose()}
    }finally{$stream.Dispose()}
}

function Wait-GearEvent([string]$Role,[string]$Pattern){
    while($clock.Elapsed.TotalSeconds -lt $TimeoutSeconds){
        $seen=$false
        foreach($key in $owned.Keys){
            $peer=$owned[$key]
            $contents=Read-GearLog $peer.Path
            if($contents -match '(?im)^.*(?:Fatal error|Ensure condition failed|Assertion failed|GEAR failed|TravelFailure:|Failed to bind.*port).*?$'){
                throw "$key failed. $($Matches[0])"
            }
            if($peer.Process.HasExited){throw "$key exited early. Code $($peer.Process.ExitCode)"}
            if($key -eq $Role -and $contents -match $Pattern){$seen=$true}
        }
        if($seen){return}
        Start-Sleep -Milliseconds 200
    }
    throw "Timed out waiting for $Role to log $Pattern"
}

$reservation=[Net.Sockets.UdpClient]::new()
try{
    $reservation.ExclusiveAddressUse=$true
    $reservation.Client.Bind([Net.IPEndPoint]::new([Net.IPAddress]::Loopback,$Port))
    $Port=$reservation.Client.LocalEndPoint.Port
    Write-Host "Loopback 127.0.0.1:$Port. Logs in $run"
    $reservation.Dispose()
    Start-GearPeer server
    Wait-GearEvent server 'FRONT stage=Match mode=TDM arena=PumpHouse'
    Start-GearPeer first
    Wait-GearEvent server 'GEAR first connected'
    Start-GearPeer second
    Wait-GearEvent server 'GEAR contention resolved'
    Wait-GearEvent first 'GEAR input direct wheel previous verified'
    Wait-GearEvent second 'GEAR public selection verified'
    Wait-GearEvent server 'GEAR switch accepted invalid rejected'
    Wait-GearEvent server 'GEAR refill verified'
    Wait-GearEvent second 'GEAR observer passed'
    Wait-GearEvent server 'GEAR server passed'
    Wait-GearEvent first 'GEAR owner passed'
    Write-Host 'Gear passed on server, owner and observer.'
    [pscustomobject]@{Passed=$true;Seconds=[Math]::Round($clock.Elapsed.TotalSeconds,2);Logs=$run}
}catch{
    foreach($key in $owned.Keys){
        Write-Host "Recent events from $key"
        (Read-GearLog $owned[$key].Path) -split '\r?\n' | Where-Object {$_ -match 'GEAR |FRONT |Error:|Warning:.*net|LogNet:.*(Join|Close)'} |
            Select-Object -Last 12 | ForEach-Object {Write-Host $_}
    }
    throw
}finally{
    $reservation.Dispose()
    foreach($peer in $owned.Values){
        $process=$peer.Process
        try{
            if(!$process.HasExited){
                $process.Kill()
                if(!$process.WaitForExit(10000)){Write-Warning "Failed to stop owned PID $($process.Id)"}
            }
        }catch{
            if(!$process.HasExited){Write-Warning "Error stopping PID $($process.Id). $_"}
        }finally{$process.Dispose()}
    }
}
