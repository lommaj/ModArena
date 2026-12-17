#requires -Version 7.4
# Loopback editor proof. Two independent game processes vote in two fresh
# rooms. The first result advances only through the normal server timer.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(75,300)][int]$TimeoutSeconds=155
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $module).Hash
$port=17889
if(Get-NetUDPEndpoint -LocalPort $port -ErrorAction SilentlyContinue){throw "UDP $port is already occupied"}
$folder=(New-Item -ItemType Directory -Path "$root\Saved\DedicatedReplay\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
Write-Output "Dedicated replay evidence $folder"
Write-Output "Module SHA-256 $sha"
$roles=@('Server','Cobalt','Juniper')
$children=@()
$logs=@()
$clock=[Diagnostics.Stopwatch]::StartNew()
try{
    for($i=0;$i -lt 3;++$i){
        $role=$roles[$i]
        $dir=(New-Item -ItemType Directory -Path "$folder\$role").FullName
        $log="$dir\Game.log"
        $logs+=$log
        $url=if(!$i){
            '/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=Spillway?Mode=DM?Profile=Foundry?Target=1?TimeLimit=300?Switches=2?Front=Room'
        }else{"127.0.0.1:$port"}
        $options=@("$root\ModArena.uproject",$url,'-MULTIHOME=127.0.0.1','-nullrhi','-unattended','-NoSteam',
            '-nosound','-NoMessaging','-NoShaderCompile','-NoLiveCoding','-nop4','-NoSplash','-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
            '-ExecCmds=t.MaxFPS 120','-FORCELOGFLUSH','-DedicatedReplayProof',"-ReplayRole=$i","-ReplaySync=$folder",
            "-UserDir=$dir","-AbsLog=$log")
        if(!$i){$options+=@('-server','-HumansOnly','-ArenaMaxPlayers=2',"-port=$port")}
        else{$options+=@('-game',"-ini:GameUserSettings:[ModArena.Identity]:Display=$role")}
        $start=[Diagnostics.ProcessStartInfo]::new($exe)
        $start.WorkingDirectory=$root
        $start.UseShellExecute=$false
        $start.WindowStyle='Hidden'
        $start.CreateNoWindow=$true
        $start.RedirectStandardOutput=$true
        foreach($option in $options){$start.ArgumentList.Add($option)}
        if((Get-FileHash -LiteralPath $module).Hash -ne $sha){throw 'Editor changed during launch'}
        $proc=[Diagnostics.Process]::Start($start)
        $children+=$proc
        $proc.BeginOutputReadLine()
        if(!$i){
            do{
                if($proc.HasExited -or $clock.Elapsed.TotalSeconds -gt 45){throw "Server never bound UDP $port. See $log"}
                Start-Sleep -Milliseconds 350
                $endpoint=Get-NetUDPEndpoint -OwningProcess $proc.Id -LocalPort $port -ErrorAction SilentlyContinue
            }while(!$endpoint)
            if($endpoint.LocalAddress -ne '127.0.0.1'){throw "Expected loopback-only UDP $port"}
        }
    }
    # Each barrier records observations only. Votes come from the actual
    # Ready row, in reversed order after the server's automatic travel.
    $gates=@('zero-1','one-1','live-1','zero-2','one-2','live-2')
    $gate=0
    while($children|Where-Object {!$_.HasExited}){
        if($clock.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "Dedicated replay timed out. See $folder"}
        if($gate -lt $gates.Count){
            $name=$gates[$gate]
            $phase,$room=$name.Split('-')
            $all=$true
            for($i=0;$i -lt 3;++$i){
                if(!(Test-Path -LiteralPath $logs[$i]) -or
                   !(Select-String -LiteralPath $logs[$i] -SimpleMatch "REPLAY $phase room=$room role=$i " -Quiet)){
                    $all=$false
                    break
                }
            }
            if($all){
                New-Item -ItemType File -Path "$folder\$name.ok"|Out-Null
                Write-Output "All three processes confirmed $name"
                ++$gate
            }
        }
        for($i=0;$i -lt 3;++$i){
            if(!$children[$i].HasExited){continue}
            if($children[$i].ExitCode -or !(Select-String -LiteralPath $logs[$i] -SimpleMatch "REPLAY passed role=$i " -Quiet)){
                throw "Early exit for $($roles[$i]). See $($logs[$i])"
            }
        }
        Start-Sleep -Milliseconds 250
    }
    if($gate -ne $gates.Count){throw 'Not all observers reached the second live match'}
    $ids=@{}
    for($i=0;$i -lt 3;++$i){
        $text=Get-Content -LiteralPath $logs[$i] -Raw
        if($children[$i].ExitCode -or !$text.Contains("REPLAY passed role=$i rooms=2 starts=2 results=1") -or
           $text -match 'Fatal error|Ensure condition failed|LogTemp: Error:|REPLAY failed'){
            throw "Runtime failure. See $($logs[$i])"
        }
        foreach($room in 1,2){
            $roster=[regex]::Match($text,"REPLAY zero room=$room role=$i ids=(\d+),(\d+) clean")
            if(!$roster.Success -or $roster.Groups[1].Value -eq $roster.Groups[2].Value){throw "Invalid roster in $($logs[$i])"}
            $pair="$($roster.Groups[1].Value),$($roster.Groups[2].Value)"
            if(!$i){$ids[$room]=$pair}
            if($pair -ne $ids[$room] -or !$text.Contains("REPLAY one room=$room role=$i ids=$pair clean") -or
               !$text.Contains("REPLAY countdown room=$room role=$i ") -or
               !$text.Contains("REPLAY live room=$room role=$i ready=2 map=Spillway goal=1 clean")){
                throw "Inconsistent votes or room state in $($logs[$i])"
            }
            if($i -and !$text.Contains("REPLAY vote room=$room role=$i prior=$([int]($i -ne $room))")){
                throw "Missing explicit vote in $($logs[$i])"
            }
        }
        $winner,$victim=$ids[1].Split(',')
        if(!$text.Contains("REPLAY result room=1 role=$i winner=$winner victim=$victim frags=1,0 deaths=0,1")){
            throw "Mismatched final scores in $($logs[$i])"
        }
        if(!$i){
            $votes=[regex]::Matches($text,'ROOM dedicated ready id=(\d+) value=([01])')
            $nextA,$nextB=$ids[2].Split(',')
            $order=@($winner,$victim,$nextB,$nextA)
            if($votes.Count -ne 4){throw "Expected four fresh votes. See $($logs[$i])"}
            for($j=0;$j -lt 4;++$j){
                if($votes[$j].Groups[1].Value -ne $order[$j] -or $votes[$j].Groups[2].Value -ne '1'){throw 'Unexpected vote order'}
            }
            if([regex]::Matches($text,'ROOM dedicated countdown players=2 ready=2 automatic=0 humansOnly=1').Count -ne 2 -or
               [regex]::Matches($text,'ROOM dedicated rematch players=2').Count -ne 1 -or
               [regex]::Matches($text,'FRONT live DM players=2 opponents=0').Count -ne 2 -or
               $text.Contains('ROOM dedicated countdown canceled')){throw "Unexpected server transitions. See $($logs[$i])"}
        }
    }
    Write-Output 'PASS dedicated loopback, two players, four explicit votes, two live matches, matching results and clean rematch'
}catch{
    foreach($log in $logs){
        if(Test-Path -LiteralPath $log){
            Select-String -LiteralPath $log -Pattern 'REPLAY |ROOM dedicated |Fatal error|LogTemp: Error:|NetworkFailure' |
                Select-Object -Last 6 | ForEach-Object Line
        }
    }
    throw
}finally{
    foreach($child in $children){
        if(!$child.HasExited){$child.Kill($true);$null=$child.WaitForExit(3000)}
        $child.Dispose()
    }
}
