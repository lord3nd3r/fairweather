param(
    [string]$Version = "1.2.6",
    [string]$BuildDir = "build-win"
)

$ErrorActionPreference = "Stop"
$RootDir = (Resolve-Path "$PSScriptRoot\..\..").Path
Set-Location $RootDir

cmake -S . -B $BuildDir -G Ninja -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw "cmake failed with exit code $LASTEXITCODE" }
cmake --build $BuildDir
if ($LASTEXITCODE -ne 0) { throw "cmake failed with exit code $LASTEXITCODE" }
$env:QT_QPA_PLATFORM = "offscreen"
ctest --test-dir $BuildDir --output-on-failure
if ($LASTEXITCODE -ne 0) { throw "ctest failed with exit code $LASTEXITCODE" }

$DistDir = Join-Path $BuildDir "dist"
if (Test-Path $DistDir) { Remove-Item -Recurse -Force $DistDir }
New-Item -ItemType Directory -Path $DistDir | Out-Null

Copy-Item (Join-Path $BuildDir "fairweather.exe") $DistDir
Copy-Item "README.md" $DistDir
Copy-Item "LICENSE" $DistDir
Copy-Item "android/app/src/main/assets/BZIP2-LICENSE.txt" $DistDir

windeployqt --release --no-translations (Join-Path $DistDir "fairweather.exe")
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed with exit code $LASTEXITCODE" }

$ZipPath = Join-Path $RootDir "Fairweather-$Version-windows-x64-portable.zip"
if (Test-Path $ZipPath) { Remove-Item $ZipPath }
Compress-Archive -Path "$DistDir\*" -DestinationPath $ZipPath
Write-Host "Created portable ZIP: $ZipPath"

if (Get-Command makensis -ErrorAction SilentlyContinue) {
    # Generate explicit uninstall commands from the packaged files. Never recursively
    # delete a user-selected installation directory.
    $DistRoot = (Resolve-Path $DistDir).Path
    $UninstallList = Join-Path (Split-Path $DistRoot) "uninstall-files.nsh"
    $Commands = foreach ($Item in (Get-ChildItem -LiteralPath $DistRoot -Recurse -Force | Sort-Object FullName -Descending)) {
        $Relative = $Item.FullName.Substring($DistRoot.Length + 1).Replace('$', '$$')
        $Verb = if ($Item.PSIsContainer) { 'RMDir' } else { 'Delete' }
        '{0} "$INSTDIR\{1}"' -f $Verb, $Relative
    }
    Set-Content -LiteralPath $UninstallList -Value $Commands -Encoding UTF8
    makensis "/DDIST_ROOT=$DistRoot" "/DUNINSTALL_LIST=$UninstallList" "/DAPP_VERSION=$Version" "packaging\windows\fairweather.nsi"
    if ($LASTEXITCODE -ne 0) { throw "makensis failed with exit code $LASTEXITCODE" }
    Write-Host "Created NSIS installer."
} else {
    Write-Host "makensis not found; skipped NSIS installer."
}
