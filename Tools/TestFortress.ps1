param(
    [string]$EngineRoot = "$HOME\Epic Games\UE_5.9",
    [string]$Python,
    [switch]$SelfTest
)
$ErrorActionPreference = 'Stop'
if (!$Python) {
    $bundled = Join-Path $EngineRoot 'Engine\Binaries\ThirdParty\Python3'
    $Python = Get-ChildItem -LiteralPath $bundled -Recurse -Filter python.exe -File |
        Where-Object FullName -Match '\\Win64\\python\.exe$' |
        Select-Object -First 1 -ExpandProperty FullName
}
if (!$Python) { throw 'Pass -Python with a Python 3.10 or newer executable.' }
$options = @()
if ($SelfTest) { $options += '--self-test' }
& $Python (Join-Path $PSScriptRoot 'TestFortress.py') @options
if ($LASTEXITCODE) { throw "Fortress checks failed with code $LASTEXITCODE" }
