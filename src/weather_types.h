#pragma once

#include <QDate>
#include <QDateTime>
#include <QPointF>
#include <QString>
#include <QVector>
#include <cmath>

namespace fw {

constexpr int kMaxFavoriteLocations = 20;
constexpr const char* kAppVersion = "1.2.5";

// Human-readable version strings shown in the GUI (e.g. "v1.2.5", "Fairweather v1.2.5").
inline QString appVersionLabel() {
    return QStringLiteral("v") + QLatin1String(kAppVersion);
}
inline QString appNameAndVersion() {
    return QStringLiteral("Fairweather ") + appVersionLabel();
}

// Project metadata shown in the About dialog and Help menu.
constexpr const char* kAppDeveloper = "Kristopher Craig";
constexpr const char* kAppLicense = "MIT License \u2014 Copyright (c) 2026 Kristopher Craig";
constexpr const char* kProjectUrl = "https://github.com/lord3nd3r/fairweather";
constexpr const char* kProjectReleasesUrl = "https://github.com/lord3nd3r/fairweather/releases";
constexpr const char* kProjectIssuesUrl = "https://github.com/lord3nd3r/fairweather/issues";
constexpr const char* kProjectSecurityUrl = "https://github.com/lord3nd3r/fairweather/blob/main/SECURITY.md";

// True only for the hardcoded HTTPS project URLs above (exact match).
inline bool isAllowedProjectUrl(const QString& url) {
    return url == QLatin1String(kProjectUrl) || url == QLatin1String(kProjectReleasesUrl) ||
           url == QLatin1String(kProjectIssuesUrl) || url == QLatin1String(kProjectSecurityUrl);
}
constexpr qint64 kMaxJsonResponseBytes = 5 * 1024 * 1024;
constexpr qint64 kMaxTileResponseBytes = 2 * 1024 * 1024;
constexpr qint64 kMaxMediaResponseBytes = 15 * 1024 * 1024;

inline bool isValidCoordinates(double lat, double lon) {
    return std::isfinite(lat) && std::isfinite(lon) &&
           lat >= -90.0 && lat <= 90.0 &&
           lon >= -180.0 && lon <= 180.0;
}

enum class UnitSystem {
    US,      // Fahrenheit, mph, inHg, inches
    Metric   // Celsius, km/h, hPa, mm
};

enum class ThemeId {
    ClearSkyLight,
    MidnightSlate,
    ClassicDesktop
};

enum class WeatherCategory {
    Clear,
    PartlyCloudy,
    Overcast,
    Fog,
    Drizzle,
    Rain,
    FreezingRain,
    Snow,
    Showers,
    Thunderstorm,
    Unknown
};

struct Location {
    QString id;
    QString name;
    QString admin1;      // State / region
    QString country;     // Country name or code
    QString countryCode; // ISO 2-letter code, e.g. "US"
    QString postalCode;  // Optional ZIP/postal code
    QString timezone;    // IANA timezone
    double latitude = 0.0;
    double longitude = 0.0;
    QString radarStation; // Optional NWS radar station ID (e.g., "KLOT")

    QString displayName() const {
        QStringList parts;
        if (!name.isEmpty()) parts << name;
        if (!admin1.isEmpty() && admin1 != name) parts << admin1;
        if (!countryCode.isEmpty() && countryCode != "US") {
            parts << countryCode;
        } else if (admin1.isEmpty() && !country.isEmpty()) {
            parts << country;
        }
        return parts.join(", ");
    }

    bool isUS() const {
        return countryCode.compare("US", Qt::CaseInsensitive) == 0 ||
               country.compare("United States", Qt::CaseInsensitive) == 0;
    }

    bool isCanada() const {
        return countryCode.compare("CA", Qt::CaseInsensitive) == 0 ||
               country.compare("Canada", Qt::CaseInsensitive) == 0;
    }

    bool isGermany() const {
        return countryCode.compare("DE", Qt::CaseInsensitive) == 0 ||
               country.compare("Germany", Qt::CaseInsensitive) == 0;
    }

    bool isValid() const {
        return !name.isEmpty() && isValidCoordinates(latitude, longitude) &&
               (latitude != 0.0 || longitude != 0.0);
    }
};

struct CurrentConditions {
    bool valid = false;
    QDateTime observedAt;
    double temperatureC = 0.0;
    double apparentTempC = 0.0;
    int humidityPercent = 0;
    double precipitationMm = 0.0;
    int weatherCode = -1;
    int cloudCoverPercent = 0;
    double pressureHpa = 0.0;
    double windSpeedKmh = 0.0;
    double windGustsKmh = 0.0;
    int windDirectionDeg = 0;
    bool isDay = true;
};

struct HourlyForecast {
    QDateTime time;
    double temperatureC = 0.0;
    int precipProbability = 0;
    int weatherCode = -1;
    bool isDay = true;
};

struct DailyForecast {
    QDate date;
    int weatherCode = -1;
    double tempMaxC = 0.0;
    double tempMinC = 0.0;
    QString sunriseIso;
    QString sunsetIso;
    double precipitationSumMm = 0.0;
    int precipProbabilityMax = 0;
    double windSpeedMaxKmh = 0.0;
    double uvIndexMax = 0.0;
};

struct WeatherAlert {
    QString id;
    QString event;
    QString severity;    // Extreme, Severe, Moderate, Minor, Unknown
    QString urgency;
    QString certainty;
    QString headline;
    QString description;
    QString instruction;
    QString areaDesc;
    QString senderName;
    QDateTime effective;
    QDateTime expires;
    QString source;
    QString providerId;
    QVector<QVector<QPointF>> polygonRings; // outer rings as (lon, lat)
};

enum class AlertProviderId {
    Nws,
    Eccc,
    Dwd,
    None
};

enum class RadarSource {
    Auto,
    IemNexrad,
    EcccWms,
    DwdWms,
    RainViewer,
    Local,
    Future
};

struct AirQualityData {
    bool valid = false;
    QDateTime observedAt;
    bool hasUsAqi = false;
    double usAqi = 0.0;
    bool hasEuropeanAqi = false;
    double europeanAqi = 0.0;
    bool hasPm25 = false;
    double pm25 = 0.0;
    bool hasPm10 = false;
    double pm10 = 0.0;
    bool hasOzone = false;
    double ozone = 0.0;
    bool hasNo2 = false;
    double no2 = 0.0;
    bool hasSo2 = false;
    double so2 = 0.0;
    bool hasCo = false;
    double co = 0.0;
    bool hasUvIndex = false;
    double uvIndex = 0.0;
    bool hasDust = false;
    double dust = 0.0;
};

struct MarineData {
    bool valid = false;
    bool hasData = false; // false for inland locations
    QDateTime observedAt;
    bool hasWaveHeight = false;
    double waveHeightM = 0.0;
    bool hasWavePeriod = false;
    double wavePeriodS = 0.0;
    bool hasWaveDirection = false;
    int waveDirectionDeg = 0;
    bool hasWindWaveHeight = false;
    double windWaveHeightM = 0.0;
    bool hasSwellHeight = false;
    double swellHeightM = 0.0;
    bool hasSwellPeriod = false;
    double swellPeriodS = 0.0;
    bool hasSwellDirection = false;
    int swellDirectionDeg = 0;
    bool hasSeaSurfaceTemp = false;
    double seaSurfaceTempC = 0.0;
};

struct MarsSol {
    QString sol;
    QString firstUtc;
    QString lastUtc;
    QString season;
    bool hasTemp = false;
    double tempAvgC = 0.0;
    double tempMinC = 0.0;
    double tempMaxC = 0.0;
    bool hasPressure = false;
    double pressureAvgPa = 0.0;
    bool hasWind = false;
    double windAvgMs = 0.0;
    QString windDirection;
};

struct MarsWeatherData {
    bool valid = false;
    QVector<MarsSol> sols; // newest sol first
};

struct SpaceWeatherSummary {
    bool valid = false;
    QString observedUtc;
    double kpIndex = 0.0;
    QString geomagneticScale;
};

struct MoonInfo {
    double phaseFraction = 0.0;      // 0.0 = New, 0.25 = First Quarter, 0.5 = Full, 0.75 = Last Quarter
    double illuminationPercent = 0.0; // 0..100
    double ageDays = 0.0;            // 0..29.53
    QString phaseName;
    int daysToFullMoon = 0;
    int daysToNewMoon = 0;
};

struct WeatherSnapshot {
    Location location;
    CurrentConditions current;
    QVector<HourlyForecast> hourly;
    QVector<DailyForecast> daily;
    QVector<WeatherAlert> alerts;
    bool alertsChecked = false;
    QString alertsError;
    QDateTime fetchedAt;
    QString timezoneAbbrev;
    QString errorMessage;

    bool hasData() const { return current.valid; }
};

struct AppSettings {
    QVector<Location> locations;
    int activeLocationIndex = 0;
    UnitSystem units = UnitSystem::US;
    int refreshIntervalMinutes = 15;
    ThemeId theme = ThemeId::ClearSkyLight;
    bool notificationsEnabled = true;
    bool dailyLoggingEnabled = true;
    bool closeToTray = true;
    bool startMinimized = false;
    bool snarkyMode = false; // optional "Abuse Me" snarky forecast commentary
    QString nasaApiKey;      // optional NASA API key for InSight Mars Weather (empty => DEMO_KEY)
};

} // namespace fw
