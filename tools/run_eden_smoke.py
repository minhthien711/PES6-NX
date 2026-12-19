"""Launch pes6-fex.nro in portable Eden Qt, capture its window screenshot, and print the log tail."""

import argparse
from pathlib import Path
import subprocess
import sys
import time


CAPTURE_PS = r'''
param([int]$PidArg, [string]$OutPath)
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class WinCap {
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT r);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hWnd, IntPtr hdcBlt, uint nFlags);
}
"@
$p = Get-Process -Id $PidArg -ErrorAction SilentlyContinue
if ($null -eq $p) { exit 0 }
$p.Refresh()
Write-Output ("WINDOW_TITLE=" + $p.MainWindowTitle)
$hwnd = $p.MainWindowHandle
if ($hwnd -ne [IntPtr]::Zero) {
    $r = New-Object WinCap+RECT
    [WinCap]::GetWindowRect($hwnd, [ref]$r) | Out-Null
    $w = [Math]::Max(1, $r.Right - $r.Left)
    $h = [Math]::Max(1, $r.Bottom - $r.Top)
    $bmp = New-Object System.Drawing.Bitmap($w, $h)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $hdc = $g.GetHdc()
    [WinCap]::PrintWindow($hwnd, $hdc, 2) | Out-Null
    $g.ReleaseHdc($hdc)
    $bmp.Save($OutPath, [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose()
}
$p.CloseMainWindow() | Out-Null
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--eden-dir', type=Path, required=True)
    parser.add_argument('--nro', type=Path, required=True)
    parser.add_argument('--screenshot', type=Path, required=True)
    parser.add_argument('--seconds', type=int, default=15)
    parser.add_argument('--press-a-at', type=int, default=0,
                        help='if > 0, send VK_C (Switch A button) after this many seconds')
    args = parser.parse_args()

    eden_dir = args.eden_dir.resolve()
    nro = args.nro.resolve()
    shot = args.screenshot.resolve()
    shot.parent.mkdir(parents=True, exist_ok=True)
    ps_script = shot.parent / '_capture_eden.ps1'
    ps_script.write_text(CAPTURE_PS, encoding='utf-8')

    proc = subprocess.Popen([str(eden_dir / 'eden.exe'), '--game', str(nro)], cwd=str(eden_dir))
    if args.press_a_at > 0 and args.press_a_at < args.seconds:
        time.sleep(args.press_a_at)
        if proc.poll() is None:
            import ctypes
            user32 = ctypes.windll.user32
            # Find main window of Eden PID and send VK_C (0x43 = Switch A)
            hwnd_found = []
            @ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_void_p)
            def enum_cb(hwnd, _):
                if user32.IsWindowVisible(hwnd):
                    pid = ctypes.c_ulong()
                    user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
                    if pid.value == proc.pid:
                        hwnd_found.append(hwnd)
                return True
            user32.EnumWindows(enum_cb, 0)
            if hwnd_found:
                user32.SetForegroundWindow(hwnd_found[0])
                time.sleep(0.3)
                user32.keybd_event(0x43, 0, 0, 0)
                time.sleep(0.15)
                user32.keybd_event(0x43, 0, 2, 0)
                print(f'SENT_A_AT_{args.press_a_at}S=True', flush=True)
        time.sleep(args.seconds - args.press_a_at)
    else:
        time.sleep(args.seconds)
    print(f'ALIVE_AT_{args.seconds}S={proc.poll() is None}', flush=True)
    if proc.poll() is None:
        subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass',
                        '-File', str(ps_script), '-PidArg', str(proc.pid), '-OutPath', str(shot)])
        time.sleep(3)
        if proc.poll() is None:
            proc.terminate()
            time.sleep(2)
        if proc.poll() is None:
            proc.kill()
    log = eden_dir / 'user/log/eden_log.txt'
    print(f'LOG_SIZE={log.stat().st_size if log.exists() else -1}', flush=True)
    if log.exists() and log.stat().st_size > 0:
        lines = log.read_text(encoding='utf-8', errors='replace').splitlines()
        print('=== EDEN LOG TAIL ===')
        print('\n'.join(lines[-50:]))
    return 0


if __name__ == '__main__':
    sys.exit(main())
