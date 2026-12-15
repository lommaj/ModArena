param([string]$EngineRoot="$HOME\Epic Games\UE_5.9",[switch]$Test)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$env:TMP="$root\Intermediate"
$env:TEMP=$env:TMP
$base=@("$root\ModArena.uproject",'/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse','-game','-LocalSession','-MULTIHOME=127.0.0.1','-port=17866','-NoLiveCoding','-NoSplash','-nop4')
if(!$Test){
    & "$EngineRoot\Engine\Binaries\Win64\UnrealEditor.exe" @base -windowed -ResX=1440 -ResY=810
    return
}
$jobs=@()
try {
    foreach($role in 'Listen','Join'){
        $opts=$base+@('-LocalUITest','-unattended','-nullrhi','-nosound','-NoShaderCompile','-ExecCmds=t.MaxFPS 120',"-AbsLog=$root\Saved\Local-$role.log")
        if($role -eq 'Listen'){$opts+='-ListenProof'}
        $quoted=($opts|ForEach-Object {'"'+$_+'"'}) -join ' '
        $jobs+=Start-Process -FilePath "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList $quoted -PassThru -WindowStyle Hidden -WorkingDirectory $root
        if($role -eq 'Listen'){
            $limit=(Get-Date).AddSeconds(45)
            while((Get-Date) -lt $limit -and !$jobs[0].HasExited){
                Start-Sleep -Seconds 1
                if((Test-Path "$root\Saved\Local-Listen.log") -and (Select-String 'listening on port 17866' "$root\Saved\Local-Listen.log" -Quiet)){break}
            }
        }
    }
    foreach($j in $jobs){if(!$j.WaitForExit(90000) -or $j.ExitCode){throw 'Check Saved\Local-*.log'}}
    foreach($role in 'Listen','Join'){
        $log="$root\Saved\Local-$role.log"
        $expect=if($role -eq 'Listen'){'LOCAL listen match verified'}else{'LOCAL recovery verified'}
        if(!(Select-String $expect $log -Quiet) -or (Select-String 'Error: LOCAL|Fatal error|Ensure condition failed' $log -Quiet)){throw "Check $log"}
        Select-String $expect $log|ForEach-Object Line
    }
} finally {
    foreach($j in $jobs){if(!$j.HasExited){Stop-Process -InputObject $j}}
}
