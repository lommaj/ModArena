#requires -Version 7.4
[CmdletBinding()]
param([string]$Blender,[switch]$AuditOnly,[switch]$MotionOnly)
$ErrorActionPreference='Stop'
if($MotionOnly -and $AuditOnly){throw 'Select -MotionOnly or -AuditOnly'}
$out='C:\MA-Work\HandLab\Smooth'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if(!$Blender){$Blender=(Get-Command blender.exe,blender-launcher.exe -ErrorAction SilentlyContinue|Select-Object -First 1).Source}
if(!$Blender){throw 'Blender 5.3 required'}
foreach($sub in 'temp','config','cache','scripts','datafiles'){
    $null=New-Item -ItemType Directory -Path "$out\$sub" -Force
}
$info=[Diagnostics.ProcessStartInfo]::new($Blender)
$info.WorkingDirectory=$out
$info.UseShellExecute=$false
$info.WindowStyle='Hidden'
$info.CreateNoWindow=$true
$info.RedirectStandardOutput=$true
$info.RedirectStandardError=$true
foreach($k in 'TMP','TEMP'){$info.Environment[$k]="$out\temp"}
foreach($k in 'CONFIG','SCRIPTS','DATAFILES'){$info.Environment["BLENDER_USER_$k"]="$out\$($k.ToLower())"}
$info.Environment['BLENDER_USER_RESOURCES']=$out
$info.Environment['PYTHONDONTWRITEBYTECODE']='1'
foreach($arg in '--background','--factory-startup','--offline-mode','--disable-autoexec','--python-exit-code','7',
    '--python',"$PSScriptRoot\Glove.py",'--',$out,"$root\Saved\ShieldForge"){
    $info.ArgumentList.Add($arg)
}
$task=if($MotionOnly){$info.ArgumentList.Add('motion');'Motion'}elseif($AuditOnly){$info.ArgumentList.Add('audit');'Audit'}else{'Build'}
$start=Get-Date
$process=[Diagnostics.Process]::Start($info)
$stdout=$process.StandardOutput.ReadToEndAsync()
$stderr=$process.StandardError.ReadToEndAsync()
$process.WaitForExit()
[IO.File]::WriteAllText("$out\$task-Blender.log",$stdout.Result+[Environment]::NewLine+$stderr.Result)
$log=Get-Item -LiteralPath "$out\$task.log" -ErrorAction SilentlyContinue
if($log){Get-Content -LiteralPath $log.FullName -Tail 14}
if($process.ExitCode -ne 0 -or !$log -or $log.LastWriteTime -lt $start -or
    !(Select-String -LiteralPath $log.FullName -Quiet -Pattern '^HAND ready$')){
    Get-Content -LiteralPath "$out\$task-Blender.log" -Tail 14
    throw 'Background glove verification did not complete'
}
Write-Output "Verified $out"
