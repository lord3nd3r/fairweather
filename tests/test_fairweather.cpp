#include "settings_manager.h"
#include "weather_client.h"
#include "weather_icons.h"
#include "weather_logger.h"
#include "weather_utils.h"

#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>

class FairweatherTests : public QObject {
    Q_OBJECT

private slots:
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
};

QTEST_MAIN(FairweatherTests)
#include "test_fairweather.moc"
