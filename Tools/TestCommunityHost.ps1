#requires -Version 5.1
# No game, WSL, Docker or actual user mods. Synthetic digest fields exercise
# transport and pinning only. UE verifies actual BLAKE3 receipts separately.
[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
. "$PSScriptRoot\CommunityHost.ps1"
$fixture=Join-Path (Split-Path $PSScriptRoot -Parent) ('Saved\CommunityHostTests\'+[guid]::NewGuid().ToString('N'))
$mods="$fixture\CommunityMods"
New-Item -ItemType Directory -Path $mods|Out-Null
New-Item -ItemType Directory -Path "$fixture\Project\Source\ModArena"|Out-Null
$guard="$fixture\Project\Source\ModArena\ArenaModBrowser.cpp"
[IO.File]::WriteAllText($guard,'-ArenaHostReceipt=')
function Add-TestRecipe([string]$Id,[string]$Parent='', [string]$Digit='A',[int]$Serial=0,[string]$Version='1.0.0',[string]$Requires='1.0.0'){
    $body=[ordered]@{api=1;id=$Id;version=$Version;author='Example';rights='Testing';dependencies=@();rules=@{Speed=970}}
    if($Parent){$body.dependencies=@(@{id=$Parent;version=$Requires})}
    $raw=$body|ConvertTo-Json -Depth 6
    $path="$mods\$Id.profile.json"
    $ext=if(!$Serial){'.pin'}elseif($Serial%2){'.a'}else{'.b'}
    if(!$Serial){[IO.File]::WriteAllText($path,$raw)}
    $entry=(('0'*64),$Serial,'https://github.com/example/rules',($Digit*64),$raw) -join [char]10
    [IO.File]::WriteAllText($path+$ext,$entry)
}
function Confirm-Refusal([scriptblock]$Case,[string]$Like){
    try{& $Case|Out-Null}catch{if($_.Exception.Message -notlike "*$Like*"){throw};return}
    throw "Expected refusal containing '$Like'."
}
function Get-FixtureMenu([string]$Mode,[string]$Answer,[string]$Reply='Community'){
    $answers=[Collections.Generic.Queue[string]]::new([string[]]@('',$Mode,'','','y',$Reply,'drift',$Answer,'','','','',''))
    function Read-Host([string]$Prompt){$answers.Dequeue()}
    function Test-Path([string]$LiteralPath){
        if(!$LiteralPath.EndsWith('\Saved\DesktopPair.json')){throw 'Unexpected desktop lookup.'}
        return $true
    }
    function Get-Content([string]$LiteralPath,[switch]$Raw){
        if(!$LiteralPath.EndsWith('\Saved\DesktopPair.json')){throw 'Unexpected read.'}
        @{Snapshot='Fixture';ImageTag='player-0123456789ab';PackageRoot=$fixture}|ConvertTo-Json
    }
    $settings=& "$PSScriptRoot\HostParty.ps1" -ShowSettings -PreviewCommunityRoot $mods 6>$null
    if($answers.Count){throw 'Unused menu answers.'}
    return $settings
}
Add-TestRecipe Glide Foundry
Add-TestRecipe Drift Glide B
Add-TestRecipe Drift Glide C 1 '1.1.0'
Add-TestRecipe Drift Glide D 2 '1.2.0'
Add-TestRecipe Unrelated
[IO.File]::WriteAllText("$mods\random.exe",'unrelated')
$preview=Get-ArenaReceiptPlan DRIFT $mods
$pin=('a'*64)+','+('d'*64)
if($preview.Receipt -cne $pin -or !$preview.Foundry -or ($preview.Items.Id -join ',') -cne 'Glide,Drift' -or
   $preview.Items[-1].Version -cne '1.2.0' -or $preview.Files.Count -ne 5){throw 'Wrong load order or active upgrade.'}
foreach($mode in 'DM','TDM','CTF'){
    $settings=Get-FixtureMenu $mode YES
    if($settings.CommunityId -cne 'Drift' -or $settings.HostReceipt -cne $pin -or $settings.HostReview -cne $preview.Review){
        throw 'Incorrect approval parameters.'
    }
}
Confirm-Refusal {Get-FixtureMenu DM 'no'} 'canceled'
[IO.File]::WriteAllText($guard,'previous release')
Confirm-Refusal {Get-FixtureMenu DM 'yes'} 'Unknown profile'
$stage=New-ArenaHostStage Drift $mods $pin $preview.Review
try{
    $expected='Drift.profile.json','Drift.profile.json.pin','Drift.profile.json.b','Glide.profile.json','Glide.profile.json.pin'
    if(Compare-Object $expected ([IO.Directory]::GetFiles($stage.Path)|ForEach-Object {[IO.Path]::GetFileName($_)})){throw 'Stage leaked unrelated data.'}
    foreach($name in $expected){
        if((Get-FileHash -LiteralPath "$mods\$name").Hash -cne (Get-FileHash -LiteralPath "$($stage.Path)\$name").Hash){throw 'Byte mismatch.'}
    }
    # Same claimed receipt, changed source. A preflight SHA-256 binds the review.
    $file="$mods\Glide.profile.json.pin"
    [IO.File]::WriteAllText($file,[IO.File]::ReadAllText($file).Replace('example/rules','example/other'))
    Confirm-Refusal {New-ArenaHostStage Drift $mods $pin $preview.Review} 'files changed'
    Add-TestRecipe Glide Foundry E
    Confirm-Refusal {New-ArenaHostStage Drift $mods $pin} 'files changed'
    if((Get-ArenaReceiptPlan Drift $stage.Path).Receipt -cne $pin){throw 'Updating a parent changed the active stage.'}
}finally{Remove-ArenaHostStage $stage}
if([IO.Directory]::Exists($stage.Path)){throw 'Staging cleanup failed.'}
Add-TestRecipe Glide Foundry A
Add-TestRecipe Drift Glide B 3
if((Get-ArenaReceiptPlan Drift $mods).Receipt -cne (('a'*64)+','+('b'*64))){throw 'Rollback generation ignored.'}
Add-TestRecipe Third Drift
Add-TestRecipe Fourth Third
if((Get-ArenaReceiptPlan Fourth $mods).Items.Count -ne 4){throw 'Four profiles should work.'}
Add-TestRecipe Fifth Fourth
Confirm-Refusal {Get-ArenaReceiptPlan Fifth $mods} 'four profiles'
Add-TestRecipe Glide Drift
Confirm-Refusal {Get-ArenaReceiptPlan Drift $mods} 'Cyclic'
Add-TestRecipe Glide Foundry A 0 '2.0.0'
Confirm-Refusal {Get-ArenaReceiptPlan Drift $mods} 'Glide@1.0.0'
Add-TestRecipe Glide Missing
Confirm-Refusal {Get-ArenaReceiptPlan Drift $mods} 'Missing'
Add-TestRecipe Glide Foundry
[IO.File]::AppendAllText("$mods\Glide.profile.json",' ')
Confirm-Refusal {Get-ArenaReceiptPlan Drift $mods} 'Original recipe changed'
Add-TestRecipe Glide Foundry
[IO.File]::WriteAllText("$mods\Glide.profile.json.pin",'truncated')
Confirm-Refusal {Get-ArenaReceiptPlan Drift $mods} 'Invalid receipt'
Add-TestRecipe Glide Foundry
Add-TestRecipe Glide Foundry B 1
$upgrade="$mods\Glide.profile.json.a"
$saved=[IO.File]::ReadAllText($upgrade)
[IO.File]::WriteAllText($upgrade,$saved.Replace('Testing',[string]::Empty))
Confirm-Refusal {Get-ArenaReceiptPlan Glide $mods} 'Invalid author or rights'
[IO.File]::WriteAllText($upgrade,$saved.Replace('https://github.com/example/rules','http://unreviewed.invalid'))
Confirm-Refusal {Get-ArenaReceiptPlan Glide $mods} 'Unknown profile source'
[IO.File]::WriteAllText($upgrade,$saved.Replace('Speed','Plugin'))
Confirm-Refusal {Get-ArenaReceiptPlan Glide $mods} 'Expected numeric rules'
[IO.File]::WriteAllText($upgrade,$saved,[Text.UTF8Encoding]::new($true))
if((Get-ArenaReceiptPlan Glide $mods).Receipt -cne ('b'*64)){throw 'Single receipt with UTF-8 BOM was corrupted.'}
[IO.File]::WriteAllBytes($upgrade,[byte[]]::new(66937))
Confirm-Refusal {Get-ArenaReceiptPlan Glide $mods} 'file size'
[IO.File]::WriteAllText("$mods\Legacy.profile.json",'{}')
Confirm-Refusal {Get-ArenaReceiptPlan Legacy $mods} 'Missing reviewed'
foreach($id in '..\bad','Drift?Mode=X','CON','Community_X','Foundry','COM9','NUL','foo/bar'){
    Confirm-Refusal {Get-ArenaReceiptPlan $id $mods} 'profile ID'
}
# Stop before WSL for every invalid configuration, independent of installed images.
$tool="$PSScriptRoot\DockerArena.ps1"
Confirm-Refusal {& $tool -Step Status -CommunityId Drift -HostReceipt $pin} 'paired Play'
Confirm-Refusal {& $tool -Step Play -CommunityId Drift -HostReceipt $pin} 'paired Play'
Confirm-Refusal {& $tool -Step Play -ImageTag qa-fixture -Mode SALTRUN -CommunityId Drift -HostReceipt $pin} 'paired Play'
Confirm-Refusal {& $tool -Step Play -ImageTag qa-fixture -CommunityId Drift -HostReceipt 'ABC'} 'reviewed community receipt'
Confirm-Refusal {& $tool -Step Play -ImageTag player-0123456789ab -CommunityId Drift -HostReceipt $pin -CommunityRoot $mods} 'isolated QA'
"PASS host prompts, frozen managed receipts, approval, rollback, four-level plans, staging isolation, cleanup and refusal cases. $fixture"
