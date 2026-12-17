# Reconstruct a natural 2v2 series from authority events, independently of its HUD.
[CmdletBinding()]
param([Parameter(Mandatory)][object[]]$Rows,[ValidateRange(3,30)][int]$Target=3)
$ErrorActionPreference='Stop'
$joins=@($Rows|Where-Object event -eq 'participant.join')
if($joins.Count -ne 4 -or @($joins.actor|Select-Object -Unique).Count -ne 4 -or
   @($joins|Where-Object value -eq 0).Count -ne 2 -or @($joins|Where-Object value -eq 1).Count -ne 2){
    throw 'Expected two active contestants per team'
}
$teams=@{}
foreach($join in $joins){$teams[[int]$join.actor]=[int]$join.value}
$frozen=@{}
$score=@(0,0)
$pending=@{}
$winner=$null
foreach($row in $Rows){
    $id=[int]$row.actor
    switch($row.event){
        'participant.spawn'{
            $pending.Remove($id)
            $frozen.Remove($id)
        }
        'objective.freeze'{
            if($pending.Count -or $teams[$id] -ne $row.value -or $frozen.ContainsKey($id)){throw "Illegal freeze at $($row.seq)"}
            $frozen[$id]=$true
        }
        'objective.thaw'{
            if(!$frozen.ContainsKey($id) -or $teams[$id] -ne $row.value){throw "Illegal thaw at $($row.seq)"}
            $frozen.Remove($id)
        }
        'score.team'{
            if(!$teams.ContainsKey($id) -or $pending.Count -or $null -ne $winner -or $frozen.ContainsKey($id)){
                throw "Illegal scoring actor at $($row.seq)"
            }
            $side=$teams[$id]
            foreach($actor in $teams.Keys){
                if($teams[$actor] -ne $side -and !$frozen.ContainsKey($actor)){throw "Point before a whole-team freeze at $($row.seq)"}
            }
            $score[$side]++
            if($row.value -ne $score[$side] -or $row.value -gt $Target){throw "Incorrect point sequence at $($row.seq)"}
            if($row.value -eq $Target){$winner=$id}
            else{foreach($actor in $teams.Keys){$pending[$actor]=$true}}
        }
        'round.win'{if($id -ne $winner -or $row.value -ne $Target){throw 'Premature or misattributed victory'}}
        'score.frags'{throw 'Freeze credited a frag'}
        'score.deaths'{throw 'Freeze credited a death'}
    }
}
if($null -eq $winner -or @($Rows|Where-Object event -eq 'round.win').Count -ne 1){
    throw 'Missing unique Freeze series victory'
}
