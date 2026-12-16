param(
    [string]$EngineRoot = "$HOME\Epic Games\UE_5.9",
    [ValidateSet('PumpHouse','Spillway')][string[]]$Map = @('PumpHouse','Spillway'),
    [ValidateSet('Neutral','Nanite','Lumen','Pan')][string[]]$Study = @('Neutral','Nanite','Lumen','Pan')
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$project = Split-Path $PSScriptRoot -Parent
$env:TMP = "$project\Intermediate"
$env:TEMP = $env:TMP
$engine = "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"

# Sample the same 80 x 45 grid on every frame. File hashes alone cannot catch a
# disabled debug view, because temporal rendering can change even a static shot.
function Measure-StudyFrame([string]$File, $Reference) {
    $frame = [System.Drawing.Bitmap]::new($File)
    try {
        if ($frame.Width -ne 1280 -or $frame.Height -ne 720) { throw "Bad resolution in $File" }
        [int[]]$channels = [int[]]::new(80 * 45 * 3)
        $index = $delta = $sum = $squares = 0
        for ($y = 8; $y -lt 720; $y += 16) {
            for ($x = 8; $x -lt 1280; $x += 16) {
                $c = $frame.GetPixel($x,$y)
                foreach ($value in @($c.R,$c.G,$c.B)) {
                    if ($Reference) { $delta += [Math]::Abs([int]$value - $Reference[$index]) }
                    $channels[$index++] = $value
                    $sum += $value
                    $squares += [double]$value * $value
                }
            }
        }
        $variation = [Math]::Sqrt($squares/$index - [Math]::Pow($sum/$index,2))
        if ($variation -lt 5) { throw "Blank or near-flat frame in $File" }
        return @{ Samples=$channels; Difference=[Math]::Round($delta/$index,2) }
    } finally { $frame.Dispose() }
}

$problems = @()
foreach ($name in $Map) {
    $folder = "$project\Saved\Studies\$name"
    New-Item -ItemType Directory -Path $folder -Force | Out-Null
    $reference = @{}
    $hashes = @{}
    $checks = if ($name -eq 'Spillway') { 156 } else { 84 }
    foreach ($mode in (@('Final') + $Study)) {
        $flags = @()
        if ($mode -ne 'Final') { $flags += "-${mode}Study" }
        $log = "$folder\$mode-$PID.log"
        $start = Get-Date
        & $engine "$project\ModArena.uproject" "/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Profile=Foundry?Arena=$name" -game -NoSplash -NoLiveCoding -Survey -unattended -nop4 -nosound -RenderOffscreen -ResX=1280 -ResY=720 -windowed @flags "-AbsLog=$log"
        if ($LASTEXITCODE -or !(Select-String "LOCATION $name practice=1" $log -Quiet) -or
            !(Select-String 'SURVEY 2 at' $log -Quiet) -or
            (Select-String 'Fatal error|Ensure condition failed' $log -Quiet)) { throw "Survey failed. Check $log" }
        if (!(Select-String "MAPCHECK $name total=$checks failed=0" $log -Quiet) -or
            (Select-String 'Error: COURSE|MAPFALLBACK|Failed to compile Material|missing usage flag|Default Material will be used' $log -Quiet)) {
            $problems += "Check course or materials in $log"
        }
        $marker = @{ Neutral='neutral lights=[1-9]'; Nanite='Nanite triangles'; Lumen='Lumen overview'; Pan='shade-to-daylight pan' }[$mode]
        if ($marker -and !(Select-String "MAPSTUDY $name $marker" $log -Quiet)) { $problems += "Missing $mode marker in $log" }
        $differences = foreach ($index in 0..2) {
            $shot = Get-Item -LiteralPath "$project\Saved\${name}View$index.png"
            if ($shot.LastWriteTime -lt $start -or $shot.Length -lt 1000) { throw "Missing fresh capture for $name $mode $index" }
            $file = "$folder\$mode$index.png"
            Copy-Item -LiteralPath $shot.FullName -Destination $file
            $hash = (Get-FileHash -LiteralPath $file).Hash
            if ($hashes.ContainsKey($hash)) { $problems += "Duplicate $file and $($hashes[$hash])" }
            $hashes[$hash] = $file
            $sample = Measure-StudyFrame $file $reference[$index]
            if ($mode -eq 'Final') { $reference[$index] = $sample.Samples }
            $sample.Difference
        }
        $minChange = @{ Final=0; Neutral=1; Nanite=6; Lumen=6; Pan=10 }[$mode]
        if (($differences | Measure-Object -Maximum).Maximum -lt $minChange) {
            $problems += "$name $mode appears inactive. RGB differences $differences"
        }
        Write-Output "$name $mode RGB differences from Final at 0, 1, 2 = $differences"
    }
}
if ($problems.Count) { throw ($problems -join [Environment]::NewLine) }
