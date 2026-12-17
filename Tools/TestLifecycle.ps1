#requires -Version 7.4
# Run from a built editor project. This exercises normal replication and real
# disconnect detection with no in-game test actions or accelerated game time.
param(
    [string]$EngineRoot = "$HOME\Epic Games\UE_5.9",
    [string]$ServerBinary,
    [string]$ClientBinary,
    [switch]$SourceRelease59,
    [switch]$Review,
    [switch]$Render,
    [switch]$CaptureShop,
    [ValidateRange(0,65535)][int]$Port = 0,
    [ValidateRange(30,600)][int]$TimeoutSeconds = 150,
    [ValidateRange(0.1,5)][double]$ToleranceSeconds = 2
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
if ([bool]$ServerBinary -ne [bool]$ClientBinary -or ($SourceRelease59 -and !$ServerBinary)) {
    throw 'Provide both staged binaries or use the editor pair. SourceRelease59 requires a staged pair.'
}
if ($CaptureShop) {
    if ($ServerBinary) { throw 'Shop capture requires the editor build.' }
    $Render=$true
}
if ($Review -and $Render) { throw 'Choose an interactive review or an offscreen test.' }
$serverMods = $clientMods = "$root\Mods"
if ($ServerBinary) {
    $server = Get-Item -LiteralPath $ServerBinary
    $client = Get-Item -LiteralPath $ClientBinary
    if ($server.Name -ne 'ModArenaServer.exe' -or $client.Name -ne 'ModArena.exe' -or
        $server.Directory.Name -ne 'Win64' -or $client.Directory.Name -ne 'Win64') {
        throw 'Expected the inner Win64 release pair.'
    }
    $serverMods = Join-Path $server.Directory.Parent.Parent.FullName 'Mods'
    $clientMods = Join-Path $client.Directory.Parent.Parent.FullName 'Mods'
    $project = @()
} else {
    $project = @((Get-Item -LiteralPath "$root\ModArena.uproject").FullName)
    $server = $client = Get-Item -LiteralPath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
}
$plan = @(& "$PSScriptRoot\TestModsHost.ps1" -Config "$root\Mods\salt-host.json" -ModsRoot $serverMods -ClientModsRoot $clientMods)[0]
if ($plan.Arena -ne 'Saltworks' -or '-MULTIHOME=127.0.0.1' -notin $plan.HostOptions) { throw 'Expected a loopback Saltworks host.' }
$address = [Net.IPAddress]::Loopback
$owned = [ordered]@{}
$events = @(
    '',
    'phase=Lobby cause=Start serial=1 seconds=0',
    'phase=Buy cause=StartGame serial=2 seconds=20',
    'phase=Live cause=Timeout serial=3 seconds=80',
    'phase=Lobby cause=RosterLost serial=4 seconds=0',
    'phase=Buy cause=StartGame serial=5 seconds=20'
)

function Start-LifecyclePeer([string]$Role) {
    $log = Join-Path $directory "$Role.log"
    $start = [Diagnostics.ProcessStartInfo]::new()
    $start.FileName = if ($Role -eq 'server') { $server.FullName } else { $client.FullName }
    $start.WorkingDirectory = $root
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.WindowStyle = [Diagnostics.ProcessWindowStyle]::Hidden
    $start.Environment['TMP'] = $start.Environment['TEMP'] = "$root\Intermediate"
    if ($Role -eq 'server') {
        $options = @($plan.HostOptions | Where-Object { $_ -notlike '-port=*' }) + @("-port=$Port")
        if ($SourceRelease59) { $options += '-networkversionoverride=61469031' }
    } else {
        $options = @("127.0.0.1:$($Port)?ArenaRulesHash=$($plan.RulesHash)", '-game', '-MULTIHOME=127.0.0.1', "-UserDir=$directory\$Role")
    }
    if ($Role -eq 'client1' -and ($Review -or $Render)) {
        $options += @('-windowed','-ResX=1440','-ResY=810')
        if ($Render) { $options += @('-RenderOffscreen','-nosound') }
        else { $start.WindowStyle = [Diagnostics.ProcessWindowStyle]::Normal }
    } else {
        $options += @('-nullrhi', '-nosound', '-NoShaderCompile', '-ExecCmds=t.MaxFPS 60')
    }
    if ($CaptureShop -and $Role -eq 'server') { $options += '-ShopProof' }
    if ($CaptureShop -and $Role -eq 'client1') { $options += "-ShopCapture=$(Split-Path $directory -Leaf)" }
    foreach ($value in $project + $options + @(
        '-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-NoSteam', '-NoMessaging', '-NoSplash', '-unattended', '-nop4', '-NoLiveCoding', '-FORCELOGFLUSH', "-AbsLog=$log"
    )) { $start.ArgumentList.Add($value) }
    $process = [Diagnostics.Process]::Start($start)
    $owned[$Role] = @{Process=$process; Log=$log; Stopped=$false; Times=@{}}
    Write-Host "Started $Role (PID $($process.Id))"
}

function Stop-LifecyclePeer([string]$Role) {
    $peer = $owned[$Role]
    if ($peer.Stopped) { return }
    $process = $peer.Process
    if (!$process.HasExited) {
        try { $process.Kill() }
        catch { if (!$process.HasExited) { throw } }
        if (!$process.WaitForExit(10000)) { throw "Could not stop owned $Role PID $($process.Id)" }
    }
    $peer.Stopped = $true
    $process.Dispose()
}

function Read-LifecycleLog([string]$Path) {
    if (!(Test-Path -LiteralPath $Path)) { return '' }
    $stream = [IO.File]::Open($Path, 'Open', 'Read', [IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete)
    try {
        $reader = [IO.StreamReader]::new($stream)
        try { return $reader.ReadToEnd() } finally { $reader.Dispose() }
    } finally { $stream.Dispose() }
}

function Wait-LifecyclePhase([int]$Serial, [string[]]$Roles) {
    $clock = [Diagnostics.Stopwatch]::StartNew()
    do {
        $missing = @()
        foreach ($role in $Roles) {
            $peer = $owned[$role]
            if ($peer.Process.HasExited) {
                throw "$role exited with code $($peer.Process.ExitCode) waiting for $($events[$Serial])"
            }
            $text = Read-LifecycleLog $peer.Log
            if ($text -match '(?im)^.*(?:Fatal error|Ensure condition failed|Error: (?:FLOW|SESSION)|TravelFailure:|Failed to bind.*port).*?$') {
                throw "$role failed. $($Matches[0])"
            }
            $side = if ($role -eq 'server') { 'server' } else { 'client' }
            # A joining client may receive the current lobby immediately before
            # the new Buy. It must see Buy itself, and every subsequent phase.
            $first = switch ($role) { 'client2' {2} 'replacement' {5} default {1} }
            $previous = 0
            foreach ($line in [regex]::Matches($text, '(?m)^[^\r\n]*\bFLOW (?:server|client) phase=[^\r\n]*(?=\r?\n)')) {
                if ($line.Value -cnotmatch '\bFLOW (server|client) (phase=\w+ cause=\w+ serial=(\d+) seconds=\d+)(?:\.0+)?(?:\s|$)') {
                    throw "Malformed transition in $role. $($line.Value)"
                }
                $n = [int]$Matches[3]
                if ($Matches[1] -cne $side -or $n -lt 1 -or $n -gt $Serial -or $Matches[2] -cne $events[$n]) {
                    throw "Unexpected transition in $role while waiting for serial $Serial. $($line.Value)"
                }
                if (($previous -eq 0 -and $n -ne $first -and !($first -gt 1 -and $n -eq ($first-1))) -or
                    ($previous -gt 0 -and $n -ne ($previous+1))) {
                    throw "Out-of-order transition in $role after serial $previous. $($line.Value)"
                }
                $previous = $n
                if ($role -eq 'server' -and !$peer.Times.ContainsKey($n)) {
                    if ($line.Value -notmatch '^\[(\d{4}\.\d{2}\.\d{2}-\d{2}\.\d{2}\.\d{2}:\d{3})\]') {
                        throw "Missing Unreal server timestamp. $($line.Value)"
                    }
                    $peer.Times[$n] = [datetime]::ParseExact($Matches[1], 'yyyy.MM.dd-HH.mm.ss:fff', [cultureinfo]::InvariantCulture)
                }
            }
            if ($previous -ne $Serial) { $missing += $role }
            if ($role -eq 'server' -and $Serial -eq 1 -and
                $text -notmatch "Created socket for bind address: 127\.0\.0\.1:$Port\b") {
                $missing += "loopback socket $Port"
            }
        }
        if (!$missing.Count) {
            Write-Host "$($events[$Serial]) observed by $($Roles -join ', ')"
            return
        }
        Start-Sleep -Milliseconds 200
    } while ($clock.Elapsed.TotalSeconds -lt $TimeoutSeconds)
    throw "Timed out after $TimeoutSeconds s waiting for $($events[$Serial]) on $($missing -join ', ')"
}

function Wait-ShopFrame([int]$Index) {
    if (!$CaptureShop) { return }
    $path=Join-Path $directory ('Shop{0:D2}.png' -f $Index)
    $clock=[Diagnostics.Stopwatch]::StartNew()
    do {
        if ($owned.client1.Process.HasExited) { throw 'Shop client exited' }
        if ((Test-Path -LiteralPath $path) -and (Get-Item -LiteralPath $path).Length -gt 1000) { return }
        Start-Sleep -Milliseconds 100
    } while ($clock.Elapsed.TotalSeconds -lt 12)
    throw "Missing shop frame $Index"
}

# Ask Windows for an unused UDP endpoint unless an explicit port is requested.
# A per-port mutex also excludes a concurrent invocation during editor startup.
$reservation = [Net.Sockets.UdpClient]::new()
$lock = $null
$acquired = $false
try {
    $reservation.ExclusiveAddressUse = $true
    $reservation.Client.Bind([Net.IPEndPoint]::new($address,$Port))
    $Port = $reservation.Client.LocalEndPoint.Port
    $lock = [Threading.Mutex]::new($false,"Local\ModArenaLifecycle-$Port")
    try { $acquired = $lock.WaitOne(0) } catch [Threading.AbandonedMutexException] { $acquired = $true }
    if (!$acquired) { throw "Another lifecycle test is using UDP port $Port" }
    $directory = Join-Path $root "Saved\Lifecycle\$(Get-Date -Format yyyyMMdd-HHmmss)-$Port-$([guid]::NewGuid().ToString('N'))"
    New-Item -Path $directory -ItemType Directory -Force | Out-Null
    Write-Host "Loopback 127.0.0.1:$Port. Logs in $directory"
    $reservation.Dispose()
    Start-LifecyclePeer server
    Wait-LifecyclePhase 1 @('server')
    Start-LifecyclePeer client1
    Wait-LifecyclePhase 1 @('server','client1')
    Wait-ShopFrame 0
    Start-LifecyclePeer client2
    Wait-LifecyclePhase 2 @('server','client1','client2')
    if ($Review) {
        Write-Host 'Use 1, 2 or 3 to select a kit. Close the game to stop this practice session.'
        while (!$owned.client1.Process.WaitForExit(500)) {
            if ($owned.server.Process.HasExited -or $owned.client2.Process.HasExited) { throw 'A practice peer exited.' }
        }
        return
    }
    Wait-LifecyclePhase 3 @('server','client1','client2')
    $duration = ($owned.server.Times[3] - $owned.server.Times[2]).TotalSeconds
    if ([math]::Abs($duration-20) -gt $ToleranceSeconds) {
        throw "Server Buy lasted $duration s. Expected 20 s within $ToleranceSeconds s."
    }
    Wait-ShopFrame 21
    if ($CaptureShop -and (Read-LifecycleLog $owned.server.Log) -notmatch 'SHOP denied index=2 phase=Live kit=1 credits=0 armor=25') {
        throw 'Server did not reject the late change to Prism with Wave and 25 armor intact.'
    }
    Write-Host "Server Buy lasted $duration s. Disconnecting client2."
    Stop-LifecyclePeer client2
    Wait-LifecyclePhase 4 @('server','client1')
    Wait-ShopFrame 22
    Start-LifecyclePeer replacement
    Wait-LifecyclePhase 5 @('server','client1','replacement')
    Wait-ShopFrame 23
    if ($CaptureShop) {
        $snapshots=[regex]::Matches((Read-LifecycleLog $owned.client1.Log),'SHOP frame=(\d+) phase=(\w+) left=(\d+) kit=(\d+) credits=(\d+) armor=(\d+)')
        if ($snapshots.Count -ne 24) { throw 'Expected all 24 shop snapshots.' }
        foreach ($i in 1..20) {
            $purchase=if ($i -le 5) { 'kit=0 credits=4 armor=0' } elseif ($i -le 12) { 'kit=1 credits=2 armor=0' } else { 'kit=1 credits=0 armor=25' }
            if ($snapshots[$i].Value -ne "SHOP frame=$i phase=Buy left=$(21-$i) $purchase") { throw "Unexpected Buy state at $i" }
        }
        foreach($i in 0,21,22,23) {
            $phase=switch($i){21{'Live'} 23{'Buy'} default{'Lobby'}}
            $expected=if($i -eq 21){'kit=1 credits=0 armor=25'}else{'kit=0 credits=4 armor=0'}
            if($snapshots[$i].Value -notmatch "^SHOP frame=$i phase=$phase left=\d+ $expected$"){throw "Incomplete reset or carry at $i"}
        }
        if([regex]::Matches((Read-LifecycleLog $owned.server.Log),'SALT armor id=\d+ armor=25 credits=0\b').Count -ne 1){
            throw 'Expected one confirmed armor purchase'
        }
        Write-Host 'Verified all 20 Buy ticks, Wave and armor purchases, late Prism refusal and fresh shop.'
    }
    if ($Render -and (Read-LifecycleLog $owned.client1.Log) -notmatch 'LogD3D12RHI:.*(Adapter|device)') {
        throw 'The rendered client did not initialize D3D12.'
    }
    if ($CaptureShop) {
        Set-Content -LiteralPath "$directory\Shop.verified" -Value "24 samples including armor. Server Buy duration $duration s."
        Write-Output $directory
    }
    Write-Output "PASS. Lobby, Buy, Live, roster loss and replacement verified. Logs in $directory"
} catch {
    foreach ($role in $owned.Keys) {
        $path = $owned[$role].Log
        Write-Warning "$role log at $path"
        if (Test-Path -LiteralPath $path) {
            Select-String -LiteralPath $path -Pattern 'FLOW |SHOP |SESSION joined|Fatal error|Ensure condition failed|LogNet: (Error|Warning)|NetworkFailure' -ErrorAction SilentlyContinue |
                Select-Object -Last 10 | ForEach-Object { Write-Warning $_.Line }
        }
    }
    throw
} finally {
    $reservation.Dispose()
    $roles = @($owned.Keys)
    [array]::Reverse($roles)
    foreach ($role in $roles) {
        try { Stop-LifecyclePeer $role } catch { Write-Warning $_.Exception.Message }
    }
    if ($acquired) { $lock.ReleaseMutex() }
    if ($lock) { $lock.Dispose() }
}
