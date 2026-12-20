#include "location_dialog.h"
#include "weather_client.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

namespace fw {

LocationDialog::LocationDialog(WeatherClient* client, QWidget* parent)
    : QDialog(parent), m_client(client) {
    setWindowTitle("Add Location — Fairweather");
    resize(480, 380);

    auto* layout = new QVBoxLayout(this);

    auto* intro = new QLabel("Search by city name (e.g. Seattle, London) or 5-digit US ZIP code (e.g. 60601):");
    intro->setWordWrap(true);
    layout->addWidget(intro);

    auto* searchRow = new QHBoxLayout();
    m_queryEdit = new QLineEdit();
    m_queryEdit->setPlaceholderText("City name or US ZIP code...");
    m_searchBtn = new QPushButton("Search");
    m_searchBtn->setDefault(true);
    searchRow->addWidget(m_queryEdit, 1);
    searchRow->addWidget(m_searchBtn);
    layout->addLayout(searchRow);

    m_statusLabel = new QLabel("Enter a search term and click Search.");
    layout->addWidget(m_statusLabel);

    m_resultsList = new QListWidget();
    layout->addWidget(m_resultsList, 1);

    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch();
    auto* cancelBtn = new QPushButton("Cancel");
    m_addBtn = new QPushButton("Add Location");
    m_addBtn->setEnabled(false);
    btnRow->addWidget(cancelBtn);
    btnRow->addWidget(m_addBtn);
    layout->addLayout(btnRow);

    connect(m_searchBtn, &QPushButton::clicked, this, &LocationDialog::performSearch);
    connect(m_queryEdit, &QLineEdit::returnPressed, this, &LocationDialog::performSearch);
    connect(m_resultsList, &QListWidget::itemSelectionChanged, this, &LocationDialog::onSelectionChanged);
    connect(m_resultsList, &QListWidget::itemDoubleClicked, this, [this]() {
        if (m_addBtn->isEnabled()) accept();
    });
    connect(m_addBtn, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_client, &WeatherClient::locationSearchFinished, this, &LocationDialog::onSearchFinished);
}

void LocationDialog::performSearch() {
    QString q = m_queryEdit->text().trimmed();
    if (q.isEmpty()) return;
    m_searchBtn->setEnabled(false);
    m_addBtn->setEnabled(false);
    m_resultsList->clear();
    m_results.clear();
    m_statusLabel->setText("Searching...");
    m_client->searchLocations(q);
}

void LocationDialog::onSearchFinished(const QVector<Location>& results, const QString& error) {
    m_searchBtn->setEnabled(true);
    m_results = results;
    m_resultsList->clear();

    if (!error.isEmpty()) {
        m_statusLabel->setText(error);
        return;
    }

    m_statusLabel->setText(QString("Found %1 matching location(s).").arg(results.size()));
    for (const auto& loc : results) {
        QString extra = QString(" (%1, %2)")
                            .arg(loc.latitude, 0, 'f', 2)
                            .arg(loc.longitude, 0, 'f', 2);
        if (!loc.postalCode.isEmpty()) {
            extra = QString(" [%1]").arg(loc.postalCode) + extra;
        }
        m_resultsList->addItem(loc.displayName() + extra);
    }

    if (!results.isEmpty()) {
        m_resultsList->setCurrentRow(0);
    }
}

void LocationDialog::onSelectionChanged() {
    int row = m_resultsList->currentRow();
    m_addBtn->setEnabled(row >= 0 && row < m_results.size());
}

Location LocationDialog::selectedLocation() const {
    int row = m_resultsList->currentRow();
    if (row >= 0 && row < m_results.size()) {
        return m_results[row];
    }
    return Location{};
}

} // namespace fw
