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
$lld = 'C:\Users\maco\AppData\Local\Programs\LLVM\bin\lld-link.exe'
$sdkVersion = '10.0.26100.0'
$vcVersion = '14.44.35207'
$sdkRoot = 'C:\Program Files (x86)\Windows Kits\10'
$vcRoot = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\$vcVersion"
$mingw32 = 'D:\tools\winlibs-i686\toolchain\mingw32'
$mingw64 = 'C:\Users\maco\AppData\Local\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.POSIX.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe\mingw64'
$compatHeader = Join-Path $root 'work\release-v2-crinkler\clang_mingw_d2d_compat.h'
$d2dHeaders = Join-Path $root 'work\release-v2-crinkler\d2d-c-headers'
$required = @($clang, $lld, $compatHeader, $d2dHeaders)
foreach ($path in $required) { if (-not (Test-Path $path)) { throw "Clang/LLD prerequisite missing: $path" } }

foreach ($arch in $architectures) {
  if ($arch -eq 'x86') {
    $target = 'i686-pc-windows-msvc'
    $machine = 'x86'
    $entrySymbol = 'FastJpegEntry'
    $archName = 'x86'
    $mingw = $mingw32
    $libMachine = 'x86'
    $cpuFlags = @('-march=i686', '-mtune=generic')
    $linkFlags = @('/safeseh:no')
  } else {
    $target = 'x86_64-pc-windows-msvc'
    $machine = 'x64'
    $entrySymbol = 'FastJpegEntry'
    $archName = 'x64'
    $mingw = $mingw64
    $libMachine = 'x64'
    $cpuFlags = @('-march=native', '-mtune=native')
    $linkFlags = @()
  }

  $suffix = if ($HeadlessTest) { '-test' } else { '' }
  $buildDirectory = if ($HeadlessTest) {
    Join-Path $root "work\clang-lld-release-test-$arch"
  } else {
    Join-Path $root "work\clang-lld-release-build-$arch"
  }
  $outputDirectory = if ($HeadlessTest) {
    $buildDirectory
  } else {
    Join-Path $root "dist\$versionDirectory"
  }
  New-Item -ItemType Directory -Force -Path $buildDirectory, $outputDirectory | Out-Null

  $exe = Join-Path $outputDirectory "FastJpegSee-$versionDirectory-$archName$suffix.exe"
  $map = Join-Path $outputDirectory "FastJpegSee-$versionDirectory-$archName$suffix.map"
  $objViewer = Join-Path $buildDirectory 'jpeg_viewer.obj'
  $objEntry = Join-Path $buildDirectory 'app_entry.obj'
  $testFlags = if ($HeadlessTest) { @('-DFASTJPEG_HEADLESS_TEST') } else { @() }
  $includeFlags = @(
    "-I$vcRoot\include", "-I$sdkRoot\Include\$sdkVersion\um",
    "-I$sdkRoot\Include\$sdkVersion\shared", "-I$sdkRoot\Include\$sdkVersion\ucrt",
    "-I$d2dHeaders", '-include', $compatHeader
  )
  $compileFlags = @(
    "--target=$target", '-Oz', '-DNDEBUG', '-flto', '-ffunction-sections', '-fdata-sections',
    '-fno-stack-protector', '-fno-unwind-tables', '-fno-asynchronous-unwind-tables',
    '-fms-extensions', '-fms-compatibility', '-DUNICODE', '-D_UNICODE',
    '-DFASTJPEG_CRINKLER'
  ) + $cpuFlags + $testFlags + $includeFlags

  foreach ($item in @(@('jpeg_viewer.c', $objViewer), @('app_entry.c', $objEntry))) {
    & $clang @compileFlags '-c' (Join-Path $root "src\$($item[0])") '-o' $item[1]
    if ($LASTEXITCODE -ne 0) { throw "$arch Clang compile failed for $($item[0]) ($LASTEXITCODE)" }
  }

  $sdkLib = Join-Path $sdkRoot "Lib\$sdkVersion"
  $vcLib = Join-Path $vcRoot "lib\$libMachine"
  if ($arch -eq 'x86') {
    $msvcrtImport = Join-Path $mingw 'i686-w64-mingw32\lib\libmsvcrt-os.a'
  } else {
    $msvcrtImport = Join-Path $mingw 'x86_64-w64-mingw32\lib\libmsvcrt-os.a'
  }
  $libraries = @(
    (Join-Path $sdkLib "um\$libMachine\d2d1.lib"),
    (Join-Path $sdkLib "um\$libMachine\gdi32.lib"),
    (Join-Path $sdkLib "um\$libMachine\user32.lib"),
    (Join-Path $sdkLib "um\$libMachine\kernel32.lib"),
    (Join-Path $sdkLib "um\$libMachine\uuid.lib"),
    (Join-Path $sdkLib "um\$libMachine\ole32.lib"),
    (Join-Path $sdkLib "um\$libMachine\windowscodecs.lib"),
    (Join-Path $vcLib 'msvcrt.lib'),
    $msvcrtImport
  )
  foreach ($path in $libraries) { if (-not (Test-Path $path)) { throw "Link library missing: $path" } }

  $linkArgs = @(
    '/nologo', "/machine:$machine", '/subsystem:windows', "/entry:$entrySymbol",
    '/nodefaultlib', '/opt:ref', '/opt:icf', '/fixed', '/dynamicbase:no',
    "/map:$map", "/out:$exe"
  ) + $linkFlags + @($objEntry, $objViewer) + $libraries
  & $lld @linkArgs
  if ($LASTEXITCODE -ne 0) { throw "$arch LLD link failed ($LASTEXITCODE)" }
  if (-not (Test-Path $exe) -or -not (Test-Path $map)) { throw "$arch EXE or map missing" }
  Get-Item $exe, $map | Select-Object Name, Length
}
