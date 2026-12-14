param([string]$ExePath = 'work\jpeg_viewer_x86.exe', [string]$WorkingDirectory = '')
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path $ExePath).Path
$image = (Resolve-Path 'work\1080p_test.jpg').Path
$imageDirectory = if ($WorkingDirectory) { (Resolve-Path $WorkingDirectory).Path } else { Split-Path $exe }
$extras = @(
    (Join-Path $imageDirectory 'zz_headless_smoke_a.jpg'),
    (Join-Path $imageDirectory ('zz_headless_smoke_b_' + ('long_filename_segment_' * 4) + '.jpg')),
    (Join-Path $imageDirectory 'zz_headless_smoke_c.jpg'),
    (Join-Path $imageDirectory 'zz_headless_smoke_d.jpg')
)
foreach ($extra in $extras) {
    if (Test-Path -LiteralPath $extra) { throw "Refusing to overwrite existing file: $extra" }
    Copy-Item -LiteralPath $image -Destination $extra
}

Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class Win32Smoke {
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc cb, IntPtr extra);
    public delegate bool EnumWindowsProc(IntPtr hwnd, IntPtr extra);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint pid);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr hwnd, System.Text.StringBuilder text, int max);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hwnd, uint msg, IntPtr wp, IntPtr lp);
    [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr hwnd, uint msg, IntPtr wp, IntPtr lp);
    [DllImport("user32.dll")] public static extern bool UpdateWindow(IntPtr hwnd);
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)] public static extern bool CreateDirectory(string path, IntPtr securityAttributes);
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)] public static extern bool CopyFile(string existingFile, string newFile, bool failIfExists);
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)] public static extern uint GetFileAttributes(string path);
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)] public static extern bool DeleteFile(string path);
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)] public static extern bool RemoveDirectory(string path);
    private static void Put16(byte[] data, int offset, ushort value) {
        data[offset] = (byte)value; data[offset + 1] = (byte)(value >> 8);
    }
    private static void Put32(byte[] data, int offset, uint value) {
        Put16(data, offset, (ushort)value); Put16(data, offset + 2, (ushort)(value >> 16));
    }
    private static void ExifEntry(byte[] data, int offset, ushort tag, ushort type, uint count, uint value) {
        Put16(data, offset, tag); Put16(data, offset + 2, type);
        Put32(data, offset + 4, count); Put32(data, offset + 8, value);
    }
    public static void CreateExifJpeg(string source, string destination) {
        byte[] jpeg = System.IO.File.ReadAllBytes(source);
        byte[] tiff = new byte[156];
        tiff[0] = (byte)'I'; tiff[1] = (byte)'I'; Put16(tiff, 2, 42); Put32(tiff, 4, 8);
        Put16(tiff, 8, 3);
        ExifEntry(tiff, 10, 0x010F, 2, 8, 50);
        ExifEntry(tiff, 22, 0x0110, 2, 8, 58);
        ExifEntry(tiff, 34, 0x8769, 4, 1, 66);
        System.Text.Encoding.ASCII.GetBytes("TestCam\0").CopyTo(tiff, 50);
        System.Text.Encoding.ASCII.GetBytes("Model X\0").CopyTo(tiff, 58);
        Put16(tiff, 66, 4);
        ExifEntry(tiff, 68, 0x9003, 2, 20, 120);
        ExifEntry(tiff, 80, 0x829A, 5, 1, 140);
        ExifEntry(tiff, 92, 0x829D, 5, 1, 148);
        ExifEntry(tiff, 104, 0x8827, 3, 1, 100);
        System.Text.Encoding.ASCII.GetBytes("2026:12:03 12:34:56\0").CopyTo(tiff, 120);
        Put32(tiff, 140, 1); Put32(tiff, 144, 125);
        Put32(tiff, 148, 28); Put32(tiff, 152, 10);
        byte[] payload = new byte[6 + tiff.Length];
        System.Text.Encoding.ASCII.GetBytes("Exif\0\0").CopyTo(payload, 0);
        tiff.CopyTo(payload, 6);
        byte[] result = new byte[jpeg.Length + payload.Length + 4];
        Array.Copy(jpeg, 0, result, 0, 2);
        result[2] = 0xFF; result[3] = 0xE1;
        ushort segmentLength = (ushort)(payload.Length + 2);
        result[4] = (byte)(segmentLength >> 8); result[5] = (byte)segmentLength;
        Array.Copy(payload, 0, result, 6, payload.Length);
        Array.Copy(jpeg, 2, result, payload.Length + 6, jpeg.Length - 2);
        System.IO.File.WriteAllBytes(destination, result);
    }
}
'@

[Win32Smoke]::CreateExifJpeg($image, $extras[0])
[IO.File]::SetLastWriteTime($extras[0], [DateTime]::Now.AddHours(1))

function Get-AppWindow([int]$processId) {
    $script:foundWindow = [IntPtr]::Zero
    $callback = [Win32Smoke+EnumWindowsProc] {
        param($handle, $extraData)
        [uint32]$owner = 0
        [void][Win32Smoke]::GetWindowThreadProcessId($handle, [ref]$owner)
        if ($owner -eq $processId) { $script:foundWindow = $handle; return $false }
        return $true
    }
    [void][Win32Smoke]::EnumWindows($callback, [IntPtr]::Zero)
    return $script:foundWindow
}

function Get-AppTitle([IntPtr]$window) {
    $text = New-Object System.Text.StringBuilder 1024
    [void][Win32Smoke]::GetWindowText($window, $text, $text.Capacity)
    return $text.ToString()
}

function Wait-FrameReady([IntPtr]$window, [string]$indexPattern, [int]$timeoutMs = 5000) {
    $timer = [Diagnostics.Stopwatch]::StartNew()
    while ($timer.ElapsedMilliseconds -lt $timeoutMs) {
        $state = [Win32Smoke]::SendMessage($window, 0x8006, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
        $title = Get-AppTitle $window
        if (($state -band 16) -ne 0 -and $title -match $indexPattern) {
            $rgb = [Win32Smoke]::SendMessage($window, 0x8004, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
            if ($rgb -eq 0) { throw "Direct2D rendered black for frame $indexPattern; title='$title'" }
            return @{ Title = (Get-AppTitle $window); RGB = $rgb }
        }
        Start-Sleep -Milliseconds 20
    }
    $caller = (Get-PSCallStack)[1]
    throw "Timed out waiting for frame $indexPattern at $($caller.ScriptLineNumber); title='$(Get-AppTitle $window)'"
}

function ConvertTo-ExtendedPath([string]$path) {
    $absolute = [IO.Path]::GetFullPath($path)
    if ($absolute.StartsWith('\\')) { return '\\?\UNC\' + $absolute.Substring(2) }
    return '\\?\' + $absolute
}

$process = $null
$longPathProcess = $null
$emptyDialogProcess = $null
$emptyDir = $null
$longDir = $null
try {
    $process = Start-Process -FilePath $exe -ArgumentList '--headless-smoke' -WorkingDirectory $imageDirectory -WindowStyle Hidden -PassThru
    $window = [IntPtr]::Zero
    $title = ''
    for ($i = 0; $i -lt 100; $i++) {
        Start-Sleep -Milliseconds 100
        $process.Refresh()
        if ($process.HasExited) { throw "Viewer exited early with code $($process.ExitCode)" }
        $window = Get-AppWindow $process.Id
        if ($window -ne [IntPtr]::Zero) {
            $title = Get-AppTitle $window
            if ($title -match '1/4|failed') { break }
        }
    }
    $fullscreen = [Win32Smoke]::SendMessage($window, 0x8005, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
    if ($fullscreen -ne 1) { throw "Window is not borderless full-screen (state=$fullscreen, hwnd=$window, title='$(Get-AppTitle $window)')." }
    $initialFrame = Wait-FrameReady $window '1/4'
    if ([Win32Smoke]::SendMessage($window, 0x8010, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32() -ne 4 -or
        [Win32Smoke]::SendMessage($window, 0x8011, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32() -ne 1) {
        throw 'The photo list count or displayed photo sequence number is incorrect.'
    }
    $slideshowState = [Win32Smoke]::SendMessage($window, 0x8009, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
    if (($slideshowState -band 0xFF) -ne 3 -or ($slideshowState -band 0x100) -eq 0) {
        throw "Default slideshow is not set to 3 seconds (state=$slideshowState)."
    }
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]48, [IntPtr]0)
    # Mouse wheel down advances; wheel up returns to the previous photo.
    [void][Win32Smoke]::SendMessage($window, 0x020A, [IntPtr](-7864320), [IntPtr]0)
    [void](Wait-FrameReady $window '2/4')
    [void][Win32Smoke]::SendMessage($window, 0x020A, [IntPtr]7864320, [IntPtr]0)
    [void](Wait-FrameReady $window '1/4')
    $renderedRgb = $initialFrame.RGB
    $drawCount = [Win32Smoke]::SendMessage($window, 0x8003, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
    if ($drawCount -lt 1) { throw 'Direct2D did not draw the first frame.' }
    $metadataState = [Win32Smoke]::SendMessage($window, 0x800A, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
    if (($metadataState -band 1) -eq 0) { throw "The JPEG dimension metadata was not prepared for the overlay (state=$metadataState)." }
    $rotationSample = [Win32Smoke]::SendMessage($window, 0x8004, [IntPtr]250, [IntPtr]220).ToInt32()
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]17, [IntPtr]0)
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]82, [IntPtr]0)
    if ([Win32Smoke]::SendMessage($window, 0x800C, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32() -ne 1) {
        throw 'Ctrl+R did not rotate the photo clockwise by 90 degrees.'
    }
    $rotatedSample = [Win32Smoke]::SendMessage($window, 0x8004, [IntPtr]250, [IntPtr]220).ToInt32()
    if ($rotationSample -eq $rotatedSample) { throw 'Ctrl+R did not change the rendered image orientation.' }
    [void][Win32Smoke]::SendMessage($window, 0x0101, [IntPtr]82, [IntPtr]0)
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]82, [IntPtr](1L -shl 30))
    if ([Win32Smoke]::SendMessage($window, 0x800C, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32() -ne 1) {
        throw 'Repeated R keydown changed the rotation more than once.'
    }
    [void][Win32Smoke]::SendMessage($window, 0x0101, [IntPtr]82, [IntPtr]0)
    [void][Win32Smoke]::SendMessage($window, 0x0011, [IntPtr]17, [IntPtr]0)
    [void][Win32Smoke]::SendMessage($window, 0x020A, [IntPtr](-7864320), [IntPtr]0)
    [void](Wait-FrameReady $window '2/4')
    if ([Win32Smoke]::SendMessage($window, 0x800C, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32() -ne 1) {
        throw 'Changing photos reset the rotation angle.'
    }
    [void][Win32Smoke]::SendMessage($window, 0x020A, [IntPtr]7864320, [IntPtr]0)
    [void](Wait-FrameReady $window '1/4')
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]17, [IntPtr]0)
    foreach ($expectedRotation in @(2, 3, 0)) {
        [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]82, [IntPtr]0)
        if ([Win32Smoke]::SendMessage($window, 0x800C, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32() -ne $expectedRotation) {
            throw "Ctrl+R rotation cycle expected $expectedRotation quarter turns."
        }
        [void][Win32Smoke]::SendMessage($window, 0x0101, [IntPtr]82, [IntPtr]0)
    }
    [void][Win32Smoke]::SendMessage($window, 0x0011, [IntPtr]17, [IntPtr]0)
    if ([Win32Smoke]::SendMessage($window, 0x8004, [IntPtr]250, [IntPtr]220).ToInt32() -ne $rotationSample) {
        throw 'Four Ctrl+R presses did not restore the original rendered orientation.'
    }
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]48, [IntPtr]0)
    foreach ($expectedPosition in @('2/4', '3/4', '4/4', '1/4')) {
        [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]39, [IntPtr]0)
        [void](Wait-FrameReady $window $expectedPosition)
    }
    if ([Win32Smoke]::SendMessage($window, 0x8012, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32() -ne 1 -or
        (Get-AppTitle $window) -notmatch 'returning to first') {
        throw 'Wrapping from the last image did not display the end-of-list notice.'
    }
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]90, [IntPtr]0)
    if ([Win32Smoke]::SendMessage($window, 0x800E, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32() -ne 1) {
        throw 'Z did not enable original-size display mode.'
    }
    [void][Win32Smoke]::SendMessage($window, 0x8004, [IntPtr]960, [IntPtr]540)
    if ([Win32Smoke]::SendMessage($window, 0x800F, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32() -ne 0) {
        throw 'Original-size rendering did not select nearest-neighbor sampling.'
    }
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]17, [IntPtr]0)
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]82, [IntPtr]0)
    [void][Win32Smoke]::SendMessage($window, 0x8004, [IntPtr]540, [IntPtr]960)
    if ([Win32Smoke]::SendMessage($window, 0x800F, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32() -ne 5) {
        throw 'An image larger than the client area did not fall back to high-quality cubic scaling.'
    }
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]82, [IntPtr]0)
    [void][Win32Smoke]::SendMessage($window, 0x0011, [IntPtr]17, [IntPtr]0)
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]90, [IntPtr]0)
    if ([Win32Smoke]::SendMessage($window, 0x800E, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32() -ne 0) {
        throw 'Z did not restore fit-to-window mode.'
    }
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]9, [IntPtr]0)
    if ([Win32Smoke]::SendMessage($window, 0x8008, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32() -ne 1) {
        throw 'Tab did not enable the filename and metadata overlay.'
    }
    if (($metadataState -band 11) -ne 11) { throw "EXIF camera/ISO metadata was not parsed for the newest image (state=$metadataState)." }
    [void][Win32Smoke]::SendMessage($window, 0x8004, [IntPtr]::Zero, [IntPtr]::Zero)

    # A press shorter than 500 ms advances once, then stops.
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]32, [IntPtr]0)
    [void](Wait-FrameReady $window '2/4')
    [void][Win32Smoke]::SendMessage($window, 0x0101, [IntPtr]32, [IntPtr]0)
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]9, [IntPtr]0)
    if ([Win32Smoke]::SendMessage($window, 0x8008, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32() -ne 0) {
        throw 'Tab did not hide the filename and metadata overlay.'
    }
    Start-Sleep -Milliseconds 600
    $title = Get-AppTitle $window
    if ($title -notmatch '2/4' -or $title -match 'decoding|failed') { throw "Short Space press incorrectly started playback; title='$title'" }

    # Hold Space across the 500 ms threshold; synchronous decode resumes playback when it returns.
    $holdStart = Get-Date
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]32, [IntPtr]0)
    $elapsed = [int]((Get-Date) - $holdStart).TotalMilliseconds
    if ($elapsed -lt 550) { Start-Sleep -Milliseconds (550 - $elapsed) }
    $playbackState = [Win32Smoke]::SendMessage($window, 0x8006, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
    if (($playbackState -band 1) -eq 0) { throw 'Continuous playback did not start after a 500 ms hold.' }
    $longFrame = Wait-FrameReady $window '3/4'
    $nextFrame = Wait-FrameReady $window '4/4'
    [void](Wait-FrameReady $window '1/4')
    [void][Win32Smoke]::SendMessage($window, 0x0101, [IntPtr]32, [IntPtr]0)

    # Finish the pending frame, then delete that displayed file.
    [void](Wait-FrameReady $window '2/4')
    $displayedTitle = Get-AppTitle $window
    $deletedName = $displayedTitle.Split(' ')[-1]
    $deletedPhoto = Join-Path $imageDirectory $deletedName
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]46, [IntPtr]0)
    if (Test-Path -LiteralPath $deletedPhoto) { throw 'Delete did not remove the displayed JPEG.' }
    [void](Wait-FrameReady $window '2/3')

    # Deletion must preserve older history so Left continues through more than two photos.
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]48, [IntPtr]0)
    $leftPositions = @()
    for ($i = 0; $i -lt 4; $i++) {
        [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]37, [IntPtr]0)
        [void](Wait-FrameReady $window '[123]/3')
        $title = Get-AppTitle $window
        $leftPositions += [regex]::Match($title, '[123]/3').Value
    }
    if (@($leftPositions | Sort-Object -Unique).Count -lt 3) {
        throw "Left navigation after deletion repeated within only two photos: $($leftPositions -join ', ')"
    }

    # Zero disables slideshow; 1 restarts a one-second timer.
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]48, [IntPtr]0)
    $slideshowState = [Win32Smoke]::SendMessage($window, 0x8009, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
    if (($slideshowState -band 0xFF) -ne 0 -or ($slideshowState -band 0x100) -ne 0) {
        throw 'Pressing 0 did not stop the slideshow timer.'
    }
    $stableTitle = Get-AppTitle $window
    Start-Sleep -Milliseconds 1200
    if ((Get-AppTitle $window) -ne $stableTitle) { throw 'Slideshow advanced after it was stopped with 0.' }
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]49, [IntPtr]0)
    $slideshowState = [Win32Smoke]::SendMessage($window, 0x8009, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
    if (($slideshowState -band 0xFF) -ne 1 -or ($slideshowState -band 0x100) -eq 0) {
        throw 'Pressing 1 did not start a one-second slideshow timer.'
    }
    $currentPosition = [Win32Smoke]::SendMessage($window, 0x8011, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
    $nextPosition = if ($currentPosition -ge 3) { 1 } else { $currentPosition + 1 }
    [void](Wait-FrameReady $window "$nextPosition/3" 5000)

    # Left returns to the previous photo and restarts the one-second interval.
    [void][Win32Smoke]::SendMessage($window, 0x0100, [IntPtr]37, [IntPtr]0)
    $previousPosition = if ($nextPosition -le 1) { 3 } else { $nextPosition - 1 }
    [void](Wait-FrameReady $window "$previousPosition/3")
    $slideshowState = [Win32Smoke]::SendMessage($window, 0x8009, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
    if (($slideshowState -band 0xFF) -ne 1 -or ($slideshowState -band 0x100) -eq 0) {
        throw 'Left-arrow navigation did not restart the slideshow timer.'
    }
    [void][Win32Smoke]::SendMessage($window, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    if (-not $process.HasExited) { Wait-Process -Id $process.Id -Timeout 10 }

    # An empty working directory should request the file picker after window creation.
    $emptyDir = Join-Path $imageDirectory ('zz_empty_startup_' + [guid]::NewGuid().ToString('N'))
    if (-not [Win32Smoke]::CreateDirectory($emptyDir, [IntPtr]::Zero)) {
        throw "Could not create empty-directory fixture (Win32=$([Runtime.InteropServices.Marshal]::GetLastWin32Error()))."
    }
    $env:JPEG_VIEWER_HEADLESS_DIR = $emptyDir
    $emptyDialogProcess = Start-Process -FilePath $exe -ArgumentList '--headless-smoke' -WorkingDirectory $imageDirectory -WindowStyle Hidden -PassThru
    $emptyWindow = [IntPtr]::Zero
    for ($i = 0; $i -lt 100; $i++) {
        Start-Sleep -Milliseconds 100
        $emptyDialogProcess.Refresh()
        if ($emptyDialogProcess.HasExited) { throw "Empty-directory viewer exited early with code $($emptyDialogProcess.ExitCode)." }
        $emptyWindow = Get-AppWindow $emptyDialogProcess.Id
        if ($emptyWindow -ne [IntPtr]::Zero -and (Get-AppTitle $emptyWindow) -match 'No JPG/JPEG files') { break }
    }
    $dialogRequested = 0
    for ($i = 0; $i -lt 50; $i++) {
        $dialogRequested = [Win32Smoke]::SendMessage($emptyWindow, 0x800D, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
        if ($dialogRequested -ne 0) { break }
        Start-Sleep -Milliseconds 20
    }
    if ($dialogRequested -eq 0) { throw 'Empty working directory did not request the file picker.' }
    [void][Win32Smoke]::SendMessage($emptyWindow, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    if (-not $emptyDialogProcess.HasExited) { Wait-Process -Id $emptyDialogProcess.Id -Timeout 10 }

    # Exercise enumeration, _wfopen decoding, and DeleteFileW beyond MAX_PATH.
    $longParent = Join-Path $imageDirectory ('zz_long_path_' + [guid]::NewGuid().ToString('N'))
    $longDir = $longParent + '\' + ('L' * 220)
    if ($longDir.Length -le 260) { throw "Long-path fixture is only $($longDir.Length) characters." }
    $extendedParent = ConvertTo-ExtendedPath $longParent
    $extendedDir = ConvertTo-ExtendedPath $longDir
    if (-not [Win32Smoke]::CreateDirectory($extendedParent, [IntPtr]::Zero)) {
        throw "Could not create long-path parent (Win32=$([Runtime.InteropServices.Marshal]::GetLastWin32Error()))."
    }
    if (-not [Win32Smoke]::CreateDirectory($extendedDir, [IntPtr]::Zero)) {
        throw "Could not create long-path fixture directory (Win32=$([Runtime.InteropServices.Marshal]::GetLastWin32Error()))."
    }
    $longPhoto = $longDir + '\long_path_fixture.jpg'
    $extendedPhoto = ConvertTo-ExtendedPath $longPhoto
    if (-not [Win32Smoke]::CopyFile($image, $extendedPhoto, $true)) {
        throw "Could not copy long-path JPEG (Win32=$([Runtime.InteropServices.Marshal]::GetLastWin32Error()))."
    }
    $env:JPEG_VIEWER_HEADLESS_DIR = $longDir
    $longPathProcess = Start-Process -FilePath $exe -ArgumentList '--headless-smoke' -WorkingDirectory $imageDirectory -WindowStyle Hidden -PassThru
    $longWindow = [IntPtr]::Zero
    for ($i = 0; $i -lt 100; $i++) {
        Start-Sleep -Milliseconds 100
        $longPathProcess.Refresh()
        if ($longPathProcess.HasExited) { throw "Long-path viewer exited early with code $($longPathProcess.ExitCode)." }
        $longWindow = Get-AppWindow $longPathProcess.Id
        if ($longWindow -ne [IntPtr]::Zero -and (Get-AppTitle $longWindow) -match '1/1|failed') { break }
    }
    [void](Wait-FrameReady $longWindow '1/1')
    [void][Win32Smoke]::SendMessage($longWindow, 0x0100, [IntPtr]46, [IntPtr]0)
    if ([Win32Smoke]::GetFileAttributes($extendedPhoto) -ne [uint32]::MaxValue) {
        throw 'Delete did not remove the JPEG through its extended-length path.'
    }
    [void][Win32Smoke]::SendMessage($longWindow, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    if (-not $longPathProcess.HasExited) {
        try { Wait-Process -Id $longPathProcess.Id -Timeout 10 -ErrorAction Stop }
        catch {
            if (Get-Process -Id $longPathProcess.Id -ErrorAction SilentlyContinue) { throw }
        }
    }
    Write-Output "PASS: empty-directory file-picker request; Ctrl+R rotation cycle/persistence; Tab filename/metadata overlay; slideshow/navigation/deletion; long-path enumeration/decode/delete at $($longDir.Length)+ characters."
}
finally {
    if ($process -and -not $process.HasExited) { Stop-Process -Id $process.Id -Force }
    if ($longPathProcess -and -not $longPathProcess.HasExited) { Stop-Process -Id $longPathProcess.Id -Force }
    if ($emptyDialogProcess -and -not $emptyDialogProcess.HasExited) { Stop-Process -Id $emptyDialogProcess.Id -Force }
    Remove-Item Env:\JPEG_VIEWER_HEADLESS_DIR -ErrorAction SilentlyContinue
    if ($longDir) {
        $extendedPhoto = ConvertTo-ExtendedPath ($longDir + '\long_path_fixture.jpg')
        $extendedDir = ConvertTo-ExtendedPath $longDir
        $extendedParent = ConvertTo-ExtendedPath (Split-Path $longDir)
        [void][Win32Smoke]::DeleteFile($extendedPhoto)
        [void][Win32Smoke]::RemoveDirectory($extendedDir)
        [void][Win32Smoke]::RemoveDirectory($extendedParent)
    }
    if ($emptyDir -and (Test-Path -LiteralPath $emptyDir)) { Remove-Item -LiteralPath $emptyDir -Force }
    Remove-Item -LiteralPath $extras -Force -ErrorAction SilentlyContinue
}
