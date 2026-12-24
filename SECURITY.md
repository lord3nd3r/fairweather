# Security Policy & Review

This document summarizes Fairweather's data handling, automated security scanning, internal security review findings and fixes, known limitations, and how to report vulnerabilities.

> **Disclaimer:** This review was performed by the project maintainer using manual code inspection and automated GitHub Actions security tooling. It is **not** an independent third-party security audit.

---

## Supported Versions

| Version / Branch | Security Updates |
| --- | --- |
| `v1.2.6` / `main` | Supported (contains all security fixes below) |
| `v1.2.5` | Superseded by `v1.2.6` |
| `v1.2.4` | Superseded by `v1.2.5` |
| `v1.2.3` | Superseded by `v1.2.4` (contains all security fixes below) |
| `v1.2.2` | Superseded by `v1.2.3` (contains all security fixes below) |
| `v1.2.1` | Superseded by `v1.2.2` (contains all security fixes below) |
| `v1.2.0` | Superseded by `v1.2.1` (contains all security fixes below) |
| `v1.1.1` | Superseded by `v1.2.0` (contains all security fixes below) |
| `v1.1.0` | Superseded by `v1.1.1` (contains all security fixes below) |
| `v1.0.1` | Superseded by `v1.1.0` (contains all security fixes below) |
| `v1.0.0` | Superseded by `v1.0.1` (contains all security fixes below) |
| `v0.2.2` | Superseded by `v1.0.0` (contains all security fixes below) |
| `v0.2.1` and earlier | Not supported (immutable tags; do not include the security fixes added in `v0.2.2`) |

---

## Data Handling & Network Privacy

Fairweather has **no user accounts, analytics, or telemetry**, and it does **not** perform automatic IP or device geolocation. Locations are chosen explicitly by the user (defaulting to Chicago on first launch).

### Outbound Network Requests

All outbound requests use HTTPS with `QNetworkRequest::NoLessSafeRedirectPolicy` (HTTPS-to-HTTP downgrades are blocked), explicit timeouts, and bounded response sizes:

- **Open-Meteo** (`geocoding-api.open-meteo.com`, `api.open-meteo.com`, `air-quality-api.open-meteo.com`, `marine-api.open-meteo.com`): searched city/ZIP queries and selected location coordinates for forecasts, air quality, and marine conditions.
- **Zippopotam.us** (`api.zippopotam.us`): fallback lookup for 5-digit US ZIP codes.
- **NOAA / NWS / NHC / SPC / WPC / NESDIS / SWPC** (`api.weather.gov`, `www.nhc.noaa.gov`, `www.spc.noaa.gov`, `mapservices.weather.noaa.gov`, `radar.weather.gov`, `cdn.star.nesdis.noaa.gov`, `services.swpc.noaa.gov`): US alerts, radar station discovery, storm trackers, radar/satellite imagery, Planetary K-index, and OVATION Aurora Oval.
- **Environment and Climate Change Canada (ECCC)** (`api.weather.gc.ca`, `geo.weather.gc.ca`): Canadian weather alerts and GeoMet WMS radar tiles.
- **Deutscher Wetterdienst (DWD)** (`maps.dwd.de`): German weather warnings (WFS) and precipitation radar WMS tiles.
- **NASA** (`gibs.earthdata.nasa.gov`, `eonet.gsfc.nasa.gov`, `api.nasa.gov`): GIBS WMTS cloud/precipitation/snow tiles, EONET natural hazard events, and historical InSight Mars Weather (uses `DEMO_KEY` by default or an optional user-supplied key stored in `settings.json` with `0600` permissions; never logged).
- **USGS** (`earthquake.usgs.gov`): recent earthquake GeoJSON feed when the map Hazards layer is enabled.
- **OpenStreetMap** (`tile.openstreetmap.org`): base map tiles.
- **Iowa Environmental Mesonet** (`mesonet.agron.iastate.edu`): US NEXRAD radar and GOES-East map tiles.
- **RainViewer** (`api.rainviewer.com`, `*.rainviewer.com`): international radar tiles outside the US.
- **GitHub Releases API** (`api.github.com`): checked only when the About Fairweather dialog is opened or its **Check for Updates** button is clicked, to compare the installed version with the latest published release. The request sends only the `Fairweather/<version>` User-Agent and asks for JSON; no personal data, location, or identifiers are sent. The response is capped at 1 MiB, draft and prerelease entries are ignored, and the release page link is only opened if it is an `https://github.com/lord3nd3r/fairweather/releases/...` URL. Fairweather never downloads or runs updates automatically.

Each contacted service sees the connecting IP address and requested coordinates/map tiles, as with any standard web request.

### Local Storage

- **Settings & saved locations:** `~/.config/fairweather/settings.json` (written atomically via `QSaveFile`, restricted to owner-only permissions `0600` inside a `0700` directory on Unix).
- **Daily weather logs:** `~/.local/share/fairweather/logs/YYYY-MM-DD.csv` (enabled by default; restricted to `0600` inside a `0700` directory on Unix).
- **Map tile cache:** `~/.cache/Fairweather/tiles/` (restricted to `0700` directory / `0600` tile files on Unix).

---

## Automated Security Scanning

Automated security workflows run on every push to `main` and on a weekly schedule, with minimal `GITHUB_TOKEN` permissions (`contents: read` by default, elevated only on the specific jobs that upload SARIF or publish releases). Dependabot version-update pull requests are intentionally not enabled.

- **CodeQL (C/C++):** `.github/workflows/codeql.yml` runs on every push to `main` and weekly on Mondays using the `security-extended` query suite.
- **Docker Image Vulnerability Scan (Trivy):** `.github/workflows/security.yml` builds the Docker image on every push to `main` and weekly on Mondays, scans it with `aquasecurity/trivy-action@v0.36.0` for `CRITICAL`, `HIGH`, and `MEDIUM` vulnerabilities, and uploads SARIF results to the [GitHub Security tab](https://github.com/lord3nd3r/fairweather/security).
- **Repository Vulnerability & Secret Scan (Trivy):** `.github/workflows/security.yml` scans the repository filesystem (`vuln,secret`) with Trivy on every push to `main` and weekly on Mondays, uploading SARIF results to the [GitHub Security tab](https://github.com/lord3nd3r/fairweather/security).
- **CI Build & Tests:** `.github/workflows/ci.yml` builds and runs all unit tests on Linux, Windows, and macOS, plus builds and smoke-tests the Docker image.
- **Secret Scanning & Push Protection:** Enabled on the GitHub repository.

### Verified Scan Results (December 20, 2026 — Commit `d6e2de4`)

| Check | Status | Result | Workflow Run |
| --- | --- | --- | --- |
| **CodeQL (C/C++, `security-extended`, 95 rules)** | Passed | **0 open alerts** | [Run #50665606577](https://github.com/lord3nd3r/fairweather/actions/runs/50665606577) |
| **Trivy Repository Scan (`vuln,secret`)** | Passed | **0 vulnerabilities, 0 secrets** | [Run #50665606614](https://github.com/lord3nd3r/fairweather/actions/runs/50665606614) |
| **Trivy Docker Image Scan (`ubuntu:24.04` runtime)** | Passed | **0 CRITICAL, 0 HIGH, 0 fixable CVEs**; **181 open GitHub Code Scanning alerts** (**175 medium, 6 low**) across 62 unique unfixed upstream Ubuntu 24.04 CVEs | [Run #50665606614](https://github.com/lord3nd3r/fairweather/actions/runs/50665606614) |
| **CI Build & Unit Tests (Linux, Windows, macOS, Docker)** | Passed | **18 / 18 unit tests passed** (including 6 new security regression test suites) | [Run #50665606637](https://github.com/lord3nd3r/fairweather/actions/runs/50665606637) |

*Note on Trivy Docker scan:* The initial scan on commit `2d37df9` ([Run #50664014561](https://github.com/lord3nd3r/fairweather/actions/runs/50664014561)) flagged 2 fixable `HIGH` vulnerabilities (`CVE-2026-150246` in `login`/`passwd`) and 1 fixable `MEDIUM` vulnerability (`CVE-2026-91094` in `dpkg`) in the base Ubuntu 24.04 layer (`Total: 186 — CRITICAL: 0, HIGH: 2, MEDIUM: 184`). Commit `4766c46` added `apt-get upgrade -y --no-install-recommends` to the Docker runtime stage, eliminating all fixable and `HIGH` vulnerabilities (`Total: 175 — CRITICAL: 0, HIGH: 0, MEDIUM: 175`, all unfixed upstream in Ubuntu 24.04).

---

## Manual Security Review Findings & Fixes

A manual review of Fairweather's C++17/Qt 6 source code, Dockerfile, packaging scripts, and GitHub Actions workflows was conducted on December 20, 2026. All findings below were fixed on `main` (commits `4d73717`, `5d13932`, `2d37df9`, `4766c46`, and `6b2b1db`):

| Severity | Finding | Affected Area | Fix |
| --- | --- | --- | --- |
| **Medium** | Unvalidated RainViewer `host` and `path` values from JSON were interpolated directly into tile request URLs | `src/tracker_client.cpp`, `src/weather_map_widget.cpp` | Enforced strict validation requiring HTTPS `*.rainviewer.com` host (no userinfo/query/fragment/path) and safe path matching `^/[A-Za-z0-9/_-]+$` with no `..` or `//`. |
| **Medium** | NWS `radarStation` code was interpolated into `radar.weather.gov` URLs without character validation (both from API and from `settings.json`) | `src/weather_client.cpp`, `src/main_window.cpp`, `src/settings_manager.cpp` | Added `sanitizeRadarStationCode()` requiring `^[A-Z0-9]{3,5}$` across API parsing, settings load/save, and URL construction; also restricted `fetchMediaImage()` to HTTPS on `radar.weather.gov` and `cdn.star.nesdis.noaa.gov`. |
| **Medium** | Unbounded `QNetworkReply::readAll()` calls had no response size cap | `src/weather_client.cpp`, `src/tracker_client.cpp`, `src/weather_map_widget.cpp` | Added `attachResponseSizeGuard()` and `readBoundedReply()` aborting transfers and capping reads at 5 MiB (JSON/GeoJSON), 2 MiB (map tiles), and 15 MiB (high-res satellite/radar media). |
| **Medium** | Docker runtime stage did not run `apt-get upgrade`, leaving 2 fixable `HIGH` CVEs (`CVE-2026-150246`) and 1 fixable `MEDIUM` CVE (`CVE-2026-91094`) from the base image | `Dockerfile` | Added `apt-get upgrade -y --no-install-recommends` before installing runtime packages; verified 0 `CRITICAL`, 0 `HIGH`, and 0 fixable CVEs in Trivy. |
| **Low** | `Location::isValid()` and coordinate parsers did not check coordinate finiteness or valid latitude/longitude ranges (`[-90, 90]`, `[-180, 180]`) | `src/weather_types.h`, `src/weather_client.cpp`, `src/tracker_client.cpp` | Added `isValidCoordinates()` checks across `Location::isValid()`, Zippopotam parsing (`toDouble(&ok)`), and GeoJSON/NHC coordinate parsing. |
| **Low** | Local `settings.json`, daily `.csv` logs, and tile cache inherited default umask (`0664`/`0775` on Linux) | `src/settings_manager.cpp`, `src/weather_logger.cpp`, `src/weather_map_widget.cpp` | Switched settings writes to atomic `QSaveFile` and enforced owner-only permissions (`0600` files, `0700` directories) on Unix. |
| **Low** | Daily CSV logs escaped quotes/commas but did not guard spreadsheet formula prefixes (`=`, `+`, `-`, `@`, `\t`, `\r`) | `src/weather_logger.cpp`, `src/weather_utils.cpp` | Added `csvEscapeField()` neutralizing formula prefixes with a leading `'` (while preserving plain negative temperature values like `-5.0°F`) and quoting `\r`. |
| **Low** | Linux `notify-send` fallback passed alert title/body without an option delimiter (`--`) | `src/main_window.cpp` | Added `"--"` before `title` and `body` in `QProcess::startDetached("notify-send", ...)`. |
| **Low** | `QLabel` instances displaying remote/location strings defaulted to `Qt::AutoText` (HTML auto-detection) | `src/main_window.cpp` | Explicitly set `setTextFormat(Qt::PlainText)` on labels rendering location/status text; rich-text views (`m_alertsText`, `m_mapInspectorLabel`) escape all interpolated values with `toHtmlEscaped()`. |
| **Low** | GitHub Actions `ci.yml` lacked explicit `permissions:` and `release.yml` granted `contents: write` to all build jobs | `.github/workflows/ci.yml`, `.github/workflows/release.yml` | Scoped top-level permissions to `contents: read` and granted `contents: write` only to `publish-release` (and `packages: write` only to `docker`). |

Regression tests covering coordinate validation, radar station sanitization, RainViewer URL validation, media URL allowlisting, CSV formula escaping, and Unix file permissions were added in `tests/test_fairweather.cpp`.

---

## Release Signing & Verification

Fairweather uses keyless, Sigstore-backed cryptographic signing via GitHub OIDC (no long-lived private keys):

- **GitHub Release assets (`.deb`, `.rpm`, `.AppImage`, source `.tar.gz`, Windows `.zip`/`.exe`, macOS `.dmg`, Docker `.tar.gz`, and `SHA256SUMS.txt`):** Signed with [GitHub Artifact Attestations](https://docs.github.com/en/actions/security-for-github-actions/using-artifact-attestations) (`actions/attest-build-provenance@v4.2.2`).
- **GHCR Docker image (`ghcr.io/lord3nd3r/fairweather`):** Signed with keyless [Sigstore Cosign](https://docs.sigstore.dev/cosign/overview/) and attested with GitHub OCI build provenance (`push-to-registry: true`).

For `v0.2.2`, attestations for all 9 release assets and the Cosign + OCI provenance signature for `ghcr.io/lord3nd3r/fairweather:0.2.2` (`sha256:1ab21767f736477f57a0b51034516c9a923fe843cf7c023f2775372809e2371c`) were generated and cryptographically verified in [Run #50667030417](https://github.com/lord3nd3r/fairweather/actions/runs/50667030417) (post-publish after verifying `SHA256SUMS.txt`, without moving the `v0.2.2` tag). Future tagged releases are attested and signed inline during `.github/workflows/release.yml`.

### How to Verify

**Release files** (requires GitHub CLI `gh` v2.49+):

```bash
gh attestation verify <downloaded-file> --repo lord3nd3r/fairweather
```

You can also check file checksums against `SHA256SUMS.txt` (which is itself attested):

```bash
sha256sum -c SHA256SUMS.txt --ignore-missing
```

**GHCR Docker image:**

```bash
cosign verify ghcr.io/lord3nd3r/fairweather:1.2.4 \
  --certificate-identity-regexp "^https://github.com/lord3nd3r/fairweather/" \
  --certificate-oidc-issuer "https://token.actions.githubusercontent.com"

gh attestation verify oci://ghcr.io/lord3nd3r/fairweather:1.2.4 --repo lord3nd3r/fairweather
```

### Signing Limitations

GitHub Artifact Attestations and keyless Cosign signatures prove that an artifact or container image came from this GitHub repository and workflow via Sigstore, but they are **not** Windows Authenticode signatures or Apple Developer ID signatures/notarization. Windows SmartScreen and macOS Gatekeeper may still warn until paid platform certificates are obtained.

---

## Remaining Limitations

- **Upstream Ubuntu 24.04 container advisories (181 open alerts):** GitHub Code Scanning currently has **181 open Trivy alerts (175 medium, 6 low)** across 62 unique CVEs in Ubuntu 24.04 / Qt 6 base packages (such as XML/network/Perl packages shipped by Ubuntu). All 181 remain unresolved because no Ubuntu 24.04 fix is currently published; none are `CRITICAL` or `HIGH`, and the scheduled weekly Trivy scan tracks updates as Ubuntu publishes fixes or when upgrading the base image.
- **Platform-native code signing (Windows Authenticode / Apple Developer ID):** Release assets and the GHCR Docker image are signed with Sigstore-backed GitHub Artifact Attestations and keyless Cosign (see below), which prove repository and workflow provenance. However, Windows installers/binaries are **not** Authenticode-signed and macOS `.app`/`.dmg` bundles are **not** signed or notarized with an Apple Developer ID (those require a paid code-signing certificate and an Apple Developer Program account). No GPG signing key is configured.
- **Build-time third-party tooling:** Release workflows download `linuxdeploy` (`continuous` tag), Homebrew Qt on macOS, and Chocolatey NSIS on Windows without SHA-256 digest pinning.
- **X11 container isolation:** Running the Docker image on X11 requires mounting the host X11 socket (and optionally `.Xauthority`), which inherits standard X11 client trust boundaries. See [docs/DOCKER.md](docs/DOCKER.md).

---

## Reporting a Vulnerability

If you discover a security vulnerability in Fairweather, please **do not** open a public GitHub issue. Instead:

1. Use GitHub's [Security Advisories](https://github.com/lord3nd3r/fairweather/security/advisories/new) page (if Private Vulnerability Reporting is enabled), or
2. Email the maintainer directly at `lord3nd3r@gmail.com` with steps to reproduce and affected versions.

Reports will be acknowledged and addressed as promptly as possible.
