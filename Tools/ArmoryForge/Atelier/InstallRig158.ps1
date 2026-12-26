#requires -Version 7.4
# Stage by default. After review, run with -UseVerified -Install to promote this rig's packages.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Stage,
    [ValidateSet('Pulse158','Glacier158','Prism158','Arc158','Eclipse158','Flux158','Vortex158','Comet158','Vault158','Wisp158','Chorus158','Knot158','Wrench158','Injector158','Mender158','RailPistol158','Swift158','Bastion158','Kite158','Weaver158','Incendiary158','Surge158','Rime158','CrewConc158','Grapple158','CrewNapalm158','SaltC4158','CrewDetpipe158','CrewMIRV158','SaltFlash158','CrewEMP158','SaltSmoke158','Tranquilizer158','Flamethrower158','Anchor158','Chime158','Veil158','Skip158','Reach158','M4A1S158','Deagle158','Fold158','Duet158','Translocator158','ImpactHammer158','Minigun158',IgnoreCase=$false)][string]$Id,
    [string]$EngineRoot="$HOME/Epic Games/UE_5.9",
    [switch]$UseVerified,
    [switch]$Install
)
$ErrorActionPreference='Stop'
# Check ancestors first, including those above the staging and game roots.
# Missing output subdirectories are allowed. Never traverse a junction or symlink.
function Assert-RigPath([string]$Path){
    $current=[IO.Path]::GetFullPath($Path)
    $parent=[IO.Path]::GetDirectoryName($current)
    if($parent){Assert-RigPath $parent}
    try{$attributes=[IO.File]::GetAttributes($current)}
    catch [IO.FileNotFoundException],[IO.DirectoryNotFoundException]{return}
    if($attributes -band [IO.FileAttributes]::ReparsePoint){throw "Linked path $current"}
}
$root=[IO.Path]::GetFullPath("$PSScriptRoot/../../..")
$Stage=[IO.Path]::TrimEndingDirectorySeparator($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Stage))
Assert-RigPath $root
Assert-RigPath "$Stage/rig.json"
if($Stage -eq $root -or $Stage.StartsWith("$root\", [StringComparison]::OrdinalIgnoreCase)){
    throw 'Stage outside the game project.'
}
# Only the selected identifier influences filenames. Never take paths from a manifest or receipt.
$rig=Get-Content -LiteralPath "$Stage/rig.json" -Raw | ConvertFrom-Json -AsHashtable
if($rig.id -isnot [string] -or $rig.id -cnotin 'Pulse158','Glacier158','Prism158','Arc158','Eclipse158','Flux158','Vortex158','Comet158','Vault158','Wisp158','Chorus158','Knot158','Wrench158','Injector158','Mender158','RailPistol158','Swift158','Bastion158','Kite158','Weaver158','Incendiary158','Surge158','Rime158','CrewConc158','Grapple158','CrewNapalm158','SaltC4158','CrewDetpipe158','CrewMIRV158','SaltFlash158','CrewEMP158','SaltSmoke158','Tranquilizer158','Flamethrower158','Anchor158','Chime158','Veil158','Skip158','Reach158','M4A1S158','Deagle158','Fold158','Duet158','Translocator158','ImpactHammer158','Minigun158' -or ($Id -and $Id -cne $rig.id)){
    throw 'Expected a supported rig.json id matching the requested rig.'
}
$Id=$rig.id
# Reviewed installs must also match the source contract even when no commandlet runs.
$equipment=$Id -cin 'CrewConc158','Grapple158','CrewNapalm158','SaltC4158','CrewDetpipe158','CrewMIRV158','SaltFlash158','CrewEMP158','SaltSmoke158'
$contacts=if($equipment){
    foreach($key in 'muzzle','grip_l','grip_r'){if($rig.Contains($key)){throw "Unexpected $key for $Id"}}
    @{}
}elseif($Id -ceq 'Incendiary158'){
    @{grip_r=3,0,-9.5;grip_l=20,0,-7.5;muzzle=46,0,.2}
}elseif($Id -ceq 'Rime158'){
    @{grip_r=2,0,-8.5;grip_l=19,0,-5.5;muzzle=46.39,0,-1.18}
}elseif($Id -ceq 'Surge158'){
    @{grip_r=2,0,-8.5;grip_l=19,0,-5.5;muzzle=47.19,0,-1.18}
}elseif($Id -ceq 'Pulse158'){
    @{grip_r=4,0,-10.6;grip_l=23,0,-5;muzzle=48.81,0,-1.86}
}elseif($Id -ceq 'Prism158'){
    @{grip_r=4,0,-14.84;grip_l=18,0,-13.37;muzzle=62.35,0,-2.42}
}elseif($Id -ceq 'Vortex158'){
    @{grip_r=6,0,-9.5;grip_l=21,0,-9.5;muzzle=41.76,0,-0.81}
}elseif($Id -ceq 'Comet158'){
    @{grip_r=2,0,-9.5;grip_l=17,0,-10;muzzle=43.5,0,-1.61}
}elseif($Id -ceq 'Translocator158'){
    @{grip_r=0,0,-6.5;grip_l=4,-1.5,-7.5;muzzle=26,0,0.5}
}elseif($Id -ceq 'ImpactHammer158'){
    @{grip_r=2,0,-9;grip_l=18,0,-6.5;muzzle=42,0,0}
}elseif($Id -ceq 'Minigun158'){
    @{grip_r=2,0,-9.5;grip_l=21,0,-7;muzzle=62,0,-1}
}elseif($Id -ceq 'Chime158'){
    @{grip_r=1,0,-8;grip_l=19,0,-4.5;muzzle=40,.24,1.63}
}elseif($Id -ceq 'Veil158'){
    @{grip_r=0,0,-6.5;grip_l=4,-1.5,-7.5;muzzle=28.5,0,.6}
}elseif($Id -ceq 'Skip158'){
    @{grip_r=1,0,-7.5;grip_l=14,0,-4.5;muzzle=33,.72,1.645}
}elseif($Id -ceq 'Reach158'){
    @{grip_r=2,0,-8.5;grip_l=23,0,-5;muzzle=60.5,0,.23}
}elseif($Id -ceq 'M4A1S158'){
    @{grip_r=2,0,-8.5;grip_l=22,0,-4.5;muzzle=61,0,2.8}
}elseif($Id -ceq 'Deagle158'){
    @{grip_r=0,0,-6.5;grip_l=4,-1.5,-7.5;muzzle=24.5,0,2.8}
}elseif($Id -ceq 'Fold158'){
    @{grip_r=0,0,-7.5;grip_l=19,0,-4.5;muzzle=41.5,.49,.66}
}elseif($Id -ceq 'Duet158'){
    @{grip_r=0,0,-6.5;grip_l=4,-1.5,-7.5;muzzle=23.5,0,1.61}
}elseif($Id -ceq 'RailPistol158'){
    @{grip_r=0,0,-6.5;grip_l=4,-1.5,-7.5;muzzle=27,0,1.2}
}elseif($Id -ceq 'Swift158'){
    @{grip_r=1,0,-8;grip_l=18,0,-5;muzzle=45,0,.87}
}elseif($Id -ceq 'Anchor158'){
    @{grip_r=4,0,-9.5;grip_l=20,0,-8;muzzle=32.63,0,.11}
}elseif($Id -ceq 'Weaver158'){
    @{grip_r=2,0,-9.5;grip_l=34,-15,-2;muzzle=58.05,0,-.59}
}elseif($Id -ceq 'Tranquilizer158'){
    @{grip_r=0,0,-6.5;grip_l=4,-1.5,-7.5;muzzle=25,0,1.4}
}elseif($Id -ceq 'Flamethrower158'){
    @{grip_r=2,0,-9.5;grip_l=19,0,-7;muzzle=51,0,0}
}elseif($Id -ceq 'Kite158'){
    @{grip_r=1,0,-8;grip_l=18,0,-4.5;muzzle=35,0,3.76}
}elseif($Id -ceq 'Bastion158'){
    @{grip_r=2,0,-9.5;grip_l=18,0,-7;muzzle=56.5,0,-.38}
}elseif($Id -ceq 'Wrench158'){
    if($rig.Keys -contains 'grip_l'){throw 'Wrench must be one handed'}
    @{grip_r=0,0,-5;muzzle=32,0,0}
}elseif($Id -cin 'Injector158','Mender158'){
    @{grip_r=1,0,-8;grip_l=18,0,-5;muzzle=43,0,1.15}
}elseif($Id -ceq 'Knot158'){
    if($rig.Keys -contains 'grip_l'){throw 'Knot must be one handed'}
    @{grip_r=0,0,-5;muzzle=22,0,5}
}elseif($Id -ceq 'Vault158'){
    @{grip_r=2,0,-9;grip_l=17,0,-7;muzzle=40.5,0,-1.62}
}elseif($Id -ceq 'Wisp158'){
    @{grip_r=3,0,-9.5;grip_l=19,0,-7.5;muzzle=41,0,-.59}
}elseif($Id -ceq 'Chorus158'){
    @{grip_r=2,0,-9;grip_l=19,0,-6.5;muzzle=46.5,0,-2.22}
}elseif($Id -ceq 'Arc158'){
    @{grip_r=0,0,-9.5;grip_l=14,0,-10;muzzle=54.5,0,-1.41}
}elseif($Id -ceq 'Eclipse158'){
    @{grip_r=-3,0,-8.5;grip_l=12,0,-8;muzzle=46,0,-0.14}
}elseif($Id -ceq 'Flux158'){
    if($rig.Keys -contains 'grip_l'){throw 'Flux158 must not have grip_l'}
    @{grip_r=-2,0,-6;muzzle=28,0,-3.84}
}else{
    @{grip_r=3,0,-13.73;grip_l=22,0,-12.26;muzzle=65.12,0,-1.31}
}
foreach($key in $contacts.Keys){
    $point=$rig[$key]
    if($point -isnot [array] -or $point.Count -ne 3){throw "Invalid $Id.$key"}
    foreach($axis in 0..2){
        if(($point[$axis] -isnot [long] -and $point[$axis] -isnot [double]) -or
            [double]$point[$axis] -ne $contacts[$key][$axis]){throw "$Id.$key does not match the game"}
    }
}
$stock="SM_$Id"
$action="$($stock)_Action"
$moving=@(if(!$equipment){$action})
if($Id -ceq 'Grapple158'){$moving+="$($stock)_Shoe","$($stock)_Cable"}
$utility=$Id -cin 'Chime158','Veil158'
$split=$utility -or $Id -cin 'Skip158','Reach158','M4A1S158','Deagle158'
if($split){$moving+="$($stock)_Open","$($stock)_Mag"}
if($Id -ceq 'Arc158'){$moving+="$($stock)_Needle"}
if($Id -ceq 'Mender158'){$moving+="$($stock)_Lower"}
if($Id -ceq 'Swift158'){$moving+="$($stock)_Right"}
$scripts='ImportRig158.py','InstallRig158.ps1'
$receipt="$Stage/rig_verified.json"
$armory='Pickups/Armory'
$atelier="$armory/Atelier"
$surfaces="$atelier/$Id"
$maps='BaseColor','ORM','Normal','Emissive'
$inputs=@(
    'rig.json'
    "fbx/$stock.fbx"
    foreach($part in $moving){"fbx/$part.fbx"}
    foreach($map in $maps){"textures/$map.png"}
)
# M_AF_HeroPBR uses the Hero157 BFG10K textures for its default parameter values.
$dependencies=@(
    "$atelier/M_AF_HeroPBR.uasset"
    "$atelier/M_AF_Light.uasset"
    foreach($map in $maps){"$atelier/Hero157/T_BFG10K_$map.uasset"}
)
$packages=@(
    "$armory/$stock.uasset"
    foreach($part in $moving){
        if($part -cmatch '_(Open|Mag)$'){"$armory/Reloads/$part.uasset"}
        else{"$armory/Actions/$part.uasset"}
    }
    if($utility -or $Id -ceq 'Injector158'){"$surfaces/M_AF_${Id}_Utility.uasset"}
    "$surfaces/MI_AF_Hero_$Id.uasset"
    "$surfaces/MI_AF_$($Id)_Ion.uasset"
    if($Id -ceq 'Grapple158'){
        "$surfaces/M_AF_Grapple158_HeroPBR.uasset"
        "$surfaces/M_AF_Grapple158_Light.uasset"
    }
    if($Id -ceq 'Flamethrower158'){"$surfaces/MI_AF_$($Id)_Blast.uasset"}
    if($Id -ceq 'Translocator158'){"$surfaces/MI_AF_$($Id)_Beacon.uasset"}
    if($Id -ceq 'Knot158'){"$surfaces/M_AF_Knot158_Paint.uasset"}
    if($Id -cin 'Arc158','Prism158'){"$surfaces/M_AF_${Id}_Optics.uasset"}
    if($Id -cin 'Pulse158','Vault158','Wisp158','Bastion158','Kite158','Weaver158','Surge158'){"$surfaces/M_AF_${Id}_Meter.uasset"}
    foreach($map in $maps){"$surfaces/T_$($Id)_$map.uasset"}
)

Assert-RigPath $receipt

function Get-RigHashes([string]$Directory,[string[]]$Paths){
    $hashes=[ordered]@{}
    foreach($rel in $Paths){
        Assert-RigPath "$Directory/$rel"
        $file=Get-Item -LiteralPath "$Directory/$rel"
        if($file.PSIsContainer -or $file.Length -le 0){throw "Missing or empty file $file"}
        $hashes[$rel]=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
    }
    return $hashes
}
function Test-RigHashes([string]$Directory,[string[]]$Paths,$Expected){
    if($Expected -isnot [Collections.IDictionary] -or $Expected.Count -ne $Paths.Count){
        throw "Incomplete SHA256 inventory for $Directory"
    }
    $actual=Get-RigHashes $Directory $Paths
    foreach($rel in $Paths){
        if($Expected[$rel] -isnot [string] -or $actual[$rel] -ne $Expected[$rel]){throw "SHA256 mismatch for $Directory/$rel"}
    }
}

if($UseVerified){
    $data=Get-Content -LiteralPath $receipt -Raw | ConvertFrom-Json -AsHashtable
    if($data.id -cne $Id -or $data.ready -isnot [string] -or $data.ready -cnotmatch '^Ready(-[0-9a-f]{32})?\z'){
        throw "Invalid rig or staging folder in $receipt"
    }
    $ready="$Stage/$($data.ready)"
}else{
    # Retry in a fresh project. Never reuse a stale asset, report or prior failed import.
    $folder=if(Test-Path -LiteralPath "$Stage/Ready"){"Ready-$([guid]::NewGuid().ToString('N'))"}else{'Ready'}
    $ready="$Stage/$folder"
    Assert-RigPath $ready
    $data=[ordered]@{
        id=$Id
        ready=$folder
        scripts=Get-RigHashes $PSScriptRoot $scripts
        inputs=Get-RigHashes $Stage $inputs
        dependencies=Get-RigHashes "$root/Content" $dependencies
    }
    $null=New-Item -ItemType Directory -Path $ready
    foreach($rel in $dependencies){
        $target="$ready/Content/$rel"
        $null=[IO.Directory]::CreateDirectory((Split-Path -Parent $target))
        Copy-Item -LiteralPath "$root/Content/$rel" -Destination $target
    }
    $project="$ready/Armory.uproject"
    Set-Content -LiteralPath $project -Value '{"FileVersion":3,"EngineAssociation":"5.9","Plugins":[{"Name":"PythonScriptPlugin","Enabled":true},{"Name":"EditorScriptingUtilities","Enabled":true}]}' -Encoding utf8
    $env:MA_RIG_ID=$Id
    $env:MA_RIG_STAGE=$Stage
    $env:MA_RIG_READY=$folder
    foreach($pass in 'Import','Verify'){
        $env:MA_RIG_VERIFY=if($pass -eq 'Verify'){'1'}else{'0'}
        Write-Host "$pass $Id in $ready"
        & "$EngineRoot/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" $project -run=pythonscript "-script=$PSScriptRoot/ImportRig158.py" -nullrhi -NoSplash -NoLiveCoding -unattended -nop4 -NoMessaging -NoSteam -nosound -DisablePlugins=ModelContextProtocol "-ExecCmds=Interchange.FeatureFlags.Import.FBX 0" "-ABSLOG=$ready/$pass.log" *> $null
        if($LASTEXITCODE){throw "Check $ready/$pass.log"}
        if($pass -eq 'Import'){
            $data.packages=Get-RigHashes "$ready/Content" $packages
            $data.report=(Get-FileHash -LiteralPath "$ready/rig_staged.json").Hash
        }
    }
}

Test-RigHashes $PSScriptRoot $scripts $data.scripts
Test-RigHashes $Stage $inputs $data.inputs
Test-RigHashes "$root/Content" $dependencies $data.dependencies
Test-RigHashes "$ready/Content" $dependencies $data.dependencies
Test-RigHashes "$ready/Content" $packages $data.packages
foreach($report in 'rig_staged.json','rig_checked.json'){
    Assert-RigPath "$ready/$report"
    if((Get-FileHash -LiteralPath "$ready/$report").Hash -ne $data.report){throw "Rig reload mismatch in $report"}
}
$results=Get-Content -LiteralPath "$ready/rig_checked.json" -Raw | ConvertFrom-Json -AsHashtable
if($results.id -cne $Id -or $results.meshes.Count -ne (1+$moving.Count) -or $results.lod0_triangles -le 0){
    throw 'Incomplete mesh audit'
}
if($Id -cin 'Arc158','Prism158' -and ($results.optics.parent -cne "M_AF_${Id}_Optics" -or $results.optics.uv_channel -ne 1)){
    throw "Missing verified display optics for $Id"
}
if($Id -ceq 'Pulse158' -and ($results.meter.parent -cne 'M_AF_Pulse158_Meter' -or
   $results.meter.uv_channel -ne 1 -or $results.meter.rows -ne 7 -or $results.meter.pickup_signal -ne 3.75 -or
   $results.meshes[$stock].lods[0].uv_channels -lt 2 -or $rig.ion[0] -ne 1)){
    throw 'Incomplete Pulse meter audit'
}
if($Id -cin 'Vault158','Wisp158','Bastion158','Kite158','Weaver158','Surge158'){
    $sectors=if($Id -ceq 'Vault158'){5}elseif($Id -ceq 'Bastion158'){12}elseif($Id -ceq 'Kite158'){10}elseif($Id -ceq 'Weaver158'){8}elseif($Id -ceq 'Surge158'){3}else{6}
    if($results.meter.parent -cne "M_AF_${Id}_Meter" -or $results.meter.uv_channel -ne 1 -or
       $results.meter.rows -ne $sectors -or $results.meter.pickup_signal -ne 3 -or
       $results.meshes[$stock].lods[0].uv_channels -lt 2 -or
       $results.meshes[$stock].slots -cnotcontains 'Ion' -or
       $results.meshes[$action].slots.Count -ne 1 -or $results.meshes[$action].slots[0] -cne "Chassis_$Id"){
        throw "Incomplete $Id sector or action audit"
    }
}
if($Id -ceq 'Flamethrower158' -and ($results.meshes[$stock].slots.Count -ne 3 -or
    $results.meshes[$stock].slots -cnotcontains 'IonBlast' -or
    $results.meshes[$stock].slots -cnotcontains 'Ion' -or
    $results.meshes[$action].slots.Count -ne 1)){throw 'Check both fixed fire and air glyphs'}
if($Id -ceq 'Chorus158' -and ($results.meshes[$stock].slots.Count -ne 3 -or
   $results.meshes[$stock].slots -cnotcontains 'IonLower' -or $results.meshes[$stock].slots -cnotcontains 'Ion')){
    throw 'Chorus needs both emitter slots'
}
if($Id -cin 'Flux158','Knot158','Wrench158'){
    $sockets=$results.meshes[$stock].sockets
    if($sockets.Count -ne 2 -or !$sockets.Contains('GripR') -or !$sockets.Contains('Muzzle') -or
       $results.meshes[$action].sockets.Count -ne 0){throw 'Invalid single-hand socket inventory'}
}
if($Id -ceq 'Translocator158'){
    if($results.action_ion.Count -ne 3 -or $results.action_ion[2] -ne 1 -or
       $results.action_ion[0] -ge .1 -or $results.ion[0] -ne 1 -or $results.ion[2] -ge .1 -or
       $results.meshes[$action].slots.Count -ne 2 -or $results.meshes[$action].slots -cnotcontains 'Ion' -or
       $results.meshes[$action].sockets.Count -ne 0){throw 'Missing cyan disc or amber cradle'}
}
if($split){
    $open=$results.meshes["$($stock)_Open"]
    $mag=$results.meshes["$($stock)_Mag"]
    if($mag.lods[0].triangles+$open.lods[0].triangles -ne $results.meshes[$stock].lods[0].triangles -or
       $mag.slots.Count -ne 1 -or $mag.slots[0] -cne "Chassis_$Id"){throw 'Check detachable magazine split'}
    foreach($shell in $open,$results.meshes[$stock]){
        if(($utility -and $shell.lods[0].uv_channels -lt 2) -or $shell.slots -cnotcontains 'Ion' -or
           [Math]::Abs($shell.bounds_cm[1][0]-$rig.muzzle[0]) -gt .05){throw 'Check utility panel and receiver'}
    }
}
foreach($mesh in (@($stock)+$moving)){
    if(!$results.meshes.Contains($mesh) -or $results.meshes[$mesh].lods[0].triangles -ne $rig.triangles[$mesh]){
        throw "Unexpected LOD0 count for $mesh"
    }
    foreach($bounds in $rig.bounds[$mesh],$results.meshes[$mesh].bounds_cm){
        $front=[double]$bounds[1][0]
        if($equipment){
            $body=$results.meshes[$mesh]
            $shoe=$mesh -ceq 'SM_Grapple158_Shoe'
            $slotCount=if($shoe){1}else{2}
            if($body.sockets.Count -ne 0 -or $body.slots.Count -ne $slotCount -or
               $body.slots -cnotcontains "Chassis_$Id" -or (!$shoe -and $body.slots -cnotcontains 'Ion')){
                throw "Invalid equipment slots or sockets for $Id"
            }
            foreach($axis in 0..2){
                $span=$bounds[1][$axis]-$bounds[0][$axis]
                if($mesh -ceq 'SM_Grapple158_Cable'){
                    if(![double]::IsFinite($span) -or
                       ($axis -eq 0 -and ([Math]::Abs($front-50) -gt .05 -or [Math]::Abs($bounds[0][0]+50) -gt .05)) -or
                       ($axis -ne 0 -and ($span -lt .95 -or $span -gt 1.5))){throw 'Unexpected grapple cable scale'}
                    continue
                }
                if(![double]::IsFinite($span) -or $span -lt 1 -or $span -gt 60){throw "Bad prop scale for $Id"}
            }
            continue
        }
        $tip=[double]$rig.muzzle[0]
        if($Id -cin 'Translocator158','ImpactHammer158','Minigun158'){
            if(![double]::IsFinite($front) -or ($mesh -ceq $stock -and $front -ge $tip) -or
               ($mesh -ceq $action -and [Math]::Abs($front-$tip) -gt .05)){throw "Invalid moving tip bound for $mesh"}
            continue
        }
        if($Id -ceq 'Flux158'){
            if(($bounds[1][0] -isnot [long] -and $bounds[1][0] -isnot [double]) -or
               ![double]::IsFinite($front) -or ($mesh -ceq $stock -and $front -gt $tip) -or
               ($mesh -ceq $action -and ($front -lt $tip-.05 -or $front -gt $tip+.05))){
                throw "Invalid Flux contact bound for $mesh"
            }
            continue
        }
        if($Id -ceq 'Arc158'){
            if(![double]::IsFinite($front) -or
               ($mesh -ceq $action -and [Math]::Abs($front-$tip-1.54) -gt .05) -or
               ($mesh -cne $action -and $front -ge $tip)){throw "Invalid Arc electrode clearance for $mesh"}
            continue
        }
        if(![double]::IsFinite($front) -or $front -gt $tip+.05 -or ($mesh -ceq $stock -and $front -lt $tip-.05)){
            throw "Unexpected muzzle bound for $mesh"
        }
    }
}
if(!$UseVerified){$data | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $receipt -Encoding utf8}
Write-Host "Verified $($packages.Count) $Id packages and $($results.lod0_triangles) LOD0 triangles. See $ready/rig_checked.json"
if(!$Install){return}

# Write each file by renaming a verified sibling. Do not leave partial uassets
# or a truncated CSV behind if a copy fails or the process is interrupted.
function Get-RigDigest([string]$Path){
    Assert-RigPath $Path
    if(Test-Path -LiteralPath $Path){return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash}
}
function Publish-RigFile($Source,$Target,$Expected,$Previous){
    $null=[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($Target))
    $temp="$Target.$([guid]::NewGuid().ToString('N')).tmp"
    try{
        [IO.File]::Copy($Source,$temp)
        if((Get-RigDigest $temp) -ne $Expected){throw "Failed to verify copy of $Source"}
        if((Get-RigDigest $Target) -ne $Previous){throw "File changed during install: $Target"}
        [IO.File]::Move($temp,$Target,($null -ne $Previous))
    }finally{
        if([IO.File]::Exists($temp)){[IO.File]::Delete($temp)}
    }
}

$csv="$root/Docs/Art/Armory.csv"
$original=Get-RigDigest $csv
$rows=@{}
foreach($row in Import-Csv -LiteralPath $csv){$rows.Add($row.Package,$row)}
$license="Project-owned Blender $Id and baked PBR surfaces"
$backup="$ready/Before-$([guid]::NewGuid().ToString('N'))"
Assert-RigPath $backup
$changes=[Collections.Generic.List[object]]::new()
foreach($rel in $packages){
    $target="$root/Content/$rel"
    $current=Get-RigDigest $target
    $expected=$data.packages[$rel]
    if($rows.ContainsKey($rel) -and ($rows[$rel].Source -cne 'Armory' -or $rows[$rel].License -cne $license)){
        throw "Refusing to replace an unrelated inventory row: $rel"
    }
    # A retry after interruption can already have the exact reviewed bytes
    # on disk, but still have the previous (or absent) inventory entry.
    if($current -ne $expected){
        if($current -and (!$rows.ContainsKey($rel) -or $rows[$rel].SHA256 -ne $current)){
            throw "Refusing to overwrite unrelated or locally changed asset: $rel"
        }
        $changes.Add(@{Source="$ready/Content/$rel";Target=$target;Before=$current;After=$expected;Saved="$backup/$rel"})
    }
    $rows[$rel]=[pscustomobject]@{Source='Armory'; Package=$rel; SHA256=$expected; License=$license}
}
$null=New-Item -ItemType Directory -Path $backup
Write-Host "Install backup $backup"
$inventory="$backup/Updated.csv"
$rows.Values | Sort-Object Package | Export-Csv -LiteralPath $inventory -UseQuotes AsNeeded -Encoding utf8
$changes.Add(@{Source=$inventory;Target=$csv;Before=$original;After=(Get-RigDigest $inventory);Saved="$backup/Armory.csv"})
foreach($file in $changes){
    if($file.Before){
        $null=[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($file.Saved))
        [IO.File]::Copy($file.Target,$file.Saved)
        if((Get-RigDigest $file.Saved) -ne $file.Before){throw "Backup mismatch for $($file.Target)"}
    }
}
$done=[Collections.Generic.Stack[object]]::new()
try{
    foreach($file in $changes){
        if($file.Target -eq $csv){Test-RigHashes "$root/Content" $packages $data.packages}
        if($file.Before -eq $file.After){continue}
        Publish-RigFile $file.Source $file.Target $file.After $file.Before
        $done.Push($file)
        if((Get-RigDigest $file.Target) -ne $file.After){throw "Installed file mismatch for $($file.Target)"}
    }
}catch{
    $failure=$_.Exception.Message
    while($done.Count){
        $file=$done.Pop()
        try{
            if($file.Before){
                Publish-RigFile $file.Saved $file.Target $file.Before $file.After
            }elseif((Get-RigDigest $file.Target) -eq $file.After){
                [IO.File]::Delete($file.Target)
            }else{throw 'Target changed since install'}
        }catch{Write-Warning "Could not restore $($file.Target): $_"}
    }
    throw "Installation failed: $failure. Backup: $backup"
}
Write-Host "Installed $($packages.Count) $Id packages and updated Docs/Art/Armory.csv."
