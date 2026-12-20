#pragma once

#include "settings_manager.h"
#include "tracker_client.h"
#include "weather_client.h"
#include "weather_map_widget.h"
#include "weather_logger.h"
#include "weather_types.h"

#include <QBuffer>
#include <QHash>
#include <QMainWindow>
#include <QMovie>
#include <QSet>
#include <QSystemTrayIcon>

class QCheckBox;
class QCloseEvent;
class QComboBox;
class QFrame;
class QGridLayout;
class QHBoxLayout;
class QLabel;
class QMenu;
class QPlainTextEdit;
class QPushButton;
class QResizeEvent;
class QTableWidget;
class QTabWidget;
class QToolButton;
class QTextEdit;
class QTimer;

namespace fw {

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    bool shouldStartMinimized() const { return m_settings.startMinimized; }
    void selectTab(int index);
    void showUsMapOverview();

protected:
    void closeEvent(QCloseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private slots:
    void onLocationComboChanged(int index);
    void onAddLocationClicked();
    void onRemoveLocationClicked();
    void onRefreshActiveClicked();
    void onRefreshAllClicked();
    void onToggleUnitsClicked();
    void onPreferencesClicked();
    void showAboutDialog();
    void onTabChanged(int index);
    void onRadarSourceChanged(int index);
    void onRefreshRadarClicked();
    void onRefreshMapTrackersClicked();
    void onMapFeatureClicked(const fw::MapOverlayFeature& feature);
    void onLogNowClicked();
    void onReloadLogClicked();
    void onOpenLogsFolderClicked();
    void onAllLocationsDoubleClicked(int row, int col);

    void onWeatherReady(const fw::WeatherSnapshot& snapshot);
    void onAlertsReady(const QString& locationId, const QVector<fw::WeatherAlert>& alerts, const QString& error);
    void onRadarStationDiscovered(const QString& locationId, const QString& radarStation);
    void onMediaImageReady(const QString& tag, const QByteArray& data, const QString& contentType, const QString& error);
    void onTrayActivated(QSystemTrayIcon::ActivationReason reason);
    void onQuitTriggered();

private:
    void setupUi();
    void setupOverviewTab();
    void setupForecastTab();
    void setupAllLocationsTab();
    void setupRadarTab();
    void setupAlertsTab();
    void setupLogTab();
    void setupTray();

    void applyTheme();
    void updateSnarkyCommentary();
    void rebuildLocationSelectors();
    void rebuildRadarSources();
    void restartAutoRefreshTimer();
    void updateActiveViews();
    void updateOverviewView(const WeatherSnapshot& snap);
    void updateForecastView(const WeatherSnapshot& snap);
    void updateAllLocationsTable();
    void updateAlertsView(const WeatherSnapshot& snap);
    void updateTrayForActive();
    void updateRadarPixmapDisplay();
    void sendDesktopNotification(const QString& title, const QString& body);

    const Location* activeLocation() const;
    QString activeLocationId() const;

    SettingsManager m_settingsMgr;
    WeatherLogger m_logger;
    WeatherClient* m_client = nullptr;
    TrackerClient* m_trackerClient = nullptr;
    AppSettings m_settings;

    QHash<QString, WeatherSnapshot> m_snapshots;
    QSet<QString> m_notifiedAlertIds;

    QTimer* m_refreshTimer = nullptr;
    bool m_forceQuit = false;

    // Top bar
    QComboBox* m_locationCombo = nullptr;
    QPushButton* m_addLocBtn = nullptr;
    QPushButton* m_refreshBtn = nullptr;
    QPushButton* m_unitsBtn = nullptr;
    QPushButton* m_prefsBtn = nullptr;
    QToolButton* m_helpBtn = nullptr;

    // Alert banner
    QPushButton* m_alertBannerBtn = nullptr;

    // Tabs
    QTabWidget* m_tabs = nullptr;

    // Overview tab widgets
    QLabel* m_heroIconLabel = nullptr;
    QLabel* m_heroTempLabel = nullptr;
    QLabel* m_heroCondLabel = nullptr;
    QLabel* m_heroSubLabel = nullptr;
    QLabel* m_heroLocLabel = nullptr;

    QLabel* m_humidityVal = nullptr;
    QLabel* m_windVal = nullptr;
    QLabel* m_gustsVal = nullptr;
    QLabel* m_pressureVal = nullptr;
    QLabel* m_dewPointVal = nullptr;
    QLabel* m_cloudVal = nullptr;
    QLabel* m_precipVal = nullptr;
    QLabel* m_uvVal = nullptr;

    QLabel* m_sunriseVal = nullptr;
    QLabel* m_sunsetVal = nullptr;
    QLabel* m_dayLengthVal = nullptr;
    QLabel* m_moonIconLabel = nullptr;
    QLabel* m_moonInfoLabel = nullptr;

    QWidget* m_hourlyContainer = nullptr;
    QHBoxLayout* m_hourlyLayout = nullptr;
    QLabel* m_todayPlainLabel = nullptr;
    QFrame* m_snarkyCard = nullptr;
    QLabel* m_snarkyLabel = nullptr;
    QPushButton* m_snarkyBtn = nullptr;
    int m_snarkyVariant = 0;

    // Forecast tab widgets
    QTableWidget* m_forecastTable = nullptr;
    QTextEdit* m_plainForecastText = nullptr;

    // All locations tab widgets
    QLabel* m_locCountLabel = nullptr;
    QTableWidget* m_allLocTable = nullptr;

    // Interactive Map & Trackers widgets
    QTabWidget* m_radarSubTabs = nullptr;
    WeatherMapWidget* m_mapWidget = nullptr;
    QPushButton* m_radarLoopBtn = nullptr;
    QLabel* m_radarFrameLabel = nullptr;
    QCheckBox* m_chkRadar = nullptr;
    QCheckBox* m_chkSat = nullptr;
    QCheckBox* m_chkHurricane = nullptr;
    QCheckBox* m_chkSevere = nullptr;
    QCheckBox* m_chkWinter = nullptr;
    QLabel* m_trackerStatusLabel = nullptr;
    QLabel* m_mapInspectorLabel = nullptr;
    QString m_hurrStatus = "Hurricanes: loading...";
    QString m_sevStatus = "Severe: loading...";
    QString m_winStatus = "Winter: loading...";
    bool m_mapLoadedOnce = false;

    // Radar & Satellite tab widgets
    QComboBox* m_radarSourceCombo = nullptr;
    QPushButton* m_radarRefreshBtn = nullptr;
    QLabel* m_radarStatusLabel = nullptr;
    QLabel* m_radarImageLabel = nullptr;
    QByteArray m_radarRawBytes;
    QPixmap m_radarStaticPixmap;
    QBuffer* m_radarBuffer = nullptr;
    QMovie* m_radarMovie = nullptr;
    bool m_radarLoadedOnce = false;

    // Alerts tab widgets
    QLabel* m_alertsHeaderLabel = nullptr;
    QTextEdit* m_alertsText = nullptr;

    // Log tab widgets
    QLabel* m_logPathLabel = nullptr;
    QPlainTextEdit* m_logViewer = nullptr;

    // Status bar
    QLabel* m_statusUpdatedLabel = nullptr;
    QLabel* m_statusAttribLabel = nullptr;
    QLabel* m_statusVersionLabel = nullptr;

    // Tray
    QSystemTrayIcon* m_trayIcon = nullptr;
    QMenu* m_trayMenu = nullptr;
    QMenu* m_trayLocationsMenu = nullptr;
};

} // namespace fw
