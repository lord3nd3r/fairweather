#pragma once

#include <QColor>
#include <QPointF>
#include <QString>
#include <QVector>
#include <QtMath>
#include <cmath>

namespace fw {

enum class TrackerLayer {
    Hurricane,
    SevereTornado,
    IceWinter,
    AlertAreas,
    Hazards
};

enum class MapOverlayKind {
    None,
    GibsPrecip,
    GibsSnow,
    AuroraOval
};

struct AuroraPoint {
    double lon = 0.0; // -180..180
    double lat = 0.0; // -90..90
    int probability = 0; // 0..100
};

struct AuroraForecast {
    bool valid = false;
    QString observedAt;
    QString forecastAt;
    QVector<AuroraPoint> points;
};

struct HazardEvent {
    QString id;
    QString title;
    QString category;
    double lat = 0.0;
    double lon = 0.0;
    qint64 timeMs = 0;
    bool hasMagnitude = false;
    double magnitude = 0.0;
    QString magnitudeUnit;
    QString url;
    QString source;
};

struct MapPolygon {
    QVector<QPointF> outer;         // (lon, lat)
    QVector<QVector<QPointF>> holes;
};

struct MapOverlayFeature {
    TrackerLayer layer = TrackerLayer::SevereTornado;
    QString id;
    QString title;
    QString subtitle;
    QString category;
    QString details;
    QString source;
    QColor fillColor = QColor(220, 80, 40, 80);
    QColor strokeColor = QColor(200, 40, 20, 220);
    double strokeWidth = 1.6;
    QVector<MapPolygon> polygons;
    QVector<QVector<QPointF>> polylines; // (lon, lat)
    QVector<QPointF> points;             // (lon, lat)
    QPointF labelPos;                    // (lon, lat)
    bool hasLabelPos = false;
};

struct HurricaneStorm {
    QString id;
    QString binNumber;      // e.g. AT1, EP1, CP1
    QString name;
    QString classification; // HU, TS, TD, etc.
    int intensityKt = 0;
    int pressureMb = 0;
    double latitude = 0.0;
    double longitude = 0.0;
    QString movement;
    QString lastUpdate;
};

// Web Mercator (EPSG:3857 / Slippy Map XYZ) conversion helpers
inline double clampLat(double lat) {
    return qBound(-85.05112878, lat, 85.05112878);
}

inline double lonToTileX(double lon, int zoom) {
    double n = std::pow(2.0, zoom);
    return (lon + 180.0) / 360.0 * n;
}

inline double latToTileY(double lat, int zoom) {
    double latRad = qDegreesToRadians(clampLat(lat));
    double n = std::pow(2.0, zoom);
    return (1.0 - std::log(std::tan(latRad) + 1.0 / std::cos(latRad)) / M_PI) / 2.0 * n;
}

inline double tileXToLon(double x, int zoom) {
    double n = std::pow(2.0, zoom);
    return x / n * 360.0 - 180.0;
}

inline double tileYToLat(double y, int zoom) {
    double n = std::pow(2.0, zoom);
    double rad = std::atan(std::sinh(M_PI * (1.0 - 2.0 * y / n)));
    return qRadiansToDegrees(rad);
}

inline bool pointInRing(const QPointF& pt, const QVector<QPointF>& ring) {
    int n = ring.size();
    if (n < 3) return false;
    bool inside = false;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        const double xi = ring[i].x(), yi = ring[i].y();
        const double xj = ring[j].x(), yj = ring[j].y();
        bool intersect = ((yi > pt.y()) != (yj > pt.y())) &&
                         (pt.x() < (xj - xi) * (pt.y() - yi) / ((yj - yi) + 1e-12) + xi);
        if (intersect) inside = !inside;
    }
    return inside;
}

// Web Mercator (EPSG:3857) tile bounds in meters: (minX, minY, maxX, maxY)
struct WebMercatorBbox {
    double minX = 0.0;
    double minY = 0.0;
    double maxX = 0.0;
    double maxY = 0.0;
};

inline WebMercatorBbox tileToWebMercatorBbox(int z, int x, int y) {
    constexpr double kOriginShift = 20037508.342789244;
    double n = std::pow(2.0, z);
    double tileSpan = (2.0 * kOriginShift) / n;
    WebMercatorBbox b;
    b.minX = -kOriginShift + x * tileSpan;
    b.maxX = b.minX + tileSpan;
    b.maxY = kOriginShift - y * tileSpan;
    b.minY = b.maxY - tileSpan;
    return b;
}

inline double haversineDistanceKm(double lat1, double lon1, double lat2, double lon2) {
    constexpr double kEarthRadiusKm = 6371.0;
    double dLat = qDegreesToRadians(lat2 - lat1);
    double dLon = qDegreesToRadians(lon2 - lon1);
    double rLat1 = qDegreesToRadians(lat1);
    double rLat2 = qDegreesToRadians(lat2);
    double a = std::sin(dLat / 2.0) * std::sin(dLat / 2.0) +
               std::cos(rLat1) * std::cos(rLat2) *
               std::sin(dLon / 2.0) * std::sin(dLon / 2.0);
    double c = 2.0 * std::atan2(std::sqrt(a), std::sqrt(qMax(0.0, 1.0 - a)));
    return kEarthRadiusKm * c;
}

inline bool pointInFeature(const QPointF& lonLat, const MapOverlayFeature& f) {
    for (const auto& poly : f.polygons) {
        if (pointInRing(lonLat, poly.outer)) {
            bool inHole = false;
            for (const auto& hole : poly.holes) {
                if (pointInRing(lonLat, hole)) {
                    inHole = true;
                    break;
                }
            }
            if (!inHole) return true;
        }
    }
    for (const auto& pt : f.points) {
        double dx = pt.x() - lonLat.x();
        double dy = pt.y() - lonLat.y();
        if (dx * dx + dy * dy < 0.75 * 0.75) return true;
    }
    return false;
}

} // namespace fw
