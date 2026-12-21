#include "weather_client.h"
#include "weather_utils.h"
#include "map_types.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUrlQuery>
#include <QTimeZone>
#include <algorithm>
#include <cmath>

namespace fw {

WeatherClient::WeatherClient(QObject* parent)
    : QObject(parent),
      m_nam(new QNetworkAccessManager(this)) {}

QNetworkRequest WeatherClient::makeRequest(const QUrl& url, bool isNws) const {
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QString("Fairweather/%1 (Desktop Weather App)").arg(kAppVersion));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(15000);
    if (isNws) {
        req.setRawHeader("Accept", "application/geo+json");
    }
    return req;
}

void WeatherClient::searchLocations(const QString& rawQuery) {
    QString query = rawQuery.trimmed();
    if (query.isEmpty()) {
        emit locationSearchFinished({}, "Please enter a city name or US ZIP code.");
        return;
    }

    static const QRegularExpression usZipRe("^\\d{5}$");
    bool isUsZip = usZipRe.match(query).hasMatch();

    QUrl url("https://geocoding-api.open-meteo.com/v1/search");
    QUrlQuery q;
    q.addQueryItem("name", query);
    q.addQueryItem("count", "10");
    q.addQueryItem("language", "en");
    q.addQueryItem("format", "json");
    url.setQuery(q);

    QNetworkReply* reply = m_nam->get(makeRequest(url));
    attachResponseSizeGuard(reply, kMaxJsonResponseBytes);
    connect(reply, &QNetworkReply::finished, this, [this, reply, query, isUsZip]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            if (isUsZip) {
                fetchZippopotamFallback(query);
                return;
            }
            emit locationSearchFinished({}, QString("Location search failed: %1").arg(reply->errorString()));
            return;
        }
        QByteArray data;
        if (!readBoundedReply(reply, kMaxJsonResponseBytes, data)) {
            emit locationSearchFinished({}, "Location search response exceeded size limit.");
            return;
        }
        QVector<Location> results = parseOpenMeteoGeocoding(data);
        if (results.isEmpty() && isUsZip) {
            fetchZippopotamFallback(query);
            return;
        }
        emit locationSearchFinished(results, results.isEmpty() ? "No matching locations found." : QString());
    });
}

void WeatherClient::fetchZippopotamFallback(const QString& zip) {
    QUrl url(QString("https://api.zippopotam.us/us/%1").arg(zip));
    QNetworkReply* reply = m_nam->get(makeRequest(url));
    attachResponseSizeGuard(reply, kMaxJsonResponseBytes);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit locationSearchFinished({}, "No matching US ZIP code found.");
            return;
        }
        QByteArray data;
        if (!readBoundedReply(reply, kMaxJsonResponseBytes, data)) {
            emit locationSearchFinished({}, "ZIP lookup response exceeded size limit.");
            return;
        }
        QVector<Location> results = parseZippopotam(data);
        emit locationSearchFinished(results, results.isEmpty() ? "No matching US ZIP code found." : QString());
    });
}

void WeatherClient::fetchWeather(const Location& location) {
    if (!location.isValid()) {
        WeatherSnapshot snap;
        snap.location = location;
        snap.fetchedAt = QDateTime::currentDateTime();
        snap.errorMessage = "Invalid location coordinates.";
        emit weatherReady(snap);
        return;
    }
    QUrl url("https://api.open-meteo.com/v1/forecast");
    QUrlQuery q;
    q.addQueryItem("latitude", QString::number(location.latitude, 'f', 5));
    q.addQueryItem("longitude", QString::number(location.longitude, 'f', 5));
    q.addQueryItem("current",
                   "temperature_2m,relative_humidity_2m,apparent_temperature,is_day,"
                   "precipitation,weather_code,cloud_cover,pressure_msl,"
                   "wind_speed_10m,wind_direction_10m,wind_gusts_10m");
    q.addQueryItem("hourly", "temperature_2m,precipitation_probability,weather_code,is_day");
    q.addQueryItem("daily",
                   "weather_code,temperature_2m_max,temperature_2m_min,sunrise,sunset,"
                   "precipitation_sum,precipitation_probability_max,wind_speed_10m_max,uv_index_max");
    q.addQueryItem("timezone", "auto");
    q.addQueryItem("forecast_days", "7");
    url.setQuery(q);

    QNetworkReply* reply = m_nam->get(makeRequest(url));
    attachResponseSizeGuard(reply, kMaxJsonResponseBytes);
    connect(reply, &QNetworkReply::finished, this, [this, reply, location]() {
        reply->deleteLater();
        WeatherSnapshot snap;
        snap.location = location;
        snap.fetchedAt = QDateTime::currentDateTime();

        if (reply->error() != QNetworkReply::NoError) {
            snap.errorMessage = QString("Weather fetch failed: %1").arg(reply->errorString());
            emit weatherReady(snap);
            return;
        }

        QByteArray data;
        if (!readBoundedReply(reply, kMaxJsonResponseBytes, data)) {
            snap.errorMessage = "Weather forecast response exceeded size limit.";
        } else if (!parseOpenMeteoForecast(data, snap)) {
            snap.errorMessage = "Could not parse weather forecast response.";
        }
        emit weatherReady(snap);
    });

    fetchAlerts(location);
    if (location.isUS() && location.radarStation.isEmpty()) {
        fetchNwsRadarStation(location);
    }
}

void WeatherClient::fetchAlerts(const Location& location) {
    if (!location.isValid()) {
        emit alertsReady(location.id, {}, QString());
        return;
    }
    switch (alertProviderForCountry(location.countryCode, location.country)) {
        case AlertProviderId::Nws:
            fetchNwsAlerts(location);
            break;
        case AlertProviderId::Eccc:
            fetchEcccAlerts(location);
            break;
        case AlertProviderId::Dwd:
            fetchDwdAlerts(location);
            break;
        case AlertProviderId::None:
            emit alertsReady(location.id, {}, QString());
            break;
    }
}

void WeatherClient::fetchEcccAlerts(const Location& location) {
    if (!location.isValid()) {
        emit alertsReady(location.id, {}, QString());
        return;
    }
    const double dLat = 2.0;
    const double cosLat = qMax(0.1, std::cos(qDegreesToRadians(location.latitude)));
    const double dLon = qMin(10.0, dLat / cosLat);
    const double minLat = qBound(-89.9, location.latitude - dLat, 89.9);
    const double maxLat = qBound(-89.9, location.latitude + dLat, 89.9);
    const double minLon = qBound(-180.0, location.longitude - dLon, 180.0);
    const double maxLon = qBound(-180.0, location.longitude + dLon, 180.0);

    QUrl url("https://api.weather.gc.ca/collections/weather-alerts/items");
    QUrlQuery q;
    q.addQueryItem("f", "json");
    q.addQueryItem("bbox", QString("%1,%2,%3,%4")
                               .arg(minLon, 0, 'f', 4)
                               .arg(minLat, 0, 'f', 4)
                               .arg(maxLon, 0, 'f', 4)
                               .arg(maxLat, 0, 'f', 4));
    q.addQueryItem("limit", "500");
    url.setQuery(q);

    QNetworkReply* reply = m_nam->get(makeRequest(url, false));
    attachResponseSizeGuard(reply, kMaxJsonResponseBytes);
    QString locId = location.id;
    double lat = location.latitude;
    double lon = location.longitude;

    connect(reply, &QNetworkReply::finished, this, [this, reply, locId, lat, lon]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit alertsReady(locId, {}, QString("ECCC alerts unavailable: %1").arg(reply->errorString()));
            return;
        }
        QByteArray data;
        if (!readBoundedReply(reply, kMaxJsonResponseBytes, data)) {
            emit alertsReady(locId, {}, "ECCC alerts response exceeded size limit.");
            return;
        }
        if (!QJsonDocument::fromJson(data).object().value("features").isArray()) {
            emit alertsReady(locId, {}, "Invalid weather alert response.");
            return;
        }
        emit alertsReady(locId, parseEcccAlerts(data, lat, lon), QString());
    });
}

void WeatherClient::fetchDwdAlerts(const Location& location) {
    if (!location.isValid()) {
        emit alertsReady(location.id, {}, QString());
        return;
    }
    const double dLat = 2.0;
    const double cosLat = qMax(0.1, std::cos(qDegreesToRadians(location.latitude)));
    const double dLon = qMin(10.0, dLat / cosLat);
    const double minLat = qBound(-89.9, location.latitude - dLat, 89.9);
    const double maxLat = qBound(-89.9, location.latitude + dLat, 89.9);
    const double minLon = qBound(-180.0, location.longitude - dLon, 180.0);
    const double maxLon = qBound(-180.0, location.longitude + dLon, 180.0);

    QUrl url("https://maps.dwd.de/geoserver/wfs");
    QUrlQuery q;
    q.addQueryItem("service", "WFS");
    q.addQueryItem("version", "2.0.0");
    q.addQueryItem("request", "GetFeature");
    q.addQueryItem("typeNames", "dwd:Autowarn_Analyse");
    q.addQueryItem("outputFormat", "application/json");
    q.addQueryItem("srsName", "EPSG:4326");
    // WFS 2.0 with srsName=EPSG:4326 uses lat,lon axis order
    q.addQueryItem("bbox", QString("%1,%2,%3,%4,EPSG:4326")
                               .arg(minLat, 0, 'f', 4)
                               .arg(minLon, 0, 'f', 4)
                               .arg(maxLat, 0, 'f', 4)
                               .arg(maxLon, 0, 'f', 4));
    url.setQuery(q);

    QNetworkReply* reply = m_nam->get(makeRequest(url, false));
    attachResponseSizeGuard(reply, kMaxJsonResponseBytes);
    QString locId = location.id;
    double lat = location.latitude;
    double lon = location.longitude;

    connect(reply, &QNetworkReply::finished, this, [this, reply, locId, lat, lon]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit alertsReady(locId, {}, QString("DWD alerts unavailable: %1").arg(reply->errorString()));
            return;
        }
        QByteArray data;
        if (!readBoundedReply(reply, kMaxJsonResponseBytes, data)) {
            emit alertsReady(locId, {}, "DWD alerts response exceeded size limit.");
            return;
        }
        if (!QJsonDocument::fromJson(data).object().value("features").isArray()) {
            emit alertsReady(locId, {}, "Invalid weather alert response.");
            return;
        }
        emit alertsReady(locId, parseDwdAlerts(data, lat, lon), QString());
    });
}

void WeatherClient::fetchAirQuality(const Location& location) {
    if (!location.isValid()) {
        emit airQualityReady(location.id, {}, "Invalid location.");
        return;
    }
    QUrl url("https://air-quality-api.open-meteo.com/v1/air-quality");
    QUrlQuery q;
    q.addQueryItem("latitude", QString::number(location.latitude, 'f', 5));
    q.addQueryItem("longitude", QString::number(location.longitude, 'f', 5));
    q.addQueryItem("current", "us_aqi,european_aqi,pm2_5,pm10,ozone,nitrogen_dioxide,sulphur_dioxide,carbon_monoxide,uv_index,dust");
    q.addQueryItem("timezone", "auto");
    url.setQuery(q);

    QNetworkReply* reply = m_nam->get(makeRequest(url, false));
    attachResponseSizeGuard(reply, kMaxJsonResponseBytes);
    QString locId = location.id;
    connect(reply, &QNetworkReply::finished, this, [this, reply, locId]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit airQualityReady(locId, {}, QString("Air quality unavailable: %1").arg(reply->errorString()));
            return;
        }
        QByteArray data;
        if (!readBoundedReply(reply, kMaxJsonResponseBytes, data)) {
            emit airQualityReady(locId, {}, "Air quality response exceeded size limit.");
            return;
        }
        AirQualityData aq;
        if (!parseOpenMeteoAirQuality(data, aq)) {
            emit airQualityReady(locId, {}, "Could not parse air quality response.");
            return;
        }
        emit airQualityReady(locId, aq, QString());
    });
}

void WeatherClient::fetchMarine(const Location& location) {
    if (!location.isValid()) {
        emit marineReady(location.id, {}, "Invalid location.");
        return;
    }
    QUrl url("https://marine-api.open-meteo.com/v1/marine");
    QUrlQuery q;
    q.addQueryItem("latitude", QString::number(location.latitude, 'f', 5));
    q.addQueryItem("longitude", QString::number(location.longitude, 'f', 5));
    q.addQueryItem("current", "wave_height,wave_period,wave_direction,wind_wave_height,swell_wave_height,swell_wave_period,swell_wave_direction,sea_surface_temperature");
    q.addQueryItem("timezone", "auto");
    url.setQuery(q);

    QNetworkReply* reply = m_nam->get(makeRequest(url, false));
    attachResponseSizeGuard(reply, kMaxJsonResponseBytes);
    QString locId = location.id;
    connect(reply, &QNetworkReply::finished, this, [this, reply, locId]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit marineReady(locId, {}, QString("Marine data unavailable: %1").arg(reply->errorString()));
            return;
        }
        QByteArray data;
        if (!readBoundedReply(reply, kMaxJsonResponseBytes, data)) {
            emit marineReady(locId, {}, "Marine response exceeded size limit.");
            return;
        }
        MarineData md;
        if (!parseOpenMeteoMarine(data, md)) {
            emit marineReady(locId, {}, "Could not parse marine response.");
            return;
        }
        emit marineReady(locId, md, QString());
    });
}

void WeatherClient::fetchMarsWeather(const QString& apiKey) {
    const QString effectiveKey = apiKey.trimmed().isEmpty() ? QStringLiteral("DEMO_KEY") : apiKey.trimmed();
    QUrl url("https://api.nasa.gov/insight_weather/");
    QUrlQuery q;
    q.addQueryItem("feedtype", "json");
    q.addQueryItem("ver", "1.0");
    q.addQueryItem("api_key", effectiveKey);
    url.setQuery(q);

    QNetworkReply* reply = m_nam->get(makeRequest(url, false));
    attachResponseSizeGuard(reply, kMaxJsonResponseBytes);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 403) {
            emit marsWeatherReady({}, "NASA API key missing or invalid — add a free key in Preferences (api.nasa.gov).");
            return;
        }
        if (status == 429) {
            emit marsWeatherReady({}, "NASA API rate limit reached (DEMO_KEY is shared) — add a free personal key in Preferences.");
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            emit marsWeatherReady({}, QString("Mars weather unavailable (HTTP %1).").arg(status > 0 ? QString::number(status) : QStringLiteral("error")));
            return;
        }
        QByteArray data;
        if (!readBoundedReply(reply, kMaxJsonResponseBytes, data)) {
            emit marsWeatherReady({}, "Mars weather response exceeded size limit.");
            return;
        }
        MarsWeatherData mars;
        if (!parseNasaInsightMars(data, mars)) {
            emit marsWeatherReady({}, "Could not parse NASA InSight Mars weather response.");
            return;
        }
        emit marsWeatherReady(mars, QString());
    });
}

void WeatherClient::fetchSpaceWeather() {
    QUrl url("https://services.swpc.noaa.gov/products/noaa-planetary-k-index.json");
    QNetworkReply* reply = m_nam->get(makeRequest(url, false));
    attachResponseSizeGuard(reply, kMaxJsonResponseBytes);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit spaceWeatherReady({}, QString("NOAA SWPC space weather unavailable: %1").arg(reply->errorString()));
            return;
        }
        QByteArray data;
        if (!readBoundedReply(reply, kMaxJsonResponseBytes, data)) {
            emit spaceWeatherReady({}, "Space weather response exceeded size limit.");
            return;
        }
        SpaceWeatherSummary sw;
        if (!parseSwpcKpIndex(data, sw)) {
            emit spaceWeatherReady({}, "Could not parse NOAA SWPC Kp index response.");
            return;
        }
        emit spaceWeatherReady(sw, QString());
    });
}

void WeatherClient::fetchNwsAlerts(const Location& location) {
    if (!location.isValid()) return;
    QUrl url(QString("https://api.weather.gov/alerts/active?point=%1,%2")
                 .arg(location.latitude, 0, 'f', 4)
                 .arg(location.longitude, 0, 'f', 4));

    QNetworkReply* reply = m_nam->get(makeRequest(url, true));
    attachResponseSizeGuard(reply, kMaxJsonResponseBytes);
    connect(reply, &QNetworkReply::finished, this, [this, reply, locId = location.id]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit alertsReady(locId, {}, QString("NWS alerts unavailable: %1").arg(reply->errorString()));
            return;
        }
        QByteArray data;
        if (!readBoundedReply(reply, kMaxJsonResponseBytes, data)) {
            emit alertsReady(locId, {}, "NWS alerts response exceeded size limit.");
            return;
        }
        if (!QJsonDocument::fromJson(data).object().value("features").isArray()) {
            emit alertsReady(locId, {}, "Invalid weather alert response.");
            return;
        }
        QVector<WeatherAlert> alerts = parseNwsAlerts(data);
        emit alertsReady(locId, alerts, QString());
    });
}

void WeatherClient::fetchNwsRadarStation(const Location& location) {
    if (!location.isValid()) return;
    QUrl url(QString("https://api.weather.gov/points/%1,%2")
                 .arg(location.latitude, 0, 'f', 4)
                 .arg(location.longitude, 0, 'f', 4));

    QNetworkReply* reply = m_nam->get(makeRequest(url, true));
    attachResponseSizeGuard(reply, kMaxJsonResponseBytes);
    connect(reply, &QNetworkReply::finished, this, [this, reply, locId = location.id]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) return;
        QByteArray data;
        if (!readBoundedReply(reply, kMaxJsonResponseBytes, data)) return;
        QString station = parseNwsRadarStation(data);
        if (!station.isEmpty()) {
            emit radarStationDiscovered(locId, station);
        }
    });
}

void WeatherClient::fetchMediaImage(const QUrl& url, const QString& tag) {
    if (!isAllowedMediaUrl(url)) {
        emit mediaImageReady(tag, {}, {}, "Blocked disallowed media URL.");
        return;
    }
    QNetworkReply* reply = m_nam->get(makeRequest(url));
    attachResponseSizeGuard(reply, kMaxMediaResponseBytes);
    connect(reply, &QNetworkReply::finished, this, [this, reply, tag]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit mediaImageReady(tag, {}, {}, QString("Image download failed: %1").arg(reply->errorString()));
            return;
        }
        QByteArray data;
        if (!readBoundedReply(reply, kMaxMediaResponseBytes, data)) {
            emit mediaImageReady(tag, {}, {}, "Image download exceeded size limit.");
            return;
        }
        QString ct = reply->header(QNetworkRequest::ContentTypeHeader).toString();
        emit mediaImageReady(tag, data, ct, QString());
    });
}

QVector<Location> WeatherClient::parseOpenMeteoGeocoding(const QByteArray& jsonData) {
    QVector<Location> out;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return out;

    QJsonArray results = doc.object().value("results").toArray();
    for (const QJsonValue& v : results) {
        if (!v.isObject()) continue;
        QJsonObject o = v.toObject();
        Location loc;
        loc.name = o.value("name").toString();
        loc.admin1 = o.value("admin1").toString();
        loc.country = o.value("country").toString();
        loc.countryCode = o.value("country_code").toString();
        loc.timezone = o.value("timezone").toString();
        if (!o.value("latitude").isDouble() || !o.value("longitude").isDouble()) continue;
        loc.latitude = o.value("latitude").toDouble();
        loc.longitude = o.value("longitude").toDouble();
        QJsonArray postcodes = o.value("postcodes").toArray();
        if (!postcodes.isEmpty()) {
            loc.postalCode = postcodes.first().toString();
        }
        loc.id = makeLocationId(loc.name, loc.latitude, loc.longitude);
        if (loc.isValid()) {
            out.append(loc);
        }
    }
    return out;
}

QVector<Location> WeatherClient::parseZippopotam(const QByteArray& jsonData) {
    QVector<Location> out;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return out;

    QJsonObject root = doc.object();
    QString country = root.value("country").toString("United States");
    QString countryCode = root.value("country abbreviation").toString("US");
    QString postal = root.value("post code").toString();

    QJsonArray places = root.value("places").toArray();
    for (const QJsonValue& v : places) {
        if (!v.isObject()) continue;
        QJsonObject o = v.toObject();
        Location loc;
        loc.name = o.value("place name").toString();
        loc.admin1 = o.value("state").toString();
        loc.country = country;
        loc.countryCode = countryCode;
        loc.postalCode = postal;
        bool latOk = false;
        bool lonOk = false;
        loc.latitude = o.value("latitude").toString().toDouble(&latOk);
        loc.longitude = o.value("longitude").toString().toDouble(&lonOk);
        if (!latOk || !lonOk) continue;
        loc.id = makeLocationId(loc.name, loc.latitude, loc.longitude);
        if (loc.isValid()) {
            out.append(loc);
        }
    }
    return out;
}

bool WeatherClient::parseOpenMeteoForecast(const QByteArray& jsonData, WeatherSnapshot& outSnapshot) {
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return false;

    QJsonObject root = doc.object();
    outSnapshot.timezoneAbbrev = root.value("timezone_abbreviation").toString();
    if (outSnapshot.location.timezone.isEmpty()) {
        outSnapshot.location.timezone = root.value("timezone").toString();
    }

    QJsonObject cur = root.value("current").toObject();
    if (!cur.value("temperature_2m").isDouble()) return false;

    // Open-Meteo sends city wall times without offsets. Parse independently of host DST.
    const QTimeZone zone(root.value("timezone").toString(outSnapshot.location.timezone).toUtf8());
    const auto cityTime = [&zone](const QString& value) {
        const auto wall = QDateTime::fromString(value + "Z", Qt::ISODate);
        if (!wall.isValid()) return QDateTime();
        return QDateTime(wall.date(), wall.time(), zone.isValid() ? zone : QTimeZone::utc());
    };
    const auto observed = cityTime(cur.value("time").toString());
    if (!observed.isValid()) return false;

    CurrentConditions& c = outSnapshot.current;
    c.valid = true;
    c.observedAt = observed;
    c.temperatureC = cur.value("temperature_2m").toDouble();
    c.apparentTempC = cur.value("apparent_temperature").toDouble();
    c.humidityPercent = cur.value("relative_humidity_2m").toInt();
    c.precipitationMm = cur.value("precipitation").toDouble();
    c.weatherCode = cur.value("weather_code").toInt(-1);
    c.cloudCoverPercent = cur.value("cloud_cover").toInt();
    c.pressureHpa = cur.value("pressure_msl").toDouble();
    c.windSpeedKmh = cur.value("wind_speed_10m").toDouble();
    c.windGustsKmh = cur.value("wind_gusts_10m").toDouble();
    c.windDirectionDeg = cur.value("wind_direction_10m").toInt();
    c.isDay = (cur.value("is_day").toInt(1) != 0);

    // Hourly
    outSnapshot.hourly.clear();
    QJsonObject hourly = root.value("hourly").toObject();
    QJsonArray hTimes = hourly.value("time").toArray();
    QJsonArray hTemps = hourly.value("temperature_2m").toArray();
    QJsonArray hProbs = hourly.value("precipitation_probability").toArray();
    QJsonArray hCodes = hourly.value("weather_code").toArray();
    QJsonArray hIsDay = hourly.value("is_day").toArray();

    int hCount = hTimes.size();
    for (int i = 0; i < hCount; ++i) {
        HourlyForecast hf;
        hf.time = cityTime(hTimes[i].toString());
        if (!hf.time.isValid() || hf.time.secsTo(observed) >= 3600 || !hTemps.at(i).isDouble()) continue;
        hf.temperatureC = hTemps.at(i).toDouble();
        hf.precipProbability = (i < hProbs.size()) ? hProbs[i].toInt() : 0;
        hf.weatherCode = (i < hCodes.size()) ? hCodes[i].toInt(-1) : -1;
        hf.isDay = (i < hIsDay.size()) ? (hIsDay[i].toInt(1) != 0) : true;
        outSnapshot.hourly.append(hf);
    }

    // Daily
    outSnapshot.daily.clear();
    QJsonObject daily = root.value("daily").toObject();
    QJsonArray dTimes = daily.value("time").toArray();
    QJsonArray dCodes = daily.value("weather_code").toArray();
    QJsonArray dMax = daily.value("temperature_2m_max").toArray();
    QJsonArray dMin = daily.value("temperature_2m_min").toArray();
    QJsonArray dRise = daily.value("sunrise").toArray();
    QJsonArray dSet = daily.value("sunset").toArray();
    QJsonArray dPrecip = daily.value("precipitation_sum").toArray();
    QJsonArray dProb = daily.value("precipitation_probability_max").toArray();
    QJsonArray dWind = daily.value("wind_speed_10m_max").toArray();
    QJsonArray dUv = daily.value("uv_index_max").toArray();

    int dCount = dTimes.size();
    for (int i = 0; i < dCount; ++i) {
        DailyForecast df;
        df.date = QDate::fromString(dTimes[i].toString(), Qt::ISODate);
        df.weatherCode = (i < dCodes.size()) ? dCodes[i].toInt(-1) : -1;
        df.tempMaxC = (i < dMax.size()) ? dMax[i].toDouble() : 0.0;
        df.tempMinC = (i < dMin.size()) ? dMin[i].toDouble() : 0.0;
        df.sunriseIso = (i < dRise.size()) ? dRise[i].toString() : QString();
        df.sunsetIso = (i < dSet.size()) ? dSet[i].toString() : QString();
        df.precipitationSumMm = (i < dPrecip.size()) ? dPrecip[i].toDouble() : 0.0;
        df.precipProbabilityMax = (i < dProb.size()) ? dProb[i].toInt() : 0;
        df.windSpeedMaxKmh = (i < dWind.size()) ? dWind[i].toDouble() : 0.0;
        df.uvIndexMax = (i < dUv.size()) ? dUv[i].toDouble() : 0.0;
        outSnapshot.daily.append(df);
    }

    return true;
}

QVector<WeatherAlert> WeatherClient::parseNwsAlerts(const QByteArray& jsonData) {
    QVector<WeatherAlert> alerts;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return alerts;

    QJsonArray features = doc.object().value("features").toArray();
    for (const QJsonValue& v : features) {
        if (!v.isObject()) continue;
        QJsonObject props = v.toObject().value("properties").toObject();
        if (props.isEmpty()) continue;

        WeatherAlert a;
        a.id = props.value("id").toString();
        a.event = props.value("event").toString("Weather Alert");
        a.severity = props.value("severity").toString("Unknown");
        a.urgency = props.value("urgency").toString();
        a.certainty = props.value("certainty").toString();
        a.headline = props.value("headline").toString();
        a.description = props.value("description").toString();
        a.instruction = props.value("instruction").toString();
        a.areaDesc = props.value("areaDesc").toString();
        a.senderName = props.value("senderName").toString();
        a.effective = QDateTime::fromString(props.value("effective").toString(), Qt::ISODate);
        a.expires = QDateTime::fromString(props.value("expires").toString(), Qt::ISODate);
        a.source = "NOAA / National Weather Service";
        a.providerId = "nws";

        QJsonObject geom = v.toObject().value("geometry").toObject();
        QString gType = geom.value("type").toString();
        auto extractRing = [](const QJsonArray& arr) {
            QVector<QPointF> ring;
            ring.reserve(arr.size());
            for (const QJsonValue& ptVal : arr) {
                QJsonArray pair = ptVal.toArray();
                if (pair.size() >= 2) {
                    double lon = pair[0].toDouble();
                    double lat = pair[1].toDouble();
                    if (isValidCoordinates(lat, lon)) ring.append(QPointF(lon, lat));
                }
            }
            return ring;
        };
        if (gType == "Polygon") {
            QJsonArray rings = geom.value("coordinates").toArray();
            if (!rings.isEmpty()) {
                auto outer = extractRing(rings[0].toArray());
                if (outer.size() >= 3) a.polygonRings.append(outer);
            }
        } else if (gType == "MultiPolygon") {
            for (const QJsonValue& pv : geom.value("coordinates").toArray()) {
                QJsonArray rings = pv.toArray();
                if (!rings.isEmpty()) {
                    auto outer = extractRing(rings[0].toArray());
                    if (outer.size() >= 3) a.polygonRings.append(outer);
                }
            }
        }
        alerts.append(a);
    }
    return alerts;
}

namespace {

bool extractAlertRings(const QJsonObject& geom, bool swapLatLon, QVector<QVector<QPointF>>& outRings) {
    QString type = geom.value("type").toString();
    QJsonValue coords = geom.value("coordinates");
    auto readRing = [swapLatLon](const QJsonArray& arr) {
        QVector<QPointF> ring;
        ring.reserve(arr.size());
        for (const QJsonValue& ptVal : arr) {
            QJsonArray pair = ptVal.toArray();
            if (pair.size() >= 2) {
                double a = pair[0].toDouble();
                double b = pair[1].toDouble();
                double lon = swapLatLon ? b : a;
                double lat = swapLatLon ? a : b;
                if (isValidCoordinates(lat, lon)) ring.append(QPointF(lon, lat));
            }
        }
        return ring;
    };
    if (type == "Polygon") {
        QJsonArray rings = coords.toArray();
        if (!rings.isEmpty()) {
            auto outer = readRing(rings[0].toArray());
            if (outer.size() >= 3) outRings.append(outer);
        }
    } else if (type == "MultiPolygon") {
        for (const QJsonValue& pv : coords.toArray()) {
            QJsonArray rings = pv.toArray();
            if (!rings.isEmpty()) {
                auto outer = readRing(rings[0].toArray());
                if (outer.size() >= 3) outRings.append(outer);
            }
        }
    }
    return !outRings.isEmpty();
}

bool pointInAnyRing(double lon, double lat, const QVector<QVector<QPointF>>& rings) {
    QPointF pt(lon, lat);
    for (const auto& ring : rings) {
        if (pointInRing(pt, ring)) return true;
    }
    return false;
}

QString capitalizeFirst(const QString& s) {
    if (s.isEmpty()) return s;
    return s.left(1).toUpper() + s.mid(1);
}

QString mapEcccSeverity(const QJsonObject& p) {
    const QString risk = p.value("risk_colour_en").toString().toLower();
    if (risk == "red") return "Extreme";
    if (risk == "orange") return "Severe";
    if (risk == "yellow") return "Moderate";
    const QString atype = p.value("alert_type").toString().toLower();
    if (atype == "warning") return "Severe";
    if (atype == "watch") return "Moderate";
    if (atype == "statement" || atype == "advisory" || atype == "information") return "Minor";
    return "Unknown";
}

} // namespace

QVector<WeatherAlert> WeatherClient::parseEcccAlerts(const QByteArray& jsonData, double lat, double lon,
                                                     const QDateTime& nowUtc) {
    QVector<WeatherAlert> alerts;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return alerts;

    const QDateTime refTime = nowUtc.isValid() ? nowUtc.toUTC() : QDateTime::currentDateTimeUtc();
    QJsonArray features = doc.object().value("features").toArray();
    for (const QJsonValue& v : features) {
        if (!v.isObject()) continue;
        QJsonObject feat = v.toObject();
        QJsonObject p = feat.value("properties").toObject();
        if (p.isEmpty()) continue;

        const QString status = p.value("status_en").toString().toLower();
        if (status == "ended" || status == "cancelled" || status == "canceled") continue;

        QString expStr = p.value("expiration_datetime").toString();
        if (expStr.isEmpty()) expStr = p.value("event_end_datetime").toString();
        QDateTime expDt = QDateTime::fromString(expStr, Qt::ISODate).toUTC();
        if (expDt.isValid() && expDt <= refTime) continue;

        QVector<QVector<QPointF>> rings;
        if (!extractAlertRings(feat.value("geometry").toObject(), false, rings)) continue;
        if (!pointInAnyRing(lon, lat, rings)) continue;

        const QString areaName = p.value("feature_name_en").toString();
        const QString province = p.value("province").toString();
        const QString eventName = capitalizeFirst(p.value("alert_name_en").toString("Weather alert"));
        const QString shortName = capitalizeFirst(p.value("alert_short_name_en").toString("Alert"));

        WeatherAlert a;
        a.id = QString("eccc-%1-%2-%3")
                   .arg(p.value("alert_code").toString("X"),
                        p.value("feature_id").toString(areaName),
                        p.value("publication_datetime").toString());
        a.event = eventName;
        a.severity = mapEcccSeverity(p);
        a.headline = areaName.isEmpty() ? shortName : QString("%1 — %2").arg(shortName, areaName);
        a.description = p.value("alert_text_en").toString();
        a.areaDesc = province.isEmpty() ? areaName : (areaName.isEmpty() ? province : areaName + ", " + province);
        a.senderName = "Environment and Climate Change Canada";
        a.effective = QDateTime::fromString(p.value("publication_datetime").toString(), Qt::ISODate);
        a.expires = expDt;
        a.source = "Environment and Climate Change Canada (MSC GeoMet)";
        a.providerId = "eccc";
        a.polygonRings = rings;
        alerts.append(a);
    }
    return alerts;
}

QVector<WeatherAlert> WeatherClient::parseDwdAlerts(const QByteArray& jsonData, double lat, double lon,
                                                    const QDateTime& nowUtc) {
    QVector<WeatherAlert> alerts;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return alerts;

    const QDateTime refTime = nowUtc.isValid() ? nowUtc.toUTC() : QDateTime::currentDateTimeUtc();
    static const QStringList kValidSev = {"Extreme", "Severe", "Moderate", "Minor"};
    QJsonArray features = doc.object().value("features").toArray();
    for (const QJsonValue& v : features) {
        if (!v.isObject()) continue;
        QJsonObject feat = v.toObject();
        QJsonObject p = feat.value("properties").toObject();
        if (p.isEmpty()) continue;

        QString expStr = p.value("EXPIRES").toString();
        QDateTime expDt = QDateTime::fromString(expStr, Qt::ISODate).toUTC();
        if (expDt.isValid() && expDt <= refTime) continue;

        // DWD WFS 2.0 + EPSG:4326 returns [lat, lon] coordinate pairs — swap to [lon, lat]
        QVector<QVector<QPointF>> rings;
        if (!extractAlertRings(feat.value("geometry").toObject(), true, rings)) continue;
        if (!pointInAnyRing(lon, lat, rings)) continue;

        QString sev = p.value("SEVERITY").toString();
        if (!kValidSev.contains(sev)) sev = "Unknown";
        QString event = p.value("EC_GROUP").toString();
        if (event.isEmpty()) event = "Weather Alert";
        QString headline = p.value("HEADLINE").toString();
        if (headline.isEmpty()) headline = event;
        QString idPart = p.value("ID_ALERT").toString();
        if (idPart.isEmpty()) idPart = p.value("ID").toVariant().toString();
        if (idPart.isEmpty()) idPart = "X";

        QString effStr = p.value("ONSET").toString();
        if (effStr.isEmpty()) effStr = p.value("EFFECTIVE").toString();

        WeatherAlert a;
        a.id = QString("dwd-%1").arg(idPart);
        a.event = event;
        a.severity = sev;
        a.headline = headline;
        a.areaDesc = p.value("SENDERNAME").toString();
        a.senderName = "Deutscher Wetterdienst (DWD)";
        a.effective = QDateTime::fromString(effStr, Qt::ISODate);
        a.expires = expDt;
        a.source = "DWD GeoServer (Autowarn_Analyse)";
        a.providerId = "dwd";
        a.polygonRings = rings;
        alerts.append(a);
    }
    return alerts;
}

bool WeatherClient::parseOpenMeteoAirQuality(const QByteArray& jsonData, AirQualityData& outAq) {
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return false;
    QJsonObject cur = doc.object().value("current").toObject();
    if (cur.isEmpty()) return false;

    outAq = AirQualityData{};
    outAq.valid = true;
    outAq.observedAt = QDateTime::fromString(cur.value("time").toString(), Qt::ISODate);

    auto readDouble = [&](const char* key, bool& hasFlag, double& dest) {
        QJsonValue val = cur.value(QLatin1String(key));
        if (val.isDouble()) {
            hasFlag = true;
            dest = val.toDouble();
        }
    };
    readDouble("us_aqi", outAq.hasUsAqi, outAq.usAqi);
    readDouble("european_aqi", outAq.hasEuropeanAqi, outAq.europeanAqi);
    readDouble("pm2_5", outAq.hasPm25, outAq.pm25);
    readDouble("pm10", outAq.hasPm10, outAq.pm10);
    readDouble("ozone", outAq.hasOzone, outAq.ozone);
    readDouble("nitrogen_dioxide", outAq.hasNo2, outAq.no2);
    readDouble("sulphur_dioxide", outAq.hasSo2, outAq.so2);
    readDouble("carbon_monoxide", outAq.hasCo, outAq.co);
    readDouble("uv_index", outAq.hasUvIndex, outAq.uvIndex);
    readDouble("dust", outAq.hasDust, outAq.dust);
    return true;
}

bool WeatherClient::parseOpenMeteoMarine(const QByteArray& jsonData, MarineData& outMarine) {
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return false;
    QJsonObject cur = doc.object().value("current").toObject();
    if (cur.isEmpty()) return false;

    outMarine = MarineData{};
    outMarine.valid = true;
    outMarine.observedAt = QDateTime::fromString(cur.value("time").toString(), Qt::ISODate);

    auto readDouble = [&](const char* key, bool& hasFlag, double& dest) {
        QJsonValue val = cur.value(QLatin1String(key));
        if (val.isDouble()) {
            hasFlag = true;
            dest = val.toDouble();
        }
    };
    auto readInt = [&](const char* key, bool& hasFlag, int& dest) {
        QJsonValue val = cur.value(QLatin1String(key));
        if (val.isDouble()) {
            hasFlag = true;
            dest = qRound(val.toDouble());
        }
    };

    readDouble("wave_height", outMarine.hasWaveHeight, outMarine.waveHeightM);
    readDouble("wave_period", outMarine.hasWavePeriod, outMarine.wavePeriodS);
    readInt("wave_direction", outMarine.hasWaveDirection, outMarine.waveDirectionDeg);
    readDouble("wind_wave_height", outMarine.hasWindWaveHeight, outMarine.windWaveHeightM);
    readDouble("swell_wave_height", outMarine.hasSwellHeight, outMarine.swellHeightM);
    readDouble("swell_wave_period", outMarine.hasSwellPeriod, outMarine.swellPeriodS);
    readInt("swell_wave_direction", outMarine.hasSwellDirection, outMarine.swellDirectionDeg);
    readDouble("sea_surface_temperature", outMarine.hasSeaSurfaceTemp, outMarine.seaSurfaceTempC);

    outMarine.hasData = outMarine.hasWaveHeight || outMarine.hasSwellHeight ||
                        outMarine.hasWindWaveHeight || outMarine.hasSeaSurfaceTemp;
    return true;
}

bool WeatherClient::parseNasaInsightMars(const QByteArray& jsonData, MarsWeatherData& outMars) {
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return false;
    QJsonObject root = doc.object();

    outMars = MarsWeatherData{};
    outMars.valid = true;

    QStringList solKeys;
    if (root.value("sol_keys").isArray()) {
        for (const QJsonValue& v : root.value("sol_keys").toArray()) {
            QString k = v.toString();
            if (!k.isEmpty()) solKeys.append(k);
        }
    } else {
        for (const QString& k : root.keys()) {
            bool ok = false;
            k.toInt(&ok);
            if (ok) solKeys.append(k);
        }
    }

    std::sort(solKeys.begin(), solKeys.end(), [](const QString& a, const QString& b) {
        return a.toInt() > b.toInt();
    });

    for (const QString& key : solKeys) {
        QJsonObject s = root.value(key).toObject();
        if (s.isEmpty()) continue;
        MarsSol sol;
        sol.sol = key;
        sol.firstUtc = s.value("First_UTC").toString();
        sol.lastUtc = s.value("Last_UTC").toString();
        sol.season = s.value("Season").toString();

        if (s.value("AT").isObject()) {
            QJsonObject at = s.value("AT").toObject();
            if (at.value("av").isDouble()) {
                sol.hasTemp = true;
                sol.tempAvgC = at.value("av").toDouble();
                sol.tempMinC = at.value("mn").toDouble(sol.tempAvgC);
                sol.tempMaxC = at.value("mx").toDouble(sol.tempAvgC);
            }
        }
        if (s.value("PRE").isObject()) {
            QJsonObject pre = s.value("PRE").toObject();
            if (pre.value("av").isDouble()) {
                sol.hasPressure = true;
                sol.pressureAvgPa = pre.value("av").toDouble();
            }
        }
        if (s.value("HWS").isObject()) {
            QJsonObject hws = s.value("HWS").toObject();
            if (hws.value("av").isDouble()) {
                sol.hasWind = true;
                sol.windAvgMs = hws.value("av").toDouble();
            }
        }
        if (s.value("WD").isObject()) {
            sol.windDirection = s.value("WD").toObject().value("most_common").toObject().value("compass_point").toString();
        }
        outMars.sols.append(sol);
    }
    return true;
}

namespace {
// Reads a Kp value that may be a JSON number or a numeric string.
bool readKpValue(const QJsonValue& v, double& outKp) {
    bool ok = false;
    double kp = 0.0;
    if (v.isDouble()) {
        kp = v.toDouble();
        ok = true;
    } else if (v.isString()) {
        kp = v.toString().trimmed().toDouble(&ok);
    }
    if (!ok || !std::isfinite(kp)) return false;
    outKp = kp;
    return true;
}
} // namespace

bool WeatherClient::parseSwpcKpIndex(const QByteArray& jsonData, SpaceWeatherSummary& outSpace) {
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isArray()) return false;
    QJsonArray rows = doc.array();
    // Current NOAA SWPC format: array of objects
    //   [{"time_tag":"2026-12-20T21:00:00","Kp":3.00,"a_running":15,"station_count":7}, ...]
    // Legacy format: array of arrays with a header row
    //   [["time_tag", "Kp", "a_running", "station_count"], [...], ...]
    // Take the latest valid numeric row from the end.
    for (int i = static_cast<int>(rows.size()) - 1; i >= 0; --i) {
        const QJsonValue entry = rows[i];
        QString timeTag;
        double kp = 0.0;
        bool ok = false;
        if (entry.isObject()) {
            const QJsonObject obj = entry.toObject();
            timeTag = obj.value("time_tag").toString();
            for (const char* key : {"Kp", "kp_index", "kp", "KP"}) {
                if (obj.contains(QLatin1String(key)) && readKpValue(obj.value(QLatin1String(key)), kp)) {
                    ok = true;
                    break;
                }
            }
        } else if (entry.isArray() && i >= 1) {
            const QJsonArray row = entry.toArray();
            if (row.size() >= 2) {
                timeTag = row[0].toString();
                ok = readKpValue(row[1], kp);
            }
        }
        if (!ok) continue;
        outSpace.valid = true;
        outSpace.observedUtc = timeTag;
        outSpace.kpIndex = kp;
        outSpace.geomagneticScale = geomagneticScaleForKp(kp);
        return true;
    }
    return false;
}

QString WeatherClient::parseNwsRadarStation(const QByteArray& jsonData) {
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return QString();
    return sanitizeRadarStationCode(
        doc.object().value("properties").toObject().value("radarStation").toString());
}

} // namespace fw
