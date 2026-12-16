# Shared offline generator and verifier. Only the local, reviewed template can
# contribute executable text. The ID is the sole substitution into C++.
. (Join-Path $PSScriptRoot 'ModProfiles.ps1')

function Get-ArenaTextDigest([string]$Text) {
    [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes($Text)))
}

function Get-ArenaConversion([string]$Recipe,[string]$ModsRoot,[int]$Switches) {
    $source=Read-ArenaFile $Recipe
    Assert-ArenaSchema $source $recipeSchema $Recipe
    $id=($source | ConvertFrom-Json -AsHashtable).id
    if($id -cnotmatch '\A[A-Z][A-Za-z0-9]{2,31}\z'){
        throw '/id must start with an uppercase ASCII letter and contain 3 to 32 letters or digits for this conversion.'
    }
    $temp=[IO.Directory]::CreateTempSubdirectory('ModArena-Conversion-').FullName
    try {
        # Validate the same immutable input used for the class name.
        [IO.File]::WriteAllText("$temp/input.json",$source)
        $resolved=& (Join-Path $PSScriptRoot 'New-ModProfile.ps1') -ModsRoot $ModsRoot -Recipe "$temp/input.json" -OutputDirectory $temp
        $files=[ordered]@{
            'recipe.json'=$source
            "Mods/$id.ini"=[IO.File]::ReadAllText("$temp/$id.ini")
            "Mods/$id.mod.json"=[IO.File]::ReadAllText("$temp/$id.mod.json")
        }
    } finally {
        foreach($name in 'input.json',"$id.ini","$id.mod.json"){
            $path=Join-Path $temp $name
            if(Test-Path -LiteralPath $path){Remove-Item -LiteralPath $path}
        }
        [IO.Directory]::Delete($temp)
    }
    $templates=[ordered]@{
        'Mode.h'='D00A1BBD5F56489A0EAF28FE868935750CD5EDD1355BA57E78EAB8ACF21B0D7D'
        'Mode.cpp'='54D5E8E8CC8DAC7FE7A3661687E1DC342184A943FD851977A9E5B9CBB8BF51AE'
        'Rules.h'='07A2290F0F05426836FCFD52C48CE1DCFC01B4CDEB42E0071DBBC64893316BF4'
    }
    $stem="Field$id"
    $fingerprints=[ordered]@{}
    foreach($template in $templates.GetEnumerator()){
        $text=(Read-ArenaFile "$PSScriptRoot/ModSamples/Alternator/$($template.Key).in").Replace([string][char]13,'')
        if((Get-ArenaTextDigest $text) -cne $template.Value){throw "Unrecognized template $($template.Key). Review the source and its version."}
        $name="Source/ModArena/Conversion/$id/$stem$($template.Key)"
        $files[$name]=$text.Replace('__ID__',$id)
        $fingerprints[$name]=Get-ArenaTextDigest $files[$name]
    }
    $mode=$stem+'Mode'
    $url="/Engine/Maps/Entry?game=/Script/ModArena.$($mode)?Profile=$($id)?Mode=DM?Switches=$Switches"
    $contract="Alternator/1|$($resolved.order)|$($resolved.rulesHash)|$Switches|$($fingerprints.Values -join '|')"
    $hashes=[ordered]@{}
    foreach($entry in $files.GetEnumerator()){$hashes[$entry.Key]=Get-ArenaTextDigest $entry.Value}
    $plan=[ordered]@{
        format=1
        template='Alternator/1'
        id=$id
        version=$resolved.version
        order=$resolved.order
        switches=$Switches
        rulesHash=$resolved.rulesHash
        conversionHash=(Get-ArenaTextDigest $contract)
        mapUrl=$url
        sha256=$hashes
    }
    $files['review.json']=($plan | ConvertTo-Json -Depth 5).Replace([string][char]13,'')+[char]10
    return @{files=$files;plan=$plan}
}

function Test-ArenaConversionFolder([string]$Folder,[string]$ModsRoot) {
    $root=Get-Item -LiteralPath $Folder
    if(!$root.PSIsContainer -or $root.LinkType){throw 'Choose a local, unlinked conversion folder.'}
    $source=Read-ArenaFile "$Folder/review.json"
    $review=$source | ConvertFrom-Json -AsHashtable
    if($review.format -ne 1 -or $review.template -cne 'Alternator/1'){throw 'Unsupported conversion format or template.'}
    if($review.switches -isnot [long] -or $review.switches -lt 0 -or $review.switches -gt 15){throw 'Expected an integer switches mask from 0 to 15.'}
    $expected=Get-ArenaConversion "$Folder/recipe.json" $ModsRoot $review.switches
    $pending=[Collections.Generic.Stack[string]]::new()
    $pending.Push($root.FullName)
    $count=0
    while($pending.Count){
        foreach($item in Get-ChildItem -LiteralPath $pending.Pop() -Force){
            $name=[IO.Path]::GetRelativePath($root.FullName,$item.FullName).Replace('\','/')
            if($item.LinkType){throw "Linked content rejected $name"}
            if($item.PSIsContainer){
                if($name -cnotin @('Mods','Source','Source/ModArena','Source/ModArena/Conversion',"Source/ModArena/Conversion/$($expected.plan.id)")){
                    throw "Unexpected directory $name"
                }
                $pending.Push($item.FullName)
                continue
            }
            if($name -cnotin $expected.files.Keys){throw "Unrecognized file $name. Only generated data and reviewed source are supported."}
            if($item.Length -gt 65536 -or (Get-FileHash -LiteralPath $item.FullName).Hash -cne (Get-ArenaTextDigest $expected.files[$name])){
                throw "Content mismatch in $name. Check local dependencies and regenerate the bundle."
            }
            ++$count
        }
    }
    if($count -ne $expected.files.Count){throw 'Missing conversion file. Generate a fresh bundle.'}
    return $expected.plan
}
