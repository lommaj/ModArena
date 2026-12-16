#requires -Version 7.4
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [switch]$VerifyOnly
)
$ErrorActionPreference='Stop'
$job=(Resolve-Path -LiteralPath $PackageRoot).Path
$source=Join-Path $job 'Archive\Windows'
$zip=Join-Path $job 'ModArena-Windows.zip'
$expected=@{}
foreach($line in Get-Content -LiteralPath "$job\archive-sha256.txt"){
    if($line -notmatch '^([0-9a-f]{64}) Archive\\(Windows\\.+)$'){throw 'Malformed Windows package manifest.'}
    $key=$Matches[2].Replace('\','/')
    if($expected.ContainsKey($key) -or $key.Contains(':') -or $key.Split('/') -contains '..'){throw "Invalid manifest path $key"}
    $expected.Add($key,$Matches[1])
}
$configuration=if(Test-Path -LiteralPath "$job\configuration.txt"){(Get-Content -LiteralPath "$job\configuration.txt" -Raw).Trim()}else{'Development'}
if($configuration -notin 'Development','Shipping'){throw 'Unknown build configuration'}
$binary=if($configuration -eq 'Shipping'){'ModArena-Win64-Shipping.exe'}else{'ModArena.exe'}
foreach($required in 'Windows/Play ModArena.cmd','Windows/Play Private.cmd','Windows/ModArena.exe',"Windows/ModArena/Binaries/Win64/$binary"){
    if(!$expected.ContainsKey($required)){throw "Missing launcher or executable $required"}
}
if(!$VerifyOnly){
    if(Test-Path -LiteralPath $zip){throw "Preserving existing ZIP. Use -VerifyOnly for $zip"}
    $files=@(Get-ChildItem -LiteralPath $source -File -Force -Recurse)
    if($files.Count -ne $expected.Count){throw 'Unexpected input file count'}
    foreach($f in $files){
        $name=[IO.Path]::GetRelativePath("$job\Archive",$f.FullName).Replace('\','/')
        if((Get-FileHash -LiteralPath $f.FullName).Hash -ne $expected[$name]){throw "Source file changed at $name"}
    }
    # Use the built-in ZIP implementation. Preserve one enclosing Windows directory.
    [IO.Compression.ZipFile]::CreateFromDirectory($source,$zip,[IO.Compression.CompressionLevel]::Fastest,$true)
}
$archive=[IO.Compression.ZipFile]::OpenRead($zip)
$seen=@{}
$bytes=0L
try{
    foreach($entry in $archive.Entries){
        $path=$entry.FullName.Replace('\','/')
        if($path.EndsWith('/') -and !$entry.Length){continue}
        if(!$expected.ContainsKey($path) -or $seen.ContainsKey($path)){throw "Unexpected or duplicate ZIP member $path"}
        $stream=$entry.Open()
        try{
            $sha=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($stream))
            if($sha -ne $expected[$path]){throw "ZIP hash mismatch at $path"}
        }finally{$stream.Dispose()}
        $seen.Add($path,$sha)
        $bytes+=$entry.Length
    }
}finally{$archive.Dispose()}
if($seen.Count -ne $expected.Count){throw 'Missing ZIP members'}
$actual=(Get-FileHash -LiteralPath $zip).Hash
if(!$VerifyOnly){"$actual  ModArena-Windows.zip" | Set-Content -LiteralPath "$zip.sha256" -Encoding ascii}
elseif((Get-Content -LiteralPath "$zip.sha256" -Raw).Trim() -ne "$actual  ModArena-Windows.zip"){throw 'ZIP checksum changed'}
Write-Output "Verified $($seen.Count) file SHA-256 hashes, $bytes bytes uncompressed."
Write-Output "$zip ($((Get-Item -LiteralPath $zip).Length) bytes)"
Write-Output "SHA-256 $actual"
