#include "settings_dialog.h"
#include "theme_manager.h"
#include "weather_types.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QVBoxLayout>

namespace fw {

SettingsDialog::SettingsDialog(const AppSettings& current, QWidget* parent)
    : QDialog(parent), m_settings(current) {
    setWindowTitle("Preferences — Fairweather");
    resize(420, 310);

    auto* mainLayout = new QVBoxLayout(this);
    auto* form = new QFormLayout();

    m_unitsCombo = new QComboBox();
    m_unitsCombo->addItem("US (°F, mph, inHg, in)", static_cast<int>(UnitSystem::US));
    m_unitsCombo->addItem("Metric (°C, km/h, hPa, mm)", static_cast<int>(UnitSystem::Metric));
    m_unitsCombo->setCurrentIndex(current.units == UnitSystem::Metric ? 1 : 0);
    form->addRow("Measurement units:", m_unitsCombo);

    m_refreshSpin = new QSpinBox();
    m_refreshSpin->setRange(1, 240);
    m_refreshSpin->setSuffix(" minutes");
    m_refreshSpin->setValue(current.refreshIntervalMinutes);
    form->addRow("Auto-refresh interval:", m_refreshSpin);

    m_themeCombo = new QComboBox();
    m_themeCombo->addItem(themeDisplayName(ThemeId::ClearSkyLight), static_cast<int>(ThemeId::ClearSkyLight));
    m_themeCombo->addItem(themeDisplayName(ThemeId::MidnightSlate), static_cast<int>(ThemeId::MidnightSlate));
    m_themeCombo->addItem(themeDisplayName(ThemeId::ClassicDesktop), static_cast<int>(ThemeId::ClassicDesktop));
    for (int i = 0; i < m_themeCombo->count(); ++i) {
        if (m_themeCombo->itemData(i).toInt() == static_cast<int>(current.theme)) {
            m_themeCombo->setCurrentIndex(i);
            break;
        }
    }
    form->addRow("Appearance theme:", m_themeCombo);

    m_nasaKeyEdit = new QLineEdit();
    m_nasaKeyEdit->setEchoMode(QLineEdit::PasswordEchoOnEdit);
    m_nasaKeyEdit->setPlaceholderText("DEMO_KEY (default — free key at api.nasa.gov)");
    m_nasaKeyEdit->setToolTip("Optional personal NASA API key for InSight Mars Weather (never logged)");
    m_nasaKeyEdit->setText(current.nasaApiKey);
    form->addRow("NASA API key (optional):", m_nasaKeyEdit);

    mainLayout->addLayout(form);

    m_notifyCheck = new QCheckBox("Show desktop notifications for regional weather alerts (US / CA / DE)");
    m_notifyCheck->setChecked(current.notificationsEnabled);
    mainLayout->addWidget(m_notifyCheck);

    m_logCheck = new QCheckBox("Automatically save observations to daily CSV log");
    m_logCheck->setChecked(current.dailyLoggingEnabled);
    mainLayout->addWidget(m_logCheck);

    m_closeToTrayCheck = new QCheckBox("Keep running in system tray when window is closed");
    m_closeToTrayCheck->setChecked(current.closeToTray);
    mainLayout->addWidget(m_closeToTrayCheck);

    m_startMinimizedCheck = new QCheckBox("Start minimized to system tray");
    m_startMinimizedCheck->setChecked(current.startMinimized);
    mainLayout->addWidget(m_startMinimizedCheck);

    m_snarkyCheck = new QCheckBox("Abuse Me (snarky forecast commentary)");
    m_snarkyCheck->setToolTip("Show sarcastic commentary about the current weather on the Overview tab");
    m_snarkyCheck->setChecked(current.snarkyMode);
    mainLayout->addWidget(m_snarkyCheck);

    mainLayout->addStretch();

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(buttons);

    // Subtle version footer so the installed version is easy to find.
    auto* versionLabel = new QLabel(appNameAndVersion());
    versionLabel->setObjectName("settingsVersionLabel");
    versionLabel->setTextFormat(Qt::PlainText);
    versionLabel->setAlignment(Qt::AlignRight);
    versionLabel->setStyleSheet("font-size: 11px;");
    mainLayout->addWidget(versionLabel);
}

AppSettings SettingsDialog::updatedSettings() const {
    AppSettings s = m_settings;
    s.units = static_cast<UnitSystem>(m_unitsCombo->currentData().toInt());
    s.refreshIntervalMinutes = m_refreshSpin->value();
    s.theme = static_cast<ThemeId>(m_themeCombo->currentData().toInt());
    s.notificationsEnabled = m_notifyCheck->isChecked();
    s.dailyLoggingEnabled = m_logCheck->isChecked();
    s.closeToTray = m_closeToTrayCheck->isChecked();
    s.startMinimized = m_startMinimizedCheck->isChecked();
    s.snarkyMode = m_snarkyCheck->isChecked();
    s.nasaApiKey = m_nasaKeyEdit->text().trimmed();
    return s;
}

} // namespace fw
