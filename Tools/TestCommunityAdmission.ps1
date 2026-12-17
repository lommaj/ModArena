#requires -Version 7.4
# Real direct logins on loopback. Each process sees a separate CommunityMods
# directory. No listing, explicit URL hash, profile download or user install.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidateRange(1024,65535)][int]$Port=17891,
    [ValidateRange(30,300)][int]$TimeoutSeconds=90,
    [switch]$Inherited,
    [switch]$CatalogPack,
    [switch]$ArtPack,
    [switch]$ResourcePack,
    [switch]$IntervalPack,
    [switch]$Recovery
)
$ErrorActionPreference='Stop'
if($IntervalPack){$ResourcePack=$true}
if($ResourcePack){$ArtPack=$true}
if($ArtPack){
    if($Recovery){throw 'Recovery proof requires the original API 2 recipe'}
    $CatalogPack=$true
}
if($Recovery -and !$CatalogPack){throw 'Use -Recovery with -CatalogPack'}
if($Inherited -and $CatalogPack){throw 'Choose either -Inherited or -CatalogPack'}
if($Inherited -and !$PSBoundParameters.ContainsKey('Port')){$Port=17892}
if($CatalogPack -and !$PSBoundParameters.ContainsKey('Port')){$Port=17894}
$root=Split-Path $PSScriptRoot -Parent
$editor=(Get-Item -LiteralPath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe").FullName
$binary="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$offerId=if($IntervalPack){'CadenceDuel'}elseif($ResourcePack){'TempoDuel'}elseif($ArtPack){'GlyphDuel'}elseif($CatalogPack){'CrestDuel'}else{'Drift'}
$fixture="$root\Mods\Fixtures\$offerId.profile.json"
$base="$root\Mods\Foundry.ini"
$report=[ordered]@{result='incomplete';host="127.0.0.1:$Port";module=(Get-FileHash -LiteralPath $binary).Hash
    fixture=(Get-FileHash -LiteralPath $fixture).Hash;foundry=(Get-FileHash -LiteralPath $base).Hash;cases=@()}
$mismatch=if($Inherited){'Open Mods for Glide@1.0.0. Retry.'}else{"Open Mods for $offerId@1.0.0. Retry."}
$unavailable='Community rules unavailable on this host.'
$body=[IO.File]::ReadAllText($fixture)
$recipe=$body|ConvertFrom-Json
if($recipe.id -cne $offerId -or $recipe.version -cne '1.0.0' -or $recipe.dependencies.Count -ne 1 -or
   $recipe.dependencies[0].id -cne 'Foundry' -or $recipe.dependencies[0].version -cne '1.0.0'){
    throw "Expected the $offerId 1.0.0 fixture with a Foundry 1.0.0 dependency"
}
if($CatalogPack){
    . "$PSScriptRoot\CommunityHost.ps1"
    if($recipe.api -ne (2+[int]$ArtPack.IsPresent+[int]$ResourcePack.IsPresent+[int]$IntervalPack.IsPresent) -or $recipe.catalog.version -cne 'arena@1' -or
       ($recipe.catalog.actions -join ',') -cne 'pulse,fan,burst'){throw "Unexpected $offerId catalog"}
    $report.chain="foundry@1.0.0 -> community_$($offerId.ToLowerInvariant())@1.0.0"
    $canonical=@('[Arena]','AirAccel=1.4','BotDelay=2.2','Fov=106','Friction=6','Goal=10','Gravity=2.05',
        'GroundAccel=11','JumpSpeed=690','Speed=950','Spray=2.25','CatalogMask=7','') -join [char]10
    if($ArtPack){
        $canonical+="CatalogArt=Beacon:59D9DA:183C7E1818183C00|Swell:89ACFF:000E1F393163FE7C|Flare:FFB862:18245A3C3C5A2418`n"
    }
    if($ResourcePack){$canonical+="CatalogResources=0:0|4:5|16:8`n"}
    if($IntervalPack){$canonical+="CatalogIntervals=700:920|850:1200|125:240`n"}
    $report.expectedRules=[Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::ASCII.GetBytes($canonical))).ToLowerInvariant()
}elseif($Inherited){
    # Every peer has exactly the same leaf. Glide contributes AirAccel and
    # attempts to set Speed, which must be overridden by Drift.
    $leaf=$body.Replace('"Foundry"','"Glide"')
    $glide='{"api":1,"id":"Glide","version":"1.0.0","author":"ModArena","rights":"Original numeric settings for local testing.","dependencies":[{"id":"Foundry","version":"1.0.0"}],"rules":{"AirAccel":1.9,"Speed":910}}'
    $other=$glide.Replace('"ModArena"','"OtherAuthor"')
    if($other -ceq $glide -or ($leaf|ConvertFrom-Json).dependencies[0].id -cne 'Glide'){throw 'Invalid inherited fixture'}
    $report.chain='foundry@1.0.0 -> community_glide@1.0.0 -> community_drift@1.0.0'
    $canonical=@('[Arena]','AirAccel=1.9','BotDelay=2.2','Fov=106','Friction=6','Goal=15','Gravity=1.55',
        'GroundAccel=11','JumpSpeed=690','Speed=970','Spray=2.25','') -join [char]10
    $report.expectedRules=[Convert]::ToHexString([Security.Cryptography.MD5]::HashData([Text.Encoding]::ASCII.GetBytes($canonical))).ToLowerInvariant()
}else{
    # Change only the recipe version, preserving all numeric literals.
    $pin=[regex]::new('(?m)^([ \t]*"version"\s*:\s*")1\.0\.0(")')
    $other=$pin.Replace($body,'${1}1.1.0${2}',1)
    $recipe=$other|ConvertFrom-Json
    if($recipe.version -cne '1.1.0' -or $recipe.dependencies[0].version -cne '1.0.0' -or
       $other.Replace('1.1.0','1.0.0') -cne $body){throw 'Invalid changed-version fixture'}
}
if(Get-NetUDPEndpoint -LocalPort $Port -ErrorAction SilentlyContinue){throw "UDP $Port is occupied"}
$suite="$root\Saved\CommunityAdmission"
foreach($path in "$root\Saved",$suite){
    if(!(Test-Path -LiteralPath $path)){New-Item -ItemType Directory -Path $path|Out-Null}
    $item=Get-Item -LiteralPath $path -Force
    if(!$item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)){throw "Unsafe test path $path"}
}
$dir=(New-Item -ItemType Directory -Path "$suite\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
Write-Output "Community admission evidence in $dir"

function Get-AdmissionPack([switch]$Alternate){
    # Exports exercise the actual review UI. Reuse the host receipt reader
    # and freeze just the initial recipe and matching receipt in memory.
    $recoverStock=$Recovery -and !$Alternate
    $exports=@(& "$PSScriptRoot\TestCatalogPack.ps1" -EngineRoot $EngineRoot -Export -Alternate:$Alternate -Recovery:$recoverStock -ArtPack:$ArtPack -ResourcePack:$ResourcePack -IntervalPack:$IntervalPack)
    if($exports.Count -ne 1 -or $exports[0] -isnot [string]){throw 'Expected one reviewed export directory'}
    $plan=Get-ArenaReceiptPlan $offerId $exports[0]
    $mask=if($Alternate -and !$ArtPack){11}else{7}
    $expected=if($IntervalPack -and $Alternate){$body.Replace('"primaryMs": 850','"primaryMs": 851')}elseif($ResourcePack -and $Alternate){$body.Replace('"charges": 4','"charges": 5')}elseif($ArtPack -and $Alternate){$body.Replace('183C7E1818183C00','183C7E1818183C01')}elseif($Alternate){$body.Replace('"burst"','"orbit"')}else{$body}
    $files=$plan.Files
    if(!$plan.Foundry -or $plan.Catalog -cne 'arena@1' -or $plan.CatalogMask -ne $mask -or
       $files.Count -ne (2+[int]$recoverStock) -or ($recoverStock -and !$files.ContainsKey('CrestDuel.profile.json.b')) -or
       !$files.ContainsKey("$offerId.profile.json") -or !$files.ContainsKey("$offerId.profile.json.pin") -or
       [Text.Encoding]::UTF8.GetString($files["$offerId.profile.json"]) -cne $expected){
        throw "Unexpected reviewed $offerId export for mask $mask"
    }
    return $plan
}

function Start-CommunityPeer([string]$Name,[ValidateSet('Stock','Other','Missing')][string]$Install,[string]$Profile){
    $user=(New-Item -ItemType Directory -Path "$dir\$Name").FullName
    $folder=(New-Item -ItemType Directory -Path "$user\Saved\CommunityMods").FullName
    $drift="$folder\Drift.profile.json"
    $file="$folder\$offerId.profile.json"
    $upgradeHash=$null
    $pinHash=$null
    if($CatalogPack){
        if($Install -ne 'Missing'){
            $plan=$packs[$Install]
            foreach($key in $plan.Files.Keys){
                [IO.File]::WriteAllBytes((Join-Path $folder $key),$plan.Files[$key])
            }
            if($Recovery -and $Install -eq 'Stock'){$upgradeHash=(Get-FileHash -LiteralPath "$file.b").Hash}
            $pinHash=(Get-FileHash -LiteralPath "$file.pin").Hash
        }
    }elseif($Inherited){
        [IO.File]::WriteAllText($drift,$leaf,[Text.UTF8Encoding]::new($false))
        $file="$folder\Glide.profile.json"
        if($Install -eq 'Stock'){[IO.File]::WriteAllText($file,$glide,[Text.UTF8Encoding]::new($false))}
    }elseif($Install -eq 'Stock'){[IO.File]::Copy($fixture,$file,$false)}
    if(!$CatalogPack -and $Install -eq 'Other'){[IO.File]::WriteAllText($file,$other,[Text.UTF8Encoding]::new($false))}
    $hash=if($Install -ne 'Missing'){(Get-FileHash -LiteralPath $file).Hash}
    $leafHash=if($Inherited){(Get-FileHash -LiteralPath $drift).Hash}
    $url=if($Profile){
        "/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Profile=$($Profile)?Mode=DM?Front=Room"
    }else{$report.host}
    $options=@("$root\ModArena.uproject",$url,'-MULTIHOME=127.0.0.1','-NoMessaging','-NoSteam','-nullrhi',
        '-unattended','-NoShaderCompile','-NoLiveCoding','-NoSplash','-nosound','-nop4','-FORCELOGFLUSH',
        '-DisablePlugins=ModelContextProtocol','-ExecCmds=t.MaxFPS 60',"-UserDir=$user","-AbsLog=$user\Game.log",
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False')
    if($Profile){
        $options+=@('-server',"-port=$Port",'-HumansOnly','-ArenaMaxPlayers=1')
    }else{
        if($IntervalPack){$options+='-IntervalLoginProof'}
        # CatalogAdmissionProof only exposes the message restored on Setup.
        $options+=@('-game',"-CommunityJoinProof=$offerId",'-CatalogAdmissionProof',"-ini:GameUserSettings:[ModArena.Identity]:Display=$Name")
    }
    $start=[Diagnostics.ProcessStartInfo]::new($editor)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    foreach($option in $options){$start.ArgumentList.Add($option)}
    $child=[Diagnostics.Process]::Start($start)
    $peer=[pscustomobject]@{Process=$child;Log="$user\Game.log";File=$file;Hash=$hash;Drift=$drift;LeafHash=$leafHash;PinHash=$pinHash;UpgradeHash=$upgradeHash}
    $peers.Add($peer)
    $child.BeginOutputReadLine()
    $peer
}

function Read-CommunityLog($Peer){
    if($Peer.Process.HasExited){throw "Unexpected exit $($Peer.Process.ExitCode). See $($Peer.Log)"}
    if(!(Test-Path -LiteralPath $Peer.Log)){return ''}
    $text=[string](Get-Content -LiteralPath $Peer.Log -Raw)
    if($text -match 'Fatal error|Ensure condition failed|LogTemp: Error:|OutdatedClient|OutdatedServer|NetChecksumMismatch|ROOM travel failed|FRONT live |ROOM dedicated countdown'){
        throw "Unexpected failure or automatic start. See $($Peer.Log)"
    }
    $text
}

function Stop-CommunityPeer($Peer){
    $child=$Peer.Process
    if(!$child.HasExited){$child.Kill($true);$null=$child.WaitForExit(8000)}
    if(!$child.HasExited){throw "Could not stop owned process $($child.Id)"}
    $child.Dispose()
    $null=$peers.Remove($Peer)
    $actual=if(Test-Path -LiteralPath $Peer.File){(Get-FileHash -LiteralPath $Peer.File).Hash}
    if($actual -cne $Peer.Hash){throw "Fixture changed in $($Peer.File)"}
    if($CatalogPack){
        $pinFile=$Peer.File+'.pin'
        $actualPin=if(Test-Path -LiteralPath $pinFile){(Get-FileHash -LiteralPath $pinFile).Hash}
        $count=@(Get-ChildItem -LiteralPath (Split-Path $Peer.File -Parent) -File -Force).Count
        $actualUpgrade=if(Test-Path -LiteralPath "$($Peer.File).b"){(Get-FileHash -LiteralPath "$($Peer.File).b").Hash}
        if($actualPin -cne $Peer.PinHash -or $actualUpgrade -cne $Peer.UpgradeHash -or
           $count -ne (2*[int][bool]$Peer.Hash+[int][bool]$Peer.UpgradeHash)){
            throw "Unexpected change to reviewed installation in $($Peer.File)"
        }
    }
    if($Inherited -and (Get-FileHash -LiteralPath $Peer.Drift).Hash -cne $Peer.LeafHash){throw "Leaf changed in $($Peer.Drift)"}
}

function Get-CommunityOffer([string]$Text,[string]$Install){
    $requests=[regex]::Matches($Text,'LogNet: Login request: ([^\r\n]+)')
    if(($Inherited -or $CatalogPack) -and !$requests.Count){throw 'Expected a recorded request to verify the login pin'}
    if(!$requests.Count){return} # Some builds omit the request line.
    if($requests.Count -ne 1){throw 'Unexpected number of requests for a single connection'}
    $fields=[regex]::Matches($requests[0].Groups[1].Value,'\?ArenaCommunity=([^?\s]*)')
    if($Install -eq 'Missing'){
        if($fields.Count){throw 'Client with an incomplete installation sent a community offer'}
        return
    }
    if($fields.Count -ne 1 -or $fields[0].Groups[1].Value -cnotmatch '^[a-f0-9]{64}$'){
        throw "Expected one valid $offerId offer in the login request"
    }
    $fields[0].Groups[1].Value
}

function Test-CommunityRoom([string]$Name,[string]$Profile,[string]$Install,[System.Collections.IDictionary]$Cases){
    if(Get-NetUDPEndpoint -LocalPort $Port -ErrorAction SilentlyContinue){throw "UDP $Port is occupied"}
    $server=Start-CommunityPeer $Name $Install $Profile
    $timer=[Diagnostics.Stopwatch]::StartNew()
    do{
        Start-Sleep -Milliseconds 300
        $text=Read-CommunityLog $server
        if($timer.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "Host timeout. See $($server.Log)"}
    }until($text.Contains("IpNetDriver listening on port $Port") -and $text.Contains('FRONT stage=Room mode=DM arena=PumpHouse'))
    $bound=@(Get-NetUDPEndpoint -OwningProcess $server.Process.Id -LocalPort $Port)
    if($bound.Count -ne 1 -or $bound[0].LocalAddress -ne '127.0.0.1'){throw "Unexpected bind for $Name"}
    if($Inherited -or $CatalogPack){
        if($Inherited){
            $report.driftSha256=$server.LeafHash
            $report.glideSha256=$server.Hash
        }else{
            $report.hostSha256=$server.Hash
            $report.hostPinSha256=$server.PinHash
        }
        $active=[regex]::Escape("MOD active $($report.chain) rules=")
        if($text -match 'MOD rejected' -or $text -notmatch "$active([a-f0-9]{32})\b"){
            throw "Host did not resolve the full dependency chain. See $($server.Log)"
        }
        $report.rules=$Matches[1]
        if($report.rules -ne $report.expectedRules){throw "Inherited rules or leaf override incorrect. See $($server.Log)"}
    }elseif($Install -eq 'Stock'){
        if($text -match 'MOD rejected' -or $text -notmatch 'MOD active foundry@1\.0\.0 -> community_drift@1\.0\.0 rules=([a-f0-9]{32})\b'){
            throw "Host did not load Drift. See $($server.Log)"
        }
        $report.rules=$Matches[1]
    }elseif($text -notmatch 'MOD active foundry@1\.0\.0 rules=[a-f0-9]{32}\b' -or
        (($text -match 'MOD rejected') -ne ($Profile -eq 'Community_Drift'))){
        throw "Expected the correct fallback or unmodified Foundry host. See $($server.Log)"
    }
    $joined=0
    foreach($case in $Cases.Keys){
        $variant=$Cases[$case]
        $reason=if($Name -eq 'UnavailableHost'){$unavailable}elseif($Install -eq 'Stock' -and $variant -ne 'Stock'){$mismatch}
        $expected=if($reason){'rejected'}else{'accepted'}
        $offset=$text.Length
        $client=Start-CommunityPeer $case $variant
        $timer.Restart()
        do{
            Start-Sleep -Milliseconds 250
            $text=Read-CommunityLog $server
            $part=$text.Substring($offset)
            $guest=Read-CommunityLog $client
            if($timer.Elapsed.TotalSeconds -gt $TimeoutSeconds){throw "Timeout for $case. See $($client.Log) and $($server.Log)"}
            if($part -match 'COMMUNITY_ADMIT result=(accepted|rejected)' -and $Matches[1] -ne $expected){
                throw "Unexpected admission for $case. See $($server.Log)"
            }
            if($reason){
                if($guest.Contains('Welcomed by server') -or $part -match 'Join succeeded:|SESSION joined'){throw "$case obtained a seat"}
                $ready=$part.Contains("LogNet: PreLogin failure: $reason") -and
                    $guest.Contains("PendingConnectionFailure, ErrorString = $reason") -and
                    $guest.Contains("CATALOG_NOTICE $reason") -and $guest.Contains('ROOM recovered destination=Setup')
            }else{
                if($guest -match 'PendingConnectionFailure|LOCAL disconnect|CATALOG_NOTICE' -or $part.Contains('PreLogin failure:')){
                    throw "Unexpected refusal for $case. See $($client.Log)"
                }
                $ready=$guest -match 'Welcomed by server .*Game: /Script/ModArena\.ArenaMode' -and
                    $guest.Contains('SESSION geometry PumpHouse targets=0') -and $part.Contains('SESSION joined slot=0 players=1') -and
                    $part.Contains("LogNet: Join succeeded: $case")
                if($IntervalPack){
                    if($guest.Contains('PACK peer') -and !$guest.Contains('PACK peer mask=7 starter=700:920 fan=850:1200 burst=125:240 prediction=700:920')){
                        throw "Wrong replicated intervals in $($client.Log)"
                    }
                    $ready=$ready -and $guest.Contains('PACK peer mask=7 starter=700:920 fan=850:1200 burst=125:240 prediction=700:920')
                }
            }
        }until($ready -and $part.Contains("COMMUNITY_ADMIT result=$expected"))
        if(!$reason){
            ++$joined
            $sockets=@(Get-NetUDPEndpoint -OwningProcess $client.Process.Id -LocalAddress '127.0.0.1')
            if(!$sockets.Count){throw "No loopback connection for $case"}
        }
        $offer=Get-CommunityOffer $part $variant
        $record=[ordered]@{server=$Name;client=$case;install=$variant;offer=$offer;result=$expected;notice=$reason}
        if($Inherited){
            $record.driftSha256=$client.LeafHash
            $record.glideSha256=$client.Hash
            if($client.LeafHash -cne $server.LeafHash -or (($client.Hash -ceq $server.Hash) -ne ($variant -eq 'Stock'))){
                throw "Unexpected Drift or Glide bytes on $case"
            }
        }else{$record.sha256=$client.Hash}
        if($CatalogPack){
            $record.pinSha256=$client.PinHash
            $record.mask=if($variant -ne 'Missing'){$packs[$variant].CatalogMask}
            if(($client.Hash -ceq $server.Hash) -ne ($variant -eq 'Stock') -or
               ($client.PinHash -ceq $server.PinHash) -ne ($variant -eq 'Stock')){
                throw "Unexpected $offerId recipe or pin on $case"
            }
        }
        $report.cases+=$record
        Write-Output "$Name / $case $expected"
        Stop-CommunityPeer $client
    }
    $text=Read-CommunityLog $server
    if([regex]::Matches($text,'COMMUNITY_ADMIT result=').Count -ne $Cases.Count -or
       [regex]::Matches($text,'LogNet: PreLogin failure:').Count -ne ($Cases.Count-$joined) -or
       [regex]::Matches($text,'LogNet: Join succeeded:').Count -ne $joined -or
       [regex]::Matches($text,'SESSION joined slot=').Count -ne $joined){
        throw "Unexpected server admission counts. See $($server.Log)"
    }
    Stop-CommunityPeer $server
}

$peers=[Collections.Generic.List[object]]::new()
try{
    # The successful login must still get the only seat after both denials.
    if($CatalogPack){
        $report.recovery=[bool]$Recovery
        $packs=@{Stock=Get-AdmissionPack;Other=Get-AdmissionPack -Alternate}
        if($packs.Stock.Receipt -ceq $packs.Other.Receipt){throw 'Expected different catalog receipts'}
        if($IntervalPack){
            Test-CommunityRoom CadenceHost Community_CadenceDuel Stock ([ordered]@{Missing='Missing';WrongDelay='Other';Matching='Stock'})
        }elseif($ResourcePack){
            Test-CommunityRoom TempoHost Community_TempoDuel Stock ([ordered]@{Missing='Missing';WrongCharge='Other';Matching='Stock'})
        }elseif($ArtPack){
            Test-CommunityRoom GlyphHost Community_GlyphDuel Stock ([ordered]@{Missing='Missing';WrongPixel='Other';Matching='Stock'})
        }else{
            Test-CommunityRoom CrestHost Community_CrestDuel Stock ([ordered]@{Missing='Missing';WrongSelection='Other';Matching='Stock'})
        }
        $missing,$wrong,$stock=$report.cases
        if($missing.offer -or !$wrong.offer -or !$stock.offer -or $wrong.offer -ceq $stock.offer){
            throw 'Expected distinct login pins for two selections at the same recipe version'
        }
    }elseif($Inherited){
        Test-CommunityRoom DriftHost Community_Drift Stock ([ordered]@{MissingGlide='Missing';WrongAuthor='Other';Matching='Stock'})
        $missing,$wrong,$stock=$report.cases
        if($missing.offer -or !$wrong.offer -or !$stock.offer -or $wrong.offer -ceq $stock.offer){
            throw 'Expected distinct login pins for identical rules with different parent authors'
        }
    }else{
        Test-CommunityRoom DriftHost Community_Drift Stock ([ordered]@{Missing='Missing';WrongVersion='Other';Matching='Stock'})
        Test-CommunityRoom UnavailableHost Community_Drift Missing ([ordered]@{NoRecipe='Missing'})
        Test-CommunityRoom BaseHost Foundry Missing ([ordered]@{BaseGuest='Stock'})
        $wrong,$stock,$plain=$report.cases[1,2,4]
        if(($wrong.offer -and $stock.offer -and $wrong.offer -ceq $stock.offer) -or
           ($plain.offer -and $stock.offer -and $plain.offer -cne $stock.offer)){throw 'Unexpected version-specific login digests'}
    }
    if($report.module -ne (Get-FileHash -LiteralPath $binary).Hash -or $report.fixture -ne (Get-FileHash -LiteralPath $fixture).Hash -or
       $report.foundry -ne (Get-FileHash -LiteralPath $base).Hash){throw 'Editor or source profiles changed during proof'}
    $report.result='passed'
}finally{
    foreach($peer in $peers.ToArray()){
        try{Stop-CommunityPeer $peer}catch{Write-Warning $_;$report.result='cleanup failed'}
    }
    $report|ConvertTo-Json -Depth 5|Set-Content -LiteralPath "$dir\report.json"
}
if($report.result -ne 'passed'){throw "Cleanup failed. See $dir"}
if($CatalogPack){
    Write-Output "PASS $offerId reviewed catalog, missing, changed catalog and matching admission. See $dir\report.json"
}elseif($Inherited){
    Write-Output "PASS Drift inherited rules, missing Glide, changed Glide author and matching chain. See $dir\report.json"
}else{
    Write-Output "PASS Drift matching, missing, wrong-version, missing-host and base-room admission. See $dir\report.json"
}
