param(
    [string]$Version = "1.1.0",
    [string]$BuildDir = "build-win"
)

$ErrorActionPreference = "Stop"
$RootDir = (Resolve-Path "$PSScriptRoot\..\..").Path
Set-Location $RootDir

cmake -S . -B $BuildDir -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build $BuildDir
$env:QT_QPA_PLATFORM = "offscreen"
ctest --test-dir $BuildDir --output-on-failure

$DistDir = Join-Path $BuildDir "dist"
if (Test-Path $DistDir) { Remove-Item -Recurse -Force $DistDir }
New-Item -ItemType Directory -Path $DistDir | Out-Null

Copy-Item (Join-Path $BuildDir "fairweather.exe") $DistDir
Copy-Item "README.md" $DistDir
Copy-Item "LICENSE" $DistDir

windeployqt --release --no-translations (Join-Path $DistDir "fairweather.exe")

$ZipPath = Join-Path $RootDir "Fairweather-$Version-windows-x64-portable.zip"
if (Test-Path $ZipPath) { Remove-Item $ZipPath }
Compress-Archive -Path "$DistDir\*" -DestinationPath $ZipPath
Write-Host "Created portable ZIP: $ZipPath"

if (Get-Command makensis -ErrorAction SilentlyContinue) {
    makensis "packaging\windows\fairweather.nsi"
    Write-Host "Created NSIS installer."
} else {
    Write-Host "makensis not found; skipped NSIS installer."
}
