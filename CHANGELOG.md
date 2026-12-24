# Changelog

All notable changes to Fairweather are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project uses [Semantic Versioning](https://semver.org/).

## [1.2.6](https://github.com/lord3nd3r/fairweather/releases/tag/v1.2.6) - 2026-12-23

### Fixed

- Expanded dropdowns, context menus and the system tray menu now use matching background and text colors in Midnight Slate and Clear Sky. Menu items are readable before and after highlighting.

## [1.2.5](https://github.com/lord3nd3r/fairweather/releases/tag/v1.2.5) - 2026-12-23

- Switch Auto to Local HD on zoom, follow the map center, and fall back to regional coverage when nearby scans are stale or missing.
- Add edge-aware radar smoothing, station transitions, OpenGL map drawing on supported desktops and composited mobile radar layers.
- Add Local HD NEXRAD Level II radar with four products, scan age, playback controls and dark maps.
- Add six hours of hourly GDPS Futurecast and prevent accidental overlap with satellite precipitation.
- Improve Android radar mode changes and add native decoder and WebView regression tests.
- Add an iOS 17 preview with forecasts, saved locations, alerts and radar.

## [1.2.4](https://github.com/lord3nd3r/fairweather/releases/tag/v1.2.4) - 2026-12-23

### Fixed

- **Table row colors:** Set explicit alternating row, selection, and corner button colors for the Midnight Slate (dark) and Clear Sky (light) themes, so the 7-day forecast, All Locations, and Mars tables no longer inherit the OS palette. This fixes every other row showing light text on a white background in dark mode.
- **Stale radar tiles:** Live radar and overlay tiles kept in memory now expire after 5 minutes, and a 5-minute timer repaints the map so expired tiles are fetched again. The OpenStreetMap disk cache is not affected. Stale tiles stay visible until their replacement loads.
- **Radar refresh:** The top Refresh button and the automatic refresh now clear the overlay tile caches and refresh the RainViewer radar metadata, so the radar updates without using Refresh Map & Trackers.
- **Radar tile retries:** Tile fetches that fail with a transient error are retried up to 2 times with backoff (1.5 and 3 seconds). HTTP 4xx responses are not retried until the next refresh.

## [1.2.3](https://github.com/lord3nd3r/fairweather/releases/tag/v1.2.3) - 2026-12-21

### Fixed

- **Android radar basemap:** Replaced the Carto basemap, which started requiring an API key and showed "API KEY REQUIRED" tiles, with Esri World Dark Gray (dark theme) and Esri World Light Gray (light theme), including Esri's place labels. If Esri tiles fail to load, the map falls back to OpenStreetMap (darkened in the dark theme).
- **Android radar and overlays:** Disabled Leaflet's `plus-lighter` tile blending, which could hide semi-transparent radar, cloud, and precipitation tiles in Android WebView, and put the basemap, labels, weather tiles, and alert polygons in dedicated stacking layers so overlays draw above the basemap.
- **Android radar source:** RainViewer is now the default radar everywhere, covering the US and Canada. US locations fall back to IEM NEXRAD when RainViewer tiles fail or time out.
- **Android alerts overlay:** The Alerts layer now loads active US NWS alerts and draws alert polygons in the visible map area, including zone-based alerts that have no geometry of their own, instead of checking only the selected point.
- **Android NASA layers:** IR Clouds, IMERG Precipitation, and Snow Cover now request the latest available imagery (`default`) instead of a fixed date from the previous day.
- **Android radar recovery:** Radar now reports success only when tiles actually load, shows one frame at a time, and recovers after provider outages.
- **Desktop forecast hours:** Open-Meteo timestamps are now read in the selected city's own time zone, so the hourly forecast starts at the right hour for cities in other time zones.
- **Desktop hourly strip:** The Next 12 Hours strip now shows all 12 hours (previously 8) and scrolls horizontally.
- **Desktop snow cover:** The Snow Cover map layer uses NASA GIBS's latest imagery and the correct zoom level (8).
- **Desktop stale data:** Late responses for removed locations, and imagery for a radar source that is no longer selected, are now ignored. Switching locations clears the previous IR cloud overlay, and removed locations drop their cached air quality and marine data.
- **Desktop alerts:** The Alerts tab now shows "Checking for alerts…" while loading and the error message when an alert request fails, instead of reporting no active alerts.
- **Start minimized:** Using `--minimized` or the start-minimized setting on a desktop without a system tray no longer hides the window.

### Changed

- **Android Refresh:** On the Radar tab, Refresh now reloads the radar frames. Radar controls stay disabled until the map has loaded.
- **Android refresh failures:** A failed forecast refresh keeps the previous forecast and shows a "Showing previous forecast" banner. A failed alerts refresh shows "Weather alerts unavailable. Try refreshing."
- **Android location switching:** Switching locations cancels outdated GPS, search, and refresh requests, so results for a previous location can't overwrite the current one. Denying location permission now shows a message.
- **Windows uninstaller:** Uninstalling now removes only the files that were installed, and the installer no longer hardcodes version 1.2.2.

### Security

- **Android update check:** Only valid Fairweather releases are accepted; drafts, prereleases, and APK or release links outside `github.com/lord3nd3r/fairweather/releases` are rejected.
- **Android network requests:** Requests time out after 25 seconds, and response size limits are checked while streaming.
- **Saved locations:** Android and desktop skip saved locations with missing or out-of-range coordinates, and Android rejects search results with invalid coordinates.
- **Android NASA API key:** The NASA API key field in Settings is now masked.

## [1.2.2](https://github.com/lord3nd3r/fairweather/releases/tag/v1.2.2) - 2026-12-21

### Fixed

- **Android radar map area:** Fixed the radar map area staying blank while the timeline kept playing. The map WebView is now explicitly sized to fill the Radar tab, the map is pinned to the full screen, and wide-viewport scaling is turned off.
- **Android map controls:** Moved the Leaflet attribution and controls above the timeline bar at the bottom of the map.
- **Android map sizing:** Stopped re-measuring the map on every radar frame tick, and re-measure it when the WebView is resized or the app resumes.

### Changed

- Added `FairweatherRadar` logging for WebView load, HTTP, SSL, and JavaScript errors on the radar map.

## [1.2.1](https://github.com/lord3nd3r/fairweather/releases/tag/v1.2.1) - 2026-12-21

### Fixed

- **Android radar map:** Kept the radar map's JavaScript bridge intact in optimized (R8) release builds, so the radar timeline works.
- **Android Leaflet:** Leaflet is now bundled in the app instead of loaded from a CDN, and the map page is served from a secure `https://appassets.androidplatform.net` origin so tile and API requests work.
- **Android location names:** Location names sent to the radar map are now safely escaped.

### Changed

- **Android radar source:** US locations (including Alaska, Hawaii, and Puerto Rico) use the IEM NEXRAD radar mosaic with a 7-frame loop, and RainViewer is used elsewhere or if NEXRAD tiles fail.
- **Donate options:** Removed PayPal from the donate options in the Android app and README.

## [1.2.0](https://github.com/lord3nd3r/fairweather/releases/tag/v1.2.0) - 2026-12-21

### Added

- **Native Android app** (Kotlin, Jetpack Compose, Material 3, Android 8.0+), published as a directly installable APK (`fairweather-<version>-android.apk`) on GitHub Releases. It includes:
  - Current conditions, a 24-hour temperature and precipitation chart, a sunrise/sunset daylight arc, and a 7-day forecast.
  - An interactive Leaflet radar map with satellite overlays.
  - Air quality and marine conditions, NOAA SWPC Kp space weather, and lunar phase.
  - Saved locations and GPS current location.
  - Optional **Abuse Me** commentary and in-app GitHub release update checks.
- **Donate links:** Added donate badges to the README and a GitHub `FUNDING.yml`.

### Security

- Android release APKs are signed with a persistent release key, so new versions install as updates over earlier ones.

## [1.1.1](https://github.com/lord3nd3r/fairweather/releases/tag/v1.1.1) - 2026-12-20

### Fixed

- **Space tab Kp index:** Fixed the NOAA SWPC Planetary K-index failing to parse after NOAA changed its planetary K-index JSON from an array of arrays to an array of objects. Both formats are now accepted.

## [1.1.0](https://github.com/lord3nd3r/fairweather/releases/tag/v1.1.0) - 2026-12-20

### Added

- **Extras tab:** Air quality (US and European AQI, PM2.5, PM10, ozone, NO₂, SO₂, CO, UV index, and dust) from Open-Meteo Air Quality, and marine conditions (wave height, period, and direction, swell, and sea surface temperature) from Open-Meteo Marine.
- **Space tab:** NASA InSight Mars weather (with an optional personal NASA API key in Preferences), an expanded Moon card (phase, illumination, age, waxing/waning, and next New/Full Moon dates), and NOAA SWPC geomagnetic activity.
- **Map layers:** Infrared clouds, precipitation, snow cover, aurora oval, natural hazards (NASA EONET events and USGS earthquakes), and alert areas.
- **Canada and Germany:** Weather alerts and radar for Canada (ECCC) and Germany (DWD), plus a radar source switcher.

## [1.0.1](https://github.com/lord3nd3r/fairweather/releases/tag/v1.0.1) - 2026-12-20

### Added

- **Abuse Me mode:** An optional snarky forecast commentary mode, off by default and enabled in Preferences, which shows sarcastic weather commentary on the Overview tab with a button to cycle quips.

### Changed

- Updated the README screenshots to use generic demo locations.

## [1.0.0](https://github.com/lord3nd3r/fairweather/releases/tag/v1.0.0) - 2026-12-20

### Added

- **Help menu and About dialog:** A Help menu and an About Fairweather dialog with version info, project links, and an on-demand check for the latest GitHub release.
- **Version display:** The app version is shown in the status bar, the Preferences dialog, and the tray tooltip.

### Security

- Release files are signed with keyless Cosign signatures and have GitHub artifact attestations. Verification steps are documented in `SECURITY.md`.

## [0.2.2](https://github.com/lord3nd3r/fairweather/releases/tag/v0.2.2) - 2026-12-20

### Security

- **Input and URL validation:** Radar station codes are validated, RainViewer hosts and paths and media URLs are restricted to expected HTTPS sources, and labels that show remote text are rendered as plain text.
- **Response size limits:** Network responses and the settings file are size-limited (5 MB for JSON, 2 MB for map tiles, 15 MB for radar and satellite imagery).
- **File permissions:** On Unix-like systems, the settings directory and file and the daily log directory and files are restricted to the owner.
- **Atomic settings writes:** Settings are saved atomically.
- **CSV escaping:** Daily weather log fields are escaped, including protection against spreadsheet formula injection.
- **Docker:** Applied Ubuntu security upgrades in the Docker runtime image.
- Added `SECURITY.md` and automated CodeQL and Trivy (image and repository) scanning.

## [0.2.1](https://github.com/lord3nd3r/fairweather/releases/tag/v0.2.1) - 2026-12-20

### Added

- **Docker image:** Published to GitHub Container Registry as `ghcr.io/lord3nd3r/fairweather`, with a Docker image archive (`fairweather-<version>-docker-amd64.tar.gz`) attached to the GitHub Release and usage instructions in `docs/DOCKER.md`.

### Changed

- Moved build and packaging instructions from the README to `docs/BUILDING.md`.

## [0.2.0](https://github.com/lord3nd3r/fairweather/releases/tag/v0.2.0) - 2026-12-20

First published release. It includes the initial Fairweather desktop app (v0.1.0) plus the additions below.

### Added

- **Current conditions and forecasts:** Live current conditions, an hourly strip, a 7-day forecast table with plain-language daily summaries, city and US ZIP code search, up to 20 saved locations with an All Locations view, and US/Metric units.
- **Radar, satellite, and alerts:** NOAA local and CONUS radar imagery, GOES-19/18 satellite imagery, NWS alerts with an alert banner, details tab, and desktop notifications.
- **Desktop integration:** System tray icon with a temperature badge, automatic and manual refresh, sun and moon details, daily CSV weather logs, and three themes.
- **Interactive weather map:** A zoomable, pannable OpenStreetMap base map with IEM NEXRAD radar (7-frame loop) and RainViewer radar outside the US, plus a GOES-East visible satellite overlay.
- **Storm trackers:** NHC hurricane tracks, cones, and outlooks; SPC severe storm and tornado outlooks with NWS severe polygons; and WPC snow and ice probabilities with NWS winter weather polygons. Clicking a polygon, outlook, or storm shows its details.
- **Desktop icons:** Hicolor start menu icons (PNG and SVG).
- **Cross-platform packaging:** Linux (.deb, .rpm, Arch, AppImage, source tarball), Windows (portable ZIP and installer), and macOS (DMG), with GitHub Actions CI and release builds.

[1.2.6]: https://github.com/lord3nd3r/fairweather/compare/v1.2.5...v1.2.6
[1.2.5]: https://github.com/lord3nd3r/fairweather/compare/v1.2.4...v1.2.5
[1.2.4]: https://github.com/lord3nd3r/fairweather/compare/v1.2.3...v1.2.4
[1.2.3]: https://github.com/lord3nd3r/fairweather/compare/v1.2.2...v1.2.3
[1.2.2]: https://github.com/lord3nd3r/fairweather/compare/v1.2.1...v1.2.2
[1.2.1]: https://github.com/lord3nd3r/fairweather/compare/v1.2.0...v1.2.1
[1.2.0]: https://github.com/lord3nd3r/fairweather/compare/v1.1.1...v1.2.0
[1.1.1]: https://github.com/lord3nd3r/fairweather/compare/v1.1.0...v1.1.1
[1.1.0]: https://github.com/lord3nd3r/fairweather/compare/v1.0.1...v1.1.0
[1.0.1]: https://github.com/lord3nd3r/fairweather/compare/v1.0.0...v1.0.1
[1.0.0]: https://github.com/lord3nd3r/fairweather/compare/v0.2.2...v1.0.0
[0.2.2]: https://github.com/lord3nd3r/fairweather/compare/v0.2.1...v0.2.2
[0.2.1]: https://github.com/lord3nd3r/fairweather/compare/v0.2.0...v0.2.1
[0.2.0]: https://github.com/lord3nd3r/fairweather/releases/tag/v0.2.0
