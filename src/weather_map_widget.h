#pragma once

#include "map_types.h"
#include "tracker_client.h"

#include <QCache>
#include <QNetworkAccessManager>
#include <QPixmap>
#include <QSet>
#include <QTimer>
#include <QWidget>
#include <functional>

namespace fw {

class WeatherMapWidget : public QWidget {
    Q_OBJECT
public:
    explicit WeatherMapWidget(QWidget* parent = nullptr);

    void setCenter(double lat, double lon, int zoom = -1);
    void setLocationMarker(double lat, double lon, const QString& label, bool isUS);
    void zoomIn();
    void zoomOut();
    int zoomLevel() const { return m_zoom; }

    void setRadarVisible(bool visible);
    void setRadarLoopPlaying(bool playing);
    void setSatelliteVisible(bool visible);
    void setTrackerVisible(TrackerLayer layer, bool visible);

    void setTrackerFeatures(TrackerLayer layer, const QVector<MapOverlayFeature>& features);
    void setRainViewerInfo(const RainViewerInfo& info);
    void clearOverlayTileCaches();

    QString currentRadarFrameLabel() const;

signals:
    void featureClicked(const fw::MapOverlayFeature& feature);
    void zoomChanged(int zoom);
    void radarFrameChanged(const QString& label);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    QPointF lonLatToScreen(double lon, double lat) const;
    QPointF screenToLonLat(const QPointF& pos) const;

    QPixmap fetchOrGetTile(const QString& cacheKey, const QUrl& url, bool diskCache);
    void drawTileLayer(QPainter& p, const QString& layerId, int tileZoom, double opacity, bool diskCache,
                       const std::function<QUrl(int z, int x, int y)>& urlBuilder);
    void drawTrackerLayer(QPainter& p, TrackerLayer layer);
    void drawLocationMarker(QPainter& p);
    void drawAttributionHud(QPainter& p);
    void advanceRadarFrame();

    QNetworkAccessManager* m_nam = nullptr;
    QCache<QString, QPixmap> m_tileCache;
    QSet<QString> m_inFlight;
    QString m_diskCacheDir;

    double m_centerLat = 39.5;
    double m_centerLon = -96.0;
    int m_zoom = 5;

    bool m_hasMarker = false;
    double m_markerLat = 41.85;
    double m_markerLon = -87.65;
    QString m_markerLabel;
    bool m_markerIsUS = true;

    bool m_radarVisible = true;
    bool m_satelliteVisible = false;
    bool m_hurricaneVisible = true;
    bool m_severeVisible = true;
    bool m_winterVisible = true;

    RainViewerInfo m_rainViewer;
    QStringList m_iemFrames;
    int m_radarFrameIdx = 0; // last index = latest live frame
    QTimer* m_loopTimer = nullptr;

    QVector<MapOverlayFeature> m_hurricaneFeatures;
    QVector<MapOverlayFeature> m_severeFeatures;
    QVector<MapOverlayFeature> m_winterFeatures;

    bool m_dragging = false;
    bool m_dragMoved = false;
    QPointF m_lastMousePos;
    QPointF m_pressPos;
};

} // namespace fw
