param(
  [ValidateSet('x86', 'x64', 'all')]
  [string]$Architecture = 'all',
  [string]$Version = '',
  [switch]$HeadlessTest
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not $Version) { $Version = (Get-Content (Join-Path $root 'VERSION') -Raw).Trim() }
$versionDirectory = if ($Version.StartsWith('V')) { $Version } else { "V$Version" }
$architectures = if ($Architecture -eq 'all') { @('x86', 'x64') } else { @($Architecture) }
$clang = 'C:\Users\maco\AppData\Local\Programs\LLVM\bin\clang.exe'
if (-not (Test-Path $clang)) { throw "Clang not found: $clang" }

foreach ($arch in $architectures) {
  if ($arch -eq 'x86') {
    $target = 'i686-w64-windows-gnu'
    $sysroot = 'D:\tools\winlibs-i686\toolchain\mingw32'
    $cpuFlags = @('-march=i686', '-mtune=generic')
    $entrySymbol = '_FastJpegEntry@0'
    $archName = 'x86'
    $resourceTarget = 'pe-i386'
  } else {
    $target = 'x86_64-w64-windows-gnu'
    $sysroot = 'C:\Users\maco\AppData\Local\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.POSIX.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe\mingw64'
    $cpuFlags = @('-march=native', '-mtune=native')
    $entrySymbol = 'FastJpegEntry'
    $archName = 'x64'
    $resourceTarget = 'pe-x86-64'
  }
  if (-not (Test-Path (Join-Path $sysroot 'bin\ld.exe'))) { throw "$arch GNU ld missing under $sysroot" }

  $suffix = if ($HeadlessTest) { '-test' } else { '' }
  $buildDirectory = if ($HeadlessTest) {
    Join-Path $root "work\clang-gnu-ld-release-test-$arch"
  } else {
    Join-Path $root "work\clang-gnu-ld-release-build-$arch"
  }
  $outputDirectory = if ($HeadlessTest) { $buildDirectory } else { Join-Path $root "dist\$versionDirectory" }
  New-Item -ItemType Directory -Force -Path $buildDirectory, $outputDirectory | Out-Null

  $exe = Join-Path $outputDirectory "FastJpegSee-$versionDirectory-$archName$suffix.exe"
  $map = Join-Path $outputDirectory "FastJpegSee-$versionDirectory-$archName$suffix.map"
  $windres = Join-Path $sysroot 'bin\windres.exe'
  $resourceObject = Join-Path $buildDirectory 'FastJpegSee_icon.o'
  if (-not (Test-Path $windres)) { throw "$arch windres missing: $windres" }
  Push-Location (Join-Path $root 'assets')
  try {
    & $windres -i 'FastJpegSee.rc' -O coff -F $resourceTarget -o $resourceObject
    if ($LASTEXITCODE -ne 0) { throw "$arch windres resource compile failed ($LASTEXITCODE)" }
  } finally { Pop-Location }
  $testFlags = if ($HeadlessTest) { @('-DFASTJPEG_HEADLESS_TEST') } else { @() }
  $args = @(
    "--target=$target", "--sysroot=$sysroot", '-B', (Join-Path $sysroot 'bin'),
    '-Oz', '-DNDEBUG'
  ) + $cpuFlags + $testFlags + @(
    '-ffunction-sections', '-fdata-sections',
    '-fno-stack-protector', '-fno-unwind-tables', '-fno-asynchronous-unwind-tables',
    '-mwindows', '-nostartfiles', '-nostdlib', '-DUNICODE', '-D_UNICODE',
    (Join-Path $root 'src\jpeg_viewer.c'),
    (Join-Path $root 'src\app_entry.c'),
    $resourceObject,
    '-o', $exe, "-Wl,-Map,$map", "-Wl,-e,$entrySymbol", '-Wl,--gc-sections',
    '-Wl,--strip-all', '-Wl,--disable-dynamicbase', '-Wl,--disable-reloc-section',
    '-ld2d1', '-ld3d11', '-lgdi32', '-luser32', '-lkernel32', '-lcomdlg32', '-lole32', '-lwindowscodecs',
    '-luuid', '-lmsvcrt-os', '-lgcc'
  )
  & $clang @args
  if ($LASTEXITCODE -ne 0) { throw "$arch Clang/GNU ld link failed ($LASTEXITCODE)" }
  if (-not (Test-Path $exe) -or -not (Test-Path $map)) { throw "$arch EXE or map missing" }
  Get-Item $exe, $map | Select-Object Name, Length
}
