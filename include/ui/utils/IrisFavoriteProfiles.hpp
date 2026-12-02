#pragma once
#include <QDir>
#include <QList>
#include <QSet>
#include <QSettings>
#include <QVariant>

namespace IrisFavorites {
// IDs are local to the selected database, so this file lives alongside it, not in global system preferences.
inline QString file(const QString &dataDir) { return QDir(dataDir).filePath(QStringLiteral("iris-profile-favorites.ini")); }

inline QList<int> load(const QString &dataDir) {
    QSettings s(file(dataDir), QSettings::IniFormat);
    QList<int> result;
    QSet<int> seen;
    for (const auto &v : s.value(QStringLiteral("profiles/ids")).toList()) {
        bool ok = false;
        const int id = v.toInt(&ok);
        if (ok && id >= 0 && !seen.contains(id)) { seen.insert(id); result.append(id); }
    }
    return result;
}

inline bool save(const QString &dataDir, const QList<int> &ids) {
    QVariantList values;
    for (const int id : ids) values.append(id);
    QSettings s(file(dataDir), QSettings::IniFormat);
    s.setValue(QStringLiteral("profiles/ids"), values);
    s.sync();
    return s.status() == QSettings::NoError;
}

struct Rows { QList<int> ids; int favorites = 0; int pins = 0; };

// Favorites retain their own order across groups and sorts. Only the presentation order is altered.
inline Rows compose(const QList<int> &favorites, const QList<int> &groupRows, int pinned) {
    Rows out{favorites, static_cast<int>(favorites.size()), 0};
    const QSet<int> favoriteSet(favorites.cbegin(), favorites.cend());
    out.ids.reserve(favorites.size() + groupRows.size());
    for (qsizetype i = 0; i < groupRows.size(); ++i) {
        if (favoriteSet.contains(groupRows[i])) continue;
        out.ids.append(groupRows[i]);
        if (i < pinned) ++out.pins;
    }
    return out;
}
}
