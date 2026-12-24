#include "theme_manager.h"
#include "weather_map_widget.h"
#include <QAbstractItemView>
#include <QApplication>
#include <QComboBox>
#include <QMenu>
#include <QScopeGuard>
#include "level2.h"
#include "map_types.h"
#include "settings_manager.h"
#include "tracker_client.h"
#include "weather_client.h"
#include "weather_icons.h"
#include "weather_logger.h"
#include "weather_utils.h"
#include "weather_types.h"
#include "update_check.h"

#include <QTemporaryDir>
#include <QTimeZone>
#include <QFile>
#include <QSet>
#include <QtTest>
#include <limits>

class FairweatherTests : public QObject {
    Q_OBJECT

private slots:
    void testPopupContrast() {
        const QString original = qApp->styleSheet();
        const auto restore = qScopeGuard([original] { qApp->setStyleSheet(original); });
        QMenu menu;
        auto *normal = menu.addAction("Refresh All Locations");
        auto *selected = menu.addAction("Show Fairweather");
        QComboBox combo;
        combo.addItems({"Lynn Haven", "Tallahassee"});

        // Check rendered rows, including popups created before a theme switch.
        auto hasColors = [](const QImage& image, QRect row, QColor background, QColor text) {
            const auto pixels = image.copy(row.adjusted(2, 2, -2, -2));
            int fill = 0, ink = 0;
            for (int y = 0; y < pixels.height(); ++y) {
                for (int x = 0; x < pixels.width(); ++x) {
                    const auto c = pixels.pixelColor(x, y);
                    auto distance = [c](QColor target) {
                        return qAbs(c.red() - target.red()) + qAbs(c.green() - target.green()) +
                               qAbs(c.blue() - target.blue());
                    };
                    // Allow style gradients and anti-aliased text.
                    if (distance(background) < 35) ++fill;
                    if (distance(text) < 100) ++ink;
                }
            }
            return fill > pixels.width()*pixels.height()/2 && ink > 5;
        };
        for (auto theme : {fw::ThemeId::MidnightSlate, fw::ThemeId::ClearSkyLight}) {
            qApp->setStyleSheet(fw::themeStylesheet(theme));
            const bool dark = theme == fw::ThemeId::MidnightSlate;
            const QColor bg(dark ? "#1c2330" : "#ffffff");
            const QColor fg(dark ? "#e6edf5" : "#1b2838");
            const QColor highlight(dark ? "#2c4a73" : "#cde3fb");
            const QColor highlightedText(dark ? "#ffffff" : "#1b2838");
            menu.ensurePolished();
            menu.resize(menu.sizeHint());
            menu.setActiveAction(selected);
            const auto popup = menu.grab().toImage().scaled(menu.size());
            QVERIFY(hasColors(popup, menu.actionGeometry(normal), bg, fg));
            QVERIFY(hasColors(popup, menu.actionGeometry(selected), highlight, highlightedText));
            combo.resize(240, 36);
            combo.show();
            combo.showPopup();
            auto *view = combo.view();
            auto *viewport = view->viewport();
            const auto list = viewport->grab().toImage().scaled(viewport->size());
            QVERIFY(hasColors(list, view->visualRect(combo.model()->index(1,0)), bg, fg));
            QVERIFY(hasColors(list, view->visualRect(combo.model()->index(0,0)), highlight, highlightedText));
            combo.hidePopup();
        }
    }

    void testAutoRadar() {
        fw::WeatherMapWidget map;
        auto move=[&](double lon,int zoom) {
            map.setCenter(30.25,lon,zoom);
            map.setRadarSource(fw::RadarSource::Auto);
        };
        move(-85.65,8);
        QCOMPARE(map.effectiveRadarSource(),fw::RadarSource::IemNexrad);
        move(-85.65,9);
        QVERIFY(map.currentRadarFrameLabel().contains("KEVX"));
        move(-85.11,8);
        QVERIFY(map.currentRadarFrameLabel().contains("KEVX"));
        move(-84.35,10);
        QVERIFY(map.currentRadarFrameLabel().contains("KTLH"));
        move(-84.35,7);
        QCOMPARE(map.effectiveRadarSource(),fw::RadarSource::IemNexrad);
        move(-35,10);
        QVERIFY(map.effectiveRadarSource()!=fw::RadarSource::Local);
        map.setRadarSource(fw::RadarSource::Future);
        map.setCenter(30.25,-85.65,11);
        QCOMPARE(map.frameCount(),6);
        QCOMPARE(map.effectiveRadarSource(),fw::RadarSource::Future);
    }

    void testLocalRadar() {
        const auto *site = radar::nearest(30.245, -85.65);
        QVERIFY(site);
        QCOMPARE(QByteArray(site->id), QByteArray("KEVX"));
        QVERIFY(!radar::nearest(0, 0));
        QFile file(QFINDTESTDATA("data/scan.bin"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto data = file.readAll();
        const auto *bytes = reinterpret_cast<const uint8_t*>(data.constData());
        for (int i = 0; i < 4; ++i) {
            const auto image = radar::render(bytes, data.size(), *site, radar::Product(i), false, false, false);
            QCOMPARE(int(image.indices.size()), radar::side * radar::side);
            QVERIFY(image.indices[(radar::side + 1) * radar::side / 2]);
            QVERIFY(!image.indices.front());
            const auto smoothed=radar::render(bytes,data.size(),*site,radar::Product(i),false,true,false);
            QVERIFY(smoothed.indices==image.indices); // Uniform echo with empty surroundings

        }
        QVERIFY(radar::render(bytes, data.size()-1, *site, radar::Reflectivity, false, false, false).indices.empty());
        QVERIFY(radar::render(bytes, data.size(), *radar::lookup("KTLH"), radar::Reflectivity, false, false, false).indices.empty());
    }

    void testVersionLabels() {
        QCOMPARE(QString::fromLatin1(fw::kAppVersion), QString(FAIRWEATHER_PROJECT_VERSION));
        QCOMPARE(fw::appVersionLabel(), QString("v") + QString::fromLatin1(fw::kAppVersion));
        QCOMPARE(fw::appNameAndVersion(), QString("Fairweather v") + QString::fromLatin1(fw::kAppVersion));
    }

    void testProjectMetadataConstants() {
        QCOMPARE(QString::fromUtf8(fw::kAppDeveloper), QString("Kristopher Craig"));
        QCOMPARE(QString::fromUtf8(fw::kAppLicense),
                 QString("MIT License ") + QChar(0x2014) + QString(" Copyright (c) 2026 Kristopher Craig"));
        QCOMPARE(QString::fromLatin1(fw::kProjectUrl), QString("https://github.com/lord3nd3r/fairweather"));
        QCOMPARE(QString::fromLatin1(fw::kProjectReleasesUrl), QString("https://github.com/lord3nd3r/fairweather/releases"));
        QCOMPARE(QString::fromLatin1(fw::kProjectIssuesUrl), QString("https://github.com/lord3nd3r/fairweather/issues"));
        QCOMPARE(QString::fromLatin1(fw::kProjectSecurityUrl), QString("https://github.com/lord3nd3r/fairweather/blob/main/SECURITY.md"));
        for (const char* url : {fw::kProjectUrl, fw::kProjectReleasesUrl, fw::kProjectIssuesUrl, fw::kProjectSecurityUrl}) {
            QVERIFY(fw::isAllowedProjectUrl(QString::fromLatin1(url)));
            QVERIFY(QString::fromLatin1(url).startsWith("https://github.com/lord3nd3r/fairweather"));
        }
        QVERIFY(!fw::isAllowedProjectUrl("http://github.com/lord3nd3r/fairweather"));
        QVERIFY(!fw::isAllowedProjectUrl("https://github.com/lord3nd3r/fairweather/"));
        QVERIFY(!fw::isAllowedProjectUrl("https://evil.example/"));
        QVERIFY(!fw::isAllowedProjectUrl("file:///etc/passwd"));
        QVERIFY(!fw::isAllowedProjectUrl(QString()));
    }

    void testReleaseVersionComparison() {
        QCOMPARE(fw::normalizeVersionString("v1.0.0"), QString("1.0.0"));
        QCOMPARE(fw::normalizeVersionString(" V0.2.2 "), QString("0.2.2"));
        QVERIFY(fw::isValidVersionString("v1.0.0"));
        QVERIFY(fw::isValidVersionString("1.2"));
        QVERIFY(!fw::isValidVersionString("latest"));
        QVERIFY(!fw::isValidVersionString("1.0.0-beta"));
        QVERIFY(!fw::isValidVersionString(""));
        QVERIFY(fw::compareVersions("v1.0.0", "0.2.2") > 0);
        QVERIFY(fw::compareVersions("0.2.2", "v1.0.0") < 0);
        QCOMPARE(fw::compareVersions("v0.2.2", "0.2.2"), 0);
        QVERIFY(fw::compareVersions("0.10.0", "0.9.9") > 0);
        QVERIFY(fw::compareVersions("1.0.0", "1.0.1") < 0);
    }

    void testReleaseUrlValidation() {
        QVERIFY(fw::isAllowedReleasePageUrl("https://github.com/lord3nd3r/fairweather/releases/tag/v1.0.0"));
        QVERIFY(fw::isAllowedReleasePageUrl("https://github.com/lord3nd3r/fairweather/releases/latest"));
        QVERIFY(!fw::isAllowedReleasePageUrl("https://github.com/lord3nd3r/fairweather/releases/"));
        QVERIFY(!fw::isAllowedReleasePageUrl("https://github.com/lord3nd3r/fairweather/releases"));
        QVERIFY(!fw::isAllowedReleasePageUrl("http://github.com/lord3nd3r/fairweather/releases/tag/v1.0.0"));
        QVERIFY(!fw::isAllowedReleasePageUrl("https://github.com/evil/fairweather/releases/tag/v1.0.0"));
        QVERIFY(!fw::isAllowedReleasePageUrl("https://github.com.evil.example/lord3nd3r/fairweather/releases/tag/v1"));
        QVERIFY(!fw::isAllowedReleasePageUrl("https://evil.example/github.com/lord3nd3r/fairweather/releases/tag/v1"));
        QVERIFY(!fw::isAllowedReleasePageUrl("https://github.com/lord3nd3r/fairweather/releases/../../evil/repo"));
        QVERIFY(!fw::isAllowedReleasePageUrl("https://user@github.com/lord3nd3r/fairweather/releases/tag/v1.0.0"));
        QVERIFY(!fw::isAllowedReleasePageUrl("https://github.com:8443/lord3nd3r/fairweather/releases/tag/v1.0.0"));
        QVERIFY(!fw::isAllowedReleasePageUrl("javascript:alert(1)"));
        QVERIFY(!fw::isAllowedReleasePageUrl(QString()));
        QCOMPARE(fw::sanitizedReleasePageUrl("https://evil.example/"), QString(fw::kProjectReleasesUrl));
        QCOMPARE(fw::sanitizedReleasePageUrl("https://github.com/lord3nd3r/fairweather/releases/tag/v1.0.0"),
                 QString("https://github.com/lord3nd3r/fairweather/releases/tag/v1.0.0"));
    }

    void testLatestReleaseJsonParser() {
        QByteArray good = "{\"tag_name\":\"v1.0.0\",\"html_url\":\"https://github.com/lord3nd3r/fairweather/releases/tag/v1.0.0\",\"draft\":false,\"prerelease\":false}";
        auto ok = fw::parseLatestReleaseJson(good);
        QVERIFY(ok.valid);
        QCOMPARE(ok.tagName, QString("v1.0.0"));
        QCOMPARE(ok.version, QString("1.0.0"));
        QCOMPARE(ok.releaseUrl, QString("https://github.com/lord3nd3r/fairweather/releases/tag/v1.0.0"));

        auto badUrl = fw::parseLatestReleaseJson("{\"tag_name\":\"v1.1.0\",\"html_url\":\"https://evil.example/download.exe\"}");
        QVERIFY(badUrl.valid);
        QCOMPARE(badUrl.releaseUrl, QString(fw::kProjectReleasesUrl));

        auto draft = fw::parseLatestReleaseJson("{\"tag_name\":\"v1.1.0\",\"html_url\":\"https://github.com/lord3nd3r/fairweather/releases/tag/v1.1.0\",\"draft\":true}");
        QVERIFY(!draft.valid);
        QVERIFY(draft.ignored);

        auto pre = fw::parseLatestReleaseJson("{\"tag_name\":\"v1.1.0-rc1\",\"html_url\":\"https://github.com/lord3nd3r/fairweather/releases/tag/v1.1.0-rc1\",\"prerelease\":true}");
        QVERIFY(!pre.valid);
        QVERIFY(pre.ignored);

        QVERIFY(!fw::parseLatestReleaseJson("not json").valid);
        QVERIFY(!fw::parseLatestReleaseJson("[]").valid);
        QVERIFY(!fw::parseLatestReleaseJson("{\"message\":\"Not Found\"}").valid);
        QVERIFY(!fw::parseLatestReleaseJson("{\"tag_name\":\"<b>v9</b>\"}").valid);
    }

    void testSnarkyModeSettings() {
        QVERIFY(!fw::AppSettings().snarkyMode);
        QVERIFY(!fw::SettingsManager::defaultSettings().snarkyMode);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        fw::SettingsManager mgr(dir.filePath("settings.json"));
        QVERIFY(!mgr.load().snarkyMode); // missing file -> defaults

        fw::AppSettings s = fw::SettingsManager::defaultSettings();
        s.snarkyMode = true;
        QVERIFY(mgr.save(s));
        QVERIFY(mgr.load().snarkyMode);

        QFile f(dir.filePath("settings.json"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(f.readAll().contains("\"snarkyMode\""));
        f.close();

        s.snarkyMode = false;
        QVERIFY(mgr.save(s));
        QVERIFY(!mgr.load().snarkyMode);

        // Older settings files without the key keep the feature off.
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("{\"locations\":[{\"name\":\"Seattle\",\"latitude\":47.6,\"longitude\":-122.3}]}");
        f.close();
        QVERIFY(!mgr.load().snarkyMode);
    }

    void testSnarkyCommentary() {
        auto make = [](int code, double tempC, double wind, int humidity, bool day) {
            fw::CurrentConditions c;
            c.valid = true;
            c.weatherCode = code;
            c.temperatureC = tempC;
            c.windSpeedKmh = wind;
            c.humidityPercent = humidity;
            c.isDay = day;
            return c;
        };
        struct Case { const char* name; fw::CurrentConditions c; bool alert; };
        const QVector<Case> cases = {
            {"alert", make(0, 20, 5, 50, true), true},
            {"thunder", make(95, 22, 10, 60, true), false},
            {"rain", make(63, 15, 10, 80, true), false},
            {"drizzle", make(51, 15, 5, 80, true), false},
            {"snow", make(73, -3, 10, 80, true), false},
            {"freezing", make(66, -1, 10, 80, true), false},
            {"heat", make(0, 36, 5, 30, true), false},
            {"muggy", make(2, 27, 5, 85, true), false},
            {"windy", make(2, 15, 50, 50, true), false},
            {"fog", make(45, 10, 5, 95, true), false},
            {"overcast", make(3, 12, 5, 60, true), false},
            {"clear night", make(0, 12, 5, 50, false), false},
            {"pleasant", make(0, 22, 5, 50, true), false},
        };
        QSet<QString> firstLines;
        for (const Case& tc : cases) {
            const int n = fw::snarkyVariantCount(tc.c, tc.alert);
            QVERIFY2(n >= 2, tc.name);
            QSet<QString> seen;
            for (int i = 0; i < n; ++i) {
                const QString line = fw::snarkyCommentary(tc.c, tc.alert, i);
                QVERIFY2(!line.trimmed().isEmpty(), tc.name);
                QVERIFY2(!line.contains('<'), tc.name);
                seen.insert(line);
            }
            QVERIFY2(seen.size() == n, tc.name); // variants within a scenario are distinct
            // cycling wraps around, including negative indices
            QCOMPARE(fw::snarkyCommentary(tc.c, tc.alert, n), fw::snarkyCommentary(tc.c, tc.alert, 0));
            QCOMPARE(fw::snarkyCommentary(tc.c, tc.alert, -1), fw::snarkyCommentary(tc.c, tc.alert, n - 1));
            firstLines.insert(fw::snarkyCommentary(tc.c, tc.alert, 0));
        }
        QCOMPARE(firstLines.size(), cases.size()); // different scenarios get different commentary

        fw::CurrentConditions none;
        QVERIFY(!fw::snarkyCommentary(none, false).isEmpty());
    }

    void testWeatherCodesAndCompass() {
        QCOMPARE(fw::weatherCodeDescription(0), QString("Clear sky"));
        QCOMPARE(fw::weatherCodeDescription(63), QString("Moderate rain"));
        QCOMPARE(fw::weatherCodeDescription(95), QString("Thunderstorm"));
        QCOMPARE(fw::weatherCodeCategory(73), fw::WeatherCategory::Snow);
        QCOMPARE(fw::compassDirection(0), QString("N"));
        QCOMPARE(fw::compassDirection(90), QString("E"));
        QCOMPARE(fw::compassDirection(225), QString("SW"));
        QCOMPARE(fw::compassDirection(359), QString("N"));
    }

    void testUnitConversions() {
        QVERIFY(qAbs(fw::celsiusToFahrenheit(0.0) - 32.0) < 0.01);
        QVERIFY(qAbs(fw::celsiusToFahrenheit(100.0) - 212.0) < 0.01);
        QCOMPARE(fw::formatTemp(0.0, fw::UnitSystem::US, 0), QString("32°F"));
        QCOMPARE(fw::formatTemp(0.0, fw::UnitSystem::Metric, 0), QString("0°C"));
        QCOMPARE(fw::formatPressure(1013.25, fw::UnitSystem::US), QString("29.92 inHg"));
        QCOMPARE(fw::formatPressure(1013.25, fw::UnitSystem::Metric), QString("1013.3 hPa"));
        QVERIFY(fw::calculateDewPointC(20.0, 50) < 20.0);
    }

    void testMoonCalculation() {
        QDateTime newMoon(QDate(2000, 1, 6), QTime(18, 14, 0), QTimeZone::utc());
        fw::MoonInfo mNew = fw::calculateMoonInfo(newMoon);
        QCOMPARE(mNew.phaseName, QString("New Moon"));
        QVERIFY(mNew.illuminationPercent < 1.0);

        QDateTime fullMoon = newMoon.addSecs(static_cast<qint64>(14.765 * 86400));
        fw::MoonInfo mFull = fw::calculateMoonInfo(fullMoon);
        QCOMPARE(mFull.phaseName, QString("Full Moon"));
        QVERIFY(mFull.illuminationPercent > 99.0);
    }

    void testPlainLanguageForecast() {
        fw::DailyForecast day;
        day.date = QDate(2026, 12, 21);
        day.weatherCode = 61;
        day.tempMaxC = 10.0;
        day.tempMinC = 2.0;
        day.precipProbabilityMax = 75;
        day.precipitationSumMm = 6.0;
        day.windSpeedMaxKmh = 35.0;
        day.uvIndexMax = 2.0;

        QString text = fw::buildDayPlainForecast(day, fw::UnitSystem::US, false);
        QVERIFY(text.contains("slight rain"));
        QVERIFY(text.contains("50°F"));
        QVERIFY(text.contains("75%"));
        QVERIFY(text.contains("Breezy"));
    }

    void testJsonParsers() {
        QByteArray geoJson = R"({"results":[{"name":"Chicago","admin1":"Illinois","country":"United States","country_code":"US","latitude":41.85,"longitude":-87.65,"timezone":"America/Chicago","postcodes":["60601"]}]})";
        auto locs = fw::WeatherClient::parseOpenMeteoGeocoding(geoJson);
        QCOMPARE(locs.size(), 1);
        QCOMPARE(locs[0].name, QString("Chicago"));
        QCOMPARE(locs[0].postalCode, QString("60601"));
        QVERIFY(locs[0].isUS());

        QByteArray zipJson = R"({"country":"United States","country abbreviation":"US","post code":"98101","places":[{"place name":"Seattle","state":"Washington","latitude":"47.61","longitude":"-122.33"}]})";
        auto zipLocs = fw::WeatherClient::parseZippopotam(zipJson);
        QCOMPARE(zipLocs.size(), 1);
        QCOMPARE(zipLocs[0].name, QString("Seattle"));
        QCOMPARE(zipLocs[0].admin1, QString("Washington"));

        QByteArray fcJson = R"({
            "timezone": "America/Chicago",
            "timezone_abbreviation": "CST",
            "current": {
                "time": "2026-12-20T09:00",
                "temperature_2m": -2.0,
                "relative_humidity_2m": 68,
                "apparent_temperature": -7.5,
                "is_day": 1,
                "precipitation": 0.0,
                "weather_code": 2,
                "cloud_cover": 45,
                "pressure_msl": 1020.4,
                "wind_speed_10m": 18.0,
                "wind_direction_10m": 270,
                "wind_gusts_10m": 28.0
            },
            "hourly": {
                "time": ["2026-12-20T09:00", "2026-12-20T10:00"],
                "temperature_2m": [-2.0, -1.0],
                "precipitation_probability": [10, 15],
                "weather_code": [2, 3],
                "is_day": [1, 1]
            },
            "daily": {
                "time": ["2026-12-20"],
                "weather_code": [2],
                "temperature_2m_max": [1.0],
                "temperature_2m_min": [-6.0],
                "sunrise": ["2026-12-20T07:14"],
                "sunset": ["2026-12-20T16:23"],
                "precipitation_sum": [0.0],
                "precipitation_probability_max": [15],
                "wind_speed_10m_max": [24.0],
                "uv_index_max": [1.8]
            }
        })";
        fw::WeatherSnapshot snap;
        snap.location = locs[0];
        QVERIFY(fw::WeatherClient::parseOpenMeteoForecast(fcJson, snap));
        QVERIFY(snap.hasData());
        QCOMPARE(snap.current.humidityPercent, 68);
        QCOMPARE(snap.hourly.size(), 2);
        QCOMPARE(snap.current.observedAt.toUTC().time(), QTime(15, 0));
        auto later = fcJson;
        later.replace(R"("time": "2026-12-20T09:00")", R"("time": "2026-12-20T10:15")");
        fw::WeatherSnapshot updated;
        QVERIFY(fw::WeatherClient::parseOpenMeteoForecast(later, updated));
        QCOMPARE(updated.hourly.size(), 1);
        QCOMPARE(updated.hourly.front().time.time(), QTime(10, 0));
        QVERIFY(!fw::WeatherClient::parseOpenMeteoForecast(R"({"current":{"temperature_2m":null}})", updated));
        QVERIFY(fw::WeatherClient::parseOpenMeteoGeocoding(
            R"({"results":[{"name":"Missing longitude","latitude":48}]})").isEmpty());
        QCOMPARE(snap.daily.size(), 1);
        QCOMPARE(fw::calculateDayLength(snap.daily[0].sunriseIso, snap.daily[0].sunsetIso), QString("9h 9m"));

        QByteArray nwsJson = R"({"features":[{"properties":{"id":"alert-1","event":"Winter Weather Advisory","severity":"Moderate","headline":"Winter Weather Advisory until 6 PM","description":"Snow expected.","instruction":"Drive carefully."}}]})";
        auto alerts = fw::WeatherClient::parseNwsAlerts(nwsJson);
        QCOMPARE(alerts.size(), 1);
        QCOMPARE(alerts[0].event, QString("Winter Weather Advisory"));

        QByteArray ptJson = R"({"properties":{"radarStation":"KLOT"}})";
        QCOMPARE(fw::WeatherClient::parseNwsRadarStation(ptJson), QString("KLOT"));
    }

    void testSettingsPersistenceAndLocationCap() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        fw::SettingsManager mgr(dir.filePath("settings.json"));

        fw::AppSettings s;
        s.units = fw::UnitSystem::Metric;
        s.refreshIntervalMinutes = 30;
        s.theme = fw::ThemeId::MidnightSlate;
        s.notificationsEnabled = false;
        s.dailyLoggingEnabled = true;

        for (int i = 0; i < 25; ++i) {
            fw::Location loc;
            loc.name = QString("City %1").arg(i);
            loc.countryCode = "US";
            loc.latitude = 35.0 + i * 0.2;
            loc.longitude = -90.0 + i * 0.2;
            loc.id = fw::makeLocationId(loc.name, loc.latitude, loc.longitude);
            s.locations.append(loc);
        }
        s.activeLocationIndex = 5;

        QVERIFY(mgr.save(s));
        fw::AppSettings loaded = mgr.load();
        QCOMPARE(loaded.locations.size(), fw::kMaxFavoriteLocations);
        QCOMPARE(loaded.activeLocationIndex, 5);
        QCOMPARE(loaded.units, fw::UnitSystem::Metric);
        QCOMPARE(loaded.refreshIntervalMinutes, 30);
        QCOMPARE(loaded.theme, fw::ThemeId::MidnightSlate);
        QCOMPARE(loaded.notificationsEnabled, false);
    }

    void testDailyWeatherLogger() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        fw::WeatherLogger logger(dir.path());

        fw::WeatherSnapshot snap;
        snap.location.name = "Chicago";
        snap.location.admin1 = "Illinois";
        snap.location.countryCode = "US";
        snap.current.valid = true;
        snap.current.temperatureC = 5.0;
        snap.current.apparentTempC = 2.0;
        snap.current.humidityPercent = 60;
        snap.current.weatherCode = 1;
        snap.current.pressureHpa = 1015.0;
        snap.current.windSpeedKmh = 12.0;
        snap.current.windDirectionDeg = 180;

        QVERIFY(logger.appendObservation(snap, fw::UnitSystem::US));
        QString csv = logger.readLogForDate();
        QVERIFY(csv.contains("timestamp,location,condition"));
        QVERIFY(csv.contains("Chicago, Illinois"));
        QVERIFY(csv.contains("Mainly clear"));
    }

    void testIconRendering() {
        QPixmap pm = fw::renderWeatherPixmap(fw::WeatherCategory::Thunderstorm, true, 64);
        QVERIFY(!pm.isNull());
        QCOMPARE(pm.size(), QSize(64, 64));

        QPixmap moon = fw::renderMoonPixmap(0.5, 48);
        QVERIFY(!moon.isNull());
        QCOMPARE(moon.size(), QSize(48, 48));
    }
    void testWebMercatorAndHitTesting() {
        double x = fw::lonToTileX(-87.65, 5);
        double y = fw::latToTileY(41.85, 5);
        QVERIFY(qAbs(fw::tileXToLon(x, 5) - (-87.65)) < 1e-6);
        QVERIFY(qAbs(fw::tileYToLat(y, 5) - 41.85) < 1e-6);

        fw::MapOverlayFeature f;
        fw::MapPolygon poly;
        poly.outer = {QPointF(-90, 40), QPointF(-85, 40), QPointF(-85, 43), QPointF(-90, 43)};
        f.polygons.append(poly);
        QVERIFY(fw::pointInFeature(QPointF(-87.65, 41.85), f));
        QVERIFY(!fw::pointInFeature(QPointF(-95.0, 41.85), f));
    }

    void testTrackerParsers() {
        QByteArray emptyNhc = R"({"activeStorms":[]})";
        QCOMPARE(fw::TrackerClient::parseNhcCurrentStorms(emptyNhc).size(), 0);

        QByteArray activeNhc = R"({"activeStorms":[{"id":"al012026","binNumber":"AT1","name":"Alpha","classification":"HU","intensity":"90","pressure":"972","latitudeNumeric":25.4,"longitudeNumeric":-79.8,"movementDir":"WNW","movementSpeed":12,"lastUpdate":"2026-09-10T15:00Z"}]})";
        auto storms = fw::TrackerClient::parseNhcCurrentStorms(activeNhc);
        QCOMPARE(storms.size(), 1);
        QCOMPARE(storms[0].name, QString("Alpha"));
        QCOMPARE(storms[0].intensityKt, 90);
        QCOMPARE(storms[0].binNumber, QString("AT1"));

        QByteArray spcJson = R"({"type":"FeatureCollection","features":[{"type":"Feature","properties":{"LABEL":"SLGT","LABEL2":"Slight Risk","fill":"#F6F67F","stroke":"#E6C200","VALID_ISO":"2026-12-20T13:00Z","EXPIRE_ISO":"2026-12-21T12:00Z"},"geometry":{"type":"Polygon","coordinates":[[[-95,35],[-90,35],[-90,38],[-95,38],[-95,35]]]}}]})";
        auto spc = fw::TrackerClient::parseSpcOutlookGeoJson(spcJson, "SPC Day 1 Categorical");
        QCOMPARE(spc.size(), 1);
        QVERIFY(spc[0].title.contains("Slight Risk"));

        QByteArray wwaJson = R"({"type":"FeatureCollection","features":[{"type":"Feature","properties":{"prod_type":"Ice Storm Warning","wfo":"KLOT","issuance":"2026-12-20T12:00Z","expiration":"2026-12-21T00:00Z"},"geometry":{"type":"Polygon","coordinates":[[[-89,41],[-87,41],[-87,42],[-89,42],[-89,41]]]}}]})";
        auto wwa = fw::TrackerClient::parseWwaGeoJson(wwaJson, fw::TrackerLayer::IceWinter);
        QCOMPARE(wwa.size(), 1);
        QCOMPARE(wwa[0].title, QString("Ice Storm Warning"));

        QByteArray wpcJson = R"JSON({"type":"FeatureCollection","features":[{"type":"Feature","properties":{"product":"Day 1 snow >=4in","outlook":"Moderate (40-69%)","valid_time":"12Z-12Z"},"geometry":{"type":"Polygon","coordinates":[[[-110,44],[-105,44],[-105,47],[-110,47],[-110,44]]]}}]})JSON";
        auto wpc = fw::TrackerClient::parseWpcWinterGeoJson(wpcJson, "Snow ≥4 in");
        QCOMPARE(wpc.size(), 1);
        QVERIFY(wpc[0].title.contains("Moderate"));

        QByteArray rvJson = R"({"host":"https://tilecache.rainviewer.com","radar":{"past":[{"time":1797774600,"path":"/v2/radar/abc"}]}})";
        auto rv = fw::TrackerClient::parseRainViewerJson(rvJson);
        QVERIFY(rv.valid);
        QCOMPARE(rv.latestRadarPath, QString("/v2/radar/abc"));
    }

    void testSecurityCoordinateValidation() {
        fw::Location bad;
        bad.name = "Nowhere";
        bad.latitude = 95.0;
        bad.longitude = 0.0;
        QVERIFY(!bad.isValid());

        bad.latitude = -91.0;
        bad.longitude = 10.0;
        QVERIFY(!bad.isValid());

        bad.latitude = 40.0;
        bad.longitude = 181.0;
        QVERIFY(!bad.isValid());

        bad.latitude = std::numeric_limits<double>::quiet_NaN();
        bad.longitude = -87.65;
        QVERIFY(!bad.isValid());

        bad.latitude = std::numeric_limits<double>::infinity();
        bad.longitude = -87.65;
        QVERIFY(!bad.isValid());

        bad.latitude = 0.0;
        bad.longitude = 0.0;
        QVERIFY(!bad.isValid());

        QByteArray badGeo = R"({"results":[{"name":"BadLat","latitude":120.0,"longitude":-87.65},{"name":"Good","latitude":41.85,"longitude":-87.65}]})";
        auto locs = fw::WeatherClient::parseOpenMeteoGeocoding(badGeo);
        QCOMPARE(locs.size(), 1);
        QCOMPARE(locs[0].name, QString("Good"));

        QByteArray badZip = R"({"country":"United States","country abbreviation":"US","post code":"99999","places":[{"place name":"Bad","state":"XX","latitude":"not-a-num","longitude":"-87.65"}]})";
        QCOMPARE(fw::WeatherClient::parseZippopotam(badZip).size(), 0);
    }

    void testSecurityRadarStationValidation() {
        QCOMPARE(fw::sanitizeRadarStationCode("klot"), QString("KLOT"));
        QCOMPARE(fw::sanitizeRadarStationCode(" TJUA "), QString("TJUA"));
        QCOMPARE(fw::sanitizeRadarStationCode("../CONUS"), QString());
        QCOMPARE(fw::sanitizeRadarStationCode("KLOT/../../x"), QString());
        QCOMPARE(fw::sanitizeRadarStationCode("KLOT?a=1"), QString());
        QCOMPARE(fw::sanitizeRadarStationCode("A"), QString());
        QCOMPARE(fw::sanitizeRadarStationCode("TOOLONG"), QString());

        QByteArray badPt = R"({"properties":{"radarStation":"../../evil"}})";
        QCOMPARE(fw::WeatherClient::parseNwsRadarStation(badPt), QString());
    }

    void testSecurityRainViewerValidation() {
        QByteArray httpHost = R"({"host":"http://tilecache.rainviewer.com","radar":{"past":[{"time":1,"path":"/v2/radar/abc"}]}})";
        QVERIFY(!fw::TrackerClient::parseRainViewerJson(httpHost).valid);

        QByteArray evilHost = R"({"host":"https://evil.example","radar":{"past":[{"time":1,"path":"/v2/radar/abc"}]}})";
        QVERIFY(!fw::TrackerClient::parseRainViewerJson(evilHost).valid);

        QByteArray userInfoHost = R"({"host":"https://user@tilecache.rainviewer.com","radar":{"past":[{"time":1,"path":"/v2/radar/abc"}]}})";
        QVERIFY(!fw::TrackerClient::parseRainViewerJson(userInfoHost).valid);

        QByteArray traversalPath = R"({"host":"https://tilecache.rainviewer.com","radar":{"past":[{"time":1,"path":"/v2/../etc/passwd"}]}})";
        QVERIFY(!fw::TrackerClient::parseRainViewerJson(traversalPath).valid);

        QByteArray queryPath = R"({"host":"https://tilecache.rainviewer.com","radar":{"past":[{"time":1,"path":"/v2/radar/abc?x=1"}]}})";
        QVERIFY(!fw::TrackerClient::parseRainViewerJson(queryPath).valid);

        QByteArray validRv = R"({"host":"https://tilecache.rainviewer.com/","radar":{"past":[{"time":123,"path":"/v2/radar/123_abc"}]}})";
        auto parsed = fw::TrackerClient::parseRainViewerJson(validRv);
        QVERIFY(parsed.valid);
        QCOMPARE(parsed.host, QString("https://tilecache.rainviewer.com"));
        QCOMPARE(parsed.latestRadarPath, QString("/v2/radar/123_abc"));
    }

    void testSecurityMediaUrlValidation() {
        QVERIFY(fw::isAllowedMediaUrl(QUrl("https://radar.weather.gov/ridge/standard/KLOT_0.gif")));
        QVERIFY(fw::isAllowedMediaUrl(QUrl("https://cdn.star.nesdis.noaa.gov/GOES19/ABI/CONUS/GEOCOLOR/1250x750.jpg")));
        QVERIFY(!fw::isAllowedMediaUrl(QUrl("http://radar.weather.gov/ridge/standard/KLOT_0.gif")));
        QVERIFY(!fw::isAllowedMediaUrl(QUrl("file:///etc/passwd")));
        QVERIFY(!fw::isAllowedMediaUrl(QUrl("https://evil.example/image.gif")));
        QVERIFY(!fw::isAllowedMediaUrl(QUrl("https://user@radar.weather.gov/ridge/standard/KLOT_0.gif")));
    }

    void testSecurityCsvFormulaEscaping() {
        QCOMPARE(fw::csvEscapeField("=CMD|' /C calc'!A0"), QString("'=CMD|' /C calc'!A0"));
        QCOMPARE(fw::csvEscapeField("+1+1"), QString("'+1+1"));
        QCOMPARE(fw::csvEscapeField("@SUM(A1:A2)"), QString("'@SUM(A1:A2)"));
        QCOMPARE(fw::csvEscapeField("-1+1"), QString("'-1+1"));
        QCOMPARE(fw::csvEscapeField("-5.0°F"), QString("-5.0°F"));
        QCOMPARE(fw::csvEscapeField("-12.3°C"), QString("-12.3°C"));
        QCOMPARE(fw::csvEscapeField("=1,2"), QString("\"'=1,2\""));
        QCOMPARE(fw::csvEscapeField("line1\rline2"), QString("\"line1\rline2\""));
    }

    void testSecurityFilePermissionsAndSettingsSanitization() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString cfgPath = dir.filePath("sub/settings.json");
        fw::SettingsManager mgr(cfgPath);

        fw::AppSettings s = fw::SettingsManager::defaultSettings();
        s.locations[0].radarStation = "../BAD";
        QVERIFY(mgr.save(s));

        fw::AppSettings loaded = mgr.load();
        QCOMPARE(loaded.locations[0].radarStation, QString());

#ifdef Q_OS_UNIX
        auto cfgPerms = QFile::permissions(cfgPath);
        QVERIFY(!(cfgPerms & (QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup |
                              QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther)));
#endif

        fw::WeatherLogger logger(dir.filePath("logs"));
        fw::WeatherSnapshot snap;
        snap.location.name = "=EVIL";
        snap.current.valid = true;
        snap.current.temperatureC = -5.0;
        QVERIFY(logger.appendObservation(snap, fw::UnitSystem::Metric));
        QString csv = logger.readLogForDate();
        QVERIFY(csv.contains("'=EVIL"));
        QVERIFY(csv.contains("-5.0°C"));

#ifdef Q_OS_UNIX
        auto logPerms = QFile::permissions(logger.logFilePathForDate());
        QVERIFY(!(logPerms & (QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup |
                              QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther)));
#endif
    }

    void testAirQualityAndMarineParsers() {
        const QByteArray aqJson = R"({
            "current": {
                "time": "2026-12-20T18:00",
                "us_aqi": 42,
                "european_aqi": 28,
                "pm2_5": 8.4,
                "pm10": 14.2,
                "ozone": 61.5,
                "nitrogen_dioxide": 12.1,
                "sulphur_dioxide": 2.3,
                "carbon_monoxide": 210.0,
                "uv_index": 3.4,
                "dust": 1.5
            }
        })";
        fw::AirQualityData aq;
        QVERIFY(fw::WeatherClient::parseOpenMeteoAirQuality(aqJson, aq));
        QVERIFY(aq.valid);
        QVERIFY(aq.hasUsAqi);
        QCOMPARE(qRound(aq.usAqi), 42);
        QCOMPARE(fw::usAqiCategory(aq.usAqi), QString("Good"));
        QCOMPARE(fw::usAqiCategory(125.0), QString("Unhealthy for Sensitive Groups"));
        QCOMPARE(fw::europeanAqiCategory(aq.europeanAqi), QString("Fair"));
        QVERIFY(aq.hasPm25 && qAbs(aq.pm25 - 8.4) < 0.01);
        QVERIFY(aq.hasOzone && qAbs(aq.ozone - 61.5) < 0.01);
        QVERIFY(aq.hasUvIndex && qAbs(aq.uvIndex - 3.4) < 0.01);

        const QByteArray marineJson = R"({
            "current": {
                "time": "2026-12-20T18:00",
                "wave_height": 1.5,
                "wave_period": 8.2,
                "wave_direction": 270,
                "wind_wave_height": 0.6,
                "swell_wave_height": 1.2,
                "swell_wave_period": 11.4,
                "swell_wave_direction": 295,
                "sea_surface_temperature": 9.5
            }
        })";
        fw::MarineData md;
        QVERIFY(fw::WeatherClient::parseOpenMeteoMarine(marineJson, md));
        QVERIFY(md.valid);
        QVERIFY(md.hasData);
        QVERIFY(md.hasWaveHeight && qAbs(md.waveHeightM - 1.5) < 0.01);
        QCOMPARE(md.waveDirectionDeg, 270);
        QCOMPARE(fw::formatWaveHeight(1.0, fw::UnitSystem::Metric), QString("1.0 m"));
        QCOMPARE(fw::formatWaveHeight(1.0, fw::UnitSystem::US), QString("3.3 ft"));

        const QByteArray inlandMarineJson = R"({
            "current": {
                "time": "2026-12-20T18:00",
                "wave_height": null,
                "wave_period": null,
                "swell_wave_height": null,
                "sea_surface_temperature": null
            }
        })";
        fw::MarineData inland;
        QVERIFY(fw::WeatherClient::parseOpenMeteoMarine(inlandMarineJson, inland));
        QVERIFY(inland.valid);
        QVERIFY(!inland.hasData);
    }

    void testMarsAndSpaceWeatherParsers() {
        const QByteArray marsJson = R"({
            "sol_keys": ["675", "676"],
            "675": {
                "Season": "fall",
                "First_UTC": "2020-10-19T18:32:20Z",
                "Last_UTC": "2020-10-20T19:11:55Z",
                "AT": { "av": -62.3, "mn": -96.9, "mx": -15.9 },
                "PRE": { "av": 750.6 },
                "HWS": { "av": 7.2 },
                "WD": { "most_common": { "compass_point": "WNW" } }
            },
            "676": {
                "Season": "fall",
                "AT": { "av": -61.0, "mn": -95.0, "mx": -14.2 },
                "PRE": { "av": 748.1 },
                "HWS": { "av": 6.5 },
                "WD": { "most_common": { "compass_point": "NW" } }
            }
        })";
        fw::MarsWeatherData mars;
        QVERIFY(fw::WeatherClient::parseNasaInsightMars(marsJson, mars));
        QVERIFY(mars.valid);
        QCOMPARE(mars.sols.size(), 2);
        QCOMPARE(mars.sols[0].sol, QString("676"));
        QCOMPARE(mars.sols[0].windDirection, QString("NW"));
        QVERIFY(mars.sols[1].hasTemp && qAbs(mars.sols[1].tempAvgC - (-62.3)) < 0.01);

        fw::MarsWeatherData emptyMars;
        QVERIFY(fw::WeatherClient::parseNasaInsightMars(R"({"sol_keys": []})", emptyMars));
        QVERIFY(emptyMars.valid);
        QVERIFY(emptyMars.sols.isEmpty());

        const QByteArray kpJson = R"([
            ["time_tag", "Kp", "a_running", "station_count"],
            ["2026-12-20 15:00:00.000", "2.33", "9", "8"],
            ["2026-12-20 18:00:00.000", "5.33", "56", "8"]
        ])";
        fw::SpaceWeatherSummary sw;
        QVERIFY(fw::WeatherClient::parseSwpcKpIndex(kpJson, sw));
        QVERIFY(sw.valid);
        QVERIFY(qAbs(sw.kpIndex - 5.33) < 0.01);
        QCOMPARE(sw.geomagneticScale, QString("G1 Minor Storm"));
        QCOMPARE(fw::geomagneticScaleForKp(2.0), QString("Quiet (G0)"));
    }

    void testSwpcKpIndexObjectFormat() {
        // Current NOAA SWPC format: array of objects with numeric Kp.
        const QByteArray kpObjects = R"([
            {"time_tag":"2026-12-20T09:00:00","Kp":0.33,"a_running":2,"station_count":7},
            {"time_tag":"2026-12-20T12:00:00","Kp":0.67,"a_running":3,"station_count":7},
            {"time_tag":"2026-12-20T15:00:00","Kp":1.00,"a_running":4,"station_count":7},
            {"time_tag":"2026-12-20T18:00:00","Kp":1.33,"a_running":5,"station_count":7},
            {"time_tag":"2026-12-20T21:00:00","Kp":3.00,"a_running":15,"station_count":7}
        ])";
        fw::SpaceWeatherSummary sw;
        QVERIFY(fw::WeatherClient::parseSwpcKpIndex(kpObjects, sw));
        QVERIFY(sw.valid);
        QVERIFY(qAbs(sw.kpIndex - 3.00) < 0.001);
        QCOMPARE(sw.observedUtc, QString("2026-12-20T21:00:00"));
        QCOMPARE(sw.geomagneticScale, QString("Unsettled (G0)"));

        // Alternate key names and numeric strings; skip trailing invalid rows.
        const QByteArray kpAlt = R"([
            {"time_tag":"2026-12-20T15:00:00","kp_index":"6.00"},
            {"time_tag":"2026-12-20T18:00:00","kp":"7.33"},
            {"time_tag":"2026-12-20T21:00:00","Kp":null}
        ])";
        fw::SpaceWeatherSummary swAlt;
        QVERIFY(fw::WeatherClient::parseSwpcKpIndex(kpAlt, swAlt));
        QVERIFY(qAbs(swAlt.kpIndex - 7.33) < 0.001);
        QCOMPARE(swAlt.observedUtc, QString("2026-12-20T18:00:00"));
        QCOMPARE(swAlt.geomagneticScale, fw::geomagneticScaleForKp(7.33));

        // Single object entry (no header row to skip).
        fw::SpaceWeatherSummary swOne;
        QVERIFY(fw::WeatherClient::parseSwpcKpIndex(R"([{"time_tag":"2026-12-20T00:00:00","Kp":5.67}])", swOne));
        QVERIFY(qAbs(swOne.kpIndex - 5.67) < 0.001);
        QCOMPARE(swOne.geomagneticScale, QString("G1 Minor Storm"));

        // No usable rows.
        fw::SpaceWeatherSummary swNone;
        QVERIFY(!fw::WeatherClient::parseSwpcKpIndex(R"([])", swNone));
        QVERIFY(!fw::WeatherClient::parseSwpcKpIndex(R"([{"time_tag":"2026-12-20T00:00:00","Kp":"n/a"}])", swNone));
        QVERIFY(!fw::WeatherClient::parseSwpcKpIndex(R"({"Kp":3})", swNone));

        // Legacy array-of-arrays format with numeric (non-string) Kp still works.
        fw::SpaceWeatherSummary swLegacy;
        QVERIFY(fw::WeatherClient::parseSwpcKpIndex(
            R"([["time_tag","Kp","a_running","station_count"],["2026-12-20 15:00:00.000",2.33,9,8],["2026-12-20 18:00:00.000",4.0,27,8]])",
            swLegacy));
        QVERIFY(qAbs(swLegacy.kpIndex - 4.0) < 0.001);
        QCOMPARE(swLegacy.observedUtc, QString("2026-12-20 18:00:00.000"));
    }

    void testAuroraAndHazardsParsers() {
        const QByteArray auroraJson = R"({
            "Observation Time": "2026-12-20T18:00:00Z",
            "Forecast Time": "2026-12-20T18:45:00Z",
            "coordinates": [
                [240, 65, 22],
                [15, 70, 55],
                [10, 40, 2]
            ]
        })";
        fw::AuroraForecast af = fw::TrackerClient::parseSwpcAuroraJson(auroraJson);
        QVERIFY(af.valid);
        QCOMPARE(af.points.size(), 2);
        QCOMPARE(af.points[0].lon, -120.0);
        QCOMPARE(af.points[0].probability, 22);
        QCOMPARE(af.points[1].lon, 15.0);

        const QByteArray eonetJson = R"({
            "events": [{
                "id": "EONET_1234",
                "title": "Cascade Wildfire",
                "categories": [{"id": "wildfires", "title": "Wildfires"}],
                "geometry": [{
                    "date": "2026-12-20T12:00:00Z",
                    "type": "Point",
                    "coordinates": [-121.5, 47.6]
                }]
            }]
        })";
        auto eonet = fw::TrackerClient::parseEonetJson(eonetJson);
        QCOMPARE(eonet.size(), 1);
        QCOMPARE(eonet[0].title, QString("Cascade Wildfire"));
        QCOMPARE(eonet[0].category, QString("Wildfires"));
        QVERIFY(qAbs(eonet[0].lat - 47.6) < 0.001);

        const QByteArray usgsJson = R"({
            "features": [{
                "id": "uw12345",
                "properties": { "mag": 3.8, "place": "12 km E of Seattle, WA", "time": 1797780000000 },
                "geometry": { "type": "Point", "coordinates": [-122.15, 47.61, 14.2] }
            }]
        })";
        auto quakes = fw::TrackerClient::parseUsgsQuakesJson(usgsJson);
        QCOMPARE(quakes.size(), 1);
        QVERIFY(quakes[0].hasMagnitude && qAbs(quakes[0].magnitude - 3.8) < 0.01);
        auto feats = fw::TrackerClient::hazardsToMapFeatures(quakes);
        QCOMPARE(feats.size(), 1);
        QVERIFY(feats[0].title.startsWith("M3.8"));
    }

    void testInternationalAlertsAndRegionalRouting() {
        QCOMPARE(fw::alertProviderForCountry("US"), fw::AlertProviderId::Nws);
        QCOMPARE(fw::alertProviderForCountry("CA"), fw::AlertProviderId::Eccc);
        QCOMPARE(fw::alertProviderForCountry("DE"), fw::AlertProviderId::Dwd);
        QCOMPARE(fw::alertProviderForCountry("JP"), fw::AlertProviderId::None);

        fw::Location seattle; seattle.countryCode = "US";
        fw::Location toronto; toronto.countryCode = "CA";
        fw::Location berlin; berlin.countryCode = "DE";
        fw::Location tokyo; tokyo.countryCode = "JP";
        QCOMPARE(fw::defaultRadarSourceForLocation(seattle), fw::RadarSource::IemNexrad);
        QCOMPARE(fw::defaultRadarSourceForLocation(toronto), fw::RadarSource::EcccWms);
        QCOMPARE(fw::defaultRadarSourceForLocation(berlin), fw::RadarSource::DwdWms);
        QCOMPARE(fw::defaultRadarSourceForLocation(tokyo), fw::RadarSource::RainViewer);

        const QDateTime nowUtc = QDateTime::fromString("2026-12-20T18:00:00Z", Qt::ISODate);

        const QByteArray ecccJson = R"({
            "features": [{
                "properties": {
                    "alert_code": "WW",
                    "alert_type": "warning",
                    "risk_colour_en": "orange",
                    "status_en": "active",
                    "alert_name_en": "winter storm warning",
                    "alert_short_name_en": "winter storm",
                    "feature_name_en": "City of Toronto",
                    "province": "ON",
                    "alert_text_en": "Heavy snow expected.",
                    "publication_datetime": "2026-12-20T15:00:00Z",
                    "expiration_datetime": "2026-12-21T06:00:00Z"
                },
                "geometry": {
                    "type": "Polygon",
                    "coordinates": [[[-80.0, 43.0], [-78.5, 43.0], [-78.5, 44.2], [-80.0, 44.2], [-80.0, 43.0]]]
                }
            }]
        })";
        auto caAlerts = fw::WeatherClient::parseEcccAlerts(ecccJson, 43.65, -79.38, nowUtc);
        QCOMPARE(caAlerts.size(), 1);
        QCOMPARE(caAlerts[0].severity, QString("Severe"));
        QCOMPARE(caAlerts[0].providerId, QString("eccc"));
        QCOMPARE(caAlerts[0].polygonRings.size(), 1);
        QCOMPARE(fw::WeatherClient::parseEcccAlerts(ecccJson, 49.28, -123.12, nowUtc).size(), 0);

        const QByteArray dwdJson = R"({
            "features": [{
                "properties": {
                    "ID_ALERT": "DE-999",
                    "SEVERITY": "Moderate",
                    "EC_GROUP": "Sturm",
                    "HEADLINE": "Amtliche WARNUNG vor STURMBOEEN",
                    "SENDERNAME": "DWD / RZ Potsdam",
                    "ONSET": "2026-12-20T14:00:00Z",
                    "EXPIRES": "2026-12-21T02:00:00Z"
                },
                "geometry": {
                    "type": "Polygon",
                    "coordinates": [[[52.0, 12.8], [52.0, 14.0], [53.0, 14.0], [53.0, 12.8], [52.0, 12.8]]]
                }
            }]
        })";
        auto deAlerts = fw::WeatherClient::parseDwdAlerts(dwdJson, 52.52, 13.40, nowUtc);
        QCOMPARE(deAlerts.size(), 1);
        QCOMPARE(deAlerts[0].severity, QString("Moderate"));
        QCOMPARE(deAlerts[0].providerId, QString("dwd"));
        QCOMPARE(deAlerts[0].polygonRings.size(), 1);
        QVERIFY(qAbs(deAlerts[0].polygonRings[0][0].x() - 12.8) < 0.01);
        QVERIFY(qAbs(deAlerts[0].polygonRings[0][0].y() - 52.0) < 0.01);
    }

    void testGibsTileHelpersAndSettingsNasaKey() {
        QString satName;
        QString eastLayer = fw::gibsSatelliteLayerForLongitude(-80.0, &satName);
        QCOMPARE(satName, QString("GOES-East"));
        QVERIFY(eastLayer.contains("GOES-East"));

        QString westLayer = fw::gibsSatelliteLayerForLongitude(-122.3, &satName);
        QCOMPARE(satName, QString("GOES-West"));
        QVERIFY(westLayer.contains("GOES-West"));

        QString europeLayer = fw::gibsSatelliteLayerForLongitude(13.4, &satName);
        QVERIFY(europeLayer.isEmpty());

        QUrl gibsUrl = fw::gibsWmtsTileUrl("IMERG_Precipitation_Rate_30min", "2026-12-20T12:00:00Z", 3, 2, 1);
        QVERIFY(gibsUrl.toString().endsWith("/3/1/2.png"));
        QVERIFY(fw::isAllowedTileUrl(gibsUrl));
        QVERIFY(gibsUrl.path().contains("GoogleMapsCompatible_Level6/"));
        const auto snow = fw::gibsWmtsTileUrl("MODIS_Terra_NDSI_Snow_Cover", "default", 7, 20, 44);
        QVERIFY(snow.path().endsWith("/default/default/GoogleMapsCompatible_Level8/7/44/20.png"));
        QVERIFY(fw::isAllowedTileUrl(QUrl("https://geo.weather.gc.ca/geomet?service=WMS")));
        QVERIFY(fw::isAllowedTileUrl(QUrl("https://maps.dwd.de/geoserver/dwd/wms?service=WMS")));
        QVERIFY(!fw::isAllowedTileUrl(QUrl("http://gibs.earthdata.nasa.gov/tile.png")));
        QVERIFY(!fw::isAllowedTileUrl(QUrl("https://evil.example.com/tile.png")));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        fw::SettingsManager mgr(dir.filePath("settings.json"));
        fw::AppSettings s = mgr.load();
        QCOMPARE(s.nasaApiKey, QString());
        s.nasaApiKey = "TEST_KEY_12345";
        QVERIFY(mgr.save(s));
        fw::AppSettings loaded = mgr.load();
        QCOMPARE(loaded.nasaApiKey, QString("TEST_KEY_12345"));
    }

};

QTEST_MAIN(FairweatherTests)
#include "test_fairweather.moc"
