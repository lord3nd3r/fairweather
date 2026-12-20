#pragma once

#include "weather_types.h"
#include <QIcon>
#include <QPixmap>

namespace fw {

// Procedural original artwork using QPainter
QPixmap renderWeatherPixmap(WeatherCategory category, bool isDay, int size = 96);
QPixmap renderMoonPixmap(double phaseFraction, int size = 64);
QIcon renderAppIcon(int size = 128);
QIcon renderTrayIcon(WeatherCategory category, bool isDay, double tempC, UnitSystem units, bool hasAlert);

} // namespace fw
