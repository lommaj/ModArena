# Use the normal lobby before joining. Only the first player edits a local layout.
function Set-ShippingRoomControls($Proof,$Client){
    if($Client.Name -cne 'First'){throw 'Only the first client should edit controls'}
    Send-ShippingKeys $Proof $Client Up,Up,Enter,Up,Up,Enter,Enter
    Send-ShippingBinding $Proof $Client 1
    Send-ShippingKeys $Proof $Client Down,Down,Down,Down,Down,Enter
    Send-ShippingBinding $Proof $Client 2
    # From primary (row 5), wrap backwards past the first row, Discard and Defaults.
    Send-ShippingKeys $Proof $Client (@('Up')*8+@('Enter','Escape'))
    $Proof.Report.rebindFirst=$true
    Confirm-RoomLayouts $Proof.Dir 'First','Second'
}

function Confirm-RoomLayouts([string]$Directory,[string[]]$Seats){
    foreach($name in $Seats){
        $file=Join-Path $Directory "$name\Saved\Config\Windows\GameUserSettings.ini"
        $layout=@()
        if(Test-Path -LiteralPath $file){
            $read=$false
            foreach($line in Get-Content -LiteralPath $file){
                $text=$line.Trim()
                if($text -match '^\[.*\]$'){$read=$text -ceq '[ModArena.Bindings]'}
                elseif($read -and $text -match '^Layout\s*=\s*(.*)$'){$layout+=$Matches[1].Trim('"')}
            }
        }
        if($name -ceq 'First'){
            $expected='v1|W:One|S:S|A:A|D:D|SpaceBar:SpaceBar|LeftMouseButton:Two|RightMouseButton:RightMouseButton|E:E|G:G|Tab:Tab|One:W|Two:LeftMouseButton|Three:Three|Four:Four|Five:Five|Six:Six|Seven:Seven|Eight:Eight|Nine:Nine|Zero:Zero|MouseScrollUp:MouseScrollUp|MouseScrollDown:MouseScrollDown'
            if($layout.Count -ne 1 -or $layout[0] -cne $expected){throw 'Expected Forward on 1, Primary on 2 and both displaced slots preserved'}
        }elseif($layout.Count){throw "Layout leaked to $name"}
    }
}

function Confirm-ShippingRoomControls($Report,[string]$Directory){
    if(!$Report['rebindFirst'] -or $Report.mode -cne 'DM' -or !$Report.replacement -or
       $Report.rounds.Count -ne 2 -or ($Report.rounds.winner -join ',') -cne 'First,Third'){
        throw 'Missing mixed-control deathmatch with a replacement player'
    }
    Confirm-RoomLayouts $Directory 'First','Second','Third'
    $actions=@($Report.keys|Where-Object {$_ -match ' held$'})
    if(($actions -join ',') -cne 'First 1 held,Third W held,First 2 held,First 1 held,Third W held,Third primary held'){
        throw 'Expected custom and default inputs on opposing clients in both matches'
    }
    $start=@($Report.keys|Select-Object -First 25)
    $menu='First Up,First Up,First Enter,First Up,First Up,First Enter,First Enter,First 1,First Down,First Down,First Down,First Down,First Down,First Enter,First 2,'+
        ('First Up,'*8)+'First Enter,First Escape'
    if(($start -join ',') -cne $menu){throw 'Missing keyboard-only edits before connecting'}
    Write-Host 'PASS independent layouts, mapped primary win and default primary rematch'
}
