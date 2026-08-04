# Build LabCompass with the toolchain kept BESIDE this repo.
#
#   .\build.ps1            configure + build
#   .\build.ps1 -Clean     wipe the build dir first
#
# The toolchain and build output live one level up, outside the repo, because they are
# workspace scratch (Qt alone is ~7 GB) and none of it is fork content:
#
#   <workspace>/
#     LabCompass/   <- this repo
#     Qt/           Qt 5.15.2 mingw81_64 + Tools/mingw810_64, via aqtinstall
#     .venv/        aqtinstall + cmake 3.31.6 + ninja
#     build/
#
# To recreate the toolchain from scratch, run from <workspace>:
#   python -m venv .venv
#   .venv\Scripts\python -m pip install aqtinstall "cmake==3.31.6" ninja
#   .venv\Scripts\aqt install-qt   windows desktop 5.15.2 win64_mingw81 -m all --outputdir Qt
#   .venv\Scripts\aqt install-tool windows desktop tools_mingw qt.tools.win64_mingw810 --outputdir Qt
#
# ⚠️ CMake must be 3.x — CMake 4 rejects vendor/QHotkey's cmake_minimum_required outright.
# Nothing is installed system-wide; delete Qt/ and .venv/ to undo all of it.

param([switch]$Clean)

$ErrorActionPreference = "Stop"
$Src   = $PSScriptRoot
$Root  = Split-Path -Parent $PSScriptRoot
$Qt    = "$Root\Qt\5.15.2\mingw81_64"
$MinGW = "$Root\Qt\Tools\mingw810_64\bin"
$Venv  = "$Root\.venv\Scripts"
$Build = "$Root\build"

foreach ($p in @($Qt, $MinGW, $Venv)) {
    if (-not (Test-Path $p)) { throw "missing toolchain path: $p  (see the header of this script)" }
}

if ($Clean -and (Test-Path $Build)) { Remove-Item -Recurse -Force $Build }

$env:PATH = "$MinGW;$Qt\bin;$Venv;$env:PATH"

& "$Venv\cmake.exe" -S $Src -B $Build -G "Ninja" `
    -DCMAKE_BUILD_TYPE=Release `
    -DCMAKE_PREFIX_PATH="$Qt" `
    -DCMAKE_C_COMPILER="$MinGW\gcc.exe" `
    -DCMAKE_CXX_COMPILER="$MinGW\g++.exe"
if ($LASTEXITCODE -ne 0) { throw "configure failed" }

& "$Venv\cmake.exe" --build $Build
if ($LASTEXITCODE -ne 0) { throw "build failed" }

Write-Host "`nBuilt:" -ForegroundColor Green
Get-ChildItem $Build -Recurse -Filter *.exe |
    Where-Object { $_.FullName -notmatch "CMakeFiles" } |
    ForEach-Object { "  " + $_.FullName.Replace("$Build\", "") }
