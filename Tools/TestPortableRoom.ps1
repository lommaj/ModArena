#requires -Version 7.4
# Exercise an already installed offline pair. No build, import, tag or launcher edits.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Bundle,
    [Parameter(Mandatory)][ValidatePattern('^[a-f0-9]{64}$')][string]$ManifestSha256,
    [Parameter(Mandatory)][string]$PackageRoot
)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\ShippingWindow.ps1"
. "$PSScriptRoot\ShippingObjectives.ps1"
. "$PSScriptRoot\ShippingSaltRoute.ps1"
$Bundle=(Get-Item -LiteralPath $Bundle).FullName
$PackageRoot=(Get-Item -LiteralPath $PackageRoot).FullName
$zip="$PackageRoot\ModArena-Windows.zip"
$launcher="$Bundle\PortableHost.py"
if((Get-FileHash -LiteralPath "$Bundle\pair.json").Hash -ne $ManifestSha256){throw 'Untrusted pair manifest.'}
$pair=Get-Content -LiteralPath "$Bundle\pair.json" -Raw|ConvertFrom-Json
if((Get-FileHash -LiteralPath $launcher).Hash -ne $pair.files.'PortableHost.py' -or
   (Get-FileHash -LiteralPath $zip).Hash -ne $pair.client){throw 'Changed host launcher or Windows ZIP.'}
& "$PSScriptRoot\NewPortableClient.ps1" -PackageRoot $PackageRoot -VerifyOnly
if(!(Test-ShippingSaltTransfers $PackageRoot)){throw 'The portable trial requires the current Salt Run economy.'}
$python="$HOME\Epic Games\UE_5.9\Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
$room='modarena-portable-7777'
$job=$null
$container=$null

function Assert-PortableRoomFree {
    if(Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue){throw 'UDP 7777 occupied.'}
    $names=& wsl.exe -d ModArenaDocker -u root --exec docker --host unix:///var/run/docker.sock ps -a --format '{{.Names}}'
    if($LASTEXITCODE -or $room -in $names){throw 'Unable to verify the portable room name is free.'}
}
function Read-ShippingServer {
    if($job.State -ne 'Running' -or $container -cnotmatch '^[a-f0-9]{64}$'){throw 'No active portable launcher.'}
    $lines=& wsl.exe -d ModArenaDocker -u root --exec docker --host unix:///var/run/docker.sock logs $container 2>&1
    if($LASTEXITCODE){throw 'Cannot read portable room log.'}
    $text=$lines -join [Environment]::NewLine
    [IO.File]::WriteAllText("$($proof.Dir)\Server.log",$text)
    if($text -match 'PreLogin failure:|Fatal error|Ensure condition failed|Error: (ROOM|SESSION)|ROOM dedicated countdown canceled|Actor channel failed'){
        throw 'Unexpected network or server failure.'
    }
    $text
}
function Wait-PortableServer([string]$Pattern,[int]$Count=1){
    $until=(Get-Date).AddSeconds(40)
    do{
        Wait-ShippingStep $proof 300
        $text=Read-ShippingServer
        $seen=[regex]::Matches($text,$Pattern).Count
        if($seen -gt $Count -or (Get-Date) -gt $until){throw "Expected $Count x $Pattern, observed $seen."}
    }while($seen -ne $Count)
    $text
}
function Confirm-PortableClient($Client,[bool]$Online){
    if(!$Client.UI.Find()){throw "Missing window for $($Client.Name)."}
    $udp=@(Get-NetUDPEndpoint|Where-Object OwningProcess -eq $Client.UI.Game.Id)
    if(!$Online -and $udp.Count){throw 'Unexpected open client socket.'}
    if($Online){
        if($udp.Count -ne 1 -or $udp[0].LocalAddress -ne '127.0.0.1'){throw 'Expected a single loopback socket.'}
        $Client.Report.playPort=$udp[0].LocalPort
    }
}

Assert-PortableRoomFree
$proof=New-ShippingProof $PackageRoot PortableRoom -InstallPair
$proof.Report.manifest=$ManifestSha256
$proof.Report.image='modarena-offline:player-'+$pair.inputs.Substring(0,12)
$proof.Report.version=$pair.version
$proof.Report.mode='SALTRUN'
$proof.Report.saltTransfers=$true
$stop="$($proof.Dir)\stop.txt"
try{
    # Python runs the original transfer script. Raise Ctrl+C only inside that same
    # interpreter so no console event reaches an unrelated job or visible desktop.
    $job=Start-ThreadJob -ArgumentList $python,$launcher,$stop,$ManifestSha256,$zip -ScriptBlock {
        param($python,$launcher,$stop,$pin,$zip)
        $ErrorActionPreference='Stop'
        $watch=@'
import _thread, pathlib, runpy, sys, threading, time
stop = pathlib.Path(sys.argv.pop(1))
def shutdown():
    timeout = time.monotonic() + 600
    while not stop.exists() and time.monotonic() < timeout:
        time.sleep(0.25)
    _thread.interrupt_main()
threading.Thread(target=shutdown, daemon=True).start()
sys.argv.pop(0)
runpy.run_path(sys.argv[0], run_name="__main__")
'@
        & $python -I -B -c $watch $stop $launcher play --manifest-sha256 $pin --client $zip --distro ModArenaDocker --mode SALTRUN
        if($LASTEXITCODE){throw "Portable launcher exited $LASTEXITCODE."}
    }
    try{
        $until=(Get-Date).AddSeconds(250)
        while(!($job.Output -match 'Windows UDP 127\.0\.0\.1:7777 to ModArenaDocker 127\.0\.0\.1:7777')){
            if($job.State -notin 'Running','NotStarted' -or (Get-Date) -gt $until){throw 'Portable room did not become ready.'}
            Start-Sleep -Milliseconds 450
        }
        $started=@($job.Output|Where-Object {$_ -cmatch '^Started [0-9a-f]{64}$'})
        if($started.Count -ne 1){throw 'Expected one portable container ID.'}
        $container=$started[0].Substring(8)
        $proof.Report.container=$container
        $sockets=@(Get-NetUDPEndpoint -LocalPort 7777)
        if($sockets.Count -ne 1 -or $sockets[0].LocalAddress -ne '127.0.0.1'){throw 'Expected a private bridge.'}
        $rules=Get-ShippingRules SALTRUN
        $null=Wait-PortableServer $rules.stage
        $players=@((Start-ShippingClient $proof First),(Start-ShippingClient $proof Second))
        foreach($i in 0,1){
            $seat=$players[$i]
            Confirm-PortableClient $seat $false
            Send-ShippingKeys $proof $seat J,Enter
            $null=Wait-PortableServer 'LogNet: Join succeeded:' ($i+1)
            Wait-ShippingStep $proof 1500
            Confirm-PortableClient $seat $true
        }
        if($players[0].Report.playPort -eq $players[1].Report.playPort){throw 'Overlapping client ports.'}
        Send-ShippingKeys $proof $players[0] Enter
        $null=Wait-PortableServer 'ROOM dedicated ready id=\d+ value=1'
        Wait-ShippingStep $proof 3500
        if((Read-ShippingServer) -match 'ROOM dedicated countdown|FRONT live'){throw 'One vote started the room.'}
        Send-ShippingKeys $proof $players[1] Enter
        $null=Wait-PortableServer 'ROOM dedicated countdown players=2 ready=2 automatic=0 humansOnly=1'
        $live=Wait-PortableServer 'FRONT live SALTRUN players=2 opponents=0'
        $voters=@([regex]::Matches($live,'ROOM dedicated ready id=(\d+) value=1')|ForEach-Object {[int]$_.Groups[1].Value})
        if($voters.Count -ne 2 -or $voters[0] -eq $voters[1] -or $live -notmatch 'STATS session=([A-F0-9]{32})'){
            throw 'Missing votes or session ID.'
        }
        $session=$Matches[1]
        Wait-ShippingStep $proof 1500
        Invoke-ShippingObjective $proof $players 1 SALTRUN $rules $voters $session $container -Armor
        $travel='ROOM dedicated rematch players=2'
        $null=Wait-PortableServer $travel
        $null=Wait-PortableServer 'LogNet: Join succeeded:' 4
        Wait-ShippingStep $proof 3800
        $history=Read-ShippingServer
        $played,$fresh=$history -split $travel
        if($fresh -notmatch $rules.stage -or $fresh -notmatch 'SESSION joined slot=1 players=2' -or
           $fresh -match 'ROOM dedicated (ready|countdown)|FRONT live'){throw 'Did not restore two seats to waiting.'}
        $data=@(Get-ShippingEvents $container $session)
        $win=@($data|Where-Object event -eq round.win)
        # The rematch line announces travel. The old session flushes when
        # the next lobby actually opens, just before the new STATS session.
        if($win.Count -ne 1 -or $win[0].actor -ne $voters[0] -or $data[0].map -ne 'Saltworks' -or
           $fresh -notmatch "STATS finished events=$($data.Count) dropped=0\b"){throw 'Incomplete authoritative win stream.'}
        $data|ForEach-Object {$_|ConvertTo-Json -Compress}|Set-Content -LiteralPath "$($proof.Dir)\$session.jsonl"
        $record=[ordered]@{session=$session;winner='First';winnerId=$voters[0];opponentId=$voters[1];voters=$voters
            voterTeams=@(Get-ShippingSides $data $voters);winMs=$win[0].ms;saltTransfers=$true}
        Confirm-ShippingObjective $data $record SALTRUN $played -Armor
        $proof.Report.rounds=@($record)
        Confirm-ShippingSaltKeys $proof.Report
        $closes=[regex]::Matches($history,'UNetConnection::Close:').Count
        foreach($seat in $players){
            Confirm-PortableClient $seat $true
            Send-ShippingKeys $proof $seat Escape
            $closes++
            $null=Wait-PortableServer 'UNetConnection::Close:' $closes
            Wait-ShippingStep $proof 1800
            Confirm-PortableClient $seat $false
            Exit-ShippingSetup $proof $seat
        }
    }finally{
        [IO.File]::WriteAllText($stop,'stop')
        $null=Wait-Job -Job $job -Timeout 110
        if($job.State -in 'NotStarted','Running'){throw 'Portable launcher still active. Inspect the recorded container ID.'}
        try{Receive-ShippingBridge -Job $job|Set-Content -LiteralPath "$($proof.Dir)\Bridge.log"}
        finally{Remove-Job -Job $job}
    }
    Assert-PortableRoomFree
    $proof.Report.result='passed'
}finally{
    Close-ShippingProof $proof
}
"PASS imported offline image, two private Shipping clients, two Salt Run rounds, return, clean quit and host shutdown. $($proof.Dir)\report.json"
