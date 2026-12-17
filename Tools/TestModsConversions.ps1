#requires -Version 7.4
# Never installs source or runs a generated program. Optional MSVC checks use /Zs.
[CmdletBinding()]
param([switch]$CheckCpp)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$mods=Join-Path $PSScriptRoot '../Mods'
$recipe=Join-Path $mods 'Fixtures/Wavelength.profile.json'
$generate=Join-Path $PSScriptRoot 'New-ModConversion.ps1'
$verify=Join-Path $PSScriptRoot 'Test-ModConversion.ps1'
$profile=Join-Path $PSScriptRoot 'New-ModProfile.ps1'
$migrate=Join-Path $PSScriptRoot 'ConvertTo-ModRecipe.ps1'
$work=[IO.Directory]::CreateTempSubdirectory('ModArena-Composition-').FullName
$rejected=[Collections.Generic.List[string]]::new()
function Assert-ConversionFailure([string]$Expected,[scriptblock]$Action) {
    try {& $Action | Out-Null}
    catch {
        if(!$_.Exception.Message.Contains($Expected)){throw}
        $rejected.Add($Expected)
        return
    }
    throw "Expected rejection for $Expected"
}
try {
    $original=Get-Content -LiteralPath $recipe -Raw
    $base=& $generate -Recipe $recipe -OutputDirectory "$work/base" -Switches 3 | ConvertFrom-Json
    if($base.rulesHash -cne '07a548878657837372b1817ffe0943aa' -or $base.sha256.PSObject.Properties.Name.Count -ne 6){
        throw 'Unexpected Wavelength default digest or file count.'
    }
    & $verify -Bundle "$work/base" | Out-Null
    Write-Output "Fresh Wavelength bundle verified. Rules $($base.rulesHash), conversion $($base.conversionHash)."
    if($CheckCpp){
        $compiler=Get-ChildItem -Path "$env:ProgramFiles\Microsoft Visual Studio\*\*\VC\Tools\MSVC\*\bin\Hostx64\x64\cl.exe" -File |
            Sort-Object FullName -Descending | Select-Object -First 1
        if(!$compiler){throw 'MSVC x64 is required for -CheckCpp.'}
        @(
          '#include "base/Source/ModArena/Conversion/Wavelength/FieldWavelengthRules.h"'
          'using namespace FieldWavelength;'
          'static_assert(Points(0,0,-520)==2 && Points(0,0,520)==1);'
          'static_assert(Points(7.99,190,-330)==2 && Points(7.99,191,-330)==1);'
          'static_assert(Points(8,0,-520)==1 && Points(8,0,520)==2);'
          'static_assert(Points(16,0,-520)==2 && Points(16,0,0)==1);'
          'static_assert(Lift(true)>Lift(false) && Lift(false)==1.f);'
          'static_assert(Note(Side(0))==440 && Note(Side(8))==660);'
        ) | Set-Content -LiteralPath "$work/check.cpp" -Encoding ascii
        & $compiler.FullName /nologo /std:c++20 /Zs /WX "$work/check.cpp"
        if($LASTEXITCODE){throw 'Portable rules failed static assertions.'}
        Write-Output 'MSVC syntax-only check passed six assertions on the generated rules header.'
    }

    # The unversioned reader has no inheritance. Verify that migration preserves
    # the exact canonical numeric spelling, including significant trailing zeroes.
    $legacy=Join-Path $mods 'Examples/Legacy.ini'
    & $migrate -LegacyIni $legacy -Author ModArena -Rights 'Example only.' | Set-Content "$work/legacy.json"
    $converted=& $profile -Recipe "$work/legacy.json"
    if($converted.resolvedIni -cne ("[Arena]"+[char]10+'Goal=5'+[char]10)){throw 'Legacy fixture migration changed rules.'}
    '[Arena]','speed=945.00','gRaVitY=1.20' | Set-Content "$work/Floating.ini"
    & $migrate -LegacyIni "$work/Floating.ini" -Author ModArena -Rights 'Example only.' | Set-Content "$work/Floating.json"
    $converted=& $profile -Recipe "$work/Floating.json"
    if(!$converted.resolvedIni.Contains('Gravity=1.20') -or !$converted.resolvedIni.Contains('Speed=945.00')){
        throw 'Migration altered numeric spelling.'
    }
    Assert-ConversionFailure 'already has a manifest' {& $migrate -LegacyIni "$mods/Foundry.ini" -Author Test -Rights Test}
    '[Arena]','Goal=2','Goal=3' | Set-Content "$work/Bad.ini"
    Assert-ConversionFailure 'duplicate' {& $migrate -LegacyIni "$work/Bad.ini" -Author Test -Rights Test}
    '[Arena]','Gravity=.9' | Set-Content "$work/Bad.ini"
    Assert-ConversionFailure 'non-JSON decimal' {& $migrate -LegacyIni "$work/Bad.ini" -Author Test -Rights Test}
    '[Arena]','Goal=123' | Set-Content "$work/Bad.ini"
    Assert-ConversionFailure '/rules/Goal' {& $migrate -LegacyIni "$work/Bad.ini" -Author Test -Rights Test}
    Write-Output 'Migrated unversioned INI data to recipe API 1, preserving numeric spelling.'

    # Build two separate installations with a shared Foundry parent. Drift
    # controls speed and gravity. Arc independently controls jump speed.
    $layer=$original | ConvertFrom-Json
    $layer.id='Arc'
    $layer.rules=[ordered]@{JumpSpeed=760}
    $layer | ConvertTo-Json -Depth 5 | Set-Content "$work/arc.json"
    $root=$original | ConvertFrom-Json
    $root.dependencies=@(@{id='Drift';version='1.0.0'},@{id='Arc';version='1.0.0'})
    $root.rules=[ordered]@{Goal=17}
    $root | ConvertTo-Json -Depth 5 | Set-Content "$work/stack.json"
    foreach($side in 'host','client'){
        $folder=(New-Item -ItemType Directory "$work/$side").FullName
        foreach($file in 'Foundry.ini','Foundry.mod.json'){Copy-Item -LiteralPath "$mods/$file" -Destination $folder}
        foreach($source in "$mods/Fixtures/Drift.profile.json","$work/arc.json"){
            & $profile -Recipe $source -ModsRoot $folder -OutputDirectory $folder | Out-Null
        }
        $result=& $profile -Recipe "$work/stack.json" -ModsRoot $folder -OutputDirectory $folder
        if($result.order -cne 'foundry@1.0.0 -> drift@1.0.0 -> arc@1.0.0 -> wavelength@1.0.0'){throw 'Unexpected load order.'}
        foreach($setting in 'Goal=17','JumpSpeed=760','Gravity=1.55','Speed=970'){
            if(!$result.resolvedIni.Contains($setting)){throw "Missing composed setting $setting"}
        }
        & $generate -Recipe "$work/stack.json" -ModsRoot $folder -OutputDirectory "$work/$side-bundle" -Switches 15 | Out-Null
    }
    $compare=@{Bundle="$work/host-bundle";ModsRoot="$work/host";ClientBundle="$work/client-bundle";ClientModsRoot="$work/client"}
    $check=& $verify @compare
    @{
        api=1;port=17777;maxPlayers=4;required=@{Foundry='1.0.0';Drift='1.0.0';Arc='1.0.0';Wavelength='1.0.0'}
        rotation=@(@{arena='PumpHouse';profile='Wavelength'})
    } | ConvertTo-Json -Depth 6 | Set-Content "$work/rotation.json"
    $hostCheck=Join-Path $PSScriptRoot 'TestModsHost.ps1'
    $preflight=@{Config="$work/rotation.json";ModsRoot="$work/host";ClientModsRoot="$work/client"}
    $round=& $hostCheck @preflight
    if(!$check.clientChecked -or $check.rulesHash -cne $round.RulesHash){throw 'Host and creator compatibility disagree.'}
    Write-Output "Two independent installs matched. Rules $($check.rulesHash), conversion $($check.conversionHash)."

    & $generate -Recipe "$work/stack.json" -ModsRoot "$work/client" -OutputDirectory "$work/mask" -Switches 1 | Out-Null
    $compare.ClientBundle="$work/mask"
    Assert-ConversionFailure 'Incompatible switches' {& $verify @compare}
    $root.version='1.1.0'
    $root | ConvertTo-Json -Depth 5 | Set-Content "$work/upgrade.json"
    & $generate -Recipe "$work/upgrade.json" -ModsRoot "$work/client" -OutputDirectory "$work/upgrade" -Switches 15 | Out-Null
    $compare.ClientBundle="$work/upgrade"
    Assert-ConversionFailure 'Incompatible order' {& $verify @compare}
    & $generate -Recipe "$work/upgrade.json" -ModsRoot "$work/host" -OutputDirectory "$work/newHost" -Switches 15 | Out-Null
    $compare.Bundle="$work/newHost"
    $upgraded=& $verify @compare
    if($upgraded.rulesHash -cne $check.rulesHash -or $upgraded.conversionHash -ceq $check.conversionHash){
        throw 'Version-only upgrade should change only the conversion fingerprint.'
    }
    '[Arena]','JumpSpeed=762' | Set-Content "$work/client/Arc.ini"
    Assert-ConversionFailure 'Profile mismatch' {& $hostCheck @preflight}
    Assert-ConversionFailure 'Content mismatch' {& $verify @compare}
    & $generate -Recipe "$work/upgrade.json" -ModsRoot "$work/client" -OutputDirectory "$work/changed" -Switches 15 | Out-Null
    $compare.ClientBundle="$work/changed"
    Assert-ConversionFailure 'Incompatible rulesHash' {& $verify @compare}

    # Inert text only. No executable or untrusted source is launched.
    'unexpected' | Set-Content "$work/base/unknown.dll"
    Assert-ConversionFailure 'Unrecognized file' {& $verify -Bundle "$work/base"}
    Remove-Item -LiteralPath "$work/base/unknown.dll"
    Add-Content -LiteralPath "$work/base/Source/ModArena/Conversion/Wavelength/FieldWavelengthMode.cpp" -Value '// changed'
    Assert-ConversionFailure 'Content mismatch' {& $verify -Bundle "$work/base"}
    $original.Replace('"api": 1','"api": 9') | Set-Content "$work/future.json"
    Assert-ConversionFailure '/api' {& $generate -Recipe "$work/future.json" -OutputDirectory "$work/bad"}
    $original.Replace('Wavelength','bad-id') | Set-Content "$work/invalid.json"
    Assert-ConversionFailure '/id' {& $generate -Recipe "$work/invalid.json" -OutputDirectory "$work/bad"}
    $original.Replace('"rules":','"executable":"unknown","rules":') | Set-Content "$work/invalid.json"
    Assert-ConversionFailure '/executable' {& $generate -Recipe "$work/invalid.json" -OutputDirectory "$work/bad"}
    Assert-ConversionFailure 'Switches' {& $generate -Recipe $recipe -OutputDirectory "$work/bad" -Switches 16}
    Write-Output "Matched upgrade 1.0.0 to 1.1.0, rejected $($rejected.Count) incompatible or invalid cases."
} finally {
    $parent=(Resolve-Path -LiteralPath ([IO.Path]::GetTempPath())).Path.TrimEnd('\','/')
    $actual=(Resolve-Path -LiteralPath $work).Path
    if((Split-Path $actual -Parent) -ne $parent -or (Split-Path $actual -Leaf) -notlike 'ModArena-Composition-*'){
        throw "Unexpected test directory $actual"
    }
    Remove-Item -LiteralPath $actual -Recurse -Force
}
