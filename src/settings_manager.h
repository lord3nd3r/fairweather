#pragma once

#include "weather_types.h"
#include <QString>

namespace fw {

class SettingsManager {
public:
    explicit SettingsManager(const QString& configPath = QString());

    QString configFilePath() const { return m_configPath; }

    AppSettings load() const;
    bool save(const AppSettings& settings) const;

    static AppSettings defaultSettings();

private:
    QString m_configPath;
};

} // namespace fw
