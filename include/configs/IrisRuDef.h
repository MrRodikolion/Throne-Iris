#pragma once

#include <QByteArray>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

namespace Configs::IrisRuDef {
    // Consume only the bundled list of explicit DNS suffixes. No server config, CIDRs or dynamic lists.
    inline QJsonArray ParseDomains(const QByteArray &contents) {
        static const QRegularExpression syntax(
            QStringLiteral(R"(^(?:[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\.)+[a-z][a-z0-9-]{0,62}$)"));
        QJsonArray domains;
        QSet<QString> seen;
        for (const auto &line : contents.split('\n')) {
            const auto domain = QString::fromLatin1(line.trimmed());
            if (domain.size() > 253 || !syntax.match(domain).hasMatch() || seen.contains(domain)) continue;
            seen.insert(domain);
            domains.append(domain);
        }
        return domains;
    }

    inline QJsonObject Rule(bool eligible) {
        if (!eligible) return {};
        static const auto domains = [] {
            QFile file(QStringLiteral(":/Throne/rudef-domains.txt"));
            return file.open(QIODevice::ReadOnly) ? ParseDomains(file.readAll()) : QJsonArray{};
        }();
        if (domains.isEmpty()) return {};
        return {{QStringLiteral("domain_suffix"), domains}, {QStringLiteral("action"), QStringLiteral("route")},
                {QStringLiteral("outbound"), QStringLiteral("direct")}};
    }
}
