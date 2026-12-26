#Requires -Version 7.4
# Read-only validation of an Unreal -ArmoryReferenceViews run on Windows.
# Keep Game.log beside the original PNGs, preserving UTC last-write times.
[CmdletBinding()]
param(
    [Parameter(Mandatory, Position=0)][Alias('Folder','Path')][string]$Directory,
    [string]$Checklist = (Join-Path $PSScriptRoot '../Planning/Weapons158.csv'),
    [ValidatePattern('^\d+\.\d+\.\d+$')][string]$ExpectedVersion = '1.5.8',
    [switch]$RequireTextureEvidence,
    [switch]$RequireGripEvidence,
    [ValidateSet('Sun','Shade')][string]$Light
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$catalog = @(Import-Csv -LiteralPath $Checklist | Where-Object Scope -ceq 'Catalog')
$assemblies = @($catalog | Group-Object CurrentMesh,MovingPartMesh -CaseSensitive)
$meshes = @($catalog.CurrentMesh | Sort-Object -Unique)
$names = @($meshes | ForEach-Object { Split-Path $_ -Leaf } | Sort-Object -Unique)
# An explicitly supplied archived checklist can describe the previous Pulse body.
$pulse = if ($PSBoundParameters.ContainsKey('Checklist') -and $names -ccontains 'SM_Pulse') { 'SM_Pulse' } else { 'SM_Pulse158' }
if ($catalog.Count -ne 49 -or $assemblies.Count -ne 49 -or $meshes.Count -ne 49 -or $names.Count -ne 49 -or
    $names -cnotcontains $pulse -or $names -cnotcontains 'SM_LanceSleeve' -or $names -cnotcontains 'SM_Glacier158') {
    throw 'Review the 49 distinct catalog assemblies, including separate Lance and Glacier rigs.'
}

$log = Get-Content -LiteralPath (Join-Path $Directory 'Game.log') -Raw
$start = 'Test Started. Name={ArmoryFilm} Path={ModArena.Gear.ArmoryFilm}'
$success = 'Test Completed. Result={Success} Name={ArmoryFilm} Path={ModArena.Gear.ArmoryFilm}'
$begin = $log.LastIndexOf($start, [StringComparison]::Ordinal)
$end = $log.LastIndexOf($success, [StringComparison]::Ordinal)
if ($begin -lt 0 -or $end -le $begin) {
    throw 'Game.log must show a successful ModArena.Gear.ArmoryFilm run with -ArmoryReferenceViews.'
}
# Use the command line and project version from this invocation, not a folder name
# or an engine build number. Reject appended sessions with different provenance.
$preamble = $log.Substring(0, $begin)
$commands = [regex]::Matches($preamble, '(?m)^LogInit: Command Line: .*$')
if ($commands.Count -ne 1 -or $commands[0].Value -cnotmatch '\s-ArmoryReferenceViews(\s|$)') {
    throw 'Expected a single Unreal invocation with -ArmoryReferenceViews.'
}
$versions = [regex]::Matches($preamble, 'LogNetVersion: Set ProjectVersion to (\S+)\. Version Checksum')
if (!$versions.Count -or @($versions | Where-Object { $_.Groups[1].Value -cne $ExpectedVersion }).Count) {
    throw "Game.log must identify project version $ExpectedVersion before the capture."
}
$run = $log.Substring($begin, $end - $begin)
$pattern = '(?m)^\[([\d.:-]+)\].*?Tracing Screenshot "(SM_\w+|Treatment)" taken with size: (\d+) x (\d+)'
$photos = [regex]::Matches($run, $pattern)
$captures = @($photos | Where-Object { $_.Groups[2].Value -cne 'Treatment' })
if (!$Light) { $photos = $captures }
if ($RequireTextureEvidence -or $RequireGripEvidence -or $Light) {
    if ($captures.Count -ne $meshes.Count) { throw "Expected $($meshes.Count) collector captures in ArmoryFilm" }
    $formats = [ordered]@{}
    if ($RequireTextureEvidence) {
        # PT75 introduced residency logs. Only these original nine legacy sets include 512px maps.
        $legacy = 'SM_Tide','SM_Nova','SM_Loop','SM_Needle','SM_Nexus','SM_Crown','SM_Spark','SM_Wave','SM_SaltPrism'
        $formats.ARMORY_TEXTURES = 'maps=(\d+) minWidth=(\d+) incomplete=(\d+)'
    }
    if ($RequireGripEvidence) {
        # At rest Flux and Duet are singles. Lance has a dedicated arm mesh instead of a poseable glove.
        $singles = 'SM_Flux158','SM_Duet158','SM_Translocator158','SM_Tranquilizer158','SM_RailPistol158',
                   'SM_Spark','SM_Knot158','SM_Veil158','SM_Deagle158','SM_Wrench158'
        $formats.ARMORY_GRIP = 'hands=(\d+) bound=(\d+)'
        $gloves = 0
    }
    if ($Light) {
        $command = $commands[0].Value
        $modes = [regex]::Matches($command, '(?i)\s-ArmoryLight=(\S+)')
        if ($modes.Count -ne 1 -or $modes[0].Groups[1].Value -ine $Light -or
            $command -notmatch '\?Arena=Spillway(?=\?|\s|$)' -or $command -notmatch '\?Practice=1(?=\?|\s|$)') {
            throw "Expected a single -ArmoryLight=$Light invocation in Spillway practice"
        }
        # The Injector takes a second photograph on frame 13 without changing the weapon or grip.
        if ($photos.Count -ne $captures.Count + 1) { throw 'Expected one extra Treatment detail capture' }
        $site = if ($Light -eq 'Sun') { 'light=Sun eye=X=0.000 Y=768.000 Z=156.000 sunClear=1' }
                else { 'light=Shade eye=X=360.000 Y=1324.500 Z=156.000 sunClear=0' }
        $formats.ARMORY_LIGHT = 'frame=(2|13) ' + [regex]::Escape($site) + ' frontCm=(\d+\.\d) backCm=(\d+\.\d)'
    }
    # Read just the requested markers in emission order. Every record must be
    # between its preceding and current photo, in both log order and UTC time.
    $lines = [regex]::Matches($run, '(?m)^[^\n]*\b(?:' + ($formats.Keys -join '|') + ')\b[^\n]*')
    $expected = $meshes.Count * $formats.Count + [int][bool]$Light
    if ($lines.Count -ne $expected) { throw "Expected $expected ArmoryFilm evidence records, found $($lines.Count)." }
    $clock = '\[(\d{4}\.\d{2}\.\d{2}-\d{2}\.\d{2}\.\d{2}:\d{3})\]'
    $prefix = '^' + $clock + '\[ *\d+\]LogTemp: Display: '
    $previousStamp = [regex]::Match($preamble, '(?m)^' + $clock + '[^\r\n]*\z').Groups[1].Value
    if (!$previousStamp) { throw 'Missing ArmoryFilm start timestamp' }
    $previous = -1
    $previousName = ''
    $i = 0
    foreach ($photo in $photos) {
        $name = $photo.Groups[2].Value
        $detail = $name -ceq 'Treatment'
        if ($detail -and $previousName -cne 'SM_Injector158') { throw 'Treatment must immediately follow the Injector' }
        $collector = if ($detail) { $previousName } else { $name }
        foreach ($tag in $formats.Keys) {
            if ($detail -and $tag -cne 'ARMORY_LIGHT') { continue }
            $line = $lines[$i++]
            $format = $prefix + $tag + ' item=(/Game/\S+) ' + $formats[$tag] + '\r*$'
            $record = [regex]::Match($line.Value, $format)
            if (!$record.Success) { throw "Missing or malformed $tag record before $name" }
            $stamp, $mesh = $record.Groups[1..2].Value
            [void][datetime]::ParseExact($stamp, 'yyyy.MM.dd-HH.mm.ss:fff', [cultureinfo]::InvariantCulture)
            if ($mesh -cnotin $meshes -or (Split-Path $mesh -Leaf) -cne $collector) {
                throw "$tag record for $mesh does not match the expected $name capture"
            }
            if ($line.Index -le $previous -or $line.Index -ge $photo.Index -or
                [string]::CompareOrdinal($stamp, $previousStamp) -lt 0 -or
                [string]::CompareOrdinal($stamp, $photo.Groups[1].Value) -gt 0) {
                throw "Out-of-order $tag record for $name"
            }
            $previousStamp = $stamp
            switch ($tag) {
                ARMORY_TEXTURES {
                    $count, $width, $incomplete = $record.Groups[3..5].Value
                    $minimum = if ($name -cin $legacy) { 512 } else { 2048 }
                    # Current bakes each use one base color, normal, packed ORM and emissive map.
                    # Shared legacy sets use several tiled materials with repeated bindings.
                    $validCount = if ($name -cin $legacy) { [int]$count -ge 4 } else { [int]$count -eq 4 }
                    if (!$validCount -or [int]$incomplete -ne 0 -or [int]$width -lt $minimum) {
                        throw "Incomplete texture evidence for $name (maps=$count minWidth=$width incomplete=$incomplete)"
                    }
                    if ($name -ceq 'SM_LanceSleeve' -and ([int]$count -ne 4 -or [int]$width -ne 4096)) {
                        throw 'Lance requires four resident maps at 4096px'
                    }
                }
                ARMORY_GRIP {
                    $hands, $bound = $record.Groups[3..4].Value
                    $required = if ($name -ceq 'SM_LanceSleeve') { 0 } elseif ($name -cin $singles) { 1 } else { 2 }
                    if ([int]$hands -ne $required -or [int]$bound -ne 7 * $required) {
                        throw "Expected $required visible gloves with seven bindings each for $name (hands=$hands bound=$bound)"
                    }
                    $gloves += $required
                }
                ARMORY_LIGHT {
                    $frame, $front, $back = $record.Groups[3..5].Value
                    if (($frame -eq '13') -ne $detail -or [double]$front -lt 1000 -or [double]$front -gt 2000 -or
                        [math]::Abs([double]$back - 36) -gt 1) {
                        throw "Incorrect $Light sample for $name (frame=$frame frontCm=$front backCm=$back)"
                    }
                }
            }
        }
        $previous = $photo.Index
        $previousName = $name
        $previousStamp = $photo.Groups[1].Value
    }
}
$files = @(Get-ChildItem -LiteralPath $Directory -File -Filter '*.png' -Force)
$problems = [Collections.Generic.List[string]]::new()
$seen = @{}
$images = @{}

# WIC can still decode damaged PNG data. Check chunk boundaries and CRCs
# before decoding. A small in-memory helper avoids a PowerShell loop per byte.
Add-Type -AssemblyName PresentationCore
if (-not ('ArmoryPngChecks' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Buffers.Binary;
using System.IO;
public static class ArmoryPngChecks
{
    static readonly uint[] Table = new uint[256];
    static ArmoryPngChecks()
    {
        for (uint i = 0; i < Table.Length; i++) {
            uint c = i;
            for (int bit = 0; bit < 8; bit++)
                c = (c >> 1) ^ ((c & 1) != 0 ? 0xedb88320u : 0);
            Table[i] = c;
        }
    }
    public static void Validate(byte[] data)
    {
        if (data.Length < 33 || BinaryPrimitives.ReadUInt64BigEndian(data) != 0x89504e470d0a1a0aUL)
            throw new InvalidDataException("Invalid PNG signature");
        int pos = 8;
        while (pos <= data.Length - 12) {
            int size = BinaryPrimitives.ReadInt32BigEndian(data.AsSpan(pos));
            if (size < 0 || size > data.Length - pos - 12)
                throw new InvalidDataException("Invalid PNG chunk length");
            int end = pos + 8 + size;
            uint crc = uint.MaxValue;
            for (int i = pos + 4; i < end; i++)
                crc = Table[(crc ^ data[i]) & 255] ^ (crc >> 8);
            if (~crc != BinaryPrimitives.ReadUInt32BigEndian(data.AsSpan(end)))
                throw new InvalidDataException("PNG chunk CRC mismatch");
            if (BinaryPrimitives.ReadUInt32BigEndian(data.AsSpan(pos + 4)) == 0x49454e44) {
                if (size != 0 || end + 4 != data.Length)
                    throw new InvalidDataException("Invalid IEND or trailing bytes");
                return;
            }
            pos = end + 4;
        }
        throw new InvalidDataException("Missing PNG end marker");
    }
}
'@
}

function Get-ArmoryPixelDigest([string]$File, [int]$Width, [int]$Height) {
    $data = [IO.File]::ReadAllBytes($File)
    [ArmoryPngChecks]::Validate($data)
    $stream = [IO.MemoryStream]::new($data, $false)
    try {
        $decoder = [System.Windows.Media.Imaging.PngBitmapDecoder]::new(
            $stream, [System.Windows.Media.Imaging.BitmapCreateOptions]::IgnoreColorProfile,
            [System.Windows.Media.Imaging.BitmapCacheOption]::OnLoad)
        $frame = $decoder.Frames[0]
        if ($frame.PixelWidth -ne $Width -or $frame.PixelHeight -ne $Height) {
            throw "Expected $Width x $Height, found $($frame.PixelWidth) x $($frame.PixelHeight)"
        }
        $rgb = [System.Windows.Media.Imaging.FormatConvertedBitmap]::new(
            $frame, [System.Windows.Media.PixelFormats]::Bgr24, $null, 0)
        $pixels = [byte[]]::new(3 * $Width * $Height)
        $rgb.CopyPixels($pixels, 3 * $Width, 0)
        [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($pixels))
    } finally { $stream.Dispose() }
}

foreach ($file in $files) {
    if ($names -cnotcontains $file.BaseName) { $problems.Add("Unexpected PNG $($file.Name)") }
}
foreach ($capture in $photos) {
    $stamp, $name, $width, $height = $capture.Groups[1..4].Value
    if ($name -ceq 'Treatment') {
        $file = Get-Item -LiteralPath (Join-Path $Directory 'Details/Treatment.png') -ErrorAction SilentlyContinue
    } else {
        if ($names -cnotcontains $name) { $problems.Add("Unexpected logged capture $name"); continue }
        $file = $files | Where-Object BaseName -ceq $name
    }
    if ($seen.ContainsKey($name)) { $problems.Add("Duplicate logged capture $name"); continue }
    $seen[$name] = $true
    if (!$file) { $problems.Add("Missing $name.png"); continue }
    $utc = [datetime]::ParseExact($stamp, 'yyyy.MM.dd-HH.mm.ss:fff', [cultureinfo]::InvariantCulture,
        [Globalization.DateTimeStyles]::AssumeUniversal -bor [Globalization.DateTimeStyles]::AdjustToUniversal)
    # Unreal traces each request immediately before asynchronously writing the file.
    $lag = ($file.LastWriteTimeUtc - $utc).TotalSeconds
    if ($lag -lt -0.001 -or $lag -gt 2) {
        $problems.Add("Stale or replaced $name.png (write time differs from logged capture by $([math]::Round($lag,3)) s)")
    }
    try {
        $digest = Get-ArmoryPixelDigest $file.FullName $width $height
        if ($images.ContainsKey($digest)) { $problems.Add("Duplicate image $name.png matches $($images[$digest]).png") }
        else { $images[$digest] = $name }
    } catch {
        $problems.Add("Invalid $name.png - $($_.Exception.GetBaseException().Message)")
    }
}
foreach ($name in $names) {
    if (!$seen.ContainsKey($name)) { $problems.Add("Missing logged capture $name") }
}
if ($problems.Count) { throw ($problems -join [Environment]::NewLine) }
if ($RequireTextureEvidence) {
    "PASS $($captures.Count) collector texture records paired with captures. Lance reports four 4096px maps."
}
if ($RequireGripEvidence) {
    "PASS $($captures.Count) grip records with $gloves visible gloves and $($gloves * 7) material bindings."
}
if ($Light) {
    "PASS $($photos.Count) Spillway $Light camera and sunlight records including the Injector treatment detail."
}
"PASS ArmoryFilm v$ExpectedVersion recorded $($captures.Count) distinct decoded PNGs for $($assemblies.Count) assemblies in $Directory."
"Pulse uses $pulse, Lance uses SM_LanceSleeve and Glacier uses SM_Glacier158. This checks reference captures only. Gameplay, mode-specific effects and player approval require separate evidence."
