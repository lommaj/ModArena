param([string]$EngineRoot="$HOME\Epic Games\UE_5.9")
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$env:TMP="$root\Intermediate"
$env:TEMP=$env:TMP
$log="$root\Saved\CourierSurvey.log"
$folder="$root\Saved\CourierSurvey"
New-Item -ItemType Directory -Path $folder -Force | Out-Null
$started=Get-Date
& "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\ModArena.uproject" -game -LabPreview -Courier -CourierSurvey -RenderOffscreen -windowed -ResX=1080 -ResY=1080 -UseFixedTimeStep -FPS=60 -NoVSync -nosound -unattended -nop4 -NoLiveCoding -NoSplash "-AbsLog=$log" *> "$root\Saved\CourierSurvey-console.log"
$code=$LASTEXITCODE
Select-String 'COURIER (mesh=|SURVEY)' $log | ForEach-Object Line
if($code -or (Get-Item $log).LastWriteTime -lt $started -or
    !(Select-String 'COURIER mesh=SK_Courier_Distance levels=3' $log -Quiet) -or
    !(Select-String 'COURIER SURVEY complete stills=12' $log -Quiet) -or
    (Select-String 'Error: (LAB|COURIER|PREVIEW)|Fatal error|Ensure condition failed' $log -Quiet)){
    throw "Courier survey failed. See $log"
}

# Each series uses one frozen pose and camera. Compare the logged pose time
# and both elbow locations, then check that every PNG is fresh and readable.
Add-Type -AssemblyName System.Drawing
foreach($view in 'Strafe','Jump','Left','Right'){
    $baseline=$null
    foreach($level in 0..2){
        $glove=if($view -in 'Left','Right'){$level}else{-1}
        $pattern="COURIER SURVEY view=$view lod=$level glove=$glove pose=(.+)$"
        $sample=@(Select-String -Path $log -Pattern $pattern)
        if($sample.Count -ne 1){throw "Missing or duplicate $view LOD$level sample. See $log"}
        $pose=$sample[0].Matches[0].Groups[1].Value
        if($level -eq 0){$baseline=$pose}
        elseif($pose -ne $baseline){throw "Pose drift at $view LOD$level. See $log"}
        $shot=Get-Item -LiteralPath (Join-Path $folder ("{0}_LOD{1}.png" -f $view,$level))
        if($shot.LastWriteTime -lt $started -or $shot.Length -lt 1000){throw "Stale or empty capture $shot"}
        $image=[System.Drawing.Image]::FromFile($shot.FullName)
        try {
            if($image.Width -ne 1080 -or $image.Height -ne 1080 -or
                $image.RawFormat.Guid -ne [System.Drawing.Imaging.ImageFormat]::Png.Guid){
                throw "Expected a 1080x1080 PNG at $shot"
            }
        } finally { $image.Dispose() }
    }
}
Write-Output "Courier survey ready for visual review. Compare each row across LOD0, LOD1 and LOD2 in $folder."
