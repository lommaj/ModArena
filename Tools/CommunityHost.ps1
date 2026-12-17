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

function Test-ArenaArtSource([string]$Project,[switch]$Pinned){
    $dir=Join-Path $Project 'Source\ModArena'
    $browser=Join-Path $dir 'ArenaModBrowser.cpp'
    if(![IO.File]::Exists("$dir\ArenaSlotArt.h") -or ![IO.File]::Exists($browser) -or
       ![IO.File]::ReadAllText($browser).Contains('ModArena.catalog.v3')){return $false}
    if($Pinned){
        $manifest=[IO.File]::ReadAllLines("$Project\inputs.txt")
        foreach($path in 'Source\ModArena\ArenaModBrowser.cpp','Source\ModArena\ArenaSlotArt.h'){
            if("$((Get-FileHash -LiteralPath "$Project\$path").Hash) $path" -cnotin $manifest){return $false}
        }
    }
    return $true
}

function Assert-ArenaArtImage($Config){
    if($Config.Labels.'io.modarena.art' -cne 'glyphs-v1' -or 'MODARENA_ART=glyphs-v1' -cnotin $Config.Env){
        throw 'The selected server image lacks API 3 artwork support.'
    }
}

function Test-ArenaResourceSource([string]$Project,[switch]$Pinned){
    if(!(Test-ArenaArtSource $Project -Pinned:$Pinned)){return $false}
    $path='Source\ModArena\ArenaResources.h'
    if(![IO.File]::Exists("$Project\$path") -or
       ![IO.File]::ReadAllText("$Project\Source\ModArena\ArenaModBrowser.cpp").Contains('ModArena.catalog.v4')){return $false}
    if($Pinned -and "$((Get-FileHash -LiteralPath "$Project\$path").Hash) $path" -cnotin [IO.File]::ReadAllLines("$Project\inputs.txt")){return $false}
    return $true
}

function Assert-ArenaResourceImage($Config){
    Assert-ArenaArtImage $Config
    if($Config.Labels.'io.modarena.resources' -cne 'charges-v1' -or 'MODARENA_RESOURCES=charges-v1' -cnotin $Config.Env){
        throw 'The selected server image lacks API 4 resource support.'
    }
}

function Test-ArenaIntervalSource([string]$Project,[switch]$Pinned){
    if(!(Test-ArenaResourceSource $Project -Pinned:$Pinned)){return $false}
    $path='Source\ModArena\ArenaIntervals.h'
    if(![IO.File]::Exists("$Project\$path") -or
       ![IO.File]::ReadAllText("$Project\Source\ModArena\ArenaModBrowser.cpp").Contains('ModArena.catalog.v5')){return $false}
    if($Pinned -and "$((Get-FileHash -LiteralPath "$Project\$path").Hash) $path" -cnotin [IO.File]::ReadAllLines("$Project\inputs.txt")){return $false}
    return $true
}

function Assert-ArenaIntervalImage($Config){
    Assert-ArenaResourceImage $Config
    if($Config.Labels.'io.modarena.intervals' -cne 'intervals-v1' -or 'MODARENA_INTERVALS=intervals-v1' -cnotin $Config.Env){
        throw 'The selected server image lacks API 5 action timing support.'
    }
}

function Get-ArenaCatalogArt($Recipe,[string]$Raw,[string[]]$Stock){
    $selection=$Recipe.catalog
    if($selection.art -isnot [array] -or $selection.art.Count -ne $Stock.Count -or
       'art' -cnotin $selection.PSObject.Properties.Name){throw 'Expected one art row per selected action.'}
    foreach($key in 'api','id','version','author','rights','dependencies','rules','catalog'){
        if($key -cnotin $Recipe.PSObject.Properties.Name){throw 'Unexpected artwork recipe root keys.'}
    }
    # ConvertFrom-Json collapses duplicate members. Count original field tokens
    # against the closed schema, consuming escaped strings (including rights).
    $expected=8+3+3*$Stock.Count+2*$Recipe.dependencies.Count+@($Recipe.rules.PSObject.Properties).Count
    $resources=$Recipe.api -ge 4
    $timed=$Recipe.api -eq 5
    $numberCount=1+2*$Stock.Count
    if($timed){$expected+=1+2*$Stock.Count;$numberCount+=2*$Stock.Count}
    if($resources){$expected+=1+2*$Stock.Count}
    $fields=0
    $numbers=0
    foreach($token in [regex]::Matches($Raw,'("(?:[^"\\]|\\.)*")\s*(:)?')){
        if(!$token.Groups[2].Success){continue}
        ++$fields
        if(!$resources){continue}
        # Check number tokens before PowerShell can coerce -0, 4e0 or 4.0.
        # Decode escaped JSON keys the same way as the recipe reader.
        $key=$token.Groups[1].Value
        if($key.Contains('\')){$key=(ConvertFrom-Json -InputObject ('{"key":'+$key+'}')).key}
        else{$key=$key.Substring(1,$key.Length-2)}
        if($key -cin 'charges','seconds','api','primaryMs','alternateMs'){
            if($numbers -ge $numberCount){throw 'Unexpected or duplicate catalog members.'}
            $pattern=if($key -ceq 'api'){if($timed){'\A\s*5\s*[,}]'}else{'\A\s*4\s*[,}]'}}
                elseif($key -cin 'primaryMs','alternateMs'){'\A\s*[1-9][0-9]{1,3}\s*[,}]'}else{'\A\s*(?:0|[1-9][0-9]?)\s*[,}]'}
            if($Raw.Substring($token.Index+$token.Length) -cnotmatch $pattern){
                throw 'API and catalog values must be unsigned integers with no leading zeros.'
            }
            ++$numbers
        }
    }
    if($fields -ne $expected -or $Raw.Trim()[0] -ne '{'){throw 'Unexpected or duplicate catalog members.'}
    if($resources -and $numbers -ne $numberCount){throw 'Expected charges and seconds in every resource row and primaryMs and alternateMs in each interval row.'}
    $names=@{}
    $icons=@{}
    $ones=@(0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4)
    for($i=0;$i -lt $Stock.Count;++$i){
        $row=$selection.art[$i]
        if($row -isnot [pscustomobject] -or @($row.PSObject.Properties).Count -ne 3 -or
           'name' -cnotin $row.PSObject.Properties.Name -or 'rgb' -cnotin $row.PSObject.Properties.Name -or
           'icon' -cnotin $row.PSObject.Properties.Name){throw 'Expected only name, rgb and icon in each art row.'}
        if($row.name -isnot [string] -or $row.name -cnotmatch '\A[A-Z][a-z]{2,9}\z' -or $names.ContainsKey($row.name)){
            throw 'Each art name must be distinct, capitalized and 3 to 10 ASCII letters.'
        }
        if($row.rgb -isnot [string] -or $row.rgb -cnotmatch '\A[0-9A-F]{6}\z'){
            throw 'Expected six uppercase RGB hex digits.'
        }
        $r=[Convert]::ToInt32($row.rgb.Substring(0,2),16)
        $g=[Convert]::ToInt32($row.rgb.Substring(2,2),16)
        $b=[Convert]::ToInt32($row.rgb.Substring(4,2),16)
        if([Math]::Max($r,[Math]::Max($g,$b)) -lt 160 -or ($r+$g+$b) -lt 340){throw 'Art color is too dark.'}
        if($row.icon -isnot [string] -or $row.icon -cnotmatch '\A[0-9A-F]{16}\z' -or $icons.ContainsKey($row.icon)){
            throw 'Each icon must be distinct with sixteen uppercase hex digits.'
        }
        $lit=0
        foreach($digit in $row.icon.ToCharArray()){$lit+=$ones[[Convert]::ToInt32([string]$digit,16)]}
        if($lit -lt 8 -or $lit -gt 48){throw 'Each 8x8 icon must have 8 to 48 set bits.'}
        $names[$row.name]=$true
        $icons[$row.icon]=$true
        [pscustomobject]@{Stock=$Stock[$i];Action=$selection.actions[$i];Name=$row.name;Rgb=$row.rgb;Icon=$row.icon}
    }
}

function Get-ArenaCatalogResources($Selection,$Art){
    if('resources' -cnotin $Selection.PSObject.Properties.Name -or $Selection.resources -isnot [array] -or
       $Selection.resources.Count -ne $Art.Count){throw 'Expected one resource row per selected action.'}
    for($i=0;$i -lt $Art.Count;++$i){
        $row=$Selection.resources[$i]
        if($row -isnot [pscustomobject] -or @($row.PSObject.Properties).Count -ne 2 -or
           'charges' -cnotin $row.PSObject.Properties.Name -or 'seconds' -cnotin $row.PSObject.Properties.Name){
            throw 'Expected only charges and seconds in a resource row.'
        }
        $action=$Art[$i].Action
        $charges=$row.charges
        $seconds=$row.seconds
        foreach($value in $charges,$seconds){
            if($value -isnot [int] -and $value -isnot [long]){throw 'Expected resource integers.'}
        }
        if($action -ceq 'pulse'){
            if($charges -ne 0 -or $seconds -ne 0){throw 'Expected zero charges and seconds for pulse.'}
        }else{
            if($seconds -lt 2 -or $seconds -gt 60){throw "Expected 2 to 60 seconds for $action."}
            if($action -ceq 'orbit'){
                if($charges -ne 0){throw 'Expected zero charges for orbit.'}
            }elseif($charges -lt 1 -or $charges -gt 99){throw "Expected 1 to 99 charges for $action."}
        }
        [pscustomobject]@{Action=$action;Name=$Art[$i].Name;Stock=$Art[$i].Stock;Charges=$charges;Seconds=$seconds}
    }
}

function Get-ArenaCatalogIntervals($Selection,$Art){
    if($Selection.intervals -isnot [array] -or $Selection.intervals.Count -ne $Art.Count -or
       'intervals' -cnotin $Selection.PSObject.Properties.Name){throw 'Expected one interval row per selected action.'}
    for($i=0;$i -lt $Art.Count;++$i){
        $row=$Selection.intervals[$i]
        if($row -isnot [pscustomobject] -or @($row.PSObject.Properties).Count -ne 2 -or
           'primaryMs' -cnotin $row.PSObject.Properties.Name -or 'alternateMs' -cnotin $row.PSObject.Properties.Name){
            throw 'Expected primaryMs and alternateMs for every action.'
        }
        foreach($ms in $row.primaryMs,$row.alternateMs){
            if(($ms -isnot [int] -and $ms -isnot [long]) -or $ms -lt 80 -or $ms -gt 3000){throw 'Expected integer action intervals from 80 to 3000 ms.'}
        }
        [pscustomobject]@{Action=$Art[$i].Action;Name=$Art[$i].Name;PrimaryMs=$row.primaryMs;AlternateMs=$row.alternateMs}
    }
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
    $catalogArt=@()
    $resourceRows=@()
    $intervalRows=@()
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
        if($recipe.api -isnot [ValueType] -or $recipe.api -is [bool] -or $recipe.api -notin 1,2,3,4,5 -or
           $recipe.id -isnot [string] -or $recipe.id -ne $id -or
           $recipe.version -isnot [string] -or $recipe.version -cnotmatch $versionPattern -or
           $recipe.dependencies -isnot [array] -or $recipe.dependencies.Count -gt 1 -or
           $recipe.rules -isnot [pscustomobject] -or @($recipe.PSObject.Properties).Count -ne (7+[int]($recipe.api -ge 2))){
            throw "Invalid API 1, 2, 3 or 4 recipe for $id."
        }
        if($recipe.api -ge 2){
            if($required){throw 'Only the final profile can select an arena catalog.'}
            $selection=$recipe.catalog
            if($selection -isnot [pscustomobject] -or @($selection.PSObject.Properties).Count -ne $recipe.api -or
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
            if($recipe.api -ge 3){
                $catalogArt=@(Get-ArenaCatalogArt $recipe $active.Text $catalogNames)
                if($recipe.api -ge 4){$resourceRows=@(Get-ArenaCatalogResources $selection $catalogArt)}
                if($recipe.api -eq 5){$intervalRows=@(Get-ArenaCatalogIntervals $selection $catalogArt)}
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
            Receipt=($items.Receipt -join ',');Review=$stamp;ResourceRows=$resourceRows;IntervalRows=$intervalRows;
            CatalogIntervals=(($intervalRows|ForEach-Object {"$($_.PrimaryMs):$($_.AlternateMs)"}) -join '|');
            CatalogResources=(($resourceRows|ForEach-Object {"$($_.Charges):$($_.Seconds)"}) -join '|');
            Catalog=$catalog;CatalogMask=$catalogMask;CatalogNames=($catalogNames -join ', ');CatalogArt=$catalogArt}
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
        CatalogIntervals=$plan.CatalogIntervals;IntervalRows=$plan.IntervalRows;
        CatalogResources=$plan.CatalogResources;ResourceRows=$plan.ResourceRows;
        Catalog=$plan.Catalog;CatalogMask=$plan.CatalogMask;CatalogNames=$plan.CatalogNames;CatalogArt=$plan.CatalogArt}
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
