param(
    [string]$EngineRoot = "$HOME\Epic Games\UE_5.9",
    [ValidateSet('PumpHouse','Spillway','Foundry')][string[]]$Map = @('PumpHouse','Spillway','Foundry'),
    [ValidateSet('Foundry','Orbit')][string[]]$Rules = @('Foundry','Orbit'),
    [ValidateRange(1,10000)][int[]]$Rates = @(60,120),
    [switch]$Photos,
    [switch]$Render,
    [switch]$ClearCamera
)
$ErrorActionPreference='Stop'
if($Render -and $Photos){throw 'Choose either a rendered movement run or a photo survey.'}
$project=Split-Path $PSScriptRoot -Parent
$env:TMP="$project\Intermediate"
$env:TEMP=$env:TMP
foreach($name in $Map) {
    if ($Photos -and $name -eq 'Foundry') { continue }
    foreach($profileName in $Rules){
        $baseline=$null
        foreach($rate in $Rates){
            $mode="CourseTest"
            $params=@('-nullrhi','-NoShaderCompile','-UseFixedTimeStep',"-FPS=$rate")
            if($Render){
                $params=@('-RenderOffscreen','-ResX=1280','-ResY=720','-windowed','-NoVSync',"-ExecCmds=t.MaxFPS $rate")
            }
            if($Photos){
                $mode="Survey"
                $params=@('-RenderOffscreen','-ResX=1920','-ResY=1080','-windowed')
            }
            if($Photos -and !$ClearCamera){ $params+='-FieldCamera' }
            $log="$project\Saved\$name$profileName$mode$rate.log"
            if($Render){$log="$project\Saved\${name}${profileName}Rendered$rate.log"}
            if($Photos){$log="$project\Saved\$name$profileName$mode$rate-$PID.log"}
            $start=Get-Date
            & "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$project\ModArena.uproject" "/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Profile=${profileName}?Arena=$name" -game -NoSplash -NoLiveCoding "-$mode" -unattended -nop4 -nosound @params "-AbsLog=$log"
            $end=if($Photos){'SURVEY 2 at'}else{'COURSE complete'}
            if($LASTEXITCODE -or !(Select-String "LOCATION $name practice=1" $log -Quiet) -or !(Select-String $end $log -Quiet) -or (Select-String 'Error: COURSE|Fatal error|Ensure condition failed|Failed to compile Material|missing usage flag' $log -Quiet)){throw "Check $log"}
            if(!$Photos){
                $run=Select-String 'METRIC speed=([0-9.]+) stop=([0-9.]+)' $log
                $hop=Select-String 'METRIC hops=3 height=([0-9.]+) time=([0-9.]+) hz=([0-9.]+)' $log
                if(!$run -or !$hop){throw "Missing movement metrics in $log"}
                $sample=@{
                    Speed=[double]$run.Matches[0].Groups[1].Value
                    Stop=[double]$run.Matches[0].Groups[2].Value
                    Height=[double]$hop.Matches[0].Groups[1].Value
                    Time=[double]$hop.Matches[0].Groups[2].Value
                    Hz=[double]$hop.Matches[0].Groups[3].Value
                }
                $tolerance=if($Render){0.05}else{0.001}
                if([Math]::Abs($sample.Hz-$rate) -gt $rate*$tolerance){
                    throw "Requested $rate Hz, measured $($sample.Hz) Hz. Check $log"
                }
                if(!$baseline){$baseline=$sample}
                $slowest=[Math]::Min($sample.Hz,$baseline.Hz)
                if([Math]::Abs($sample.Speed-$baseline.Speed) -gt .1 -or
                   [Math]::Abs($sample.Stop-$baseline.Stop) -gt .5 -or
                   [Math]::Abs($sample.Height-$baseline.Height) -gt .5 -or
                   [Math]::Abs($sample.Time-$baseline.Time) -gt (4/$slowest+.005)){
                    throw "Movement differs from the first rate in $log"
                }
            }
            if($Photos){
                foreach($index in 0..2){
                    $shot=Get-Item -LiteralPath "$project\Saved\${name}View$index.png"
                    if($shot.LastWriteTime -lt $start -or $shot.Length -lt 1000){throw "Missing new capture for $name view $index"}
                }
            }
            Select-String 'LogTemp: Display: (METRIC |SURVEY |LOCATION |COURSE complete)' $log | ForEach-Object Line
            if($Photos){break}
        }
        if($Photos){break}
    }
}
