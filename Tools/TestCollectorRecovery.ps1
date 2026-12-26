#requires -Version 7.4
# Run the normal constructors with existing assets, followed by faulted copies
# of one row. No edits to packages, catalog entries, user config or live games.
[CmdletBinding()]
param(
    [string]$EngineRoot="$HOME\Epic Games\UE_5.9",
    [ValidatePattern('^\d{8}-\d{6}-\d+\z')][string]$ReviewRun,
    [switch]$LegacyPulse
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
if($LegacyPulse -and !$ReviewRun){throw 'Use -LegacyPulse only with -ReviewRun for pre-migration evidence.'}
$root=Split-Path -Parent $PSScriptRoot
$base="$root\Saved\CollectorRecovery"
if($ReviewRun){
    $out=(Resolve-Path -LiteralPath "$base\$ReviewRun").Path
    $log="$out\Game.log"
}else{
    $out=(New-Item -ItemType Directory -Path "$base\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    $log="$out\Game.log"
    $module="$root\Binaries\Win64\UnrealEditor-ModArena.dll"
    $hash=(Get-FileHash -LiteralPath $module).Hash
    $start=[Diagnostics.ProcessStartInfo]::new("$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")
    $start.UseShellExecute=$false
    $start.WindowStyle='Hidden'
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    $start.WorkingDirectory=$root
    $start.Environment['UE_SKIP_UBT_SDK_SETUP']='1'
    foreach($arg in @("$root\ModArena.uproject",'/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Mode=DM?Practice=1?Front=Match',
        '-game','-nullrhi','-NoShaderCompile','-NoLiveCoding','-NoSplash','-nosound','-unattended','-nop4','-NoSteam',
        '-NoMessaging','-MULTIHOME=127.0.0.1','-NoTrace','-NoTraceServer','-DisablePlugins=ModelContextProtocol',
        '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
        '-CollectorProof','-ExecCmds=Automation RunTests ModArena.Gear.CollectorRecovery','-TestExit=Automation Test Queue Empty',
        "-UserDir=$out","-AbsLog=$log")){
        $start.ArgumentList.Add($arg)
    }
    Write-Output $log
    $process=[Diagnostics.Process]::Start($start)
    try{
        $process.BeginOutputReadLine()
        if(!$process.WaitForExit(180000)){throw "Timeout in $log"}
        if($process.ExitCode -or (Get-FileHash -LiteralPath $module).Hash -ne $hash){throw "Editor failed or changed in $log"}
    }finally{
        if(!$process.HasExited){$process.Kill($true);[void]$process.WaitForExit(10000)}
        $process.Dispose()
    }
}

$text=Get-Content -LiteralPath $log -Raw
if($text -match 'LogTemp: Error:|LogAutomationController: Error:|Fatal error:|Ensure condition failed|Result=\{Fail|MAPFALLBACK|AEGIS mesh unavailable' -or
   $text -notmatch 'Result=\{Success\}.*ModArena\.Gear\.CollectorRecovery' -or
   !$text.Contains('COLLECTOR_CHECK passed views=49 hands=49 pickups=20 drops=10 faults=2 recovery=2')){
    throw "Missing or failed collector recovery test in $log"
}
# Keep these explicit so changing a catalog row requires independent review.
$expected=foreach($group in @(
    'arena pulse=Pulse158 fan=Tide burst=Nova orbit=Flux158 bounce=Comet158 splash=Vortex158 channel=Arc158 focus=Prism158 field=Eclipse158 bfg10k=BFG10K',
    'circuit duet=Duet158 loop=Loop vault=Vault158 chorus=Chorus158 needle=Needle nexus=Nexus bloom=Bloom wisp=Wisp158 crown=Crown impacthammer=ImpactHammer158 minigun=Minigun158 translocator=Translocator158',
    'beam lance=LanceSleeve','freeze rime=Rime158','instafreeze glacier=Glacier158','surge surge=Surge158',
    'relay swift=Swift158 bastion=Bastion158 mender=Mender158 anchor=Anchor158 kite=Kite158 weaver=Weaver158 flamethrower=Flamethrower158 tranquilizer=Tranquilizer158 railpistol=RailPistol158',
    'salt spark=Spark wave=Wave saltprism=SaltPrism skip=Skip158 reach=Reach158 fold=Fold158 chime=Chime158 knot=Knot158 veil=Veil158 m4a1s=M4A1S158 deagle=Deagle158',
    'relay_sidearm incendiary=Incendiary158 wrench=Wrench158 injector=Injector158'
)){
    $pack,$items=$group.Split(' ')
    foreach($pair in $items){
        $action,$mesh=$pair.Split('=')
        if($LegacyPulse -and $action -ceq 'pulse'){$mesh='Pulse'}
        $folder=if($mesh.StartsWith('Crew_')){'Relay/Crew'}else{'Armory'}
        "pack=$pack action=$action mesh=/Game/Pickups/$folder/SM_$mesh"
    }
}
$rows=[regex]::Matches($text,'LogTemp: Display: COLLECTOR_CHECK row ([^\r\n]+)')
if($rows.Count -ne 49 -or (($rows|ForEach-Object {$_.Groups[1].Value.TrimEnd()}) -join '|') -cne ($expected -join '|')){
    throw "Wrong model or incomplete healthy roster in $log"
}
# Expected automation warnings may be demoted to Verbose. Only the deliberately
# unavailable package and the valid mesh lacking Ion are acceptable.
$warnings=[regex]::Matches($text,'LogTemp: (?:Warning|Verbose): COLLECTOR procedural fallback for ([^\r\n]+)')
if($warnings.Count -ne 8 -or $warnings[0].Index -lt $rows[-1].Index){throw "Unexpected fallback during healthy setup, or missing diagnostics in $log"}
$messages=@($warnings|ForEach-Object {$_.Groups[1].Value.TrimEnd()})
foreach($context in 'camera','hand','pickup','drop'){
    foreach($fault in '/Game/Pickups/ProofMissing/SM_Absent package','/Engine/BasicShapes/Sphere ion'){
        $path,$reason=$fault.Split(' ')
        if("$path context=$context action=wave reason=$reason" -cnotin $messages){throw "Missing $context $reason diagnostic in $log"}
    }
}
if(!$ReviewRun){
    [ordered]@{sha256=$hash;verifiedRows=$expected;warnings=$messages;views=49;hands=49;pickups=20;drops=10;recoveries=2}|
        ConvertTo-Json -Depth 4|Set-Content -LiteralPath "$out\report.json"
}
"PASS 49 camera and hand models, 20 pickups, 10 Salt drops. Both faults recovered, with one warning per affected context. $log"
