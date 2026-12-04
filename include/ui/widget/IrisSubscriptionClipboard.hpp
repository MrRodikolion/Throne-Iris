#pragma once
#include <QUrl>
#include <QStringList>
#include <optional>

namespace IrisSubscriptionClipboard {
struct Link { QString url, name; };

inline QUrl httpUrl(const QString &text) {
    if (text.size() > 8192) return {};
    for (const auto c : text) if (c.isSpace() || c.category() == QChar::Other_Control) return {};
    QUrl url(text, QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty() || !url.userInfo().isEmpty() ||
        (url.scheme() != "https" && url.scheme() != "http")) return {};
    return url;
}

inline QString key(QUrl url) {
    if ((url.scheme() == "https" && url.port() == 443) || (url.scheme() == "http" && url.port() == 80))
        url.setPort(-1);
    if (url.path().isEmpty()) url.setPath("/");
    return url.toString(QUrl::RemoveFragment | QUrl::FullyEncoded);
}

inline std::optional<Link> parse(const QString &text) {
    if (text.size() > 9000) return {};
    QStringList lines;
    for (auto line : text.split('\n')) {
        line = line.trimmed();
        if (!line.isEmpty()) lines.append(line);
    }
    if (lines.size() < 1 || lines.size() > 2) return {};
    const auto url = httpUrl(lines.back());
    if (url.isEmpty()) return {};
    QString name = lines.size() == 2 ? lines.first() : url.fragment(QUrl::FullyDecoded);
    if (lines.size() == 2 && (name.contains("://") || name.contains('<') || name.contains('>'))) return {};
    for (const auto c : name) if (c.category() == QChar::Other_Control || c.category() == QChar::Other_Format) return {};
    name = name.simplified().left(96);
    if (name.isEmpty()) name = url.host();
    return Link{url.toString(QUrl::RemoveFragment | QUrl::FullyEncoded), name};
}
}
