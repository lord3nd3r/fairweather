#include "about_dialog.h"
#include "update_check.h"
#include "weather_icons.h"
#include "weather_utils.h"

#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

namespace fw {

bool openProjectUrl(const QString& url) {
    if (!isAllowedProjectUrl(url) && !isAllowedReleasePageUrl(url)) {
        return false;
    }
    const QUrl target(url, QUrl::StrictMode);
    if (!target.isValid() || target.scheme() != QLatin1String("https") ||
        target.host() != QLatin1String("github.com")) {
        return false;
    }
    return QDesktopServices::openUrl(target);
}

namespace {

QLabel* plainLabel(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    label->setTextFormat(Qt::PlainText);
    label->setAlignment(Qt::AlignHCenter);
    label->setWordWrap(true);
    return label;
}

} // namespace

AboutDialog::AboutDialog(QWidget* parent)
    : QDialog(parent), m_nam(new QNetworkAccessManager(this)) {
    setObjectName("aboutDialog");
    setWindowTitle("About Fairweather");
    setWindowIcon(renderAppIcon(64));

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 16);
    layout->setSpacing(8);

    auto* iconLabel = new QLabel(this);
    iconLabel->setPixmap(renderAppIcon(64).pixmap(64, 64));
    iconLabel->setAlignment(Qt::AlignHCenter);
    layout->addWidget(iconLabel);

    auto* nameLabel = plainLabel(appNameAndVersion(), this);
    nameLabel->setObjectName("aboutNameLabel");
    nameLabel->setStyleSheet("font-size: 18px; font-weight: bold;");
    layout->addWidget(nameLabel);

    auto* descLabel = plainLabel("Native cross-platform Qt 6 desktop weather client", this);
    descLabel->setObjectName("aboutDescriptionLabel");
    layout->addWidget(descLabel);

    layout->addSpacing(6);

    auto* devLabel = plainLabel(QString("Main Developer: %1").arg(QLatin1String(kAppDeveloper)), this);
    devLabel->setObjectName("aboutDeveloperLabel");
    layout->addWidget(devLabel);

    auto* licenseLabel = plainLabel(QString::fromUtf8(kAppLicense), this);
    licenseLabel->setObjectName("aboutLicenseLabel");
    layout->addWidget(licenseLabel);

    layout->addSpacing(6);

    // Project links. Labels are rich text, but every href is a hardcoded constant,
    // and link clicks are handled here instead of via setOpenExternalLinks so only
    // the allow-listed HTTPS URLs can ever be opened.
    struct Link { const char* text; const char* url; };
    const Link links[] = {
        {"GitHub Repository", kProjectUrl},
        {"Releases", kProjectReleasesUrl},
        {"Report an Issue", kProjectIssuesUrl},
        {"Security Policy", kProjectSecurityUrl},
    };
    auto* linksRow = new QHBoxLayout();
    linksRow->setSpacing(14);
    linksRow->addStretch();
    for (const Link& link : links) {
        const QString url = QLatin1String(link.url);
        auto* label = new QLabel(
            QString("<a href=\"%1\" style=\"text-decoration: none;\">%2</a>")
                .arg(url.toHtmlEscaped(), QString::fromLatin1(link.text).toHtmlEscaped()),
            this);
        label->setTextFormat(Qt::RichText);
        label->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
        label->setOpenExternalLinks(false);
        label->setToolTip(url);
        connect(label, &QLabel::linkActivated, this, [](const QString& clicked) { openProjectUrl(clicked); });
        linksRow->addWidget(label);
    }
    linksRow->addStretch();
    layout->addLayout(linksRow);

    layout->addSpacing(6);

    // Update check (contacts api.github.com only while this dialog is open / on demand).
    m_updateStatusLabel = plainLabel(QString(), this);
    m_updateStatusLabel->setObjectName("aboutUpdateStatusLabel");
    layout->addWidget(m_updateStatusLabel);

    auto* updateRow = new QHBoxLayout();
    updateRow->addStretch();
    m_checkUpdatesBtn = new QPushButton("Check for Updates", this);
    m_checkUpdatesBtn->setObjectName("aboutCheckUpdatesButton");
    connect(m_checkUpdatesBtn, &QPushButton::clicked, this, &AboutDialog::checkForUpdates);
    updateRow->addWidget(m_checkUpdatesBtn);
    m_viewReleaseBtn = new QPushButton("View Release", this);
    m_viewReleaseBtn->setObjectName("aboutViewReleaseButton");
    m_viewReleaseBtn->setVisible(false);
    connect(m_viewReleaseBtn, &QPushButton::clicked, this, [this]() { openProjectUrl(m_releaseUrl); });
    updateRow->addWidget(m_viewReleaseBtn);
    updateRow->addStretch();
    layout->addLayout(updateRow);

    layout->addSpacing(6);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    setMinimumWidth(460);
    resize(sizeHint().expandedTo(QSize(460, 0)));

    checkForUpdates();
}

void AboutDialog::setUpdateStatus(const QString& text) {
    m_updateStatusLabel->setText(text);
}

void AboutDialog::checkForUpdates() {
    if (m_checking) return;
    m_checking = true;
    m_checkUpdatesBtn->setEnabled(false);
    m_viewReleaseBtn->setVisible(false);
    m_releaseUrl.clear();
    setUpdateStatus(QStringLiteral("Checking for updates\u2026"));

    QNetworkRequest req(QUrl(QString::fromLatin1(kLatestReleaseApiUrl)));
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QString("Fairweather/%1 (Linux Desktop Weather App)").arg(kAppVersion));
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setRawHeader("X-GitHub-Api-Version", "2022-11-28");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(10000);

    QNetworkReply* reply = m_nam->get(req);
    attachResponseSizeGuard(reply, kMaxUpdateResponseBytes);
    connect(reply, &QNetworkReply::finished, this, &AboutDialog::onUpdateReply);
}

void AboutDialog::onUpdateReply() {
    auto* reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;
    reply->deleteLater();
    m_checking = false;
    m_checkUpdatesBtn->setEnabled(true);

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->property("fw_oversized").toBool()) {
        setUpdateStatus("Could not check for updates: response was too large");
        return;
    }
    if (reply->error() != QNetworkReply::NoError) {
        if (status == 403 || status == 429) {
            setUpdateStatus("Could not check for updates: GitHub rate limit reached, try again later");
        } else if (status == 404) {
            setUpdateStatus("Could not check for updates: no published release found");
        } else if (status > 0) {
            setUpdateStatus(QString("Could not check for updates (HTTP %1)").arg(status));
        } else {
            setUpdateStatus("Could not check for updates: GitHub is unreachable (offline?)");
        }
        return;
    }

    QByteArray data;
    if (!readBoundedReply(reply, kMaxUpdateResponseBytes, data)) {
        setUpdateStatus("Could not check for updates: response was too large");
        return;
    }

    const LatestReleaseInfo info = parseLatestReleaseJson(data);
    if (!info.valid) {
        setUpdateStatus(info.ignored ? "Could not check for updates: no stable release published yet"
                                     : QString("Could not check for updates: %1").arg(info.error));
        return;
    }

    const QString current = QLatin1String(kAppVersion);
    if (compareVersions(info.version, current) > 0) {
        m_releaseUrl = info.releaseUrl;
        setUpdateStatus(QString("New version available: v%1").arg(info.version));
        m_viewReleaseBtn->setVisible(true);
    } else {
        setUpdateStatus(QString("You're up to date (%1)").arg(appVersionLabel()));
    }
}

} // namespace fw
