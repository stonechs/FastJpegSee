param(
  [Parameter(Mandatory = $true)]
  [ValidateSet('x86', 'x64')]
  [string]$Architecture,
  [string]$BuildDirectory = ''
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$source = Join-Path $root '3Party\libjpeg-turbo-3.2.1'
$nasm = 'D:\tools\winlibs-i686\toolchain\mingw32\bin\nasm.exe'
$cmake = (Get-Command cmake.exe -ErrorAction Stop).Source
$ninja = (Get-Command ninja.exe -ErrorAction Stop).Source

if (-not $BuildDirectory) {
  $BuildDirectory = Join-Path $root "work\script-release-build-$Architecture"
} elseif (-not [IO.Path]::IsPathRooted($BuildDirectory)) {
  $BuildDirectory = Join-Path $root $BuildDirectory
}
if (-not (Test-Path $source)) { throw "libjpeg-turbo source not found: $source" }
if (-not (Test-Path $nasm)) { throw "NASM not found: $nasm" }

if ($Architecture -eq 'x86') {
  $bin = 'D:\tools\winlibs-i686\toolchain\mingw32\bin'
  $compiler = Join-Path $bin 'i686-w64-mingw32-gcc.exe'
  $archiver = Join-Path $bin 'i686-w64-mingw32-gcc-ar.exe'
  $ranlib = Join-Path $bin 'i686-w64-mingw32-gcc-ranlib.exe'
  $cpuFlags = '-march=i686 -mtune=generic'
  $enableSse2 = 'OFF'
} else {
  $bin = Split-Path (Get-Command x86_64-w64-mingw32-gcc.exe -ErrorAction Stop).Source
  $compiler = Join-Path $bin 'x86_64-w64-mingw32-gcc.exe'
  $archiver = Join-Path $bin 'gcc-ar.exe'
  $ranlib = Join-Path $bin 'gcc-ranlib.exe'
  $cpuFlags = '-march=native -mtune=native'
  $enableSse2 = 'OFF'
}
foreach ($tool in @($compiler, $archiver, $ranlib)) {
  if (-not (Test-Path $tool)) { throw "Required tool not found: $tool" }
}

$flags = "-O3 -DNDEBUG $cpuFlags -flto -ffunction-sections -fdata-sections -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables"
$savedAr = $env:FASTJPEG_AR
$savedRanlib = $env:FASTJPEG_RANLIB
try {
  $env:FASTJPEG_AR = $archiver
  $env:FASTJPEG_RANLIB = $ranlib
  & $cmake -S $source -B $BuildDirectory -G Ninja `
    "-DCMAKE_MAKE_PROGRAM=$ninja" `
    "-DCMAKE_C_COMPILER=$compiler" `
    "-DCMAKE_ASM_NASM_COMPILER=$nasm" `
    "-DCMAKE_PROJECT_INCLUDE=$(Join-Path $PSScriptRoot 'cmake_archive_tools.cmake')" `
    '-DCMAKE_BUILD_TYPE=Release' `
    "-DCMAKE_C_FLAGS_RELEASE=$flags" `
    '-DENABLE_SHARED=OFF' '-DENABLE_STATIC=ON' `
    '-DWITH_TURBOJPEG=OFF' '-DWITH_TOOLS=OFF' '-DWITH_TESTS=OFF' `
    '-DWITH_ARITH_ENC=OFF' '-DWITH_ARITH_DEC=OFF' `
    '-DWITH_SIMD=ON' '-DWITH_SIMDE=OFF' `
    '-DFASTJPEG_ENABLE_ENCODER_SIMD=OFF' `
    "-DFASTJPEG_ENABLE_SSE2=$enableSse2" `
    '-DFASTJPEG_ENABLE_HIGH_PRECISION=OFF' `
    '-DFASTJPEG_ENABLE_LOSSLESS=OFF' `
    '-DFASTJPEG_ENABLE_SCALED_IDCT=OFF'
  if ($LASTEXITCODE -ne 0) { throw "CMake configure failed ($LASTEXITCODE)" }
  & $cmake --build $BuildDirectory --target jpeg-static --parallel
  if ($LASTEXITCODE -ne 0) { throw "libjpeg-turbo build failed ($LASTEXITCODE)" }
  $archive = Join-Path $BuildDirectory 'libjpeg.a'
  if (-not (Test-Path $archive)) { throw "Expected static library was not produced: $archive" }
  Write-Output "Built $archive"
} finally {
  $env:FASTJPEG_AR = $savedAr
  $env:FASTJPEG_RANLIB = $savedRanlib
}
