#requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateSet('Sunlock','Cableworks','2Fort','FacingWorlds','Foundry','PumpHouse','Spillway')][string[]]$Map=@('Sunlock','Cableworks','Foundry'),
    [ValidateSet('CTF','Defense','TDM','Routes')][string[]]$Scenario=@('CTF','Defense','TDM'),
    [ValidateSet('Foundry','Orbit')][string]$Profile='Foundry',
    [ValidateRange(30,600)][int]$TimeoutSeconds=120
)
$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$editor=Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
if(!(Test-Path -LiteralPath $editor)){throw "Missing editor at $editor"}
$report=(New-Item -ItemType Directory -Path "$project\Saved\TeamBots\$(Get-Date -Format 'yyyyMMdd-HHmmss')-$PID").FullName
Write-Output "Team bot logs and local stats in $report"
$failed=0
foreach($layout in $Map){
    foreach($test in $Scenario){
        $folder=(New-Item -ItemType Directory -Path "$report\$layout-$test").FullName
        $log="$folder\Game.log"
        $mode=if($test -in 'Defense','Routes'){'CTF'}else{$test}
        $flag=if($test -eq 'Defense'){'-TeamBotDefense'}else{'-TeamBotTest'}
        $url="/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=$($layout)?Mode=$($mode)?Profile=$Profile"
        $start=[Diagnostics.ProcessStartInfo]::new()
        $start.FileName=$editor
        $start.WorkingDirectory=$project
        $start.WindowStyle='Hidden'
        $start.UseShellExecute=$false
        $start.CreateNoWindow=$true
        $start.RedirectStandardOutput=$true
        $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
        foreach($arg in @("$project\ModArena.uproject",$url,'-game','-nullrhi','-nosound','-NoSplash','-NoShaderCompile','-NoLiveCoding',
                '-NoSteam','-NoMessaging','-MULTIHOME=127.0.0.1','-DisablePlugins=ModelContextProtocol',
                '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
                '-unattended','-nop4','-UseFixedTimeStep','-FPS=60','-ArenaStats',$flag,"-UserDir=$folder","-AbsLog=$log")){
            $start.ArgumentList.Add($arg)
        }
        if($test -eq 'Routes') {
            if($layout -notin 'Sunlock','Cableworks','2Fort'){throw 'Routes requires a fortress layout'}
            $start.ArgumentList.Add('-FortressRoutes')
        }
        try {
            $process=[Diagnostics.Process]::Start($start)
            try {
                $process.BeginOutputReadLine()
                if(!$process.WaitForExit($TimeoutSeconds*1000)){
                    $process.Kill()
                    throw 'Timed out'
                }
                if($process.ExitCode -ne 0){throw "Exit $($process.ExitCode)"}
            } finally {$process.Dispose()}
            $contents=Get-Content -LiteralPath $log -Raw
            if(!$contents.Contains("TEAMAI result map=$layout mode=$mode") -or !$contents.Contains('TEAMAI test complete') -or
               $contents -match 'Error: TEAMAI|Fatal error|Ensure condition failed|MOD rejected|STATS finished events=\d+ dropped=[1-9]'){
                throw 'Runtime validation failed'
            }
            $files=@(Get-ChildItem -LiteralPath $folder -Recurse -Filter '*.jsonl' -File)
            if($files.Count -ne 1){throw "Expected one isolated stats file, found $($files.Count)"}
            $events=Get-Content -LiteralPath $files[0].FullName | ForEach-Object {ConvertFrom-Json -InputObject $_}
            $required=switch($test){
                'Routes' {
                    if(!$contents.Contains('crossings=8 falls=2 score=4-4') -or @($events | Where-Object event -eq 'objective.capture').Count -ne 8){throw 'Incomplete crossings'}
                    $pairs=[regex]::Matches($contents,'TEAMAI crossing team=(\d) start=(\d) route=(\d) seconds=([\d.]+)')
                    if($pairs.Count -ne 8){throw 'Missing direction timings'}
                    for($i=0;$i -lt 8;$i+=2){
                        $red=$pairs[$i].Groups
                        $blue=$pairs[$i+1].Groups
                        if($red[1].Value -ne '0' -or $blue[1].Value -ne '1' -or [int]$red[2].Value -ne $i/2 -or $red[2].Value -ne $blue[2].Value -or $red[3].Value -ne $blue[3].Value){throw 'Route mismatch'}
                        if([math]::Abs([double]$red[4].Value-[double]$blue[4].Value) -gt 0.25){throw 'Side times differ by over a quarter second'}
                        Write-Host "$layout $Profile start $($red[2].Value) $($red[4].Value) vs $($blue[4].Value) seconds"
                    }
                    @('objective.take','objective.capture','score.team')
                }
                'CTF' {@('objective.take','objective.capture','score.team')}
                'Defense' {@('objective.take','objective.drop','objective.return','score.frags','score.deaths')}
                'TDM' {@('score.frags','score.team','score.deaths')}
            }
            foreach($name in $required){
                if($name -notin $events.event){throw "Missing stats event $name"}
            }
            if($test -eq 'CTF' -and !($events | Where-Object {$_.event -eq 'objective.capture' -and $_.actor -eq 10001})){
                throw 'Courier did not capture'
            }
            if($test -eq 'Defense' -and !($events | Where-Object {$_.event -eq 'objective.return' -and $_.actor -eq 10002})){
                throw 'Defender did not return the flag'
            }
            Select-String -Pattern 'TEAMAI result' -LiteralPath $log | ForEach-Object Line
        } catch {
            ++$failed
            Write-Warning "$layout $test failed. $($_.Exception.Message) See $log"
        }
    }
}
if($failed){throw "$failed bot scenario(s) failed. See $report"}
