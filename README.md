# Fairweather

[![Donate - Cash App](https://img.shields.io/badge/Donate-Cash%20App-00d632?style=for-the-badge&logo=cashapp&logoColor=white)](https://3nd3r.net/cashapp) [![Donate - Venmo](https://img.shields.io/badge/Donate-Venmo-008cff?style=for-the-badge&logo=venmo&logoColor=white)](https://3nd3r.net/venmo) [![Donate - BTC](https://img.shields.io/badge/Donate-BTC-f7931a?style=for-the-badge&logo=bitcoin&logoColor=white)](https://3nd3r.net/btc)

Fairweather (v1.2.5) is a native cross-platform desktop weather application built with C++17 and Qt 6 for **Linux**, **macOS**, and **Windows**. It uses original code, original procedural vector icons, and free public weather data sources requiring no API key.

**[Download the latest published Fairweather build from GitHub Releases](https://github.com/lord3nd3r/fairweather/releases/latest)**, with packages for Linux, Windows, and macOS, plus the Android APK.

## Radar in 1.2.5

- Leave **Auto** selected and zoom into a storm. At zoom 9 the map looks for Local HD at the center of the view. Zoom out to 7 to return to regional radar. Panning picks a closer station when it is at least 15 km closer, keeping the previous image until the replacement loads. Auto tries up to three sites within 245 km and skips scans older than 30 minutes. If all fail, it returns to regional coverage. Choose a fixed source to avoid automatic downloads. Futurecast stays selected at every zoom.
- **Adaptive smoothing** uses nearby radar gates with similar readings. Turn it off to see the unfiltered projection. The 2048 × 2048 image covers approximately 512 km, or about 250 m per pixel near the station. Actual radar detail varies with range. Zooming further magnifies the available observations.
- Choose **Local HD** near a US station to see the lowest available sweep from the closest NEXRAD site within 245 km. Switch between reflectivity, radial velocity, correlation coefficient and differential reflectivity. The timeline covers up to two hours of completed [NOAA Level II scans](https://registry.opendata.aws/noaa-nexrad/). Scans can lag and use several megabytes per frame. Check the observation age and use the mosaic if a site is unavailable.
- **Futurecast** shows six hourly precipitation-rate forecasts from [Environment and Climate Change Canada](https://geo.weather.gc.ca/geomet), starting at the next whole UTC hour. The 15 km model grid gives a regional outlook. Use observed radar for current storm detail.
- Adjust playback, opacity and basemap. Local HD includes palette, smoothing and weak-return controls. NASA IMERG is a coarse satellite estimate. Stacking it with radar requires opting in.

The [iPhone and iPad preview](docs/BUILDING.md#ios-preview) includes weather, location search, favorites, US alerts and the mobile radar.

See the [changelog](CHANGELOG.md) for what changed in each release.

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
  - **Live & Animated Regional Radar**: Automatic regional radar selection plus a manual Radar source switcher supporting US IEM NEXRAD (`nexrad-n0q-900913`, 7-frame animated loop), Canada ECCC GeoMet WMS (`RADAR_1KM_RRAI`), Germany DWD Radar WMS (`dwd:Niederschlagsradar`), and global RainViewer fallback.
  - **Satellite & Global Overlays**: Toggleable IEM GOES-East Visible 1km tiles, NASA GIBS geostationary Infrared Clouds (GOES-East / GOES-West / Himawari), NASA GIBS Precipitation Rate (IMERG), NASA GIBS Snow Cover (MODIS), and NOAA SWPC Aurora Oval (OVATION Prime).
  - **Natural Hazards & Alert Areas**: Clickable NASA EONET open natural events (wildfires, volcanoes, severe storms) and USGS Earthquake markers, plus toggleable regional alert polygons.
  - **Hurricane & Tropical Tracker (NHC)**: Active storms (`CurrentStorms.json`), forecast tracks, cones of uncertainty, watches/warnings, and 7-day tropical weather outlooks.
  - **Tornado & Severe Storm Tracker (SPC/NWS)**: Storm Prediction Center Day 1 Categorical & Tornado Probability outlooks plus active NWS Tornado, Severe Thunderstorm, Flash Flood, and Extreme Wind polygons.
  - **Ice Storm & Winter Weather Tracker (WPC/NWS)**: Weather Prediction Center Day 1 snow (≥4 in) and ice (>0.25 in) accumulation probabilities plus active NWS Ice Storm, Winter Storm, Blizzard, Freezing Rain, and Winter Weather polygons.
  - **Click-to-Inspect**: Click any warning polygon, outlook area, or storm marker on the map to view details.
- **System Tray Integration**: Dynamically rendered tray icon with condition art and live temperature badge, rich tooltip, quick location switcher, and close-to-tray support.
- **Regional Weather Warnings & Advisories (US, Canada, Germany)**: Active alerts from NOAA/NWS (`api.weather.gov`), Environment and Climate Change Canada (`api.weather.gc.ca`), and Deutscher Wetterdienst (`maps.dwd.de`) with alert banner, details tab, map polygons, and desktop notifications.
- **Extras Tab (Air Quality & Marine)**: Live US & European AQI, PM2.5, PM10, Ozone, NO₂, SO₂, CO, UV index, and dust via Open-Meteo Air Quality, plus wave height/period/direction, swell, and sea surface temperature via Open-Meteo Marine (gracefully noting inland locations).
- **Space Tab (Mars Weather, The Moon, & Space Weather)**: Historical Mars weather from NASA's InSight lander (`api.nasa.gov`, with optional personal NASA API key in Preferences), an expanded lunar card (phase, illumination, age, waxing/waning, and next New/Full Moon dates), and current NOAA SWPC Planetary K-index geomagnetic status.
- **Sun & Moon Astronomy**: Sunrise, sunset, daylight length, and calculated moon phase with rendered lunar disc.
- **Daily Weather Logs**: Automatically saves observations to daily CSV files.
- **Optional "Abuse Me" Commentary Mode**: Off by default in Preferences; when enabled, adds a weather-aware snarky commentary card on the Overview tab with a button to cycle quips.
- **Help & Update Checker**: Built-in About dialog with version info, GitHub links, and on-demand latest-release update checks via the GitHub Releases API.
- **Desktop Application Icons**: Original icons for Linux (hicolor PNG 16–512 + scalable SVG), Windows (`.ico`), and macOS (`.icns`).

## Android App

Fairweather includes a native Android app (Kotlin + Jetpack Compose + Material 3) under [`android/`](android/) with current conditions, 24-hour temperature & precipitation chart, sunrise/sunset daylight arc, 7-day forecast, interactive Leaflet radar & satellite overlays, Air Quality & Marine conditions, NOAA SWPC Kp space weather & lunar phase, GPS current location, optional **Abuse Me** commentary, and in-app GitHub release update checks.

On the Radar tab, tap Refresh to reload radar frames. The time shown for RainViewer uses the phone’s clock zone. The US NEXRAD fallback uses relative frame times. Snow cover and other NASA layers show the latest imagery available from each provider, which can be older than the radar. The map’s Alerts layer shows US NWS polygons.

### Direct APK Install
1. Download `fairweather-<version>-android.apk` from the [GitHub Releases](https://github.com/lord3nd3r/fairweather/releases) page on your Android phone (Android 8.0+ / API 26+).
2. Open the downloaded `.apk` and allow installs from your browser/file manager if prompted.

### Building Locally
```bash
cd android
./gradlew testDebugUnitTest assembleDebug
```
To sign a release APK locally (or configure persistent upgrade signing in GitHub Actions), set `ANDROID_KEYSTORE_PATH`, `ANDROID_KEYSTORE_PASSWORD`, `ANDROID_KEY_ALIAS`, and `ANDROID_KEY_PASSWORD` (or `ANDROID_KEYSTORE_BASE64` plus the three values as repository secrets) and run `./gradlew assembleRelease`.

## Public Data Sources

- **Esri Canvas** (`services.arcgisonline.com`) supplies the Android basemap and place labels.
- **OpenStreetMap** (`tile.openstreetmap.org`): Base map tiles (© OpenStreetMap contributors).
- **Iowa Environmental Mesonet (IEM)** (`mesonet.agron.iastate.edu`): NEXRAD US radar tiles (current + historical loop frames) and GOES-East visible tiles.
- **RainViewer** (`api.rainviewer.com`, `tilecache.rainviewer.com`): Primary radar on Android and global radar on desktop.
- **Open-Meteo** (`api.open-meteo.com`, `geocoding-api.open-meteo.com`, `air-quality-api.open-meteo.com`, `marine-api.open-meteo.com`): Current conditions, forecasts, geocoding, air quality, and marine conditions.
- **NOAA / NWS / NHC / SPC / WPC / NESDIS / SWPC** (`api.weather.gov`, `services.swpc.noaa.gov`, etc.): US severe weather alerts, hurricane tracks/cones/outlooks, SPC outlooks, WPC winter probabilities, GOES-19/18 satellite imagery, Planetary K-index, and OVATION Aurora Oval.
- **Environment and Climate Change Canada (ECCC)** (`api.weather.gc.ca`, `geo.weather.gc.ca`): Canadian weather alerts and GeoMet WMS precipitation radar.
- **Deutscher Wetterdienst (DWD)** (`maps.dwd.de`): German weather warnings (WFS) and precipitation radar (WMS).
- **NASA** (`gibs.earthdata.nasa.gov`, `eonet.gsfc.nasa.gov`, `api.nasa.gov`): GIBS IR cloud/precipitation/snow map tiles, EONET natural hazard events, and InSight Mars Weather archive.
- **USGS** (`earthquake.usgs.gov`): Recent earthquake GeoJSON feed for the map Hazards layer.
- **Zippopotam.us** (`api.zippopotam.us`): Fallback US 5-digit ZIP code lookup.

## Building from Source

Instructions for compiling Fairweather and building packages for Debian/Ubuntu, Fedora/RHEL/openSUSE, Arch Linux, AppImage, macOS, and Windows are on the [Building from Source](docs/BUILDING.md) page. A Docker image is also available; see [Running Fairweather with Docker](docs/DOCKER.md).

## Security

See [SECURITY.md](SECURITY.md) for data handling details, automated security scan results, review findings, and vulnerability reporting.
