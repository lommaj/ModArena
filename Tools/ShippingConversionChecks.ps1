# The LAN browser and the gameplay socket can coexist in Join.
function Get-ConversionPort($Endpoints,[bool]$Online,[int]$PreviousPort,[string]$Name){
    $game=@()
    $discovery=0
    foreach($endpoint in $Endpoints){
        if($endpoint.LocalAddress -eq '0.0.0.0' -and $endpoint.LocalPort -eq 17869){
            if(++$discovery -gt 1){throw "$Name has duplicate discovery listeners"}
        }else{$game+=$endpoint}
    }
    if(!$Online){
        if($game.Count){throw "$Name unexpected network socket outside play"}
        return
    }
    if($game.Count -ne 1 -or $game[0].LocalAddress -ne '127.0.0.1' -or !$game[0].LocalPort -or
       ($PreviousPort -and $PreviousPort -ne $game[0].LocalPort)){
        throw "$Name expected a stable loopback game socket"
    }
    $game[0].LocalPort
}

function Wait-ConversionSession([string]$Stage,[string]$Class,[string]$Map){
    # The room is announced before the statistics writer starts on some builds.
    $null=Wait-ConversionMarker $Stage
    $text=Wait-ConversionMarker 'STATS session=[0-9a-fA-F]{32}\b'
    if($text -notmatch $Stage){throw 'Room marker missing from session log'}
    if($text -notmatch "Game class is '$Class'"){throw "Expected game class $Class"}
    if($text -notmatch "LOCATION $Map practice=0\b"){throw "Expected arena $Map"}
    if($text -notmatch 'STATS session=([0-9a-fA-F]{32})\b'){throw 'Missing valid server session ID'}
    $Matches[1]
}
