# Produce a self-contained folder you can run (or copy anywhere) without setting PATH.
#
#   .\build.ps1
#   .\package.ps1          -> <workspace>\dist\LabCompass\LabCompass.exe
#
# windeployqt copies the Qt DLLs, the platform/imageformat plugins, the QML modules and the
# MinGW runtime next to the exe. --qmldir points at the QML SOURCES because this app compiles
# its QML into a Qt resource, and windeployqt cannot scan a .qrc for imports — without it the
# app starts and shows nothing but an empty window.

param([switch]$Run)

$ErrorActionPreference = "Stop"
$Src   = $PSScriptRoot
$Root  = Split-Path -Parent $PSScriptRoot
$Qt    = "$Root\Qt\5.15.2\mingw81_64"
$Build = "$Root\build"
$Dist  = "$Root\dist\LabCompass"

if (-not (Test-Path "$Build\app\app.exe")) { throw "no build at $Build - run .\build.ps1 first" }

if (Test-Path $Dist) { Remove-Item -Recurse -Force $Dist }
New-Item -ItemType Directory -Force -Path $Dist | Out-Null

# Named LabCompass.exe rather than app.exe: this is the thing a person launches.
Copy-Item "$Build\app\app.exe" "$Dist\LabCompass.exe"
Copy-Item "$Build\logsimulator\logsimulator.exe" $Dist -ErrorAction SilentlyContinue

$env:PATH = "$Qt\bin;$env:PATH"

# ⚠️ Run windeployqt FROM Qt\bin. aqtinstall ships a bin\qt.conf containing "Prefix=..", and
# windeployqt resolves that relative path against the CURRENT DIRECTORY rather than against
# its own location — so launched from anywhere else it looks for plugins/ next to the caller
# and dies with "Unable to find the platform plugin" while qwindows.dll sits right there.
Push-Location "$Qt\bin"
try {
    & "$Qt\bin\windeployqt.exe" --release --compiler-runtime `
        --qmldir "$Src\app\resources\ui" "$Dist\LabCompass.exe"
    if ($LASTEXITCODE -ne 0) { throw "windeployqt failed" }
} finally {
    Pop-Location
}

$size = (Get-ChildItem $Dist -Recurse -File | Measure-Object -Property Length -Sum).Sum
Write-Host ("`nPackaged {0}  ({1:N0} MB)" -f $Dist, ($size / 1MB)) -ForegroundColor Green
Write-Host "Launch: $Dist\LabCompass.exe" -ForegroundColor DarkGray

if ($Run) { Start-Process "$Dist\LabCompass.exe" }
