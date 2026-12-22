#include "weather_utils.h"

#include <QStringList>
#include <QTimeZone>
#include <QtMath>
#include <QNetworkReply>
#include <QRegularExpression>
#include <cmath>

namespace fw {

QString weatherCodeDescription(int wmoCode) {
    switch (wmoCode) {
        case 0: return "Clear sky";
        case 1: return "Mainly clear";
        case 2: return "Partly cloudy";
        case 3: return "Overcast";
        case 45: return "Fog";
        case 48: return "Depositing rime fog";
        case 51: return "Light drizzle";
        case 53: return "Moderate drizzle";
        case 55: return "Dense drizzle";
        case 56: return "Light freezing drizzle";
        case 57: return "Dense freezing drizzle";
        case 61: return "Slight rain";
        case 63: return "Moderate rain";
        case 65: return "Heavy rain";
        case 66: return "Light freezing rain";
        case 67: return "Heavy freezing rain";
        case 71: return "Slight snowfall";
        case 73: return "Moderate snowfall";
        case 75: return "Heavy snowfall";
        case 77: return "Snow grains";
        case 80: return "Slight rain showers";
        case 81: return "Moderate rain showers";
        case 82: return "Violent rain showers";
        case 85: return "Slight snow showers";
        case 86: return "Heavy snow showers";
        case 95: return "Thunderstorm";
        case 96: return "Thunderstorm with slight hail";
        case 99: return "Thunderstorm with heavy hail";
        default: return "Unknown conditions";
    }
}

WeatherCategory weatherCodeCategory(int wmoCode) {
    switch (wmoCode) {
        case 0:
        case 1: return WeatherCategory::Clear;
        case 2: return WeatherCategory::PartlyCloudy;
        case 3: return WeatherCategory::Overcast;
        case 45:
        case 48: return WeatherCategory::Fog;
        case 51:
        case 53:
        case 55: return WeatherCategory::Drizzle;
        case 56:
        case 57:
        case 66:
        case 67: return WeatherCategory::FreezingRain;
        case 61:
        case 63:
        case 65: return WeatherCategory::Rain;
        case 71:
        case 73:
        case 75:
        case 77:
        case 85:
        case 86: return WeatherCategory::Snow;
        case 80:
        case 81:
        case 82: return WeatherCategory::Showers;
        case 95:
        case 96:
        case 99: return WeatherCategory::Thunderstorm;
        default: return WeatherCategory::Unknown;
    }
}

QString compassDirection(int degrees) {
    static const char* dirs[] = {
        "N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE",
        "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"
    };
    int normalized = ((degrees % 360) + 360) % 360;
    int idx = static_cast<int>(std::floor((normalized + 11.25) / 22.5)) % 16;
    return QString::fromLatin1(dirs[idx]);
}

double celsiusToFahrenheit(double c) {
    return c * 9.0 / 5.0 + 32.0;
}

double kmhToMph(double kmh) {
    return kmh * 0.6213711922;
}

double hpaToInHg(double hpa) {
    return hpa * 0.0295299831;
}

double mmToInches(double mm) {
    return mm / 25.4;
}

double calculateDewPointC(double tempC, int humidityPercent) {
    double rh = qBound(1.0, static_cast<double>(humidityPercent), 100.0);
    constexpr double a = 17.625;
    constexpr double b = 243.04;
    double gamma = std::log(rh / 100.0) + (a * tempC) / (b + tempC);
    return (b * gamma) / (a - gamma);
}

QString formatTemp(double tempC, UnitSystem units, int decimals) {
    if (units == UnitSystem::US) {
        return QString("%1°F").arg(celsiusToFahrenheit(tempC), 0, 'f', decimals);
    }
    return QString("%1°C").arg(tempC, 0, 'f', decimals);
}

QString formatTempShort(double tempC, UnitSystem units) {
    double val = (units == UnitSystem::US) ? celsiusToFahrenheit(tempC) : tempC;
    return QString("%1°").arg(qRound(val));
}

QString formatWind(double kmh, int directionDeg, UnitSystem units) {
    return QString("%1 %2").arg(compassDirection(directionDeg), formatWindSpeed(kmh, units));
}

QString formatWindSpeed(double kmh, UnitSystem units) {
    if (units == UnitSystem::US) {
        return QString("%1 mph").arg(qRound(kmhToMph(kmh)));
    }
    return QString("%1 km/h").arg(qRound(kmh));
}

QString formatPressure(double hpa, UnitSystem units) {
    if (units == UnitSystem::US) {
        return QString("%1 inHg").arg(hpaToInHg(hpa), 0, 'f', 2);
    }
    return QString("%1 hPa").arg(hpa, 0, 'f', 1);
}

QString formatPrecip(double mm, UnitSystem units) {
    if (units == UnitSystem::US) {
        return QString("%1 in").arg(mmToInches(mm), 0, 'f', 2);
    }
    return QString("%1 mm").arg(mm, 0, 'f', 1);
}

QString formatWaveHeight(double meters, UnitSystem units) {
    if (units == UnitSystem::US) {
        return QString("%1 ft").arg(meters * 3.28084, 0, 'f', 1);
    }
    return QString("%1 m").arg(meters, 0, 'f', 1);
}

QString usAqiCategory(double aqi) {
    if (aqi <= 50.0) return "Good";
    if (aqi <= 100.0) return "Moderate";
    if (aqi <= 150.0) return "Unhealthy for Sensitive Groups";
    if (aqi <= 200.0) return "Unhealthy";
    if (aqi <= 300.0) return "Very Unhealthy";
    return "Hazardous";
}

QString europeanAqiCategory(double aqi) {
    if (aqi <= 20.0) return "Good";
    if (aqi <= 40.0) return "Fair";
    if (aqi <= 60.0) return "Moderate";
    if (aqi <= 80.0) return "Poor";
    if (aqi <= 100.0) return "Very Poor";
    return "Extremely Poor";
}

QString geomagneticScaleForKp(double kp) {
    if (kp >= 9.0) return "G5 Extreme Storm";
    if (kp >= 8.0) return "G4 Severe Storm";
    if (kp >= 7.0) return "G3 Strong Storm";
    if (kp >= 6.0) return "G2 Moderate Storm";
    if (kp >= 5.0) return "G1 Minor Storm";
    if (kp >= 4.0) return "Active (G0)";
    if (kp >= 3.0) return "Unsettled (G0)";
    return "Quiet (G0)";
}

AlertProviderId alertProviderForCountry(const QString& countryCode, const QString& country) {
    const QString code = countryCode.trimmed().toUpper();
    if (code == "US" || country.compare("United States", Qt::CaseInsensitive) == 0) {
        return AlertProviderId::Nws;
    }
    if (code == "CA" || country.compare("Canada", Qt::CaseInsensitive) == 0) {
        return AlertProviderId::Eccc;
    }
    if (code == "DE" || country.compare("Germany", Qt::CaseInsensitive) == 0) {
        return AlertProviderId::Dwd;
    }
    return AlertProviderId::None;
}

QString alertProviderLabel(AlertProviderId id) {
    switch (id) {
        case AlertProviderId::Nws:  return "NOAA / National Weather Service (US)";
        case AlertProviderId::Eccc: return "Environment and Climate Change Canada (CA)";
        case AlertProviderId::Dwd:  return "Deutscher Wetterdienst (DE)";
        case AlertProviderId::None: return "No regional alert provider";
    }
    return "No regional alert provider";
}

RadarSource defaultRadarSourceForLocation(const Location& loc) {
    if (loc.isUS()) return RadarSource::IemNexrad;
    if (loc.isCanada()) return RadarSource::EcccWms;
    if (loc.isGermany()) return RadarSource::DwdWms;
    return RadarSource::RainViewer;
}

QString gibsSatelliteLayerForLongitude(double lon, QString* outSatName) {
    if (!std::isfinite(lon)) return {};
    struct SatDef { const char* name; double subLon; const char* layer; };
    static const SatDef kSats[] = {
        {"GOES-East", -75.2, "GOES-East_ABI_Band13_Clean_Infrared"},
        {"GOES-West", -137.0, "GOES-West_ABI_Band13_Clean_Infrared"},
        {"Himawari", 140.7, "Himawari_AHI_Band13_Clean_Infrared"},
    };
    auto angDist = [](double a, double b) {
        double d = std::fmod(std::fabs(a - b), 360.0);
        return d > 180.0 ? 360.0 - d : d;
    };
    const SatDef* best = nullptr;
    double bestDist = 1e9;
    for (const auto& s : kSats) {
        double d = angDist(lon, s.subLon);
        if (d < bestDist) {
            bestDist = d;
            best = &s;
        }
    }
    if (!best || bestDist > 70.0) return {};
    if (outSatName) *outSatName = QString::fromLatin1(best->name);
    return QString::fromLatin1(best->layer);
}

QStringList gibsTimeSlots(const QDateTime& utcNow, int count, int slotMinutes) {
    QStringList out;
    if (count <= 0 || slotMinutes <= 0) return out;
    QDateTime dt = utcNow.toUTC();
    int minute = (dt.time().minute() / slotMinutes) * slotMinutes;
    dt.setTime(QTime(dt.time().hour(), minute, 0, 0));
    out.reserve(count);
    for (int i = 0; i < count; ++i) {
        out.append(dt.addSecs(-static_cast<qint64>(i) * slotMinutes * 60)
                       .toString("yyyy-MM-dd'T'HH:mm:ss'Z'"));
    }
    return out;
}

QStringList gibsDateSlots(const QDateTime& utcNow, int count) {
    QStringList out;
    if (count <= 0) return out;
    QDate d = utcNow.toUTC().date();
    out.reserve(count);
    for (int i = 0; i < count; ++i) {
        out.append(d.addDays(-i).toString("yyyy-MM-dd"));
    }
    return out;
}

QUrl gibsWmtsTileUrl(const QString& layer, const QString& timeStr, int z, int x, int y) {
    const int level = layer == "MODIS_Terra_NDSI_Snow_Cover" ? 8 : 6;
    return QUrl(QString("https://gibs.earthdata.nasa.gov/wmts/epsg3857/best/%1/default/%2/GoogleMapsCompatible_Level%3/%4/%5/%6.png")
                    .arg(layer, timeStr)
                    .arg(level)
                    .arg(z)
                    .arg(y)
                    .arg(x));
}

MoonInfo calculateMoonInfo(const QDateTime& utcTime) {
    // Synodic month reference: known New Moon on 2000-01-06 18:14:00 UTC
    const QDateTime epoch(QDate(2000, 1, 6), QTime(18, 14, 0), QTimeZone::utc());
    constexpr double synodicMonth = 29.530588853;

    QDateTime t = utcTime.toUTC();
    double daysSinceEpoch = epoch.secsTo(t) / 86400.0;
    double age = std::fmod(daysSinceEpoch, synodicMonth);
    if (age < 0.0) age += synodicMonth;

    double phase = age / synodicMonth; // 0..1
    double illumination = (1.0 - std::cos(2.0 * M_PI * phase)) * 50.0;

    MoonInfo info;
    info.phaseFraction = phase;
    info.ageDays = age;
    info.illuminationPercent = qBound(0.0, illumination, 100.0);

    if (phase < 0.03 || phase >= 0.97) {
        info.phaseName = "New Moon";
    } else if (phase < 0.22) {
        info.phaseName = "Waxing Crescent";
    } else if (phase < 0.28) {
        info.phaseName = "First Quarter";
    } else if (phase < 0.47) {
        info.phaseName = "Waxing Gibbous";
    } else if (phase < 0.53) {
        info.phaseName = "Full Moon";
    } else if (phase < 0.72) {
        info.phaseName = "Waning Gibbous";
    } else if (phase < 0.78) {
        info.phaseName = "Last Quarter";
    } else {
        info.phaseName = "Waning Crescent";
    }

    double fullTarget = synodicMonth * 0.5;
    double daysToFull = (age <= fullTarget) ? (fullTarget - age) : (synodicMonth - age + fullTarget);
    double daysToNew = synodicMonth - age;
    info.daysToFullMoon = qRound(daysToFull);
    info.daysToNewMoon = qRound(daysToNew);
    return info;
}

QString formatIsoTimeLocal(const QString& isoString) {
    // Open-Meteo returns local times like "2026-12-20T07:14"
    int tPos = isoString.indexOf('T');
    if (tPos < 0) return isoString;
    QTime t = QTime::fromString(isoString.mid(tPos + 1), "HH:mm");
    if (!t.isValid()) return isoString.mid(tPos + 1);
    return t.toString("h:mm AP");
}

QString calculateDayLength(const QString& sunriseIso, const QString& sunsetIso) {
    int t1 = sunriseIso.indexOf('T');
    int t2 = sunsetIso.indexOf('T');
    if (t1 < 0 || t2 < 0) return "--";
    QTime rise = QTime::fromString(sunriseIso.mid(t1 + 1), "HH:mm");
    QTime set = QTime::fromString(sunsetIso.mid(t2 + 1), "HH:mm");
    if (!rise.isValid() || !set.isValid()) return "--";
    int secs = rise.secsTo(set);
    if (secs < 0) secs += 86400;
    int hrs = secs / 3600;
    int mins = (secs % 3600) / 60;
    return QString("%1h %2m").arg(hrs).arg(mins);
}

QString buildDayPlainForecast(const DailyForecast& day, UnitSystem units, bool isToday) {
    QString dayLabel = isToday ? "Today" : day.date.toString("dddd, MMM d");
    QString cond = weatherCodeDescription(day.weatherCode).toLower();
    QString highStr = formatTemp(day.tempMaxC, units, 0);
    QString lowStr = formatTemp(day.tempMinC, units, 0);

    QStringList sentences;
    sentences << QString("%1: Expect %2 with a high near %3 and a low around %4.")
                     .arg(dayLabel, cond, highStr, lowStr);

    if (day.precipProbabilityMax >= 20 || day.precipitationSumMm >= 0.5) {
        if (day.precipitationSumMm >= 0.5) {
            sentences << QString("Chance of precipitation is %1% (around %2 expected).")
                             .arg(day.precipProbabilityMax)
                             .arg(formatPrecip(day.precipitationSumMm, units));
        } else {
            sentences << QString("Chance of precipitation is %1%.").arg(day.precipProbabilityMax);
        }
    } else {
        sentences << "Conditions should stay mostly dry.";
    }

    if (day.windSpeedMaxKmh >= 30.0) {
        sentences << QString("Breezy, with winds up to %1.").arg(formatWindSpeed(day.windSpeedMaxKmh, units));
    } else if (day.windSpeedMaxKmh >= 15.0) {
        sentences << QString("Winds around %1.").arg(formatWindSpeed(day.windSpeedMaxKmh, units));
    } else {
        sentences << QString("Light winds up to %1.").arg(formatWindSpeed(day.windSpeedMaxKmh, units));
    }

    if (day.uvIndexMax >= 6.0) {
        sentences << QString("High UV index (%1).").arg(day.uvIndexMax, 0, 'f', 1);
    }

    return sentences.join(" ");
}

QString buildMultiDayPlainSummary(const WeatherSnapshot& snap, UnitSystem units) {
    if (!snap.hasData() || snap.daily.isEmpty()) {
        return "Weather forecast data is not yet available for this location.";
    }

    QStringList paragraphs;
    paragraphs << QString("Currently in %1: %2 and %3 (feels like %4). Humidity is %5%, with %6 winds.")
                      .arg(snap.location.displayName(),
                           weatherCodeDescription(snap.current.weatherCode),
                           formatTemp(snap.current.temperatureC, units, 0),
                           formatTemp(snap.current.apparentTempC, units, 0))
                      .arg(snap.current.humidityPercent)
                      .arg(formatWind(snap.current.windSpeedKmh, snap.current.windDirectionDeg, units));

    for (int i = 0; i < snap.daily.size(); ++i) {
        paragraphs << buildDayPlainForecast(snap.daily[i], units, i == 0);
    }
    return paragraphs.join("\n\n");
}

QString makeLocationId(const QString& name, double lat, double lon) {
    return QString("%1_%2_%3")
        .arg(name.toLower().simplified().replace(' ', '_'))
        .arg(lat, 0, 'f', 3)
        .arg(lon, 0, 'f', 3);
}


bool isValidRadarStationCode(const QString& code) {
    static const QRegularExpression re("^[A-Za-z0-9]{3,5}$");
    return re.match(code.trimmed()).hasMatch();
}

QString sanitizeRadarStationCode(const QString& code) {
    QString trimmed = code.trimmed().toUpper();
    return isValidRadarStationCode(trimmed) ? trimmed : QString();
}

bool isAllowedRainViewerHost(const QString& hostUrl) {
    QUrl url(hostUrl.trimmed());
    if (!url.isValid() || url.scheme().compare("https", Qt::CaseInsensitive) != 0) {
        return false;
    }
    if (!url.userInfo().isEmpty() || url.hasQuery() || url.hasFragment()) {
        return false;
    }
    if (!url.path().isEmpty() && url.path() != "/") {
        return false;
    }
    if (url.port() != -1 && url.port() != 443) {
        return false;
    }
    QString host = url.host().toLower();
    return host == "tilecache.rainviewer.com" || host.endsWith(".rainviewer.com");
}

bool isAllowedRainViewerPath(const QString& path) {
    if (path.isEmpty() || path.size() > 128) return false;
    if (path.contains("..") || path.contains("//")) return false;
    static const QRegularExpression re("^/[A-Za-z0-9/_-]+$");
    return re.match(path).hasMatch();
}

bool isAllowedMediaUrl(const QUrl& url) {
    if (!url.isValid() || url.scheme().compare("https", Qt::CaseInsensitive) != 0) {
        return false;
    }
    if (!url.userInfo().isEmpty()) {
        return false;
    }
    if (url.port() != -1 && url.port() != 443) {
        return false;
    }
    QString host = url.host().toLower();
    return host == "radar.weather.gov" || host == "cdn.star.nesdis.noaa.gov";
}

bool isAllowedTileUrl(const QUrl& url) {
    if (!url.isValid() || url.scheme().compare("https", Qt::CaseInsensitive) != 0) {
        return false;
    }
    if (!url.userInfo().isEmpty()) {
        return false;
    }
    if (url.port() != -1 && url.port() != 443) {
        return false;
    }
    const QString host = url.host().toLower();
    return host == "services.arcgisonline.com" || host == "tile.openstreetmap.org" ||
           host == "mesonet.agron.iastate.edu" ||
           host == "gibs.earthdata.nasa.gov" ||
           host == "geo.weather.gc.ca" ||
           host == "maps.dwd.de" ||
           host == "tilecache.rainviewer.com" ||
           host.endsWith(".rainviewer.com");
}

QString csvEscapeField(const QString& field) {
    QString escaped = field;
    if (!escaped.isEmpty()) {
        QChar first = escaped.at(0);
        bool needsFormulaGuard = (first == '=' || first == '+' || first == '@' ||
                                  first == '\t' || first == '\r');
        if (first == '-') {
            static const QRegularExpression safeNegativeNumber("^-[0-9]+(\\.[0-9]+)?(°[CF])?$");
            if (!safeNegativeNumber.match(escaped).hasMatch()) {
                needsFormulaGuard = true;
            }
        }
        if (needsFormulaGuard) {
            escaped.prepend('\'');
        }
    }
    escaped.replace('"', """");
    if (escaped.contains(',') || escaped.contains('"') ||
        escaped.contains('\n') || escaped.contains('\r')) {
        return '"' + escaped + '"';
    }
    return escaped;
}

void attachResponseSizeGuard(QNetworkReply* reply, qint64 maxBytes) {
    if (!reply || maxBytes <= 0) return;
    reply->setProperty("fw_oversized", false);

    QObject::connect(reply, &QNetworkReply::metaDataChanged, reply, [reply, maxBytes]() {
        bool ok = false;
        qint64 contentLength = reply->header(QNetworkRequest::ContentLengthHeader).toLongLong(&ok);
        if (ok && contentLength > maxBytes) {
            reply->setProperty("fw_oversized", true);
            reply->abort();
        }
    });

    QObject::connect(reply, &QNetworkReply::downloadProgress, reply,
                     [reply, maxBytes](qint64 bytesReceived, qint64 bytesTotal) {
                         if (bytesReceived > maxBytes || (bytesTotal > 0 && bytesTotal > maxBytes)) {
                             reply->setProperty("fw_oversized", true);
                             reply->abort();
                         }
                     });
}

bool readBoundedReply(QNetworkReply* reply, qint64 maxBytes, QByteArray& outData) {
    outData.clear();
    if (!reply || maxBytes <= 0 || reply->property("fw_oversized").toBool()) {
        return false;
    }
    QByteArray chunk = reply->read(maxBytes + 1);
    if (chunk.size() > maxBytes) {
        return false;
    }
    outData = std::move(chunk);
    return true;
}


namespace {

enum class SnarkBucket {
    Alert, Thunderstorm, HeavyRain, Drizzle, Snow, Freezing, Heat, Muggy, Windy,
    Fog, Gloomy, ClearNight, Pleasant, NoData
};

SnarkBucket snarkBucketFor(const CurrentConditions& c, bool hasAlert) {
    if (!c.valid) return SnarkBucket::NoData;
    if (hasAlert) return SnarkBucket::Alert;
    const WeatherCategory cat = weatherCodeCategory(c.weatherCode);
    switch (cat) {
        case WeatherCategory::Thunderstorm: return SnarkBucket::Thunderstorm;
        case WeatherCategory::Snow: return SnarkBucket::Snow;
        case WeatherCategory::FreezingRain: return SnarkBucket::Freezing;
        case WeatherCategory::Rain:
        case WeatherCategory::Showers: return SnarkBucket::HeavyRain;
        case WeatherCategory::Drizzle: return SnarkBucket::Drizzle;
        default: break;
    }
    if (c.temperatureC <= -10.0) return SnarkBucket::Snow;
    if (c.temperatureC >= 32.0) return SnarkBucket::Heat;
    if (c.temperatureC >= 24.0 && c.humidityPercent >= 75) return SnarkBucket::Muggy;
    if (c.windSpeedKmh >= 40.0 || c.windGustsKmh >= 60.0) return SnarkBucket::Windy;
    if (cat == WeatherCategory::Fog) return SnarkBucket::Fog;
    if (cat == WeatherCategory::Overcast) return SnarkBucket::Gloomy;
    if (!c.isDay && (cat == WeatherCategory::Clear || cat == WeatherCategory::PartlyCloudy)) return SnarkBucket::ClearNight;
    return SnarkBucket::Pleasant;
}

QStringList snarkLines(SnarkBucket b) {
    switch (b) {
        case SnarkBucket::Alert:
            return {
                "The weather service issued an alert, which is its polite way of saying \"maybe stay inside, genius.\"",
                "There's an active weather alert. No, checking it again won't make it nicer. Go read it.",
                "Somewhere a meteorologist is waving a red flag at you specifically. The Alerts tab has the details.",
                "Active alert in effect. Your umbrella has filed for early retirement.",
                "The sky has officially filed a complaint. Read the alert before you argue with it.",
            };
        case SnarkBucket::Thunderstorm:
            return {
                "Thunderstorms. The sky is doing its best impression of a rock concert you didn't buy tickets for.",
                "Lightning, thunder, drama. Honestly, the clouds are showing off.",
                "It's storming. Yes, the dog already knows. Yes, the dog is under the couch.",
                "Nature is bowling upstairs again. Try not to be the pin.",
                "Thunderstorms today. Great day to discover you own board games.",
            };
        case SnarkBucket::HeavyRain:
            return {
                "It's raining hard enough that ducks are filing noise complaints.",
                "Rain. Lots of it. Your shoes have officially become boats.",
                "The sky is emptying its pockets all over your plans.",
                "Heavy rain today. Somewhere, a gutter is having the best day of its life.",
                "Bring an umbrella, a raincoat, and a backup umbrella. Then bring a towel.",
            };
        case SnarkBucket::Drizzle:
            return {
                "Drizzle: rain that can't commit. Much like your plans for the weekend.",
                "It's not raining, it's just aggressively misting at you.",
                "Drizzle today. Just enough to ruin your hair, not enough to justify an umbrella.",
                "The sky is spitting. Rude.",
            };
        case SnarkBucket::Snow:
            return {
                "Snow. Congratulations, you're living inside a snow globe, and someone keeps shaking it.",
                "It's snowing. Your driveway has already started writing its resignation letter.",
                "Snow today. Hope you like scraping, shoveling, and questioning your life choices.",
                "Winter called. It wants its dramatic entrance back.",
                "Bundle up. The snowflakes are cute; the wind chill is not.",
            };
        case SnarkBucket::Freezing:
            return {
                "Freezing rain: all the misery of rain, plus a complimentary ice rink on every surface.",
                "It's icy out there. Sidewalks have become slip-and-slides nobody asked for.",
                "Freezing conditions. Walk like a penguin and pretend it's a lifestyle choice.",
                "Ice everywhere. Your car is currently a popsicle with delusions of transportation.",
            };
        case SnarkBucket::Heat:
            return {
                "It's scorching. The sun has clearly decided this is personal.",
                "Hot enough to fry an egg on the sidewalk, and the sidewalk knows it.",
                "Scorching heat today. Your air conditioner deserves a raise.",
                "The forecast is basically \"surface of a frying pan.\" Hydrate, hero.",
                "It's so hot the shade is sweating.",
            };
        case SnarkBucket::Muggy:
            return {
                "Warm and muggy. The air isn't air anymore, it's soup.",
                "Humidity this high should come with a swimming instructor.",
                "It's muggy. You stepped outside and immediately became a damp towel.",
                "The atmosphere is 90% water and 10% regret. Enjoy your sauna.",
            };
        case SnarkBucket::Windy:
            return {
                "It's windy. Your hair had plans today. The wind had other plans.",
                "Hold onto your hat, your papers, and your dignity.",
                "Windy conditions. Somewhere a trampoline is touring the neighborhood.",
                "The wind is out here rearranging everyone's patio furniture for free.",
                "Breezy? No. This is the atmosphere doing cardio.",
            };
        case SnarkBucket::Fog:
            return {
                "Foggy. Visibility is roughly \"the end of your own nose.\"",
                "The fog rolled in and took the scenery with it.",
                "It's foggy out. Somewhere a horror movie director is thrilled.",
                "Fog today. Drive slowly, the road is playing hide-and-seek.",
            };
        case SnarkBucket::Gloomy:
            return {
                "Overcast and gloomy. The sky put on its gray sweatpants and gave up.",
                "Clouds everywhere, sun nowhere. Classic.",
                "Gray skies today, matching the mood of everyone who wanted sunshine.",
                "The sun called in sick. The clouds are covering its shift.",
            };
        case SnarkBucket::ClearNight:
            return {
                "Clear night. The stars are out, showing off as usual.",
                "Clear skies tonight. Perfect for stargazing, or pretending you'll finally go to bed early.",
                "A clear night. Even the moon is judging your sleep schedule.",
                "Nice clear night. Go outside, look up, and remember you're tiny.",
            };
        case SnarkBucket::Pleasant:
            return {
                "Pleasant weather. Enjoy it, because it won't last and you know it.",
                "Nice out. Go outside before the weather changes its mind.",
                "Clear and mild. Even I can't find anything to complain about. Annoying.",
                "Beautiful day. Yes, really. Don't get used to it.",
                "The weather is behaving itself today. Suspicious, but enjoy it.",
            };
        case SnarkBucket::NoData:
            return {
                "No weather data yet. Even the forecast is ignoring you.",
                "Still waiting on the weather. Patience, drama queen.",
            };
    }
    return {};
}

} // namespace

int snarkyVariantCount(const CurrentConditions& current, bool hasAlert) {
    return snarkLines(snarkBucketFor(current, hasAlert)).size();
}

QString snarkyCommentary(const CurrentConditions& current, bool hasAlert, int variantIndex) {
    const QStringList lines = snarkLines(snarkBucketFor(current, hasAlert));
    if (lines.isEmpty()) return QString();
    const int n = lines.size();
    const int idx = ((variantIndex % n) + n) % n;
    return lines.at(idx);
}

} // namespace fw
