#requires -Version 7.4
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [ValidatePattern('^[A-Za-z0-9_-]{1,22}$')][string]$Snapshot='Party',
    [switch]$CheckOnly
)
$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
$windows=(Get-Item -LiteralPath "$PackageRoot\Archive\Windows").FullName
$game=(Get-Item -LiteralPath "$windows\ModArena.exe").FullName
$server=(Get-Item -LiteralPath "$project\HostParty.cmd").FullName
$launch=(Get-Content -LiteralPath "$windows\Play ModArena.cmd" -Raw).Trim()
if($launch -notmatch '(?m)^start "" "%~dp0ModArena\.exe" ([^\r\n]+)$'){throw 'Expected the generated ModArena launcher.'}
$playArgs=$Matches[1]
if(!$playArgs.Contains('-MULTIHOME=127.0.0.1') -or !$playArgs.Contains('-LocalSession')){throw 'Expected local lobby arguments.'}
$PackageRoot=(Get-Item -LiteralPath $PackageRoot).FullName
$shipping=(Test-Path -LiteralPath "$PackageRoot\configuration.txt") -and
    (Get-Content -LiteralPath "$PackageRoot\configuration.txt" -Raw).Trim() -eq 'Shipping'
if(!$shipping -and !$playArgs.Contains('?Front=Setup')){throw 'Expected Development setup URL'}
if(!$shipping -and $Snapshot -ne 'Party'){throw 'Only the Party rollback uses a Development package'}
& "$PSScriptRoot\TestPartyPair.ps1" -PackageRoot $PackageRoot -ServerRoot "D:\MA\Linux59\$Snapshot" -CheckArchive
$stamp=(Get-FileHash -LiteralPath "D:\MA\Linux59\$Snapshot\inputs.txt").Hash.ToLowerInvariant()
$tag=if($shipping){"player-"+$stamp.Substring(0,12)}else{'5.9'}
$labels=& wsl.exe -d ModArenaDocker -u root --exec docker image inspect --format '{{json .Config.Labels}}' "modarena-server:$tag"
$imageLabels=$labels|ConvertFrom-Json
if($LASTEXITCODE -or $imageLabels.'io.modarena.inputs' -ne $stamp){throw 'Missing matching local server image'}
if((Get-FileHash -LiteralPath "D:\MA\Linux59\Archive$Snapshot\stage-complete.txt").Hash -ne $stamp){throw 'Missing matching archive'}
$selection=[ordered]@{Snapshot=$Snapshot;ImageTag=$tag;PackageRoot=$PackageRoot}
$conversions=$imageLabels.'io.modarena.conversions'
if($shipping -and $conversions -cin 'SALTRUN,RELAY,SURGE','SALTRUN,RELAY,SURGE,CIRCUIT'){
    if($conversions -ceq 'SALTRUN,RELAY,SURGE,CIRCUIT' -and
       !(Test-Path -LiteralPath "$PackageRoot\Project\Source\ModArena\Conversion\CircuitMode.h" -PathType Leaf)){
        throw 'Server advertises Circuit but the paired snapshot lacks CircuitMode.h.'
    }
    $selection['Conversions']=$conversions
}
if($CheckOnly){$selection;return}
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
# Check both link owners before replacing either. Keep their previous files for rollback.
$links=@{'ModArena'='ModArena | Packaged Windows match lobby';'ModArena Server'='ModArena | Start a private Docker room'}
$backup=New-Item -ItemType Directory -Path "$project\Saved\LauncherBackups\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID"
$pair="$project\Saved\DesktopPair.json"
if(Test-Path -LiteralPath $pair){Copy-Item -LiteralPath $pair -Destination $backup.FullName}
foreach($name in $links.Keys){
    $path=Join-Path $desktop "$name.lnk"
    if(Test-Path -LiteralPath $path){
        if($shell.CreateShortcut($path).Description -ne $links[$name]){throw "Unrelated shortcut at $path"}
        Copy-Item -LiteralPath $path -Destination $backup.FullName
    }
}
try{
    Install-ArenaLink 'ModArena' $game $playArgs 'ModArena | Packaged Windows match lobby'
    Install-ArenaLink 'ModArena Server' $server '' 'ModArena | Start a private Docker room'
    $temp="$pair.$PID.tmp"
    $selection | ConvertTo-Json | Set-Content -LiteralPath $temp -Encoding utf8BOM
    [IO.File]::Move($temp,$pair,$true)
    "Paired with $Snapshot via modarena-server:$tag"
}catch{
    foreach($name in $links.Keys){
        $prior=Join-Path $backup.FullName "$name.lnk"
        if(Test-Path -LiteralPath $prior){Copy-Item -LiteralPath $prior -Destination $desktop -Force}
    }
    throw
}
