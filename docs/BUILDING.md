# Building Fairweather from Source

[Back to the Fairweather README](../README.md)

## Building & Packaging by Platform

### Linux — Debian / Ubuntu (`.deb`)

```bash
sudo apt install build-essential cmake ninja-build libbz2-dev libqt6opengl6-dev qt6-base-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
./build/fairweather
```

Build a `.deb` package:

```bash
./packaging/build-deb.sh
sudo apt install ./fairweather_1.2.6_amd64.deb
```

Or install a user-level launcher & icons into `~/.local/share` without `sudo`:

```bash
./packaging/install-user-desktop.sh
```

### Linux — Fedora / RHEL / openSUSE (`.rpm`)

```bash
sudo dnf install bzip2-devel gcc-c++ cmake ninja-build qt6-qtbase-devel rpm-build
./packaging/rpm/build-rpm.sh
sudo dnf install ./fairweather-1.2.6-1.*.rpm
```

### Linux — Arch Linux (`PKGBUILD`)

```bash
sudo pacman -S bzip2 base-devel cmake ninja qt6-base
./packaging/build-source-tarball.sh
cp fairweather-1.2.6-src.tar.gz packaging/arch/
cd packaging/arch && makepkg -si
```

### Linux — Universal AppImage

Requires `linuxdeploy` and `linuxdeploy-plugin-qt` on your `PATH`:

```bash
./packaging/appimage/build-appimage.sh
```

### macOS (`.app` & `.dmg`)

Install Qt 6 (via Homebrew `brew install qt cmake ninja` or the Qt online installer), ensure `macdeployqt` is on `PATH`, then run:

```bash
./packaging/macos/build-macos.sh
```

This builds `build-macos/Fairweather.app` (with `data/fairweather.icns`) and creates `Fairweather-1.2.6-macos-<arch>.dmg`.

### Android

Use JDK 17 and Android SDK Platform 35. From the repository root, run the Gradle wrapper to build a debug APK with its own application ID.

```bash
cd android
./gradlew testDebugUnitTest assembleDebug
```

The APK is in `android/app/build/outputs/apk/debug/`. To test the bundled map without contacting weather services, run the following from the repository root with Python 3.10+ and Google Chrome installed.

```bash
python3 -m pip install playwright
python3 tests/radar_smoke.py
```

The browser test covers provider outages, fallback, switching countries, frame controls, snow imagery requests and alert polygons. Check rendering on a physical Android device as well, since WebView and desktop Chrome can composite the map differently.

### Windows (Portable `.zip` & NSIS Installer)

Install Visual Studio (C++ workload), CMake, Ninja, Qt 6 (with `windeployqt` on `PATH`), and optionally NSIS (`makensis`), then run from a Visual Studio Developer PowerShell:

```powershell
.\packaging\windows\build-windows.ps1
```

This compiles `fairweather.exe` (with `data/fairweather.ico` embedded), runs tests, bundles Qt runtime DLLs via `windeployqt`, creates `Fairweather-1.2.6-windows-x64-portable.zip`, and (if NSIS is installed) builds `Fairweather-1.2.6-windows-x64-setup.exe`.

### Docker

Build the container image and run it on an X11 or Wayland desktop as described on the [Running Fairweather with Docker](DOCKER.md) page:

```bash
docker build -t fairweather:local .
```

### Automated GitHub Actions Releases

- `.github/workflows/ci.yml` builds and runs `ctest` on Linux, Windows, and macOS, checks Windows packaging, runs Android tests, builds a debug APK and builds the Docker image on pushes to `main` and `fix/**` and on pull requests targeting `main`.
- `.github/workflows/release.yml` builds release artifacts for Linux (`.deb`, `.rpm`, `.AppImage`, source `.tar.gz`), Windows (portable `.zip` & NSIS installer `.exe`), and macOS (`.dmg`), builds and publishes the Docker image to `ghcr.io/lord3nd3r/fairweather` and saves it as a `.tar.gz` image archive, generates `SHA256SUMS.txt`, and attaches them to a GitHub Release when a version tag (e.g. `git tag v1.2.6 && git push origin v1.2.6`) is pushed.

## iOS preview

On macOS with Xcode and an iOS 17 or newer simulator installed, run from the repository root.

```sh
brew install xcodegen
cd ios
xcodegen generate
open Fairweather.xcodeproj
```

Select Fairweather and an iPhone or iPad simulator, then Run. For a physical device, select your Apple development team in Signing & Capabilities and use an available bundle identifier. CI produces a simulator application only. The project uses shared sources in `src/radar` and the map assets in `android/app/src/main/assets`.

## Android radar tests

Install NDK 27.2.12479018 and CMake 3.22.1 via Android Studio. From `android/`, run `./gradlew testDebugUnitTest assembleDebug`. With an emulator or device connected run `./gradlew connectedDebugAndroidTest`. To regenerate the synthetic decoder fixture, run `python3 tests/generate_radar_fixture.py` from the repository root.

## Desktop map rendering

Qt OpenGL Widgets enables accelerated map drawing when a graphics context is available. Set `FAIRWEATHER_SOFTWARE_MAP=1` before launching to use the raster painter. Offscreen tests use the raster painter automatically.
