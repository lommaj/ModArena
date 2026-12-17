#requires -Version 7.4
# A native stderr message inside a thread job can be rethrown by Receive-Job
# despite a successful Docker exit. Inspect only a finished job, retain the
# diagnostic and keep all server, container and socket assertions mandatory.
function Receive-ShippingBridge {
    param([Parameter(Mandatory)]$Job)
    if($Job.State -ne 'Completed'){
        $reason=$Job.JobStateInfo.Reason
        throw "Docker bridge job ended in $($Job.State). $reason"
    }
    $diagnostic="wsl: Failed to start the systemd user session for 'root'. See journalctl for more details."
    Receive-Job -Job $Job -ErrorAction Continue 2>&1 | ForEach-Object {
        if($_ -is [System.Management.Automation.ErrorRecord]){
            if($_.FullyQualifiedErrorId -notin 'NativeCommandError','NativeCommandErrorMessage' -or
               $_.ToString().Trim() -cne $diagnostic){throw $_}
            Write-Warning $diagnostic
            "WSL warning on successful command. $diagnostic"
        }else{$_}
    }
}
