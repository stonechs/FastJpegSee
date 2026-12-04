$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path 'work\jpeg_viewer_x86.exe').Path
$image = (Resolve-Path 'work\1080p_test.jpg').Path
$extraFiles = 1..9 | ForEach-Object {
    Join-Path (Split-Path $exe) ('zz_10frame_{0:D2}.jpg' -f $_)
}
foreach ($file in $extraFiles) {
    if (Test-Path -LiteralPath $file) { throw "Refusing to overwrite existing file: $file" }
    Copy-Item -LiteralPath $image -Destination $file
}

Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class FrameBenchWin32 {
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc cb, IntPtr extra);
    public delegate bool EnumWindowsProc(IntPtr hwnd, IntPtr extra);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint pid);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr hwnd, System.Text.StringBuilder text, int max);
    [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr hwnd, uint msg, IntPtr wp, IntPtr lp);
}
'@

function Find-ViewerWindow([int]$processId) {
    $script:benchWindow = [IntPtr]::Zero
    $callback = [FrameBenchWin32+EnumWindowsProc] {
        param($handle, $extraData)
        [uint32]$owner = 0
        [void][FrameBenchWin32]::GetWindowThreadProcessId($handle, [ref]$owner)
        if ($owner -eq $processId) { $script:benchWindow = $handle; return $false }
        return $true
    }
    [void][FrameBenchWin32]::EnumWindows($callback, [IntPtr]::Zero)
    return $script:benchWindow
}

function Get-ViewerTitle([IntPtr]$window) {
    $text = New-Object System.Text.StringBuilder 1024
    [void][FrameBenchWin32]::GetWindowText($window, $text, $text.Capacity)
    return $text.ToString()
}

$process = $null
try {
    $process = Start-Process -FilePath $exe -ArgumentList '--headless-smoke' -WorkingDirectory (Split-Path $exe) -WindowStyle Hidden -PassThru
    $window = [IntPtr]::Zero
    $deadline = [Diagnostics.Stopwatch]::StartNew()
    while ($deadline.ElapsedMilliseconds -lt 10000) {
        if ($process.HasExited) { throw "Viewer exited early with code $($process.ExitCode)" }
        $window = Find-ViewerWindow $process.Id
        if ($window -ne [IntPtr]::Zero -and (Get-ViewerTitle $window) -match '1/10') { break }
        Start-Sleep -Milliseconds 10
    }
    if ($window -eq [IntPtr]::Zero) { throw 'Viewer window was not created.' }

    $deadline.Restart()
    while ($deadline.ElapsedMilliseconds -lt 10000) {
        $state = [FrameBenchWin32]::SendMessage($window, 0x8006, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
        if (($state -band 16) -ne 0) {
            $rgb = [FrameBenchWin32]::SendMessage($window, 0x8004, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
            if ($rgb -eq 0) { throw 'Initial 1080p frame rendered black.' }
            break
        }
        Start-Sleep -Milliseconds 2
    }
    if (($state -band 16) -eq 0) { throw 'Timed out waiting for initial frame.' }

    $watch = [Diagnostics.Stopwatch]::StartNew()
    [void][FrameBenchWin32]::SendMessage($window, 0x0100, [IntPtr]32, [IntPtr]0)
    $repeatStartedMs = $null
    while ($watch.ElapsedMilliseconds -lt 10000) {
        $state = [FrameBenchWin32]::SendMessage($window, 0x8006, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
        if (($state -band 1) -ne 0) { $repeatStartedMs = $watch.Elapsed.TotalMilliseconds; break }
        Start-Sleep -Milliseconds 2
    }
    if ($null -eq $repeatStartedMs) { throw 'Continuous playback did not activate after the 500 ms hold.' }
    $activeWatch = [Diagnostics.Stopwatch]::StartNew()
    $frameElapsedMs = New-Object 'System.Collections.Generic.List[double]'
    for ($frame = 1; $frame -le 10; $frame++) {
        $expectedIndex = (($frame) % 10) + 1
        $frameDeadline = [Diagnostics.Stopwatch]::StartNew()
        $ready = $false
        $lastState = 0
        while ($frameDeadline.ElapsedMilliseconds -lt 10000) {
            $state = [FrameBenchWin32]::SendMessage($window, 0x8006, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
            $lastState = $state
            $currentTitle = Get-ViewerTitle $window
            if (($state -band 16) -ne 0 -and $currentTitle.Contains("$expectedIndex/10")) {
                $rgb = [FrameBenchWin32]::SendMessage($window, 0x8004, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
                if ($rgb -eq 0) { throw "Frame $expectedIndex rendered black." }
                $frameElapsedMs.Add($activeWatch.Elapsed.TotalMilliseconds)
                $ready = $true
                break
            }
            Start-Sleep -Milliseconds 2
        }
        if (-not $ready) { throw "Timed out waiting for frame $expectedIndex; state=$lastState; title='$(Get-ViewerTitle $window)'" }
    }
    $elapsedMs = $watch.Elapsed.TotalMilliseconds
    $activeElapsedMs = $activeWatch.Elapsed.TotalMilliseconds
    [void][FrameBenchWin32]::SendMessage($window, 0x0101, [IntPtr]32, [IntPtr]0)
    [void][FrameBenchWin32]::SendMessage($window, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    if (-not $process.HasExited) { Wait-Process -Id $process.Id -Timeout 10 }

    Write-Output ('PASS: 10 consecutive 1920x1080 JPEG frames rendered; {0:N1} ms from Space-down to the tenth continuous-playback frame, including the 500 ms hold threshold; {1:N1} ms for those ten frames after activation.' -f $elapsedMs, $activeElapsedMs)
    Write-Output ('Per-frame completion times from playback activation (ms): ' + (($frameElapsedMs | ForEach-Object { '{0:N1}' -f $_ }) -join ', '))
}
finally {
    if ($process -and -not $process.HasExited) { Stop-Process -Id $process.Id -Force }
    Remove-Item -LiteralPath $extraFiles -Force
}
