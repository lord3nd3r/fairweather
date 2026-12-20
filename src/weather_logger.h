#pragma once

#include "weather_types.h"
#include <QDate>
#include <QString>

namespace fw {

class WeatherLogger {
public:
    explicit WeatherLogger(const QString& logDir = QString());

    QString logDirectory() const { return m_logDir; }
    QString logFilePathForDate(const QDate& date = QDate::currentDate()) const;

    bool appendObservation(const WeatherSnapshot& snapshot, UnitSystem units) const;
    QString readLogForDate(const QDate& date = QDate::currentDate()) const;

private:
    QString m_logDir;
};

} // namespace fw
