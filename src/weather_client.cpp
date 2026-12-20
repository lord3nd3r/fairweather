#include "weather_client.h"
#include "weather_utils.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUrlQuery>

namespace fw {

WeatherClient::WeatherClient(QObject* parent)
    : QObject(parent),
      m_nam(new QNetworkAccessManager(this)) {}

QNetworkRequest WeatherClient::makeRequest(const QUrl& url, bool isNws) const {
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QString("Fairweather/%1 (Linux Desktop Weather App)").arg(kAppVersion));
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

    if (location.isUS()) {
        fetchNwsAlerts(location);
        if (location.radarStation.isEmpty()) {
            fetchNwsRadarStation(location);
        }
    }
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
    if (cur.isEmpty()) return false;

    CurrentConditions& c = outSnapshot.current;
    c.valid = true;
    c.observedAt = QDateTime::fromString(cur.value("time").toString(), Qt::ISODate);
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
        hf.time = QDateTime::fromString(hTimes[i].toString(), Qt::ISODate);
        hf.temperatureC = (i < hTemps.size()) ? hTemps[i].toDouble() : 0.0;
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
        alerts.append(a);
    }
    return alerts;
}

QString WeatherClient::parseNwsRadarStation(const QByteArray& jsonData) {
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return QString();
    return sanitizeRadarStationCode(
        doc.object().value("properties").toObject().value("radarStation").toString());
}

} // namespace fw
