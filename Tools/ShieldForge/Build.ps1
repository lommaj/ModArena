#requires -Version 7.4
[CmdletBinding()]
param([string]$Blender,[switch]$Film,[switch]$EncodeOnly,[switch]$Gear,[switch]$Check,[string]$FFmpeg='ffmpeg.exe')
$ErrorActionPreference='Stop'
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$work=Join-Path $root 'Saved\ShieldForge'
New-Item -ItemType Directory -Force $work | Out-Null
if($Gear -and ($Film -or $EncodeOnly)){throw 'The turntable is for the Aegis token.'}
if(!$EncodeOnly){
    if(!$Blender){$Blender=(Get-Command blender.exe,blender-launcher.exe -ErrorAction SilentlyContinue | Select-Object -First 1).Source}
    if(!$Blender){throw 'Supply a Blender 5.3 binary or an enabled Windows Blender app execution alias.'}
    $script=Join-Path $PSScriptRoot $(if($Check){'Check.py'}elseif($Gear){'Gear.py'}else{'Forge.py'})
    $log=Join-Path $work $(if($Check){'MeshCheck.log'}elseif($Gear){'Gear.log'}else{'Build.log'})
    $arguments=@('--background','--factory-startup','--python-exit-code','7','--python',('"' + $script + '"'),'--')
    if($Film){$arguments+='--film'}
    $started=Get-Date
    $p=Start-Process -FilePath $Blender -ArgumentList $arguments -WindowStyle Hidden -Wait -PassThru
    if($p.ExitCode -ne 0 -or !(Test-Path $log) -or (Get-Item $log).LastWriteTime -lt $started -or !(Select-String -Path $log -Quiet -Pattern 'AEGIS ready')){
        throw "Generation failed. Check $log"
    }
    Write-Output "Generated under $work"
}
if(!$Film -and !$EncodeOnly){return}
if(!(Get-Command $FFmpeg -ErrorAction SilentlyContinue)){$FFmpeg='C:\Program Files\Virtual Desktop Streamer\ffmpeg.exe'}
$ff=(Get-Command $FFmpeg -ErrorAction Stop).Source
$probe=Join-Path (Split-Path $ff) 'ffprobe.exe'
$reviews=New-Item -ItemType Directory -Force "$root\Saved\Reviews"
$path=Join-Path $reviews ("ModArena-Aegis-"+(Get-Date -Format 'yyyyMMdd-HHmmss')+".mp4")
$encoders=(& $ff -hide_banner -encoders 2>&1 | Out-String)
if($encoders -match 'libx264 '){$codec=@('-c:v','libx264','-crf','18','-preset','fast')}
elseif($encoders -match 'libopenh264 '){$codec=@('-c:v','libopenh264','-b:v','2600k')}
else {throw 'An FFmpeg build with libx264 or libopenh264 is required.'}
& $ff -n -hide_banner -loglevel error -framerate 24 -start_number 1 -i "$work\Turntable\%04d.png" -frames:v 96 @codec -an -pix_fmt yuv420p -movflags +faststart $path
if($LASTEXITCODE){throw 'MP4 encode failed'}
$info=(& $probe -v error -count_frames -select_streams v:0 -show_entries stream=width,height,nb_read_frames,codec_name,duration,pix_fmt -of json $path | ConvertFrom-Json).streams[0]
if($LASTEXITCODE -or $info.nb_read_frames -ne 96 -or $info.width -ne 720 -or $info.height -ne 720 -or $info.codec_name -ne 'h264' -or $info.pix_fmt -ne 'yuv420p' -or [math]::Abs([double]$info.duration-4) -gt .01 -or (Get-Item $path).Length -gt 5MB){throw "MP4 validation failed: $path"}
Write-Output "Verified 4s MP4 $path"
