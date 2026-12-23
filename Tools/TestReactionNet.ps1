#requires -Version 7.4
# Run an authoritative match in a fresh process for each role. The observer
# has no pawn. Only the host injects damage. Validate every remote marker.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateSet('Both','Listen','Dedicated')][string]$HostKind='Both',
    [ValidateRange(1024,65534)][int]$Port=17946,
    [ValidateRange(45,600)][int]$TimeoutSeconds=220,
    [switch]$NoArenaReactions,
    [switch]$Render,
    [string]$CheckOnly
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$run=if($CheckOnly){(Resolve-Path -LiteralPath $CheckOnly).Path}else{
    (New-Item -ItemType Directory -Path "$root\Saved\ReactionNet\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
}
Write-Host "Reaction evidence in $run"
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $module).Hash
if(!$CheckOnly){$sha | Set-Content "$run/module.txt"}
function Test-ReactionMatch([string]$Kind,[int]$Socket){
    if(Get-NetUDPEndpoint -LocalPort $Socket -ErrorAction SilentlyContinue){throw "UDP $Socket already in use"}
    $roles=if($Kind -eq 'Listen'){'Listen','Guest','Observer'}else{'Dedicated','First','Guest','Observer'}
    $dir="$run\$Kind"
    if(!$CheckOnly){
        $processes=@{}
        $clock=[Diagnostics.Stopwatch]::StartNew()
        try{
            foreach($role in $roles){
                $local=(New-Item -ItemType Directory -Path "$dir\$role").FullName
                $start=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
                $start.WorkingDirectory=$root
                $start.UseShellExecute=$false
                $start.WindowStyle='Hidden'
                $start.CreateNoWindow=$true
                $start.RedirectStandardOutput=$true
                $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
                $start.Environment['TMP']=$start.Environment['TEMP']="$root\Intermediate"
                $url="127.0.0.1:$Socket"
                if($role -eq $Kind){
                    $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=Foundry?Mode=DM?Profile=Foundry?Front=Match?BotSlots=0?Practice=0?Target=1?TimeLimit=600"
                    if($Kind -eq 'Listen'){$url+='?listen'}
                }
                $mode=if($role -eq 'Dedicated'){'-server'}else{'-game'}
                $opts=@("$root\ModArena.uproject",$url,$mode,'-MULTIHOME=127.0.0.1','-NoSteam','-unattended','-NoMessaging',
                    '-NoTrace','-NoTraceServer','-NoSplash','-nosound','-NoLiveCoding','-nop4','-NoTeamBots','-HumansOnly',
                    '-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
                    '-ReactionStats','-ReactionProof','-PktLag=60','-PktLagVariance=15','-PktLoss=2','-ExecCmds=t.MaxFPS 120',
                    "-UserDir=$local","-AbsLog=$dir\$role.log",'-FORCELOGFLUSH')
                if($NoArenaReactions){$opts+='-NoArenaReactions'}
                if($role -eq $Kind){$opts+="-port=$Socket"}
                if($Render -and $role -ne 'Dedicated'){$opts+=@('-RenderOffscreen','-windowed','-ResX=1440','-ResY=810','-NoVSync')}
                else{$opts+=@('-nullrhi','-NoShaderCompile')}
                foreach($arg in $opts){$start.ArgumentList.Add($arg)}
                $p=[Diagnostics.Process]::Start($start)
                $processes[$role]=$p
                $p.BeginOutputReadLine()
                if($role -eq 'Observer'){break}
                $marker=switch($role){
                    'Dedicated' {'FRONT stage=Match'}
                    'Listen'    {'SESSION joined slot=0 players=1'}
                    'First'     {'SESSION joined slot=0 players=1'}
                    'Guest'     {'SESSION joined slot=1 players=2'}
                }
                do{
                    Start-Sleep -Milliseconds 300
                    if($clock.Elapsed.TotalSeconds -gt $TimeoutSeconds -or $p.HasExited -or $processes[$Kind].HasExited){throw "No $marker on $Kind during $role"}
                }until((Test-Path "$dir\$Kind.log") -and (Select-String -LiteralPath "$dir\$Kind.log" -SimpleMatch $marker -Quiet))
            }
            foreach($role in $roles){
                $p=$processes[$role]
                $ms=[math]::Max(1000,[int](1000*($TimeoutSeconds-$clock.Elapsed.TotalSeconds)))
                if(!$p.WaitForExit($ms) -or $p.ExitCode){throw "Timeout or abnormal exit in $Kind/$role"}
            }
        }finally{
            foreach($p in $processes.Values){
                if(!$p.HasExited){$p.Kill($true);$null=$p.WaitForExit(15000)}
                $p.Dispose()
            }
        }
        if((Get-FileHash $module).Hash -ne $sha){throw 'Editor module changed during test'}
    }
    $hostLog=Get-Content "$dir\$Kind.log" -Raw
    if($hostLog -notmatch 'REACTION result winner=(\d+) goal=1\b'){throw "Server did not finish $Kind"}
    $winner=$Matches[1]
    $marker='player=\d+ life=\d+ serial=\d+ region=[0-5]'
    $expected=@([regex]::Matches($hostLog,"REACTION expected ($marker)")|ForEach-Object {$_.Groups[1].Value}|Sort-Object)
    if($expected.Count -ne 24 -or ($expected|Select-Object -Unique).Count -ne 24 -or $hostLog -notmatch 'REACTION spectator unpossessed=1' -or
       @($expected|Where-Object {$_ -match '^player=10001 '}).Count -ne 8){throw "Incomplete host contacts in $Kind"}
    $severity='(?:100|[1-9]?\d)'
    $injury="leg=([01]),($severity),(\d+\.\d+) arm=([01]),($severity),(\d+\.\d+) distress=($severity),(\d+\.\d+)"
    $eventPattern="REACTION event ($marker) owner=(\d) visual=(\d) major=(\d) style=([0-8]) ($injury)\b"
    if(!$NoArenaReactions){
        $hostEvents=[regex]::Matches($hostLog,$eventPattern)
        $responses=@($hostEvents|ForEach-Object {"$($_.Groups[1].Value) style=$($_.Groups[5].Value) $($_.Groups[6].Value)"}|Sort-Object)
        foreach($sample in $hostEvents){
            $fields=$sample.Groups
            $region=[int]($fields[1].Value -split 'region=')[1]
            $side=if($region -in 2,3){7}else{10}
            if($region -gt 3 -or [int]$fields[$side].Value -ne $region%2 -or
               [int]$fields[$side+1].Value -lt 45 -or [int]$fields[13].Value -lt 45 -or
               [double]$fields[14].Value -le 0 -or $fields[$side+2].Value -ne $fields[14].Value){
                throw "Invalid authoritative injury on $Kind $($sample.Value)"
            }
        }
        $lives=@($hostEvents|Group-Object {($_.Groups[1].Value -split ' serial=')[0]})
        if($lives.Count -ne 6){throw "Expected two lives per target on $Kind"}
        foreach($life in $lives){
            $upper=@($life.Group|ForEach-Object {[math]::Floor([int]$_.Groups[5].Value/3)}|Sort-Object -Unique)
            if($life.Count -ne 4 -or $upper.Count -ne 3){throw "Missing upper reactions on $Kind $($life.Name)"}
        }
        $stances=@($hostEvents|Where-Object {$_.Groups[1].Value -match 'region=[23]$'}|
            ForEach-Object {[int]$_.Groups[5].Value%3}|Sort-Object -Unique)
        if($stances.Count -lt 2){throw "Uniform leg reactions on $Kind"}
    }
    foreach($role in $roles){
        $log=Get-Content "$dir\$role.log" -Raw
        if($log -notmatch "REACTION result winner=$winner goal=1\b"){throw "Wrong winner on $Kind/$role"}
        if($log -match 'Fatal error|Ensure condition failed|LogTemp: Error:|Assertion failed|TravelFailure:'){throw "$role runtime failure in $dir"}
        foreach($setting in 'PktLag set to 60','PktLagVariance set to 15','PktLoss set to 2'){
            if(!$log.Contains("LogNet: $setting")){throw "$role missing $setting"}
        }
        $events=[regex]::Matches($log,$eventPattern)
        if($events.Count -ne [regex]::Matches($log,'REACTION event ').Count){throw "Missing or invalid style or injury on $Kind/$role"}
        if($NoArenaReactions){
            if($events.Count){throw "Unexpected reactions in $role"}
        }else{
            $seen=@($events|ForEach-Object {$_.Groups[1].Value}|Sort-Object)
            if(!$seen.Count -or (Compare-Object $expected $seen)){throw "$role differs from authoritative 24 contacts ($($seen.Count) received)"}
            $actual=@($events|ForEach-Object {"$($_.Groups[1].Value) style=$($_.Groups[5].Value) $($_.Groups[6].Value)"}|Sort-Object)
            if(Compare-Object $responses $actual){throw "Replicated styles or injury markers differ from authority on $Kind/$role"}
            $ownerCount=0
            foreach($event in $events){
                $owner=[int]$event.Groups[2].Value
                $ownerCount+=$owner
                if($event.Groups[4].Value -ne '1' -or ($owner+[int]$event.Groups[3].Value) -ne [int]($role -ne 'Dedicated')){throw "$role invalid presentation $($event.Value)"}
            }
            if($ownerCount -ne $(if($role -in 'Observer','Dedicated'){0}else{8})){throw "Owner marker mismatch in $role"}
            $peaks=[regex]::Matches($log,'REACTION peak player=(\d+) guard=([\d.]+) knee=([\d.]+) collapse=([\d.]+)')
            if(@($peaks | ForEach-Object {$_.Groups[1].Value}|Sort-Object -Unique).Count -ne 3){throw "Missing player pose peaks in $Kind/$role"}
            foreach($peak in $peaks){
                if([double]$peak.Groups[2].Value -lt .1 -or [double]$peak.Groups[3].Value -ge .2 -or
                    [double]$peak.Groups[4].Value -ge .2){throw "$Kind/$role unexpected light-hit kneel/collapse $($peak.Value)"}
            }
        }
        $m=[regex]::Match($log,'ARENA_REACTION enabled=(\d) frames=(\d+) p95=([\d.]+) p99=([\d.]+) tick95=([\d.]+) tick99=([\d.]+) inBytes=(\d+) outBytes=(\d+) inPackets=(\d+) outPackets=(\d+) seconds=([\d.]+)')
        if(!$m.Success -or [int]$m.Groups[1].Value -ne [int](!$NoArenaReactions) -or [int]$m.Groups[2].Value -lt 80 -or
           [long]$m.Groups[7].Value -le 0 -or [long]$m.Groups[8].Value -le 0){throw "Invalid timing or traffic in $Kind/$role"}
        $launch=[regex]::Match($log,'(?im)LogInit: Command Line:[^\r\n]+').Value
        $rendered=$launch -match '(?i)\s-RenderOffscreen\b'
        if($rendered -eq ($launch -match '(?i)\s-nullrhi\b') -or
            (!$CheckOnly -and $rendered -ne ($Render -and $role -ne 'Dedicated'))){throw "Invalid rendering mode for $Kind/$role"}
        $row=[ordered]@{Host=$Kind;Role=$role;Render=$rendered;Events=$events.Count}
        $i=0
        foreach($key in 'Enabled','Frames','P95','P99','Tick95','Tick99','InBytes','OutBytes','InPackets','OutPackets','Seconds'){$row[$key]=$m.Groups[(++$i)].Value}
        [pscustomobject]$row
    }
}
$rows=@(
    if($HostKind -in 'Both','Listen'){Test-ReactionMatch Listen $Port}
    if($HostKind -in 'Both','Dedicated'){Test-ReactionMatch Dedicated ($Port+1)}
)
if(!$CheckOnly){$rows|Export-Csv "$run\summary.csv"}
$rows|Format-Table Host,Role,Enabled,Frames,P95,Tick95,OutBytes,Events
Write-Output "PASS $HostKind reaction net, $run"
