#pragma once

#include "weather_types.h"

#include <QByteArray>
#include <QString>

namespace fw {

// GitHub "latest release" endpoint queried by the About dialog update check.
constexpr const char* kLatestReleaseApiUrl =
    "https://api.github.com/repos/lord3nd3r/fairweather/releases/latest";
constexpr qint64 kMaxUpdateResponseBytes = 1 * 1024 * 1024;

struct LatestReleaseInfo {
    bool valid = false;        // Parsed a usable, published (non-draft, non-prerelease) release
    bool ignored = false;      // Response was a draft or prerelease
    QString tagName;           // e.g. "v1.0.0"
    QString version;           // Normalized, e.g. "1.0.0"
    QString releaseUrl;        // Validated release page URL (falls back to kProjectReleasesUrl)
    QString error;             // Human-readable reason when !valid
};

// Strips surrounding whitespace and a single leading 'v'/'V'.
QString normalizeVersionString(const QString& version);

// True if the string is a plain dotted numeric version (1 to 4 components) after normalization.
bool isValidVersionString(const QString& version);

// Compares two versions with QVersionNumber. Returns <0, 0, >0. Invalid versions compare as 0.0.0.
int compareVersions(const QString& a, const QString& b);

// True only for https://github.com/lord3nd3r/fairweather/releases/... URLs.
bool isAllowedReleasePageUrl(const QString& url);

// Returns url if it is an allowed release page URL, otherwise kProjectReleasesUrl.
QString sanitizedReleasePageUrl(const QString& url);

// Parses the GitHub releases/latest JSON response.
LatestReleaseInfo parseLatestReleaseJson(const QByteArray& json);

} // namespace fw
