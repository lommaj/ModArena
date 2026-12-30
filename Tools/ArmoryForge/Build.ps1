#requires -Version 7.4
[CmdletBinding()]
param([string]$Blender,[ValidateSet('First','Second','Third','Relay','Salt','Fixed','Circuit','All','Projection','Audit')][string]$Batch='First')
$ErrorActionPreference='Stop'
$out='C:\MA-Work\ArmoryLab'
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
    '--python',"$PSScriptRoot\Armory.py",'--',$out,'C:\MA-Work\HandLab\Smooth'){
    $info.ArgumentList.Add($arg)
}
$info.ArgumentList.Add($Batch)
$task=if($Batch -eq 'First'){'Build'}else{$Batch}
$start=Get-Date
$process=[Diagnostics.Process]::Start($info)
$stdout=$process.StandardOutput.ReadToEndAsync()
$stderr=$process.StandardError.ReadToEndAsync()
$process.WaitForExit()
[IO.File]::WriteAllText("$out\$task-Blender.log",$stdout.Result+[Environment]::NewLine+$stderr.Result)
$log=Get-Item -LiteralPath "$out\$task.log" -ErrorAction SilentlyContinue
if($log){Get-Content -LiteralPath $log.FullName -Tail 14}
if($process.ExitCode -ne 0 -or !$log -or $log.LastWriteTime -lt $start -or
    !(Select-String -LiteralPath $log.FullName -Quiet -Pattern '^ARMORY ready$')){
    Get-Content -LiteralPath "$out\$task-Blender.log" -Tail 14
    throw 'Background armory verification did not complete'
}
Write-Output "Verified $out"
