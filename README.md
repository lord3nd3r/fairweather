# Fairweather

Fairweather (v0.2.0) is a native Linux desktop weather application built with C++17 and Qt 6. It uses original code, original procedural vector icons, and free public weather data sources requiring no API key.

## Features

- **Current Conditions & Hourly Strip**: Live temperature, feels-like temperature, humidity, dew point, wind speed/direction/gusts, barometric pressure, cloud cover, precipitation, UV index, and upcoming hourly cards.
- **City & US ZIP Search**: Search locations worldwide by city name or by 5-digit US ZIP code.
- **Up to 20 Saved Favorite Locations**: View all saved locations side-by-side in the **All Locations** tab and switch active locations with a click.
- **Plain-Language Multi-Day Forecast**: 7-day structured forecast table plus natural-language daily forecast summaries.
- **US & Metric Units**: Instant switching between US (°F, mph, inHg, in) and Metric (°C, km/h, hPa, mm).
- **Interactive Zoomable Weather Map & Storm Trackers**:
  - Mouse-wheel zoom, click-and-drag pan, double-click zoom, and `+` / `−` / Center / US Overview controls.
  - **Base Map**: OpenStreetMap tiles with local disk cache (`~/.cache/fairweather/tiles`) and attribution.
  - **Live & Animated Radar**: Iowa Environmental Mesonet (IEM) NEXRAD Web Mercator tiles (`nexrad-n0q-900913`) with 7-frame animated loop (past 50 minutes to live), plus RainViewer radar tiles for locations outside the US.
  - **Satellite Overlay**: Toggleable IEM GOES-East Visible 1km Web Mercator satellite tiles, plus static high-resolution GOES-19 5000×3000 GeoColor imagery in the Static & Loop Imagery sub-tab.
  - **Hurricane & Tropical Tracker (NHC)**: Active storms (`CurrentStorms.json`), forecast tracks, cones of uncertainty, watches/warnings, and 7-day tropical weather outlooks from NOAA National Hurricane Center.
  - **Tornado & Severe Storm Tracker (SPC/NWS)**: Storm Prediction Center Day 1 Categorical and Tornado Probability outlooks plus active NWS Tornado, Severe Thunderstorm, Flash Flood, and Extreme Wind watch/warning polygons.
  - **Ice Storm & Winter Weather Tracker (WPC/NWS)**: Weather Prediction Center Day 1 snow (≥4 in) and ice (>0.25 in) accumulation probabilities plus active NWS Ice Storm, Winter Storm, Blizzard, Freezing Rain, and Winter Weather polygons.
  - **Click-to-Inspect**: Click any warning polygon, outlook area, or storm marker on the map to read its details.
- **Static & Loop Imagery**: Preserves NOAA local Doppler radar (static & animated loops), CONUS radar, GOES-19 GeoColor (1250×750 & 5000×3000) & IR, and GOES-18 GeoColor.
- **System Tray Integration**: Dynamically rendered tray icon with condition art and live temperature badge, rich tooltip, quick location switcher, and close-to-tray support.
- **US Weather Warnings & Advisories**: Active NWS alerts (`api.weather.gov`) with alert banner, details tab, and desktop notifications.
- **Sun & Moon Astronomy**: Sunrise, sunset, daylight length, and calculated moon phase with rendered lunar disc.
- **Daily Weather Logs**: Automatically saves observations to `~/.local/share/fairweather/logs/YYYY-MM-DD.csv`.
- **Desktop Start Menu Icon**: Original hicolor PNG icons (16×16 through 256×256) and scalable SVG bundled in the `.deb` package.

## Public Data Sources

- **OpenStreetMap** (`tile.openstreetmap.org`): Base map tiles (© OpenStreetMap contributors).
- **Iowa Environmental Mesonet (IEM)** (`mesonet.agron.iastate.edu`): NEXRAD US radar tiles (current + historical loop frames) and GOES-East visible tiles.
- **RainViewer** (`api.rainviewer.com`, `tilecache.rainviewer.com`): International radar tiles outside the US.
- **Open-Meteo** (`api.open-meteo.com`, `geocoding-api.open-meteo.com`): Current conditions, forecasts, sunrise/sunset, and geocoding.
- **NOAA / NWS / NHC / SPC / WPC / NESDIS** (`api.weather.gov`, `radar.weather.gov`, `nhc.noaa.gov`, `spc.noaa.gov`, `mapservices.weather.noaa.gov`, `cdn.star.nesdis.noaa.gov`): Alerts, hurricane tracks/cones/outlooks, severe outlooks, winter snow/ice probabilities, local radar, and GOES-19/18 satellite imagery.
- **Zippopotam.us** (`api.zippopotam.us`): Fallback US 5-digit ZIP code lookup.

## Build & Run (Ubuntu / Debian)

```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/fairweather
```

## Build `.deb` Package

```bash
./packaging/build-deb.sh
sudo apt install ./fairweather_0.2.0_amd64.deb
```
