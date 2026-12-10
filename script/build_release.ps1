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

foreach ($arch in $architectures) {
  if ($arch -eq 'x86') {
    $gcc = 'D:\tools\winlibs-i686\toolchain\mingw32\bin\i686-w64-mingw32-gcc.exe'
    $cpuFlags = @('-march=i686', '-mtune=generic')
    $entrySymbol = '_FastJpegEntry@0'
  } else {
    $gcc = (Get-Command x86_64-w64-mingw32-gcc.exe -ErrorAction Stop).Source
    $cpuFlags = @('-march=native', '-mtune=native')
    $entrySymbol = 'FastJpegEntry'
  }
  if (-not (Test-Path $gcc)) { throw "GCC not found: $gcc" }

  $suffix = if ($HeadlessTest) { '-test' } else { '' }
  $buildDirectory = if ($HeadlessTest) {
    Join-Path $root "work\wic-release-test-$arch"
  } else {
    Join-Path $root "work\wic-release-build-$arch"
  }
  $outputDirectory = if ($HeadlessTest) { $buildDirectory } else { Join-Path $root "dist\$versionDirectory" }
  New-Item -ItemType Directory -Force -Path $buildDirectory, $outputDirectory | Out-Null
  $archSuffix = if ($arch -eq 'x86') { 'x86' } else { 'x64' }
  $exe = Join-Path $outputDirectory "FastJpegSee-$versionDirectory-$archSuffix$suffix.exe"
  $map = Join-Path $outputDirectory "FastJpegSee-$versionDirectory-$archSuffix$suffix.map"
  $testFlags = if ($HeadlessTest) { @('-DFASTJPEG_HEADLESS_TEST') } else { @() }
  $compileFlags = @('-Oz', '-DNDEBUG', '-mcrtdll=msvcrt-os') + $cpuFlags + $testFlags + @(
    '-flto', '-ffunction-sections', '-fdata-sections',
    '-fno-stack-protector', '-fno-unwind-tables',
    '-fno-asynchronous-unwind-tables', '-mwindows', '-nostartfiles', '-nostdlib',
    '-DUNICODE', '-D_UNICODE',
    (Join-Path $root 'src\jpeg_viewer.c'),
    (Join-Path $root 'src\app_entry.c'),
    '-o', $exe, "-Wl,-Map,$map", "-Wl,-e,$entrySymbol", '-Wl,--gc-sections',
    '-Wl,--strip-all', '-Wl,--disable-dynamicbase',
    '-Wl,--disable-reloc-section', '-ld2d1', '-lgdi32',
    '-luser32', '-lkernel32', '-lole32', '-lwindowscodecs', '-luuid', '-lmsvcrt-os', '-lgcc'
  )
  & $gcc @compileFlags
  if ($LASTEXITCODE -ne 0) { throw "$arch WIC link failed ($LASTEXITCODE)" }
  if (-not (Test-Path $exe) -or -not (Test-Path $map)) { throw "$arch WIC EXE or map missing" }
  Get-Item $exe, $map | Select-Object Name, Length
}
