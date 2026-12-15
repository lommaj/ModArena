$schemas=Join-Path $PSScriptRoot '..\Mods'
$profileSchema=Join-Path $schemas 'manifest.schema.json'
$hostSchema=Join-Path $schemas 'host.schema.json'
$recipeSchema=Join-Path $schemas 'profile.schema.json'
$ruleSpecs=(Get-Content -LiteralPath $recipeSchema -Raw | ConvertFrom-Json -AsHashtable).properties.rules.properties
$validKeys=[string[]]$ruleSpecs.Keys

function Read-ArenaFile([string]$Path) {
    $item=Get-Item -LiteralPath $Path -ErrorAction SilentlyContinue
    if(!$item -or $item.PSIsContainer -or $item.Length -lt 1 -or $item.Length -gt 65536 -or $item.LinkType){
        throw "Missing, linked or invalid file $Path (expected 1 to 65536 bytes)."
    }
    return [IO.File]::ReadAllText($item.FullName)
}

# PowerShell's JSON conversion accepts repeated property names. Reject them before
# conversion so neither the author nor the host sees a silently overwritten value.
function Assert-ArenaFields([System.Text.Json.JsonElement]$Node,[string]$At) {
    if($Node.ValueKind -eq 'Object'){
        $seen=@{}
        foreach($member in $Node.EnumerateObject()){
            if($seen.ContainsKey($member.Name)){throw "Duplicate JSON field $At/$($member.Name). Keep a single spelling and value."}
            $seen[$member.Name]=$true
            Assert-ArenaFields $member.Value "$At/$($member.Name)"
        }
    } elseif($Node.ValueKind -eq 'Array'){
        $i=0
        foreach($element in $Node.EnumerateArray()){
            Assert-ArenaFields $element "$At/$i"
            ++$i
        }
    }
}

function Assert-ArenaSchema([string]$Text,[string]$Schema,[string]$Path){
    try { $json=[System.Text.Json.JsonDocument]::Parse($Text) }
    catch {throw "Invalid JSON in $Path. $($_.Exception.GetBaseException().Message)"}
    try {Assert-ArenaFields $json.RootElement ''} finally {$json.Dispose()}
    if(!(Test-Json -Json $Text -SchemaFile $Schema -ErrorVariable problems -ErrorAction SilentlyContinue)){
        $details=foreach($problem in $problems){
            $message=$problem.Exception.Message -replace '^The JSON is not valid with the schema: ',''
            if($message -match "at '/rules/([^']+)'"){
                $rule=$Matches[1]
                if($rule -cin $validKeys){
                    $spec=$ruleSpecs[$rule]
                    $kind=if($spec.type -eq 'integer'){'an integer'}else{'a number'}
                    $message="/rules/$rule requires $kind between $($spec.minimum) and $($spec.maximum)."
                } else {$message="/rules/$rule is unknown. Choose $($validKeys -join ', ')."}
            } elseif($message -match "false schema at '([^']+)'"){
                $message="Remove unknown property $($Matches[1])."
            } elseif($message -match "at '/rules'"){
                $message="Provide at least one numeric setting in /rules. Choose $($validKeys -join ', ')."
            } elseif($message -match "/id'"){
                $message+=' Use 1-40 ASCII letters, digits, underscores or hyphens.'
            } elseif($message -match "/version'"){
                $message+=' Pin a three-part version such as 1.0.0 without leading zeroes.'
            }
            $message
        }
        throw "Invalid configuration in $Path. $($details -join ' ') See $Schema."
    }
}

function Read-ArenaDescriptor([string]$Path,[string]$Schema) {
    $text=Read-ArenaFile $Path
    Assert-ArenaSchema $text $Schema $Path
    return ConvertFrom-Json -InputObject $text -AsHashtable
}

function Resolve-ArenaProfile([string]$Folder,[string]$Name,[hashtable]$Pins,[hashtable]$Draft) {
    $state=@{active=@{};loaded=@{};values=@{};order=[Collections.Generic.List[string]]::new()}
    $files=@{}
    foreach($file in (Get-ChildItem -LiteralPath $Folder -File)){
        if($files.ContainsKey($file.Name)){ throw "Ambiguous file names in $Folder for $($file.Name)" }
        $files[$file.Name]=$file.FullName
    }

    function Visit-ArenaProfile([string]$Id,[string]$Version) {
        if($null -ne $Pins -and !$Pins.ContainsKey($Id)){ throw "Pin $Id in the host required list." }
        if($null -ne $Pins -and $Pins[$Id] -cne $Version){ throw "Version conflict for $Id. Required $Version but host pins $($Pins[$Id])." }
        if($state.active[$Id]){throw "Dependency cycle at $Id"}
        if($state.loaded[$Id]){
            if($state.loaded[$Id] -cne $Version){throw "Version conflict for $Id. Required $Version, already loaded $($state.loaded[$Id])."}
            return
        }
        if($state.active.Count + $state.loaded.Count -ge 64){throw "At most 64 profiles can be loaded. Reduce dependencies at $Id."}
        if($state.active.Count -ge 16){throw "Dependency chain too deep at $Id"}
        $state.active[$Id]=$true
        $fileName="$Id.mod.json"
        $isDraft=$null -ne $Draft -and $Draft.manifest.id -eq $Id
        if($isDraft){$doc=$Draft.manifest}
        else {
            if(!$files.ContainsKey($fileName)){throw "Missing required manifest $fileName in $Folder. Install $Id@$Version or update the dependency."}
            $doc=Read-ArenaDescriptor $files[$fileName] $profileSchema
        }
        if($doc.id -ne $Id -or $doc.kind -cne 'rules' -or $doc.entry -cne "$($doc.id).ini"){throw "Unsupported rules descriptor for $Id"}
        if($doc.version -cne $Version){throw "Wrong version for $Id in $Folder. Install $Version, found $($doc.version)."}
        $children=@{}
        foreach($dependency in $doc.dependencies){
            if($children.ContainsKey($dependency.id)){throw "Repeated dependency $($dependency.id) in $Id"}
            $children[$dependency.id]=$true
            Visit-ArenaProfile $dependency.id $dependency.version
        }
        if($isDraft){$data=$Draft.ini}
        else {
            if(!$files.ContainsKey($doc.entry)){throw "Missing rules $($doc.entry) in $Folder"}
            $data=Read-ArenaFile $files[$doc.entry]
        }
        $seen=@{}
        $section=$false
        $number=0
        foreach($line in ($data -split '\r\n|\r|\n')){
            ++$number
            $line=$line.Trim()
            if(!$line -or $line -match '^[;#]'){continue}
            if(!$section -and $line -eq '[Arena]'){ $section=$true;continue }
            if(!$section -or $line -notmatch '^([A-Za-z]+)\s*=\s*([0-9]+(?:\.[0-9]*)?|\.[0-9]+)$'){
                throw "Invalid numeric rule in $Id.ini line $number. Use one [Arena] section and unsigned decimals, for example Speed=820."
            }
            $key=$Matches[1]
            $value=$Matches[2]
            $canonicalKey=$validKeys -eq $key
            if(!$canonicalKey -or $seen.ContainsKey($key) -or $value.Length -gt 24){throw "Invalid or duplicate $key in $Id.ini line $number. Use one known key per line, with at most 24 numeric characters."}
            $seen[$key]=$true
            $state.values[$canonicalKey[0]]=$value
        }
        if(!$seen.Count){throw "No rules found in $Id"}
        $state.active.Remove($Id)
        $state.loaded[$Id]=$Version
        $state.order.Add("$($Id.ToLowerInvariant())@$Version")
    }

    $rootVersion=if($null -ne $Pins){$Pins[$Name]}else{$Draft.manifest.version}
    Visit-ArenaProfile $Name $rootVersion
    $ini="[Arena]`n"
    $keys=[string[]]$state.values.Keys
    [Array]::Sort($keys,[StringComparer]::Ordinal)
    foreach($key in $keys){ $ini+="$key=$($state.values[$key])`n" }
    $bytes=[Text.Encoding]::ASCII.GetBytes($ini)
    $digest=[Convert]::ToHexString([Security.Cryptography.MD5]::HashData($bytes)).ToLowerInvariant()
    return [pscustomobject]@{Order=($state.order -join ' -> ');Hash=$digest;Names=$state.loaded.Keys;CanonicalIni=$ini}
}
