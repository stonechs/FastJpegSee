param(
  [string]$Version = '',
  [string]$ReuseFile = '',
  [string]$LibraryBuildDirectory = 'work\release-crinkler-libjpeg4'
)

# Crinkler is intentionally a separate release-only step. The matching COFF
# libjpeg archive is built by build_crinkler_libjpeg.ps1.
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not $Version) { $Version = (Get-Content (Join-Path $root 'VERSION') -Raw).Trim() }
$versionDirectory = if ($Version.StartsWith('V')) { $Version } else { "V$Version" }
$outputDirectory = Join-Path $root "dist\$versionDirectory"
$buildDirectory = Join-Path $root 'work\release-v2-crinkler'
$inputDirectory = Join-Path $root 'work\replace-v2.0'
$libraryBuildDirectory = if ([IO.Path]::IsPathRooted($LibraryBuildDirectory)) { $LibraryBuildDirectory } else { Join-Path $root $LibraryBuildDirectory }
$sdkVersion = '10.0.26100.0'
$vcVersion = '14.44.35207'
$sdkRoot = "C:\Program Files (x86)\Windows Kits\10"
$vcRoot = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\$vcVersion"
$clang = 'C:\Users\maco\AppData\Local\Programs\LLVM\bin\clang-cl.exe'
$crinkler = Join-Path $root 'tools\Crinkler.exe'
$linker = Join-Path $vcRoot 'bin\Hostx64\x86\link.exe'
$compatHeader = Join-Path $buildDirectory 'clang_mingw_d2d_compat.h'
$d2dHeaders = Join-Path $buildDirectory 'd2d-c-headers'
$staticLibrary = Join-Path $libraryBuildDirectory 'jpeg-static.lib'
$outputExe = Join-Path $outputDirectory "FastJpegSee-$versionDirectory-x86_Crinkler.exe"
$outputMap = Join-Path $outputDirectory "FastJpegSee-$versionDirectory-x86_Crinkler.map"
$report = Join-Path $buildDirectory "FastJpegSee-$versionDirectory-x86_Crinkler-report.html"
if (-not $ReuseFile) { $ReuseFile = Join-Path $buildDirectory 'FastJpegSee-V2.0-reuse-compact.reuse' }

foreach ($path in @($clang, $crinkler, $linker, $compatHeader, $d2dHeaders, $staticLibrary, $ReuseFile)) {
  if (-not (Test-Path $path)) { throw "Crinkler prerequisite missing: $path" }
}
$sdk = Join-Path $sdkRoot "Include\$sdkVersion"
$sdkLib = Join-Path $sdkRoot "Lib\$sdkVersion"
$vcLib = Join-Path $vcRoot 'lib\x86'
$objViewer = Join-Path $inputDirectory 'jpeg_viewer_release_v2.obj'
$objEntry = Join-Path $buildDirectory 'crinkler_entry.obj'
$mapExe = Join-Path $buildDirectory "FastJpegSee-$versionDirectory-x86-map-input.exe"
$mapOutput = Join-Path $buildDirectory "FastJpegSee-$versionDirectory-x86_Crinkler.map"
New-Item -ItemType Directory -Force -Path $outputDirectory, $buildDirectory | Out-Null

$viewerArgs = @(
  '--target=i686-pc-windows-msvc', '/nologo', '/O1', '/clang:-Oz',
  '/Gy', '/Gw', '/GS-', '/Zl', '/MD', '/DUNICODE', '/D_UNICODE',
  '/DFASTJPEG_DISABLE_ALT_IDCT', '/DFASTJPEG_DISABLE_HIGH_PRECISION',
  '/DFASTJPEG_DISABLE_LOSSLESS', '/DFASTJPEG_DISABLE_SCALED_IDCT',
  "/I$d2dHeaders", "/I$sdk\um", "/I$sdk\shared", "/I$sdk\ucrt",
  "/I$libraryBuildDirectory", "/I$(Join-Path $root '3Party\libjpeg-turbo-3.2.1\src')",
  "/FI$compatHeader", '/c', (Join-Path $root 'src\jpeg_viewer.c'), "/Fo$objViewer"
)
& $clang @viewerArgs
if ($LASTEXITCODE -ne 0) { throw "Crinkler viewer compile failed ($LASTEXITCODE)" }
$entryArgs = @('--target=i686-pc-windows-msvc', '/nologo', '/O1', '/clang:-Oz', '/GS-', '/Zl', '/c', (Join-Path $root 'src\crinkler_entry.c'), "/Fo$objEntry")
& $clang @entryArgs
if ($LASTEXITCODE -ne 0) { throw "Crinkler entry compile failed ($LASTEXITCODE)" }

$libraries = @(
  $staticLibrary,
  (Join-Path $sdkLib 'um\x86\d2d1.lib'),
  (Join-Path $sdkLib 'um\x86\gdi32.lib'),
  (Join-Path $sdkLib 'um\x86\user32.lib'),
  (Join-Path $sdkLib 'um\x86\kernel32.lib'),
  (Join-Path $sdkLib 'um\x86\uuid.lib'),
  (Join-Path $vcLib 'msvcrt.lib'),
  (Join-Path $vcLib 'vcruntime.lib'),
  (Join-Path $sdkLib 'ucrt\x86\ucrt.lib'),
  (Join-Path $vcLib 'oldnames.lib')
)
foreach ($path in $libraries) { if (-not (Test-Path $path)) { throw "Link library missing: $path" } }
$mapArgs = @('/nologo', '/machine:x86', '/subsystem:windows', '/entry:CrinklerEntry', '/nodefaultlib', "/map:$mapOutput", "/out:$mapExe", $objEntry, $objViewer) + $libraries
& $linker @mapArgs
if ($LASTEXITCODE -ne 0) { throw "COFF map link failed ($LASTEXITCODE)" }
Copy-Item -LiteralPath $mapOutput -Destination $outputMap -Force

$crinklerArgs = @(
  '/ENTRY:CrinklerEntry', '/SUBSYSTEM:WINDOWS', '/COMPMODE:FAST',
  '/HASHSIZE:1', '/HASHTRIES:10', '/ORDERTRIES:0', '/REUSEMODE:ALL',
  "/REUSE:$ReuseFile", "/OUT:$outputExe", "/REPORT:$report"
)
foreach ($dll in @('runtime', 'heap', 'math', 'stdio', 'string', 'convert', 'time', 'environment', 'filesystem', 'locale', 'process', 'utility', 'private', 'lowio', 'core')) {
  $crinklerArgs += "/REPLACEDLL:api-ms-win-crt-$dll-l1-1-0=ucrtbase"
}
$crinklerArgs += @($objEntry, $objViewer) + $libraries
$log = Join-Path $buildDirectory 'crinkler-fast.log'
& $crinkler @crinklerArgs *> $log
if ($LASTEXITCODE -ne 0) { Get-Content $log -Tail 40; throw "Crinkler link failed ($LASTEXITCODE)" }
if (-not (Test-Path $outputExe) -or -not (Test-Path $outputMap)) { throw 'Crinkler EXE or input map was not produced' }
$partitionSizes = Select-String -Path $log -Pattern 'Uncompressed size of Code\d*:\s+(\d+)' | ForEach-Object { [int]$_.Matches[0].Groups[1].Value }
if (-not $partitionSizes -or @($partitionSizes | Where-Object { $_ -ge 65536 }).Count -gt 0) {
  throw "Crinkler Code partition exceeds 64 KB or could not be verified: $($partitionSizes -join ', ')"
}
Get-Item $outputExe, $outputMap | Select-Object Name, Length
