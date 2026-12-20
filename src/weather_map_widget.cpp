#include "weather_map_widget.h"
#include "weather_types.h"
#include "weather_utils.h"

#include <QDir>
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
constexpr int kTileSize = 256;
constexpr int kMinZoom = 3;
constexpr int kMaxZoom = 12;
} // namespace

WeatherMapWidget::WeatherMapWidget(QWidget* parent)
    : QWidget(parent),
      m_nam(new QNetworkAccessManager(this)),
      m_tileCache(600),
      m_loopTimer(new QTimer(this)) {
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

    m_loopTimer->setInterval(750);
    connect(m_loopTimer, &QTimer::timeout, this, &WeatherMapWidget::advanceRadarFrame);
}

void WeatherMapWidget::setCenter(double lat, double lon, int zoom) {
    m_centerLat = clampLat(lat);
    m_centerLon = qBound(-180.0, lon, 180.0);
    if (zoom >= kMinZoom && zoom <= kMaxZoom) {
        m_zoom = zoom;
        emit zoomChanged(m_zoom);
    }
    update();
}

void WeatherMapWidget::setLocationMarker(double lat, double lon, const QString& label, bool isUS) {
    m_hasMarker = true;
    m_markerLat = lat;
    m_markerLon = lon;
    m_markerLabel = label;
    m_markerIsUS = isUS;
    update();
}

void WeatherMapWidget::zoomIn() {
    if (m_zoom < kMaxZoom) {
        m_zoom++;
        emit zoomChanged(m_zoom);
        update();
    }
}

void WeatherMapWidget::zoomOut() {
    if (m_zoom > kMinZoom) {
        m_zoom--;
        emit zoomChanged(m_zoom);
        update();
    }
}

void WeatherMapWidget::setRadarVisible(bool visible) {
    m_radarVisible = visible;
    if (!visible && m_loopTimer->isActive()) {
        m_loopTimer->stop();
    }
    update();
}

void WeatherMapWidget::setRadarLoopPlaying(bool playing) {
    if (playing && m_radarVisible && m_markerIsUS) {
        m_loopTimer->start();
    } else {
        m_loopTimer->stop();
        m_radarFrameIdx = m_iemFrames.size() - 1;
        emit radarFrameChanged(currentRadarFrameLabel());
    }
    update();
}

void WeatherMapWidget::setSatelliteVisible(bool visible) {
    m_satelliteVisible = visible;
    update();
}

void WeatherMapWidget::setTrackerVisible(TrackerLayer layer, bool visible) {
    switch (layer) {
        case TrackerLayer::Hurricane: m_hurricaneVisible = visible; break;
        case TrackerLayer::SevereTornado: m_severeVisible = visible; break;
        case TrackerLayer::IceWinter: m_winterVisible = visible; break;
    }
    update();
}

void WeatherMapWidget::setTrackerFeatures(TrackerLayer layer, const QVector<MapOverlayFeature>& features) {
    switch (layer) {
        case TrackerLayer::Hurricane: m_hurricaneFeatures = features; break;
        case TrackerLayer::SevereTornado: m_severeFeatures = features; break;
        case TrackerLayer::IceWinter: m_winterFeatures = features; break;
    }
    update();
}

void WeatherMapWidget::setRainViewerInfo(const RainViewerInfo& info) {
    m_rainViewer = info;
    update();
}

void WeatherMapWidget::clearOverlayTileCaches() {
    // Clear memory cache so radar/satellite tiles refresh; OSM tiles reload instantly from disk cache
    m_tileCache.clear();
    update();
}

QString WeatherMapWidget::currentRadarFrameLabel() const {
    if (!m_markerIsUS && m_rainViewer.valid) {
        return "RainViewer Live";
    }
    static const char* labels[] = {"-50 min", "-40 min", "-30 min", "-20 min", "-10 min", "-5 min", "Live"};
    int idx = qBound(0, m_radarFrameIdx, 6);
    return QString("NEXRAD %1").arg(labels[idx]);
}

void WeatherMapWidget::advanceRadarFrame() {
    m_radarFrameIdx = (m_radarFrameIdx + 1) % m_iemFrames.size();
    emit radarFrameChanged(currentRadarFrameLabel());
    update();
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
    if (QPixmap* cached = m_tileCache.object(cacheKey)) {
        return *cached;
    }

    QString diskPath;
    if (diskCache) {
        diskPath = m_diskCacheDir + "/" + cacheKey + ".png";
        if (QFile::exists(diskPath)) {
            QPixmap pm;
            if (pm.load(diskPath)) {
                m_tileCache.insert(cacheKey, new QPixmap(pm));
                return pm;
            }
        }
    }

    if (!url.isValid() || url.scheme().compare("https", Qt::CaseInsensitive) != 0) {
        return QPixmap();
    }
    if (m_inFlight.contains(cacheKey)) {
        return QPixmap();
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
            return;
        }
        QByteArray bytes;
        if (!readBoundedReply(reply, kMaxTileResponseBytes, bytes)) {
            return;
        }
        QPixmap pm;
        if (pm.loadFromData(bytes)) {
            m_tileCache.insert(cacheKey, new QPixmap(pm));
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
            update();
        }
    });

    return QPixmap();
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
            p.drawPolyline(scr);
        }

        for (const auto& pt : f.points) {
            QPointF scr = lonLatToScreen(pt.x(), pt.y());
            p.setBrush(f.fillColor);
            p.setPen(QPen(f.strokeColor, 2.0));
            p.drawEllipse(scr, 8, 8);
            p.setPen(Qt::white);
            p.drawText(QRectF(scr.x() + 10, scr.y() - 10, 180, 20), Qt::AlignLeft | Qt::AlignVCenter, f.title);
        }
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
    sources << "© OpenStreetMap contributors";
    if (m_radarVisible) {
        sources << (m_markerIsUS ? "IEM NEXRAD" : "RainViewer");
    }
    if (m_satelliteVisible) {
        sources << "IEM GOES-East";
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
    int w = fm.horizontalAdvance(text) + 14;
    int h = fm.height() + 6;
    QRect bg(width() - w - 8, height() - h - 6, w, h);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(15, 23, 36, 195));
    p.drawRoundedRect(bg, 4, 4);
    p.setPen(QColor(235, 242, 252));
    p.drawText(bg, Qt::AlignCenter, text);
    p.restore();
}

void WeatherMapWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), QColor(206, 224, 242));

    // 1. Base map (OpenStreetMap)
    drawTileLayer(p, "osm", m_zoom, 1.0, true, [](int z, int x, int y) {
        return QUrl(QString("https://tile.openstreetmap.org/%1/%2/%3.png").arg(z).arg(x).arg(y));
    });

    // 2. GOES-East Satellite Tiles (IEM Web Mercator)
    if (m_satelliteVisible) {
        int satZoom = qMin(m_zoom, 8);
        drawTileLayer(p, "iem_goes", satZoom, 0.55, false, [](int z, int x, int y) {
            return QUrl(QString("https://mesonet.agron.iastate.edu/cache/tile.py/1.0.0/goes-east-vis-1km-900913/%1/%2/%3.png")
                            .arg(z).arg(x).arg(y));
        });
    }

    // 3. Live Radar Overlay (IEM NEXRAD for US, RainViewer for outside US)
    if (m_radarVisible) {
        if (m_markerIsUS) {
            QString frame = m_iemFrames.value(m_radarFrameIdx, "nexrad-n0q-900913");
            int radZoom = qMin(m_zoom, 10);
            drawTileLayer(p, frame, radZoom, 0.72, false, [frame](int z, int x, int y) {
                return QUrl(QString("https://mesonet.agron.iastate.edu/cache/tile.py/1.0.0/%1/%2/%3/%4.png")
                                .arg(frame).arg(z).arg(x).arg(y));
            });
        } else if (m_rainViewer.valid &&
                   isAllowedRainViewerHost(m_rainViewer.host) &&
                   isAllowedRainViewerPath(m_rainViewer.latestRadarPath)) {
            // RainViewer free tiles have a zoom cap (z <= 7)
            int rvZoom = qMin(m_zoom, 7);
            QString host = m_rainViewer.host;
            QString path = m_rainViewer.latestRadarPath;
            drawTileLayer(p, "rv_" + QString::number(m_rainViewer.timestamp), rvZoom, 0.72, false,
                          [host, path](int z, int x, int y) {
                              return QUrl(QString("%1%2/256/%3/%4/%5/2/1_1.png").arg(host, path).arg(z).arg(x).arg(y));
                          });
        }
    }

    // 4. Tracker Vector Layers (order: Winter -> Severe -> Hurricanes on top)
    drawTrackerLayer(p, TrackerLayer::IceWinter);
    drawTrackerLayer(p, TrackerLayer::SevereTornado);
    drawTrackerLayer(p, TrackerLayer::Hurricane);

    // 5. Location Marker & Attribution HUD
    drawLocationMarker(p);
    drawAttributionHud(p);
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
    update();
}

void WeatherMapWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) return;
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
        if (!hitList(m_hurricaneFeatures, m_hurricaneVisible)) {
            if (!hitList(m_severeFeatures, m_severeVisible)) {
                hitList(m_winterFeatures, m_winterVisible);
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
    update();
    event->accept();
}

} // namespace fw
