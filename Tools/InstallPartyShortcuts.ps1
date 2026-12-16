#requires -Version 7.4
[CmdletBinding()]
param([Parameter(Mandatory)][string]$PackageRoot)
$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
$windows=(Get-Item -LiteralPath "$PackageRoot\Archive\Windows").FullName
$game=(Get-Item -LiteralPath "$windows\ModArena.exe").FullName
$server=(Get-Item -LiteralPath "$project\HostParty.cmd").FullName
$launch=(Get-Content -LiteralPath "$windows\Play ModArena.cmd" -Raw).Trim()
if($launch -notmatch '(?m)^start "" "%~dp0ModArena\.exe" ([^\r\n]+)$'){throw 'Expected the generated ModArena launcher.'}
$playArgs=$Matches[1]
if(!$playArgs.Contains('?Front=Setup') -or !$playArgs.Contains('-MULTIHOME=127.0.0.1')){throw 'Expected local lobby arguments.'}
$desktop=[Environment]::GetFolderPath('Desktop')
$shell=New-Object -ComObject WScript.Shell
function Install-ArenaLink([string]$Name,[string]$Target,[string]$LaunchArgs,[string]$Message){
    $path=Join-Path $desktop "$Name.lnk"
    $shortcut=$shell.CreateShortcut($path)
    if((Test-Path -LiteralPath $path) -and $shortcut.Description -ne $Message){throw "Unrelated shortcut at $path"}
    $shortcut.TargetPath=$Target
    $shortcut.Arguments=$LaunchArgs
    $shortcut.WorkingDirectory=Split-Path $Target -Parent
    $shortcut.Description=$Message
    $shortcut.Save()
    $read=$shell.CreateShortcut($path)
    if($read.TargetPath -ne $Target -or $read.Arguments -cne $LaunchArgs -or $read.WorkingDirectory -ne (Split-Path $Target -Parent)){throw "Invalid shortcut $path"}
    "Verified $path -> $Target"
}
Install-ArenaLink 'ModArena' $game $playArgs 'ModArena | Packaged Windows match lobby'
Install-ArenaLink 'ModArena Server' $server '' 'ModArena | Start a private Docker room'
