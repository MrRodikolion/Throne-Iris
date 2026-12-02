#pragma once

#include <QHostAddress>
#include <QRegularExpression>
#include <QSettings>
#include <QSize>
#include <QUrl>

namespace IrisProfileCards {

enum class Mode { Compact, Detailed, Tiles };
inline Mode loadMode(const QSettings &store) {
    const auto value = store.value(QStringLiteral("mode")).toString();
    if (value == QStringLiteral("detailed")) return Mode::Detailed;
    if (value == QStringLiteral("tiles")) return Mode::Tiles;
    return Mode::Compact;
}
inline bool saveMode(QSettings &store, Mode mode) {
    store.setValue(QStringLiteral("mode"), mode == Mode::Tiles ? QStringLiteral("tiles")
                       : mode == Mode::Detailed ? QStringLiteral("detailed") : QStringLiteral("compact"));
    store.sync();
    return store.status() == QSettings::NoError;
}

struct Grid {
    int columns;
    QSize cell;
};
inline Grid grid(int width, int readableMinimum = 205) {
    constexpr int gap = 8;
    width = qMax(1, width);
    const int columns = qMax(1, width / (readableMinimum + gap));
    const int cellWidth = width / columns;
    const int side = qMax(1, qMin(288, cellWidth - gap));
    return {columns, QSize(cellWidth, side + gap)};
}

struct Address {
    QString text;
    bool literalIp = false;
};

inline Address plainAddress(QString text) {
    text = text.trimmed();
    if (text.startsWith(QLatin1Char('[')) && text.endsWith(QLatin1Char(']'))) text = text.sliced(1, text.size() - 2);
    QHostAddress ip;
    if (ip.setAddress(text)) {
        ip.setScopeId(QString());
        return {ip.toString(), true};
    }
    if (text.isEmpty() || text.size() > 253) return {};
    const auto ace = QUrl::toAce(text);
    static const QRegularExpression hostname(QStringLiteral(
        R"(\A(?:[a-zA-Z0-9](?:[a-zA-Z0-9-]{0,61}[a-zA-Z0-9])?\.)*[a-zA-Z0-9](?:[a-zA-Z0-9-]{0,61}[a-zA-Z0-9])?\.?\z)"));
    // Reject authority/path and other settings; never resolve a hostname here.
    if (ace.size() > 253 || !hostname.match(QString::fromLatin1(ace)).hasMatch()) return {};
    return {text, false};
}

} // namespace IrisProfileCards
