#pragma once

#include "weather_types.h"
#include <QDateTime>
#include <QByteArray>
#include <QString>
#include <QUrl>

class QNetworkReply;

namespace fw {

QString weatherCodeDescription(int wmoCode);
WeatherCategory weatherCodeCategory(int wmoCode);
QString compassDirection(int degrees);

// Conversions & formatting
double celsiusToFahrenheit(double c);
double kmhToMph(double kmh);
double hpaToInHg(double hpa);
double mmToInches(double mm);
double calculateDewPointC(double tempC, int humidityPercent);

QString formatTemp(double tempC, UnitSystem units, int decimals = 0);
QString formatTempShort(double tempC, UnitSystem units);
QString formatWind(double kmh, int directionDeg, UnitSystem units);
QString formatWindSpeed(double kmh, UnitSystem units);
QString formatPressure(double hpa, UnitSystem units);
QString formatPrecip(double mm, UnitSystem units);

// Astronomy
MoonInfo calculateMoonInfo(const QDateTime& utcTime);
QString formatIsoTimeLocal(const QString& isoString);
QString calculateDayLength(const QString& sunriseIso, const QString& sunsetIso);

// Plain-language narrative builders
QString buildDayPlainForecast(const DailyForecast& day, UnitSystem units, bool isToday = false);
QString buildMultiDayPlainSummary(const WeatherSnapshot& snap, UnitSystem units);

// Helper for location IDs
QString makeLocationId(const QString& name, double lat, double lon);

// Security & input validation helpers
bool isValidRadarStationCode(const QString& code);
QString sanitizeRadarStationCode(const QString& code);
bool isAllowedRainViewerHost(const QString& hostUrl);
bool isAllowedRainViewerPath(const QString& path);
bool isAllowedMediaUrl(const QUrl& url);
QString csvEscapeField(const QString& field);

// Network reply size guard
void attachResponseSizeGuard(QNetworkReply* reply, qint64 maxBytes);
bool readBoundedReply(QNetworkReply* reply, qint64 maxBytes, QByteArray& outData);

// Optional "Abuse Me" snarky forecast commentary (original sarcastic weather banter).
// variantIndex selects among several lines for the current conditions and wraps around,
// so negative values are fine. Returns plain text.
QString snarkyCommentary(const CurrentConditions& current, bool hasAlert, int variantIndex = 0);
int snarkyVariantCount(const CurrentConditions& current, bool hasAlert);

} // namespace fw
