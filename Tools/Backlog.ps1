# Read-only dependency check and work queue for Planning/BACKLOG.md.
[CmdletBinding()]
param(
    [string]$Epic,
    [switch]$All,
    [string]$Path = (Join-Path $PSScriptRoot '..\Planning\BACKLOG.md')
)
$ErrorActionPreference = 'Stop'
$items = [ordered]@{}
foreach ($line in Get-Content -LiteralPath $Path -Encoding UTF8) {
    if ($line -notmatch '^\|\s*\[') { continue }
    $cells = $line.Trim('|').Split('|') | ForEach-Object { $_.Trim() }
    if ($cells.Count -ne 6 -or $cells[0] -notmatch '^\[[ x~!]\]$' -or $cells[1] -notmatch '^[A-Z]+-\d+$') {
        throw "Invalid backlog row $line"
    }
    $id = $cells[1]
    if ($items.Contains($id)) { throw "Duplicate ticket $id" }
    $needs = @()
    if ($cells[3] -ne '-') { $needs = @($cells[3] -split '\s+') }
    $items[$id] = [pscustomobject]@{
        ID=$id
        State=$cells[0]
        Title=$cells[2]
        Needs=$needs
        Evidence=$cells[5]
    }
}
if (!$items.Count) { throw 'No backlog tickets found.' }
$checked = @{}
function Test-ArenaDependency {
    param([string]$Ticket, [string[]]$Trail=@())
    if ($checked[$Ticket]) { return }
    if (!$items.Contains($Ticket)) { throw "Unknown ticket $Ticket required by $($Trail[-1])" }
    if ($Trail -contains $Ticket) { throw "Cycle detected $((@($Trail)+$Ticket) -join ' -> ')" }
    foreach ($dep in $items[$Ticket].Needs) {
        Test-ArenaDependency -Ticket $dep -Trail (@($Trail)+$Ticket)
    }
    $checked[$Ticket]=$true
}
foreach ($id in $items.Keys) { Test-ArenaDependency -Ticket $id }
if ($Epic -and !($items.Keys -like "$Epic-*")) { throw "Unknown epic $Epic" }
foreach ($item in $items.Values) {
    if ($Epic -and $item.ID -notlike "$Epic-*") { continue }
    $waiting = @($item.Needs | Where-Object { $items[$_].State -ne '[x]' })
    $state = switch ($item.State) {
        '[x]' { 'Done' }
        '[~]' { 'Active' }
        '[!]' { 'Blocked' }
        default { if ($waiting.Count) { 'Waiting' } else { 'Ready' } }
    }
    if ($All -or $state -eq 'Ready') {
        [pscustomobject]@{
            ID=$item.ID
            Status=$state
            Title=$item.Title
            WaitingOn=($waiting -join ', ')
            OwnerOrEvidence=$item.Evidence
        }
    }
}
