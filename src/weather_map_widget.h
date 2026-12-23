#pragma once

#include "map_types.h"
#include "weather_types.h"
#include "tracker_client.h"

#include "radar/level2.h"
#include <QCache>
#include <QImage>
#include <QPointer>
#include <QNetworkReply>
#include <QElapsedTimer>
#include <QHash>
#include <QNetworkAccessManager>
#include <QPixmap>
#include <QSet>
#include <QTimer>
#include <QWidget>
#include <functional>

class QNetworkReply;

namespace fw {

class WeatherMapWidget : public QWidget {
    Q_OBJECT
public:
    explicit WeatherMapWidget(QWidget* parent = nullptr);

    void setCenter(double lat, double lon, int zoom = -1);
    void setLocationMarker(double lat, double lon, const QString& label, bool isUS);
    void setLocationMarker(double lat, double lon, const QString& label, const QString& countryCode);
    void zoomIn();
    void zoomOut();
    int zoomLevel() const { return m_zoom; }

    void setRadarVisible(bool visible);
    void setRadarSource(RadarSource source);
    RadarSource effectiveRadarSource() const;
    void setRadarLoopPlaying(bool playing);
    int frameCount() const;
    int frameIndex() const { return m_radarFrameIdx; }
    void seek(int index);
    void setSpeed(int ms) { m_loopTimer->setInterval(ms); }
    void setOpacityPercent(int percent) { m_opacity = percent / 100.; repaintMap(); }
    void setLocalOptions(int options);
    void setDarkMap(bool on) { m_darkMap = on; repaintMap(); }
    void setSatelliteVisible(bool visible);
    void setIrCloudsVisible(bool visible);
    void setIrCloudsConfig(const QString& layerName, const QString& satLabel, const QString& timeStr);
    void setMapOverlay(MapOverlayKind kind);
    void setGibsOverlayConfig(MapOverlayKind kind, const QString& layerName, const QString& timeStr);
    void setAuroraForecast(const AuroraForecast& forecast);
    void setTrackerVisible(TrackerLayer layer, bool visible);

    void setTrackerFeatures(TrackerLayer layer, const QVector<MapOverlayFeature>& features);
    void setRainViewerInfo(const RainViewerInfo& info);
    void clearOverlayTileCaches();

    QString currentRadarFrameLabel() const;

signals:
    void rainViewerRefreshNeeded();
    void playbackStopped();
    void featureClicked(const fw::MapOverlayFeature& feature);
    void zoomChanged(int zoom);
    void radarFrameChanged(const QString& label);

protected:
    void resizeEvent(QResizeEvent* event) override;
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
    void scheduleTileRetry(const QString& cacheKey, QNetworkReply* reply);
    void drawTileLayer(QPainter& p, const QString& layerId, int tileZoom, double opacity, bool diskCache,
                       const std::function<QUrl(int z, int x, int y)>& urlBuilder);
    void drawTrackerLayer(QPainter& p, TrackerLayer layer);
    void drawAuroraOverlay(QPainter& p);
    void drawLocationMarker(QPainter& p);
    void drawAttributionHud(QPainter& p);
    void advanceRadarFrame();
    void resetTimeline();
    void settleAuto(bool force=false);
    bool tryNextStation();
    void startFade();
    void paintMap(QPainter& p);
    void repaintMap();
    QWidget* m_surface = nullptr;
    QTimer m_settle, m_fade;
    QElapsedTimer m_fadeTime;
    const radar::Station *m_autoStation=nullptr, *m_previousSite=nullptr;
    QImage m_previous;
    QHash<QString,qint64> m_failedSites;
    bool m_closeZoom=false, m_handoff=false;
    double m_blend=1;

    void loadScan();
    void drawLocal(QPainter& p);
    void drawForecast(QPainter& p);
    void drawLegend(QPainter& p);
    QString forecastTime() const;

    bool m_darkMap = true;
    double m_opacity = 0.82;
    int m_options = 8;
    int m_generation = 0;
    const radar::Station* m_station = nullptr;
    QDateTime m_reference;
    struct Scan { QDateTime timestamp; QString key; };
    QVector<Scan> m_scans;
    QString m_scanStatus;
    bool m_busy = false;
    QPointer<QNetworkReply> m_volumeRequest;
    QCache<QString,QImage> m_rendered{24};
    QCache<QString,QByteArray> m_volumes{96 * 1024};
    QImage m_image;

    QNetworkAccessManager* m_nam = nullptr;
    // Memory-cached tile plus the time it was fetched, so live overlay tiles can expire.
    struct CachedTile {
        QPixmap pixmap;
        qint64 fetchedMs = 0;
        bool diskBacked = false;
    };
    QCache<QString, CachedTile> m_tileCache;
    QElapsedTimer m_tileClock;
    QSet<QString> m_inFlight;
    QHash<QString, int> m_tileRetries;   // transient failures per tile key
    QSet<QString> m_tileRetryPending;    // retry backoff scheduled, do not refetch yet
    QSet<QString> m_tilePermanentMiss;   // HTTP 4xx (e.g. 404); never retried until a refresh
    QString m_diskCacheDir;

    double m_centerLat = 39.5;
    double m_centerLon = -96.0;
    int m_zoom = 5;

    bool m_hasMarker = false;
    double m_markerLat = 41.85;
    double m_markerLon = -87.65;
    QString m_markerLabel;
    QString m_markerCountryCode = "US";
    bool m_markerIsUS = true;

    bool m_radarVisible = true;
    RadarSource m_radarSource = RadarSource::Auto;
    bool m_satelliteVisible = false;
    bool m_irCloudsVisible = false;
    QString m_irCloudsLayer;
    QString m_irCloudsSatLabel;
    QString m_irCloudsTime;

    MapOverlayKind m_mapOverlay = MapOverlayKind::None;
    QString m_gibsPrecipLayer = "IMERG_Precipitation_Rate_30min";
    QString m_gibsPrecipTime;
    QString m_gibsSnowLayer = "MODIS_Terra_NDSI_Snow_Cover";
    QString m_gibsSnowTime;
    AuroraForecast m_auroraForecast;

    bool m_hurricaneVisible = true;
    bool m_severeVisible = true;
    bool m_winterVisible = true;
    bool m_alertAreasVisible = true;
    bool m_hazardsVisible = false;

    RainViewerInfo m_rainViewer;
    QStringList m_iemFrames;
    int m_radarFrameIdx = 0; // last index = latest live frame
    QTimer* m_loopTimer = nullptr;
    QTimer* m_overlayExpiryTimer = nullptr;

    QVector<MapOverlayFeature> m_hurricaneFeatures;
    QVector<MapOverlayFeature> m_severeFeatures;
    QVector<MapOverlayFeature> m_winterFeatures;
    QVector<MapOverlayFeature> m_alertAreaFeatures;
    QVector<MapOverlayFeature> m_hazardFeatures;

    bool m_dragging = false;
    bool m_dragMoved = false;
    QPointF m_lastMousePos;
    QPointF m_pressPos;
};

} // namespace fw
