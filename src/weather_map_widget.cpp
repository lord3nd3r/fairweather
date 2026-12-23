#include "weather_map_widget.h"
#include "weather_types.h"
#include "weather_utils.h"

#include <QDir>
#include <QGuiApplication>
#ifdef FW_OPENGL
#include <QOpenGLWidget>
#include <QOpenGLContext>
#endif
#include <QFile>
#include <QFileInfo>
#include <QMouseEvent>
#include <QNetworkReply>
#include <QPainter>
#include <QPainterPath>
#include <QStandardPaths>
#include <QWheelEvent>
#include <cmath>

namespace fw {

namespace {
#ifdef FW_OPENGL
class MapSurface final : public QOpenGLWidget {
public:
    std::function<void(QPainter&)> draw;
    explicit MapSurface(QWidget* owner) : QOpenGLWidget(owner) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    void paintGL() override {
        QPainter painter(this);
        draw(painter);
    }
};
#endif
constexpr int kTileSize = 256;
constexpr int kMinZoom = 3;
constexpr int kMaxZoom = 12;
constexpr qint64 kOverlayTileTtlMs = 5 * 60 * 1000; // live radar/overlay tiles expire after 5 minutes
constexpr int kMaxTileRetries = 2;
} // namespace

WeatherMapWidget::WeatherMapWidget(QWidget* parent)
    : QWidget(parent),
      m_nam(new QNetworkAccessManager(this)),
      m_tileCache(600),
      m_loopTimer(new QTimer(this)),
      m_overlayExpiryTimer(new QTimer(this)) {
    m_tileClock.start();
#ifdef FW_OPENGL
    const auto platform=QGuiApplication::platformName();
    if (platform!="offscreen" && platform!="minimal" && !qEnvironmentVariableIsSet("FAIRWEATHER_SOFTWARE_MAP")) {
        QOpenGLContext probe;
        if (probe.create()) {
            auto* surface=new MapSurface(this);
            surface->draw=[this](QPainter& p){paintMap(p);};
            m_surface=surface;
        }
    }
#endif
    m_settle.setSingleShot(true);
    m_settle.setInterval(250);
    connect(&m_settle,&QTimer::timeout,this,[this]{settleAuto();});
    connect(this,&WeatherMapWidget::zoomChanged,this,[this]{m_settle.start();});
    connect(&m_fade,&QTimer::timeout,this,[this]{
        m_blend=qMin(1.,m_fadeTime.elapsed()/220.);
        if (m_blend>=1) { m_fade.stop(); m_previous={}; m_previousSite=nullptr; }
        repaintMap();
    });
    setMinimumHeight(380);
    setMouseTracking(true);
    setCursor(Qt::OpenHandCursor);

    m_diskCacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/tiles";
    QDir().mkpath(m_diskCacheDir);
#ifdef Q_OS_UNIX
    QFile::setPermissions(m_diskCacheDir,
                          QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
#endif

    // IEM NEXRAD frames from 50 minutes ago up to current live frame
    m_iemFrames = {
        "nexrad-n0q-900913-m50m",
        "nexrad-n0q-900913-m40m",
        "nexrad-n0q-900913-m30m",
        "nexrad-n0q-900913-m20m",
        "nexrad-n0q-900913-m10m",
        "nexrad-n0q-900913-m05m",
        "nexrad-n0q-900913"
    };
    m_radarFrameIdx = m_iemFrames.size() - 1;

    m_reference = QDateTime::currentDateTimeUtc();
    auto* clock = new QTimer(this);
    connect(clock, &QTimer::timeout, this, [this] { emit radarFrameChanged(currentRadarFrameLabel()); });
    clock->start(30000);
    m_loopTimer->setInterval(900);
    // Repaint periodically so live radar/overlay tiles past their TTL are refetched
    // even when the map sits idle and no refresh is triggered.
    m_overlayExpiryTimer->setInterval(static_cast<int>(kOverlayTileTtlMs));
    connect(m_overlayExpiryTimer, &QTimer::timeout, this, [this]() {
        // Give tiles that exhausted their retries another chance.
        for (auto it = m_tileRetries.begin(); it != m_tileRetries.end();) {
            if (it.value() > kMaxTileRetries) it = m_tileRetries.erase(it);
            else ++it;
        }
        repaintMap();
        if (!isVisible() || !m_radarVisible || m_loopTimer->isActive()) return;
        const auto source = effectiveRadarSource();
        if (m_radarSource==RadarSource::Auto && m_closeZoom && !m_loopTimer->isActive()) {
            if (!m_autoStation || m_radarFrameIdx+1>=frameCount()) settleAuto(true);
            return;
        }
        if (source == RadarSource::RainViewer) emit rainViewerRefreshNeeded();
        if ((source == RadarSource::Local && m_radarFrameIdx + 1 >= frameCount()) ||
            source == RadarSource::Future) resetTimeline();
    });
    m_overlayExpiryTimer->start();
    connect(m_loopTimer, &QTimer::timeout, this, &WeatherMapWidget::advanceRadarFrame);
}

void WeatherMapWidget::setCenter(double lat, double lon, int zoom) {
    m_settle.start();
    m_centerLat = clampLat(lat);
    m_centerLon = qBound(-180.0, lon, 180.0);
    if (zoom >= kMinZoom && zoom <= kMaxZoom) {
        m_zoom = zoom;
        emit zoomChanged(m_zoom);
    }
    repaintMap();
}

void WeatherMapWidget::setLocationMarker(double lat, double lon, const QString& label, bool isUS) {
    setLocationMarker(lat, lon, label, isUS ? QStringLiteral("US") : QString());
}

void WeatherMapWidget::setLocationMarker(double lat, double lon, const QString& label, const QString& countryCode) {
    m_hasMarker = true;
    m_markerLat = lat;
    m_markerLon = lon;
    m_markerLabel = label;
    m_markerCountryCode = countryCode.trimmed().toUpper();
    m_markerIsUS = (m_markerCountryCode == "US");
    settleAuto(true);
}

void WeatherMapWidget::zoomIn() {
    if (m_zoom < kMaxZoom) {
        m_zoom++;
        emit zoomChanged(m_zoom);
        repaintMap();
    }
}

void WeatherMapWidget::zoomOut() {
    if (m_zoom > kMinZoom) {
        m_zoom--;
        emit zoomChanged(m_zoom);
        repaintMap();
    }
}

void WeatherMapWidget::setRadarVisible(bool visible) {
    m_radarVisible = visible;
    settleAuto(true);
}

void WeatherMapWidget::setRadarSource(RadarSource source) {
    m_radarSource = source;
    settleAuto(true);
}

RadarSource WeatherMapWidget::effectiveRadarSource() const {
    if (m_radarSource != RadarSource::Auto) {
        return m_radarSource;
    }
    if (m_autoStation) return RadarSource::Local;
    if (m_markerCountryCode == "US") return RadarSource::IemNexrad;
    if (m_markerCountryCode == "CA") return RadarSource::EcccWms;
    if (m_markerCountryCode == "DE") return RadarSource::DwdWms;
    return RadarSource::RainViewer;
}

void WeatherMapWidget::setRadarLoopPlaying(bool playing) {
    if (playing && frameCount()>1 && m_radarVisible) m_loopTimer->start();
    else m_loopTimer->stop();
}

void WeatherMapWidget::setSatelliteVisible(bool visible) {
    m_satelliteVisible = visible;
    repaintMap();
}

void WeatherMapWidget::setIrCloudsVisible(bool visible) {
    m_irCloudsVisible = visible;
    repaintMap();
}

void WeatherMapWidget::setIrCloudsConfig(const QString& layerName, const QString& satLabel, const QString& timeStr) {
    m_irCloudsLayer = layerName;
    m_irCloudsSatLabel = satLabel;
    m_irCloudsTime = timeStr;
    repaintMap();
}

void WeatherMapWidget::setMapOverlay(MapOverlayKind kind) {
    m_mapOverlay = kind;
    repaintMap();
}

void WeatherMapWidget::setGibsOverlayConfig(MapOverlayKind kind, const QString& layerName, const QString& timeStr) {
    if (kind == MapOverlayKind::GibsPrecip) {
        m_gibsPrecipLayer = layerName;
        m_gibsPrecipTime = timeStr;
    } else if (kind == MapOverlayKind::GibsSnow) {
        m_gibsSnowLayer = layerName;
        m_gibsSnowTime = timeStr;
    }
    repaintMap();
}

void WeatherMapWidget::setAuroraForecast(const AuroraForecast& forecast) {
    m_auroraForecast = forecast;
    repaintMap();
}

void WeatherMapWidget::setTrackerVisible(TrackerLayer layer, bool visible) {
    switch (layer) {
        case TrackerLayer::Hurricane: m_hurricaneVisible = visible; break;
        case TrackerLayer::SevereTornado: m_severeVisible = visible; break;
        case TrackerLayer::IceWinter: m_winterVisible = visible; break;
        case TrackerLayer::AlertAreas: m_alertAreasVisible = visible; break;
        case TrackerLayer::Hazards: m_hazardsVisible = visible; break;
    }
    repaintMap();
}

void WeatherMapWidget::setTrackerFeatures(TrackerLayer layer, const QVector<MapOverlayFeature>& features) {
    switch (layer) {
        case TrackerLayer::Hurricane: m_hurricaneFeatures = features; break;
        case TrackerLayer::SevereTornado: m_severeFeatures = features; break;
        case TrackerLayer::IceWinter: m_winterFeatures = features; break;
        case TrackerLayer::AlertAreas: m_alertAreaFeatures = features; break;
        case TrackerLayer::Hazards: m_hazardFeatures = features; break;
    }
    repaintMap();
}

void WeatherMapWidget::setRainViewerInfo(const RainViewerInfo& info) {
    m_rainViewer = info;
    emit radarFrameChanged(currentRadarFrameLabel());
    repaintMap();
}

void WeatherMapWidget::clearOverlayTileCaches() {
    // Clear memory cache so radar/satellite tiles refresh; OSM tiles reload instantly from disk cache
    m_tileCache.clear();
    m_tileRetries.clear();
    m_tileRetryPending.clear();
    m_tilePermanentMiss.clear();
    m_failedSites.clear();
    settleAuto(true);
}

QPointF WeatherMapWidget::lonLatToScreen(double lon, double lat) const {
    double cx = lonToTileX(m_centerLon, m_zoom) * kTileSize;
    double cy = latToTileY(m_centerLat, m_zoom) * kTileSize;
    double px = lonToTileX(lon, m_zoom) * kTileSize;
    double py = latToTileY(lat, m_zoom) * kTileSize;
    return QPointF(width() / 2.0 + (px - cx), height() / 2.0 + (py - cy));
}

QPointF WeatherMapWidget::screenToLonLat(const QPointF& pos) const {
    double cx = lonToTileX(m_centerLon, m_zoom) * kTileSize;
    double cy = latToTileY(m_centerLat, m_zoom) * kTileSize;
    double tx = (cx + (pos.x() - width() / 2.0)) / kTileSize;
    double ty = (cy + (pos.y() - height() / 2.0)) / kTileSize;
    return QPointF(tileXToLon(tx, m_zoom), tileYToLat(ty, m_zoom));
}

QPixmap WeatherMapWidget::fetchOrGetTile(const QString& cacheKey, const QUrl& url, bool diskCache) {
    const qint64 nowMs = m_tileClock.elapsed();
    QPixmap stale;
    if (CachedTile* cached = m_tileCache.object(cacheKey)) {
        // Disk-backed (OSM) tiles never expire here; live overlay tiles expire after the TTL.
        if (diskCache || cached->diskBacked || nowMs - cached->fetchedMs < kOverlayTileTtlMs) {
            return cached->pixmap;
        }
        // Expired: keep drawing the old tile while a fresh one is fetched.
        stale = cached->pixmap;
    }

    QString diskPath;
    if (diskCache) {
        diskPath = m_diskCacheDir + "/" + cacheKey + ".png";
        if (QFile::exists(diskPath)) {
            QPixmap pm;
            if (pm.load(diskPath)) {
                m_tileCache.insert(cacheKey, new CachedTile{pm, nowMs, true});
                return pm;
            }
        }
    }

    if (!url.isValid() || url.scheme().compare("https", Qt::CaseInsensitive) != 0) {
        return stale;
    }
    if (!isAllowedTileUrl(url)) {
        return stale;
    }
    if (m_inFlight.contains(cacheKey) || m_tileRetryPending.contains(cacheKey) ||
        m_tilePermanentMiss.contains(cacheKey)) {
        return stale;
    }
    if (m_tileRetries.value(cacheKey, 0) > kMaxTileRetries) {
        // Gave up (permanent error or retries exhausted); wait for a refresh or expiry sweep.
        return stale;
    }
    m_inFlight.insert(cacheKey);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QString("Fairweather/%1 (Linux Desktop Weather App)").arg(kAppVersion));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(12000);

    QNetworkReply* reply = m_nam->get(req);
    attachResponseSizeGuard(reply, kMaxTileResponseBytes);
    connect(reply, &QNetworkReply::finished, this, [this, reply, cacheKey, diskCache, diskPath]() {
        reply->deleteLater();
        m_inFlight.remove(cacheKey);
        if (reply->error() != QNetworkReply::NoError) {
            scheduleTileRetry(cacheKey, reply);
            return;
        }
        QByteArray bytes;
        if (!readBoundedReply(reply, kMaxTileResponseBytes, bytes)) {
            scheduleTileRetry(cacheKey, reply);
            return;
        }
        QPixmap pm;
        if (pm.loadFromData(bytes)) {
            m_tileCache.insert(cacheKey, new CachedTile{pm, m_tileClock.elapsed(), diskCache});
            m_tileRetries.remove(cacheKey);
            if (diskCache && !diskPath.isEmpty()) {
                QDir().mkpath(QFileInfo(diskPath).absolutePath());
                QFile f(diskPath);
                if (f.open(QIODevice::WriteOnly)) {
#ifdef Q_OS_UNIX
                    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
#endif
                    f.write(bytes);
                }
            }
            repaintMap();
        } else {
            // Undecodable body (e.g. truncated or an error document); treat as transient.
            scheduleTileRetry(cacheKey, reply);
        }
    });

    return stale;
}

void WeatherMapWidget::scheduleTileRetry(const QString& cacheKey, QNetworkReply* reply) {
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const bool permanent = status >= 400 && status < 500 && status != 408 && status != 429;
    const int attempts = m_tileRetries.value(cacheKey, 0);
    if (permanent) {
        m_tilePermanentMiss.insert(cacheKey);
        m_tileRetries.remove(cacheKey);
        return;
    }
    if (attempts >= kMaxTileRetries) {
        m_tileRetries.insert(cacheKey, kMaxTileRetries + 1);
        return;
    }
    const int attempt = attempts + 1;
    m_tileRetries.insert(cacheKey, attempt);
    m_tileRetryPending.insert(cacheKey);
    QTimer::singleShot(1500 * attempt, this, [this, cacheKey]() {
        m_tileRetryPending.remove(cacheKey);
        repaintMap(); // re-requests the tile if it is still visible
    });
}

void WeatherMapWidget::drawTileLayer(QPainter& p, const QString& layerId, int tileZoom, double opacity,
                                     bool diskCache, const std::function<QUrl(int z, int x, int y)>& urlBuilder) {
    int n = 1 << tileZoom;
    double scale = std::pow(2.0, m_zoom - tileZoom);
    double scaledTileSize = kTileSize * scale;

    double centerWorldX = lonToTileX(m_centerLon, m_zoom) * kTileSize;
    double centerWorldY = latToTileY(m_centerLat, m_zoom) * kTileSize;

    double leftWorldX = centerWorldX - width() / 2.0;
    double topWorldY = centerWorldY - height() / 2.0;

    int minX = static_cast<int>(std::floor(leftWorldX / scaledTileSize));
    int maxX = static_cast<int>(std::floor((leftWorldX + width()) / scaledTileSize));
    int minY = qMax(0, static_cast<int>(std::floor(topWorldY / scaledTileSize)));
    int maxY = qMin(n - 1, static_cast<int>(std::floor((topWorldY + height()) / scaledTileSize)));

    p.save();
    p.setOpacity(opacity);

    for (int ty = minY; ty <= maxY; ++ty) {
        for (int tx = minX; tx <= maxX; ++tx) {
            int wrappedX = ((tx % n) + n) % n;
            QString key = QString("%1_%2_%3_%4").arg(layerId).arg(tileZoom).arg(wrappedX).arg(ty);
            QPixmap pm = fetchOrGetTile(key, urlBuilder(tileZoom, wrappedX, ty), diskCache);
            if (!pm.isNull()) {
                double sx = tx * scaledTileSize - leftWorldX;
                double sy = ty * scaledTileSize - topWorldY;
                QRectF target(sx, sy, scaledTileSize + 0.5, scaledTileSize + 0.5);
                p.drawPixmap(target, pm, QRectF(pm.rect()));
            }
        }
    }

    p.restore();
}

void WeatherMapWidget::drawTrackerLayer(QPainter& p, TrackerLayer layer) {
    const QVector<MapOverlayFeature>* list = nullptr;
    switch (layer) {
        case TrackerLayer::Hurricane:
            if (!m_hurricaneVisible) return;
            list = &m_hurricaneFeatures;
            break;
        case TrackerLayer::SevereTornado:
            if (!m_severeVisible) return;
            list = &m_severeFeatures;
            break;
        case TrackerLayer::IceWinter:
            if (!m_winterVisible) return;
            list = &m_winterFeatures;
            break;
        case TrackerLayer::AlertAreas:
            if (!m_alertAreasVisible) return;
            list = &m_alertAreaFeatures;
            break;
        case TrackerLayer::Hazards:
            if (!m_hazardsVisible) return;
            list = &m_hazardFeatures;
            break;
    }
    if (!list || list->isEmpty()) return;

    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);

    for (const auto& f : *list) {
        p.setBrush(f.fillColor);
        p.setPen(QPen(f.strokeColor, f.strokeWidth));

        for (const auto& poly : f.polygons) {
            if (poly.outer.size() < 3) continue;
            QPainterPath path;
            QPolygonF outerScr;
            outerScr.reserve(poly.outer.size());
            for (const auto& pt : poly.outer) {
                outerScr.append(lonLatToScreen(pt.x(), pt.y()));
            }
            if (!outerScr.boundingRect().intersects(QRectF(rect()).adjusted(-8,-8,8,8))) continue;
            path.addPolygon(outerScr);
            path.closeSubpath();

            for (const auto& hole : poly.holes) {
                if (hole.size() < 3) continue;
                QPolygonF holeScr;
                holeScr.reserve(hole.size());
                for (const auto& pt : hole) {
                    holeScr.append(lonLatToScreen(pt.x(), pt.y()));
                }
                QPainterPath hp;
                hp.addPolygon(holeScr);
                hp.closeSubpath();
                path = path.subtracted(hp);
            }
            p.drawPath(path);
        }

        for (const auto& line : f.polylines) {
            if (line.size() < 2) continue;
            QPolygonF scr;
            scr.reserve(line.size());
            for (const auto& pt : line) {
                scr.append(lonLatToScreen(pt.x(), pt.y()));
            }
            p.setBrush(Qt::NoBrush);
            if (!scr.boundingRect().adjusted(-8,-8,8,8).intersects(rect())) continue;
            p.drawPolyline(scr);
        }

        for (const auto& pt : f.points) {
            QPointF scr = lonLatToScreen(pt.x(), pt.y());
            if (!QRectF(rect()).adjusted(-200,-12,12,12).contains(scr)) continue;
            p.setBrush(f.fillColor);
            p.setPen(QPen(f.strokeColor, 2.0));
            p.drawEllipse(scr, 8, 8);
            p.setPen(Qt::white);
            p.drawText(QRectF(scr.x() + 10, scr.y() - 10, 180, 20), Qt::AlignLeft | Qt::AlignVCenter, f.title);
        }
    }

    p.restore();
}

void WeatherMapWidget::drawAuroraOverlay(QPainter& p) {
    if (m_mapOverlay != MapOverlayKind::AuroraOval || !m_auroraForecast.valid || m_auroraForecast.points.isEmpty()) {
        return;
    }
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    const QRectF bounds = rect().adjusted(-30, -30, 30, 30);
    const double radius = qBound(4.0, 2.5 * std::pow(1.45, m_zoom - 3), 26.0);

    for (const auto& pt : m_auroraForecast.points) {
        if (pt.probability < 10) continue;
        QPointF scr = lonLatToScreen(pt.lon, pt.lat);
        if (!bounds.contains(scr)) continue;

        QColor col;
        if (pt.probability >= 50) {
            col = QColor(180, 70, 245, qMin(165, 65 + pt.probability));
        } else if (pt.probability >= 25) {
            col = QColor(40, 225, 165, qMin(145, 45 + pt.probability * 2));
        } else {
            col = QColor(50, 215, 110, qMin(110, 30 + pt.probability * 3));
        }
        p.setBrush(col);
        p.drawEllipse(scr, radius, radius);
    }
    p.restore();
}

void WeatherMapWidget::drawLocationMarker(QPainter& p) {
    if (!m_hasMarker) return;
    QPointF pos = lonLatToScreen(m_markerLon, m_markerLat);
    if (!rect().adjusted(-40, -40, 40, 40).contains(pos.toPoint())) return;

    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);

    // Pin dot
    p.setPen(QPen(Qt::white, 2.5));
    p.setBrush(QColor(22, 118, 224));
    p.drawEllipse(pos, 7, 7);

    // Label pill
    if (!m_markerLabel.isEmpty()) {
        QFont f = font();
        f.setBold(true);
        f.setPointSize(9);
        p.setFont(f);
        QFontMetrics fm(f);
        QRect textRect = fm.boundingRect(m_markerLabel);
        QRectF pill(pos.x() + 11, pos.y() - textRect.height() / 2.0 - 3, textRect.width() + 12, textRect.height() + 6);
        p.setPen(QPen(QColor(30, 50, 80, 160), 1));
        p.setBrush(QColor(255, 255, 255, 225));
        p.drawRoundedRect(pill, 4, 4);
        p.setPen(QColor(20, 35, 55));
        p.drawText(pill, Qt::AlignCenter, m_markerLabel);
    }
    p.restore();
}

void WeatherMapWidget::drawAttributionHud(QPainter& p) {
    QStringList sources;
    sources << (m_darkMap ? "Esri, HERE, Garmin, © OSM contributors" : "© OpenStreetMap");
    if (m_radarVisible) {
        switch (effectiveRadarSource()) {
            case RadarSource::Local: sources << "NOAA Level II via Unidata"; break;
            case RadarSource::Future: sources << "Forecast © ECCC"; break;
            case RadarSource::IemNexrad:
            case RadarSource::Auto:
                sources << "IEM NEXRAD";
                break;
            case RadarSource::EcccWms:
                sources << "ECCC GeoMet";
                break;
            case RadarSource::DwdWms:
                sources << "DWD Radar";
                break;
            case RadarSource::RainViewer:
                sources << "RainViewer";
                break;
        }
    }
    if (m_satelliteVisible) {
        sources << "IEM GOES-East";
    }
    if (m_irCloudsVisible && !m_irCloudsTime.isEmpty()) {
        sources << QString("NASA GIBS %1 IR").arg(m_irCloudsSatLabel.isEmpty() ? "Clouds" : m_irCloudsSatLabel);
    }
    if (m_mapOverlay == MapOverlayKind::GibsPrecip && !m_gibsPrecipTime.isEmpty()) {
        sources << "NASA GIBS IMERG";
    } else if (m_mapOverlay == MapOverlayKind::GibsSnow && !m_gibsSnowTime.isEmpty()) {
        sources << "NASA GIBS Snow";
    } else if (m_mapOverlay == MapOverlayKind::AuroraOval) {
        sources << "NOAA SWPC Aurora";
    }
    if (m_hazardsVisible) {
        sources << "NASA EONET / USGS";
    }
    if (m_hurricaneVisible || m_severeVisible || m_winterVisible) {
        sources << "NOAA NHC/SPC/WPC/NWS";
    }

    QString text = QString("Zoom %1  |  %2").arg(m_zoom).arg(sources.join(" • "));
    p.save();
    QFont f = font();
    f.setPointSize(8);
    p.setFont(f);
    QFontMetrics fm(f);
    int w = qMin(width() - 16, fm.horizontalAdvance(text) + 14);
    int h = fm.height() + 6;
    QRect bg(width() - w - 8, height() - h - 6, w, h);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(15, 23, 36, 195));
    p.drawRoundedRect(bg, 4, 4);
    p.setPen(QColor(235, 242, 252));
    p.drawText(bg.adjusted(5, 0, -5, 0), Qt::AlignCenter, fm.elidedText(text, Qt::ElideRight, w - 10));
    p.restore();
}

void WeatherMapWidget::repaintMap() {
    if (m_surface) m_surface->update();
    else update();
}

void WeatherMapWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    if (m_surface) m_surface->setGeometry(rect());
}

void WeatherMapWidget::paintEvent(QPaintEvent*) {
    if (m_surface) return;
    QPainter p(this);
    paintMap(p);
}

void WeatherMapWidget::paintMap(QPainter& p) {
    p.fillRect(rect(), m_darkMap ? QColor("#182330") : QColor(206, 224, 242));
    if (m_darkMap) {
        drawTileLayer(p, "esriBase", m_zoom, 1, true, [](int z,int x,int y) {
            return QUrl(QString("https://services.arcgisonline.com/ArcGIS/rest/services/Canvas/World_Dark_Gray_Base/MapServer/tile/%1/%2/%3").arg(z).arg(y).arg(x));
        });
    } else {
        drawTileLayer(p, "osm", m_zoom, 1, true, [](int z,int x,int y) {
            return QUrl(QString("https://tile.openstreetmap.org/%1/%2/%3.png").arg(z).arg(x).arg(y));
        });
    }

    // 2a. NASA GIBS Infrared Clouds (rendered beneath radar)
    if (m_irCloudsVisible && !m_irCloudsLayer.isEmpty() && !m_irCloudsTime.isEmpty()) {
        int irZoom = qMin(m_zoom, 6);
        QString layer = m_irCloudsLayer;
        QString timeStr = m_irCloudsTime;
        drawTileLayer(p, "gibs_ir_" + layer + "_" + timeStr, irZoom, 0.48, false,
                      [layer, timeStr](int z, int x, int y) {
                          return gibsWmtsTileUrl(layer, timeStr, z, x, y);
                      });
    }

    // 2b. GOES-East Visible Satellite Tiles (IEM Web Mercator)
    if (m_satelliteVisible) {
        int satZoom = qMin(m_zoom, 8);
        drawTileLayer(p, "iem_goes", satZoom, 0.55, false, [](int z, int x, int y) {
            return QUrl(QString("https://mesonet.agron.iastate.edu/cache/tile.py/1.0.0/goes-east-vis-1km-900913/%1/%2/%3.png")
                            .arg(z).arg(x).arg(y));
        });
    }

    // 2c. Global GIBS Overlays (Precipitation / Snow Cover)
    if (m_mapOverlay == MapOverlayKind::GibsPrecip && !m_gibsPrecipTime.isEmpty()) {
        int gZoom = qMin(m_zoom, 6);
        QString layer = m_gibsPrecipLayer;
        QString timeStr = m_gibsPrecipTime;
        drawTileLayer(p, "gibs_precip_" + timeStr, gZoom, 0.55, false,
                      [layer, timeStr](int z, int x, int y) {
                          return gibsWmtsTileUrl(layer, timeStr, z, x, y);
                      });
    } else if (m_mapOverlay == MapOverlayKind::GibsSnow && !m_gibsSnowTime.isEmpty()) {
        int gZoom = qMin(m_zoom, 8);
        QString layer = m_gibsSnowLayer;
        QString timeStr = m_gibsSnowTime;
        drawTileLayer(p, "gibs_snow_" + timeStr, gZoom, 0.55, false,
                      [layer, timeStr](int z, int x, int y) {
                          return gibsWmtsTileUrl(layer, timeStr, z, x, y);
                      });
    }

    // 3. Live Radar Overlay (US IEM NEXRAD / CA ECCC GeoMet WMS / DE DWD WMS / Global RainViewer)
    if (m_radarVisible) {
        const RadarSource src = effectiveRadarSource();
        if (src == RadarSource::Local) {
            if (m_autoStation && m_previous.isNull() && (m_handoff || m_blend<1)) {
                // Keep live regional coverage during the initial station download.
                drawTileLayer(p,m_iemFrames.last(),qMin(m_zoom,10),m_opacity*(m_image.isNull()?1.:1.-m_blend),
                    false,[](int z,int x,int y) {
                    return QUrl(QString("https://mesonet.agron.iastate.edu/cache/tile.py/1.0.0/nexrad-n0q-900913/%1/%2/%3.png")
                        .arg(z).arg(x).arg(y));
                });
            }
            drawLocal(p);
        } else if (src == RadarSource::Future) {
            drawForecast(p);
        } else if (src == RadarSource::IemNexrad) {
            QString frame = m_iemFrames.value(m_radarFrameIdx, "nexrad-n0q-900913");
            int radZoom = qMin(m_zoom, 10);
            drawTileLayer(p, frame, radZoom, m_opacity, false, [frame](int z, int x, int y) {
                return QUrl(QString("https://mesonet.agron.iastate.edu/cache/tile.py/1.0.0/%1/%2/%3/%4.png")
                                .arg(frame).arg(z).arg(x).arg(y));
            });
        } else if (src == RadarSource::EcccWms) {
            int radZoom = qMin(m_zoom, 10);
            drawTileLayer(p, "eccc_wms", radZoom, m_opacity, false, [](int z, int x, int y) {
                WebMercatorBbox b = tileToWebMercatorBbox(z, x, y);
                return QUrl(QString("https://geo.weather.gc.ca/geomet?service=WMS&version=1.3.0&request=GetMap"
                                    "&layers=RADAR_1KM_RRAI&styles=&format=image/png&transparent=true"
                                    "&crs=EPSG:3857&width=256&height=256&bbox=%1,%2,%3,%4")
                                .arg(b.minX, 0, 'f', 3)
                                .arg(b.minY, 0, 'f', 3)
                                .arg(b.maxX, 0, 'f', 3)
                                .arg(b.maxY, 0, 'f', 3));
            });
        } else if (src == RadarSource::DwdWms) {
            int radZoom = qMin(m_zoom, 10);
            drawTileLayer(p, "dwd_wms", radZoom, m_opacity, false, [](int z, int x, int y) {
                WebMercatorBbox b = tileToWebMercatorBbox(z, x, y);
                return QUrl(QString("https://maps.dwd.de/geoserver/dwd/wms?service=WMS&version=1.3.0&request=GetMap"
                                    "&layers=dwd:Niederschlagsradar&styles=&format=image/png&transparent=true"
                                    "&crs=EPSG:3857&width=256&height=256&bbox=%1,%2,%3,%4")
                                .arg(b.minX, 0, 'f', 3)
                                .arg(b.minY, 0, 'f', 3)
                                .arg(b.maxX, 0, 'f', 3)
                                .arg(b.maxY, 0, 'f', 3));
            });
        } else if (m_rainViewer.valid &&
                   isAllowedRainViewerHost(m_rainViewer.host) &&
                   isAllowedRainViewerPath(m_rainViewer.latestRadarPath)) {
            int rvZoom = qMin(m_zoom, 7);
            QString host = m_rainViewer.host;
            QString path = m_rainViewer.latestRadarPath;
            drawTileLayer(p, "rv_" + QString::number(m_rainViewer.timestamp), rvZoom, m_opacity, false,
                          [host, path](int z, int x, int y) {
                              return QUrl(QString("%1%2/256/%3/%4/%5/2/1_1.png").arg(host, path).arg(z).arg(x).arg(y));
                          });
        }
    }

    if (m_darkMap) {
        drawTileLayer(p, "esriLabels", m_zoom, 1, true, [](int z,int x,int y) {
            return QUrl(QString("https://services.arcgisonline.com/ArcGIS/rest/services/Canvas/World_Dark_Gray_Reference/MapServer/tile/%1/%2/%3").arg(z).arg(y).arg(x));
        });
    }
    // 4. Aurora Oval Overlay (NOAA SWPC OVATION Prime)
    drawAuroraOverlay(p);

    // 5. Tracker & Alert Vector Layers (order: Alert Areas -> Winter -> Severe -> Hurricanes -> Hazards on top)
    drawTrackerLayer(p, TrackerLayer::AlertAreas);
    drawTrackerLayer(p, TrackerLayer::IceWinter);
    drawTrackerLayer(p, TrackerLayer::SevereTornado);
    drawTrackerLayer(p, TrackerLayer::Hurricane);
    drawTrackerLayer(p, TrackerLayer::Hazards);

    // 6. Location Marker & Attribution HUD
    drawLocationMarker(p);
    drawAttributionHud(p);
    if (m_radarVisible) drawLegend(p);
}

void WeatherMapWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragMoved = false;
        m_lastMousePos = event->position();
        m_pressPos = event->position();
        setCursor(Qt::ClosedHandCursor);
    }
}

void WeatherMapWidget::mouseMoveEvent(QMouseEvent* event) {
    if (!m_dragging) return;
    QPointF delta = event->position() - m_lastMousePos;
    m_lastMousePos = event->position();
    if ((event->position() - m_pressPos).manhattanLength() > 4.0) {
        m_dragMoved = true;
    }

    double cx = lonToTileX(m_centerLon, m_zoom) * kTileSize - delta.x();
    double cy = latToTileY(m_centerLat, m_zoom) * kTileSize - delta.y();
    m_centerLon = qBound(-180.0, tileXToLon(cx / kTileSize, m_zoom), 180.0);
    m_centerLat = clampLat(tileYToLat(cy / kTileSize, m_zoom));
    repaintMap();
}

void WeatherMapWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) return;
    if (m_dragMoved) m_settle.start();
    m_dragging = false;
    setCursor(Qt::OpenHandCursor);

    if (!m_dragMoved) {
        QPointF lonLat = screenToLonLat(event->position());
        // Hit-test top-down: Hurricane -> Severe -> Winter
        auto hitList = [&](const QVector<MapOverlayFeature>& list, bool enabled) -> bool {
            if (!enabled) return false;
            for (int i = list.size() - 1; i >= 0; --i) {
                if (pointInFeature(lonLat, list[i])) {
                    emit featureClicked(list[i]);
                    return true;
                }
            }
            return false;
        };
        if (!hitList(m_hazardFeatures, m_hazardsVisible)) {
            if (!hitList(m_hurricaneFeatures, m_hurricaneVisible)) {
                if (!hitList(m_severeFeatures, m_severeVisible)) {
                    if (!hitList(m_winterFeatures, m_winterVisible)) {
                        hitList(m_alertAreaFeatures, m_alertAreasVisible);
                    }
                }
            }
        }
    }
}

void WeatherMapWidget::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_zoom < kMaxZoom) {
        QPointF lonLat = screenToLonLat(event->position());
        m_centerLon = lonLat.x();
        m_centerLat = clampLat(lonLat.y());
        zoomIn();
    }
}

void WeatherMapWidget::wheelEvent(QWheelEvent* event) {
    int delta = event->angleDelta().y();
    if (delta == 0) return;

    int newZoom = qBound(kMinZoom, m_zoom + (delta > 0 ? 1 : -1), kMaxZoom);
    if (newZoom == m_zoom) return;

    // Anchor zoom to mouse cursor position
    QPointF mousePos = event->position();
    QPointF beforeLonLat = screenToLonLat(mousePos);
    m_zoom = newZoom;
    QPointF afterScreen = lonLatToScreen(beforeLonLat.x(), beforeLonLat.y());
    QPointF shift = afterScreen - mousePos;

    double cx = lonToTileX(m_centerLon, m_zoom) * kTileSize + shift.x();
    double cy = latToTileY(m_centerLat, m_zoom) * kTileSize + shift.y();
    m_centerLon = qBound(-180.0, tileXToLon(cx / kTileSize, m_zoom), 180.0);
    m_centerLat = clampLat(tileYToLat(cy / kTileSize, m_zoom));

    emit zoomChanged(m_zoom);
    repaintMap();
    event->accept();
}

} // namespace fw
