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
    void fetchNwsAlerts(const Location& location);
    void fetchNwsRadarStation(const Location& location);
    void fetchMediaImage(const QUrl& url, const QString& tag);

    // Pure parsing helpers (unit-testable)
    static QVector<Location> parseOpenMeteoGeocoding(const QByteArray& jsonData);
    static QVector<Location> parseZippopotam(const QByteArray& jsonData);
    static bool parseOpenMeteoForecast(const QByteArray& jsonData, WeatherSnapshot& outSnapshot);
    static QVector<WeatherAlert> parseNwsAlerts(const QByteArray& jsonData);
    static QString parseNwsRadarStation(const QByteArray& jsonData);

signals:
    void locationSearchFinished(const QVector<fw::Location>& results, const QString& error);
    void weatherReady(const fw::WeatherSnapshot& snapshot);
    void alertsReady(const QString& locationId, const QVector<fw::WeatherAlert>& alerts, const QString& error);
    void radarStationDiscovered(const QString& locationId, const QString& radarStation);
    void mediaImageReady(const QString& tag, const QByteArray& data, const QString& contentType, const QString& error);

private:
    QNetworkRequest makeRequest(const QUrl& url, bool isNws = false) const;
    void fetchZippopotamFallback(const QString& zip);

    QNetworkAccessManager* m_nam = nullptr;
};

} // namespace fw
