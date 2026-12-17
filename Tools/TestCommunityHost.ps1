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
function Get-FixtureMenu([string]$Mode,[string]$Answer,[string]$Reply='Community',[string]$Profile='drift'){
    $answers=[Collections.Generic.Queue[string]]::new([string[]]@('',$Mode,'','','y',$Reply,$Profile,$Answer,'','','','',''))
    $messages=[Collections.Generic.List[string]]::new()
    function Write-Host([string]$Object,[string]$ForegroundColor){$messages.Add($Object)}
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
    if($Profile -eq 'CrestDuel' -and ($messages -join ' ') -cnotlike '*arena@1*PULSE, TIDE, NOVA*'){
        throw 'Catalog review omitted selected equipment.'
    }
    if($Profile -in 'GlyphDuel','TempoDuel'){
        $expected=@('PULSE (pulse)  /  Beacon  /  #59D9DA  /  183C7E1818183C00',
                    'TIDE (fan)  /  Swell  /  #89ACFF  /  000E1F393163FE7C',
                    'NOVA (burst)  /  Flare  /  #FFB862  /  18245A3C3C5A2418')
        $shown=@($messages|Where-Object {$_ -match '  /  #'}|ForEach-Object {$_.Trim()})
        if(($shown -join '|') -cne ($expected -join '|')){throw 'Host review omitted or misordered artwork.'}
    }
    if($Profile -eq 'TempoDuel'){
        $expected=@('Beacon (pulse)  /  unlimited  /  starter',
                    'Swell (fan)  /  4 charges  /  returns in 5s',
                    'Flare (burst)  /  16 charges  /  returns in 8s')
        $shown=@($messages|Where-Object {$_ -match '  /  (starter|returns in)'}|ForEach-Object {$_.Trim()})
        if(($shown -join '|') -cne ($expected -join '|')){throw 'Host review omitted or misordered resources.'}
    }
    return $settings
}
Add-TestRecipe Glide Foundry
Add-TestRecipe Drift Glide B
Add-TestRecipe Drift Glide C 1 '1.1.0'
Add-TestRecipe Drift Glide D 2 '1.2.0'
Add-TestRecipe Unrelated
[IO.File]::WriteAllText("$mods\random.exe",'unrelated')
$preview=Get-ArenaReceiptPlan DRIFT $mods
if($preview.CatalogMask -or $preview.Catalog -or $preview.CatalogNames){throw 'Numeric profile unexpectedly restricts equipment.'}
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
# Wire format only. The fake digest intentionally stays constant for the
# replacement test, to catch a launcher that trusts it instead of the bytes.
function Set-TestCatalog([string]$Raw,[string]$Id='CrestDuel'){
    $path="$mods\$Id.profile.json"
    [IO.File]::WriteAllText($path,$Raw)
    $record=(('0'*64),0,'local',('f'*64),$Raw) -join [char]10
    [IO.File]::WriteAllText($path+'.pin',$record)
}
$example=[IO.File]::ReadAllText((Join-Path (Split-Path $PSScriptRoot -Parent) 'Mods\Fixtures\CrestDuel.profile.json'))
Set-TestCatalog $example
$catalogPlan=Get-ArenaReceiptPlan CrestDuel $mods
if(!$catalogPlan.Foundry -or $catalogPlan.Catalog -cne 'arena@1' -or $catalogPlan.CatalogMask -ne 7 -or
   $catalogPlan.CatalogNames -cne 'PULSE, TIDE, NOVA' -or $catalogPlan.Receipt -cne ('f'*64)){
    throw 'Unexpected CrestDuel plan.'
}
foreach($mode in 'DM','TDM','CTF'){
    $selection=Get-FixtureMenu $mode YES -Profile CrestDuel
    if($selection.CommunityId -cne 'CrestDuel' -or $selection.HostReceipt -cne $catalogPlan.Receipt -or
        $selection.HostReview -cne $catalogPlan.Review){throw 'Wrong catalog approval.'}
}
Confirm-Refusal {Get-FixtureMenu DM no -Profile CrestDuel} 'canceled'
$catalogStage=New-ArenaHostStage CrestDuel $mods $catalogPlan.Receipt $catalogPlan.Review
try{
    if($catalogStage.Catalog -cne 'arena@1' -or $catalogStage.CatalogMask -ne 7 -or
       $catalogStage.CatalogNames -cne $catalogPlan.CatalogNames -or
       (Compare-Object @('CrestDuel.profile.json','CrestDuel.profile.json.pin') $catalogStage.Names)){
        throw 'Staged catalog differs from approved selection.'
    }
    $edit=ConvertFrom-Json -InputObject $example
    $edit.catalog.actions=@('pulse','field')
    Set-TestCatalog ($edit|ConvertTo-Json -Depth 5)
    if((Get-ArenaReceiptPlan CrestDuel $mods).CatalogMask -ne 257){throw 'Sparse selection lost its original slots.'}
    Confirm-Refusal {New-ArenaHostStage CrestDuel $mods $catalogPlan.Receipt $catalogPlan.Review} 'files changed'
    if((Get-ArenaReceiptPlan CrestDuel $catalogStage.Path).Review -cne $catalogPlan.Review){throw 'Staged bytes changed.'}
}finally{Remove-ArenaHostStage $catalogStage}
if([IO.Directory]::Exists($catalogStage.Path)){throw 'Catalog staging cleanup failed.'}
Add-TestRecipe CatalogChild CrestDuel
Confirm-Refusal {Get-ArenaReceiptPlan CatalogChild $mods} 'Only the final'
foreach($invalid in 'pulse','pulse,fan,burst,orbit,bounce,splash,channel,focus,field'){
    $edit.catalog.actions=@($invalid.Split(','))
    Set-TestCatalog ($edit|ConvertTo-Json -Depth 5)
    Confirm-Refusal {Get-ArenaReceiptPlan CrestDuel $mods} 'two to eight'
}
foreach($invalid in 'fan,burst','pulse,Fan','pulse,unknown','pulse,burst,fan','pulse,fan,fan'){
    $edit.catalog.actions=$invalid.Split(',')
    Set-TestCatalog ($edit|ConvertTo-Json -Depth 5)
    Confirm-Refusal {Get-ArenaReceiptPlan CrestDuel $mods} 'unique stock actions'
}
$edit.catalog.actions=@('pulse',1)
Set-TestCatalog ($edit|ConvertTo-Json -Depth 5)
Confirm-Refusal {Get-ArenaReceiptPlan CrestDuel $mods} 'stock action ID'
Set-TestCatalog ($example.Replace('arena@1','arena@2'))
Confirm-Refusal {Get-ArenaReceiptPlan CrestDuel $mods} 'arena@1'
Set-TestCatalog ($example.Replace('"actions":','"path":"test","actions":'))
Confirm-Refusal {Get-ArenaReceiptPlan CrestDuel $mods} 'arena@1'
Set-TestCatalog $example
if((Get-ArenaReceiptPlan Drift $mods).Review -cne $preview.Review){throw 'API 2 changed unrelated API 1 review.'}

# API 3 preserves the same gameplay catalog and reviewed byte contract.
$glyph=[IO.File]::ReadAllText((Join-Path (Split-Path $PSScriptRoot -Parent) 'Mods\Fixtures\GlyphDuel.profile.json'))
Set-TestCatalog $glyph GlyphDuel
$artPlan=Get-ArenaReceiptPlan GlyphDuel $mods
if($preview.CatalogArt.Count -or $catalogPlan.CatalogArt.Count -or !$artPlan.Foundry -or
   $artPlan.Catalog -cne 'arena@1' -or $artPlan.CatalogMask -ne 7 -or $artPlan.CatalogArt.Count -ne 3 -or
   $artPlan.CatalogNames -cne $catalogPlan.CatalogNames -or $artPlan.Receipt -cne ('f'*64)){
    throw 'Artwork changed the stock action set or existing profiles.'
}
Confirm-Refusal {Get-FixtureMenu DM YES -Profile GlyphDuel} 'lacks API 3'
[IO.File]::WriteAllText($guard,'-ArenaHostReceipt= ModArena.catalog.v3')
Confirm-Refusal {Get-FixtureMenu DM YES -Profile GlyphDuel} 'lacks API 3'
$artHeader="$fixture\Project\Source\ModArena\ArenaSlotArt.h"
[IO.File]::WriteAllText($artHeader,'fixture')
$artInputs=@("$((Get-FileHash $guard).Hash) Source\ModArena\ArenaModBrowser.cpp",
             "$((Get-FileHash $artHeader).Hash) Source\ModArena\ArenaSlotArt.h")
[IO.File]::WriteAllLines("$fixture\Project\inputs.txt",[string[]]$artInputs)
if(!(Test-ArenaArtSource "$fixture\Project" -Pinned)){throw 'Compatible artwork pair rejected.'}
foreach($file in $artHeader,$guard){
    $savedText=[IO.File]::ReadAllText($file)
    [IO.File]::AppendAllText($file,'changed')
    if(Test-ArenaArtSource "$fixture\Project" -Pinned){throw 'Unpinned API 3 snapshot accepted.'}
    [IO.File]::WriteAllText($file,$savedText)
}
$config=@{Labels=@{'io.modarena.art'='glyphs-v1'};Env=@('MODARENA_ART=glyphs-v1')}
Assert-ArenaArtImage $config
Confirm-Refusal {Assert-ArenaArtImage @{Labels=@{};Env=$config.Env}} 'lacks API 3'
Confirm-Refusal {Assert-ArenaArtImage @{Labels=$config.Labels;Env=@('MODARENA_ART=none')}} 'lacks API 3'
foreach($mode in 'DM','TDM','CTF'){
    $job=Get-FixtureMenu $mode YES -Profile GlyphDuel
    if($job.CommunityId -cne 'GlyphDuel' -or $job.HostReceipt -cne $artPlan.Receipt -or
       $job.HostReview -cne $artPlan.Review -or ($job|ConvertTo-Json) -match 'Beacon|59D9DA|183C7E1818183C00'){
        throw 'The artwork approval must pass only the ID and exact review pins.'
    }
}
Confirm-Refusal {Get-FixtureMenu DM no -Profile GlyphDuel} 'canceled'
$artStage=New-ArenaHostStage GlyphDuel $mods $artPlan.Receipt $artPlan.Review
try{
    if($artStage.CatalogMask -ne 7 -or ($artStage.CatalogArt.Name -join ',') -cne 'Beacon,Swell,Flare' -or
       (Compare-Object @('GlyphDuel.profile.json','GlyphDuel.profile.json.pin') $artStage.Names)){
        throw 'Wrong artwork stage.'
    }
    foreach($change in @($glyph.Replace('Beacon','Signal'),$glyph.Replace('59D9DA','FFFFFF'),
                         $glyph.Replace('183C7E1818183C00','183C7EFF7E3C1800'))){
        Set-TestCatalog $change GlyphDuel
        Confirm-Refusal {New-ArenaHostStage GlyphDuel $mods $artPlan.Receipt $artPlan.Review} 'files changed'
        if((Get-ArenaReceiptPlan GlyphDuel $artStage.Path).Review -cne $artPlan.Review){throw 'Frozen artwork mutated.'}
    }
}finally{Remove-ArenaHostStage $artStage}
if([IO.Directory]::Exists($artStage.Path)){throw 'Artwork cleanup failed.'}
function Confirm-ArtRefusal([string]$Raw,[string]$ErrorPart){
    Set-TestCatalog $Raw GlyphDuel
    Confirm-Refusal {Get-ArenaReceiptPlan GlyphDuel $mods} $ErrorPart
}
foreach($name in 'Ab','Abcdefghijk','beacon','BeaCon','ABc','Glyph2','Swell','A b'){
    Confirm-ArtRefusal ($glyph.Replace('Beacon',$name)) 'art name'
}
foreach($color in 'A0A0A','59d9da','GG1122','FFB86200'){
    Confirm-ArtRefusal ($glyph.Replace('59D9DA',$color)) 'RGB hex'
}
foreach($color in '9F9F9F','A05A59'){
    Confirm-ArtRefusal ($glyph.Replace('59D9DA',$color)) 'too dark'
}
foreach($icon in '183c7e1818183c00','123','000E1F393163FE7C','000E1F393163FE7Z'){
    Confirm-ArtRefusal ($glyph.Replace('183C7E1818183C00',$icon)) 'sixteen uppercase'
}
foreach($icon in '000000000000007F','FFFFFFFFFFFF0001'){
    Confirm-ArtRefusal ($glyph.Replace('183C7E1818183C00',$icon)) '8 to 48'
}
Confirm-ArtRefusal ($glyph.Replace('"icon":','"icon":"FFFFFFFFFFFF0000","icon":')) 'duplicate'
Confirm-ArtRefusal ($glyph.Replace('"name":','"Name":')) 'only name'
Confirm-ArtRefusal ($glyph.Replace('"rgb":','"path":"anything","rgb":')) 'members'
Confirm-ArtRefusal ($glyph.Replace('"rules":','"anything":1,"rules":')) 'recipe'
Confirm-ArtRefusal ($glyph.Replace('"art":','"extra":1,"art":')) 'arena@1'
Confirm-ArtRefusal ($glyph.Replace('"fan"','"orbit"')) 'stock actions'
Confirm-ArtRefusal ($glyph.Replace('"api": 3','"api": 2')) 'arena@1'
Confirm-ArtRefusal ($example.Replace('CrestDuel','GlyphDuel').Replace('"api": 2','"api": 3')) 'arena@1'
$edited=ConvertFrom-Json -InputObject $glyph
$edited.catalog.art=@($edited.catalog.art[0],$edited.catalog.art[1])
Confirm-ArtRefusal ($edited|ConvertTo-Json -Depth 6) 'one art row'
$edited.catalog.actions=@('pulse','field')
$edited.catalog.art[0].name='Abc'
$edited.catalog.art[1].name='Abcdefghij'
$edited.catalog.art[0].icon='00000000000000FF'
$edited.catalog.art[1].icon='FFFFFFFFFFFF0000'
$edited.catalog.art[0].rgb='A05A5A'
$edited.dependencies=@(@{id='Glide';version='1.0.0'})
$edited.rights='Use "as is", with "credit": please.'
Set-TestCatalog ($edited|ConvertTo-Json -Depth 6) GlyphDuel
$sparse=Get-ArenaReceiptPlan GlyphDuel $mods
if($sparse.CatalogMask -ne 257 -or $sparse.CatalogArt[1].Stock -cne 'ECLIPSE' -or
   $sparse.Receipt -cne (('a'*64)+','+('f'*64))){throw 'Sparse slot, numeric parent or art thresholds failed.'}
Set-TestCatalog $glyph GlyphDuel
Add-TestRecipe ArtChild GlyphDuel
Confirm-Refusal {Get-ArenaReceiptPlan ArtChild $mods} 'Only the final'
if((Get-ArenaReceiptPlan CrestDuel $mods).Review -cne $catalogPlan.Review -or
   (Get-ArenaReceiptPlan Drift $mods).Review -cne $preview.Review){throw 'API 3 changed older reviews.'}
# API 4 keeps the artwork contract and adds one resource pair per selected action.
$tempo=[IO.File]::ReadAllText((Join-Path (Split-Path $PSScriptRoot -Parent) 'Mods\Fixtures\TempoDuel.profile.json'))
Set-TestCatalog $tempo TempoDuel
$tempoPlan=Get-ArenaReceiptPlan TempoDuel $mods
$canonical='0:0|4:5|16:8'
if($preview.CatalogResources -or $catalogPlan.CatalogResources -or $artPlan.CatalogResources -or
   $tempoPlan.CatalogResources -cne $canonical -or $tempoPlan.CatalogMask -ne 7 -or
   ($tempoPlan.ResourceRows.Action -join ',') -cne 'pulse,fan,burst' -or
   ($tempoPlan.ResourceRows.Name -join ',') -cne 'Beacon,Swell,Flare'){throw 'Unexpected TempoDuel resources.'}
Confirm-Refusal {Get-FixtureMenu DM YES -Profile TempoDuel} 'lacks API 4'
[IO.File]::AppendAllText($guard,' ModArena.catalog.v4')
Confirm-Refusal {Get-FixtureMenu DM YES -Profile TempoDuel} 'lacks API 4'
$resourceHeader="$fixture\Project\Source\ModArena\ArenaResources.h"
[IO.File]::WriteAllText($resourceHeader,'fixture')
if(Test-ArenaResourceSource "$fixture\Project" -Pinned){throw 'New source admitted with an old manifest.'}
$resourceInputs=@("$((Get-FileHash $guard).Hash) Source\ModArena\ArenaModBrowser.cpp",$artInputs[1],
    "$((Get-FileHash $resourceHeader).Hash) Source\ModArena\ArenaResources.h")
[IO.File]::WriteAllLines("$fixture\Project\inputs.txt",[string[]]$resourceInputs)
if(!(Test-ArenaResourceSource "$fixture\Project" -Pinned)){throw 'API 4 snapshot rejected.'}
foreach($file in $resourceHeader,$artHeader,$guard){
    $savedText=[IO.File]::ReadAllText($file)
    [IO.File]::AppendAllText($file,'changed')
    if(Test-ArenaResourceSource "$fixture\Project" -Pinned){throw 'Unpinned API 4 snapshot accepted.'}
    [IO.File]::WriteAllText($file,$savedText)
}
Confirm-Refusal {Assert-ArenaResourceImage $config} 'lacks API 4'
$config.Labels['io.modarena.resources']='charges-v1'
Confirm-Refusal {Assert-ArenaResourceImage $config} 'lacks API 4'
$config.Env+='MODARENA_RESOURCES=charges-v1'
Assert-ArenaResourceImage $config
Confirm-Refusal {Assert-ArenaResourceImage @{Labels=$config.Labels;Env=@('MODARENA_RESOURCES=charges-v1')}} 'lacks API 3'
foreach($mode in 'DM','TDM','CTF'){
    $job=Get-FixtureMenu $mode YES -Profile TempoDuel
    if($job.CommunityId -cne 'TempoDuel' -or $job.HostReceipt -cne $tempoPlan.Receipt -or
       $job.HostReview -cne $tempoPlan.Review -or ($job|ConvertTo-Json) -match 'Beacon|59D9DA|0:0|charges|seconds'){
        throw 'The resource approval must pass only the ID and exact review pins.'
    }
}
Confirm-Refusal {Get-FixtureMenu DM no -Profile TempoDuel} 'canceled'
$tempoStage=New-ArenaHostStage TempoDuel $mods $tempoPlan.Receipt $tempoPlan.Review
try{
    if($tempoStage.CatalogResources -cne $canonical -or ($tempoStage.ResourceRows.Charges -join ',') -cne '0,4,16' -or
       (Compare-Object @('TempoDuel.profile.json','TempoDuel.profile.json.pin') $tempoStage.Names)){throw 'Wrong resource stage.'}
    foreach($change in @($tempo.Replace('"charges": 4','"charges": 5'),$tempo.Replace('"seconds": 5','"seconds": 6'))){
        Set-TestCatalog $change TempoDuel
        Confirm-Refusal {New-ArenaHostStage TempoDuel $mods $tempoPlan.Receipt $tempoPlan.Review} 'files changed'
    }
    $copy=Get-ArenaReceiptPlan TempoDuel $tempoStage.Path
    if($copy.Review -cne $tempoPlan.Review -or $copy.CatalogResources -cne $canonical){throw 'Frozen resources mutated.'}
}finally{Remove-ArenaHostStage $tempoStage}
if([IO.Directory]::Exists($tempoStage.Path)){throw 'Resource cleanup failed.'}
function Confirm-ResourceRefusal([string]$Raw,[string]$ErrorPart){
    Set-TestCatalog $Raw TempoDuel
    Confirm-Refusal {Get-ArenaReceiptPlan TempoDuel $mods} $ErrorPart
}
foreach($v in '4.0','4e0','04','-1','100','true','null','"4"','[4]'){
    Confirm-ResourceRefusal ($tempo.Replace('"charges": 4','"charges": '+$v)) 'integers'
}
Confirm-ResourceRefusal ($tempo.Replace('"api": 4','"api": 4.0')) 'integers'
Confirm-ResourceRefusal ($tempo.Replace('"charges": 0','"charges": -0')) 'integers'
Confirm-ResourceRefusal ($tempo.Replace('"seconds": 5','"seconds": 5e0')) 'integers'
Confirm-ResourceRefusal ($tempo.Replace('"charges": 4','"charges": 0')) '1 to 99'
Confirm-ResourceRefusal ($tempo.Replace('"charges": 0','"charges": 1')) 'for pulse'
Confirm-ResourceRefusal ($tempo.Replace('"seconds": 0','"seconds": 2')) 'for pulse'
foreach($v in '0','1','61'){Confirm-ResourceRefusal ($tempo.Replace('"seconds": 5','"seconds": '+$v)) '2 to 60'}
Confirm-ResourceRefusal ($tempo.Replace('"burst"','"orbit"')) 'zero charges for orbit'
Confirm-ResourceRefusal ($tempo.Replace('"charges": 4','"charges": 4,"charges": 4')) 'members'
Confirm-ResourceRefusal ($tempo.Replace('"seconds": 8','"seconds": 8,"extra": 1')) 'members'
Confirm-ResourceRefusal ($tempo.Replace('"charges": 4','"Charges": 4')) 'resource row'
Confirm-ResourceRefusal ($tempo.Replace('"resources"','"Resources"')) 'one resource row'
Confirm-ResourceRefusal ($tempo.Replace('"art"','"Art"')) 'one art row'
Confirm-ResourceRefusal ($tempo.Replace('Beacon','Swell')) 'art name'
Confirm-ResourceRefusal ($tempo.Replace('"api": 4','"api": 3')) 'arena@1'
Confirm-ResourceRefusal ($glyph.Replace('GlyphDuel','TempoDuel').Replace('"api": 3','"api": 4')) 'arena@1'
$variant=ConvertFrom-Json -InputObject $tempo
$variant.catalog.resources=@($variant.catalog.resources[0],$variant.catalog.resources[1])
Confirm-ResourceRefusal ($variant|ConvertTo-Json -Depth 6) 'members'
$variant.catalog.actions=@('pulse','orbit')
$variant.catalog.art=@($variant.catalog.art[0],$variant.catalog.art[1])
$variant.catalog.resources[1].charges=0
$variant.catalog.resources[1].seconds=2
$variant.dependencies=@(@{id='Glide';version='1.0.0'})
$variant.rights='Contains "seconds": 4.0 in a string.'
Set-TestCatalog (($variant|ConvertTo-Json -Depth 6).Replace('"charges"','"ch\u0061rges"')) TempoDuel
$orbitPlan=Get-ArenaReceiptPlan TempoDuel $mods
if($orbitPlan.CatalogResources -cne '0:0|0:2' -or $orbitPlan.CatalogMask -ne 9 -or
   $orbitPlan.Receipt -cne (('a'*64)+','+('f'*64))){throw 'Sparse resources or numeric parent failed.'}
$variant.catalog.resources[1].seconds=1
Confirm-ResourceRefusal ($variant|ConvertTo-Json -Depth 6) '2 to 60'
Set-TestCatalog ($tempo.Replace('"charges": 4','"charges": 1').Replace('"seconds": 5','"seconds": 2').Replace('"charges": 16','"charges": 99').Replace('"seconds": 8','"seconds": 60')) TempoDuel
if((Get-ArenaReceiptPlan TempoDuel $mods).CatalogResources -cne '0:0|1:2|99:60'){throw 'Resource boundaries rejected.'}
Set-TestCatalog $tempo TempoDuel
Add-TestRecipe ResourceChild TempoDuel
Confirm-Refusal {Get-ArenaReceiptPlan ResourceChild $mods} 'Only the final'
foreach($oldPlan in $preview,$catalogPlan,$artPlan){
    if((Get-ArenaReceiptPlan $oldPlan.Id $mods).Review -cne $oldPlan.Review){throw 'API 4 changed an older review.'}
}
# API 5 keeps the reviewed resource and art contract.
$cadence=[IO.File]::ReadAllText((Join-Path (Split-Path $PSScriptRoot -Parent) 'Mods\Fixtures\CadenceDuel.profile.json'))
Set-TestCatalog $cadence CadenceDuel
$intervalPlan=Get-ArenaReceiptPlan CadenceDuel $mods
if($intervalPlan.CatalogIntervals -cne '700:920|850:1200|125:240' -or $intervalPlan.CatalogResources -cne '0:0|4:5|16:8' -or
   ($intervalPlan.IntervalRows.Action -join ',') -cne 'pulse,fan,burst'){throw 'Unexpected input timings.'}
Confirm-Refusal {Get-FixtureMenu DM YES -Profile CadenceDuel} 'lacks API 5'
[IO.File]::AppendAllText($guard,' ModArena.catalog.v5')
$intervalHeader="$fixture\Project\Source\ModArena\ArenaIntervals.h"
[IO.File]::WriteAllText($intervalHeader,'fixture')
if(Test-ArenaIntervalSource "$fixture\Project" -Pinned){throw 'Unpinned action timings accepted.'}
$inputList=@("$((Get-FileHash $guard).Hash) Source\ModArena\ArenaModBrowser.cpp",$artInputs[1],$resourceInputs[2],
    "$((Get-FileHash $intervalHeader).Hash) Source\ModArena\ArenaIntervals.h")
[IO.File]::WriteAllLines("$fixture\Project\inputs.txt",$inputList)
if(!(Test-ArenaIntervalSource "$fixture\Project" -Pinned)){throw 'Pinned timing support missing.'}
Confirm-Refusal {Assert-ArenaIntervalImage $config} 'lacks API 5'
$config.Labels.'io.modarena.intervals'='intervals-v1'
Confirm-Refusal {Assert-ArenaIntervalImage $config} 'lacks API 5'
$config.Env+='MODARENA_INTERVALS=intervals-v1'
Assert-ArenaIntervalImage $config
foreach($mode in 'DM','TDM','CTF'){
    $job=Get-FixtureMenu $mode YES -Profile CadenceDuel
    if($job.HostReview -cne $intervalPlan.Review -or ($job|ConvertTo-Json) -match 'primaryMs|alternateMs|700:920'){
        throw 'Host must pass approval, not raw interval data.'
    }
}
$stage5=New-ArenaHostStage CadenceDuel $mods $intervalPlan.Receipt $intervalPlan.Review
try{
    if($stage5.CatalogIntervals -cne $intervalPlan.CatalogIntervals){throw 'Missing intervals in host stage'}
    Set-TestCatalog ($cadence.Replace('"primaryMs": 850','"primaryMs": 851')) CadenceDuel
    Confirm-Refusal {New-ArenaHostStage CadenceDuel $mods $intervalPlan.Receipt $intervalPlan.Review} 'files changed'
}finally{Remove-ArenaHostStage $stage5}
foreach($v in '79','3001','300.0','3e2','-1','null','"300"'){
    Set-TestCatalog ($cadence.Replace('"primaryMs": 700','"primaryMs": '+$v)) CadenceDuel
    Confirm-Refusal {Get-ArenaReceiptPlan CadenceDuel $mods} 'integer'
}
Set-TestCatalog ($cadence.Replace('"primaryMs": 850','"primaryMs": 850,"primaryMs": 851')) CadenceDuel
Confirm-Refusal {Get-ArenaReceiptPlan CadenceDuel $mods} 'duplicate'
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
"PASS host prompts, API 1 to 5 reviews, artwork and resource limits and disclosure, frozen managed receipts, approval, rollback, four-level plans, staging isolation, cleanup and refusal cases. $fixture"
