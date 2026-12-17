# Audit only the staged two-player RelayCrew fixture, not ordinary play.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Path)
$ErrorActionPreference='Stop'
$events=@(Get-Content -LiteralPath $Path | ConvertFrom-Json)
$casts=@($events | Where-Object event -eq 'relay.support')
if(($casts.value -join ',') -ne '1,0,1,2,3,4,5,1,1'){
    throw 'Relay fixture spent a denied charge or missed a support use'
}
$a=$casts[0].actor
$b=$casts[1].actor
if($a -eq $b -or ($casts.actor -join ',') -ne "$a,$b,$a,$a,$a,$a,$a,$a,$a"){
    throw 'Wrong Relay support users'
}
# Warden #3 helps only the caster against an ally's stronger shield.
# Warden #4 refills the ally. Only the latter can earn an assist.
$helpers=@($events | Where-Object event -eq 'relay.assist')
if(($helpers.actor -join ',') -ne "$b,$a,$b,$b,$b" -or ($helpers.value -join ',') -ne '1,0,2,5,1' -or
   $helpers[-1].seq -ne $casts[-1].seq+1){
    throw 'Relay fixture counted an ineffective buff or missed a valid assist'
}
$restores=@($events | Where-Object event -eq 'relay.restore')
$own=@($restores | Where-Object actor -eq $a)
$ally=@($restores | Where-Object actor -eq $b)
if($restores.Count -ne 3 -or ($own.value -join ',') -ne '35,8' -or ($ally.value -join ',') -ne '14' -or
   $ally[0].seq -ne $helpers[2].seq+1){
    throw 'Relay fixture did not credit 35 self HP, 14 teammate HP and 8 contact HP'
}
Write-Output 'Relay telemetry verified 9 casts, 5 effective assists and 57 restored HP.'
