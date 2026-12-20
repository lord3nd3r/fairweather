#include "weather_logger.h"
#include "weather_utils.h"

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTextStream>

namespace fw {

namespace {

QString csvEscape(const QString& field) {
    QString escaped = field;
    escaped.replace('"', "\"\"");
    if (escaped.contains(',') || escaped.contains('"') || escaped.contains('\n')) {
        return '"' + escaped + '"';
    }
    return escaped;
}

} // namespace

WeatherLogger::WeatherLogger(const QString& logDir)
    : m_logDir(logDir) {
    if (m_logDir.isEmpty()) {
        m_logDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/fairweather/logs";
    }
}

QString WeatherLogger::logFilePathForDate(const QDate& date) const {
    return m_logDir + "/" + date.toString("yyyy-MM-dd") + ".csv";
}

bool WeatherLogger::appendObservation(const WeatherSnapshot& snapshot, UnitSystem units) const {
    if (!snapshot.hasData()) return false;

    QDir().mkpath(m_logDir);
    QString path = logFilePathForDate(QDate::currentDate());
    bool needsHeader = !QFile::exists(path) || QFile(path).size() == 0;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        return false;
    }

    QTextStream out(&file);
    if (needsHeader) {
        out << "timestamp,location,condition,temperature,feels_like,humidity_pct,wind,pressure,precip,active_alerts\n";
    }

    const auto& c = snapshot.current;
    QString ts = QDateTime::currentDateTime().toString(Qt::ISODate);
    out << csvEscape(ts) << ','
        << csvEscape(snapshot.location.displayName()) << ','
        << csvEscape(weatherCodeDescription(c.weatherCode)) << ','
        << csvEscape(formatTemp(c.temperatureC, units, 1)) << ','
        << csvEscape(formatTemp(c.apparentTempC, units, 1)) << ','
        << c.humidityPercent << ','
        << csvEscape(formatWind(c.windSpeedKmh, c.windDirectionDeg, units)) << ','
        << csvEscape(formatPressure(c.pressureHpa, units)) << ','
        << csvEscape(formatPrecip(c.precipitationMm, units)) << ','
        << snapshot.alerts.size() << '\n';

    return true;
}

QString WeatherLogger::readLogForDate(const QDate& date) const {
    QFile file(logFilePathForDate(date));
    if (!file.exists() || !file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }
    return QString::fromUtf8(file.readAll());
}

} // namespace fw
