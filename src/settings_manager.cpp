#include "settings_manager.h"
#include "weather_utils.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace fw {

namespace {

QString unitToString(UnitSystem u) {
    return (u == UnitSystem::Metric) ? "metric" : "us";
}

UnitSystem unitFromString(const QString& s) {
    return (s.compare("metric", Qt::CaseInsensitive) == 0) ? UnitSystem::Metric : UnitSystem::US;
}

QString themeToString(ThemeId t) {
    switch (t) {
        case ThemeId::MidnightSlate: return "midnight_slate";
        case ThemeId::ClassicDesktop: return "classic_desktop";
        case ThemeId::ClearSkyLight:
        default: return "clear_sky_light";
    }
}

ThemeId themeFromString(const QString& s) {
    if (s == "midnight_slate") return ThemeId::MidnightSlate;
    if (s == "classic_desktop") return ThemeId::ClassicDesktop;
    return ThemeId::ClearSkyLight;
}

} // namespace

SettingsManager::SettingsManager(const QString& configPath)
    : m_configPath(configPath) {
    if (m_configPath.isEmpty()) {
        QString dir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/fairweather";
        m_configPath = dir + "/settings.json";
    }
}

AppSettings SettingsManager::defaultSettings() {
    AppSettings s;
    Location chicago;
    chicago.name = "Chicago";
    chicago.admin1 = "Illinois";
    chicago.country = "United States";
    chicago.countryCode = "US";
    chicago.postalCode = "60601";
    chicago.timezone = "America/Chicago";
    chicago.latitude = 41.85003;
    chicago.longitude = -87.65005;
    chicago.radarStation = "KLOT";
    chicago.id = makeLocationId(chicago.name, chicago.latitude, chicago.longitude);
    s.locations.append(chicago);
    s.activeLocationIndex = 0;
    s.units = UnitSystem::US;
    s.refreshIntervalMinutes = 15;
    s.theme = ThemeId::ClearSkyLight;
    s.notificationsEnabled = true;
    s.dailyLoggingEnabled = true;
    s.closeToTray = true;
    s.startMinimized = false;
    return s;
}

AppSettings SettingsManager::load() const {
    QFile file(m_configPath);
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        return defaultSettings();
    }

    QByteArray raw = file.read(kMaxJsonResponseBytes + 1);
    if (raw.size() > kMaxJsonResponseBytes) {
        return defaultSettings();
    }
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(raw, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return defaultSettings();
    }

    QJsonObject obj = doc.object();
    AppSettings s;
    s.units = unitFromString(obj.value("units").toString("us"));
    s.refreshIntervalMinutes = qBound(1, obj.value("refreshIntervalMinutes").toInt(15), 240);
    s.theme = themeFromString(obj.value("theme").toString("clear_sky_light"));
    s.notificationsEnabled = obj.value("notificationsEnabled").toBool(true);
    s.dailyLoggingEnabled = obj.value("dailyLoggingEnabled").toBool(true);
    s.closeToTray = obj.value("closeToTray").toBool(true);
    s.startMinimized = obj.value("startMinimized").toBool(false);
    s.snarkyMode = obj.value("snarkyMode").toBool(false);
    s.nasaApiKey = obj.value("nasaApiKey").toString().trimmed();

    QJsonArray locArr = obj.value("locations").toArray();
    for (const QJsonValue& v : locArr) {
        if (s.locations.size() >= kMaxFavoriteLocations) break;
        if (!v.isObject()) continue;
        QJsonObject lo = v.toObject();
        Location loc;
        loc.name = lo.value("name").toString();
        loc.admin1 = lo.value("admin1").toString();
        loc.country = lo.value("country").toString();
        loc.countryCode = lo.value("countryCode").toString();
        loc.postalCode = lo.value("postalCode").toString();
        loc.timezone = lo.value("timezone").toString();
        if (!lo.value("latitude").isDouble() || !lo.value("longitude").isDouble()) continue;
        loc.latitude = lo.value("latitude").toDouble();
        loc.longitude = lo.value("longitude").toDouble();
        loc.radarStation = sanitizeRadarStationCode(lo.value("radarStation").toString());
        loc.id = lo.value("id").toString();
        if (loc.id.isEmpty()) {
            loc.id = makeLocationId(loc.name, loc.latitude, loc.longitude);
        }
        if (loc.isValid()) {
            s.locations.append(loc);
        }
    }

    if (s.locations.isEmpty()) {
        return defaultSettings();
    }

    s.activeLocationIndex = qBound(0, obj.value("activeLocationIndex").toInt(0), s.locations.size() - 1);
    return s;
}

bool SettingsManager::save(const AppSettings& settings) const {
    QFileInfo fi(m_configPath);
    QDir().mkpath(fi.absolutePath());
#ifdef Q_OS_UNIX
    QFile::setPermissions(fi.absolutePath(),
                          QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
#endif

    QJsonObject obj;
    obj["units"] = unitToString(settings.units);
    obj["refreshIntervalMinutes"] = settings.refreshIntervalMinutes;
    obj["theme"] = themeToString(settings.theme);
    obj["notificationsEnabled"] = settings.notificationsEnabled;
    obj["dailyLoggingEnabled"] = settings.dailyLoggingEnabled;
    obj["closeToTray"] = settings.closeToTray;
    obj["startMinimized"] = settings.startMinimized;
    obj["snarkyMode"] = settings.snarkyMode;
    obj["nasaApiKey"] = settings.nasaApiKey.trimmed();
    obj["activeLocationIndex"] = settings.activeLocationIndex;

    QJsonArray locArr;
    int count = qMin(settings.locations.size(), kMaxFavoriteLocations);
    for (int i = 0; i < count; ++i) {
        const Location& loc = settings.locations[i];
        QJsonObject lo;
        lo["id"] = loc.id;
        lo["name"] = loc.name;
        lo["admin1"] = loc.admin1;
        lo["country"] = loc.country;
        lo["countryCode"] = loc.countryCode;
        lo["postalCode"] = loc.postalCode;
        lo["timezone"] = loc.timezone;
        lo["latitude"] = loc.latitude;
        lo["longitude"] = loc.longitude;
        lo["radarStation"] = sanitizeRadarStationCode(loc.radarStation);
        locArr.append(lo);
    }
    obj["locations"] = locArr;

    QSaveFile file(m_configPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    QByteArray payload = QJsonDocument(obj).toJson(QJsonDocument::Indented);
    if (file.write(payload) != payload.size() || !file.commit()) {
        return false;
    }
#ifdef Q_OS_UNIX
    QFile::setPermissions(m_configPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
#endif
    return true;
}

} // namespace fw
