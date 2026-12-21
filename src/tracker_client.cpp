#include "tracker_client.h"
#include "weather_types.h"
#include "weather_utils.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QUrl>
#include <QUrlQuery>
#include <algorithm>
#include <memory>

namespace fw {

namespace {

void parseCoordinateRing(const QJsonArray& arr, QVector<QPointF>& out) {
    out.reserve(arr.size());
    for (const QJsonValue& v : arr) {
        QJsonArray pair = v.toArray();
        if (pair.size() >= 2) {
            double lon = pair[0].toDouble();
            double lat = pair[1].toDouble();
            if (isValidCoordinates(lat, lon)) {
                out.append(QPointF(lon, lat));
            }
        }
    }
}

void parseGeometryIntoFeature(const QJsonObject& geom, MapOverlayFeature& feat) {
    QString type = geom.value("type").toString();
    QJsonValue coords = geom.value("coordinates");

    if (type == "Polygon") {
        QJsonArray rings = coords.toArray();
        if (!rings.isEmpty()) {
            MapPolygon poly;
            parseCoordinateRing(rings[0].toArray(), poly.outer);
            for (int i = 1; i < rings.size(); ++i) {
                QVector<QPointF> hole;
                parseCoordinateRing(rings[i].toArray(), hole);
                if (!hole.isEmpty()) poly.holes.append(hole);
            }
            if (!poly.outer.isEmpty()) {
                feat.polygons.append(poly);
                feat.labelPos = poly.outer[poly.outer.size() / 2];
                feat.hasLabelPos = true;
            }
        }
    } else if (type == "MultiPolygon") {
        QJsonArray polys = coords.toArray();
        for (const QJsonValue& pv : polys) {
            QJsonArray rings = pv.toArray();
            if (rings.isEmpty()) continue;
            MapPolygon poly;
            parseCoordinateRing(rings[0].toArray(), poly.outer);
            for (int i = 1; i < rings.size(); ++i) {
                QVector<QPointF> hole;
                parseCoordinateRing(rings[i].toArray(), hole);
                if (!hole.isEmpty()) poly.holes.append(hole);
            }
            if (!poly.outer.isEmpty()) {
                feat.polygons.append(poly);
                if (!feat.hasLabelPos) {
                    feat.labelPos = poly.outer[poly.outer.size() / 2];
                    feat.hasLabelPos = true;
                }
            }
        }
    } else if (type == "LineString") {
        QVector<QPointF> line;
        parseCoordinateRing(coords.toArray(), line);
        if (!line.isEmpty()) {
            feat.polylines.append(line);
            feat.labelPos = line[line.size() / 2];
            feat.hasLabelPos = true;
        }
    } else if (type == "MultiLineString") {
        for (const QJsonValue& lv : coords.toArray()) {
            QVector<QPointF> line;
            parseCoordinateRing(lv.toArray(), line);
            if (!line.isEmpty()) {
                feat.polylines.append(line);
                if (!feat.hasLabelPos) {
                    feat.labelPos = line[line.size() / 2];
                    feat.hasLabelPos = true;
                }
            }
        }
    } else if (type == "Point") {
        QJsonArray pair = coords.toArray();
        if (pair.size() >= 2) {
            QPointF pt(pair[0].toDouble(), pair[1].toDouble());
            feat.points.append(pt);
            feat.labelPos = pt;
            feat.hasLabelPos = true;
        }
    }
}

QColor colorFromHexWithAlpha(const QString& hex, int alpha, const QColor& fallback) {
    QColor c(hex);
    if (!c.isValid()) return fallback;
    c.setAlpha(alpha);
    return c;
}

// Map NHC binNumber (AT1..AT5, EP1..EP5, CP1..CP5) to base layer ID for Forecast Track
int nhcBinBaseLayer(const QString& bin) {
    QString b = bin.toUpper().trimmed();
    if (b.size() != 3) return -1;
    int idx = b.mid(2).toInt();
    if (idx < 1 || idx > 5) return -1;
    if (b.startsWith("AT")) return 7 + (idx - 1) * 26;
    if (b.startsWith("EP")) return 137 + (idx - 1) * 26;
    if (b.startsWith("CP")) return 267 + (idx - 1) * 26;
    return -1;
}

} // namespace

TrackerClient::TrackerClient(QObject* parent)
    : QObject(parent),
      m_nam(new QNetworkAccessManager(this)) {}

QNetworkRequest TrackerClient::makeRequest(const QUrl& url) const {
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QString("Fairweather/%1 (Linux Desktop Weather App)").arg(kAppVersion));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(20000);
    return req;
}

void TrackerClient::fetchHurricaneTracker() {
    m_storms.clear();
    m_hurricaneFeatures.clear();
    m_hurricanePending = 2; // CurrentStorms.json + 7-day tropical outlook

    auto finishOne = [this]() {
        m_hurricanePending = qMax(0, m_hurricanePending - 1);
        if (m_hurricanePending == 0) {
            QString status;
            if (m_storms.isEmpty() && m_hurricaneFeatures.isEmpty()) {
                status = "Hurricanes (NHC): No active tropical cyclones or outlook areas";
            } else if (m_storms.isEmpty()) {
                status = QString("Hurricanes (NHC): No active cyclones • %1 outlook area(s)")
                             .arg(m_hurricaneFeatures.size());
            } else {
                status = QString("Hurricanes (NHC): %1 active cyclone(s)")
                             .arg(m_storms.size());
            }
            emit hurricaneDataReady(m_storms, m_hurricaneFeatures, status);
        }
    };

    // 1. NHC CurrentStorms.json
    QNetworkReply* r1 = m_nam->get(makeRequest(QUrl("https://www.nhc.noaa.gov/CurrentStorms.json")));
    attachResponseSizeGuard(r1, kMaxJsonResponseBytes);
    connect(r1, &QNetworkReply::finished, this, [this, r1, finishOne]() {
        r1->deleteLater();
        QByteArray data;
        if (r1->error() == QNetworkReply::NoError && readBoundedReply(r1, kMaxJsonResponseBytes, data)) {
            m_storms = parseNhcCurrentStorms(data);
            for (const auto& s : m_storms) {
                MapOverlayFeature pt;
                pt.layer = TrackerLayer::Hurricane;
                pt.id = "nhc_storm_" + s.id;
                pt.title = QString("%1 %2").arg(s.classification, s.name);
                pt.subtitle = QString("Winds %1 kt • Pressure %2 mb").arg(s.intensityKt).arg(s.pressureMb);
                pt.category = "Active Tropical Cyclone";
                pt.details = QString("Movement: %1\nLast update: %2\nPosition: %3, %4")
                                 .arg(s.movement, s.lastUpdate)
                                 .arg(s.latitude, 0, 'f', 2)
                                 .arg(s.longitude, 0, 'f', 2);
                pt.source = "NOAA National Hurricane Center";
                pt.fillColor = QColor(220, 38, 38, 220);
                pt.strokeColor = QColor(255, 255, 255, 240);
                pt.points.append(QPointF(s.longitude, s.latitude));
                pt.labelPos = QPointF(s.longitude, s.latitude);
                pt.hasLabelPos = true;
                m_hurricaneFeatures.append(pt);

                if (nhcBinBaseLayer(s.binNumber) >= 0) {
                    fetchNhcStormLayers(s.binNumber, s.name);
                }
            }
        }
        finishOne();
    });

    // 2. NHC 7-Day Tropical Weather Outlook areas
    QUrl outlookUrl(
        "https://mapservices.weather.noaa.gov/tropical/rest/services/tropical/NHC_tropical_weather/MapServer/3/query"
        "?where=1%3D1&outFields=*&returnGeometry=true&outSR=4326&f=geojson");
    QNetworkReply* r2 = m_nam->get(makeRequest(outlookUrl));
    attachResponseSizeGuard(r2, kMaxJsonResponseBytes);
    connect(r2, &QNetworkReply::finished, this, [this, r2, finishOne]() {
        r2->deleteLater();
        QByteArray data;
        if (r2->error() == QNetworkReply::NoError && readBoundedReply(r2, kMaxJsonResponseBytes, data)) {
            auto feats = parseNhcOutlookGeoJson(data);
            for (const auto& f : feats) m_hurricaneFeatures.append(f);
        }
        finishOne();
    });
}

void TrackerClient::fetchNhcStormLayers(const QString& binNumber, const QString& stormName) {
    int base = nhcBinBaseLayer(binNumber);
    if (base < 0) return;

    struct SubLayer { int offset; QString label; QColor fill; QColor stroke; };
    const QVector<SubLayer> subs = {
        {0, "Forecast Track", QColor(220, 38, 38, 0), QColor(220, 38, 38, 240)},
        {1, "Forecast Cone", QColor(255, 160, 0, 70), QColor(220, 90, 0, 220)},
        {2, "Watch / Warning", QColor(220, 20, 60, 110), QColor(180, 0, 40, 240)},
    };

    for (const auto& sub : subs) {
        m_hurricanePending++;
        QUrl u(QString("https://mapservices.weather.noaa.gov/tropical/rest/services/tropical/NHC_tropical_weather/MapServer/%1/query"
                       "?where=1%3D1&outFields=*&returnGeometry=true&outSR=4326&f=geojson")
                   .arg(base + sub.offset));
        QNetworkReply* reply = m_nam->get(makeRequest(u));
    attachResponseSizeGuard(reply, kMaxJsonResponseBytes);
        connect(reply, &QNetworkReply::finished, this, [this, reply, stormName, sub]() {
            reply->deleteLater();
            QByteArray data;
            if (reply->error() == QNetworkReply::NoError && readBoundedReply(reply, kMaxJsonResponseBytes, data)) {
                QJsonDocument doc = QJsonDocument::fromJson(data);
                QJsonArray feats = doc.object().value("features").toArray();
                for (const QJsonValue& fv : feats) {
                    QJsonObject fo = fv.toObject();
                    MapOverlayFeature f;
                    f.layer = TrackerLayer::Hurricane;
                    f.title = QString("%1 — %2").arg(stormName, sub.label);
                    f.category = sub.label;
                    f.source = "NOAA National Hurricane Center";
                    f.fillColor = sub.fill;
                    f.strokeColor = sub.stroke;
                    f.strokeWidth = 2.2;
                    parseGeometryIntoFeature(fo.value("geometry").toObject(), f);
                    if (!f.polygons.isEmpty() || !f.polylines.isEmpty() || !f.points.isEmpty()) {
                        m_hurricaneFeatures.append(f);
                    }
                }
            }
            m_hurricanePending = qMax(0, m_hurricanePending - 1);
            if (m_hurricanePending == 0) {
                emit hurricaneDataReady(
                    m_storms, m_hurricaneFeatures,
                    QString("Hurricanes (NHC): %1 active cyclone(s)").arg(m_storms.size()));
            }
        });
    }
}

void TrackerClient::fetchSevereTornadoTracker() {
    m_severeFeatures.clear();
    m_spcCount = 0;
    m_severeWarnCount = 0;
    m_severePending = 3;

    auto finishOne = [this]() {
        m_severePending = qMax(0, m_severePending - 1);
        if (m_severePending == 0) {
            QString status = QString("Tornado & Severe: %1 SPC outlook(s) • %2 active NWS warning/watch area(s)")
                                 .arg(m_spcCount)
                                 .arg(m_severeWarnCount);
            emit severeTornadoDataReady(m_severeFeatures, status);
        }
    };

    // 1. SPC Day 1 Categorical Outlook
    QNetworkReply* r1 = m_nam->get(makeRequest(QUrl("https://www.spc.noaa.gov/products/outlook/day1otlk_cat.nolyr.geojson")));
    attachResponseSizeGuard(r1, kMaxJsonResponseBytes);
    connect(r1, &QNetworkReply::finished, this, [this, r1, finishOne]() {
        r1->deleteLater();
        QByteArray data;
        if (r1->error() == QNetworkReply::NoError && readBoundedReply(r1, kMaxJsonResponseBytes, data)) {
            auto feats = parseSpcOutlookGeoJson(data, "SPC Day 1 Categorical");
            m_spcCount += feats.size();
            for (const auto& f : feats) m_severeFeatures.append(f);
        }
        finishOne();
    });

    // 2. SPC Day 1 Tornado Probability Outlook
    QNetworkReply* r2 = m_nam->get(makeRequest(QUrl("https://www.spc.noaa.gov/products/outlook/day1otlk_torn.nolyr.geojson")));
    attachResponseSizeGuard(r2, kMaxJsonResponseBytes);
    connect(r2, &QNetworkReply::finished, this, [this, r2, finishOne]() {
        r2->deleteLater();
        QByteArray data;
        if (r2->error() == QNetworkReply::NoError && readBoundedReply(r2, kMaxJsonResponseBytes, data)) {
            auto feats = parseSpcOutlookGeoJson(data, "SPC Day 1 Tornado Prob");
            m_spcCount += feats.size();
            for (const auto& f : feats) m_severeFeatures.append(f);
        }
        finishOne();
    });

    // 3. NWS WWA Tornado, Severe Thunderstorm, Flash Flood, Extreme Wind warnings & watches
    QUrl wwaUrl(
        "https://mapservices.weather.noaa.gov/eventdriven/rest/services/WWA/watch_warn_adv/MapServer/1/query"
        "?where=prod_type+LIKE+%27%25Tornado%25%27+OR+prod_type+LIKE+%27%25Severe+Thunderstorm%25%27"
        "+OR+prod_type+LIKE+%27%25Flash+Flood%25%27+OR+prod_type+LIKE+%27%25Extreme+Wind%25%27"
        "&outFields=prod_type,phenom,sig,wfo,issuance,expiration,url&returnGeometry=true&outSR=4326&f=geojson&resultRecordCount=150");
    QNetworkReply* r3 = m_nam->get(makeRequest(wwaUrl));
    attachResponseSizeGuard(r3, kMaxJsonResponseBytes);
    connect(r3, &QNetworkReply::finished, this, [this, r3, finishOne]() {
        r3->deleteLater();
        QByteArray data;
        if (r3->error() == QNetworkReply::NoError && readBoundedReply(r3, kMaxJsonResponseBytes, data)) {
            auto feats = parseWwaGeoJson(data, TrackerLayer::SevereTornado);
            m_severeWarnCount += feats.size();
            for (const auto& f : feats) m_severeFeatures.append(f);
        }
        finishOne();
    });
}

void TrackerClient::fetchIceWinterTracker() {
    m_winterFeatures.clear();
    m_wpcCount = 0;
    m_winterWarnCount = 0;
    m_winterPending = 3;

    auto finishOne = [this]() {
        m_winterPending = qMax(0, m_winterPending - 1);
        if (m_winterPending == 0) {
            QString status = QString("Ice & Winter: %1 WPC snow/ice area(s) • %2 NWS winter/ice warning(s)")
                                 .arg(m_wpcCount)
                                 .arg(m_winterWarnCount);
            emit iceWinterDataReady(m_winterFeatures, status);
        }
    };

    // 1. WPC Day 1 Snow >= 4 inches probability
    QUrl snowUrl(
        "https://mapservices.weather.noaa.gov/vector/rest/services/precip/wpc_prob_winter_precip/MapServer/1/query"
        "?where=1%3D1&outFields=product,outlook,valid_time,issue_time&returnGeometry=true&outSR=4326&f=geojson");
    QNetworkReply* r1 = m_nam->get(makeRequest(snowUrl));
    attachResponseSizeGuard(r1, kMaxJsonResponseBytes);
    connect(r1, &QNetworkReply::finished, this, [this, r1, finishOne]() {
        r1->deleteLater();
        QByteArray data;
        if (r1->error() == QNetworkReply::NoError && readBoundedReply(r1, kMaxJsonResponseBytes, data)) {
            auto feats = parseWpcWinterGeoJson(data, "Snow ≥4 in");
            m_wpcCount += feats.size();
            for (const auto& f : feats) m_winterFeatures.append(f);
        }
        finishOne();
    });

    // 2. WPC Day 1 Ice > 0.25 inches probability
    QUrl iceUrl(
        "https://mapservices.weather.noaa.gov/vector/rest/services/precip/wpc_prob_winter_precip/MapServer/4/query"
        "?where=1%3D1&outFields=product,outlook,valid_time,issue_time&returnGeometry=true&outSR=4326&f=geojson");
    QNetworkReply* r2 = m_nam->get(makeRequest(iceUrl));
    attachResponseSizeGuard(r2, kMaxJsonResponseBytes);
    connect(r2, &QNetworkReply::finished, this, [this, r2, finishOne]() {
        r2->deleteLater();
        QByteArray data;
        if (r2->error() == QNetworkReply::NoError && readBoundedReply(r2, kMaxJsonResponseBytes, data)) {
            auto feats = parseWpcWinterGeoJson(data, "Ice >0.25 in");
            m_wpcCount += feats.size();
            for (const auto& f : feats) m_winterFeatures.append(f);
        }
        finishOne();
    });

    // 3. NWS WWA Ice Storm, Winter Storm, Blizzard, Freezing Rain, Winter Weather warnings/advisories
    QUrl wwaUrl(
        "https://mapservices.weather.noaa.gov/eventdriven/rest/services/WWA/watch_warn_adv/MapServer/1/query"
        "?where=prod_type+LIKE+%27%25Ice%25%27+OR+prod_type+LIKE+%27%25Winter%25%27"
        "+OR+prod_type+LIKE+%27%25Blizzard%25%27+OR+prod_type+LIKE+%27%25Freezing%25%27"
        "&outFields=prod_type,phenom,sig,wfo,issuance,expiration,url&returnGeometry=true&outSR=4326&f=geojson&resultRecordCount=150");
    QNetworkReply* r3 = m_nam->get(makeRequest(wwaUrl));
    attachResponseSizeGuard(r3, kMaxJsonResponseBytes);
    connect(r3, &QNetworkReply::finished, this, [this, r3, finishOne]() {
        r3->deleteLater();
        QByteArray data;
        if (r3->error() == QNetworkReply::NoError && readBoundedReply(r3, kMaxJsonResponseBytes, data)) {
            auto feats = parseWwaGeoJson(data, TrackerLayer::IceWinter);
            m_winterWarnCount += feats.size();
            for (const auto& f : feats) m_winterFeatures.append(f);
        }
        finishOne();
    });
}

void TrackerClient::fetchRainViewerMetadata() {
    QNetworkReply* reply = m_nam->get(makeRequest(QUrl("https://api.rainviewer.com/public/weather-maps.json")));
    attachResponseSizeGuard(reply, kMaxJsonResponseBytes);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) return;
        QByteArray data;
        if (!readBoundedReply(reply, kMaxJsonResponseBytes, data)) return;
        RainViewerInfo info = parseRainViewerJson(data);
        if (info.valid) {
            emit rainViewerReady(info);
        }
    });
}

QVector<HurricaneStorm> TrackerClient::parseNhcCurrentStorms(const QByteArray& jsonData) {
    QVector<HurricaneStorm> out;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return out;

    QJsonArray arr = doc.object().value("activeStorms").toArray();
    for (const QJsonValue& v : arr) {
        QJsonObject o = v.toObject();
        HurricaneStorm s;
        s.id = o.value("id").toString();
        s.binNumber = o.value("binNumber").toString();
        s.name = o.value("name").toString("Unnamed Storm");
        s.classification = o.value("classification").toString("TC");
        s.intensityKt = o.value("intensity").toString().toInt();
        if (s.intensityKt == 0) s.intensityKt = o.value("intensity").toInt();
        s.pressureMb = o.value("pressure").toString().toInt();
        if (s.pressureMb == 0) s.pressureMb = o.value("pressure").toInt();
        s.latitude = o.value("latitudeNumeric").toDouble();
        s.longitude = o.value("longitudeNumeric").toDouble();
        if (!isValidCoordinates(s.latitude, s.longitude)) continue;
        s.movement = QString("%1 at %2 kt")
                         .arg(o.value("movementDir").toString("--"))
                         .arg(o.value("movementSpeed").toVariant().toString());
        s.lastUpdate = o.value("lastUpdate").toString();
        out.append(s);
    }
    return out;
}

QVector<MapOverlayFeature> TrackerClient::parseSpcOutlookGeoJson(const QByteArray& jsonData, const QString& kindLabel) {
    QVector<MapOverlayFeature> out;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return out;

    QJsonArray feats = doc.object().value("features").toArray();
    for (const QJsonValue& fv : feats) {
        QJsonObject fo = fv.toObject();
        QJsonObject props = fo.value("properties").toObject();
        QString label = props.value("LABEL").toString();
        QString label2 = props.value("LABEL2").toString();
        if (label.isEmpty() && label2.isEmpty()) continue;

        MapOverlayFeature f;
        f.layer = TrackerLayer::SevereTornado;
        f.title = QString("%1: %2").arg(kindLabel, label2.isEmpty() ? label : label2);
        f.subtitle = label;
        f.category = kindLabel;
        f.details = QString("Valid: %1 to %2\nForecaster: %3")
                        .arg(props.value("VALID_ISO").toString(props.value("VALID").toString()),
                             props.value("EXPIRE_ISO").toString(props.value("EXPIRE").toString()),
                             props.value("FORECASTER").toString("SPC"));
        f.source = "NOAA Storm Prediction Center";
        f.fillColor = colorFromHexWithAlpha(props.value("fill").toString(), 75, QColor(240, 170, 40, 75));
        f.strokeColor = colorFromHexWithAlpha(props.value("stroke").toString(), 220, QColor(200, 110, 0, 220));
        f.strokeWidth = 2.0;

        parseGeometryIntoFeature(fo.value("geometry").toObject(), f);
        if (!f.polygons.isEmpty()) {
            out.append(f);
        }
    }
    return out;
}

QVector<MapOverlayFeature> TrackerClient::parseWwaGeoJson(const QByteArray& jsonData, TrackerLayer layer) {
    QVector<MapOverlayFeature> out;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return out;

    QJsonArray feats = doc.object().value("features").toArray();
    for (const QJsonValue& fv : feats) {
        QJsonObject fo = fv.toObject();
        QJsonObject props = fo.value("properties").toObject();
        QString prod = props.value("prod_type").toString("Weather Advisory");
        QString wfo = props.value("wfo").toString();

        MapOverlayFeature f;
        f.layer = layer;
        f.title = prod;
        f.subtitle = wfo.isEmpty() ? "NWS" : QString("WFO %1").arg(wfo);
        f.category = (layer == TrackerLayer::IceWinter) ? "Winter / Ice Alert" : "Severe / Tornado Alert";
        f.details = QString("Issued: %1\nExpires: %2\nOffice: %3")
                        .arg(props.value("issuance").toString("--"),
                             props.value("expiration").toString("--"),
                             wfo.isEmpty() ? "NWS" : wfo);
        f.source = "NOAA National Weather Service (WWA)";

        if (prod.contains("Tornado", Qt::CaseInsensitive)) {
            f.fillColor = QColor(220, 20, 60, 115);
            f.strokeColor = QColor(180, 0, 30, 240);
            f.strokeWidth = 2.2;
        } else if (prod.contains("Severe Thunderstorm", Qt::CaseInsensitive)) {
            f.fillColor = QColor(245, 130, 20, 105);
            f.strokeColor = QColor(200, 90, 0, 235);
            f.strokeWidth = 2.0;
        } else if (prod.contains("Ice Storm", Qt::CaseInsensitive) || prod.contains("Freezing", Qt::CaseInsensitive)) {
            f.fillColor = QColor(168, 85, 247, 115);
            f.strokeColor = QColor(126, 34, 206, 240);
            f.strokeWidth = 2.0;
        } else if (prod.contains("Blizzard", Qt::CaseInsensitive) || prod.contains("Winter Storm Warning", Qt::CaseInsensitive)) {
            f.fillColor = QColor(219, 39, 119, 105);
            f.strokeColor = QColor(157, 23, 77, 235);
            f.strokeWidth = 1.9;
        } else {
            f.fillColor = QColor(56, 152, 236, 90);
            f.strokeColor = QColor(29, 98, 180, 220);
            f.strokeWidth = 1.5;
        }

        parseGeometryIntoFeature(fo.value("geometry").toObject(), f);
        if (!f.polygons.isEmpty()) {
            out.append(f);
        }
    }
    return out;
}

QVector<MapOverlayFeature> TrackerClient::parseWpcWinterGeoJson(const QByteArray& jsonData, const QString& hazardKind) {
    QVector<MapOverlayFeature> out;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return out;

    QJsonArray feats = doc.object().value("features").toArray();
    for (const QJsonValue& fv : feats) {
        QJsonObject fo = fv.toObject();
        QJsonObject props = fo.value("properties").toObject();
        QString outlook = props.value("outlook").toString("Probability Area");
        QString validTime = props.value("valid_time").toString();

        MapOverlayFeature f;
        f.layer = TrackerLayer::IceWinter;
        f.title = QString("WPC %1: %2").arg(hazardKind, outlook);
        f.subtitle = validTime;
        f.category = "WPC Winter Probability";
        f.details = QString("Product: %1\nOutlook: %2\nValid: %3")
                        .arg(props.value("product").toString(hazardKind), outlook, validTime);
        f.source = "NOAA Weather Prediction Center";

        bool isIce = hazardKind.contains("Ice", Qt::CaseInsensitive);
        if (isIce) {
            f.fillColor = QColor(192, 132, 252, 95);
            f.strokeColor = QColor(147, 51, 234, 220);
        } else if (outlook.contains("High", Qt::CaseInsensitive)) {
            f.fillColor = QColor(30, 64, 175, 110);
            f.strokeColor = QColor(30, 58, 138, 230);
        } else if (outlook.contains("Moderate", Qt::CaseInsensitive)) {
            f.fillColor = QColor(59, 130, 246, 95);
            f.strokeColor = QColor(29, 78, 216, 220);
        } else {
            f.fillColor = QColor(125, 211, 252, 80);
            f.strokeColor = QColor(2, 132, 199, 200);
        }
        f.strokeWidth = 1.5;

        parseGeometryIntoFeature(fo.value("geometry").toObject(), f);
        if (!f.polygons.isEmpty()) {
            out.append(f);
        }
    }
    return out;
}

QVector<MapOverlayFeature> TrackerClient::parseNhcOutlookGeoJson(const QByteArray& jsonData) {
    QVector<MapOverlayFeature> out;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return out;

    QJsonArray feats = doc.object().value("features").toArray();
    for (const QJsonValue& fv : feats) {
        QJsonObject fo = fv.toObject();
        QJsonObject props = fo.value("properties").toObject();

        MapOverlayFeature f;
        f.layer = TrackerLayer::Hurricane;
        f.title = QString("NHC 7-Day Tropical Outlook (%1)").arg(props.value("prob7day").toString(props.value("RISK7DAY").toString("Area")));
        f.category = "Tropical Weather Outlook";
        f.details = QString("Basin: %1\n2-day chance: %2\n7-day chance: %3")
                        .arg(props.value("basin").toString("--"),
                             props.value("prob2day").toString("--"),
                             props.value("prob7day").toString("--"));
        f.source = "NOAA National Hurricane Center";
        f.fillColor = QColor(245, 158, 11, 80);
        f.strokeColor = QColor(217, 119, 6, 225);
        f.strokeWidth = 2.0;

        parseGeometryIntoFeature(fo.value("geometry").toObject(), f);
        if (!f.polygons.isEmpty()) {
            out.append(f);
        }
    }
    return out;
}

RainViewerInfo TrackerClient::parseRainViewerJson(const QByteArray& jsonData) {
    RainViewerInfo info;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return info;

    QJsonObject root = doc.object();
    QString host = root.value("host").toString().trimmed();
    while (host.endsWith('/')) host.chop(1);
    if (!isAllowedRainViewerHost(host)) return info;

    QJsonArray past = root.value("radar").toObject().value("past").toArray();
    if (!past.isEmpty()) {
        QJsonObject latest = past.last().toObject();
        QString path = latest.value("path").toString().trimmed();
        if (!isAllowedRainViewerPath(path)) return info;

        info.host = host;
        info.latestRadarPath = path;
        info.timestamp = latest.value("time").toVariant().toLongLong();
        info.valid = true;
    }
    return info;
}


void TrackerClient::fetchAuroraForecast() {
    QUrl url("https://services.swpc.noaa.gov/json/ovation_aurora_latest.json");
    QNetworkReply* reply = m_nam->get(makeRequest(url));
    attachResponseSizeGuard(reply, kMaxJsonResponseBytes);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit auroraForecastReady({}, QString("Aurora forecast unavailable: %1").arg(reply->errorString()));
            return;
        }
        QByteArray data;
        if (!readBoundedReply(reply, kMaxJsonResponseBytes, data)) {
            emit auroraForecastReady({}, "Aurora forecast exceeded size limit.");
            return;
        }
        AuroraForecast af = parseSwpcAuroraJson(data);
        if (!af.valid) {
            emit auroraForecastReady({}, "Could not parse NOAA SWPC aurora forecast.");
            return;
        }
        emit auroraForecastReady(af, QString());
    });
}

void TrackerClient::fetchHazards(double lat, double lon) {
    if (!isValidCoordinates(lat, lon)) {
        emit hazardsReady({}, {}, "Hazards: invalid coordinates.");
        return;
    }

    struct HazardState {
        int pending = 2;
        QVector<HazardEvent> events;
        int eonetCount = 0;
        int usgsCount = 0;
        double lat = 0.0;
        double lon = 0.0;
    };
    auto state = std::make_shared<HazardState>();
    state->lat = lat;
    state->lon = lon;

    auto finishOne = [this, state]() {
        if (--state->pending > 0) return;
        std::sort(state->events.begin(), state->events.end(),
                  [](const HazardEvent& a, const HazardEvent& b) { return a.timeMs > b.timeMs; });
        QVector<MapOverlayFeature> feats = hazardsToMapFeatures(state->events);
        QString status = QString("Hazards: %1 EONET event(s), %2 USGS quake(s) nearby")
                             .arg(state->eonetCount)
                             .arg(state->usgsCount);
        emit hazardsReady(state->events, feats, status);
    };

    // 1. NASA EONET open events (filtered client-side within 1500 km)
    {
        QUrl url("https://eonet.gsfc.nasa.gov/api/v3/events");
        QUrlQuery q;
        q.addQueryItem("status", "open");
        q.addQueryItem("limit", "200");
        url.setQuery(q);
        QNetworkReply* reply = m_nam->get(makeRequest(url));
        attachResponseSizeGuard(reply, kMaxJsonResponseBytes);
        connect(reply, &QNetworkReply::finished, this, [reply, state, finishOne]() {
            reply->deleteLater();
            QByteArray data;
            if (reply->error() == QNetworkReply::NoError &&
                readBoundedReply(reply, kMaxJsonResponseBytes, data)) {
                auto all = parseEonetJson(data);
                for (const auto& ev : all) {
                    if (haversineDistanceKm(ev.lat, ev.lon, state->lat, state->lon) <= 1500.0) {
                        state->events.append(ev);
                        ++state->eonetCount;
                    }
                }
            }
            finishOne();
        });
    }

    // 2. USGS Earthquakes (M2.5+, past 7 days, ~10 deg bbox)
    {
        const double d = 10.0;
        QUrl url("https://earthquake.usgs.gov/fdsnws/event/1/query");
        QUrlQuery q;
        q.addQueryItem("format", "geojson");
        q.addQueryItem("starttime", QDateTime::currentDateTimeUtc().addDays(-7).date().toString("yyyy-MM-dd"));
        q.addQueryItem("minmagnitude", "2.5");
        q.addQueryItem("orderby", "time");
        q.addQueryItem("limit", "200");
        q.addQueryItem("minlatitude", QString::number(qBound(-90.0, lat - d, 90.0), 'f', 3));
        q.addQueryItem("maxlatitude", QString::number(qBound(-90.0, lat + d, 90.0), 'f', 3));
        q.addQueryItem("minlongitude", QString::number(qBound(-180.0, lon - d, 180.0), 'f', 3));
        q.addQueryItem("maxlongitude", QString::number(qBound(-180.0, lon + d, 180.0), 'f', 3));
        url.setQuery(q);
        QNetworkReply* reply = m_nam->get(makeRequest(url));
        attachResponseSizeGuard(reply, kMaxJsonResponseBytes);
        connect(reply, &QNetworkReply::finished, this, [reply, state, finishOne]() {
            reply->deleteLater();
            QByteArray data;
            if (reply->error() == QNetworkReply::NoError &&
                readBoundedReply(reply, kMaxJsonResponseBytes, data)) {
                auto quakes = parseUsgsQuakesJson(data);
                state->usgsCount = quakes.size();
                for (const auto& qv : quakes) {
                    state->events.append(qv);
                }
            }
            finishOne();
        });
    }
}

void TrackerClient::probeGibsLayerTime(const QString& layerId, const QString& layerName,
                                       int slotMinutes, int maxSlotsBack, bool dateOnly) {
    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
    const QStringList slotsList = dateOnly
        ? gibsDateSlots(nowUtc, maxSlotsBack + 1)
        : gibsTimeSlots(nowUtc, maxSlotsBack + 1, slotMinutes);
    if (slotsList.isEmpty()) {
        emit gibsLayerTimeReady(layerId, layerName, QString(), "No GIBS time slots.");
        return;
    }

    struct ProbeState {
        int pending = 0;
        QVector<bool> ok;
        QStringList slotsList;
        QString layerId;
        QString layerName;
    };
    auto state = std::make_shared<ProbeState>();
    state->pending = slotsList.size();
    state->ok.fill(false, slotsList.size());
    state->slotsList = slotsList;
    state->layerId = layerId;
    state->layerName = layerName;

    for (int i = 0; i < slotsList.size(); ++i) {
        QUrl url = gibsWmtsTileUrl(layerName, slotsList[i], 0, 0, 0);
        QNetworkRequest req = makeRequest(url);
        QNetworkReply* reply = m_nam->head(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, state, i]() {
            reply->deleteLater();
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (reply->error() == QNetworkReply::NoError && status >= 200 && status < 300) {
                state->ok[i] = true;
            }
            if (--state->pending == 0) {
                for (int k = 0; k < state->slotsList.size(); ++k) {
                    if (state->ok[k]) {
                        emit gibsLayerTimeReady(state->layerId, state->layerName, state->slotsList[k], QString());
                        return;
                    }
                }
                emit gibsLayerTimeReady(state->layerId, state->layerName, QString(), "No recent NASA GIBS imagery found.");
            }
        });
    }
}

AuroraForecast TrackerClient::parseSwpcAuroraJson(const QByteArray& jsonData) {
    AuroraForecast af;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return af;
    QJsonObject root = doc.object();
    af.observedAt = root.value("Observation Time").toString();
    af.forecastAt = root.value("Forecast Time").toString();
    QJsonArray coords = root.value("coordinates").toArray();
    if (coords.isEmpty()) return af;

    af.valid = true;
    for (const QJsonValue& v : coords) {
        QJsonArray arr = v.toArray();
        if (arr.size() < 3) continue;
        int prob = arr[2].toInt();
        if (prob < 5) continue; // skip near-zero grid points to keep rendering fast
        double lon = arr[0].toDouble();
        if (lon > 180.0) lon -= 360.0;
        double lat = arr[1].toDouble();
        if (!isValidCoordinates(lat, lon)) continue;
        af.points.append(AuroraPoint{lon, lat, prob});
    }
    return af;
}

QVector<HazardEvent> TrackerClient::parseEonetJson(const QByteArray& jsonData) {
    QVector<HazardEvent> events;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return events;

    QJsonArray arr = doc.object().value("events").toArray();
    for (const QJsonValue& v : arr) {
        QJsonObject e = v.toObject();
        QJsonArray geoms = e.value("geometry").toArray();
        if (geoms.isEmpty()) continue;

        // Pick most recent geometry entry
        QJsonObject latest = geoms[0].toObject();
        qint64 bestMs = QDateTime::fromString(latest.value("date").toString(), Qt::ISODate).toMSecsSinceEpoch();
        for (int i = 1; i < geoms.size(); ++i) {
            QJsonObject g = geoms[i].toObject();
            qint64 ms = QDateTime::fromString(g.value("date").toString(), Qt::ISODate).toMSecsSinceEpoch();
            if (ms > bestMs) {
                bestMs = ms;
                latest = g;
            }
        }

        double lon = 0.0, lat = 0.0;
        bool hasCoord = false;
        const QString gType = latest.value("type").toString();
        if (gType == "Point") {
            QJsonArray c = latest.value("coordinates").toArray();
            if (c.size() >= 2) {
                lon = c[0].toDouble();
                lat = c[1].toDouble();
                hasCoord = isValidCoordinates(lat, lon);
            }
        } else if (gType == "Polygon") {
            QJsonArray rings = latest.value("coordinates").toArray();
            if (!rings.isEmpty()) {
                QJsonArray ring = rings[0].toArray();
                if (!ring.isEmpty()) {
                    double sLon = 0.0, sLat = 0.0;
                    int cnt = 0;
                    for (const QJsonValue& ptVal : ring) {
                        QJsonArray pair = ptVal.toArray();
                        if (pair.size() >= 2) {
                            sLon += pair[0].toDouble();
                            sLat += pair[1].toDouble();
                            ++cnt;
                        }
                    }
                    if (cnt > 0) {
                        lon = sLon / cnt;
                        lat = sLat / cnt;
                        hasCoord = isValidCoordinates(lat, lon);
                    }
                }
            }
        }
        if (!hasCoord) continue;

        HazardEvent he;
        he.id = e.value("id").toString(QString("eonet-%1").arg(events.size()));
        he.title = e.value("title").toString("Natural Event");
        QJsonArray cats = e.value("categories").toArray();
        if (!cats.isEmpty()) {
            he.category = cats[0].toObject().value("title").toString();
        }
        he.lat = lat;
        he.lon = lon;
        he.timeMs = bestMs > 0 ? bestMs : 0;
        if (latest.value("magnitudeValue").isDouble()) {
            he.hasMagnitude = true;
            he.magnitude = latest.value("magnitudeValue").toDouble();
            he.magnitudeUnit = latest.value("magnitudeUnit").toString();
        }
        he.url = e.value("link").toString();
        he.source = "NASA EONET";
        events.append(he);
    }
    return events;
}

QVector<HazardEvent> TrackerClient::parseUsgsQuakesJson(const QByteArray& jsonData) {
    QVector<HazardEvent> events;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData);
    if (!doc.isObject()) return events;

    QJsonArray feats = doc.object().value("features").toArray();
    for (const QJsonValue& v : feats) {
        QJsonObject f = v.toObject();
        QJsonObject props = f.value("properties").toObject();
        QJsonArray coords = f.value("geometry").toObject().value("coordinates").toArray();
        if (coords.size() < 2) continue;
        double lon = coords[0].toDouble();
        double lat = coords[1].toDouble();
        if (!isValidCoordinates(lat, lon)) continue;

        HazardEvent he;
        he.id = f.value("id").toString(QString("usgs-%1").arg(events.size()));
        he.title = props.value("place").toString("Earthquake");
        he.category = "Earthquake";
        he.lat = lat;
        he.lon = lon;
        he.timeMs = static_cast<qint64>(props.value("time").toDouble(0.0));
        if (props.value("mag").isDouble()) {
            he.hasMagnitude = true;
            he.magnitude = props.value("mag").toDouble();
            he.magnitudeUnit = "M";
        }
        he.url = props.value("url").toString();
        he.source = "USGS";
        events.append(he);
    }
    return events;
}

QVector<MapOverlayFeature> TrackerClient::hazardsToMapFeatures(const QVector<HazardEvent>& events) {
    QVector<MapOverlayFeature> out;
    out.reserve(events.size());
    for (const auto& h : events) {
        MapOverlayFeature f;
        f.layer = TrackerLayer::Hazards;
        f.id = h.id;
        f.category = h.category.isEmpty() ? "Hazard" : h.category;
        f.source = h.source;
        if (h.hasMagnitude && h.category == "Earthquake") {
            f.title = QString("M%1 — %2").arg(h.magnitude, 0, 'f', 1).arg(h.title);
        } else {
            f.title = h.title;
        }
        QString timeStr = h.timeMs > 0
            ? QDateTime::fromMSecsSinceEpoch(h.timeMs).toLocalTime().toString("MMM d, h:mm AP")
            : QString("Unknown time");
        f.subtitle = QString("%1 • %2").arg(f.category, timeStr);
        QStringList det;
        det << QString("Source: %1").arg(h.source);
        det << QString("Category: %1").arg(f.category);
        if (h.hasMagnitude) {
            det << QString("Magnitude: %1 %2").arg(h.magnitude, 0, 'f', 1).arg(h.magnitudeUnit).trimmed();
        }
        det << QString("Coordinates: %1, %2").arg(h.lat, 0, 'f', 3).arg(h.lon, 0, 'f', 3);
        det << QString("Time: %1").arg(timeStr);
        f.details = det.join(" | ");

        const QString catLow = f.category.toLower();
        if (catLow.contains("earthquake")) {
            f.fillColor = QColor(220, 60, 40, 220);
            f.strokeColor = QColor(130, 20, 15, 255);
        } else if (catLow.contains("wildfire") || catLow.contains("fire")) {
            f.fillColor = QColor(235, 130, 20, 225);
            f.strokeColor = QColor(150, 65, 5, 255);
        } else if (catLow.contains("volcano")) {
            f.fillColor = QColor(180, 30, 70, 225);
            f.strokeColor = QColor(100, 10, 35, 255);
        } else if (catLow.contains("storm")) {
            f.fillColor = QColor(30, 145, 220, 220);
            f.strokeColor = QColor(15, 80, 140, 255);
        } else {
            f.fillColor = QColor(125, 85, 200, 220);
            f.strokeColor = QColor(70, 40, 130, 255);
        }
        f.points.append(QPointF(h.lon, h.lat));
        f.labelPos = QPointF(h.lon, h.lat);
        f.hasLabelPos = true;
        out.append(f);
    }
    return out;
}

} // namespace fw
