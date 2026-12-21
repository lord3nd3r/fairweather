#pragma once

#include "map_types.h"
#include <QNetworkAccessManager>
#include <QObject>
#include <QVector>

namespace fw {

struct RainViewerInfo {
    QString host;
    QString latestRadarPath;
    qint64 timestamp = 0;
    bool valid = false;
};

class TrackerClient : public QObject {
    Q_OBJECT
public:
    explicit TrackerClient(QObject* parent = nullptr);

    void fetchHurricaneTracker();
    void fetchSevereTornadoTracker();
    void fetchIceWinterTracker();
    void fetchRainViewerMetadata();
    void fetchAuroraForecast();
    void fetchHazards(double lat, double lon);
    void probeGibsLayerTime(const QString& layerId, const QString& layerName,
                            int slotMinutes, int maxSlotsBack, bool dateOnly);

    // Pure JSON parsers (unit-testable)
    static QVector<HurricaneStorm> parseNhcCurrentStorms(const QByteArray& jsonData);
    static QVector<MapOverlayFeature> parseSpcOutlookGeoJson(const QByteArray& jsonData, const QString& kindLabel);
    static QVector<MapOverlayFeature> parseWwaGeoJson(const QByteArray& jsonData, TrackerLayer layer);
    static QVector<MapOverlayFeature> parseWpcWinterGeoJson(const QByteArray& jsonData, const QString& hazardKind);
    static QVector<MapOverlayFeature> parseNhcOutlookGeoJson(const QByteArray& jsonData);
    static RainViewerInfo parseRainViewerJson(const QByteArray& jsonData);
    static AuroraForecast parseSwpcAuroraJson(const QByteArray& jsonData);
    static QVector<HazardEvent> parseEonetJson(const QByteArray& jsonData);
    static QVector<HazardEvent> parseUsgsQuakesJson(const QByteArray& jsonData);
    static QVector<MapOverlayFeature> hazardsToMapFeatures(const QVector<HazardEvent>& events);

signals:
    void hurricaneDataReady(const QVector<fw::HurricaneStorm>& storms,
                            const QVector<fw::MapOverlayFeature>& features,
                            const QString& statusText);
    void severeTornadoDataReady(const QVector<fw::MapOverlayFeature>& features,
                                const QString& statusText);
    void iceWinterDataReady(const QVector<fw::MapOverlayFeature>& features,
                            const QString& statusText);
    void rainViewerReady(const fw::RainViewerInfo& info);
    void auroraForecastReady(const fw::AuroraForecast& forecast, const QString& error);
    void hazardsReady(const QVector<fw::HazardEvent>& events,
                      const QVector<fw::MapOverlayFeature>& features,
                      const QString& statusText);
    void gibsLayerTimeReady(const QString& layerId, const QString& layerName,
                            const QString& timeStr, const QString& error);

private:
    QNetworkRequest makeRequest(const QUrl& url) const;
    void fetchNhcStormLayers(const QString& binNumber, const QString& stormName);

    QNetworkAccessManager* m_nam = nullptr;

    // Aggregated state per refresh cycle
    QVector<HurricaneStorm> m_storms;
    QVector<MapOverlayFeature> m_hurricaneFeatures;
    int m_hurricanePending = 0;

    QVector<MapOverlayFeature> m_severeFeatures;
    int m_severePending = 0;
    int m_spcCount = 0;
    int m_severeWarnCount = 0;

    QVector<MapOverlayFeature> m_winterFeatures;
    int m_winterPending = 0;
    int m_wpcCount = 0;
    int m_winterWarnCount = 0;
};

} // namespace fw
