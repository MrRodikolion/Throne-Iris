#pragma once
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QHostAddress>
#include <QUrl>
#include <QObject>
#include <utility>

namespace IrisServerRoutes {
struct Entry {
    QString name;
    int profile = -1;
    QStringList apps, domains, networks;
    QJsonObject json() const {
        return {{"name",name},{"profile",profile},{"apps",QJsonArray::fromStringList(apps)},
            {"domains",QJsonArray::fromStringList(domains)},{"networks",QJsonArray::fromStringList(networks)}};
    }
};
inline QString validate(Entry &e) {
    if(e.name.trimmed().isEmpty() || e.profile < 0) return QObject::tr("Give the rule a name and select a server.");
    if(e.apps.isEmpty() && e.domains.isEmpty() && e.networks.isEmpty()) return QObject::tr("Enter at least one application, domain or IP.");
    for(auto &s:e.apps) {
        const bool drive=s.size()>2 && s[0].isLetter() && s[1]==':' && (s[2]=='/' || s[2]=='\\');
        const bool unc=s.startsWith("\\\\") || s.startsWith("//");
        if(drive || unc) s.replace('/', '\\');
        if(s.trimmed().isEmpty() || s.contains('*') || s.contains('?') ||
           ((s.contains('/') || s.contains('\\') || s.contains(':')) && !(drive||unc||s.startsWith('/'))))
            return QObject::tr("Use an exact executable name or absolute path: %1").arg(s);
    }
    static const QRegularExpression host(R"(^(?:[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\.)*[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?$)");
    for(auto &s:e.domains){
        const QString original=s;
        if(s.startsWith("*.")) s.remove(0,2);
        if(s.endsWith('.')) s.chop(1);
        s=QString::fromLatin1(QUrl::toAce(s)).toLower();
        if(s.size()>253 || !host.match(s).hasMatch() || !QHostAddress(s).isNull())
            return QObject::tr("Invalid domain (use a hostname, not a URL): %1").arg(original);
    }
    for(auto &s:e.networks){
        auto parts=s.split('/'); QHostAddress ip;
        if(parts.size()>2 || !ip.setAddress(parts.first()) || !ip.scopeId().isEmpty()) return QObject::tr("Invalid IP: %1").arg(s);
        const int max=ip.protocol()==QAbstractSocket::IPv4Protocol?32:128;
        int bits=max;
        if(parts.size()==2){ bool ok=false; bits=parts[1].toInt(&ok); if(!ok || QString::number(bits)!=parts[1] || bits<0 || bits>max)
            return QObject::tr("Invalid prefix length: %1").arg(s); }
        auto prefix=QHostAddress::parseSubnet(ip.toString()+"/"+QString::number(bits));
        if(prefix.second<0) return QObject::tr("Invalid network: %1").arg(s);
        s=prefix.first.toString()+"/"+QString::number(bits);
    }
    e.apps.removeDuplicates(); e.domains.removeDuplicates(); e.networks.removeDuplicates(); return {};
}
inline QString decode(const QString &text,QList<Entry>&out){
    out.clear(); if(text.isEmpty()) return {};
    auto doc=QJsonDocument::fromJson(text.toUtf8()); if(!doc.isArray())return QObject::tr("Invalid Iris route list.");
    for(const auto v:doc.array()){
        auto o=v.toObject(); Entry e; e.name=o["name"].toString(); e.profile=o["profile"].toInt(-1);
        for(auto pair:{std::pair{"apps",&e.apps},{"domains",&e.domains},{"networks",&e.networks}}){
            if(!o.value(pair.first).isArray())return QObject::tr("Invalid Iris route selectors.");
            for(auto s:o.value(pair.first).toArray()){if(!s.isString())return QObject::tr("Invalid Iris route selector."); *pair.second<<s.toString();}
        }
        auto err=validate(e); if(!err.isEmpty()) return err; out<<e;
    }
    return {};
}
inline QString encode(const QList<Entry>& entries){
    QJsonArray arr; for(const auto &e:entries) arr.append(e.json());
    return entries.isEmpty()?QString{}:QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}
// Separate terminal rules implement OR across categories, not sing-box's cross-field AND.
inline QJsonArray compile(const Entry&e,const QString &tag){
    QJsonArray r; QStringList names,paths;
    for(const auto &app:e.apps) (app.contains('/')||app.contains('\\')?paths:names)<<app;
    for(auto p:{std::pair{"process_name",names},{"process_path",paths},{"domain_suffix",e.domains},{"ip_cidr",e.networks}})
        if(!p.second.isEmpty())r.append(QJsonObject{{p.first,QJsonArray::fromStringList(p.second)},{"action","route"},{"outbound",tag}});
    return r;
}
}
