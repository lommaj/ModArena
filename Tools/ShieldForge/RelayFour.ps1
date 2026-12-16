#requires -Version 7.4
[CmdletBinding()]
param([string]$Blender)
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$work=Join-Path $root 'Saved\ShieldForge\RelayFour'
New-Item -ItemType Directory -Force $work | Out-Null
if(!$Blender){$Blender=(Get-Command blender.exe,blender-launcher.exe -ErrorAction SilentlyContinue | Select-Object -First 1).Source}
if(!$Blender){throw 'Supply a Blender 5.3 binary or enable the Windows Blender app execution alias.'}
$script=Join-Path $PSScriptRoot 'RelayFour.py'
$log=Join-Path $work 'Build.log'
$arguments=@('--background','--factory-startup','--disable-autoexec','--python-exit-code','7','--python',('"' + $script + '"'))
$started=Get-Date
$p=Start-Process -FilePath $Blender -ArgumentList $arguments -WindowStyle Hidden -Wait -PassThru -RedirectStandardOutput "$work\Build.out" -RedirectStandardError "$work\Build.err" -Environment @{TEMP=$work;TMP=$work}
if($p.ExitCode -ne 0 -or !(Test-Path $log) -or (Get-Item $log).LastWriteTime -lt $started -or !(Select-String -LiteralPath $log -Quiet -Pattern '^RELAYFOUR ready$')){
    if(Test-Path $log){Get-Content -LiteralPath $log -Tail 14}
    throw "Generation failed. Check $log"
}
Get-Content -LiteralPath $log
Write-Output "Generated under $work"
