# Building Fairweather from Source

[Back to the Fairweather README](../README.md)

## Building & Packaging by Platform

### Linux — Debian / Ubuntu (`.deb`)

```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
./build/fairweather
```

Build a `.deb` package:

```bash
./packaging/build-deb.sh
sudo apt install ./fairweather_1.1.1_amd64.deb
```

Or install a user-level launcher & icons into `~/.local/share` without `sudo`:

```bash
./packaging/install-user-desktop.sh
```

### Linux — Fedora / RHEL / openSUSE (`.rpm`)

```bash
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel rpm-build
./packaging/rpm/build-rpm.sh
sudo dnf install ./fairweather-1.1.1-1.*.rpm
```

### Linux — Arch Linux (`PKGBUILD`)

```bash
sudo pacman -S base-devel cmake ninja qt6-base
./packaging/build-source-tarball.sh
cp fairweather-1.1.1-src.tar.gz packaging/arch/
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

This builds `build-macos/Fairweather.app` (with `data/fairweather.icns`) and creates `Fairweather-1.1.1-macos-<arch>.dmg`.

### Windows (Portable `.zip` & NSIS Installer)

Install Visual Studio (C++ workload), CMake, Ninja, Qt 6 (with `windeployqt` on `PATH`), and optionally NSIS (`makensis`), then run from a Visual Studio Developer PowerShell:

```powershell
.\packaging\windows\build-windows.ps1
```

This compiles `fairweather.exe` (with `data/fairweather.ico` embedded), runs tests, bundles Qt runtime DLLs via `windeployqt`, creates `Fairweather-1.1.1-windows-x64-portable.zip`, and (if NSIS is installed) builds `Fairweather-1.1.1-windows-x64-setup.exe`.

### Docker

Build the container image and run it on an X11 or Wayland desktop as described on the [Running Fairweather with Docker](DOCKER.md) page:

```bash
docker build -t fairweather:local .
```

### Automated GitHub Actions Releases

- `.github/workflows/ci.yml` builds and runs `ctest` on Linux, Windows, and macOS, and builds the Docker image, on pushes and pull requests.
- `.github/workflows/release.yml` builds release artifacts for Linux (`.deb`, `.rpm`, `.AppImage`, source `.tar.gz`), Windows (portable `.zip` & NSIS installer `.exe`), and macOS (`.dmg`), builds and publishes the Docker image to `ghcr.io/lord3nd3r/fairweather` and saves it as a `.tar.gz` image archive, generates `SHA256SUMS.txt`, and attaches them to a GitHub Release when a version tag (e.g. `git tag v1.1.1 && git push origin v1.1.1`) is pushed.
