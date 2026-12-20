#pragma once

#include "weather_types.h"
#include <QDialog>
#include <QVector>

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

namespace fw {

class WeatherClient;

class LocationDialog : public QDialog {
    Q_OBJECT
public:
    explicit LocationDialog(WeatherClient* client, QWidget* parent = nullptr);

    Location selectedLocation() const;

private slots:
    void performSearch();
    void onSearchFinished(const QVector<fw::Location>& results, const QString& error);
    void onSelectionChanged();

private:
    WeatherClient* m_client = nullptr;
    QLineEdit* m_queryEdit = nullptr;
    QPushButton* m_searchBtn = nullptr;
    QListWidget* m_resultsList = nullptr;
    QLabel* m_statusLabel = nullptr;
    QPushButton* m_addBtn = nullptr;
    QVector<Location> m_results;
};

} // namespace fw
