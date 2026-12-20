# Fairweather

Fairweather is a native Linux desktop weather application built with C++17 and Qt 6. It uses original code, original procedural vector icons, and free public weather data sources requiring no API key.

## Features

- **Current Conditions**: Live temperature, feels-like temperature, humidity, dew point, wind speed/direction/gusts, barometric pressure, cloud cover, precipitation, and UV index.
- **City & US ZIP Search**: Search locations worldwide by city name or by 5-digit US ZIP code.
- **Up to 20 Saved Favorite Locations**: View all saved locations side-by-side in the **All Locations** tab and switch active locations with a click.
- **Plain-Language Multi-Day Forecast**: 7-day structured forecast table plus natural-language daily forecast summaries and a next-12-hours strip.
- **US & Metric Units**: Instant switching between US (°F, mph, inHg, in) and Metric (°C, km/h, hPa, mm).
- **Radar & Satellite Viewer**: View NOAA National Weather Service local Doppler radar (static & animated loops for US locations), CONUS national radar (static & animated loops), and NOAA NESDIS GOES-19 / GOES-18 GeoColor & Infrared satellite imagery, with manual refresh.
- **System Tray Integration**: Dynamically rendered tray icon showing current condition artwork and temperature badge, rich multi-line tooltip, quick location switcher, and close-to-tray support.
- **Automatic & Manual Refresh**: Configurable auto-refresh timer plus manual refresh (F5).
- **US Weather Warnings & Advisories**: Active watches, warnings, and advisories from the National Weather Service (api.weather.gov), with an alert banner, full details tab, and desktop notifications.
- **Sun & Moon Astronomy**: Sunrise, sunset, daylight length, and calculated moon phase with rendered lunar disc, illumination percentage, lunar age, and days until full/new moon.
- **Daily Weather Logs**: Automatically saves weather observations to daily CSV files in `~/.local/share/fairweather/logs/YYYY-MM-DD.csv`, viewable inside the app.
- **Persistent Settings & Themes**: Configuration persists in `~/.config/fairweather/settings.json`, with three built-in themes (Clear Sky Light, Midnight Slate Dark, Classic Desktop).

## Public Data Sources

- **Open-Meteo** (api.open-meteo.com, geocoding-api.open-meteo.com): Current conditions, hourly/daily forecasts, sunrise/sunset, and location geocoding.
- **NOAA / National Weather Service** (api.weather.gov, radar.weather.gov): US severe weather watches, warnings, and advisories; local Doppler radar station discovery and radar imagery.
- **NOAA NESDIS** (cdn.star.nesdis.noaa.gov): GOES-19 East and GOES-18 West GeoColor & Infrared satellite imagery.
- **Zippopotam.us** (api.zippopotam.us): Fallback US 5-digit ZIP code lookup.

## Build & Run (Ubuntu / Debian)

### Dependencies

```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev
```

### Compile & Test

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

### Run

```bash
./build/fairweather
```

Optional CLI flags:
- `--minimized` / `-m`: Start minimized to the system tray.
- `--version`: Print version and exit.

## Build a `.deb` Package

```bash
./packaging/build-deb.sh
```

This produces `fairweather_0.1.0_amd64.deb` in the project root, which can be installed with:

```bash
sudo apt install ./fairweather_0.1.0_amd64.deb
```
