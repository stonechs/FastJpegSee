param(
  [ValidateSet('x86', 'x64', 'all')]
  [string]$Architecture = 'all',
  [string]$Version = '',
  [switch]$SkipLibraryBuild
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not $Version) { $Version = (Get-Content (Join-Path $root 'VERSION') -Raw).Trim() }
$versionDirectory = if ($Version.StartsWith('V')) { $Version } else { "V$Version" }
$outputDirectory = Join-Path $root "dist\$versionDirectory"
$libjpegSource = Join-Path $root '3Party\libjpeg-turbo-3.2.1\src'
$architectures = if ($Architecture -eq 'all') { @('x86', 'x64') } else { @($Architecture) }
New-Item -ItemType Directory -Force -Path $outputDirectory | Out-Null

foreach ($arch in $architectures) {
  if (-not $SkipLibraryBuild) {
    & (Join-Path $PSScriptRoot 'build_libjpeg.ps1') -Architecture $arch
    if ($LASTEXITCODE -ne 0) { throw "libjpeg build failed for $arch" }
  }

  if ($arch -eq 'x86') {
    $buildDirectory = Join-Path $root 'work\script-release-build-x86'
    $gcc = 'D:\tools\winlibs-i686\toolchain\mingw32\bin\i686-w64-mingw32-gcc.exe'
    $cpuFlags = @('-march=i686', '-mtune=generic')
    $archSuffix = 'x86'
  } else {
    $buildDirectory = Join-Path $root 'work\script-release-build-x64'
    $gcc = (Get-Command x86_64-w64-mingw32-gcc.exe -ErrorAction Stop).Source
    $cpuFlags = @('-march=native', '-mtune=native')
    $archSuffix = 'x64'
  }
  if (-not (Test-Path $gcc)) { throw "GCC not found: $gcc" }
  $library = Join-Path $buildDirectory 'libjpeg.a'
  if (-not (Test-Path $library)) { throw "Static library not found: $library" }

  $exeName = "FastJpegSee-$versionDirectory-$archSuffix.exe"
  $exe = Join-Path $outputDirectory $exeName
  $map = Join-Path $outputDirectory ("FastJpegSee-$versionDirectory-$archSuffix.map")
  $compileFlags = @(
    '-O3', '-DNDEBUG'
  ) + $cpuFlags + @(
    '-flto', '-ffunction-sections', '-fdata-sections',
    '-fno-stack-protector', '-fno-unwind-tables',
    '-fno-asynchronous-unwind-tables', '-mwindows', '-municode',
    '-DUNICODE', '-D_UNICODE',
    '-DFASTJPEG_DISABLE_ALT_IDCT',
    '-DFASTJPEG_DISABLE_HIGH_PRECISION',
    '-DFASTJPEG_DISABLE_LOSSLESS',
    '-DFASTJPEG_DISABLE_SCALED_IDCT',
    '-I', $buildDirectory, '-I', $libjpegSource,
    (Join-Path $root 'src\jpeg_viewer.c'), $library,
    '-o', $exe, "-Wl,-Map,$map", '-Wl,--gc-sections',
    '-Wl,--strip-all', '-Wl,--disable-dynamicbase',
    '-Wl,--disable-reloc-section', '-ld2d1', '-lgdi32',
    '-luser32', '-lkernel32', '-luuid'
  )
  & $gcc @compileFlags
  if ($LASTEXITCODE -ne 0) { throw "$arch link failed ($LASTEXITCODE)" }
  if (-not (Test-Path $exe) -or -not (Test-Path $map)) { throw "$arch EXE or linker map missing" }
  Get-Item $exe, $map | Select-Object Name, Length
}
