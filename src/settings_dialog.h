#pragma once

#include "weather_types.h"
#include <QDialog>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QSpinBox;

namespace fw {

class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(const AppSettings& current, QWidget* parent = nullptr);

    AppSettings updatedSettings() const;

private:
    AppSettings m_settings;
    QComboBox* m_unitsCombo = nullptr;
    QSpinBox* m_refreshSpin = nullptr;
    QComboBox* m_themeCombo = nullptr;
    QCheckBox* m_notifyCheck = nullptr;
    QCheckBox* m_logCheck = nullptr;
    QCheckBox* m_closeToTrayCheck = nullptr;
    QCheckBox* m_startMinimizedCheck = nullptr;
    QCheckBox* m_snarkyCheck = nullptr;
    QLineEdit* m_nasaKeyEdit = nullptr;
};

} // namespace fw
