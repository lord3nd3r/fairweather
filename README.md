# Fairweather

Fairweather (v0.2.0) is a native cross-platform desktop weather application built with C++17 and Qt 6 for **Linux**, **macOS**, and **Windows**. It uses original code, original procedural vector icons, and free public weather data sources requiring no API key.

**[Download Fairweather v0.2.0 from GitHub Releases](https://github.com/lord3nd3r/fairweather/releases/tag/v0.2.0)**, with packages for Linux, Windows, and macOS.

## Screenshots

### Overview — Current Conditions, Sun & Moon, and Hourly Forecast
![Fairweather Overview showing current conditions, sun and moon astronomy, and next 12 hours](docs/screenshots/fairweather-overview.png)

### Interactive Map — US Overview with Live Radar & Storm Trackers
![Fairweather Interactive US Map showing live IEM NEXRAD radar, WPC winter snow and ice probabilities, NWS winter and severe warnings, and SPC Day 1 outlook](docs/screenshots/fairweather-map-us.png)

### Interactive Map — Local View Centered on a Saved Location
![Fairweather Interactive Map centered on Lynn Haven, Florida with live Gulf radar](docs/screenshots/fairweather-map-local.png)

## Features

- **Current Conditions & Hourly Strip**: Live temperature, feels-like temperature, humidity, dew point, wind speed/direction/gusts, barometric pressure, cloud cover, precipitation, UV index, and upcoming hourly cards.
- **City & US ZIP Search**: Search locations worldwide by city name or 5-digit US ZIP code.
- **Up to 20 Saved Favorite Locations**: View all saved locations side-by-side in the **All Locations** tab and switch active locations with a click.
- **Plain-Language Multi-Day Forecast**: 7-day structured forecast table plus natural-language daily forecast summaries.
- **US & Metric Units**: Instant switching between US (°F, mph, inHg, in) and Metric (°C, km/h, hPa, mm).
- **Interactive Zoomable Weather Map & Storm Trackers**:
  - Mouse-wheel zoom, click-and-drag pan, double-click zoom, and `+` / `−` / Center / US Overview controls.
  - **Base Map**: OpenStreetMap tiles with local disk cache and attribution.
  - **Live & Animated Radar**: Iowa Environmental Mesonet (IEM) NEXRAD Web Mercator tiles (`nexrad-n0q-900913`) with a 7-frame animated loop (past 50 minutes to live), plus RainViewer radar tiles for locations outside the US.
  - **Satellite Overlay**: Toggleable IEM GOES-East Visible 1km Web Mercator tiles on the map, plus GOES-19 5000×3000 GeoColor High-Res in the Static & Loop Imagery sub-tab.
  - **Hurricane & Tropical Tracker (NHC)**: Active storms (`CurrentStorms.json`), forecast tracks, cones of uncertainty, watches/warnings, and 7-day tropical weather outlooks.
  - **Tornado & Severe Storm Tracker (SPC/NWS)**: Storm Prediction Center Day 1 Categorical & Tornado Probability outlooks plus active NWS Tornado, Severe Thunderstorm, Flash Flood, and Extreme Wind polygons.
  - **Ice Storm & Winter Weather Tracker (WPC/NWS)**: Weather Prediction Center Day 1 snow (≥4 in) and ice (>0.25 in) accumulation probabilities plus active NWS Ice Storm, Winter Storm, Blizzard, Freezing Rain, and Winter Weather polygons.
  - **Click-to-Inspect**: Click any warning polygon, outlook area, or storm marker on the map to view details.
- **System Tray Integration**: Dynamically rendered tray icon with condition art and live temperature badge, rich tooltip, quick location switcher, and close-to-tray support.
- **US Weather Warnings & Advisories**: Active NWS alerts (`api.weather.gov`) with alert banner, details tab, and desktop notifications.
- **Sun & Moon Astronomy**: Sunrise, sunset, daylight length, and calculated moon phase with rendered lunar disc.
- **Daily Weather Logs**: Automatically saves observations to daily CSV files.
- **Desktop Application Icons**: Original icons for Linux (hicolor PNG 16–512 + scalable SVG), Windows (`.ico`), and macOS (`.icns`).

## Public Data Sources

- **OpenStreetMap** (`tile.openstreetmap.org`): Base map tiles (© OpenStreetMap contributors).
- **Iowa Environmental Mesonet (IEM)** (`mesonet.agron.iastate.edu`): NEXRAD US radar tiles (current + historical loop frames) and GOES-East visible tiles.
- **RainViewer** (`api.rainviewer.com`, `tilecache.rainviewer.com`): International radar tiles outside the US.
- **Open-Meteo** (`api.open-meteo.com`, `geocoding-api.open-meteo.com`): Current conditions, forecasts, sunrise/sunset, and geocoding.
- **NOAA / NWS / NHC / SPC / WPC / NESDIS**: Severe weather alerts, hurricane tracks/cones/outlooks, SPC outlooks, WPC winter snow/ice probabilities, local Doppler radar, and GOES-19/18 satellite imagery.
- **Zippopotam.us** (`api.zippopotam.us`): Fallback US 5-digit ZIP code lookup.

---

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
sudo apt install ./fairweather_0.2.0_amd64.deb
```

Or install a user-level launcher & icons into `~/.local/share` without `sudo`:

```bash
./packaging/install-user-desktop.sh
```

### Linux — Fedora / RHEL / openSUSE (`.rpm`)

```bash
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel rpm-build
./packaging/rpm/build-rpm.sh
sudo dnf install ./fairweather-0.2.0-1.*.rpm
```

### Linux — Arch Linux (`PKGBUILD`)

```bash
sudo pacman -S base-devel cmake ninja qt6-base
./packaging/build-source-tarball.sh
cp fairweather-0.2.0-src.tar.gz packaging/arch/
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

This builds `build-macos/Fairweather.app` (with `data/fairweather.icns`) and creates `Fairweather-0.2.0-macos-<arch>.dmg`.

### Windows (Portable `.zip` & NSIS Installer)

Install Visual Studio (C++ workload), CMake, Ninja, Qt 6 (with `windeployqt` on `PATH`), and optionally NSIS (`makensis`), then run from a Visual Studio Developer PowerShell:

```powershell
.\packaging\windows\build-windows.ps1
```

This compiles `fairweather.exe` (with `data/fairweather.ico` embedded), runs tests, bundles Qt runtime DLLs via `windeployqt`, creates `Fairweather-0.2.0-windows-x64-portable.zip`, and (if NSIS is installed) builds `Fairweather-0.2.0-windows-x64-setup.exe`.

### Automated GitHub Actions Releases

- `.github/workflows/ci.yml` builds and runs `ctest` on Linux, Windows, and macOS on pushes and pull requests.
- `.github/workflows/release.yml` builds release artifacts for Linux (`.deb`, `.rpm`, `.AppImage`, source `.tar.gz`), Windows (portable `.zip` & NSIS installer `.exe`), and macOS (`.dmg`), generates `SHA256SUMS.txt`, and attaches them to a GitHub Release when a version tag (e.g. `git tag v0.2.0 && git push origin v0.2.0`) is pushed.
