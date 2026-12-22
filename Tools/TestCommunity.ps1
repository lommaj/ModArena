#requires -Version 7.4
# Isolated editor clients. Only -LiveGitHub reads the three public release URLs.
[CmdletBinding()]
param([switch]$LiveGitHub,[string]$EngineRoot="$HOME\Epic Games\UE_5.9",[ValidateRange(20,300)][int]$TimeoutSeconds=120)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$editor=(Get-Item -LiteralPath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe").FullName
$dll=Get-Item -LiteralPath "$root\Binaries\Win64\UnrealEditor-ModArena.dll"
foreach($name in 'ArenaCommunityProof.cpp','ArenaLobbyProof.cpp'){
    if($dll.LastWriteTimeUtc -lt (Get-Item -LiteralPath "$root\Source\ModArena\$name").LastWriteTimeUtc){
        throw "Rebuild the editor first. $name is newer than the game module."
    }
}
$nonce=[guid]::NewGuid().ToString('N')
$saved=Join-Path $root 'Saved'
$proofRoot=Join-Path $saved 'CommunityProof'
$run=Join-Path $proofRoot $nonce
$fixture=Join-Path $root 'Mods\Fixtures\Drift.profile.json'
$base=Join-Path $root 'Mods\Foundry.ini'
$baseline=(Get-FileHash -LiteralPath $base).Hash
$expected=(Get-FileHash -LiteralPath $fixture).Hash
$installedHash=$expected
if($LiveGitHub){
    $lf=[IO.File]::ReadAllText($fixture).Replace("`r`n","`n")
    $installedHash=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes($lf)))
}
if(Test-Path -LiteralPath $run){throw 'Refusing to reuse a user directory.'}
foreach($folder in $saved,$proofRoot,$run,"$run\Saved","$run\Saved\CommunityMods"){
    if(!(Test-Path -LiteralPath $folder)){New-Item -ItemType Directory -Path $folder | Out-Null}
    $item=Get-Item -LiteralPath $folder -Force
    if(!$item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)){throw "Unsafe test path $folder"}
}
$copy=Join-Path $run 'Saved\CommunityMods\Drift.profile.json'
$sentinel=Join-Path $run 'Saved\CommunityMods\Proof.sentinel'
[IO.File]::WriteAllText($sentinel,$nonce,[Text.UTF8Encoding]::new($false))
Write-Output "Disposable profile and logs in $run"
$digests=@{}
foreach($scenario in 'Import','Drift','Upgrade','Rollback','Remove','Clean'){
    $log=Join-Path $run "$scenario.log"
    $s=[Diagnostics.ProcessStartInfo]::new($editor)
    $s.UseShellExecute=$false
    $s.CreateNoWindow=$true
    $s.WindowStyle='Hidden'
    $s.WorkingDirectory=$root
    $s.RedirectStandardOutput=$true
    foreach($arg in @("$root\ModArena.uproject",'/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup',
        '-game','-NoMessaging','-MULTIHOME=127.0.0.1','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False','-LobbyProof','-CommunityProof',"-ProofNonce=$nonce","-CommunityCase=$scenario","-UserDir=$run","-AbsLog=$log",
        '-nullrhi','-NoShaderCompile','-UseFixedTimeStep','-FPS=60','-NoLiveCoding','-NoSplash','-unattended','-nosound',
        '-nop4','-NoSteam','-DisablePlugins=ModelContextProtocol')){
        $s.ArgumentList.Add($arg)
    }
    if($LiveGitHub){$s.ArgumentList.Add('-CheckPublicGitHub')}
    if($scenario -eq 'Import' -and $LiveGitHub){
        $s.ArgumentList.Add('-ExecCmds=t.MaxFPS 60')
    }
    $child=[Diagnostics.Process]::Start($s)
    try{
        $child.BeginOutputReadLine()
        if(!$child.WaitForExit(1000*$TimeoutSeconds)){
            $child.Kill($true)
            $null=$child.WaitForExit(5000)
            throw "Timeout $scenario. See $log"
        }
        if($child.ExitCode){throw "Exit $($child.ExitCode). See $log"}
    }finally{$child.Dispose()}
    $t=Get-Content -Raw -LiteralPath $log
    if($t -notmatch "COMMUNITY passed case=$scenario" -or $t -match 'LogTemp: Error:|Fatal error:|Ensure condition failed|MOD rejected'){
        Select-String -Path $log -Pattern 'COMMUNITY |MOD rejected|Error:|Fatal error:|Ensure condition failed' |
            Select-Object -Last 10 | ForEach-Object Line
        throw "Failed $scenario. See $log"
    }
    if($scenario -eq 'Import'){
        $method=if($LiveGitHub){'downloaded'}else{'replayed'}
        if($t -notmatch "COMMUNITY $method Drift response, independent approval required" -or
           !(Test-Path -LiteralPath "$copy.pin")){throw 'Missing first installation evidence'}
        if($LiveGitHub -and ($t -notmatch 'COMMUNITY github status=404' -or $t -notmatch 'COMMUNITY github status=200')){
            throw 'Missing real public download or missing-file response'
        }
    }
    if($scenario -eq 'Remove' -and $t -notmatch 'COMMUNITY removed Drift via Mods'){throw 'UI removal missing'}
    if($scenario -eq 'Upgrade' -and $t -notmatch 'community_drift@1\.1\.0 rules='){throw 'Upgrade did not resolve'}
    if($scenario -notin 'Clean','Upgrade' -and $t -notmatch 'community_drift@1\.0\.0 rules='){throw 'Drift did not resolve'}
    $ids=switch($scenario){'Import'{'COMMUNITY_DRIFT'}'Drift'{'COMMUNITY_DRIFT'}'Upgrade'{'COMMUNITY_DRIFT'}'Rollback'{'COMMUNITY_DRIFT'}'Remove'{'COMMUNITY_DRIFT';'FOUNDRY'}'Clean'{'FOUNDRY'}}
    foreach($id in $ids){
        if($t -notmatch "COMMUNITY live id=$id .*?digest=([0-9a-f]{32})"){throw "$id missing in $scenario"}
        if($scenario -eq 'Upgrade'){$id='Upgraded'}
        if($digests.ContainsKey($id) -and $digests[$id] -ne $Matches[1]){throw "Different digest after restart for $id"}
        $digests[$id]=$Matches[1]
    }
    if([IO.File]::ReadAllText($sentinel) -cne $nonce -or (Get-FileHash -LiteralPath $base).Hash -ne $baseline -or
       (Get-FileHash -LiteralPath $fixture).Hash -ne $expected){throw 'Unexpected change to sentinel or built-in data'}
    if($scenario -in 'Import','Drift','Upgrade','Rollback'){
        if((Get-FileHash -LiteralPath $copy).Hash -ne $installedHash){throw 'Fixture changed while active'}
    }elseif(Test-Path -LiteralPath $copy){throw 'Removed fixture still present'}
    Select-String -LiteralPath $log -Pattern 'COMMUNITY github|COMMUNITY replayed|COMMUNITY live|COMMUNITY passed|COMMUNITY removed'|ForEach-Object Line
}
if(!$digests.Upgraded -or $digests.Upgraded -eq $digests.COMMUNITY_DRIFT){throw 'Upgrade must change gameplay'}
if($digests.FOUNDRY -eq $digests.COMMUNITY_DRIFT){throw 'Expected distinct profile digests'}
Write-Output 'Passed community profile travel, cancel, upgrade, relaunch, rollback and removal.'
