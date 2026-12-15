param(
    [string]$EngineRoot = "$HOME\Epic Games\UE_5.9",
    [ValidateSet('PumpHouse','Spillway','Foundry')][string[]]$Map = @('PumpHouse','Spillway','Foundry'),
    [ValidateSet('Foundry','Orbit')][string[]]$Rules = @('Foundry','Orbit'),
    [int[]]$Rates = @(60,120),
    [switch]$Photos,
    [switch]$ClearCamera
)
$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
$env:TMP="$project\Intermediate"
$env:TEMP=$env:TMP
foreach($name in $Map) {
    if ($Photos -and $name -eq 'Foundry') { continue }
    foreach($profileName in $Rules){
        foreach($rate in $Rates){
            $mode="CourseTest"
            $params=@('-nullrhi','-NoShaderCompile','-UseFixedTimeStep',"-FPS=$rate")
            if($Photos){
                $mode="Survey"
                $params=@('-RenderOffscreen','-ResX=1920','-ResY=1080','-windowed')
            }
            if($Photos -and !$ClearCamera){ $params+='-FieldCamera' }
            $log="$project\Saved\$name$profileName$mode$rate.log"
            if($Photos){$log="$project\Saved\$name$profileName$mode$rate-$PID.log"}
            $start=Get-Date
            & "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$project\ModArena.uproject" "/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Profile=${profileName}?Arena=$name" -game -NoSplash -NoLiveCoding "-$mode" -unattended -nop4 -nosound @params "-AbsLog=$log"
            $end=if($Photos){'SURVEY 2 at'}else{'COURSE complete'}
            if($LASTEXITCODE -or !(Select-String "LOCATION $name practice=1" $log -Quiet) -or !(Select-String $end $log -Quiet) -or (Select-String 'Error: COURSE|Fatal error|Ensure condition failed|Failed to compile Material|missing usage flag' $log -Quiet)){throw "Check $log"}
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
