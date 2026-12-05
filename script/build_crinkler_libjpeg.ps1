param(
  [string]$BuildDirectory = 'work\release-crinkler-libjpeg4',
  [string]$SourceSnapshotDirectory = 'work\release-crinkler-libjpeg-src'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$source = Join-Path $root '3Party\libjpeg-turbo-3.2.1'
if (-not [IO.Path]::IsPathRooted($BuildDirectory)) { $BuildDirectory = Join-Path $root $BuildDirectory }
if (-not [IO.Path]::IsPathRooted($SourceSnapshotDirectory)) { $SourceSnapshotDirectory = Join-Path $root $SourceSnapshotDirectory }

$clang = 'C:\Users\maco\AppData\Local\Programs\LLVM\bin\clang-cl.exe'
$vcRoot = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\14.44.35207'
$sdkBin = 'C:/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64'
$librarian = Join-Path $vcRoot 'bin\Hostx64\x86\lib.exe'
$cmake = (Get-Command cmake.exe -ErrorAction Stop).Source
$ninja = (Get-Command ninja.exe -ErrorAction Stop).Source
$nasm = (Get-Command nasm.exe -ErrorAction Stop).Source
foreach ($tool in @($clang, $librarian, $nasm)) { if (-not (Test-Path $tool)) { throw "Tool not found: $tool" } }
$env:PATH = "$(Join-Path $vcRoot 'bin\Hostx64\x86');$env:PATH"

New-Item -ItemType Directory -Force -Path $SourceSnapshotDirectory | Out-Null
Copy-Item -Path (Join-Path $source '*') -Destination $SourceSnapshotDirectory -Recurse -Force
$simdCmake = Join-Path $SourceSnapshotDirectory 'simd\CMakeLists.txt'
$simdText = Get-Content -LiteralPath $simdCmake -Raw
$anchor = '  add_library(simd OBJECT ${SIMD_SOURCES} jsimd.c)'
$workaround = $anchor + "`r`n" + '  set_target_properties(simd PROPERTIES MSVC_RUNTIME_LIBRARY "")'
if (-not $simdText.Contains('set_target_properties(simd PROPERTIES MSVC_RUNTIME_LIBRARY')) {
  if (-not $simdText.Contains($anchor)) { throw 'Could not insert the Clang/NASM CMake runtime workaround.' }
  $simdText = $simdText.Replace($anchor, $workaround)
  Set-Content -LiteralPath $simdCmake -Value $simdText -NoNewline
}

& $cmake -S $SourceSnapshotDirectory -B $BuildDirectory -G Ninja `
  "-DCMAKE_MAKE_PROGRAM=$ninja" `
  "-DCMAKE_C_COMPILER=$clang" '-DCMAKE_C_COMPILER_TARGET=i686-pc-windows-msvc' `
  '-DCMAKE_AR=lib.exe' "-DCMAKE_ASM_NASM_COMPILER=$nasm" `
  "-DCMAKE_RC_COMPILER=$sdkBin/rc.exe" "-DCMAKE_MT=$sdkBin/mt.exe" `
  '-DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY' '-DCMAKE_BUILD_TYPE=Release' `
  '-DCMAKE_C_FLAGS_RELEASE=/O2 /Ob2 /DNDEBUG /Gy /Gw /GS- /Zl' `
  '-DENABLE_SHARED=OFF' '-DENABLE_STATIC=ON' '-DWITH_CRT_DLL=ON' `
  '-DWITH_TURBOJPEG=OFF' '-DWITH_TOOLS=OFF' '-DWITH_TESTS=OFF' `
  '-DWITH_ARITH_ENC=OFF' '-DWITH_ARITH_DEC=OFF' '-DWITH_SIMD=ON' '-DWITH_SIMDE=OFF' `
  '-DFASTJPEG_ENABLE_ENCODER_SIMD=OFF' '-DFASTJPEG_ENABLE_SSE2=OFF' `
  '-DFASTJPEG_ENABLE_HIGH_PRECISION=OFF' '-DFASTJPEG_ENABLE_LOSSLESS=OFF' `
  '-DFASTJPEG_ENABLE_SCALED_IDCT=OFF'
if ($LASTEXITCODE -ne 0) { throw "Crinkler libjpeg CMake configure failed ($LASTEXITCODE)" }
& $cmake --build $BuildDirectory --target jpeg-static --parallel
if ($LASTEXITCODE -ne 0) { throw "Crinkler libjpeg build failed ($LASTEXITCODE)" }

$jsimdObject = Join-Path $BuildDirectory 'jsimd_no_comdat.obj'
& $clang '--target=i686-pc-windows-msvc' '/nologo' '/O2' '/Ob2' '/DNDEBUG' '/Gy-' '/Gw-' '/GS-' '/Zl' `
  '/DFASTJPEG_DISABLE_ENCODER_SIMD' '/DFASTJPEG_DISABLE_SSE2' '/D_CRT_NONSTDC_NO_WARNINGS' `
  "/I$BuildDirectory" "/I$(Join-Path $source 'src')" "/I$(Join-Path $source 'simd')" `
  '/c' (Join-Path $source 'simd\jsimd.c') "/Fo$jsimdObject"
if ($LASTEXITCODE -ne 0) { throw "Crinkler jsimd compatibility compile failed ($LASTEXITCODE)" }

$originalLibrary = Join-Path $BuildDirectory 'jpeg-static-base.lib'
$crinklerLibrary = Join-Path $BuildDirectory 'jpeg-static.lib'
Copy-Item -LiteralPath (Join-Path $BuildDirectory 'jpeg-static.lib') -Destination $originalLibrary -Force
& $librarian '/nologo' '/machine:X86' "/out:$crinklerLibrary" $originalLibrary `
  '/remove:simd\CMakeFiles\simd.dir\jsimd.c.obj' $jsimdObject
if ($LASTEXITCODE -ne 0) { throw "Crinkler COFF archive assembly failed ($LASTEXITCODE)" }
Write-Output "Built $crinklerLibrary"
