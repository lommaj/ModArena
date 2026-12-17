# Query the event payload directly. Rendering a localized event message can
# fail with a SID formatting error even when the provider recorded valid XML.
function Get-ShippingFirewallEventId {
    [CmdletBinding()]
    param([Parameter(Mandatory)][string]$Channel,
          [Parameter(Mandatory)][datetime]$Start,
          [Parameter(Mandatory)][string[]]$Binaries)
    $query=[System.Diagnostics.Eventing.Reader.EventLogQuery]::new(
        $Channel,[System.Diagnostics.Eventing.Reader.PathType]::LogName)
    $query.ReverseDirection=$true
    $reader=[System.Diagnostics.Eventing.Reader.EventLogReader]::new($query)
    try{
        while($null -ne ($entry=$reader.ReadEvent())){
            try{
                if($null -eq $entry.TimeCreated){throw 'Missing firewall event timestamp'}
                if($entry.TimeCreated -lt $Start){break}
                $payload=([xml]$entry.ToXml()).DocumentElement.InnerText
                foreach($path in $Binaries){
                    if([string]::IsNullOrWhiteSpace($path)){throw 'Missing game executable path'}
                    if($payload.IndexOf($path,[StringComparison]::OrdinalIgnoreCase) -ge 0){
                        $entry.Id
                        break
                    }
                }
            }finally{$entry.Dispose()}
        }
    }finally{$reader.Dispose()}
}
