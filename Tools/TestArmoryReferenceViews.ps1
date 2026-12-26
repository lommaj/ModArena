#Requires -Version 7.4
# Read-only validation of an Unreal -ArmoryReferenceViews run on Windows.
# Keep Game.log beside the original PNGs, preserving UTC last-write times.
[CmdletBinding()]
param(
    [Parameter(Mandatory, Position=0)][Alias('Folder','Path')][string]$Directory,
    [string]$Checklist = (Join-Path $PSScriptRoot '../Planning/Weapons158.csv'),
    [ValidatePattern('^\d+\.\d+\.\d+$')][string]$ExpectedVersion = '1.5.8',
    [switch]$RequireTextureEvidence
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
$pattern = '(?m)^\[([\d.:-]+)\].*?Tracing Screenshot "(SM_\w+)" taken with size: (\d+) x (\d+)'
$captures = [regex]::Matches($run, $pattern)
if ($RequireTextureEvidence) {
    # PT75 introduced residency logs. These nine legacy material sets include
    # 512px maps. Limit the exception to the original mesh names so replacements
    # inherit the standard 2048px minimum.
    $legacy = 'SM_Tide','SM_Nova','SM_Loop','SM_Needle','SM_Nexus','SM_Crown','SM_Spark','SM_Wave','SM_SaltPrism'
    $lines = [regex]::Matches($run, '(?m)^[^\n]*\bARMORY_TEXTURES\b[^\n]*')
    if ($lines.Count -ne $meshes.Count -or $captures.Count -ne $meshes.Count) {
        throw "Expected $($meshes.Count) texture records and captures in ArmoryFilm, found $($lines.Count) and $($captures.Count)."
    }
    $clock = '\[(\d{4}\.\d{2}\.\d{2}-\d{2}\.\d{2}\.\d{2}:\d{3})\]'
    $format = '^' + $clock + '\[ *\d+\]LogTemp: Display: ' +
              'ARMORY_TEXTURES item=(/Game/\S+) maps=(\d+) minWidth=(\d+) incomplete=(\d+)\r*$'
    $previous = -1
    $previousStamp = [regex]::Match($preamble, '(?m)^' + $clock + '[^\r\n]*\z').Groups[1].Value
    if (!$previousStamp) { throw 'Missing ArmoryFilm start timestamp' }
    for ($i=0; $i -lt $lines.Count; ++$i) {
        $line = $lines[$i]
        $photo = $captures[$i]
        $name = $photo.Groups[2].Value
        $record = [regex]::Match($line.Value, $format)
        if (!$record.Success) { throw "Malformed texture record before $name" }
        $stamp, $mesh, $count, $width, $incomplete = $record.Groups[1..5].Value
        [void][datetime]::ParseExact($stamp, 'yyyy.MM.dd-HH.mm.ss:fff', [cultureinfo]::InvariantCulture)
        if ($mesh -cnotin $meshes -or (Split-Path $mesh -Leaf) -cne $name) {
            throw "Texture record for $mesh does not match the expected $name capture"
        }
        # Require exactly one record between the preceding photo and this one,
        # even if an old line was copied forward with its original timestamp.
        if ($line.Index -le $previous -or $line.Index -ge $photo.Index -or
            [string]::CompareOrdinal($stamp, $previousStamp) -lt 0 -or
            [string]::CompareOrdinal($stamp, $photo.Groups[1].Value) -gt 0) {
            throw "Out-of-order texture record for $name"
        }
        $previous = $photo.Index
        $previousStamp = $photo.Groups[1].Value
        $minimum = if ($name -cin $legacy) { 512 } else { 2048 }
        if ([int]$count -lt 1 -or [int]$incomplete -ne 0 -or [int]$width -lt $minimum) {
            throw "Incomplete texture evidence for $name (maps=$count minWidth=$width incomplete=$incomplete)"
        }
        if ($name -ceq 'SM_LanceSleeve' -and ([int]$count -ne 4 -or [int]$width -ne 4096)) {
            throw 'Lance requires four resident maps at 4096px'
        }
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
foreach ($capture in $captures) {
    $stamp, $name, $width, $height = $capture.Groups[1..4].Value
    if ($names -cnotcontains $name) { $problems.Add("Unexpected logged capture $name"); continue }
    if ($seen.ContainsKey($name)) { $problems.Add("Duplicate logged capture $name"); continue }
    $seen[$name] = $true
    $file = $files | Where-Object BaseName -ceq $name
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
    "PASS $($lines.Count) collector texture records paired with captures. Lance reports four 4096px maps."
}
"PASS ArmoryFilm v$ExpectedVersion recorded $($images.Count) distinct decoded PNGs for $($assemblies.Count) assemblies in $Directory."
"Pulse uses $pulse, Lance uses SM_LanceSleeve and Glacier uses SM_Glacier158. This checks reference captures only. Gameplay, mode-specific effects and player approval require separate evidence."
