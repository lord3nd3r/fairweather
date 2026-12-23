#include "main_window.h"
#include "about_dialog.h"
#include "location_dialog.h"
#include "settings_dialog.h"
#include "theme_manager.h"
#include "weather_icons.h"
#include "weather_utils.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFontDatabase>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QToolButton>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QSlider>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStatusBar>
#include <QTableWidget>
#include <QTabWidget>
#include <QTextEdit>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace fw {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
      m_client(new WeatherClient(this)),
      m_trackerClient(new TrackerClient(this)),
      m_refreshTimer(new QTimer(this)) {
    m_settings = m_settingsMgr.load();
    setWindowTitle("Fairweather");
    setWindowIcon(renderAppIcon(128));
    resize(1020, 720);
    setMinimumSize(780, 540);

    setupUi();
    setupTray();
    applyTheme();
    rebuildLocationSelectors();
    rebuildRadarSources();
    onReloadLogClicked();

    connect(m_client, &WeatherClient::weatherReady, this, &MainWindow::onWeatherReady);
    connect(m_client, &WeatherClient::alertsReady, this, &MainWindow::onAlertsReady);
    connect(m_client, &WeatherClient::radarStationDiscovered, this, &MainWindow::onRadarStationDiscovered);
    connect(m_client, &WeatherClient::mediaImageReady, this, &MainWindow::onMediaImageReady);
    connect(m_client, &WeatherClient::airQualityReady, this, &MainWindow::onAirQualityReady);
    connect(m_client, &WeatherClient::marineReady, this, &MainWindow::onMarineReady);
    connect(m_client, &WeatherClient::marsWeatherReady, this, &MainWindow::onMarsWeatherReady);
    connect(m_client, &WeatherClient::spaceWeatherReady, this, &MainWindow::onSpaceWeatherReady);
    connect(m_trackerClient, &TrackerClient::hurricaneDataReady, this,
            [this](const QVector<HurricaneStorm>&, const QVector<MapOverlayFeature>& feats, const QString& status) {
                m_hurrStatus = status;
                if (m_mapWidget) m_mapWidget->setTrackerFeatures(TrackerLayer::Hurricane, feats);
                if (m_trackerStatusLabel) m_trackerStatusLabel->setText(m_hurrStatus + "  |  " + m_sevStatus + "  |  " + m_winStatus);
            });
    connect(m_trackerClient, &TrackerClient::severeTornadoDataReady, this,
            [this](const QVector<MapOverlayFeature>& feats, const QString& status) {
                m_sevStatus = status;
                if (m_mapWidget) m_mapWidget->setTrackerFeatures(TrackerLayer::SevereTornado, feats);
                if (m_trackerStatusLabel) m_trackerStatusLabel->setText(m_hurrStatus + "  |  " + m_sevStatus + "  |  " + m_winStatus);
            });
    connect(m_trackerClient, &TrackerClient::iceWinterDataReady, this,
            [this](const QVector<MapOverlayFeature>& feats, const QString& status) {
                m_winStatus = status;
                if (m_mapWidget) m_mapWidget->setTrackerFeatures(TrackerLayer::IceWinter, feats);
                if (m_trackerStatusLabel) m_trackerStatusLabel->setText(m_hurrStatus + "  |  " + m_sevStatus + "  |  " + m_winStatus);
            });
    connect(m_trackerClient, &TrackerClient::rainViewerReady, this,
            [this](const RainViewerInfo& info) {
                if (m_mapWidget) m_mapWidget->setRainViewerInfo(info);
            });
    connect(m_trackerClient, &TrackerClient::auroraForecastReady, this,
            [this](const AuroraForecast& af, const QString& err) {
                if (err.isEmpty() && m_mapWidget) {
                    m_mapWidget->setAuroraForecast(af);
                } else if (!err.isEmpty() && m_trackerStatusLabel) {
                    m_trackerStatusLabel->setText(err);
                }
            });
    connect(m_trackerClient, &TrackerClient::hazardsReady, this,
            [this](const QVector<HazardEvent>&, const QVector<MapOverlayFeature>& feats, const QString& status) {
                m_hazardsStatus = status;
                if (m_mapWidget) m_mapWidget->setTrackerFeatures(TrackerLayer::Hazards, feats);
                if (m_trackerStatusLabel) {
                    m_trackerStatusLabel->setText(m_hurrStatus + "  |  " + m_sevStatus + "  |  " + m_winStatus +
                                                  (m_hazardsStatus.isEmpty() ? QString() : "  |  " + m_hazardsStatus));
                }
            });
    connect(m_trackerClient, &TrackerClient::gibsLayerTimeReady, this,
            [this](const QString& layerId, const QString& layerName, const QString& timeStr, const QString& err) {
                if (!err.isEmpty() || timeStr.isEmpty()) {
                    if (m_trackerStatusLabel && !err.isEmpty()) {
                        m_trackerStatusLabel->setText(QString("NASA GIBS (%1): %2").arg(layerId, err));
                    }
                    return;
                }
                if (!m_mapWidget) return;
                if (layerId == "ir_clouds") {
                    QString satName;
                    if (const Location* loc = activeLocation()) {
                        if (gibsSatelliteLayerForLongitude(loc->longitude, &satName) != layerName) return;
                    }
                    m_mapWidget->setIrCloudsConfig(layerName, satName, timeStr);
                } else if (layerId == "gibs_precip") {
                    m_mapWidget->setGibsOverlayConfig(MapOverlayKind::GibsPrecip, layerName, timeStr);
                } else if (layerId == "gibs_snow") {
                    m_mapWidget->setGibsOverlayConfig(MapOverlayKind::GibsSnow, layerName, timeStr);
                }
            });
    connect(m_refreshTimer, &QTimer::timeout, this, &MainWindow::onRefreshAllClicked);

    auto* refreshShortcut = new QShortcut(QKeySequence(Qt::Key_F5), this);
    connect(refreshShortcut, &QShortcut::activated, this, &MainWindow::onRefreshActiveClicked);

    restartAutoRefreshTimer();

    // Fetch live data for all saved locations on startup
    QTimer::singleShot(100, this, &MainWindow::onRefreshAllClicked);
}

MainWindow::~MainWindow() {
    if (m_radarMovie) {
        m_radarMovie->stop();
    }
}

void MainWindow::setupUi() {
    auto* central = new QWidget(this);
    auto* rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(10, 10, 10, 6);
    rootLayout->setSpacing(8);

    // Top control bar
    auto* topBar = new QHBoxLayout();
    auto* locLabel = new QLabel("Location:");
    locLabel->setStyleSheet("font-weight: bold;");
    m_locationCombo = new QComboBox();
    m_locationCombo->setMinimumWidth(240);
    connect(m_locationCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onLocationComboChanged);

    m_addLocBtn = new QPushButton("+ Add Location");
    connect(m_addLocBtn, &QPushButton::clicked, this, &MainWindow::onAddLocationClicked);

    m_refreshBtn = new QPushButton("Refresh");
    m_refreshBtn->setToolTip("Refresh current location (F5)");
    connect(m_refreshBtn, &QPushButton::clicked, this, &MainWindow::onRefreshActiveClicked);

    m_unitsBtn = new QPushButton(m_settings.units == UnitSystem::US ? "Units: °F (US)" : "Units: °C (Metric)");
    connect(m_unitsBtn, &QPushButton::clicked, this, &MainWindow::onToggleUnitsClicked);

    m_prefsBtn = new QPushButton("Preferences");
    connect(m_prefsBtn, &QPushButton::clicked, this, &MainWindow::onPreferencesClicked);

    // Compact Help menu next to Preferences.
    m_helpBtn = new QToolButton();
    m_helpBtn->setObjectName("helpButton");
    m_helpBtn->setText("Help");
    m_helpBtn->setToolTip("Help and about Fairweather");
    m_helpBtn->setPopupMode(QToolButton::InstantPopup);
    m_helpBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    auto* helpMenu = new QMenu(m_helpBtn);
    auto* aboutAct = helpMenu->addAction("About Fairweather");
    connect(aboutAct, &QAction::triggered, this, &MainWindow::showAboutDialog);
    helpMenu->addSeparator();
    const struct { const char* text; const char* url; } helpLinks[] = {
        {"GitHub Repository", kProjectUrl},
        {"Releases", kProjectReleasesUrl},
        {"Report an Issue", kProjectIssuesUrl},
        {"Security Policy", kProjectSecurityUrl},
    };
    for (const auto& link : helpLinks) {
        auto* act = helpMenu->addAction(QString::fromLatin1(link.text));
        const QString url = QLatin1String(link.url);
        act->setToolTip(url);
        connect(act, &QAction::triggered, this, [url]() { openProjectUrl(url); });
    }
    m_helpBtn->setMenu(helpMenu);

    topBar->addWidget(locLabel);
    topBar->addWidget(m_locationCombo, 1);
    topBar->addWidget(m_addLocBtn);
    topBar->addWidget(m_refreshBtn);
    topBar->addWidget(m_unitsBtn);
    topBar->addWidget(m_prefsBtn);
    topBar->addWidget(m_helpBtn);
    rootLayout->addLayout(topBar);

    // Alert banner (hidden unless alerts exist)
    m_alertBannerBtn = new QPushButton();
    m_alertBannerBtn->setVisible(false);
    m_alertBannerBtn->setCursor(Qt::PointingHandCursor);
    m_alertBannerBtn->setStyleSheet(
        "QPushButton { background-color: #b71c1c; color: #ffffff; font-weight: bold; "
        "border: 1px solid #ff8a80; border-radius: 6px; padding: 8px 12px; text-align: left; }"
        "QPushButton:hover { background-color: #c62828; }");
    connect(m_alertBannerBtn, &QPushButton::clicked, this, [this]() {
        m_tabs->setCurrentIndex(m_tabAlerts);
    });
    rootLayout->addWidget(m_alertBannerBtn);

    // Main tab widget
    m_tabs = new QTabWidget();
    setupOverviewTab();
    setupForecastTab();
    setupExtrasTab();
    setupRadarTab();
    setupAlertsTab();
    setupSpaceTab();
    setupAllLocationsTab();
    setupLogTab();
    connect(m_tabs, &QTabWidget::currentChanged, this, &MainWindow::onTabChanged);
    rootLayout->addWidget(m_tabs, 1);

    setCentralWidget(central);

    // Status bar
    m_statusUpdatedLabel = new QLabel("Ready");
    m_statusAttribLabel = new QLabel("Data: Open-Meteo • NOAA/NWS • Zippopotam.us");
    // Version label, always visible at the far right of the status bar.
    m_statusVersionLabel = new QLabel(appVersionLabel());
    m_statusVersionLabel->setObjectName("statusVersionLabel");
    m_statusVersionLabel->setTextFormat(Qt::PlainText);
    m_statusVersionLabel->setToolTip(appNameAndVersion());
    m_statusVersionLabel->setStyleSheet("padding-left: 14px;");
    statusBar()->addWidget(m_statusUpdatedLabel, 1);
    statusBar()->addPermanentWidget(m_statusAttribLabel);
    statusBar()->addPermanentWidget(m_statusVersionLabel);
}

void MainWindow::setupOverviewTab() {
    auto* scroll = new QScrollArea();
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto* page = new QWidget();
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(12);

    // Hero card
    auto* heroCard = new QFrame();
    heroCard->setObjectName("heroCard");
    auto* heroLayout = new QHBoxLayout(heroCard);
    heroLayout->setContentsMargins(18, 16, 18, 16);
    heroLayout->setSpacing(18);

    m_heroIconLabel = new QLabel();
    m_heroIconLabel->setFixedSize(96, 96);
    m_heroIconLabel->setAlignment(Qt::AlignCenter);
    m_heroIconLabel->setPixmap(renderWeatherPixmap(WeatherCategory::PartlyCloudy, true, 96));

    auto* heroTextCol = new QVBoxLayout();
    m_heroLocLabel = new QLabel("Loading location...");
    m_heroLocLabel->setTextFormat(Qt::PlainText);
    m_heroLocLabel->setStyleSheet("font-size: 16px; font-weight: bold;");
    m_heroTempLabel = new QLabel("--°");
    m_heroTempLabel->setStyleSheet("font-size: 42px; font-weight: bold;");
    m_heroCondLabel = new QLabel("Fetching current conditions...");
    m_heroCondLabel->setTextFormat(Qt::PlainText);
    m_heroCondLabel->setStyleSheet("font-size: 16px;");
    m_heroSubLabel = new QLabel("Feels like -- • High -- / Low --");
    m_heroSubLabel->setTextFormat(Qt::PlainText);
    m_heroSubLabel->setStyleSheet("font-size: 13px;");

    heroTextCol->addWidget(m_heroLocLabel);
    heroTextCol->addWidget(m_heroTempLabel);
    heroTextCol->addWidget(m_heroCondLabel);
    heroTextCol->addWidget(m_heroSubLabel);

    heroLayout->addWidget(m_heroIconLabel);
    heroLayout->addLayout(heroTextCol, 1);
    layout->addWidget(heroCard);

    // Middle row: Conditions details + Sun & Moon
    auto* midRow = new QHBoxLayout();
    midRow->setSpacing(12);

    auto* detailsCard = new QFrame();
    detailsCard->setObjectName("card");
    auto* detailsGrid = new QGridLayout(detailsCard);
    detailsGrid->setContentsMargins(14, 12, 14, 12);
    detailsGrid->setSpacing(8);

    auto* detailsTitle = new QLabel("Current Conditions");
    detailsTitle->setStyleSheet("font-size: 14px; font-weight: bold;");
    detailsGrid->addWidget(detailsTitle, 0, 0, 1, 4);

    auto addStat = [&](int row, int col, const QString& labelText, QLabel*& valLabel) {
        auto* k = new QLabel(labelText);
        k->setStyleSheet("font-weight: bold;");
        valLabel = new QLabel("--");
        detailsGrid->addWidget(k, row, col);
        detailsGrid->addWidget(valLabel, row, col + 1);
    };

    addStat(1, 0, "Humidity:", m_humidityVal);
    addStat(1, 2, "Dew Point:", m_dewPointVal);
    addStat(2, 0, "Wind:", m_windVal);
    addStat(2, 2, "Wind Gusts:", m_gustsVal);
    addStat(3, 0, "Pressure:", m_pressureVal);
    addStat(3, 2, "Cloud Cover:", m_cloudVal);
    addStat(4, 0, "Precipitation:", m_precipVal);
    addStat(4, 2, "Max UV Today:", m_uvVal);

    auto* astroCard = new QFrame();
    astroCard->setObjectName("card");
    auto* astroLayout = new QVBoxLayout(astroCard);
    astroLayout->setContentsMargins(14, 12, 14, 12);
    astroLayout->setSpacing(8);

    auto* astroTitle = new QLabel("Sun & Moon");
    astroTitle->setStyleSheet("font-size: 14px; font-weight: bold;");
    astroLayout->addWidget(astroTitle);

    auto* sunGrid = new QGridLayout();
    auto* srLbl = new QLabel("Sunrise:");
    srLbl->setStyleSheet("font-weight: bold;");
    m_sunriseVal = new QLabel("--");
    auto* ssLbl = new QLabel("Sunset:");
    ssLbl->setStyleSheet("font-weight: bold;");
    m_sunsetVal = new QLabel("--");
    auto* dlLbl = new QLabel("Daylight:");
    dlLbl->setStyleSheet("font-weight: bold;");
    m_dayLengthVal = new QLabel("--");
    sunGrid->addWidget(srLbl, 0, 0);
    sunGrid->addWidget(m_sunriseVal, 0, 1);
    sunGrid->addWidget(ssLbl, 1, 0);
    sunGrid->addWidget(m_sunsetVal, 1, 1);
    sunGrid->addWidget(dlLbl, 2, 0);
    sunGrid->addWidget(m_dayLengthVal, 2, 1);
    astroLayout->addLayout(sunGrid);

    auto* moonRow = new QHBoxLayout();
    m_moonIconLabel = new QLabel();
    m_moonIconLabel->setFixedSize(56, 56);
    m_moonInfoLabel = new QLabel("--");
    m_moonInfoLabel->setWordWrap(true);
    moonRow->addWidget(m_moonIconLabel);
    moonRow->addWidget(m_moonInfoLabel, 1);
    astroLayout->addLayout(moonRow);

    midRow->addWidget(detailsCard, 3);
    midRow->addWidget(astroCard, 2);
    layout->addLayout(midRow);

    // Hourly card
    auto* hourlyCard = new QFrame();
    hourlyCard->setObjectName("card");
    auto* hourlyCardLayout = new QVBoxLayout(hourlyCard);
    hourlyCardLayout->setContentsMargins(14, 10, 14, 10);
    auto* hourlyTitle = new QLabel("Next 12 Hours");
    hourlyTitle->setStyleSheet("font-size: 14px; font-weight: bold;");
    hourlyCardLayout->addWidget(hourlyTitle);

    m_hourlyContainer = new QWidget();
    m_hourlyLayout = new QHBoxLayout(m_hourlyContainer);
    m_hourlyLayout->setContentsMargins(0, 4, 0, 4);
    m_hourlyLayout->setSpacing(8);
    auto* hourlyScroll = new QScrollArea();
    hourlyScroll->setFrameShape(QFrame::NoFrame);
    hourlyScroll->setWidgetResizable(true);
    hourlyScroll->setWidget(m_hourlyContainer);
    hourlyScroll->setMinimumHeight(155);
    hourlyCardLayout->addWidget(hourlyScroll);
    layout->addWidget(hourlyCard);

    // Today's plain-language outlook
    auto* plainCard = new QFrame();
    plainCard->setObjectName("card");
    auto* plainLayout = new QVBoxLayout(plainCard);
    plainLayout->setContentsMargins(14, 10, 14, 10);
    auto* plainTitle = new QLabel("Today's Outlook");
    plainTitle->setStyleSheet("font-size: 14px; font-weight: bold;");
    m_todayPlainLabel = new QLabel("Waiting for forecast data...");
    m_todayPlainLabel->setTextFormat(Qt::PlainText);
    m_todayPlainLabel->setWordWrap(true);
    plainLayout->addWidget(plainTitle);
    plainLayout->addWidget(m_todayPlainLabel);
    layout->addWidget(plainCard);

    // Optional "Abuse Me" snarky commentary card (hidden unless enabled in Preferences).
    m_snarkyCard = new QFrame();
    m_snarkyCard->setObjectName("card");
    auto* snarkyLayout = new QHBoxLayout(m_snarkyCard);
    snarkyLayout->setContentsMargins(14, 10, 14, 10);
    snarkyLayout->setSpacing(12);
    auto* snarkyTextLayout = new QVBoxLayout();
    snarkyTextLayout->setSpacing(2);
    auto* snarkyTitle = new QLabel("Abuse Me");
    snarkyTitle->setStyleSheet("font-size: 14px; font-weight: bold;");
    m_snarkyLabel = new QLabel();
    m_snarkyLabel->setObjectName("snarkyCommentaryLabel");
    m_snarkyLabel->setTextFormat(Qt::PlainText);
    m_snarkyLabel->setWordWrap(true);
    m_snarkyLabel->setStyleSheet("font-style: italic;");
    snarkyTextLayout->addWidget(snarkyTitle);
    snarkyTextLayout->addWidget(m_snarkyLabel);
    snarkyLayout->addLayout(snarkyTextLayout, 1);
    m_snarkyBtn = new QPushButton("Abuse Me");
    m_snarkyBtn->setObjectName("snarkyAbuseButton");
    m_snarkyBtn->setToolTip("Serve up another roast for the current weather");
    connect(m_snarkyBtn, &QPushButton::clicked, this, [this]() {
        ++m_snarkyVariant;
        updateSnarkyCommentary();
    });
    snarkyLayout->addWidget(m_snarkyBtn, 0, Qt::AlignVCenter);
    m_snarkyCard->setVisible(m_settings.snarkyMode);
    layout->addWidget(m_snarkyCard);

    layout->addStretch();
    scroll->setWidget(page);
    m_tabs->addTab(scroll, "Overview");
}

void MainWindow::setupForecastTab() {
    auto* page = new QWidget();
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    auto* splitter = new QSplitter(Qt::Vertical);

    m_forecastTable = new QTableWidget(0, 7);
    m_forecastTable->setHorizontalHeaderLabels(
        {"Day", "Conditions", "High", "Low", "Precip %", "Precip", "Max Wind"});
    m_forecastTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_forecastTable->verticalHeader()->setVisible(false);
    m_forecastTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_forecastTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_forecastTable->setAlternatingRowColors(true);

    auto* plainBox = new QWidget();
    auto* plainLayout = new QVBoxLayout(plainBox);
    plainLayout->setContentsMargins(0, 6, 0, 0);
    auto* plainHeading = new QLabel("Plain-Language Multi-Day Forecast");
    plainHeading->setStyleSheet("font-size: 14px; font-weight: bold;");
    m_plainForecastText = new QTextEdit();
    m_plainForecastText->setReadOnly(true);
    plainLayout->addWidget(plainHeading);
    plainLayout->addWidget(m_plainForecastText, 1);

    splitter->addWidget(m_forecastTable);
    splitter->addWidget(plainBox);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 4);

    layout->addWidget(splitter, 1);
    m_tabs->addTab(page, "7-Day Forecast");
}

void MainWindow::setupExtrasTab() {
    auto* scroll = new QScrollArea();
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto* page = new QWidget();
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(12);

    auto makeStatRow = [](QGridLayout* grid, int row, int colBase, const QString& label) -> QLabel* {
        auto* k = new QLabel(label);
        k->setStyleSheet("font-weight: bold;");
        auto* v = new QLabel("--");
        v->setTextFormat(Qt::PlainText);
        grid->addWidget(k, row, colBase);
        grid->addWidget(v, row, colBase + 1);
        return v;
    };

    auto* aqCard = new QFrame();
    aqCard->setObjectName("card");
    auto* aqLayout = new QVBoxLayout(aqCard);
    aqLayout->setContentsMargins(16, 14, 16, 14);
    aqLayout->setSpacing(8);

    auto* aqHeaderRow = new QHBoxLayout();
    auto* aqTitle = new QLabel("Air Quality (Open-Meteo)");
    aqTitle->setStyleSheet("font-size: 15px; font-weight: bold;");
    auto* aqRefreshBtn = new QPushButton("Refresh Extras");
    connect(aqRefreshBtn, &QPushButton::clicked, this, &MainWindow::refreshActiveExtras);
    aqHeaderRow->addWidget(aqTitle);
    aqHeaderRow->addStretch();
    aqHeaderRow->addWidget(aqRefreshBtn);
    aqLayout->addLayout(aqHeaderRow);

    auto* aqGrid = new QGridLayout();
    aqGrid->setHorizontalSpacing(20);
    aqGrid->setVerticalSpacing(6);
    m_aqUsAqiLabel = makeStatRow(aqGrid, 0, 0, "US AQI:");
    m_aqEuAqiLabel = makeStatRow(aqGrid, 0, 2, "European AQI:");
    m_aqPm25Label = makeStatRow(aqGrid, 1, 0, "PM2.5:");
    m_aqPm10Label = makeStatRow(aqGrid, 1, 2, "PM10:");
    m_aqOzoneLabel = makeStatRow(aqGrid, 2, 0, "Ozone (O₃):");
    m_aqNo2Label = makeStatRow(aqGrid, 2, 2, "NO₂:");
    m_aqSo2Label = makeStatRow(aqGrid, 3, 0, "SO₂:");
    m_aqCoLabel = makeStatRow(aqGrid, 3, 2, "CO:");
    m_aqUvLabel = makeStatRow(aqGrid, 4, 0, "UV Index:");
    m_aqDustLabel = makeStatRow(aqGrid, 4, 2, "Dust:");
    aqGrid->setColumnStretch(1, 1);
    aqGrid->setColumnStretch(3, 1);
    aqLayout->addLayout(aqGrid);

    m_aqNoteLabel = new QLabel("Air quality data loads automatically for the active location.");
    m_aqNoteLabel->setTextFormat(Qt::PlainText);
    m_aqNoteLabel->setWordWrap(true);
    m_aqNoteLabel->setStyleSheet("font-size: 11px;");
    aqLayout->addWidget(m_aqNoteLabel);
    layout->addWidget(aqCard);

    auto* marineCard = new QFrame();
    marineCard->setObjectName("card");
    auto* marineLayout = new QVBoxLayout(marineCard);
    marineLayout->setContentsMargins(16, 14, 16, 14);
    marineLayout->setSpacing(8);

    auto* marineTitle = new QLabel("Marine Conditions (Open-Meteo)");
    marineTitle->setStyleSheet("font-size: 15px; font-weight: bold;");
    marineLayout->addWidget(marineTitle);

    auto* marineGrid = new QGridLayout();
    marineGrid->setHorizontalSpacing(20);
    marineGrid->setVerticalSpacing(6);
    m_marineWaveHeightLabel = makeStatRow(marineGrid, 0, 0, "Wave Height:");
    m_marineWavePeriodLabel = makeStatRow(marineGrid, 0, 2, "Wave Period:");
    m_marineWaveDirLabel = makeStatRow(marineGrid, 1, 0, "Wave Direction:");
    m_marineWindWaveLabel = makeStatRow(marineGrid, 1, 2, "Wind Wave Height:");
    m_marineSwellHeightLabel = makeStatRow(marineGrid, 2, 0, "Swell Height:");
    m_marineSwellPeriodLabel = makeStatRow(marineGrid, 2, 2, "Swell Period:");
    m_marineSwellDirLabel = makeStatRow(marineGrid, 3, 0, "Swell Direction:");
    m_marineSstLabel = makeStatRow(marineGrid, 3, 2, "Sea Surface Temp:");
    marineGrid->setColumnStretch(1, 1);
    marineGrid->setColumnStretch(3, 1);
    marineLayout->addLayout(marineGrid);

    m_marineNoteLabel = new QLabel("Marine data is available for coastal and offshore locations.");
    m_marineNoteLabel->setTextFormat(Qt::PlainText);
    m_marineNoteLabel->setWordWrap(true);
    m_marineNoteLabel->setStyleSheet("font-size: 11px;");
    marineLayout->addWidget(m_marineNoteLabel);
    layout->addWidget(marineCard);

    layout->addStretch();
    scroll->setWidget(page);
    m_tabExtras = m_tabs->addTab(scroll, "Extras");
}

void MainWindow::setupAllLocationsTab() {
    auto* page = new QWidget();
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);

    auto* bar = new QHBoxLayout();
    m_locCountLabel = new QLabel("0 / 20 saved locations");
    m_locCountLabel->setStyleSheet("font-weight: bold;");

    auto* refreshAllBtn = new QPushButton("Refresh All");
    connect(refreshAllBtn, &QPushButton::clicked, this, &MainWindow::onRefreshAllClicked);

    auto* addBtn = new QPushButton("+ Add Location");
    connect(addBtn, &QPushButton::clicked, this, &MainWindow::onAddLocationClicked);

    auto* removeBtn = new QPushButton("Remove Selected");
    connect(removeBtn, &QPushButton::clicked, this, &MainWindow::onRemoveLocationClicked);

    bar->addWidget(m_locCountLabel);
    bar->addStretch();
    bar->addWidget(refreshAllBtn);
    bar->addWidget(addBtn);
    bar->addWidget(removeBtn);
    layout->addLayout(bar);

    m_allLocTable = new QTableWidget(0, 8);
    m_allLocTable->setHorizontalHeaderLabels(
        {"Location", "Temp", "Feels Like", "Condition", "Humidity", "Wind", "Alerts", "Updated"});
    m_allLocTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_allLocTable->verticalHeader()->setVisible(false);
    m_allLocTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_allLocTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_allLocTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_allLocTable->setAlternatingRowColors(true);
    connect(m_allLocTable, &QTableWidget::cellDoubleClicked,
            this, &MainWindow::onAllLocationsDoubleClicked);

    layout->addWidget(m_allLocTable, 1);

    auto* hint = new QLabel("Tip: Double-click any location to make it active and view its full forecast.");
    hint->setStyleSheet("font-style: italic;");
    layout->addWidget(hint);

    m_tabs->addTab(page, "All Locations");
}

void MainWindow::setupRadarTab() {
    auto* page = new QWidget();
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(8, 8, 8, 8);
    root->setSpacing(6);

    m_radarSubTabs = new QTabWidget();

    // --- Sub-tab 1: Interactive Map & Storm Trackers ---
    auto* mapPage = new QWidget();
    auto* mapLayout = new QVBoxLayout(mapPage);
    mapLayout->setContentsMargins(8, 8, 8, 8);
    mapLayout->setSpacing(6);

    auto* navRow = new QHBoxLayout();
    auto* zoomInBtn = new QPushButton("+");
    zoomInBtn->setFixedWidth(34);
    zoomInBtn->setToolTip("Zoom in");
    auto* zoomOutBtn = new QPushButton("−");
    zoomOutBtn->setFixedWidth(34);
    zoomOutBtn->setToolTip("Zoom out");
    auto* centerBtn = new QPushButton("Center on Location");
    auto* usViewBtn = new QPushButton("US Overview");
    auto* refreshMapBtn = new QPushButton("Refresh Map && Trackers");

    m_radarLoopBtn = new QPushButton("▶ Play Radar Loop");
    m_radarLoopBtn->setCheckable(true);
    m_radarFrameLabel = new QLabel("IEM · latest");
    m_radarFrameLabel->setStyleSheet("font-weight: bold; padding: 0 6px;");

    navRow->addWidget(zoomInBtn);
    navRow->addWidget(zoomOutBtn);
    navRow->addWidget(centerBtn);
    navRow->addWidget(usViewBtn);
    navRow->addWidget(refreshMapBtn);
    auto* mapRadLbl = new QLabel("Radar:");
    mapRadLbl->setStyleSheet("font-weight: bold;");
    m_mapRadarSourceCombo = new QComboBox();
    m_mapRadarSourceCombo->addItem("Auto · HD at zoom 9", static_cast<int>(RadarSource::Auto));
    m_mapRadarSourceCombo->addItem("Local HD · Level II", static_cast<int>(RadarSource::Local));
    m_mapRadarSourceCombo->addItem("Futurecast · 6 hours", static_cast<int>(RadarSource::Future));
    m_mapRadarSourceCombo->addItem("US — IEM NEXRAD", static_cast<int>(RadarSource::IemNexrad));
    m_mapRadarSourceCombo->addItem("Canada — ECCC GeoMet", static_cast<int>(RadarSource::EcccWms));
    m_mapRadarSourceCombo->addItem("Germany — DWD Radar", static_cast<int>(RadarSource::DwdWms));
    m_mapRadarSourceCombo->addItem("Global — RainViewer", static_cast<int>(RadarSource::RainViewer));
    navRow->addWidget(mapRadLbl);
    navRow->addWidget(m_mapRadarSourceCombo);
    navRow->addStretch();
    auto* darkMap = new QCheckBox("Dark map");
    darkMap->setChecked(true);
    navRow->addWidget(darkMap);
    mapLayout->addLayout(navRow);

    auto* layerRow = new QHBoxLayout();
    auto* layersLbl = new QLabel("Layers:");
    layersLbl->setStyleSheet("font-weight: bold;");
    m_chkRadar = new QCheckBox("Radar / forecast");
    m_chkRadar->setChecked(true);
    m_chkSat = new QCheckBox("GOES Satellite");
    m_chkSat->setChecked(false);
    m_chkHurricane = new QCheckBox("Hurricanes (NHC)");
    m_chkHurricane->setChecked(true);
    m_chkSevere = new QCheckBox("Tornado && Severe (SPC/NWS)");
    m_chkSevere->setChecked(true);
    m_chkWinter = new QCheckBox("Ice && Winter (WPC/NWS)");
    m_chkWinter->setChecked(true);

    layerRow->addWidget(layersLbl);
    layerRow->addWidget(m_chkRadar);
    layerRow->addWidget(m_chkSat);
    layerRow->addWidget(m_chkHurricane);
    layerRow->addWidget(m_chkSevere);
    layerRow->addWidget(m_chkWinter);
    layerRow->addStretch();
    mapLayout->addLayout(layerRow);

    auto* layerRow2 = new QHBoxLayout();
    auto* extraLbl = new QLabel("Overlays:");
    extraLbl->setStyleSheet("font-weight: bold;");
    m_chkIrClouds = new QCheckBox("IR Clouds (NASA GIBS)");
    m_chkIrClouds->setChecked(false);
    auto* ovLbl = new QLabel("Overlay:");
    m_mapOverlayCombo = new QComboBox();
    m_mapOverlayCombo->addItem("Off", static_cast<int>(MapOverlayKind::None));
    m_mapOverlayCombo->addItem("Precipitation (NASA GIBS)", static_cast<int>(MapOverlayKind::GibsPrecip));
    m_mapOverlayCombo->addItem("Snow Cover (NASA GIBS)", static_cast<int>(MapOverlayKind::GibsSnow));
    m_mapOverlayCombo->addItem("Aurora Oval (NOAA SWPC)", static_cast<int>(MapOverlayKind::AuroraOval));
    m_chkHazards = new QCheckBox("Hazards (EONET / USGS)");
    m_chkHazards->setChecked(false);
    m_chkAlertAreas = new QCheckBox("Alert Areas");
    m_chkAlertAreas->setChecked(true);

    layerRow2->addWidget(extraLbl);
    layerRow2->addWidget(m_chkIrClouds);
    layerRow2->addWidget(ovLbl);
    layerRow2->addWidget(m_mapOverlayCombo);
    layerRow2->addWidget(m_chkHazards);
    layerRow2->addWidget(m_chkAlertAreas);
    layerRow2->addStretch();
    auto* combine = new QCheckBox("Stack precipitation");
    combine->setToolTip("Allow satellite precipitation and radar to overlap");
    layerRow2->addWidget(combine);
    mapLayout->addLayout(layerRow2);

    m_trackerStatusLabel = new QLabel("Tracker layers will load when viewed...");
    m_trackerStatusLabel->setTextFormat(Qt::PlainText);
    m_trackerStatusLabel->setStyleSheet("font-size: 11px;");
    m_trackerStatusLabel->setWordWrap(true);
    mapLayout->addWidget(m_trackerStatusLabel);

    m_mapWidget = new WeatherMapWidget();
    mapLayout->addWidget(m_mapWidget, 1);

    m_mapInspectorLabel = new QLabel("Click any warning polygon, SPC/WPC outlook, or storm marker on the map to inspect details. Drag to pan, scroll wheel to zoom.");
    m_mapInspectorLabel->setWordWrap(true);
    m_mapInspectorLabel->setStyleSheet("padding: 6px 8px; border: 1px solid #b9cde0; border-radius: 5px; font-size: 12px;");
    mapLayout->addWidget(m_mapInspectorLabel);

    connect(zoomInBtn, &QPushButton::clicked, m_mapWidget, &WeatherMapWidget::zoomIn);
    connect(zoomOutBtn, &QPushButton::clicked, m_mapWidget, &WeatherMapWidget::zoomOut);
    connect(centerBtn, &QPushButton::clicked, this, [this]() {
        if (const Location* loc = activeLocation()) {
            m_mapWidget->setLocationMarker(loc->latitude, loc->longitude, loc->displayName(), loc->countryCode);
            m_mapWidget->setCenter(loc->latitude, loc->longitude, 7);
        }
    });
    connect(usViewBtn, &QPushButton::clicked, this, &MainWindow::showUsMapOverview);
    connect(refreshMapBtn, &QPushButton::clicked, this, &MainWindow::onRefreshMapTrackersClicked);
    connect(m_radarLoopBtn, &QPushButton::toggled, this, [this](bool playing) {
        m_radarLoopBtn->setText(playing ? "⏸ Stop Loop" : "▶ Play Radar Loop");
        m_mapWidget->setRadarLoopPlaying(playing);
    });
    connect(m_mapWidget, &WeatherMapWidget::radarFrameChanged, m_radarFrameLabel, &QLabel::setText);
    connect(m_mapWidget, &WeatherMapWidget::featureClicked, this, &MainWindow::onMapFeatureClicked);

    connect(m_chkRadar, &QCheckBox::toggled, m_mapWidget, &WeatherMapWidget::setRadarVisible);
    auto* timeline = new QHBoxLayout();
    auto* back = new QPushButton("◀");
    auto* forward = new QPushButton("▶");
    auto* seek = new QSlider(Qt::Horizontal);
    seek->setAccessibleName("Radar frame");
    seek->setTracking(false);
    auto* speed = new QComboBox();
    speed->addItems({"0.5×","1×","2×"});
    speed->setCurrentIndex(1);
    auto* opacity = new QSlider(Qt::Horizontal);
    opacity->setAccessibleName("Radar opacity");
    opacity->setRange(10,100);
    opacity->setValue(82);
    opacity->setMaximumWidth(112);
    timeline->addWidget(m_radarLoopBtn);
    timeline->addWidget(back);
    timeline->addWidget(seek,1);
    timeline->addWidget(forward);
    timeline->addWidget(speed);
    timeline->addWidget(new QLabel("Opacity"));
    timeline->addWidget(opacity);
    timeline->addWidget(m_radarFrameLabel);
    mapLayout->addLayout(timeline);

    auto* hd = new QWidget();
    auto* hdRow = new QHBoxLayout(hd);
    hdRow->setContentsMargins(0,0,0,0);
    auto* product = new QComboBox();
    product->addItems({"Reflectivity (dBZ)","Radial velocity (m/s)","Correlation coefficient","Differential reflectivity"});
    auto* palette = new QComboBox();
    palette->addItems({"Classic","Vivid"});
    auto* smooth = new QCheckBox("Adaptive smoothing");
    smooth->setChecked(true);
    auto* filter = new QCheckBox("Hide below 10 dBZ");
    hdRow->addWidget(product);
    hdRow->addWidget(palette);
    hdRow->addWidget(smooth);
    hdRow->addWidget(filter);
    hdRow->addStretch();
    hd->hide();
    mapLayout->addWidget(hd);
    const auto configure = [this,product,palette,smooth,filter] {
        const int kind=product->currentIndex();
        palette->setEnabled(kind==0);
        filter->setEnabled(kind==0);
        m_mapWidget->setLocalOptions(kind + palette->currentIndex()*4 +
                                     smooth->isChecked()*8 + filter->isChecked()*16);
    };
    for (auto* menu:{product,palette}) connect(menu,&QComboBox::currentIndexChanged,this,configure);
    for (auto* option:{smooth,filter}) connect(option,&QCheckBox::toggled,this,configure);

    connect(m_mapWidget,&WeatherMapWidget::rainViewerRefreshNeeded,m_trackerClient,&TrackerClient::fetchRainViewerMetadata);
    connect(m_mapWidget,&WeatherMapWidget::playbackStopped,this,[this] {m_radarLoopBtn->setChecked(false);});
    connect(speed,&QComboBox::currentIndexChanged,this,[this](int i) {m_mapWidget->setSpeed(1800>>i);});
    connect(opacity,&QSlider::valueChanged,m_mapWidget,&WeatherMapWidget::setOpacityPercent);
    const auto selectFrame = [this](int i) {
        m_radarLoopBtn->setChecked(false);
        m_mapWidget->seek(i);
    };
    connect(seek,&QSlider::valueChanged,this,selectFrame);
    connect(back,&QPushButton::clicked,this,[seek,selectFrame] {
        selectFrame(seek->value()==0 ? seek->maximum() : seek->value()-1);
    });
    connect(forward,&QPushButton::clicked,this,[seek,selectFrame] {
        selectFrame(seek->value()==seek->maximum() ? 0 : seek->value()+1);
    });
    connect(seek,&QSlider::sliderPressed,this,[this] {m_radarLoopBtn->setChecked(false);});
    const auto syncLoopButton = [this,seek,back,forward,hd] {
        const bool available = m_chkRadar->isChecked() && m_mapWidget->frameCount()>1;
        if (!available) m_radarLoopBtn->setChecked(false);
        m_radarLoopBtn->setEnabled(available);
        hd->setVisible(m_mapWidget->effectiveRadarSource()==RadarSource::Local);
        back->setEnabled(available);
        forward->setEnabled(available);
        seek->setEnabled(available);
        if (!seek->isSliderDown()) {
            QSignalBlocker blocker(seek);
            seek->setRange(0,qMax(0,m_mapWidget->frameCount()-1));
            seek->setValue(m_mapWidget->frameIndex());
        }
    };
    connect(m_chkRadar, &QCheckBox::toggled, this, syncLoopButton);
    connect(m_mapWidget, &WeatherMapWidget::radarFrameChanged, this, syncLoopButton);
    syncLoopButton();
    connect(darkMap,&QCheckBox::toggled,m_mapWidget,&WeatherMapWidget::setDarkMap);
    const auto preventOverlap=[this,combine] {
        if (!combine->isChecked() && m_chkRadar->isChecked() &&
            m_mapOverlayCombo->currentData().toInt()==int(MapOverlayKind::GibsPrecip))
            m_mapOverlayCombo->setCurrentIndex(0);
    };
    connect(combine,&QCheckBox::toggled,this,preventOverlap);
    connect(m_chkRadar,&QCheckBox::toggled,this,preventOverlap);
    connect(m_mapOverlayCombo,&QComboBox::currentIndexChanged,this,[this,combine] {
        if (!combine->isChecked() && m_mapOverlayCombo->currentData().toInt()==int(MapOverlayKind::GibsPrecip))
            m_chkRadar->setChecked(false);
    });
    connect(m_mapRadarSourceCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        auto src = static_cast<RadarSource>(m_mapRadarSourceCombo->currentData().toInt());
        m_mapWidget->setRadarSource(src);
        m_chkRadar->setChecked(true);
        if (m_mapWidget->effectiveRadarSource() == RadarSource::RainViewer) {
            m_trackerClient->fetchRainViewerMetadata();
        }
    });
    connect(m_chkIrClouds, &QCheckBox::toggled, this, [this](bool on) {
        m_mapWidget->setIrCloudsVisible(on);
        if (on) requestMapLayerDataIfNeeded();
    });
    connect(m_mapOverlayCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        auto kind = static_cast<MapOverlayKind>(m_mapOverlayCombo->currentData().toInt());
        m_mapWidget->setMapOverlay(kind);
        if (kind != MapOverlayKind::None) requestMapLayerDataIfNeeded();
    });
    connect(m_chkHazards, &QCheckBox::toggled, this, [this](bool on) {
        m_mapWidget->setTrackerVisible(TrackerLayer::Hazards, on);
        if (on) requestMapLayerDataIfNeeded();
    });
    connect(m_chkAlertAreas, &QCheckBox::toggled, this, [this](bool on) {
        m_mapWidget->setTrackerVisible(TrackerLayer::AlertAreas, on);
    });
    connect(m_chkSat, &QCheckBox::toggled, m_mapWidget, &WeatherMapWidget::setSatelliteVisible);
    connect(m_chkHurricane, &QCheckBox::toggled, this, [this](bool on) {
        m_mapWidget->setTrackerVisible(TrackerLayer::Hurricane, on);
    });
    connect(m_chkSevere, &QCheckBox::toggled, this, [this](bool on) {
        m_mapWidget->setTrackerVisible(TrackerLayer::SevereTornado, on);
    });
    connect(m_chkWinter, &QCheckBox::toggled, this, [this](bool on) {
        m_mapWidget->setTrackerVisible(TrackerLayer::IceWinter, on);
    });

    m_radarSubTabs->addTab(mapPage, "Interactive Map && Trackers");

    // --- Sub-tab 2: Static & Loop Imagery ---
    auto* staticPage = new QWidget();
    auto* layout = new QVBoxLayout(staticPage);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(8);

    auto* bar = new QHBoxLayout();
    auto* srcLbl = new QLabel("Imagery Source:");
    srcLbl->setStyleSheet("font-weight: bold;");
    m_radarSourceCombo = new QComboBox();
    m_radarSourceCombo->setMinimumWidth(340);
    connect(m_radarSourceCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onRadarSourceChanged);

    m_radarRefreshBtn = new QPushButton("Refresh Image");
    connect(m_radarRefreshBtn, &QPushButton::clicked, this, &MainWindow::onRefreshRadarClicked);

    m_radarStatusLabel = new QLabel("Select a radar or satellite layer.");
    m_radarStatusLabel->setTextFormat(Qt::PlainText);

    bar->addWidget(srcLbl);
    bar->addWidget(m_radarSourceCombo);
    bar->addWidget(m_radarRefreshBtn);
    bar->addWidget(m_radarStatusLabel, 1);
    layout->addLayout(bar);

    m_radarImageLabel = new QLabel("Select a layer or click Refresh Image to load imagery.");
    m_radarImageLabel->setAlignment(Qt::AlignCenter);
    m_radarImageLabel->setMinimumHeight(360);
    m_radarImageLabel->setFrameShape(QFrame::StyledPanel);
    m_radarImageLabel->setStyleSheet("background-color: #101620; color: #c7d5e8;");
    layout->addWidget(m_radarImageLabel, 1);

    auto* attrib = new QLabel("Public imagery provided by NOAA National Weather Service (radar.weather.gov) and NOAA NESDIS GOES-19 / GOES-18.");
    attrib->setStyleSheet("font-size: 11px;");
    layout->addWidget(attrib);

    m_radarSubTabs->addTab(staticPage, "Static && Loop Imagery");
    connect(m_radarSubTabs, &QTabWidget::currentChanged, this, [this](int idx) {
        if (idx == 1 && !m_radarLoadedOnce) {
            m_radarLoadedOnce = true;
            onRefreshRadarClicked();
        }
    });

    root->addWidget(m_radarSubTabs, 1);
    m_tabRadar = m_tabs->addTab(page, "Radar && Satellite");
}

void MainWindow::setupAlertsTab() {
    auto* page = new QWidget();
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);

    m_alertsHeaderLabel = new QLabel("US Weather Warnings & Advisories (NOAA / National Weather Service)");
    m_alertsHeaderLabel->setTextFormat(Qt::PlainText);
    m_alertsHeaderLabel->setStyleSheet("font-size: 14px; font-weight: bold;");
    layout->addWidget(m_alertsHeaderLabel);

    m_alertsText = new QTextEdit();
    m_alertsText->setReadOnly(true);
    layout->addWidget(m_alertsText, 1);

    m_tabAlerts = m_tabs->addTab(page, "Alerts");
}

void MainWindow::setupSpaceTab() {
    auto* scroll = new QScrollArea();
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto* page = new QWidget();
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(12);

    auto* marsCard = new QFrame();
    marsCard->setObjectName("card");
    auto* marsLayout = new QVBoxLayout(marsCard);
    marsLayout->setContentsMargins(16, 14, 16, 14);
    marsLayout->setSpacing(8);

    auto* marsHeader = new QHBoxLayout();
    auto* marsTitle = new QLabel("Mars Weather — NASA InSight Lander (Elysium Planitia)");
    marsTitle->setStyleSheet("font-size: 15px; font-weight: bold;");
    auto* marsRefreshBtn = new QPushButton("Refresh Space Data");
    connect(marsRefreshBtn, &QPushButton::clicked, this, &MainWindow::refreshSpaceData);
    marsHeader->addWidget(marsTitle);
    marsHeader->addStretch();
    marsHeader->addWidget(marsRefreshBtn);
    marsLayout->addLayout(marsHeader);

    m_marsSummaryLabel = new QLabel("Select the Space tab or click Refresh Space Data to fetch NASA InSight measurements.");
    m_marsSummaryLabel->setTextFormat(Qt::PlainText);
    m_marsSummaryLabel->setWordWrap(true);
    marsLayout->addWidget(m_marsSummaryLabel);

    m_marsTable = new QTableWidget(0, 6);
    m_marsTable->setHorizontalHeaderLabels({"Sol", "Season", "Avg Temp", "Min / Max Temp", "Pressure", "Wind"});
    m_marsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_marsTable->verticalHeader()->setVisible(false);
    m_marsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_marsTable->setAlternatingRowColors(true);
    m_marsTable->setMaximumHeight(200);
    marsLayout->addWidget(m_marsTable);

    m_marsNoteLabel = new QLabel(
        "Historical measurements from NASA's InSight lander (mission ended December 2022). "
        "Source: NASA InSight Weather API (api.nasa.gov). Uses DEMO_KEY unless a personal key is set in Preferences.");
    m_marsNoteLabel->setTextFormat(Qt::PlainText);
    m_marsNoteLabel->setWordWrap(true);
    m_marsNoteLabel->setStyleSheet("font-size: 11px;");
    marsLayout->addWidget(m_marsNoteLabel);
    layout->addWidget(marsCard);

    auto* moonCard = new QFrame();
    moonCard->setObjectName("card");
    auto* moonLayout = new QVBoxLayout(moonCard);
    moonLayout->setContentsMargins(16, 14, 16, 14);
    moonLayout->setSpacing(8);

    auto* moonTitle = new QLabel("The Moon");
    moonTitle->setStyleSheet("font-size: 15px; font-weight: bold;");
    moonLayout->addWidget(moonTitle);

    auto* moonRow = new QHBoxLayout();
    moonRow->setSpacing(16);
    m_spaceMoonIconLabel = new QLabel();
    m_spaceMoonIconLabel->setFixedSize(96, 96);
    auto* moonTextCol = new QVBoxLayout();
    m_spaceMoonSummaryLabel = new QLabel("--");
    m_spaceMoonSummaryLabel->setTextFormat(Qt::PlainText);
    m_spaceMoonSummaryLabel->setStyleSheet("font-size: 14px; font-weight: bold;");
    m_spaceMoonDetailsLabel = new QLabel("--");
    m_spaceMoonDetailsLabel->setTextFormat(Qt::PlainText);
    m_spaceMoonDetailsLabel->setWordWrap(true);
    moonTextCol->addWidget(m_spaceMoonSummaryLabel);
    moonTextCol->addWidget(m_spaceMoonDetailsLabel);
    moonTextCol->addStretch();
    moonRow->addWidget(m_spaceMoonIconLabel);
    moonRow->addLayout(moonTextCol, 1);
    moonLayout->addLayout(moonRow);

    auto* moonNote = new QLabel("The Moon has no atmosphere and no weather. Phase, illumination, and upcoming lunations are computed locally.");
    moonNote->setTextFormat(Qt::PlainText);
    moonNote->setWordWrap(true);
    moonNote->setStyleSheet("font-size: 11px;");
    moonLayout->addWidget(moonNote);
    layout->addWidget(moonCard);

    auto* swpcCard = new QFrame();
    swpcCard->setObjectName("card");
    auto* swpcLayout = new QVBoxLayout(swpcCard);
    swpcLayout->setContentsMargins(16, 14, 16, 14);
    swpcLayout->setSpacing(6);

    auto* swpcTitle = new QLabel("Geomagnetic & Aurora Activity (NOAA SWPC)");
    swpcTitle->setStyleSheet("font-size: 15px; font-weight: bold;");
    swpcLayout->addWidget(swpcTitle);

    m_spaceSwpcLabel = new QLabel("Planetary K-index will load when Space data refreshes.");
    m_spaceSwpcLabel->setTextFormat(Qt::PlainText);
    m_spaceSwpcLabel->setWordWrap(true);
    swpcLayout->addWidget(m_spaceSwpcLabel);
    layout->addWidget(swpcCard);

    layout->addStretch();
    scroll->setWidget(page);
    m_tabSpace = m_tabs->addTab(scroll, "Space");
}

void MainWindow::setupLogTab() {
    auto* page = new QWidget();
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);

    auto* bar = new QHBoxLayout();
    m_logPathLabel = new QLabel(QString("Daily log: %1").arg(m_logger.logFilePathForDate()));
    m_logPathLabel->setTextFormat(Qt::PlainText);
    auto* logNowBtn = new QPushButton("Log Observation Now");
    connect(logNowBtn, &QPushButton::clicked, this, &MainWindow::onLogNowClicked);
    auto* reloadBtn = new QPushButton("Reload");
    connect(reloadBtn, &QPushButton::clicked, this, &MainWindow::onReloadLogClicked);
    auto* openDirBtn = new QPushButton("Open Logs Folder");
    connect(openDirBtn, &QPushButton::clicked, this, &MainWindow::onOpenLogsFolderClicked);

    bar->addWidget(m_logPathLabel, 1);
    bar->addWidget(logNowBtn);
    bar->addWidget(reloadBtn);
    bar->addWidget(openDirBtn);
    layout->addLayout(bar);

    m_logViewer = new QPlainTextEdit();
    m_logViewer->setReadOnly(true);
    m_logViewer->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    layout->addWidget(m_logViewer, 1);

    m_tabLog = m_tabs->addTab(page, "Daily Log");
}

void MainWindow::setupTray() {
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        return;
    }

    m_trayIcon = new QSystemTrayIcon(renderAppIcon(64), this);
    m_trayIcon->setToolTip(appNameAndVersion() + " — Loading...");

    m_trayMenu = new QMenu(this);
    auto* toggleAct = m_trayMenu->addAction("Show / Hide Fairweather");
    connect(toggleAct, &QAction::triggered, this, [this]() {
        if (isVisible()) {
            hide();
        } else {
            showNormal();
            raise();
            activateWindow();
        }
    });

    auto* refreshAct = m_trayMenu->addAction("Refresh All Locations");
    connect(refreshAct, &QAction::triggered, this, &MainWindow::onRefreshAllClicked);

    m_trayLocationsMenu = m_trayMenu->addMenu("Locations");
    m_trayMenu->addSeparator();

    auto* aboutTrayAct = m_trayMenu->addAction("About Fairweather");
    connect(aboutTrayAct, &QAction::triggered, this, &MainWindow::showAboutDialog);
    m_trayMenu->addSeparator();

    auto* quitAct = m_trayMenu->addAction("Quit Fairweather");
    connect(quitAct, &QAction::triggered, this, &MainWindow::onQuitTriggered);

    m_trayIcon->setContextMenu(m_trayMenu);
    connect(m_trayIcon, &QSystemTrayIcon::activated, this, &MainWindow::onTrayActivated);
    m_trayIcon->show();
}

void MainWindow::applyTheme() {
    qApp->setStyleSheet(themeStylesheet(m_settings.theme));
}

void MainWindow::rebuildLocationSelectors() {
    m_locationCombo->blockSignals(true);
    m_locationCombo->clear();
    for (const auto& loc : m_settings.locations) {
        m_locationCombo->addItem(loc.displayName(), loc.id);
    }
    if (m_settings.activeLocationIndex >= 0 && m_settings.activeLocationIndex < m_settings.locations.size()) {
        m_locationCombo->setCurrentIndex(m_settings.activeLocationIndex);
    }
    m_locationCombo->blockSignals(false);

    if (m_trayLocationsMenu) {
        m_trayLocationsMenu->clear();
        for (int i = 0; i < m_settings.locations.size(); ++i) {
            auto* act = m_trayLocationsMenu->addAction(m_settings.locations[i].displayName());
            act->setCheckable(true);
            act->setChecked(i == m_settings.activeLocationIndex);
            connect(act, &QAction::triggered, this, [this, i]() {
                m_locationCombo->setCurrentIndex(i);
            });
        }
    }

    m_locCountLabel->setText(QString("%1 / %2 saved locations")
                                 .arg(m_settings.locations.size())
                                 .arg(kMaxFavoriteLocations));
    updateAllLocationsTable();
}

void MainWindow::rebuildRadarSources() {
    QString prevKey = m_radarSourceCombo->currentData().toString();
    m_radarSourceCombo->blockSignals(true);
    m_radarSourceCombo->clear();

    const Location* loc = activeLocation();
    QString st = loc ? sanitizeRadarStationCode(loc->radarStation) : QString();
    if (!st.isEmpty()) {
        m_radarSourceCombo->addItem(
            QString("Local Doppler Radar — %1 (Static)").arg(st),
            QString("https://radar.weather.gov/ridge/standard/%1_0.gif").arg(st));
        m_radarSourceCombo->addItem(
            QString("Local Doppler Radar — %1 (Animated Loop)").arg(st),
            QString("https://radar.weather.gov/ridge/standard/%1_loop.gif").arg(st));
    }

    m_radarSourceCombo->addItem("US National Radar — CONUS (Static)",
                                "https://radar.weather.gov/ridge/standard/CONUS_0.gif");
    m_radarSourceCombo->addItem("US National Radar — CONUS (Animated Loop)",
                                "https://radar.weather.gov/ridge/standard/CONUS_loop.gif");
    m_radarSourceCombo->addItem("GOES-19 East Satellite — CONUS GeoColor (1250×750)",
                                "https://cdn.star.nesdis.noaa.gov/GOES19/ABI/CONUS/GEOCOLOR/1250x750.jpg");
    m_radarSourceCombo->addItem("GOES-19 East Satellite — CONUS GeoColor High-Res (5000×3000)",
                                "https://cdn.star.nesdis.noaa.gov/GOES19/ABI/CONUS/GEOCOLOR/5000x3000.jpg");
    m_radarSourceCombo->addItem("GOES-19 East Satellite — CONUS Infrared",
                                "https://cdn.star.nesdis.noaa.gov/GOES19/ABI/CONUS/13/1250x750.jpg");
    m_radarSourceCombo->addItem("GOES-18 West Satellite — CONUS GeoColor",
                                "https://cdn.star.nesdis.noaa.gov/GOES18/ABI/CONUS/GEOCOLOR/1250x750.jpg");

    int idx = m_radarSourceCombo->findData(prevKey);
    m_radarSourceCombo->setCurrentIndex(idx >= 0 ? idx : 0);
    m_radarSourceCombo->blockSignals(false);
    if (prevKey != m_radarSourceCombo->currentData().toString()) {
        if (m_radarMovie) m_radarMovie->stop();
        m_radarImageLabel->clear();
        m_radarStaticPixmap = QPixmap();
        m_radarRefreshBtn->setEnabled(true);
        m_radarLoadedOnce = false;
        m_radarStatusLabel->setText("Select Refresh to load imagery.");
    }
}

void MainWindow::restartAutoRefreshTimer() {
    m_refreshTimer->stop();
    m_refreshTimer->start(m_settings.refreshIntervalMinutes * 60 * 1000);
}

const Location* MainWindow::activeLocation() const {
    if (m_settings.activeLocationIndex >= 0 && m_settings.activeLocationIndex < m_settings.locations.size()) {
        return &m_settings.locations[m_settings.activeLocationIndex];
    }
    return nullptr;
}

QString MainWindow::activeLocationId() const {
    const Location* loc = activeLocation();
    return loc ? loc->id : QString();
}

void MainWindow::onLocationComboChanged(int index) {
    if (index < 0 || index >= m_settings.locations.size()) return;
    m_settings.activeLocationIndex = index;
    m_settingsMgr.save(m_settings);
    rebuildLocationSelectors();
    m_gibsIrProbed = false;
    if (m_mapWidget) m_mapWidget->setIrCloudsConfig({}, {}, {});
    m_hazardsFetched = false;
    rebuildRadarSources();
    updateActiveViews();
    if (m_tabs->currentIndex() == m_tabRadar) requestMapLayerDataIfNeeded();
    refreshActiveExtras();
    if (const Location* loc = activeLocation()) {
        if (m_mapWidget) {
            m_mapWidget->setLocationMarker(loc->latitude, loc->longitude, loc->displayName(), loc->countryCode);
            m_mapWidget->setCenter(loc->latitude, loc->longitude, 6);
        }
    }
    if (m_tabs->currentIndex() == m_tabRadar && m_radarSubTabs && m_radarSubTabs->currentIndex() == 1) {
        onRefreshRadarClicked();
    }
}

void MainWindow::onAddLocationClicked() {
    if (m_settings.locations.size() >= kMaxFavoriteLocations) {
        QMessageBox::information(
            this, "Location Limit Reached",
            QString("Fairweather supports up to %1 saved favorite locations. Remove one first to add another.")
                .arg(kMaxFavoriteLocations));
        return;
    }

    LocationDialog dlg(m_client, this);
    if (dlg.exec() == QDialog::Accepted) {
        Location loc = dlg.selectedLocation();
        if (!loc.isValid()) return;

        for (int i = 0; i < m_settings.locations.size(); ++i) {
            if (m_settings.locations[i].id == loc.id) {
                onLocationComboChanged(i);
                return;
            }
        }

        m_settings.locations.append(loc);
        onLocationComboChanged(m_settings.locations.size() - 1);
        m_client->fetchWeather(loc);
    }
}

void MainWindow::onRemoveLocationClicked() {
    int row = m_allLocTable->currentRow();
    if (row < 0 || row >= m_settings.locations.size()) return;
    if (m_settings.locations.size() <= 1) {
        QMessageBox::information(this, "Cannot Remove", "At least one favorite location must remain.");
        return;
    }

    QString removedId = m_settings.locations[row].id;
    m_settings.locations.removeAt(row);
    m_snapshots.remove(removedId);
    m_airQuality.remove(removedId);
    m_marine.remove(removedId);
    m_marineError.remove(removedId);
    m_airQualityError.remove(removedId);
    if (row == m_settings.activeLocationIndex) {
        onLocationComboChanged(qMin(row, int(m_settings.locations.size()) - 1));
    } else {
        if (row < m_settings.activeLocationIndex) --m_settings.activeLocationIndex;
        m_settingsMgr.save(m_settings);
        rebuildLocationSelectors();
    }
}

void MainWindow::onRefreshActiveClicked() {
    const Location* loc = activeLocation();
    if (!loc) return;
    m_statusUpdatedLabel->setText(QString("Refreshing %1...").arg(loc->displayName()));
    m_client->fetchWeather(*loc);
    refreshActiveExtras();
    if (const Location* loc = activeLocation()) {
        if (m_mapWidget) {
            m_mapWidget->setLocationMarker(loc->latitude, loc->longitude, loc->displayName(), loc->countryCode);
            m_mapWidget->setCenter(loc->latitude, loc->longitude, 6);
        }
    }
    if (m_tabs->currentIndex() == m_tabRadar && m_radarSubTabs && m_radarSubTabs->currentIndex() == 1) {
        onRefreshRadarClicked();
    }
    if (m_mapWidget) {
        m_mapWidget->clearOverlayTileCaches();
    }
    if (m_trackerClient) {
        m_trackerClient->fetchRainViewerMetadata();
    }
}

void MainWindow::onRefreshAllClicked() {
    if (m_settings.locations.isEmpty()) return;
    m_statusUpdatedLabel->setText(
        QString("Refreshing %1 location(s)...").arg(m_settings.locations.size()));
    for (const auto& loc : m_settings.locations) {
        m_client->fetchWeather(loc);
    }
    // Also refresh live map radar/overlay tiles so auto-refresh and Refresh All never leave stale radar.
    if (m_mapWidget) {
        m_mapWidget->clearOverlayTileCaches();
    }
    if (m_trackerClient) {
        m_trackerClient->fetchRainViewerMetadata();
    }
}

void MainWindow::onToggleUnitsClicked() {
    m_settings.units = (m_settings.units == UnitSystem::US) ? UnitSystem::Metric : UnitSystem::US;
    m_unitsBtn->setText(m_settings.units == UnitSystem::US ? "Units: °F (US)" : "Units: °C (Metric)");
    m_settingsMgr.save(m_settings);
    updateActiveViews();
    updateAllLocationsTable();
}

void MainWindow::showAboutDialog() {
    AboutDialog dlg(this);
    dlg.exec();
}

void MainWindow::onPreferencesClicked() {
    SettingsDialog dlg(m_settings, this);
    if (dlg.exec() == QDialog::Accepted) {
        m_settings = dlg.updatedSettings();
        m_settingsMgr.save(m_settings);
        m_unitsBtn->setText(m_settings.units == UnitSystem::US ? "Units: °F (US)" : "Units: °C (Metric)");
        applyTheme();
        restartAutoRefreshTimer();
        updateActiveViews();
        updateSnarkyCommentary();
        updateAllLocationsTable();
    }
}

void MainWindow::selectTab(int index) {
    if (index >= 0 && index < m_tabs->count()) {
        m_tabs->setCurrentIndex(index);
    }
}

void MainWindow::showUsMapOverview() {
    if (m_mapWidget) {
        m_mapWidget->setCenter(39.5, -96.5, 4);
    }
}

void MainWindow::onRefreshMapTrackersClicked() {
    if (m_mapWidget) {
        m_mapWidget->clearOverlayTileCaches();
    }
    m_hurrStatus = "Hurricanes: refreshing...";
    m_sevStatus = "Severe: refreshing...";
    m_winStatus = "Winter: refreshing...";
    if (m_trackerStatusLabel) {
        m_trackerStatusLabel->setText("Refreshing NHC, SPC, WPC, and NWS tracker layers...");
    }
    m_trackerClient->fetchHurricaneTracker();
    m_trackerClient->fetchSevereTornadoTracker();
    m_trackerClient->fetchIceWinterTracker();
    m_trackerClient->fetchRainViewerMetadata();
    m_gibsIrProbed = false;
    m_gibsPrecipProbed = false;
    m_gibsSnowProbed = false;
    m_auroraFetched = false;
    m_hazardsFetched = false;
    requestMapLayerDataIfNeeded();
}

void MainWindow::onMapFeatureClicked(const MapOverlayFeature& feature) {
    if (!m_mapInspectorLabel) return;
    QString detailLine = feature.details;
    detailLine.replace("\n", " • ");
    m_mapInspectorLabel->setText(
        QString("<b>%1</b> (%2) — %3 <i>[Source: %4]</i>")
            .arg(feature.title.toHtmlEscaped(),
                 feature.category.toHtmlEscaped(),
                 detailLine.toHtmlEscaped(),
                 feature.source.toHtmlEscaped()));
}

void MainWindow::onTabChanged(int index) {
    if (index == m_tabExtras) {
        const QString id = activeLocationId();
        if (!id.isEmpty() && !m_airQuality.contains(id) && !m_marine.contains(id)) {
            refreshActiveExtras();
        }
        updateExtrasView();
    } else if (index == m_tabRadar) {
        if (!m_mapLoadedOnce) {
            m_mapLoadedOnce = true;
            if (const Location* loc = activeLocation()) {
                m_mapWidget->setLocationMarker(loc->latitude, loc->longitude, loc->displayName(), loc->countryCode);
                m_mapWidget->setCenter(loc->latitude, loc->longitude, 5);
            }
            onRefreshMapTrackersClicked();
        } else {
            requestMapLayerDataIfNeeded();
        }
        if (m_radarSubTabs->currentIndex() == 1 && !m_radarLoadedOnce) onRefreshRadarClicked();
    } else if (index == m_tabSpace) {
        if (!m_spaceLoadedOnce) {
            m_spaceLoadedOnce = true;
            refreshSpaceData();
        }
        updateSpaceView();
    } else if (index == m_tabLog) {
        onReloadLogClicked();
    }
}

void MainWindow::onRadarSourceChanged(int) {
    if (m_tabs->currentIndex() == m_tabRadar || m_radarLoadedOnce) {
        onRefreshRadarClicked();
    }
}

void MainWindow::onRefreshRadarClicked() {
    QString urlStr = m_radarSourceCombo->currentData().toString();
    if (urlStr.isEmpty()) return;
    m_radarLoadedOnce = true;
    if (m_radarMovie) m_radarMovie->stop();
    m_radarImageLabel->clear();
    m_radarStaticPixmap = QPixmap();
    m_radarStatusLabel->setText("Downloading imagery...");
    m_radarRefreshBtn->setEnabled(false);
    m_client->fetchMediaImage(QUrl(urlStr), urlStr);
}

void MainWindow::onLogNowClicked() {
    QString id = activeLocationId();
    if (!m_snapshots.contains(id) || !m_snapshots[id].hasData()) {
        QMessageBox::information(this, "No Data", "No weather observation loaded yet to log.");
        return;
    }
    if (m_logger.appendObservation(m_snapshots[id], m_settings.units)) {
        onReloadLogClicked();
        m_statusUpdatedLabel->setText("Observation logged to daily CSV.");
    }
}

void MainWindow::onReloadLogClicked() {
    m_logPathLabel->setText(QString("Daily log: %1").arg(m_logger.logFilePathForDate()));
    QString content = m_logger.readLogForDate();
    if (content.isEmpty()) {
        m_logViewer->setPlainText("(No observations logged yet today.)");
    } else {
        m_logViewer->setPlainText(content);
    }
}

void MainWindow::onOpenLogsFolderClicked() {
    QDir().mkpath(m_logger.logDirectory());
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_logger.logDirectory()));
}

void MainWindow::onAllLocationsDoubleClicked(int row, int) {
    if (row >= 0 && row < m_settings.locations.size()) {
        m_locationCombo->setCurrentIndex(row);
        m_tabs->setCurrentIndex(0);
    }
}

void MainWindow::onWeatherReady(const WeatherSnapshot& incoming) {
    if (m_locationCombo->findData(incoming.location.id) < 0) return;
    WeatherSnapshot merged = incoming;
    // Preserve previously fetched alerts while fresh alerts arrive asynchronously
    if (m_snapshots.contains(incoming.location.id)) {
        const auto& previous = m_snapshots[incoming.location.id];
        merged.alerts = previous.alerts;
        merged.alertsChecked = previous.alertsChecked;
        merged.alertsError = previous.alertsError;
    }
    m_snapshots.insert(merged.location.id, merged);

    if (merged.hasData() && m_settings.dailyLoggingEnabled && merged.location.id == activeLocationId()) {
        m_logger.appendObservation(merged, m_settings.units);
        if (m_tabs->currentIndex() == m_tabLog) {
            onReloadLogClicked();
        }
    }

    updateAllLocationsTable();
    if (merged.location.id == activeLocationId()) {
        updateActiveViews();
        if (!merged.errorMessage.isEmpty()) {
            m_statusUpdatedLabel->setText(merged.errorMessage);
        } else {
            m_statusUpdatedLabel->setText(
                QString("Updated %1 • Auto-refresh every %2 min")
                    .arg(merged.fetchedAt.toString("h:mm:ss AP"))
                    .arg(m_settings.refreshIntervalMinutes));
        }
    }
}

void MainWindow::onAlertsReady(const QString& locationId, const QVector<WeatherAlert>& alerts, const QString& error) {
    if (m_locationCombo->findData(locationId) < 0) return;
    if (!m_snapshots.contains(locationId)) {
        WeatherSnapshot placeholder;
        placeholder.location.id = locationId;
        m_snapshots.insert(locationId, placeholder);
    }
    m_snapshots[locationId].alerts = alerts;
    m_snapshots[locationId].alertsChecked = true;
    m_snapshots[locationId].alertsError = error;

    // Notify for newly discovered alerts
    if (m_settings.notificationsEnabled) {
        for (const auto& a : alerts) {
            QString key = a.id.isEmpty() ? (locationId + ":" + a.event + ":" + a.headline) : a.id;
            if (!m_notifiedAlertIds.contains(key)) {
                m_notifiedAlertIds.insert(key);
                sendDesktopNotification(
                    QString("Fairweather Alert: %1").arg(a.event),
                    a.headline.isEmpty() ? a.description.left(200) : a.headline);
            }
        }
    }

    updateAllLocationsTable();
    if (locationId == activeLocationId()) {
        updateActiveViews();
    }
}

void MainWindow::onRadarStationDiscovered(const QString& locationId, const QString& radarStation) {
    QString sanitized = sanitizeRadarStationCode(radarStation);
    if (sanitized.isEmpty()) return;
    bool changed = false;
    for (auto& loc : m_settings.locations) {
        if (loc.id == locationId && loc.radarStation != sanitized) {
            loc.radarStation = sanitized;
            changed = true;
        }
    }
    if (changed) {
        m_settingsMgr.save(m_settings);
        if (locationId == activeLocationId()) {
            rebuildRadarSources();
        }
    }
}

void MainWindow::onMediaImageReady(const QString& tag, const QByteArray& data, const QString& contentType, const QString& error) {
    if (tag != m_radarSourceCombo->currentData().toString()) return;
    m_radarRefreshBtn->setEnabled(true);
    if (!error.isEmpty() || data.isEmpty()) {
        m_radarStatusLabel->setText(error.isEmpty() ? "Empty image response." : error);
        return;
    }

    // Stop any previous animation
    if (m_radarMovie) {
        m_radarMovie->stop();
        m_radarImageLabel->setMovie(nullptr);
        delete m_radarMovie;
        m_radarMovie = nullptr;
    }
    if (m_radarBuffer) {
        delete m_radarBuffer;
        m_radarBuffer = nullptr;
    }

    m_radarRawBytes = data;
    bool isGif = contentType.contains("gif", Qt::CaseInsensitive) || data.startsWith("GIF8");

    if (isGif) {
        m_radarBuffer = new QBuffer(&m_radarRawBytes, this);
        m_radarBuffer->open(QIODevice::ReadOnly);
        m_radarMovie = new QMovie(m_radarBuffer, "gif", this);
        if (m_radarMovie->isValid() && m_radarMovie->frameCount() > 1) {
            m_radarStaticPixmap = QPixmap();
            m_radarImageLabel->setMovie(m_radarMovie);
            m_radarMovie->start();
            m_radarStatusLabel->setText(
                QString("Animated loop loaded (%1 frames) • %2")
                    .arg(m_radarMovie->frameCount())
                    .arg(QTime::currentTime().toString("h:mm:ss AP")));
            return;
        }
        // Single-frame GIF: fall through to QPixmap for crisp smooth scaling
        delete m_radarMovie;
        m_radarMovie = nullptr;
        delete m_radarBuffer;
        m_radarBuffer = nullptr;
    }

    QPixmap pm;
    if (!pm.loadFromData(data)) {
        m_radarStatusLabel->setText("Could not decode imagery.");
        return;
    }
    m_radarStaticPixmap = pm;
    updateRadarPixmapDisplay();
    m_radarStatusLabel->setText(
        QString("Loaded (%1×%2) • %3")
            .arg(pm.width())
            .arg(pm.height())
            .arg(QTime::currentTime().toString("h:mm:ss AP")));
}

void MainWindow::updateRadarPixmapDisplay() {
    if (m_radarStaticPixmap.isNull()) return;
    QSize target = m_radarImageLabel->size() - QSize(12, 12);
    if (target.width() < 100 || target.height() < 100) {
        target = QSize(860, 480);
    }
    m_radarImageLabel->setPixmap(
        m_radarStaticPixmap.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void MainWindow::updateSnarkyCommentary() {
    if (!m_snarkyCard || !m_snarkyLabel) return;
    m_snarkyCard->setVisible(m_settings.snarkyMode);
    if (!m_settings.snarkyMode) return;

    const WeatherSnapshot snap = m_snapshots.value(activeLocationId());
    m_snarkyLabel->setText(snarkyCommentary(snap.current, !snap.alerts.isEmpty(), m_snarkyVariant));
}

void MainWindow::updateActiveViews() {
    QString id = activeLocationId();
    WeatherSnapshot snap = m_snapshots.value(id);
    if (snap.location.name.isEmpty() && activeLocation()) {
        snap.location = *activeLocation();
    }

    // Alert banner
    if (!snap.alerts.isEmpty()) {
        QString firstEvent = snap.alerts.first().event;
        QString bannerText = (snap.alerts.size() == 1)
            ? QString("⚠ Active Weather Alert: %1 — Click to view details").arg(firstEvent)
            : QString("⚠ %1 Active Weather Alerts (%2 and more) — Click to view details")
                  .arg(snap.alerts.size())
                  .arg(firstEvent);
        m_alertBannerBtn->setText(bannerText);
        m_alertBannerBtn->setVisible(true);
        m_tabs->setTabText(m_tabAlerts, QString("Alerts (%1)").arg(snap.alerts.size()));
    } else {
        m_alertBannerBtn->setVisible(false);
        m_tabs->setTabText(m_tabAlerts, "Alerts");
    }

    updateOverviewView(snap);
    updateForecastView(snap);
    updateExtrasView();
    updateAlertsView(snap);
    updateAlertAreasOnMap(snap);
    updateSpaceView();
    updateTrayForActive();

    updateSnarkyCommentary();
}

void MainWindow::updateOverviewView(const WeatherSnapshot& snap) {
    m_heroLocLabel->setText(snap.location.displayName());

    // Moon info is always computable locally
    MoonInfo moon = calculateMoonInfo(QDateTime::currentDateTimeUtc());
    m_moonIconLabel->setPixmap(renderMoonPixmap(moon.phaseFraction, 56));
    m_moonInfoLabel->setText(
        QString("<b>%1</b><br>Illumination: %2%<br>Age: %3 days<br>Full: %4d • New: %5d")
            .arg(moon.phaseName)
            .arg(qRound(moon.illuminationPercent))
            .arg(moon.ageDays, 0, 'f', 1)
            .arg(moon.daysToFullMoon)
            .arg(moon.daysToNewMoon));

    while (auto* child = m_hourlyLayout->takeAt(0)) {
        if (child->widget()) child->widget()->deleteLater();
        delete child;
    }
    if (snap.daily.isEmpty() || !snap.hasData()) {
        for (auto* label : {m_uvVal, m_sunriseVal, m_sunsetVal, m_dayLengthVal, m_todayPlainLabel})
            label->setText("--");
    }
    if (!snap.hasData()) {
        m_heroIconLabel->clear();
        for (auto* label : {m_humidityVal, m_dewPointVal, m_windVal, m_gustsVal,
                            m_pressureVal, m_cloudVal, m_precipVal})
            label->setText("--");
        m_heroTempLabel->setText("--°");
        m_heroCondLabel->setText(snap.errorMessage.isEmpty() ? "Loading weather data..." : snap.errorMessage);
        m_heroSubLabel->setText("Feels like -- • High -- / Low --");
        return;
    }

    const auto& c = snap.current;
    WeatherCategory cat = weatherCodeCategory(c.weatherCode);
    m_heroIconLabel->setPixmap(renderWeatherPixmap(cat, c.isDay, 96));
    m_heroTempLabel->setText(formatTemp(c.temperatureC, m_settings.units, 0));
    m_heroCondLabel->setText(weatherCodeDescription(c.weatherCode));

    QString hiLo = "";
    if (!snap.daily.isEmpty()) {
        hiLo = QString(" • High %1 / Low %2")
                   .arg(formatTemp(snap.daily[0].tempMaxC, m_settings.units, 0),
                        formatTemp(snap.daily[0].tempMinC, m_settings.units, 0));
    }
    m_heroSubLabel->setText(
        QString("Feels like %1%2").arg(formatTemp(c.apparentTempC, m_settings.units, 0), hiLo));

    double dewC = calculateDewPointC(c.temperatureC, c.humidityPercent);
    m_humidityVal->setText(QString("%1%").arg(c.humidityPercent));
    m_dewPointVal->setText(formatTemp(dewC, m_settings.units, 0));
    m_windVal->setText(formatWind(c.windSpeedKmh, c.windDirectionDeg, m_settings.units));
    m_gustsVal->setText(formatWindSpeed(c.windGustsKmh, m_settings.units));
    m_pressureVal->setText(formatPressure(c.pressureHpa, m_settings.units));
    m_cloudVal->setText(QString("%1%").arg(c.cloudCoverPercent));
    m_precipVal->setText(formatPrecip(c.precipitationMm, m_settings.units));

    if (!snap.daily.isEmpty()) {
        const auto& today = snap.daily[0];
        m_uvVal->setText(QString::number(today.uvIndexMax, 'f', 1));
        m_sunriseVal->setText(formatIsoTimeLocal(today.sunriseIso));
        m_sunsetVal->setText(formatIsoTimeLocal(today.sunsetIso));
        m_dayLengthVal->setText(calculateDayLength(today.sunriseIso, today.sunsetIso));
        m_todayPlainLabel->setText(buildDayPlainForecast(today, m_settings.units, true));
    }

    int shown = 0;
    for (const auto& h : snap.hourly) {
        if (!h.time.isValid()) continue;
        if (shown >= 12) break;

        auto* box = new QFrame();
        box->setObjectName("card");
        auto* vl = new QVBoxLayout(box);
        vl->setContentsMargins(6, 6, 6, 6);
        vl->setSpacing(2);

        auto* tLbl = new QLabel(h.time.toString("h AP"));
        tLbl->setAlignment(Qt::AlignCenter);
        tLbl->setStyleSheet("font-size: 11px; font-weight: bold;");

        auto* iLbl = new QLabel();
        iLbl->setAlignment(Qt::AlignCenter);
        iLbl->setPixmap(renderWeatherPixmap(weatherCodeCategory(h.weatherCode), h.isDay, 32));

        auto* tmpLbl = new QLabel(formatTempShort(h.temperatureC, m_settings.units));
        tmpLbl->setAlignment(Qt::AlignCenter);
        tmpLbl->setStyleSheet("font-size: 13px; font-weight: bold;");

        auto* pLbl = new QLabel(QString("%1%").arg(h.precipProbability));
        pLbl->setAlignment(Qt::AlignCenter);
        pLbl->setStyleSheet("font-size: 10px;");

        vl->addWidget(tLbl);
        vl->addWidget(iLbl);
        vl->addWidget(tmpLbl);
        vl->addWidget(pLbl);

        m_hourlyLayout->addWidget(box);
        ++shown;
    }
}

void MainWindow::updateForecastView(const WeatherSnapshot& snap) {
    m_forecastTable->setRowCount(snap.daily.size());
    for (int i = 0; i < snap.daily.size(); ++i) {
        const auto& d = snap.daily[i];
        QString dayStr = (i == 0) ? QString("Today (%1)").arg(d.date.toString("MMM d"))
                                  : d.date.toString("ddd, MMM d");
        m_forecastTable->setItem(i, 0, new QTableWidgetItem(dayStr));
        m_forecastTable->setItem(i, 1, new QTableWidgetItem(weatherCodeDescription(d.weatherCode)));
        m_forecastTable->setItem(i, 2, new QTableWidgetItem(formatTemp(d.tempMaxC, m_settings.units, 0)));
        m_forecastTable->setItem(i, 3, new QTableWidgetItem(formatTemp(d.tempMinC, m_settings.units, 0)));
        m_forecastTable->setItem(i, 4, new QTableWidgetItem(QString("%1%").arg(d.precipProbabilityMax)));
        m_forecastTable->setItem(i, 5, new QTableWidgetItem(formatPrecip(d.precipitationSumMm, m_settings.units)));
        m_forecastTable->setItem(i, 6, new QTableWidgetItem(formatWindSpeed(d.windSpeedMaxKmh, m_settings.units)));
    }
    m_plainForecastText->setPlainText(buildMultiDayPlainSummary(snap, m_settings.units));
}

void MainWindow::updateAllLocationsTable() {
    m_allLocTable->setRowCount(m_settings.locations.size());
    for (int i = 0; i < m_settings.locations.size(); ++i) {
        const auto& loc = m_settings.locations[i];
        const auto snap = m_snapshots.value(loc.id);

        QString nameText = loc.displayName();
        if (i == m_settings.activeLocationIndex) {
            nameText = "★ " + nameText;
        }
        m_allLocTable->setItem(i, 0, new QTableWidgetItem(nameText));

        if (snap.hasData()) {
            m_allLocTable->setItem(i, 1, new QTableWidgetItem(formatTemp(snap.current.temperatureC, m_settings.units, 0)));
            m_allLocTable->setItem(i, 2, new QTableWidgetItem(formatTemp(snap.current.apparentTempC, m_settings.units, 0)));
            m_allLocTable->setItem(i, 3, new QTableWidgetItem(weatherCodeDescription(snap.current.weatherCode)));
            m_allLocTable->setItem(i, 4, new QTableWidgetItem(QString("%1%").arg(snap.current.humidityPercent)));
            m_allLocTable->setItem(i, 5, new QTableWidgetItem(formatWind(snap.current.windSpeedKmh, snap.current.windDirectionDeg, m_settings.units)));
            m_allLocTable->setItem(i, 6, new QTableWidgetItem(snap.alerts.isEmpty() ? "None" : QString("%1 active").arg(snap.alerts.size())));
            m_allLocTable->setItem(i, 7, new QTableWidgetItem(snap.fetchedAt.toString("h:mm AP")));
        } else {
            QString status = snap.errorMessage.isEmpty() ? "Loading..." : "Error";
            for (int c = 1; c < 8; ++c) {
                m_allLocTable->setItem(i, c, new QTableWidgetItem(c == 3 ? status : "--"));
            }
        }
    }
}

void MainWindow::updateAlertsView(const WeatherSnapshot& snap) {
    const AlertProviderId prov = alertProviderForCountry(snap.location.countryCode, snap.location.country);
    const QString provLabel = alertProviderLabel(prov);

    if (prov == AlertProviderId::None) {
        m_alertsHeaderLabel->setText(
            QString("Alerts for %1 — %2").arg(snap.location.displayName(), provLabel));
        m_alertsText->setHtml(
            "<p>Regional weather alerts are currently supported for the United States (NOAA/NWS), "
            "Canada (Environment and Climate Change Canada), and Germany (Deutscher Wetterdienst).</p>");
        return;
    }

    if (!snap.alertsChecked || !snap.alertsError.isEmpty()) {
        m_alertsHeaderLabel->setText(QString("Alerts for %1 — %2").arg(snap.location.displayName(), provLabel));
        m_alertsText->setPlainText(snap.alertsChecked ? snap.alertsError : QString("Checking for alerts…"));
        return;
    }

    if (snap.alerts.isEmpty()) {
        m_alertsHeaderLabel->setText(
            QString("No Active Weather Alerts for %1 — %2").arg(snap.location.displayName(), provLabel));
        m_alertsText->setHtml(
            QString("<p>There are currently no active watches, warnings, or advisories reported by <b>%1</b> for this location.</p>")
                .arg(provLabel.toHtmlEscaped()));
        return;
    }

    m_alertsHeaderLabel->setText(
        QString("%1 Active Weather Alert(s) for %2 — %3")
            .arg(snap.alerts.size())
            .arg(snap.location.displayName(), provLabel));

    QString html;
    for (const auto& a : snap.alerts) {
        QString badgeColor = "#d97706";
        if (a.severity.compare("Extreme", Qt::CaseInsensitive) == 0 ||
            a.severity.compare("Severe", Qt::CaseInsensitive) == 0) {
            badgeColor = "#b91c1c";
        }
        html += QString("<div style='border:1px solid %1; border-radius:6px; padding:10px; margin-bottom:12px;'>")
                    .arg(badgeColor);
        html += QString("<h3 style='margin:0 0 6px 0; color:%1;'>%2 [%3]</h3>")
                    .arg(badgeColor, a.event.toHtmlEscaped(), a.severity.toHtmlEscaped());
        if (!a.headline.isEmpty()) {
            html += QString("<p><b>%1</b></p>").arg(a.headline.toHtmlEscaped());
        }
        if (a.expires.isValid()) {
            html += QString("<p><i>Expires: %1</i></p>")
                        .arg(a.expires.toLocalTime().toString("ddd MMM d, h:mm AP"));
        }
        if (!a.description.isEmpty()) {
            html += QString("<p>%1</p>").arg(a.description.toHtmlEscaped().replace("\n", "<br>"));
        }
        if (!a.instruction.isEmpty()) {
            html += QString("<p><b>Safety Instructions:</b><br>%1</p>")
                        .arg(a.instruction.toHtmlEscaped().replace("\n", "<br>"));
        }
        html += "</div>";
    }
    m_alertsText->setHtml(html);
}

void MainWindow::updateTrayForActive() {
    if (!m_trayIcon) return;

    QString id = activeLocationId();
    if (!m_snapshots.contains(id) || !m_snapshots[id].hasData()) {
        m_trayIcon->setIcon(renderAppIcon(64));
        m_trayIcon->setToolTip(appNameAndVersion() + " — Loading...");
        return;
    }

    const auto& snap = m_snapshots[id];
    const auto& c = snap.current;
    WeatherCategory cat = weatherCodeCategory(c.weatherCode);
    m_trayIcon->setIcon(renderTrayIcon(cat, c.isDay, c.temperatureC, m_settings.units, !snap.alerts.isEmpty()));

    QString tip = QString("%1\n%2\n%3 — %4\nFeels like %5 | Humidity %6%\nWind: %7")
                      .arg(appNameAndVersion(),
                           snap.location.displayName(),
                           formatTemp(c.temperatureC, m_settings.units, 0),
                           weatherCodeDescription(c.weatherCode),
                           formatTemp(c.apparentTempC, m_settings.units, 0))
                      .arg(c.humidityPercent)
                      .arg(formatWind(c.windSpeedKmh, c.windDirectionDeg, m_settings.units));
    if (!snap.alerts.isEmpty()) {
        tip += QString("\n⚠ %1 active weather alert(s)").arg(snap.alerts.size());
    }
    m_trayIcon->setToolTip(tip);
}

void MainWindow::sendDesktopNotification(const QString& title, const QString& body) {
    if (m_trayIcon && m_trayIcon->supportsMessages()) {
        m_trayIcon->showMessage(title, body, QSystemTrayIcon::Warning, 8000);
    }
#ifdef Q_OS_LINUX
    else {
        QProcess::startDetached("notify-send", {"-a", "Fairweather", "-u", "normal", "--", title, body});
    }
#endif
}

void MainWindow::onTrayActivated(QSystemTrayIcon::ActivationReason reason) {
    if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
        if (isVisible()) {
            hide();
        } else {
            showNormal();
            raise();
            activateWindow();
        }
    }
}

void MainWindow::onQuitTriggered() {
    m_forceQuit = true;
    qApp->quit();
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (!m_forceQuit && m_settings.closeToTray && m_trayIcon && m_trayIcon->isVisible()) {
        hide();
        event->ignore();
        return;
    }
    event->accept();
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    updateRadarPixmapDisplay();
}


void MainWindow::refreshActiveExtras() {
    const Location* loc = activeLocation();
    if (!loc || !loc->isValid()) return;
    m_client->fetchAirQuality(*loc);
    m_client->fetchMarine(*loc);
}

void MainWindow::refreshSpaceData() {
    m_marsError.clear();
    m_spaceWeatherError.clear();
    if (m_marsSummaryLabel) {
        m_marsSummaryLabel->setText("Loading NASA InSight Mars weather...");
    }
    if (m_spaceSwpcLabel) {
        m_spaceSwpcLabel->setText("Loading NOAA SWPC planetary K-index...");
    }
    m_client->fetchMarsWeather(m_settings.nasaApiKey);
    m_client->fetchSpaceWeather();
}

void MainWindow::requestMapLayerDataIfNeeded() {
    const Location* loc = activeLocation();
    if (m_chkIrClouds && m_chkIrClouds->isChecked() && !m_gibsIrProbed && loc) {
        m_gibsIrProbed = true;
        QString satName;
        QString layer = gibsSatelliteLayerForLongitude(loc->longitude, &satName);
        if (layer.isEmpty()) {
            if (m_trackerStatusLabel) {
                m_trackerStatusLabel->setText("IR Clouds: no geostationary NASA GIBS satellite coverage for this longitude.");
            }
        } else {
            m_trackerClient->probeGibsLayerTime("ir_clouds", layer, 10, 6, false);
        }
    }
    if (m_mapOverlayCombo) {
        auto kind = static_cast<MapOverlayKind>(m_mapOverlayCombo->currentData().toInt());
        if (kind == MapOverlayKind::GibsPrecip && !m_gibsPrecipProbed) {
            m_gibsPrecipProbed = true;
            m_trackerClient->probeGibsLayerTime("gibs_precip", "IMERG_Precipitation_Rate_30min", 30, 23, false);
        } else if (kind == MapOverlayKind::GibsSnow && !m_gibsSnowProbed) {
            m_gibsSnowProbed = true;
            m_mapWidget->setGibsOverlayConfig(kind, "MODIS_Terra_NDSI_Snow_Cover", "default");
        } else if (kind == MapOverlayKind::AuroraOval && !m_auroraFetched) {
            m_auroraFetched = true;
            m_trackerClient->fetchAuroraForecast();
        }
    }
    if (m_chkHazards && m_chkHazards->isChecked() && !m_hazardsFetched && loc) {
        m_hazardsFetched = true;
        m_trackerClient->fetchHazards(loc->latitude, loc->longitude);
    }
}

void MainWindow::onAirQualityReady(const QString& locationId, const AirQualityData& data, const QString& error) {
    if (m_locationCombo->findData(locationId) < 0) return;
    if (error.isEmpty() && data.valid) {
        m_airQuality.insert(locationId, data);
        m_airQualityError.remove(locationId);
    } else {
        m_airQualityError.insert(locationId, error);
    }
    if (locationId == activeLocationId()) {
        updateExtrasView();
    }
}

void MainWindow::onMarineReady(const QString& locationId, const MarineData& data, const QString& error) {
    if (m_locationCombo->findData(locationId) < 0) return;
    if (error.isEmpty() && data.valid) {
        m_marine.insert(locationId, data);
        m_marineError.remove(locationId);
    } else {
        m_marineError.insert(locationId, error);
    }
    if (locationId == activeLocationId()) {
        updateExtrasView();
    }
}

void MainWindow::onMarsWeatherReady(const MarsWeatherData& data, const QString& error) {
    if (error.isEmpty() && data.valid) {
        m_marsData = data;
        m_marsError.clear();
    } else {
        m_marsError = error;
    }
    updateSpaceView();
}

void MainWindow::onSpaceWeatherReady(const SpaceWeatherSummary& data, const QString& error) {
    if (error.isEmpty() && data.valid) {
        m_spaceWeather = data;
        m_spaceWeatherError.clear();
    } else {
        m_spaceWeatherError = error;
    }
    updateSpaceView();
}

void MainWindow::updateExtrasView() {
    if (!m_aqUsAqiLabel || !m_marineWaveHeightLabel) return;
    const QString id = activeLocationId();

    if (m_airQualityError.contains(id) || !m_airQuality.contains(id)) {
        m_aqUsAqiLabel->setText("--");
        m_aqEuAqiLabel->setText("--");
        m_aqPm25Label->setText("--");
        m_aqPm10Label->setText("--");
        m_aqOzoneLabel->setText("--");
        m_aqNo2Label->setText("--");
        m_aqSo2Label->setText("--");
        m_aqCoLabel->setText("--");
        m_aqUvLabel->setText("--");
        m_aqDustLabel->setText("--");
        m_aqNoteLabel->setText(m_airQualityError.value(id, "Loading…"));
    } else if (m_airQuality.contains(id)) {
        const auto& aq = m_airQuality[id];
        m_aqUsAqiLabel->setText(aq.hasUsAqi ? QString("%1 (%2)").arg(qRound(aq.usAqi)).arg(usAqiCategory(aq.usAqi)) : "--");
        m_aqEuAqiLabel->setText(aq.hasEuropeanAqi ? QString("%1 (%2)").arg(qRound(aq.europeanAqi)).arg(europeanAqiCategory(aq.europeanAqi)) : "--");
        m_aqPm25Label->setText(aq.hasPm25 ? QString("%1 µg/m³").arg(aq.pm25, 0, 'f', 1) : "--");
        m_aqPm10Label->setText(aq.hasPm10 ? QString("%1 µg/m³").arg(aq.pm10, 0, 'f', 1) : "--");
        m_aqOzoneLabel->setText(aq.hasOzone ? QString("%1 µg/m³").arg(aq.ozone, 0, 'f', 1) : "--");
        m_aqNo2Label->setText(aq.hasNo2 ? QString("%1 µg/m³").arg(aq.no2, 0, 'f', 1) : "--");
        m_aqSo2Label->setText(aq.hasSo2 ? QString("%1 µg/m³").arg(aq.so2, 0, 'f', 1) : "--");
        m_aqCoLabel->setText(aq.hasCo ? QString("%1 µg/m³").arg(aq.co, 0, 'f', 0) : "--");
        m_aqUvLabel->setText(aq.hasUvIndex ? QString::number(aq.uvIndex, 'f', 1) : "--");
        m_aqDustLabel->setText(aq.hasDust ? QString("%1 µg/m³").arg(aq.dust, 0, 'f', 1) : "--");
        m_aqNoteLabel->setText("Source: Open-Meteo Air Quality API (air-quality-api.open-meteo.com).");
    }

    if (m_marineError.contains(id) || !m_marine.contains(id)) {
        m_marineWaveHeightLabel->setText("--");
        m_marineWavePeriodLabel->setText("--");
        m_marineWaveDirLabel->setText("--");
        m_marineWindWaveLabel->setText("--");
        m_marineSwellHeightLabel->setText("--");
        m_marineSwellPeriodLabel->setText("--");
        m_marineSwellDirLabel->setText("--");
        m_marineSstLabel->setText("--");
        m_marineNoteLabel->setText(m_marineError.value(id, "Loading…"));
    } else if (m_marine.contains(id)) {
        const auto& md = m_marine[id];
        if (!md.hasData) {
            m_marineWaveHeightLabel->setText("--");
            m_marineWavePeriodLabel->setText("--");
            m_marineWaveDirLabel->setText("--");
            m_marineWindWaveLabel->setText("--");
            m_marineSwellHeightLabel->setText("--");
            m_marineSwellPeriodLabel->setText("--");
            m_marineSwellDirLabel->setText("--");
            m_marineSstLabel->setText("--");
            m_marineNoteLabel->setText("No marine data for this location (inland).");
        } else {
            m_marineWaveHeightLabel->setText(md.hasWaveHeight ? formatWaveHeight(md.waveHeightM, m_settings.units) : "--");
            m_marineWavePeriodLabel->setText(md.hasWavePeriod ? QString("%1 s").arg(md.wavePeriodS, 0, 'f', 1) : "--");
            m_marineWaveDirLabel->setText(md.hasWaveDirection ? QString("%1 (%2°)").arg(compassDirection(md.waveDirectionDeg)).arg(md.waveDirectionDeg) : "--");
            m_marineWindWaveLabel->setText(md.hasWindWaveHeight ? formatWaveHeight(md.windWaveHeightM, m_settings.units) : "--");
            m_marineSwellHeightLabel->setText(md.hasSwellHeight ? formatWaveHeight(md.swellHeightM, m_settings.units) : "--");
            m_marineSwellPeriodLabel->setText(md.hasSwellPeriod ? QString("%1 s").arg(md.swellPeriodS, 0, 'f', 1) : "--");
            m_marineSwellDirLabel->setText(md.hasSwellDirection ? QString("%1 (%2°)").arg(compassDirection(md.swellDirectionDeg)).arg(md.swellDirectionDeg) : "--");
            m_marineSstLabel->setText(md.hasSeaSurfaceTemp ? formatTemp(md.seaSurfaceTempC, m_settings.units, 1) : "--");
            m_marineNoteLabel->setText("Source: Open-Meteo Marine API (marine-api.open-meteo.com).");
        }
    }
}

void MainWindow::updateAlertAreasOnMap(const WeatherSnapshot& snap) {
    if (!m_mapWidget) return;
    QVector<MapOverlayFeature> feats;
    for (const auto& a : snap.alerts) {
        if (a.polygonRings.isEmpty()) continue;
        MapOverlayFeature f;
        f.layer = TrackerLayer::AlertAreas;
        f.id = a.id;
        f.title = a.event;
        f.category = a.severity.isEmpty() ? "Weather Alert" : a.severity + " Alert";
        f.details = a.headline.isEmpty() ? a.areaDesc : a.headline;
        f.source = a.source.isEmpty() ? "Weather Alert" : a.source;
        if (a.severity.compare("Extreme", Qt::CaseInsensitive) == 0) {
            f.fillColor = QColor(200, 30, 30, 75);
            f.strokeColor = QColor(185, 20, 20, 230);
        } else if (a.severity.compare("Severe", Qt::CaseInsensitive) == 0) {
            f.fillColor = QColor(225, 95, 20, 75);
            f.strokeColor = QColor(200, 75, 10, 230);
        } else {
            f.fillColor = QColor(235, 175, 25, 70);
            f.strokeColor = QColor(190, 130, 10, 225);
        }
        for (const auto& ring : a.polygonRings) {
            MapPolygon poly;
            poly.outer = ring;
            f.polygons.append(poly);
        }
        feats.append(f);
    }
    m_mapWidget->setTrackerFeatures(TrackerLayer::AlertAreas, feats);
}

void MainWindow::updateSpaceView() {
    if (!m_spaceMoonSummaryLabel || !m_marsSummaryLabel) return;

    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
    const MoonInfo moon = calculateMoonInfo(nowUtc);
    const QString waxWane = (moon.phaseFraction < 0.03 || moon.phaseFraction > 0.97)
                                ? "New"
                                : (moon.phaseFraction < 0.47
                                       ? "Waxing"
                                       : (moon.phaseFraction <= 0.53 ? "Full" : "Waning"));
    const QDate todayLocal = QDate::currentDate();
    const QDate nextFullDate = todayLocal.addDays(moon.daysToFullMoon);
    const QDate nextNewDate = todayLocal.addDays(moon.daysToNewMoon);

    m_spaceMoonIconLabel->setPixmap(renderMoonPixmap(moon.phaseFraction, 96));
    m_spaceMoonSummaryLabel->setText(
        QString("%1 — %2% illuminated (%3)")
            .arg(moon.phaseName)
            .arg(moon.illuminationPercent, 0, 'f', 1)
            .arg(waxWane));
    m_spaceMoonDetailsLabel->setText(
        QString("Lunar age: %1 days\nNext Full Moon: %2 (in %3 day(s))\nNext New Moon: %4 (in %5 day(s))")
            .arg(moon.ageDays, 0, 'f', 1)
            .arg(nextFullDate.toString("ddd, MMM d, yyyy"))
            .arg(moon.daysToFullMoon)
            .arg(nextNewDate.toString("ddd, MMM d, yyyy"))
            .arg(moon.daysToNewMoon));

    if (!m_marsError.isEmpty()) {
        m_marsSummaryLabel->setText(m_marsError);
        m_marsTable->setRowCount(0);
    } else if (m_marsData.valid) {
        if (m_marsData.sols.isEmpty()) {
            m_marsSummaryLabel->setText(
                "NASA InSight returned no active sols (historical mission archive — InSight ended December 2022).");
            m_marsTable->setRowCount(0);
        } else {
            const auto& latest = m_marsData.sols.first();
            QStringList bits;
            bits << QString("Latest Sol %1").arg(latest.sol);
            if (!latest.season.isEmpty()) bits << QString("Season: %1").arg(latest.season);
            if (latest.hasTemp) bits << QString("Avg Temp: %1").arg(formatTemp(latest.tempAvgC, m_settings.units, 1));
            if (latest.hasPressure) bits << QString("Pressure: %1 Pa").arg(latest.pressureAvgPa, 0, 'f', 0);
            if (latest.hasWind) {
                QString w = formatWindSpeed(latest.windAvgMs * 3.6, m_settings.units);
                if (!latest.windDirection.isEmpty()) w += " " + latest.windDirection;
                bits << QString("Wind: %1").arg(w);
            }
            m_marsSummaryLabel->setText(bits.join("  •  "));

            m_marsTable->setRowCount(m_marsData.sols.size());
            for (int i = 0; i < m_marsData.sols.size(); ++i) {
                const auto& s = m_marsData.sols[i];
                m_marsTable->setItem(i, 0, new QTableWidgetItem("Sol " + s.sol));
                m_marsTable->setItem(i, 1, new QTableWidgetItem(s.season.isEmpty() ? "--" : s.season));
                m_marsTable->setItem(i, 2, new QTableWidgetItem(s.hasTemp ? formatTemp(s.tempAvgC, m_settings.units, 1) : "--"));
                m_marsTable->setItem(i, 3, new QTableWidgetItem(
                    s.hasTemp ? QString("%1 / %2").arg(formatTemp(s.tempMinC, m_settings.units, 0),
                                                       formatTemp(s.tempMaxC, m_settings.units, 0))
                              : "--"));
                m_marsTable->setItem(i, 4, new QTableWidgetItem(
                    s.hasPressure ? QString("%1 Pa").arg(s.pressureAvgPa, 0, 'f', 0) : "--"));
                QString w = s.hasWind ? formatWindSpeed(s.windAvgMs * 3.6, m_settings.units) : "--";
                if (s.hasWind && !s.windDirection.isEmpty()) w += " " + s.windDirection;
                m_marsTable->setItem(i, 5, new QTableWidgetItem(w));
            }
        }
    }

    if (!m_spaceWeatherError.isEmpty()) {
        m_spaceSwpcLabel->setText(m_spaceWeatherError);
    } else if (m_spaceWeather.valid) {
        m_spaceSwpcLabel->setText(
            QString("Planetary K-index: Kp %1  •  Geomagnetic Status: %2  •  Observed: %3 UTC\n"
                    "Tip: Enable \"Aurora Oval (NOAA SWPC)\" in the Radar & Satellite map overlay selector to view the current auroral oval.")
                .arg(m_spaceWeather.kpIndex, 0, 'f', 1)
                .arg(m_spaceWeather.geomagneticScale, m_spaceWeather.observedUtc));
    }
}

} // namespace fw
