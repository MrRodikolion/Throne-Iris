#pragma once

#include <QHostAddress>
#include <QSettings>
#include <QStringList>
#include <QUrl>

namespace IrisLatencyTargets {

inline constexpr qsizetype MaxSites = 12;
inline constexpr auto SettingsKey = "sites";

struct Site {
    QString name;
    QUrl url;
    bool operator==(const Site &) const = default;
};
using Sites = QList<Site>;

inline Sites defaults() {
    return {
        {QStringLiteral("YouTube"), QUrl(QStringLiteral("https://www.youtube.com/"))},
        {QStringLiteral("X / Twitter"), QUrl(QStringLiteral("https://x.com/"))},
        {QStringLiteral("Telegram"), QUrl(QStringLiteral("https://telegram.org/"))},
        {QStringLiteral("Discord"), QUrl(QStringLiteral("https://discord.com/"))},
        {QStringLiteral("GitHub"), QUrl(QStringLiteral("https://github.com/"))},
    };
}

inline QUrl website(const QString &input) {
    const auto text = input.trimmed();
    if (text.size() > 2048) return {};
    const QUrl url(text, QUrl::StrictMode);
    const auto host = url.host();
    if (!url.isValid() || url.scheme() != QStringLiteral("https") || !host.contains(QLatin1Char('.'))
        || host.endsWith(QLatin1Char('.')) || url.authority().contains(QLatin1Char('@')) || url.port(443) != 443
        || host.endsWith(QStringLiteral(".localhost"), Qt::CaseInsensitive)
        || host.endsWith(QStringLiteral(".local"), Qt::CaseInsensitive) || !QHostAddress(host).isNull()) return {};
    auto canonical = url.adjusted(QUrl::RemoveFragment | QUrl::NormalizePathSegments);
    canonical.setPort(-1);
    if (canonical.path().isEmpty()) canonical.setPath(QStringLiteral("/"));
    return canonical;
}

inline Sites load(const QSettings &settings) {
    if (!settings.contains(QLatin1String(SettingsKey))) return defaults();
    const auto fields = settings.value(QLatin1String(SettingsKey)).toStringList();
    Sites sites;
    for (qsizetype i = 0; i + 1 < fields.size() && sites.size() < MaxSites; i += 2) {
        const auto name = fields[i].simplified();
        const auto url = website(fields[i + 1]);
        if (!name.isEmpty() && name.size() <= 80 && !url.isEmpty()) sites << Site{name, url};
    }
    return sites;
}

inline bool save(QSettings &settings, const Sites &sites) {
    QStringList fields;
    for (const auto &site : sites) fields << site.name << site.url.toString(QUrl::FullyEncoded);
    settings.setValue(QLatin1String(SettingsKey), fields);
    settings.sync();
    return settings.status() == QSettings::NoError;
}
}
