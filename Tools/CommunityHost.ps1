#requires -Version 5.1
# Unreal's FHistory verifies BLAKE3, effective numeric rules and stock catalog identity.
# The launcher previews and freezes bytes. It never executes a recipe.
function Get-ArenaCommunityRoot {
    Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'ModArena\Saved\CommunityMods'
}

function Assert-ArenaHostId([string]$Id){
    if($Id -cnotmatch '\A[A-Za-z0-9_-]{1,40}\z' -or $Id -match '^(Community_|(Foundry|Orbit|Surge|SaltRun|CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])$)'){
        throw 'Expected a community profile ID from Mods.'
    }
}

function Assert-ArenaHostDirectory([string]$Path){
    if($Path -notmatch '^[A-Za-z]:[\\/]' -or ![IO.Directory]::Exists($Path)){throw 'Install the profile through Mods before hosting.'}
    for($dir=[IO.DirectoryInfo]::new($Path);$dir;$dir=$dir.Parent){
        if($dir.Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Community profile directories cannot be links.'}
    }
}

function Read-ArenaHostFile([string]$Path,[int]$Limit){
    $file=[IO.FileInfo]::new($Path)
    if(!$file.Exists){throw "Missing reviewed file $($file.Name). Install it through Mods."}
    if($file.Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Linked community files are not supported.'}
    $stream=$file.Open([IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try{
        if($stream.Length -lt 1 -or $stream.Length -gt $Limit){throw 'Invalid community file size.'}
        $bytes=([IO.BinaryReader]::new($stream)).ReadBytes([int]$stream.Length)
        if($bytes.Length -ne $stream.Length){throw 'Community file changed. Review again.'}
        $text=[Text.UTF8Encoding]::new($false,$true).GetString($bytes)
        if($text[0] -eq [char]0xfeff){$text=$text.Substring(1)}
        if($text.Contains([char]0)){throw 'Invalid text in community file.'}
        [pscustomobject]@{Bytes=$bytes;Text=$text}
    }finally{$stream.Dispose()}
}

function Get-ArenaReceiptPlan([string]$CommunityId,[string]$Root=(Get-ArenaCommunityRoot)){
    Assert-ArenaHostId $CommunityId
    Assert-ArenaHostDirectory $Root
    $seen=@{}
    $items=@()
    $files=@{}
    $id=$CommunityId
    $required=''
    $catalog=''
    $catalogMask=0
    $catalogNames=@()
    $versionPattern='\A(?:0|[1-9][0-9]{0,5})(?:\.(?:0|[1-9][0-9]{0,5})){2}\z'
    while($true){
        Assert-ArenaHostId $id
        if($seen.ContainsKey($id) -or $seen.Count -ge 4){throw 'Cyclic community chain or more than four profiles.'}
        $seen[$id]=$true
        $name="$id.profile.json"
        $matchesByName=@([IO.Directory]::EnumerateFiles($Root,'*.profile.json')|Where-Object {[IO.Path]::GetFileName($_) -eq $name})
        if($matchesByName.Count -ne 1){throw "Missing or ambiguous community profile $id."}
        $name=[IO.Path]::GetFileName($matchesByName[0])
        if($name -cnotmatch '\A[A-Za-z0-9_-]{1,40}\.profile\.json\z'){throw 'Unexpected recipe filename.'}
        $path=Join-Path $Root $name
        $initial=Read-ArenaHostFile $path 65536
        $files[$name]=$initial.Bytes
        $active=$null
        # Discovery always describes the original. Copy it, the original
        # receipt and the newest upgrade only. Never copy the fallback slot.
        foreach($ext in '.pin','.a','.b'){
            if($ext -ne '.pin' -and ![IO.File]::Exists($path+$ext)){continue}
            $record=Read-ArenaHostFile ($path+$ext) (65536+1400)
            $parts=$record.Text -split "\n",5
            if($parts.Count -ne 5 -or $parts[0] -cnotmatch '\A[0-9a-fA-F]{64}\z' -or
               $parts[1] -cnotmatch '\A(0|[1-9][0-9]{0,8})\z' -or $parts[3] -cnotmatch '\A[0-9a-fA-F]{64}\z'){
                throw "Invalid receipt for $id."
            }
            $serial=[int]$parts[1]
            $slot=if(!$serial){'.pin'}elseif($serial % 2){'.a'}else{'.b'}
            if($slot -cne $ext){throw "Invalid receipt slot for $id."}
            if(!$serial){
                if(!$initial.Text.Equals($parts[4],[StringComparison]::Ordinal)){throw "Original recipe changed for $id."}
                $files["$name.pin"]=$record.Bytes
            }
            if(!$active -or $serial -gt $active.Serial){
                $active=@{Serial=$serial;Digest=$parts[3].ToLowerInvariant();Origin=$parts[2];Text=$parts[4];Slot=$slot;Bytes=$record.Bytes}
            }
        }
        if($active.Serial){$files[$name+$active.Slot]=$active.Bytes}
        try{$recipe=ConvertFrom-Json -InputObject $active.Text -ErrorAction Stop}catch{throw "Invalid recipe for $id."}
        if($recipe.api -isnot [ValueType] -or $recipe.api -is [bool] -or $recipe.api -notin 1,2 -or
           $recipe.id -isnot [string] -or $recipe.id -ne $id -or
           $recipe.version -isnot [string] -or $recipe.version -cnotmatch $versionPattern -or
           $recipe.dependencies -isnot [array] -or $recipe.dependencies.Count -gt 1 -or
           $recipe.rules -isnot [pscustomobject] -or @($recipe.PSObject.Properties).Count -ne (6+$recipe.api)){
            throw "Invalid API 1 or 2 recipe for $id."
        }
        if($recipe.api -eq 2){
            if($required){throw 'Only the final profile can select an arena catalog.'}
            $selection=$recipe.catalog
            if($selection -isnot [pscustomobject] -or @($selection.PSObject.Properties).Count -ne 2 -or
               'catalog' -cnotin $recipe.PSObject.Properties.Name -or 'version' -cnotin $selection.PSObject.Properties.Name -or
               'actions' -cnotin $selection.PSObject.Properties.Name -or $selection.version -isnot [string] -or
               $selection.version -cne 'arena@1' -or $selection.actions -isnot [array] -or
               $selection.actions.Count -lt 2 -or $selection.actions.Count -gt 8){
                throw "Expected an arena@1 catalog with two to eight actions for $id."
            }
            $catalog='arena@1'
            $ids=@('pulse','fan','burst','orbit','bounce','splash','channel','focus','field')
            $labels=@('PULSE','TIDE','NOVA','FLUX','COMET','VORTEX','ARC','PRISM','ECLIPSE')
            $previous=-1
            foreach($action in $selection.actions){
                if($action -isnot [string]){throw 'Expected a stock action ID.'}
                $slot=[Array]::IndexOf($ids,$action)
                if($slot -le $previous -or ($previous -eq -1 -and $slot -ne 0)){
                    throw 'Use unique stock actions in order starting with pulse.'
                }
                $catalogMask=$catalogMask -bor (1 -shl $slot)
                $catalogNames+=$labels[$slot]
                $previous=$slot
            }
        }
        Assert-ArenaHostId $recipe.id
        if($required -and $recipe.version -cne $required){throw "Expected $id@$required. Review the dependency in Mods."}
        foreach($field in $recipe.author,$recipe.rights){
            if($field -isnot [string] -or !$field.Trim() -or $field.Length -gt 512 -or $field -match '[\p{Cc}\p{Cf}\p{Zl}\p{Zp}]'){
                throw "Invalid author or rights for $id."
            }
        }
        if($active.Origin -cne 'local' -and ($active.Origin.Length -gt 1024 -or $active.Origin -notmatch '\Ahttps://github\.com/[A-Za-z0-9_./-]+\z')){
            throw "Unknown profile source for $id."
        }
        $settings=foreach($rule in $recipe.rules.PSObject.Properties){
            if($rule.Name -cnotin 'Speed','Gravity','JumpSpeed','AirAccel','GroundAccel','Friction','Fov','Spray','Goal','BotDelay' -or
               $rule.Value -isnot [ValueType] -or $rule.Value -is [bool]){throw "Expected numeric rules for $id."}
            "$($rule.Name)=$($rule.Value)"
        }
        if(!$settings){throw "No rules for $id."}
        $items=@([pscustomobject]@{Id=$recipe.id;Version=$recipe.version;Author=$recipe.author;Rights=$recipe.rights;
            Origin=$active.Origin;Receipt=$active.Digest;Rules=$settings -join ', '})+$items
        if(!$recipe.dependencies.Count){break}
        $parent=$recipe.dependencies[0]
        if($parent.id -isnot [string] -or $parent.version -isnot [string] -or $parent.version -cnotmatch $versionPattern -or
           @($parent.PSObject.Properties).Count -ne 2){throw "Invalid parent of $id."}
        $id=$parent.id
        $required=$parent.version
        if($id -eq 'Foundry'){
            if($required -cne '1.0.0'){throw 'Only bundled Foundry 1.0.0 is supported.'}
            break
        }
    }
    # Bind the exact bytes previewed, including source and generation.
    $hash=[Security.Cryptography.SHA256]::Create()
    try{
        $digests=foreach($key in $files.Keys|Sort-Object -CaseSensitive){
            $key+' '+[BitConverter]::ToString($hash.ComputeHash($files[$key]))
        }
        $stamp=[BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes(($digests -join '|')))).Replace('-','')
        [pscustomobject]@{Id=$items[-1].Id;Items=$items;Foundry=($id -eq 'Foundry');Files=$files;
            Receipt=($items.Receipt -join ',');Review=$stamp;
            Catalog=$catalog;CatalogMask=$catalogMask;CatalogNames=($catalogNames -join ', ')}
    }finally{$hash.Dispose()}
}

function New-ArenaHostStage([string]$CommunityId,[string]$Root,[string]$Receipt,[string]$Review){
    $plan=Get-ArenaReceiptPlan $CommunityId $Root
    if($plan.Receipt -cne $Receipt -or ($Review -and $Review -cne $plan.Review)){throw 'Community files changed. Review the current plan before hosting.'}
    $temp=[IO.Path]::GetTempPath()
    Assert-ArenaHostDirectory $temp
    if($temp -match '[,"\r\n]'){throw 'Choose a local temporary folder without commas or quotes.'}
    $folder=Join-Path $temp ('ModArenaHost-'+[guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $folder -ErrorAction Stop | Out-Null
    $stage=[pscustomobject]@{Path=$folder;Names=@($plan.Files.Keys);Id=$plan.Id;
        Catalog=$plan.Catalog;CatalogMask=$plan.CatalogMask;CatalogNames=$plan.CatalogNames}
    try{
        foreach($key in $stage.Names){
            $stream=[IO.File]::Open((Join-Path $folder $key),'CreateNew','Write','None')
            try{$stream.Write($plan.Files[$key],0,$plan.Files[$key].Length)}finally{$stream.Dispose()}
        }
        return $stage
    }catch{Remove-ArenaHostStage $stage; throw}
}

function Remove-ArenaHostStage($Stage){
    if(!$Stage){return}
    $root=[IO.Path]::GetTempPath().TrimEnd('\','/')
    $dir=[IO.DirectoryInfo]::new($Stage.Path)
    if($dir.Parent.FullName -ne $root -or $dir.Name -cnotmatch '\AModArenaHost-[0-9a-f]{32}\z'){throw 'Unexpected staging directory.'}
    Assert-ArenaHostDirectory $dir.FullName
    foreach($name in $Stage.Names){
        if($name -cnotmatch '\A[A-Za-z0-9_-]{1,40}\.profile\.json(?:\.(?:pin|a|b))?\z'){throw 'Unexpected staged name.'}
        [IO.File]::Delete((Join-Path $dir.FullName $name))
    }
    [IO.Directory]::Delete($dir.FullName,$false)
}
