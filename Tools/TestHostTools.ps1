#requires -Version 7.4
# One listen server and one independent guest. No public or LAN endpoints.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(60,300)][int]$TimeoutSeconds=145
)
$ErrorActionPreference='Stop'
$port=17882
$root=Split-Path $PSScriptRoot -Parent
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$binary="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $binary).Hash
if(Get-NetUDPEndpoint -LocalPort $port -ErrorAction SilentlyContinue){throw "UDP $port already occupied"}
$folder=(New-Item -ItemType Directory -Path "$root\Saved\HostToolsProof\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
Write-Output "Host controls proof $folder"
Write-Output "Module SHA-256 $sha"
$cases=@('Cobalt','Juniper')
$logs=@()
$procs=@()
$clock=[Diagnostics.Stopwatch]::StartNew()
try{
    for($i=0;$i -lt 2;++$i){
        $name=$cases[$i]
        $dir=(New-Item -ItemType Directory -Path "$folder\$name").FullName
        $log="$dir\Game.log"
        $logs+=$log
        $url=if($i){"127.0.0.1:$port"}else{
            '/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?BotSlots=0?Target=10?TimeLimit=600?Profile=Foundry?Front=Room?listen'
        }
        $opts=@("$root\ModArena.uproject",$url,'-game','-MULTIHOME=127.0.0.1','-nullrhi','-NoSteam','-unattended',
            '-nosound','-NoShaderCompile','-NoLiveCoding','-nop4','-NoSplash','-ExecCmds=t.MaxFPS 120',
            '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
            "-ini:GameUserSettings:[ModArena.Identity]:Display=$name,[ModArena.Identity]:Team=0,[ModArena.Identity]:Style=$($i+1)",
            '-HostToolsProof','-FORCELOGFLUSH',"-UserDir=$dir","-AbsLog=$log")
        if(!$i){$opts+=@("-port=$port",'-LocalSession','-ArenaStats',"-HostToolsSync=$folder")}
        $start=[Diagnostics.ProcessStartInfo]::new($exe)
        $start.WorkingDirectory=$root
        $start.UseShellExecute=$false
        $start.WindowStyle='Hidden'
        $start.CreateNoWindow=$true
        $start.RedirectStandardOutput=$true
        foreach($arg in $opts){$start.ArgumentList.Add($arg)}
        $p=[Diagnostics.Process]::Start($start)
        $procs+=$p
        $p.BeginOutputReadLine()
        if(!$i){
            do{
                if($p.HasExited -or $clock.Elapsed.TotalSeconds -gt 45){throw "Host failed to listen. See $log"}
                Start-Sleep -Milliseconds 350
                $bound=Get-NetUDPEndpoint -OwningProcess $p.Id -LocalPort $port -ErrorAction SilentlyContinue
            }while(!$bound)
            if($bound.LocalAddress -ne '127.0.0.1'){throw 'Expected a loopback-only bind'}
        }
    }
    # Pause host edits until the actual guest game log shows the previous
    # lobby or live world, independent of map load and replication latency.
    $gates='room-1','room-2','live-2','room-3','room-4','live-4'
    $index=0
    while($procs |Where-Object {!$_.HasExited}){
        if($index -lt $gates.Count -and (Test-Path -LiteralPath $logs[1])){
            $gate=$gates[$index]
            $phase,$n=$gate.Split('-')
            $marker=if($phase -eq 'room'){"HOSTTOOLS room=$n host=0 "}else{"HOSTTOOLS live room=$n host=0 "}
            if(Select-String -LiteralPath $logs[1] -SimpleMatch $marker -Quiet){
                New-Item -ItemType File -Path "$folder\$gate.ok"|Out-Null
                ++$index
                Write-Output "Guest confirmed $gate"
            }
        }
        for($i=0;$i -lt 2;++$i){
            if(!$procs[$i].HasExited){continue}
            if($procs[$i].ExitCode -or !(Select-String -LiteralPath $logs[$i] -SimpleMatch "HOSTTOOLS passed host=$(1-$i)" -Quiet)){
                if(Test-Path -LiteralPath $logs[$i]){
                    Select-String -LiteralPath $logs[$i] -Pattern 'HOSTTOOLS |Fatal error|LogTemp: Error:'|Select-Object -Last 5|ForEach-Object Line
                }
                throw "Early exit. See $($logs[$i])"
            }
        }
        if($clock.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "Timeout in $folder"}
        Start-Sleep -Milliseconds 180
    }
    if($index -ne $gates.Count){throw 'Incomplete guest proof'}
    $pairs=@{}
    for($i=0;$i -lt 2;++$i){
        $text=Get-Content -LiteralPath $logs[$i] -Raw
        $listen=1-$i
        if($procs[$i].ExitCode -or !$text.Contains("HOSTTOOLS passed host=$listen rooms=4 games=2") -or
           $text -match 'Fatal error|Ensure condition failed|LogTemp: Error:|ROOK skipped|HOSTTOOLS failed'){
            throw "Runtime error in $($logs[$i])"
        }
        foreach($r in 1..4){
            $bots=[int]($r -in 2,3)
            if($text -notmatch "HOSTTOOLS room=$r host=$listen owner=(\d+) guest=(\d+) bots=$bots clean"){
                throw "Room $r did not load correctly in $($logs[$i])"
            }
            $ids="$($Matches[1]),$($Matches[2])"
            if(!$i){$pairs[$r]=$ids}
            if($ids -ne $pairs[$r]){throw "Roster differs in room $r"}
            if($r -in 2,4){
                if(!$text.Contains("HOSTTOOLS countdown room=$r host=$listen ") -or
                   !$text.Contains("HOSTTOOLS live room=$r host=$listen bots=$bots cards=$bots snapshots=$bots hands=$bots")){
                    throw "Missing live game or equipment check in room $r"
                }
            }
        }
        $required=if($i){
            'Welcomed by server','HOSTTOOLS vote room=2','HOSTTOOLS vote room=4'
        }else{
            'HOSTTOOLS applied room=1 from=0 to=1','HOSTTOOLS applied room=3 from=1 to=0',
            'HOSTTOOLS confirmation kept party live','HOSTTOOLS confirmed return',
            'FRONT live DM players=2 opponents=1','FRONT live DM players=2 opponents=0'
        }
        foreach($marker in $required){if(!$text.Contains($marker)){throw "Missing $marker"}}
    }
    $server=Get-Content -LiteralPath $logs[0] -Raw
    $sessions=[regex]::Matches($server,'STATS session=([0-9a-fA-F]{32})')
    $files=@(Get-ChildItem -LiteralPath "$folder\Cobalt" -File -Recurse -Filter '*.jsonl')
    if($sessions.Count -ne 4 -or $files.Count -ne 4 -or [regex]::Matches($server,'STATS finished events=\d+ dropped=0').Count -ne 4){
        throw 'Expected four complete server sessions'
    }
    foreach($r in 1..4){
        $file=$files |Where-Object BaseName -eq $sessions[$r-1].Groups[1].Value
        $rows=@(Get-Content -LiteralPath $file.FullName|ConvertFrom-Json)
        $joins=@($rows|Where-Object event -eq participant.join)
        $last=$rows[-1]
        if($rows[0].event -ne 'round.open' -or $last.event -ne 'round.close' -or
           $joins.Count -ne 2 -or ($joins.actor -join ',') -ne $pairs[$r] -or
           'round.win' -in $rows.event){throw "Unexpected round or players in room $r"}
        if(($r -in 1,3 -and $last.ms -ne 0) -or ($r -in 2,4 -and $last.ms -lt 650)){
            throw "Unexpected elapsed time in room $r"
        }
    }
    if((Get-FileHash -LiteralPath $binary).Hash -ne $sha){throw 'Editor changed during run'}
    Write-Output "PASS two players, one live Rook bot, confirmed return to room, new vote and live DM without bots. $folder"
}finally{
    foreach($child in $procs){
        if(!$child.HasExited){$child.Kill($true);$null=$child.WaitForExit(5000)}
        $child.Dispose()
    }
}
