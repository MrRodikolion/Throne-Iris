#pragma once

#include <QByteArray>
#include <QFile>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <QUrl>

namespace Configs::IrisRuDef {
    enum class Kind { App, Domain, Network };
    struct Rules {
        bool useBundled = true;
        QStringList apps, domains, networks, excludedDomains;
    };

    inline QString normalize(Kind kind, const QString &input, QString &normalized) {
        normalized.clear();
        QString s = input.trimmed();
        const auto invalid = [&] {
            switch (kind) {
            case Kind::App: return QObject::tr("Enter an executable name or an absolute path.");
            case Kind::Domain: return QObject::tr("Enter a domain such as example.com, without a URL or port.");
            case Kind::Network: return QObject::tr("Enter an IPv4, IPv6, or CIDR range. A range covering all addresses is not allowed.");
            }
            return QString{};
        };
        static const QRegularExpression control(QStringLiteral("[\\x{0000}-\\x{001f}\\x{007f}]"));
        if (s.isEmpty() || control.match(s).hasMatch()) return invalid();
        if (kind == Kind::App) {
            const bool drive = s.size() > 2 && s[0].isLetter() && s[1] == ':' && (s[2] == '/' || s[2] == '\\');
            const bool unc = s.startsWith("\\\\") || s.startsWith("//");
            if (s.contains('*') || s.contains('?') ||
                ((s.contains('/') || s.contains('\\') || s.contains(':')) && !(drive || unc || s.startsWith('/'))))
                return invalid();
            if (drive || unc) s.replace('/', '\\');
        } else if (kind == Kind::Domain) {
            if (s.startsWith("*.")) s.remove(0, 2);
            if (s.endsWith('.')) s.chop(1);
            s = QString::fromLatin1(QUrl::toAce(s)).toLower();
            static const QRegularExpression host(QStringLiteral(
                R"(^(?:[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\.)+[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?$)"));
            if (s.size() > 253 || !host.match(s).hasMatch() || !QHostAddress(s).isNull()) return invalid();
        } else {
            const auto parts = s.split('/');
            QHostAddress ip;
            // QHostAddress accepts shortened and numeric IPv4 spelling; don't silently reinterpret it.
            const auto address = parts.first();
            if (parts.size() > 2 || (!address.contains(':') && address.count('.') != 3) ||
                !ip.setAddress(address) || !ip.scopeId().isEmpty()) return invalid();
            const int max = ip.protocol() == QAbstractSocket::IPv4Protocol ? 32 : 128;
            if (max == 32 && address != ip.toString()) return invalid();
            bool ok = true;
            const int bits = parts.size() == 2 ? parts.last().toInt(&ok) : max;
            if (!ok || bits < 1 || bits > max || (parts.size() == 2 && parts.last() != QString::number(bits)))
                return invalid();
            const auto subnet = QHostAddress::parseSubnet(ip.toString() + '/' + QString::number(bits));
            if (subnet.second != bits) return invalid();
            s = subnet.first.toString() + '/' + QString::number(bits);
        }
        normalized = s;
        return {};
    }

    inline QString decode(const QString &stored, Rules &result) {
        result = {};
        if (stored.isEmpty()) return {};
        QJsonParseError parse;
        const auto doc = QJsonDocument::fromJson(stored.toUtf8(), &parse);
        const auto obj = doc.object();
        if (parse.error != QJsonParseError::NoError || !doc.isObject() || !obj.value("useBundled").isBool())
            return QObject::tr("The saved direct bypass list could not be read.");
        Rules valid;
        valid.useBundled = obj.value("useBundled").toBool();
        const auto read = [&obj](const char *key, Kind kind, QStringList &values) -> QString {
            const auto v = obj.value(QLatin1String(key));
            if (!v.isArray()) return QObject::tr("The saved direct bypass list could not be read.");
            QSet<QString> seen;
            for (const auto &raw : v.toArray()) {
                QString canonical;
                if (!raw.isString()) return QObject::tr("The saved direct bypass list could not be read.");
                if (const auto error = normalize(kind, raw.toString(), canonical); !error.isEmpty()) return error;
                if (!seen.contains(canonical)) {
                    seen.insert(canonical);
                    values.append(canonical);
                }
            }
            return {};
        };
        if (const auto e = read("apps", Kind::App, valid.apps); !e.isEmpty()) return e;
        if (const auto e = read("domains", Kind::Domain, valid.domains); !e.isEmpty()) return e;
        if (const auto e = read("networks", Kind::Network, valid.networks); !e.isEmpty()) return e;
        if (const auto e = read("excludedDomains", Kind::Domain, valid.excludedDomains); !e.isEmpty()) return e;
        result = valid;
        return {};
    }

    inline QString encode(const Rules &r) {
        if (r.useBundled && r.apps.isEmpty() && r.domains.isEmpty() && r.networks.isEmpty() && r.excludedDomains.isEmpty())
            return {};
        return QString::fromUtf8(QJsonDocument(QJsonObject{
            {"useBundled", r.useBundled}, {"apps", QJsonArray::fromStringList(r.apps)},
            {"domains", QJsonArray::fromStringList(r.domains)}, {"networks", QJsonArray::fromStringList(r.networks)},
            {"excludedDomains", QJsonArray::fromStringList(r.excludedDomains)}
        }).toJson(QJsonDocument::Compact));
    }

    inline QJsonArray ParseDomains(const QByteArray &contents) {
        static const QRegularExpression bundledSyntax(QStringLiteral(
            R"(^(?:[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\.)+[a-z][a-z0-9-]{0,62}$)"));
        QJsonArray domains;
        QSet<QString> seen;
        for (const auto &line : contents.split('\n')) {
            const auto domain = QString::fromLatin1(line.trimmed());
            if (domain.size() > 253 || !bundledSyntax.match(domain).hasMatch() ||
                seen.contains(domain)) continue;
            seen.insert(domain);
            domains.append(domain);
        }
        return domains;
    }

    inline QStringList bundledDomains() {
        static const auto domains = [] {
            QFile file(QStringLiteral(":/Throne/rudef-domains.txt"));
            QStringList values;
            if (file.open(QIODevice::ReadOnly))
                for (const auto &value : ParseDomains(file.readAll())) values << value.toString();
            return values;
        }();
        return domains;
    }

    // Separate rules mean a match in ANY category. A user-added domain never
    // replaces an earlier explicit route, nor changes an existing DNS policy.
    inline QList<QJsonObject> compile(const Rules &r, const QStringList &bundled) {
        QStringList names, paths;
        for (const auto &app : r.apps) (app.contains('/') || app.contains('\\') ? paths : names) << app;
        QList<QJsonObject> list;
        const auto add = [&list](const char *key, const QStringList &values) {
            if (!values.isEmpty()) list.append(QJsonObject{
                {QLatin1String(key), QJsonArray::fromStringList(values)}, {"action", "route"}, {"outbound", "direct"}
            });
        };
        add("process_path", paths);
        add("process_name", names);
        auto userDomains = r.domains;
        if (r.useBundled && r.excludedDomains.isEmpty()) userDomains << bundled;
        userDomains.removeDuplicates();
        add("domain_suffix", userDomains);
        add("ip_cidr", r.networks);
        if (r.useBundled && !bundled.isEmpty() && !r.excludedDomains.isEmpty()) {
            // An excluded child must not match through a broader bundled suffix.
            // Custom app/domain/IP rules stay independent of this bundled filter.
            list.append(QJsonObject{
                {"type", "logical"}, {"mode", "and"},
                {"rules", QJsonArray{
                    QJsonObject{{"domain_suffix", QJsonArray::fromStringList(bundled)}},
                    QJsonObject{{"domain_suffix", QJsonArray::fromStringList(r.excludedDomains)}, {"invert", true}}
                }},
                {"action", "route"}, {"outbound", "direct"}
            });
        }
        return list;
    }
}
