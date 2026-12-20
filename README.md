# Fairweather

Fairweather (v1.0.1) is a native cross-platform desktop weather application built with C++17 and Qt 6 for **Linux**, **macOS**, and **Windows**. It uses original code, original procedural vector icons, and free public weather data sources requiring no API key.

**[Download Fairweather v1.0.1 from GitHub Releases](https://github.com/lord3nd3r/fairweather/releases/tag/v1.0.1)**, with packages for Linux, Windows, and macOS.

## Screenshots

### Overview — Current Conditions, Sun & Moon, and Hourly Forecast
![Fairweather Overview showing current conditions, sun and moon astronomy, and next 12 hours](docs/screenshots/fairweather-overview.png)

### Interactive Map — US Overview with Live Radar & Storm Trackers
![Fairweather Interactive US Map showing live IEM NEXRAD radar, WPC winter snow and ice probabilities, NWS winter and severe warnings, and SPC Day 1 outlook](docs/screenshots/fairweather-map-us.png)

### Interactive Map — Local View Centered on a Saved Location
![Fairweather Interactive Map centered on Seattle, Washington with live Pacific Northwest radar](docs/screenshots/fairweather-map-local.png)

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
- **Optional "Abuse Me" Commentary Mode**: Off by default in Preferences; when enabled, adds a weather-aware snarky commentary card on the Overview tab with a button to cycle quips.
- **Help & Update Checker**: Built-in About dialog with version info, GitHub links, and on-demand latest-release update checks via the GitHub Releases API.
- **Desktop Application Icons**: Original icons for Linux (hicolor PNG 16–512 + scalable SVG), Windows (`.ico`), and macOS (`.icns`).

## Public Data Sources

- **OpenStreetMap** (`tile.openstreetmap.org`): Base map tiles (© OpenStreetMap contributors).
- **Iowa Environmental Mesonet (IEM)** (`mesonet.agron.iastate.edu`): NEXRAD US radar tiles (current + historical loop frames) and GOES-East visible tiles.
- **RainViewer** (`api.rainviewer.com`, `tilecache.rainviewer.com`): International radar tiles outside the US.
- **Open-Meteo** (`api.open-meteo.com`, `geocoding-api.open-meteo.com`): Current conditions, forecasts, sunrise/sunset, and geocoding.
- **NOAA / NWS / NHC / SPC / WPC / NESDIS**: Severe weather alerts, hurricane tracks/cones/outlooks, SPC outlooks, WPC winter snow/ice probabilities, local Doppler radar, and GOES-19/18 satellite imagery.
- **Zippopotam.us** (`api.zippopotam.us`): Fallback US 5-digit ZIP code lookup.

## Building from Source

Instructions for compiling Fairweather and building packages for Debian/Ubuntu, Fedora/RHEL/openSUSE, Arch Linux, AppImage, macOS, and Windows are on the [Building from Source](docs/BUILDING.md) page. A Docker image is also available; see [Running Fairweather with Docker](docs/DOCKER.md).

## Security

See [SECURITY.md](SECURITY.md) for data handling details, automated security scan results, review findings, and vulnerability reporting.
