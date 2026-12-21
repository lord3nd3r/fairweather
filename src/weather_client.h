#pragma once

#include "weather_types.h"
#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>

namespace fw {

class WeatherClient : public QObject {
    Q_OBJECT
public:
    explicit WeatherClient(QObject* parent = nullptr);

    void searchLocations(const QString& query);
    void fetchWeather(const Location& location);
    void fetchAlerts(const Location& location);
    void fetchNwsAlerts(const Location& location);
    void fetchEcccAlerts(const Location& location);
    void fetchDwdAlerts(const Location& location);
    void fetchNwsRadarStation(const Location& location);
    void fetchMediaImage(const QUrl& url, const QString& tag);
    void fetchAirQuality(const Location& location);
    void fetchMarine(const Location& location);
    void fetchMarsWeather(const QString& apiKey);
    void fetchSpaceWeather();

    // Pure parsing helpers (unit-testable)
    static QVector<Location> parseOpenMeteoGeocoding(const QByteArray& jsonData);
    static QVector<Location> parseZippopotam(const QByteArray& jsonData);
    static bool parseOpenMeteoForecast(const QByteArray& jsonData, WeatherSnapshot& outSnapshot);
    static QVector<WeatherAlert> parseNwsAlerts(const QByteArray& jsonData);
    static QVector<WeatherAlert> parseEcccAlerts(const QByteArray& jsonData, double lat, double lon,
                                                 const QDateTime& nowUtc = QDateTime::currentDateTimeUtc());
    static QVector<WeatherAlert> parseDwdAlerts(const QByteArray& jsonData, double lat, double lon,
                                                const QDateTime& nowUtc = QDateTime::currentDateTimeUtc());
    static QString parseNwsRadarStation(const QByteArray& jsonData);
    static bool parseOpenMeteoAirQuality(const QByteArray& jsonData, AirQualityData& outAq);
    static bool parseOpenMeteoMarine(const QByteArray& jsonData, MarineData& outMarine);
    static bool parseNasaInsightMars(const QByteArray& jsonData, MarsWeatherData& outMars);
    static bool parseSwpcKpIndex(const QByteArray& jsonData, SpaceWeatherSummary& outSpace);

signals:
    void locationSearchFinished(const QVector<fw::Location>& results, const QString& error);
    void weatherReady(const fw::WeatherSnapshot& snapshot);
    void alertsReady(const QString& locationId, const QVector<fw::WeatherAlert>& alerts, const QString& error);
    void radarStationDiscovered(const QString& locationId, const QString& radarStation);
    void mediaImageReady(const QString& tag, const QByteArray& data, const QString& contentType, const QString& error);
    void airQualityReady(const QString& locationId, const fw::AirQualityData& data, const QString& error);
    void marineReady(const QString& locationId, const fw::MarineData& data, const QString& error);
    void marsWeatherReady(const fw::MarsWeatherData& data, const QString& error);
    void spaceWeatherReady(const fw::SpaceWeatherSummary& data, const QString& error);

private:
    QNetworkRequest makeRequest(const QUrl& url, bool isNws = false) const;
    void fetchZippopotamFallback(const QString& zip);

    QNetworkAccessManager* m_nam = nullptr;
};

} // namespace fw
