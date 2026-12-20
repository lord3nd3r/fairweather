#pragma once

#include "weather_types.h"

#include <QDialog>
#include <QString>

class QLabel;
class QNetworkAccessManager;
class QPushButton;

namespace fw {

// Opens a project URL in the default browser. Only the hardcoded kProject*Url
// constants and validated https://github.com/lord3nd3r/fairweather/releases/... URLs
// are allowed; anything else is refused.
bool openProjectUrl(const QString& url);

// "About Fairweather" dialog: icon, name/version, credits, license, project links,
// and a release update check against the GitHub releases API.
class AboutDialog : public QDialog {
    Q_OBJECT
public:
    explicit AboutDialog(QWidget* parent = nullptr);

    void checkForUpdates();

private:
    void onUpdateReply();
    void setUpdateStatus(const QString& text);

    QLabel* m_updateStatusLabel = nullptr;
    QPushButton* m_checkUpdatesBtn = nullptr;
    QPushButton* m_viewReleaseBtn = nullptr;
    QNetworkAccessManager* m_nam = nullptr;
    QString m_releaseUrl;
    bool m_checking = false;
};

} // namespace fw
