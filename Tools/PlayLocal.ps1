param([string]$EngineRoot="$HOME\Epic Games\UE_5.9",[switch]$Test,[string]$ClientBinary,
    [ValidateSet('PumpHouse','Spillway')][string]$Arena='PumpHouse',[ValidateSet('Foundry','Orbit')][string]$Profile='Foundry')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$env:TMP="$root\Intermediate"
$env:TEMP=$env:TMP
$program="$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$project=@("$root\ModArena.uproject")
if($ClientBinary){
    $game=Get-Item -LiteralPath $ClientBinary
    if($game.Name -ne 'ModArena.exe' -or $game.Directory.Name -ne 'Win64'){throw 'Select the packaged Win64 game binary'}
    $program=$game.FullName
    $project=@()
}
$base=$project+@("/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=$($Arena)?Profile=$Profile",'-game','-LocalSession','-MULTIHOME=127.0.0.1','-port=17866','-NoLiveCoding','-NoSplash','-nop4')
if(!$ClientBinary){$base+=@('-NoMessaging','-DisablePlugins=ModelContextProtocol','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False')}
if(!$Test){
    if(!$ClientBinary){$program="$EngineRoot\Engine\Binaries\Win64\UnrealEditor.exe"}
    & $program @base -windowed -ResX=1440 -ResY=810
    return
}
$jobs=@()
$prefix="Local-$Arena-$Profile-$PID"
try {
    foreach($role in 'Listen','Join'){
        $opts=$base+@('-LocalUITest','-unattended','-nullrhi','-nosound','-NoShaderCompile','-ExecCmds=t.MaxFPS 120',"-AbsLog=$root\Saved\$prefix-$role.log")
        if($role -eq 'Listen'){$opts+='-ListenProof'}
        $quoted=($opts|ForEach-Object {'"'+$_+'"'}) -join ' '
        $jobs+=Start-Process -FilePath $program -ArgumentList $quoted -PassThru -WindowStyle Hidden -WorkingDirectory $root
        if($role -eq 'Listen'){
            $limit=(Get-Date).AddSeconds(45)
            while((Get-Date) -lt $limit -and !$jobs[0].HasExited){
                Start-Sleep -Seconds 1
                if((Test-Path "$root\Saved\$prefix-Listen.log") -and (Select-String 'listening on port 17866' "$root\Saved\$prefix-Listen.log" -Quiet)){break}
            }
        }
    }
    foreach($j in $jobs){if(!$j.WaitForExit(90000) -or $j.ExitCode){throw 'Check Saved\Local-*.log'}}
    foreach($role in 'Listen','Join'){
        $log="$root\Saved\$prefix-$role.log"
        $expect=if($role -eq 'Listen'){'LOCAL listen match verified'}else{'LOCAL recovery verified'}
        if(!(Select-String $expect $log -Quiet) -or (Select-String 'Error: LOCAL|Fatal error|Ensure condition failed' $log -Quiet)){throw "Check $log"}
        if($role -eq 'Listen' -and (@(Select-String "LOCATION $Arena practice=0" $log).Count -lt 2 -or
            !(Select-String "ARENA $Profile opponents=" $log -Quiet))){throw "Unexpected map or profile in $log"}
        Select-String $expect $log|ForEach-Object Line
    }
} finally {
    foreach($j in $jobs){if(!$j.HasExited){Stop-Process -InputObject $j}}
}
