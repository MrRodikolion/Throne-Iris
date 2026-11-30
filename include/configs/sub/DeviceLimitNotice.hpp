#pragma once

#include <QString>

namespace Subscription {
    // Some providers return a valid-looking VLESS row that only displays this
    // notice. Match the complete title, not keywords in a legitimate name.
    inline bool IsDeviceLimitNotice(const QString &type, QString name) {
        if (type.compare(QStringLiteral("vless"), Qt::CaseInsensitive) != 0 &&
            type.compare(QStringLiteral("xrayvless"), Qt::CaseInsensitive) != 0) return false;
        name = name.simplified();
        if (name.startsWith(QChar(0x26A0))) {
            name.remove(0, 1);
            if (name.startsWith(QChar(0xFE0F))) name.remove(0, 1);
            name = name.trimmed();
        }
        if (name.endsWith(QLatin1Char('.'))) name.chop(1);
        return name.compare(QStringLiteral("Это приложение не поддерживает лимит устройств"), Qt::CaseInsensitive) == 0 ||
               name.compare(QStringLiteral("This application does not support device limit"), Qt::CaseInsensitive) == 0 ||
               name.compare(QStringLiteral("This app does not support device limit"), Qt::CaseInsensitive) == 0;
    }
}
