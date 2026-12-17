#requires -Version 7.4
# One listen server and one independent guest. No public or LAN endpoints.
[CmdletBinding()]
param(
    [switch]$Film,
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(60,300)][int]$TimeoutSeconds=145
)
$ErrorActionPreference='Stop'
$port=17884
$root=Split-Path $PSScriptRoot -Parent
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$binary="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash -LiteralPath $binary).Hash
if(Get-NetUDPEndpoint -LocalPort $port -ErrorAction SilentlyContinue){throw "UDP $port already occupied"}
$folder=(New-Item -ItemType Directory -Path "$root\Saved\ReturnVoteProof\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
Write-Output "Return vote proof $folder"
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
            '/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?BotSlots=1?Target=30?TimeLimit=600?Profile=Foundry?Front=Room?listen'
        }
        $opts=@("$root\ModArena.uproject",$url,'-game','-MULTIHOME=127.0.0.1','-nullrhi','-NoSteam','-unattended',
            '-nosound','-NoShaderCompile','-NoLiveCoding','-nop4','-NoSplash','-ExecCmds=t.MaxFPS 120',
            '-NoMessaging','-DisablePlugins=ModelContextProtocol',
            '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
            "-ini:GameUserSettings:[ModArena.Identity]:Display=$name,[ModArena.Identity]:Team=0,[ModArena.Identity]:Style=$($i+1)",
            '-ReturnVoteProof','-FORCELOGFLUSH',"-UserDir=$dir","-AbsLog=$log")
        if(!$i){$opts+=@("-port=$port",'-LocalSession','-ArenaStats')}
        if(!$i -and $Film){
            $opts=@($opts|Where-Object {$_ -notin '-nullrhi','-NoShaderCompile'})
            $opts+=@('-ReturnVoteFilm','-RenderOffscreen','-windowed','-ResX=1440','-ResY=810')
        }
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
    while($procs|Where-Object {!$_.HasExited}){
        foreach($p in $procs){
            if($p.HasExited -and $p.ExitCode){throw "Process exited with code $($p.ExitCode)"}
        }
        if($clock.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "Timeout in $folder"}
        foreach($log in $logs){
            if((Test-Path -LiteralPath $log) -and (Select-String -LiteralPath $log -Pattern 'BALLOT failed|LogTemp: Error:|Fatal error:|Ensure condition failed' -Quiet)){
                Select-String -LiteralPath $log -Pattern 'BALLOT |RETURN |LogTemp: Error:'|Select-Object -Last 7|ForEach-Object Line
                throw "Runtime error in $log"
            }
        }
        Start-Sleep -Milliseconds 280
    }
    for($i=0;$i -lt 2;++$i){
        $log=$logs[$i]
        $text=Get-Content -LiteralPath $log -Raw
        $listen=1-$i
        if($procs[$i].ExitCode -or !$text.Contains("BALLOT passed host=$listen rooms=2 starts=2") -or
           $text -match 'Fatal error|Ensure condition failed|LogTemp: Error:|BALLOT failed'){throw "Incomplete $log"}
        foreach($round in 1,2){
            if(!$text.Contains("BALLOT room=$round host=$listen cleared") -or
               !$text.Contains("BALLOT live room=$round host=$listen humans=2 bots=1")){throw "Match $round failed in $log"}
        }
        foreach($serial in 1,2,3){
            if(!$text.Contains("BALLOT active host=$listen serial=$serial time=")){throw "No ballot $serial in $log"}
        }
        if(!$text.Contains("BALLOT continued host=$listen serial=1 msg=Return vote expired.") -or
           !$text.Contains("BALLOT continued host=$listen serial=2 msg=Return vote declined.")){throw "Bad outcome in $log"}
        if(!$i){
            if([regex]::Matches($text,'RETURN opened').Count -ne 3 -or
               [regex]::Matches($text,'RETURN opened serial=[123] humans=2 seconds=15').Count -ne 3 -or
               [regex]::Matches($text,'TEAMAI hosted id=10001 slot=7 team=-1').Count -ne 2 -or
               $text -match 'RETURN yes serial=\d+ id=10001 ' -or
               [regex]::Matches($text,'RETURN yes').Count -ne 4 -or
               [regex]::Matches($text,'RETURN closed').Count -ne 3 -or
               !$text.Contains("RETURN closed serial=3 votes=2/2 result=Everyone agreed.")){
                throw "Invalid authoritative vote count in $log"
            }
            $start=[regex]::Match($text,'(?m)^\[([0-9.:-]+)\].*RETURN opened serial=1 ')
            $end=[regex]::Match($text,'(?m)^\[([0-9.:-]+)\].*RETURN closed serial=1 ')
            $times=foreach($marker in $start,$end){
                [datetime]::ParseExact($marker.Groups[1].Value,'yyyy.MM.dd-HH.mm.ss:fff',[Globalization.CultureInfo]::InvariantCulture)
            }
            $seconds=($times[1]-$times[0]).TotalSeconds
            if($seconds -lt 14.8 -or $seconds -gt 17){throw "Unexpected vote window $seconds"}
        }
    }
    if((Get-FileHash -LiteralPath $binary).Hash -ne $sha){throw 'Editor changed during run'}
    "PASS host, guest and one bot. Expired after $seconds seconds, declined once, returned once and started again. $folder"
}finally{
    foreach($child in $procs){
        if(!$child.HasExited){$child.Kill($true);$null=$child.WaitForExit(5000)}
        $child.Dispose()
    }
}
