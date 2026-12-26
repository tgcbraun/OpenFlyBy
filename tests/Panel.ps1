# Offline test of the actual executable. Close OpenFlyBy and MSFS first.
param([Parameter(Mandatory=$true)][string]$Exe, [string]$Capture)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path -LiteralPath $Exe).Path
Add-Type -AssemblyName System.Drawing
Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public class OFBWindow {
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr window,IntPtr after,int x,int y,int width,int height,int flags);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window,int msg,int w,IntPtr l);
    public delegate bool Callback(IntPtr window, IntPtr data);
    [DllImport("user32.dll")] public static extern bool EnumWindows(Callback callback, IntPtr data);
    [DllImport("user32.dll")] public static extern int GetWindowThreadProcessId(IntPtr window, out int id);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr window, int id);
    [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr window);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr SendMessage(IntPtr window, int msg, int w, IntPtr l);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr SendMessage(IntPtr window, int msg, int w, StringBuilder l);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr window,IntPtr dc,int flags);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr window,out RECT rect);
    [DllImport("user32.dll")] public static extern IntPtr SetThreadDpiAwarenessContext(IntPtr dpi);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int left,top,right,bottom; }
    [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr window);
    public static IntPtr Find(int pid) {
        IntPtr result = IntPtr.Zero;
        EnumWindows(delegate(IntPtr window, IntPtr data) {
            int id;
            GetWindowThreadProcessId(window, out id);
            if(id==pid && GetDlgItem(window,303)!=IntPtr.Zero) { result=window; return false; }
            return true;
        },IntPtr.Zero);
        return result;
    }
    public static string Text(IntPtr window,int id) {
        StringBuilder text=new StringBuilder(500);
        SendMessage(GetDlgItem(window,id),13,500,text);
        return text.ToString();
    }
}
'@
function Assert-Panel($Condition, $Reason) { if (!$Condition) { throw "$Reason. $([OFBWindow]::Text($window,206))" } }
function Invoke-Click([int]$Id) { [void][OFBWindow]::SendMessage($window,273,$Id,[OFBWindow]::GetDlgItem($window,$Id)) }
function Set-DraftKey([int]$Id,[int]$Key) {
    $Id = if ($Id -eq 319) {324} else {$Id+10}
    $child = [OFBWindow]::GetDlgItem($window,$Id)
    [void][OFBWindow]::SendMessage($child,334,$Key,[IntPtr]::Zero)
    [void][OFBWindow]::SendMessage($window,273,(65536+$Id),$child)
}
# Post only to this test's own panel. No system-wide keyboard simulation.
function Set-RecordedKey([int]$Id,[int[]]$Keys) {
    Invoke-Click $Id
    $button = [OFBWindow]::GetDlgItem($window,$Id)
    $message=256
    foreach ($key in $Keys) {
        if ($key -eq 18) { $message=260 }
        [void][OFBWindow]::PostMessage($button,$message,$key,[IntPtr]::Zero)
    }
    for ($i=$Keys.Length-1;$i -ge 0;$i--) {
        [void][OFBWindow]::PostMessage($button,($message+1),$Keys[$i],[IntPtr]::Zero)
    }
    for ($n=0;$n -lt 50;$n++) {
        Start-Sleep -Milliseconds 20
        if ([OFBWindow]::Text($window,$Id) -ne 'Press shortcut...') {break}
    }
}
function Test-Enabled([int]$Id) { [OFBWindow]::IsWindowEnabled([OFBWindow]::GetDlgItem($window,$Id)) }
$root=Join-Path ([IO.Path]::GetTempPath()) ('OpenFlyBy panel ' + [guid]::NewGuid())
$ini=Join-Path $root 'OpenFlyBy\OpenFlyBy.ini'
$old=$env:LOCALAPPDATA
$oldDpi=[OFBWindow]::SetThreadDpiAwarenessContext([IntPtr](-4))
try {
    $env:LOCALAPPDATA=$root
    foreach ($phase in 1,2,3,4,5,6,7,8,9) {
        if ($phase -eq 6) { [IO.File]::WriteAllText($ini,"[hotkeys]") }
        if ($phase -eq 8) { [IO.File]::WriteAllText($ini,"[hotkeys]`nflyby=ctrl+1`norbit=shift+alt+2`nexit=ctrl+3`ncinematic=ctrl+4") }
        if ($phase -eq 4) {
            $legacy = "; user settings`r`n[hotkeys]`r`nexit=F24`r`n[flyby]`r`nairborne_distance_m=600`r`n[orbit]`r`nradius_m=120"
            [IO.File]::WriteAllText($ini,$legacy)
        }
        if ($phase -eq 5) { [IO.File]::Copy("$ini.bak",$ini,$true) }
        if ($phase -eq 9) {
            $app=Start-Process -FilePath $Exe -ArgumentList '--autostart' -PassThru
        } else {
            $app=Start-Process -FilePath $Exe -WindowStyle Hidden -PassThru
        }
        $window=[IntPtr]::Zero
        try {
            for ($n=0; $n -lt 100 -and !$app.HasExited; $n++) {
                Start-Sleep -Milliseconds 80
                $window=[OFBWindow]::Find($app.Id)
                if ($window -ne [IntPtr]::Zero) { break }
            }
            if ($window -eq [IntPtr]::Zero) { throw 'No panel found. Close other instances before testing.' }
            Start-Sleep -Milliseconds 350
            Assert-Panel (Test-Enabled 303) 'Release disabled'
            Assert-Panel (Test-Enabled 317) 'Startup control missing or disabled'
            if ($phase -eq 9) {
                Assert-Panel ([OFBWindow]::IsIconic($window)) 'Automatic launch did not minimize'
                $second=Start-Process -FilePath $Exe -ArgumentList '--autostart' -PassThru
                if (!$second.WaitForExit(3000)) { $second.Kill(); throw 'Duplicate launch did not exit' }
                Assert-Panel ($second.ExitCode -eq 0 -and !$app.HasExited) 'Automatic launch conflict'
                Write-Output 'PASS minimized startup and silent duplicate exit'
            }
            if ($Capture -and ($phase -eq 1 -or $phase -eq 8)) {
                [void][OFBWindow]::SetWindowPos($window,[IntPtr]::Zero,-10000,-10000,0,0,85)
                Start-Sleep -Milliseconds 250
                $rect=New-Object OFBWindow+RECT
                [void][OFBWindow]::GetClientRect($window,[ref]$rect)
                $image=[Drawing.Bitmap]::new($rect.right,$rect.bottom)
                $g=[Drawing.Graphics]::FromImage($image)
                $dc=$g.GetHdc()
                [void][OFBWindow]::PrintWindow($window,$dc,1)
                $g.ReleaseHdc($dc)
                $target = if ($phase -eq 1) { $Capture } else { [IO.Path]::ChangeExtension($Capture,'example.png') }
                $image.Save($target,[Drawing.Imaging.ImageFormat]::Png)
                $g.Dispose()
                $image.Dispose()
            }
            if ($phase -eq 1) {
                Assert-Panel ([OFBWindow]::Text($window,301) -match 'F3$') 'Fresh keys'
                Assert-Panel ([OFBWindow]::Text($window,318).EndsWith('F5')) 'Cinematic default'
                Set-DraftKey 319 1
                Assert-Panel (!(Test-Enabled 316) -and [OFBWindow]::Text($window,206) -match 'Release and Cinematic') 'Cinematic conflict'
                Set-DraftKey 319 9
                Invoke-Click 309
                Set-DraftKey 311 4
                Assert-Panel (!(Test-Enabled 316) -and [OFBWindow]::Text($window,206) -match 'Flyby and Orbit') 'Duplicate accepted'
                Set-DraftKey 312 3
                Assert-Panel (Test-Enabled 316) 'Swap blocked'
                Invoke-Click 315
                Assert-Panel (!(Test-Enabled 316)) 'Cancel failed'
                Set-DraftKey 311 6
                Set-DraftKey 312 7
                Set-DraftKey 313 8
                Set-DraftKey 319 9
                Invoke-Click 316
                Assert-Panel ([OFBWindow]::Text($window,303) -match 'F8$') 'Apply failed'
                Assert-Panel ([IO.File]::ReadAllText($ini) -match 'ground_distance_m=150') 'Temporary distance persisted'
                Invoke-Click 314
                Assert-Panel ([OFBWindow]::Text($window,303) -match 'F8$') 'Restore did not stage'
                Invoke-Click 310
                Assert-Panel ([IO.File]::ReadAllText($ini) -match 'exit=F8') 'Draft persisted'
                Invoke-Click 303
                Write-Output 'PASS first launch, duplicate, swap, cancel, F6/F7/F8, defaults draft, independent distance save'
            } elseif ($phase -eq 2) {
                Assert-Panel ([OFBWindow]::Text($window,301) -match 'F6$' -and [OFBWindow]::Text($window,302) -match 'F7$' -and [OFBWindow]::Text($window,303) -match 'F8$') 'Restart keys'
                Assert-Panel ([OFBWindow]::Text($window,318).EndsWith('F9')) 'Cinematic restart'
                Assert-Panel ([OFBWindow]::Text($window,205) -eq '200 m') 'Restart range'
                Invoke-Click 314
                (Get-Item -LiteralPath $ini).IsReadOnly=$true
                Invoke-Click 316
                Assert-Panel ([OFBWindow]::Text($window,303) -match 'F8$' -and [IO.File]::ReadAllText($ini) -match 'exit=F8') 'Read-only data lost'
                (Get-Item -LiteralPath $ini).IsReadOnly=$false
                Invoke-Click 316
                Assert-Panel ([OFBWindow]::Text($window,303) -match 'F1$') 'Retry failed'
                [IO.File]::AppendAllText($ini,"[invalid]")
                Invoke-Click 307
                Invoke-Click 310
                Assert-Panel ([OFBWindow]::Text($window,206) -match 'outside') 'External edit overwritten'
                Write-Output 'PASS restart, read-only rejection, retry, restore and external edit'
            } elseif ($phase -eq 3) {
                Assert-Panel (!(Test-Enabled 310) -and !(Test-Enabled 316)) 'Malformed INI writable'
                Write-Output 'PASS malformed profile protected'
            } elseif ($phase -eq 4) {
                Assert-Panel ([OFBWindow]::Text($window,303) -match 'F24$' -and [OFBWindow]::Text($window,204) -eq '500 m') 'Migration'
                Invoke-Click 307
                Invoke-Click 307
                Invoke-Click 310
                Assert-Panel ([IO.File]::ReadAllText("$ini.bak") -ceq $legacy -and [IO.File]::ReadAllText($ini) -match 'airborne_range_m=600') 'Backup or explicit 600 failed'
                Write-Output 'PASS legacy migration, F24, explicit 600 and backup'
            } elseif ($phase -eq 5) {
                Assert-Panel ([OFBWindow]::Text($window,204) -eq '500 m' -and [IO.File]::ReadAllText($ini) -ceq $legacy) 'Rollback failed'
                Write-Output 'PASS restart after restoring previous INI'
            } elseif ($phase -eq 6) {
                Set-RecordedKey 311 @(27)
                Assert-Panel ([OFBWindow]::Text($window,311) -eq 'F3') 'Esc did not cancel recording'
                Set-RecordedKey 311 @(18,115)
                Assert-Panel ([OFBWindow]::Text($window,311) -eq 'Try another key...' -and !(Test-Enabled 316)) 'Alt+F4 accepted'
                Invoke-Click 315
                Set-RecordedKey 311 @(17,49)
                Assert-Panel ([OFBWindow]::Text($window,311) -eq 'Ctrl+1') 'Ctrl recording'
                Set-RecordedKey 312 @(17,49)
                Assert-Panel (!(Test-Enabled 316) -and [OFBWindow]::Text($window,206) -match 'Flyby and Orbit') 'Duplicate Ctrl+1'
                Set-RecordedKey 312 @(18,16,50)
                Set-RecordedKey 313 @(17,99)
                Set-RecordedKey 319 @(17,52)
                Assert-Panel ([OFBWindow]::Text($window,312) -eq 'Shift+Alt+2' -and [OFBWindow]::Text($window,313) -eq 'Ctrl+Num3') 'Chords lost'
                Assert-Panel (Test-Enabled 316) 'Valid shortcuts blocked'
                Invoke-Click 316
                Assert-Panel ([IO.File]::ReadAllText($ini).Contains('orbit=Shift+Alt+2')) 'INI combo not saved'
                Write-Output 'PASS recorder, Esc, exact duplicates, Ctrl+1, Shift+Alt+2 and Ctrl+Num3'
            } elseif ($phase -eq 7) {
                Assert-Panel ([OFBWindow]::Text($window,301).EndsWith('Ctrl+1') -and [OFBWindow]::Text($window,302).EndsWith('Shift+Alt+2') -and [OFBWindow]::Text($window,303).EndsWith('Ctrl+Num3')) 'Restart with combinations'
                Assert-Panel ([OFBWindow]::Text($window,318).EndsWith('Ctrl+4')) 'Cinematic combo lost'
                Set-RecordedKey 311 @(65)
                Set-RecordedKey 312 @(17,65)
                Set-RecordedKey 313 @(17,16,18,135)
                Assert-Panel (Test-Enabled 316) 'Shared base key blocked'
                Invoke-Click 316
                Assert-Panel ([OFBWindow]::Text($window,303).EndsWith('Ctrl+Shift+Alt+F24')) 'F24 with modifiers'
                Assert-Panel ([OFBWindow]::Text($window,301).EndsWith('A') -and [OFBWindow]::Text($window,302).EndsWith('Ctrl+A')) 'Plain and modified letters'
                Write-Output 'PASS combo restart, A / Ctrl+A and Ctrl+Shift+Alt+F24'
            } else {
                Assert-Panel ([OFBWindow]::Text($window,301).EndsWith('Ctrl+1') -and [OFBWindow]::Text($window,302).EndsWith('Shift+Alt+2') -and [OFBWindow]::Text($window,303).EndsWith('Ctrl+3')) 'Lowercase INI'
                Write-Output 'PASS lowercase INI combinations'

            }
        } finally {
            if ($window -ne [IntPtr]::Zero) { [void][OFBWindow]::SendMessage($window,16,0,[IntPtr]::Zero) }
            if (!$app.WaitForExit(5000)) { $app.Kill(); throw 'Panel shutdown timeout' }
        }
        if ($app.ExitCode -ne 0) { throw "Process exited with $($app.ExitCode)" }
    }
} finally {
    $env:LOCALAPPDATA=$old
    [void][OFBWindow]::SetThreadDpiAwarenessContext($oldDpi)
    Write-Output "Isolated test data at $root"
}
