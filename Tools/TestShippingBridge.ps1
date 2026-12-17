#requires -Version 7.4
# Exercise the same native stderr and Receive-Job boundary without WSL, a
# container, network activity or a change to user firewall settings.
$ErrorActionPreference='Stop'
. "$PSScriptRoot\ShippingBridge.ps1"
foreach($case in 'clean','notice','unrelated','failed','otherError'){
    $job=Start-ThreadJob -ArgumentList $case -ScriptBlock {
        param($Case)
        $ErrorActionPreference='Stop'
        if($Case -in 'notice','failed'){
            & pwsh -NoProfile -NonInteractive -Command "[Console]::Error.WriteLine(`"wsl: Failed to start the systemd user session for 'root'. See journalctl for more details.`")"
        }
        if($Case -eq 'unrelated'){& pwsh -NoProfile -NonInteractive -Command "[Console]::Error.WriteLine('docker: operation failed')"}
        if($Case -eq 'failed'){throw 'nonzero Docker exit'}
        if($Case -eq 'otherError'){Write-Error 'unexpected' -ErrorAction Continue}
        'ready'
    }
    try{
        if(!(Wait-Job -Job $job -Timeout 30)){throw 'Bridge test job timed out'}
        $failed=$false
        $messages=@()
        try{$messages=@(Receive-ShippingBridge -Job $job -WarningAction SilentlyContinue)}
        catch{$failed=$true;if($case -in 'clean','notice'){throw}}
        if($failed -ne ($case -in 'failed','otherError','unrelated')){throw "Bad status for $case"}
        if(!$failed -and $messages -cnotcontains 'ready'){throw 'Lost native stdout'}
        if($case -eq 'notice' -and !($messages -match 'WSL warning on successful command')){throw 'Lost warning'}
    }finally{Remove-Job -Job $job -Force}
}
'PASS clean job, retained WSL warning, unrelated stderr, failed job and non-native error'
