# An authenticated GitHub request function is provided by the caller. No credentials are written here.
[CmdletBinding()]
param([switch]$Apply, [scriptblock]$Request)
$ErrorActionPreference='Stop'
$path=Join-Path $PSScriptRoot '..\Planning\BACKLOG.md'
$rows=@(& (Join-Path $PSScriptRoot 'Backlog.ps1') -All -Path $path)
$epics=[ordered]@{}
$checks=@{}
foreach($line in Get-Content -LiteralPath $path -Encoding UTF8){
    if($line -match '^## \d+ · ([A-Z]+) · (.+)$'){
        $code=$Matches[1]
        if($epics.Contains($code)){throw "Repeated epic $code"}
        $epics[$code]=@{Title=$Matches[2];Summary='';Stories=@()}
    }elseif($line -match '^\| \['){
        $cells=$line.Trim('|').Split('|') | ForEach-Object {$_.Trim()}
        $id=$cells[1]
        if(!$code -or $id -notlike "$code-*"){throw "Check parent of $id"}
        $checks[$id]=$cells[4]
        $epics[$code].Stories+=($rows | Where-Object ID -eq $id)
    }elseif($code -and !$epics[$code].Summary -and $line.Trim()){
        $epics[$code].Summary=$line
    }
}
if($checks.Count -ne $rows.Count){throw 'Unmapped tickets'}
foreach($e in $epics.Values){if(!$e.Stories.Count -or !$e.Summary){throw "Empty epic $($e.Title)"}}
foreach($r in $rows){if($r.Status -eq 'Done' -and $r.OwnerOrEvidence -in @('','—','-')){throw "Missing evidence $($r.ID)"}}
$specs=@{}
foreach($spec in Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot '../Planning/Specs') -Filter '*.md' -File){
    $id=$spec.BaseName
    if(!$checks.ContainsKey($id)){throw "Unknown specification $id"}
    $specs[$id]=(Get-Content -LiteralPath $spec.FullName -Raw -Encoding UTF8).Trim().Replace("`r","")
    if($specs[$id].Length -lt 180){throw "Incomplete specification $id"}
}
$done=@($rows | Where-Object Status -eq Done).Count
Write-Output "$($epics.Count) epics, $($rows.Count) stories, $done verified"
if(!$Apply){return}
if(!$Request){throw 'Supply a repository-scoped request adapter. See Planning/ISSUES.md.'}
function Invoke-Tracker([string]$Route,[string]$Verb='GET',$Data=$null){
    if($Route -notmatch '^ModArena(?:/(?:issues|labels)(?:/\d+(?:/sub_issues)?)?(?:\?[-a-z0-9_=&]+)?)?$'){throw 'Invalid route'}
    if($Verb -ne 'GET'){Start-Sleep -Milliseconds 1250}
    & $Request $Route $Verb $Data
}
$repo=Invoke-Tracker 'ModArena'
if($repo.id -ne 1482646404 -or !$repo.private -or $repo.full_name -cne 'lommaj/ModArena' -or !$repo.has_issues){throw 'Wrong project, privacy or issue setting'}
$labels=(Invoke-Tracker 'ModArena/labels?per_page=100').name
foreach($pair in @(@('ModArena','12636C'),@('story','3560A3'),@('epic','5234AB'))){
    if($pair[0] -notin $labels){$null=Invoke-Tracker 'ModArena/labels' POST @{name=$pair[0];color=$pair[1]}}
}
$known=@{}
for($page=1;;$page++){
    $list=@(Invoke-Tracker "ModArena/issues?state=all&per_page=100&page=$page" | ForEach-Object {$_})
    foreach($issue in $list){
        if(!$issue.pull_request -and 'ModArena' -in $issue.labels.name -and $issue.body -match '^<!-- modarena:([A-Z]+(?:-\d+)?) -->'){
            $key=$Matches[1]
            if($known.ContainsKey($key)){throw "Two issues tagged $key"}
            $known[$key]=$issue
        }
    }
    if($list.Count -lt 100){break}
}
function Set-TrackerItem($Key,$Title,$Description,$Kind,$Complete){
    $item=$known[$Key]
    $end='<!-- /modarena -->'
    $body="<!-- modarena:$Key -->`n$Description`n$end"
    if(!$item){
        $item=Invoke-Tracker 'ModArena/issues' POST @{title=$Title;body=$body;labels=@('ModArena',$Kind)}
        $known[$Key]=$item
    }
    if(!$item.number -or $item.body.IndexOf($end) -lt 0){throw "Missing marker on $Key"}
    $changes=@{}
    $newBody=$body+$item.body.Substring($item.body.IndexOf($end)+$end.Length)
    if($newBody -cne $item.body.Replace("`r","")){$changes.body=$newBody}
    if($item.title -cne $Title){$changes.title=$Title}
    if($Complete -and $item.state -eq 'open'){$changes.state='closed';$changes.state_reason='completed'}
    if(!$Complete -and $item.state -eq 'closed'){$changes.state='open'}
    if($changes.Count){$item=Invoke-Tracker "ModArena/issues/$($item.number)" PATCH $changes}
    $known[$Key]=$item
    Write-Output "$Key #$($item.number) $($item.state)"
}
foreach($code in $epics.Keys){
    $ep=$epics[$code]
    $summary="$($ep.Summary)`n`n## Completion`nComplete the linked UE5 stories and record each acceptance result. Player approvals stay open until reviewed."
    $title="[UE5][$code] $($ep.Title)"
    $complete=!@($ep.Stories|Where-Object Status -ne Done).Count
    if(!$known[$code] -or !$complete){Set-TrackerItem $code $title $summary epic $false}
    $n=$known[$code].number
    $children=@(Invoke-Tracker "ModArena/issues/$n/sub_issues?per_page=100" | ForEach-Object {$_})
    foreach($r in $ep.Stories){
        $id=$r.ID
        $body="Part of #$n"
        if($specs[$id]){$body+="`n`n$($specs[$id])"}
        $body+="`n`n## Acceptance`n$($checks[$id])"
        if($r.Needs.Count){$body+="`n`n## Dependencies`n$($r.Needs -join ', ')"}
        $body+="`n`n## Progress`n$($r.Status)"
        if($r.OwnerOrEvidence -notin @('—','-','')){
            $note=$r.OwnerOrEvidence -replace '\[([^\]]+)\]\(\.\./([^)]+)\)', '$1 (local UE5 project, $2)'
            $body+="`n`n$note"
        }
        Set-TrackerItem $id "[UE5][$id] $($r.Title)" $body story ($r.Status -eq 'Done')
        if($known[$id].id -notin $children.id){
            $null=Invoke-Tracker "ModArena/issues/$n/sub_issues" POST @{sub_issue_id=$known[$id].id}
        }
    }
    $linked=@(Invoke-Tracker "ModArena/issues/$n/sub_issues?per_page=100"|ForEach-Object {$_})
    foreach($r in $ep.Stories){if($known[$r.ID].id -notin $linked.id){throw "Missing link $($r.ID)"}}
    if($complete){Set-TrackerItem $code $title $summary epic (!@($linked|Where-Object state -ne closed).Count)}
}
