# Run a locally installed release image in an isolated container on WSL loopback.
# This path is separate from the manifest-pinned QA snapshot tests in DockerArena.
param($Tools,$Python,$Tag,$Container,$Mode,$Arena,$Profile,$Goal,$Bits,$StopFile,$ServerLog)
$ErrorActionPreference='Stop'
$wsl=@('-d','ModArenaDocker','-u','root','--exec')
$dest=Split-Path -Parent $ServerLog
$linuxDir=(& wsl.exe @wsl wslpath -u $dest)
if($LASTEXITCODE -or !$linuxDir){throw 'Unable to resolve the evidence directory'}
$cid=& wsl.exe @wsl docker run -d --pull=never --name $Container -p 127.0.0.1:17973:7777/udp `
    -e "MODE=$Mode" -e PORT=7777 -e "ARENA=$Arena" -e "PROFILE=$Profile" -e "SWITCHES=$Bits" `
    -e "GOAL=$Goal" -e BOT_SLOTS=0 -e ENABLE_STATS=1 "modarena-server:$Tag"
if($LASTEXITCODE -or $cid -notmatch '^[a-f0-9]{64}$'){throw "Release container failed to start: $cid"}
try{
    & $Python -B "$Tools/DockerLoopback.py" --distro ModArenaDocker --port 7777 --target 17973 --stop-file $StopFile
    if($LASTEXITCODE){throw 'Release bridge failed'}
}finally{
    try{
        & wsl.exe @wsl docker stop -t 20 $cid | Out-Null
        if($LASTEXITCODE){throw 'Release container did not stop normally'}
        & wsl.exe @wsl docker logs $cid 2>&1 | ForEach-Object {"$_"} | Set-Content -LiteralPath $ServerLog
        if($LASTEXITCODE){throw 'Release container log unavailable'}
        & wsl.exe @wsl docker cp "${cid}:/opt/modarena/ModArena/Saved/Stats" "$linuxDir/Server.stats"
        if($LASTEXITCODE){throw 'Release statistics missing'}
    }finally{
        & wsl.exe @wsl docker rm -v $cid | Out-Null
        if($LASTEXITCODE){throw "Could not remove test container $Container"}
    }
}
