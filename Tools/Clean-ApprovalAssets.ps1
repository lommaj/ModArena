#requires -Version 7.4
<#
.SYNOPSIS
    Safely previews or deletes temporary ModArena 3D approval assets after a version ships.
.DESCRIPTION
    Defaults to DRY-RUN (prints exact targets and byte totals without deleting anything).
    Only deletes when -Execute is explicitly specified.
    Strictly scoped to <Root>\<Version> (under C:\MA-Work\Approval) and explicit C:\MA-Work\Verify_* folders.
    Never touches C:\MA-Work\ModReference, source .blend/FBX directories, builds, or the Git repository.
.EXAMPLE
    pwsh -NoProfile -ExecutionPolicy Bypass -File .\Tools\Clean-ApprovalAssets.ps1 -Version v1.5.7 -PurgeAll -VerifyDirs Verify_Wave1_UE5
.EXAMPLE
    pwsh -NoProfile -ExecutionPolicy Bypass -File .\Tools\Clean-ApprovalAssets.ps1 -Version v1.5.7 -KeepHighlights -Execute
.EXAMPLE
    pwsh -NoProfile -ExecutionPolicy Bypass -File .\Tools\Clean-ApprovalAssets.ps1 -Version v1.5.7 -PurgeAll -VerifyDirs Verify_Wave1_UE5 -Execute
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [ValidatePattern('^[A-Za-z0-9._-]+$')]
    [string]$Version,

    [string]$Root = 'C:\MA-Work\Approval',

    [switch]$KeepHighlights,

    [switch]$PurgeAll,

    [string[]]$VerifyDirs = @(),

    [switch]$Execute
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

if ($KeepHighlights -and $PurgeAll) {
    throw 'Specify either -KeepHighlights or -PurgeAll, not both.'
}
if (-not $KeepHighlights -and -not $PurgeAll) {
    $KeepHighlights = $true
}

function Get-DirStats([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path)) {
        return [pscustomobject]@{ Exists = $false; Files = 0; Bytes = [int64]0 }
    }
    $items = @(Get-ChildItem -LiteralPath $Path -Recurse -File -Force -ErrorAction Stop)
    $bytes = [int64]0
    foreach ($item in $items) { $bytes += $item.Length }
    return [pscustomobject]@{ Exists = $true; Files = $items.Count; Bytes = $bytes }
}

function Assert-SafeChild([string]$ParentFull, [string]$ChildFull, [string]$Label) {
    $parentNorm = [System.IO.Path]::GetFullPath($ParentFull).TrimEnd('\', '/') + '\'
    $childNorm = [System.IO.Path]::GetFullPath($ChildFull).TrimEnd('\', '/') + '\'
    if ($childNorm -eq $parentNorm) {
        throw "Refusing to target root directory itself for $Label`: $ChildFull"
    }
    if (-not $childNorm.StartsWith($parentNorm, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing path outside allowed boundary ($parentNorm) for $Label`: $ChildFull"
    }
    if (Test-Path -LiteralPath $ChildFull) {
        $info = Get-Item -LiteralPath $ChildFull -Force
        if (($info.Attributes -band [System.IO.FileAttributes]::ReparsePoint) -ne 0) {
            throw "Refusing to delete reparse point/symlink for $Label`: $ChildFull"
        }
    }
}

$allowedApprovalRoot = [System.IO.Path]::GetFullPath('C:\MA-Work\Approval').TrimEnd('\', '/')
$resolvedRoot = [System.IO.Path]::GetFullPath($Root).TrimEnd('\', '/')
if (-not $resolvedRoot.Equals($allowedApprovalRoot, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Refusing -Root outside $allowedApprovalRoot (got: $resolvedRoot). This guard prevents accidental deletion outside ModArena approval staging."
}

$maRoot = [System.IO.Path]::GetFullPath('C:\MA-Work').TrimEnd('\', '/')
$versionDir = Join-Path $resolvedRoot $Version
Assert-SafeChild -ParentFull $resolvedRoot -ChildFull $versionDir -Label 'Approval version directory'

$targets = [System.Collections.Generic.List[object]]::new()

if ($PurgeAll) {
    $targets.Add([pscustomobject]@{ Kind = 'ApprovalPack'; Path = $versionDir })
}
elseif ($KeepHighlights) {
    $reviewDir = Join-Path $versionDir 'review'
    Assert-SafeChild -ParentFull $versionDir -ChildFull $reviewDir -Label 'Approval review directory'
    $targets.Add([pscustomobject]@{ Kind = 'ApprovalReviewOnly'; Path = $reviewDir })
}

foreach ($rawVerify in $VerifyDirs) {
    if ([string]::IsNullOrWhiteSpace($rawVerify)) { continue }
    $leaf = $rawVerify.Trim()
    # Allow either a bare folder name like Verify_Wave1_UE5 or an explicit C:\MA-Work\Verify_* path
    if ([System.IO.Path]::IsPathRooted($leaf)) {
        $candidate = [System.IO.Path]::GetFullPath($leaf).TrimEnd('\', '/')
    }
    else {
        if ($leaf -match '[\\/]' -or $leaf -eq '.' -or $leaf -eq '..') {
            throw "Invalid -VerifyDirs entry (expected folder name 'Verify_*' or 'C:\MA-Work\Verify_*'): $rawVerify"
        }
        $candidate = [System.IO.Path]::GetFullPath((Join-Path $maRoot $leaf)).TrimEnd('\', '/')
    }

    Assert-SafeChild -ParentFull $maRoot -ChildFull $candidate -Label 'Verify directory'
    $parentOfCandidate = [System.IO.Path]::GetDirectoryName($candidate)
    if (-not $parentOfCandidate.Equals($maRoot, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing -VerifyDirs target not directly under ${maRoot}: $candidate"
    }
    $name = [System.IO.Path]::GetFileName($candidate)
    if ($name -notmatch '^Verify_[A-Za-z0-9._-]+$') {
        throw "Refusing -VerifyDirs target whose name does not start with 'Verify_': $name"
    }
    $targets.Add([pscustomobject]@{ Kind = 'VerifyDir'; Path = $candidate })
}

$mode = if ($Execute) { 'EXECUTE' } else { 'DRY-RUN' }
Write-Host "Clean-ApprovalAssets [$mode] — Version=$Version  Mode=$(if ($PurgeAll) { 'PurgeAll' } else { 'KeepHighlights' })" -ForegroundColor Cyan

$totalFiles = 0
$totalBytes = [int64]0

foreach ($t in $targets) {
    $stats = Get-DirStats -Path $t.Path
    if (-not $stats.Exists) {
        Write-Host ("  [SKIP missing] {0,-18} {1}" -f $t.Kind, $t.Path) -ForegroundColor DarkGray
        continue
    }
    $mb = [math]::Round($stats.Bytes / 1MB, 2)
    $totalFiles += $stats.Files
    $totalBytes += $stats.Bytes
    if ($Execute) {
        Remove-Item -LiteralPath $t.Path -Recurse -Force -ErrorAction Stop
        Write-Host ("  [DELETED]      {0,-18} {1} ({2} files, {3} MB)" -f $t.Kind, $t.Path, $stats.Files, $mb) -ForegroundColor Yellow
    }
    else {
        Write-Host ("  [WOULD DELETE] {0,-18} {1} ({2} files, {3} MB)" -f $t.Kind, $t.Path, $stats.Files, $mb) -ForegroundColor Green
    }
}

if ($KeepHighlights -and (Test-Path -LiteralPath (Join-Path $versionDir 'highlights'))) {
    $hStats = Get-DirStats -Path (Join-Path $versionDir 'highlights')
    $hMb = [math]::Round($hStats.Bytes / 1MB, 2)
    Write-Host ("  [PRESERVED]    {0,-18} {1} ({2} files, {3} MB)" -f 'Highlights', (Join-Path $versionDir 'highlights'), $hStats.Files, $hMb) -ForegroundColor Cyan
}

$totalMb = [math]::Round($totalBytes / 1MB, 2)
if ($Execute) {
    Write-Host "Done: deleted $totalFiles files ($totalMb MB)." -ForegroundColor Yellow
}
else {
    Write-Host "Dry-run complete: would delete $totalFiles files ($totalMb MB). Re-run with -Execute to delete." -ForegroundColor Green
}
