#include "update_check.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUrl>
#include <QVersionNumber>

namespace fw {

QString normalizeVersionString(const QString& version) {
    QString v = version.trimmed();
    if (v.startsWith(QLatin1Char('v')) || v.startsWith(QLatin1Char('V'))) {
        v = v.mid(1);
    }
    return v;
}

bool isValidVersionString(const QString& version) {
    static const QRegularExpression re(QStringLiteral("^[0-9]+(\\.[0-9]+){0,3}$"));
    return re.match(normalizeVersionString(version)).hasMatch();
}

int compareVersions(const QString& a, const QString& b) {
    const QVersionNumber va = QVersionNumber::fromString(normalizeVersionString(a));
    const QVersionNumber vb = QVersionNumber::fromString(normalizeVersionString(b));
    return QVersionNumber::compare(va, vb);
}

bool isAllowedReleasePageUrl(const QString& url) {
    if (url.isEmpty() || url.size() > 512) return false;
    for (const QChar c : url) {
        if (c.unicode() < 0x21 || c.unicode() > 0x7e || c == QLatin1Char('\\')) return false;
    }
    const QUrl u(url, QUrl::StrictMode);
    if (!u.isValid() || u.isRelative()) return false;
    if (u.scheme() != QLatin1String("https")) return false;
    if (u.host() != QLatin1String("github.com")) return false;
    if (!u.userInfo().isEmpty() || u.port(-1) != -1) return false;
    if (u.hasQuery() || u.hasFragment()) return false;
    const QString path = u.path(QUrl::FullyDecoded);
    if (path.contains(QLatin1String("..")) || path.contains(QLatin1Char('\\'))) return false;
    return path.startsWith(QLatin1String("/lord3nd3r/fairweather/releases/")) &&
           path.size() > QLatin1String("/lord3nd3r/fairweather/releases/").size();
}

QString sanitizedReleasePageUrl(const QString& url) {
    return isAllowedReleasePageUrl(url) ? url : QString::fromLatin1(kProjectReleasesUrl);
}

LatestReleaseInfo parseLatestReleaseJson(const QByteArray& json) {
    LatestReleaseInfo info;
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(json, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        info.error = QStringLiteral("Unexpected response from GitHub");
        return info;
    }
    const QJsonObject obj = doc.object();
    if (obj.value(QStringLiteral("draft")).toBool(false) ||
        obj.value(QStringLiteral("prerelease")).toBool(false)) {
        info.ignored = true;
        info.error = QStringLiteral("Latest release is a draft or prerelease");
        return info;
    }
    const QString tag = obj.value(QStringLiteral("tag_name")).toString().trimmed();
    if (tag.isEmpty() || tag.size() > 64 || !isValidVersionString(tag)) {
        info.error = QStringLiteral("Latest release has no recognizable version");
        return info;
    }
    info.tagName = tag;
    info.version = normalizeVersionString(tag);
    info.releaseUrl = sanitizedReleasePageUrl(obj.value(QStringLiteral("html_url")).toString());
    info.valid = true;
    return info;
}

} // namespace fw
