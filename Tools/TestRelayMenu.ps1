#requires -Version 7.4
[CmdletBinding()]
param(
    [switch]$Render,
    [ValidateSet('Sunlock','Cableworks')][string[]]$Maps=@('Sunlock','Cableworks'),
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9"
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$exe="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
$sha=(Get-FileHash $module).Hash
$dir=(New-Item -ItemType Directory -Path "$root\Saved\RelayMenu\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
$sha | Set-Content -LiteralPath "$dir\module.sha256"
Write-Host "Relay role menu evidence $dir"
$phases='Spawn','Courier','Warden','Mender','Full','Anchor','Kite','Weaver','Shield','Cooldown','Shared','Miss','Closed','Contrast','Escape','Keyboard','Bound','Right','Rebound','Fallback','Standings'
$roles=0,0,1,2,2,3,4,5,5,5,0,0,0,0,0,0,1,1,1,1,1
if($Render){Add-Type -AssemblyName System.Drawing}

foreach($map in $Maps){
    $out=(New-Item -ItemType Directory -Path "$dir\$map").FullName
    $log="$out\Game.log"
    $url="/Engine/Maps/Entry?game=/Script/ModArena.RelayMode?Arena=$($map)?Profile=Foundry?Mode=CTF?Practice=0?Switches=0?Target=2?TimeLimit=600?Front=Match"
    $options=@("$root\ModArena.uproject",$url,'-game','-RelayMenuProof','-NoTeamBots',
        '-NoLiveCoding','-NoMessaging','-NoTrace','-NoTraceServer','-MULTIHOME=127.0.0.1','-NoSteam',
        '-unattended','-nop4','-NoSplash','-nosound','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-UseFixedTimeStep','-FPS=30','-SECONDS=30',"-UserDir=$out","-AbsLog=$log")
    if($Render){
        $options+=@('-RelayMenuRender','-RenderOffscreen','-windowed','-ForceRes','-ResX=1440','-ResY=810')
    }else{$options+=@('-nullrhi','-NoShaderCompile')}
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory=$root
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
    foreach($option in $options){$start.ArgumentList.Add($option)}
    $process=[Diagnostics.Process]::Start($start)
    try{
        $process.BeginOutputReadLine()
        if(!$process.WaitForExit(240000)){throw "Timeout in $log"}
        if($process.ExitCode -ne 0){throw "Editor exited $($process.ExitCode) in $log"}
    }finally{
        if(!$process.HasExited){$process.Kill($true);[void]$process.WaitForExit(10000)}
        $process.Dispose()
    }
    if((Get-FileHash $module).Hash -cne $sha){throw 'Editor module changed during proof'}
    $text=Get-Content -LiteralPath $log -Raw
    $size=if($Render){'1440x810'}elseif($map -eq 'Sunlock'){'1024x768'}else{'3440x1440'}
    $rows=[regex]::Matches($text,'RELAY_MENU phase=(\w+) role=(\d) open=(\d) ready=(\d) barrier=(\d+)')
    if($rows.Count -ne $phases.Count -or $text -notmatch "RELAY_MENU passed map=$map size=$size" -or
       $text -notmatch '(?s)RELAY_MENU held click board=1 blocked=1.*RELAY_MENU held click board=0 blocked=1' -or
       $text -match 'LogTemp: Error:|Fatal error|Ensure condition failed|RELAY_MENU failed' -or
       [regex]::Matches($text,'RELAY support id=\d+ role=').Count -ne 1 -or
       $text -notmatch 'RELAY support id=\d+ role=5 allies=0'){
        throw "Incomplete menu or incorrect support count in $log"
    }
    for($i=0;$i -lt $phases.Count;++$i){
        $open=[int]($i -notin 0,12,14,17,18,20)
        $shield=if($i -in 8,9){12}else{0}
        $expected="RELAY_MENU phase=$($phases[$i]) role=$($roles[$i]) open=$open ready=$([int]($i -lt 8)) barrier=$shield"
        if($rows[$i].Value -cne $expected){throw "Expected $expected in $log"}
    }
    if($Render){
        foreach($i in 1,4,7,8,10,13){
            $file=Join-Path "$out\Saved" ('{0:d2}-{1}.png' -f $i,$phases[$i])
            $frame=[Drawing.Bitmap]::new($file)
            try{
                if($frame.Width -ne 1440 -or $frame.Height -ne 810){throw "Wrong resolution $file"}
                # Read the active stripe and inactive rows at authored centers.
                for($j=0;$j -lt 6;$j++){
                    $pixel=$frame.GetPixel(420,284+48*$j)
                    $bright=[Math]::Max([int]$pixel.R,[Math]::Max([int]$pixel.G,[int]$pixel.B)) -ge 175
                    if($bright -ne ($roles[$i] -eq $j)){throw "Role stripe mismatch $file row $j"}
                    if($i -eq 13 -and $j -eq 0 -and ($pixel.R -lt 190 -or $pixel.G -lt 190 -or $pixel.B -gt 95)){
                        throw "Contrast stripe absent $file"
                    }
                }
            }finally{$frame.Dispose()}
        }
    }
    Write-Output "PASS $map 21 phases, role input, support refusal and cast, shared cooldown, close gestures, held click across standings and rebound middle button."
}
