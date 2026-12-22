#requires -Version 7.4
. "$PSScriptRoot\ShippingBridge.ps1"
# Only dot-source this file from the Shipping journey tests. No keyboard or
# mouse emulation on the interactive desktop, no foreground or focus calls.
if(!('ArenaWindowSession' -as [type])){
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.ComponentModel;
using System.Diagnostics;
using System.Text;

public sealed class ArenaWindowSession : IDisposable {
    [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)]
    struct StartupInfo {
        public int size;
        public string reserved, desktop, title;
        public int x,y,w,h,cols,rows,fill,flags;
        public short show,cb;
        public IntPtr unused,stdin,stdout,stderr;
    }
    [StructLayout(LayoutKind.Sequential)]
    struct Info { public IntPtr process, thread; public int pid, tid; }
    [StructLayout(LayoutKind.Sequential)]
    struct Rect { public int l, t, r, b; }
    delegate bool WindowCallback(IntPtr hwnd, IntPtr ignored);

    [DllImport("user32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern IntPtr CreateDesktop(string name,IntPtr device,IntPtr mode,uint flags,uint access,IntPtr attributes);
    [DllImport("user32.dll")] static extern bool CloseDesktop(IntPtr desktop);
    [DllImport("user32.dll")] static extern bool EnumDesktopWindows(IntPtr desktop,WindowCallback callback,IntPtr arg);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h,out int pid);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr h,StringBuilder value,int limit);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h,out Rect area);
    [DllImport("user32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool PostMessage(IntPtr h,uint message,IntPtr key,IntPtr data);
    [DllImport("user32.dll")] static extern uint MapVirtualKey(uint code,uint type);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool CreateProcess(string file,StringBuilder args,IntPtr procattr,IntPtr threadattr,bool inherit,uint flags,
        IntPtr env,string dir,ref StartupInfo startup,out Info info);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);

    private IntPtr desktop;
    public Process Game {get; private set;}
    public IntPtr Window {get; private set;}
    public ArenaWindowSession(string exe,string userDir,string[] launcher){
        if(!exe.EndsWith(@"\ModArena\Binaries\Win64\ModArena-Win64-Shipping.exe",StringComparison.OrdinalIgnoreCase))
            throw new ArgumentException("Expected the Shipping game");
        if(exe.Contains("\"") || userDir.Contains("\"")) throw new ArgumentException("Invalid path");
        string name="ArenaQA-"+Guid.NewGuid().ToString("N");
        // A private desktop receives its own UE window. It is never activated,
        // switched into view or shared with a second game process.
        desktop=CreateDesktop(name,IntPtr.Zero,IntPtr.Zero,0,0x01ff,IntPtr.Zero);
        if(desktop==IntPtr.Zero) throw new Win32Exception();
        try {
            var options=new StartupInfo{size=Marshal.SizeOf<StartupInfo>(),desktop=name};
            var args=new StringBuilder("\""+exe+"\" "+String.Join(" ",launcher)+" \"-UserDir="+userDir+"\" -ArenaStats -nosound");
            if(!CreateProcess(exe,args,IntPtr.Zero,IntPtr.Zero,false,0x08000000,IntPtr.Zero,System.IO.Path.GetDirectoryName(exe),ref options,out var p))
                throw new Win32Exception();
            try { Game=Process.GetProcessById(p.pid); var handle=Game.Handle; }
            finally{CloseHandle(p.thread); CloseHandle(p.process);}
        } catch{Dispose();throw;}
    }
    bool IsGame(IntPtr h){
        if(h==IntPtr.Zero || Game.HasExited || GetWindowThreadProcessId(h,out int pid)==0 || pid!=Game.Id || !IsWindowVisible(h))return false;
        var name=new StringBuilder(64);
        return GetClassName(h,name,64)>0 && name.ToString()=="UnrealWindow" && GetClientRect(h,out var rc) && rc.r>=640 && rc.b>=360;
    }
    public bool Find(){
        if(Window!=IntPtr.Zero) return IsGame(Window);
        IntPtr found=IntPtr.Zero;
        int count=0;
        EnumDesktopWindows(desktop,(h,arg)=>{ if(IsGame(h)){found=h;++count;} return true; },IntPtr.Zero);
        if(count!=1) return false;
        Window=found;
        return true;
    }
    public void Key(uint key,bool down){
        if(key!=13 && key!=27 && key!=32 && key!=37 && key!=38 && key!=39 && key!=40 && (key<48 || key>57) &&
           key!=65 && key!=68 && key!=69 && key!=72 && key!=74 && key!=77 && key!=83 && key!=87 && key!=119) throw new ArgumentException("Unexpected key");
        if(!IsGame(Window)) throw new InvalidOperationException("Game window is missing or changed");
        int flags=1|((int)MapVirtualKey(key,0)<<16);
        if(key==37 || key==38 || key==39 || key==40) flags|=1<<24;
        if(!down) flags|=unchecked((int)0xC0000000);
        if(!PostMessage(Window,down?0x100u:0x101u,(IntPtr)key,(IntPtr)flags)) throw new Win32Exception();
    }
    public void Primary(bool down){
        if(!IsGame(Window) || !GetClientRect(Window,out var rect)) throw new InvalidOperationException("Game viewport changed");
        // Client-area coordinates for WM_LBUTTONDOWN/UP only. Never move the OS cursor.
        IntPtr center=(IntPtr)((rect.r/2)|((rect.b/2)<<16));
        if(!PostMessage(Window,down?0x201u:0x202u,down?(IntPtr)1:IntPtr.Zero,center)) throw new Win32Exception();
    }
    public void Dispose(){
        try {
            if(Game!=null){
                if(!Game.HasExited){Game.Kill();Game.WaitForExit(5000);}
                Game.Dispose();
                Game=null;
            }
        } finally {
            if(desktop!=IntPtr.Zero){CloseDesktop(desktop);desktop=IntPtr.Zero;}
        }
    }
}
'@
}

function Test-ShippingInstall([string]$PackageRoot,[ValidateSet('First','Second')][string]$Seat){
    $root=(Get-Item -LiteralPath "$PackageRoot\Test installs\$Seat").FullName
    $manifest=Get-Content -LiteralPath "$PackageRoot\archive-sha256.txt"
    $files=@(Get-ChildItem -LiteralPath "$root\Archive" -File -Recurse -Force|ForEach-Object {
        "$((Get-FileHash -LiteralPath $_.FullName).Hash) $([IO.Path]::GetRelativePath($root,$_.FullName))"
    })
    if(Compare-Object $manifest $files -CaseSensitive){throw "Unexpected or changed $Seat install"}
    (Get-Item -LiteralPath "$root\Archive\Windows\ModArena\Binaries\Win64\ModArena-Win64-Shipping.exe").FullName
}

function New-ShippingProof([string]$PackageRoot,[string]$Kind,[switch]$InstallPair){
    $rel='Archive\Windows\ModArena\Binaries\Win64\ModArena-Win64-Shipping.exe'
    $exe=(Get-Item -LiteralPath "$PackageRoot\$rel").FullName
    $sha=(Get-FileHash -LiteralPath $exe).Hash
    if("$sha $rel" -notin (Get-Content -LiteralPath "$PackageRoot\archive-sha256.txt")){throw 'Shipping hash mismatch'}
    $launcher=Get-Content -LiteralPath "$PackageRoot\Archive\Windows\Play ModArena.cmd" -Raw
    if($launcher.Trim() -notmatch '(?m)^start "" "%~dp0ModArena\.exe" ([^\r\n]+)$'){throw 'Expected Shipping launcher'}
    $opts=$Matches[1].Split(' ',[StringSplitOptions]::RemoveEmptyEntries)
    if('-MULTIHOME=127.0.0.1' -notin $opts -or '-LocalSession' -notin $opts -or
       ($opts|Where-Object {$_ -notmatch '^-(?:windowed|Res[XY]=\d+|NoSplash|LocalSession|MULTIHOME=127\.0\.0\.1|port=17866)$'})){
        throw 'Local launcher changed. Review before running.'
    }
    $log='Microsoft-Windows-Windows Firewall With Advanced Security/Firewall'
    if(!(Get-WinEvent -ListLog $log).IsEnabled){throw 'Firewall event log unavailable'}
    $base=Split-Path $PSScriptRoot -Parent
    $dest=(New-Item -ItemType Directory -Path "$base\Saved\Shipping$Kind\$(Get-Date -Format yyyyMMdd-HHmmss)-$PID").FullName
    Write-Host "Evidence $dest"
    $copies=@{}
    if($InstallPair){
        foreach($seat in 'First','Second'){$copies[$seat]=Test-ShippingInstall $PackageRoot $seat}
        if($copies.First -eq $copies.Second){throw 'Duplicate game directory'}
    }
    [pscustomobject]@{PackageRoot=$PackageRoot;Exe=$exe;Copies=$copies;Options=$opts;Log=$log;Dir=$dest;Start=(Get-Date);Clients=@()
        Report=[ordered]@{sha256=$sha;kind=$Kind;observations=@();keys=@();result='incomplete'}}
}

function Start-ShippingClient($Proof,[string]$Name,[hashtable]$ReviewedFiles){
    $dir=(New-Item -ItemType Directory -Path "$($Proof.Dir)\$Name").FullName
    if($ReviewedFiles){
        $dest=(New-Item -ItemType Directory -Path "$dir\Saved\CommunityMods").FullName
        foreach($file in $ReviewedFiles.Keys){
            if($file -cnotmatch '^(?:Proof(?:Base|Wing|Link|Tail)\.profile\.json(?:\.pin|\.a)?|(?:CrestDuel|GlyphDuel|TempoDuel|CadenceDuel)\.profile\.json(?:\.pin)?)\z'){
                throw 'Unexpected reviewed fixture file'
            }
            [IO.File]::WriteAllBytes("$dest\$file",$ReviewedFiles[$file])
        }
    }
    $binary=if($Proof.Copies.ContainsKey($Name)){$Proof.Copies[$Name]}else{$Proof.Exe}
    $ui=[ArenaWindowSession]::new($binary,$dir,$Proof.Options)
    $report=[ordered]@{client=$Name;pid=$ui.Game.Id;samples=0;sockets=@();normalExit=$false}
    $c=[pscustomobject]@{Dir=$dir;Name=$Name;UI=$ui;Report=$report}
    $Proof.Clients+=$c
    $Proof.Report.observations+=$report
    $until=(Get-Date).AddSeconds(70)
    while(!$ui.Find()){
        if($ui.Game.HasExited -or (Get-Date) -gt $until){throw "Missing UE game window for $Name"}
        Wait-ShippingStep $Proof 300
    }
    $report.executable=$ui.Game.MainModule.FileName
    if($report.executable -ne $binary){throw "Unexpected running client path for $Name"}
    $report.hwnd=$ui.Window.ToInt64()
    Write-Host "$Name found UnrealWindow $($report.hwnd)"
    Wait-ShippingStep $Proof 9000
    if(!$ui.Find()){throw "$Name window lost"}
    $c
}

function Wait-ShippingStep($Proof,[int]$Milliseconds){
    $end=(Get-Date).AddMilliseconds($Milliseconds)
    do{
        $tcp=@(Get-NetTCPConnection -State Listen)
        $udp=@(Get-NetUDPEndpoint)
        foreach($c in $Proof.Clients){
            if($c.UI.Game.HasExited){continue}
            $id=$c.UI.Game.Id
            $r=$c.Report
            foreach($socket in $tcp){if($socket.OwningProcess -eq $id){
                $item="TCP $($socket.LocalAddress) $($socket.LocalPort)"
                if($item -notin $r.sockets){$r.sockets+=$item}
            }}
            foreach($socket in $udp){if($socket.OwningProcess -eq $id){
                if($Proof.Report.kind -eq 'Conversion' -and $socket.LocalAddress -eq '0.0.0.0' -and $socket.LocalPort -eq 17869){
                    $r.discoveryListener='UDP 0.0.0.0 17869'
                    continue
                }
                $item="UDP $($socket.LocalAddress) $($socket.LocalPort)"
                if($item -notin $r.sockets){$r.sockets+=$item}
            }}
            $r.samples++
        }
        $left=($end-(Get-Date)).TotalMilliseconds
        if($left -gt 0){Start-Sleep -Milliseconds ([int][Math]::Min(280,$left))}
    }while((Get-Date) -lt $end)
}

function Send-ShippingBinding($Proof,$Client,[ValidateSet(1,2)][int]$Slot){
    # Use the same isolated HWND as menu navigation, with a top-row number.
    $Client.UI.Key(48+$Slot,$true)
    try{Start-Sleep -Milliseconds 105}finally{$Client.UI.Key(48+$Slot,$false)}
    $Proof.Report.keys+="$($Client.Name) $Slot"
    Wait-ShippingStep $Proof 375
}

function Send-ShippingKeys($Proof,$Client,[string[]]$Keys){
    $codes=@{Enter=13;Escape=27;Up=38;Down=40;Left=37;Right=39;H=72;J=74;M=77;F8=119}
    foreach($key in $Keys){
        if(!$codes.ContainsKey($key)){throw "Unsupported key $key"}
        $Client.UI.Key($codes[$key],$true)
        Start-Sleep -Milliseconds 105
        $Client.UI.Key($codes[$key],$false)
        $Proof.Report.keys+="$($Client.Name) $key"
        Write-Host "$($Client.Name) $key"
        Wait-ShippingStep $Proof 375
    }
}

function Exit-ShippingSetup($Proof,$Client){
    # Starting on the first row, Up wraps to Quit game.
    Wait-ShippingStep $Proof 2200
    if($Client.UI.Game.HasExited){throw 'Game exited before the setup menu quit action'}
    Send-ShippingKeys $Proof $Client Up
    # Quit executes on key-down. The HWND can disappear before key-up,
    # so never post a release to a closing or recycled handle. The target
    # queue is private and the process must complete with exit code zero.
    $Client.UI.Key(13,$true)
    $Proof.Report.keys+="$($Client.Name) Enter (quit)"
    if(!$Client.UI.Game.WaitForExit(16000) -or $Client.UI.Game.ExitCode){throw 'Menu quit failed'}
    $Client.Report.normalExit=$true
    Write-Host "$($Client.Name) exited cleanly"
}

function Close-ShippingProof($Proof){
    foreach($client in $Proof.Clients){$client.UI.Dispose()}
    Start-Sleep -Milliseconds 1200
    $binaries=@($Proof.Exe)+@($Proof.Copies.Values)
    . "$PSScriptRoot\ShippingFirewall.ps1"
    $ids=@(Get-ShippingFirewallEventId -Channel $Proof.Log -Start $Proof.Start -Binaries $binaries)
    $Proof.Report.firewallEventIds=$ids
    $valid=!$ids.Count
    foreach($r in $Proof.Report.observations){
        if($r.samples -lt 5 -or !$r.normalExit){$valid=$false}
        if($Proof.Report.kind -eq 'Journey' -and $r.sockets.Count){$valid=$false}
        if($r.sockets|Where-Object {$_ -notmatch '^UDP 127\.0\.0\.1 \d+$'}){$valid=$false}
        if($Proof.Report.kind -eq 'Conversion' -and ($r.sockets.Count -ne 1 -or $r.sockets[0] -ne "UDP 127.0.0.1 $($r.playPort)")){$valid=$false}
        if($Proof.Report.kind -eq 'Room' -and !$r.sockets.Count){$valid=$false}
    }
    if(!$valid -and $Proof.Report.result -eq 'passed'){$Proof.Report.result='review required'}
    $Proof.Report |ConvertTo-Json -Depth 7|Set-Content -LiteralPath "$($Proof.Dir)\report.json"
    if(!$valid -and $Proof.Report.result -eq 'review required'){throw 'Review socket samples, firewall entries or exit status'}
}
